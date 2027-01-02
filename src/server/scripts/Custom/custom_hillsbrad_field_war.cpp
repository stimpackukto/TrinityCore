// Hillsbrad field war. All encounter state and world objects belong to map 0.
#include "Config.h"
#include "CustomRP.h"
#include "DatabaseEnv.h"
#include "WorldSession.h"
#include <chrono>
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellMgr.h"
#include "SpellScript.h"
#include <list>
#include "SpellInfo.h"
#include "Chat.h"
#include "Creature.h"
#include "DBCFileLoader.h"
#include "DBCStores.h"
#include "ItemTemplate.h"
#include "Random.h"
#include "World.h"
#include <unordered_map>
#include <unordered_set>
#include "CreatureAI.h"
#include "Log.h"
#include "Map.h"
#include "MapManager.h"
#include "MotionMaster.h"
#include "ObjectMgr.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "RBAC.h"
#include "TemporarySummon.h"
#include <algorithm>

#include <cmath>
#include <mutex>
#include <string>
#include <vector>

namespace HillsbradWar
{
using namespace Trinity::ChatCommands;

constexpr float X = -335.073120f, Y = -697.704712f, Z = 57.168789f;
constexpr float Radius = 200.0f, BaseOffset = 160.0f, TowerBypass = 22.0f;
constexpr float CommanderRadius = 15.0f;
constexpr uint32 Duration = 1200000, Wave = 30000;
enum Role : unsigned { Warrior, Rogue, Hunter, Mage, Priest, Commander, RoleCount };
constexpr uint32 Entries[RoleCount][2] = {
    { 917610, 917611 }, { 917614, 917615 }, { 917616, 917617 },
    { 917618, 917619 }, { 917620, 917621 }, { 917612, 917613 }
};
// Front row first. Each slot retains its role when a reinforcement arrives.
constexpr Role Formation[] = {
    Warrior, Warrior, Warrior, Warrior, Rogue, Hunter, Hunter, Rogue, Mage, Priest, Priest, Mage,
    Warrior, Warrior, Warrior, Warrior, Warrior, Warrior, Warrior, Warrior, Warrior, Warrior,
    Rogue, Rogue, Rogue, Rogue, Hunter, Hunter, Hunter, Hunter,
    Mage, Mage, Mage, Mage, Priest, Priest, Priest, Priest
};
constexpr unsigned Limit = sizeof(Formation) / sizeof(Formation[0]), Reinforcements = 8;
static_assert(BaseOffset < Radius && TowerBypass < Radius && Limit == 38);

// The client caches creature names by entry. Each formation slot owns a
// male/female pair, with the Alliance block followed by the Horde block.
constexpr uint32 FirstRecruit = 917700;
constexpr unsigned SlotsPerSide = 12 * 2;
bool IsRecruit(uint32 entry)
{
    return entry >= FirstRecruit && entry < FirstRecruit + 2 * SlotsPerSide;
}

uint32 BaseEntry(uint32 entry)
{
    if (!IsRecruit(entry))
        return entry;
    unsigned index = entry - FirstRecruit;
    return Entries[Formation[(index % SlotsPerSide) / 2]][index / SlotsPerSide];
}

Role RoleOf(uint32 entry)
{
    entry = BaseEntry(entry);
    for (unsigned i = 0; i < RoleCount; ++i)
        if (entry == Entries[i][0] || entry == Entries[i][1])
            return Role(i);
    return Commander;
}

enum Spells : uint32
{
    Charge = 100, Rend = 47465, MortalStrike = 47486, Hamstring = 1715,
    Whirlwind = 1680, Execute = 47471, ShieldWall = 871, Overpower = 7384,
    Stealth = 1784, CheapShot = 1833, Kick = 1766, KidneyShot = 408,
    Blind = 2094, SinisterStrike = 26862, Evasion = 5277,
    Shoot = 6660, SerpentSting = 49001, ArcaneShot = 49045, AimedShot = 49050,
    ConcussiveShot = 5116, MultiShot = 49048, WingClip = 2974, Disengage = 781,
    Frostbolt = 27071, Fireball = 27070, FireBlast = 42873, FrostNova = 42917,
    Blizzard = 42940, Counterspell = 2139, Blink = 1953,
    FlashHeal = 48071, GreaterHeal = 48063, Renew = 48068, Prayer = 48072,
    Shield = 48066, WeakenedSoul = 6788, Smite = 25364, PsychicScream = 10890,
    BattleShout = 47436, ThunderClap = 47502, Shockwave = 46968, Cleave = 47520,
    IntimidatingShout = 5246, Enrage = 8599
};

enum class Request { None, Start, Stop };
std::mutex Control;
Request Pending = Request::None;
std::string Report = "힐스브래드 진영전 대기 중";

void Publish(std::string const& message)
{
    std::lock_guard<std::mutex> lock(Control);
    Report = message;
}

// WotLK playable races by faction and role. The masks are independent of
// the NPC stat class, which only controls creature base stats.
constexpr uint32 RaceBit(uint32 race) { return 1u << race; }
constexpr uint32 AllianceRaces = RaceBit(RACE_HUMAN) | RaceBit(RACE_DWARF) | RaceBit(RACE_NIGHTELF) |
    RaceBit(RACE_GNOME) | RaceBit(RACE_DRAENEI);
constexpr uint32 HordeRaces = RaceBit(RACE_ORC) | RaceBit(RACE_TROLL) | RaceBit(RACE_TAUREN) |
    RaceBit(RACE_UNDEAD_PLAYER) | RaceBit(RACE_BLOODELF);
constexpr uint32 Allowed[Commander][2] = {
    { AllianceRaces, HordeRaces & ~RaceBit(RACE_BLOODELF) },
    { AllianceRaces & ~RaceBit(RACE_DRAENEI), HordeRaces & ~RaceBit(RACE_TAUREN) },
    { AllianceRaces & ~(RaceBit(RACE_HUMAN) | RaceBit(RACE_GNOME)), HordeRaces & ~RaceBit(RACE_UNDEAD_PLAYER) },
    { RaceBit(RACE_HUMAN) | RaceBit(RACE_GNOME) | RaceBit(RACE_DRAENEI),
      RaceBit(RACE_UNDEAD_PLAYER) | RaceBit(RACE_TROLL) | RaceBit(RACE_BLOODELF) },
    { AllianceRaces & ~RaceBit(RACE_GNOME),
      RaceBit(RACE_UNDEAD_PLAYER) | RaceBit(RACE_TROLL) | RaceBit(RACE_BLOODELF) }
};
constexpr unsigned RaceLimit = RACE_DRAENEI + 1;
struct Outfit
{
    uint32 display;
    uint32 armor;
    bool robe;
};
struct Wardrobe
{
    std::vector<Outfit> models[RaceLimit][2];

    void Load()
    {
        for (auto& race : models)
            for (auto& group : race)
                group.clear();

        // The core stores race and sex but skips the equipment fields. Read
        // the same file once without changing the global DBC layout.
        DBCFileLoader extra;
        std::string path = sWorld->GetDataPath() + "dbc/CreatureDisplayInfoExtra.dbc";
        if (!extra.Load(path.c_str(), "diixxxxxxxxxxxxxxxxxx") || extra.GetCols() != 21 || extra.GetRowSize() != 84)
        {
            TC_LOG_ERROR("scripts", "Hillsbrad: cannot read outfits from {}, keeping guard displays", path);
            return;
        }

        std::unordered_map<uint32, uint32> rows;
        for (uint32 i = 0; i < extra.GetNumRows(); ++i)
            rows.emplace(extra.getRecord(i).getUInt(0), i);

        std::unordered_map<uint32, ItemTemplate const*> clothes;
        for (auto const& pair : sObjectMgr->GetItemTemplateStore())
        {
            ItemTemplate const& item = pair.second;
            if (item.Class == ITEM_CLASS_ARMOR && item.DisplayInfoID &&
                (item.InventoryType == INVTYPE_CHEST || item.InventoryType == INVTYPE_ROBE ||
                 item.InventoryType == INVTYPE_LEGS))
                clothes.emplace(item.DisplayInfoID, &item);
        }

        for (CreatureDisplayInfoEntry const* display : sCreatureDisplayInfoStore)
        {
            auto row = rows.find(display->ExtendedDisplayInfoID);
            if (row == rows.end())
                continue;
            auto record = extra.getRecord(row->second);
            uint32 race = record.getUInt(1), sex = record.getUInt(2);
            if (race >= RaceLimit || sex > 1 || !((AllianceRaces | HordeRaces) & RaceBit(race)))
                continue;
            CreatureModelInfo const* model = sObjectMgr->GetCreatureModelInfo(display->ID);
            if (!model || model->is_trigger || model->gender != int(sex))
                continue;

            // Fields 8..18 are item displays, not item entries. Require both
            // chest and leg coverage, or a full robe.
            ItemTemplate const* chest = nullptr;
            bool legs = false;
            for (unsigned slot = 8; slot <= 18; ++slot)
            {
                auto item = clothes.find(record.getUInt(slot));
                if (item == clothes.end())
                    continue;
                if (item->second->InventoryType == INVTYPE_LEGS)
                    legs = true;
                else
                    chest = item->second;
            }
            if (chest && (legs || chest->InventoryType == INVTYPE_ROBE))
                models[race][sex].push_back({display->ID, chest->SubClass, chest->InventoryType == INVTYPE_ROBE});
        }

        for (unsigned race = 1; race < RaceLimit; ++race)
            if ((AllianceRaces | HordeRaces) & RaceBit(race))
                TC_LOG_INFO("scripts", "Hillsbrad wardrobe race={} male={} female={}",
                    race, models[race][0].size(), models[race][1].size());
    }
};

Wardrobe Looks;

struct Appearance
{
    uint32 race = 0, sex = 0, display = 0;
};

// All deadlines use the encounter's decreasing remaining time.
struct Siege
{
    bool open = false;
    uint32 since = 0;
    void Sample(bool pressure, uint32 remaining)
    {
        if (pressure == open)
            since = 0;
        else if (!since)
            since = remaining;
        else if (since - remaining >= (open ? 15000u : 10000u))
        {
            open = pressure;
            since = 0;
        }
    }
};

constexpr unsigned Officers = 4, Defenders = Officers + 8;
struct Post
{
    ObjectGuid guid;
    uint32 killedAt = 0;
};

struct Army
{
    Post posts[Defenders];
    Siege siege;
    unsigned officers = Officers, guards = 8, attackers = 0, phase = 0;
    ObjectGuid threat;
    uint32 threatAt = 0;
    ObjectGuid slots[Limit];
    Appearance looks[Limit];
    ObjectGuid leader;
    std::vector<ObjectGuid> troops;
    unsigned nextSlot = 0;
    Position base;
};

constexpr uint32 RogueStunCooldown = 12000, StunSpacing = 6000, HealerWindow = 8000;
using BattleTimes = std::unordered_map<ObjectGuid, uint32>;

struct Contribution
{
    uint32 points = 0, activeMs = 0, lastAction = 0;
    uint32 healing = 0, siege = 0;
    BattleTimes pvpCredit;

    void Touch(uint32 now)
    {
        // Count intervals between actions only. No credit for standing in range.
        if (lastAction && lastAction - now <= 10000)
            activeMs += lastAction - now;
        lastAction = now;
    }
};

struct Encounter
{
    bool running = false;
    uint32 remaining = Duration, wave = Wave, check = 0;
    Army armies[2];
    uint64 id = 0;
    BattleTimes wounded;
    std::unordered_map<ObjectGuid, Contribution> scores;
    std::unordered_map<ObjectGuid, BattleTimes> hits;
    // Record the remaining battle time at impact. Spell damage does not
    // always establish a persistent attacker link.
    BattleTimes lastHit, lastHeal, lastStun;
    Position waypoint;
};
Encounter War;

bool Inside(Unit const* unit)
{
    return unit->GetExactDist2d(X, Y) <= Radius;
}

bool Ground(Map* map, Position& pos, float x, float y, float facing)
{
    map->LoadGrid(x, y);
    float z = map->GetHeight(x, y, Z + 35.0f, true, 70.0f);
    if (!std::isfinite(z) || z <= INVALID_HEIGHT || std::abs(z - Z) > 30.0f)
        return false;
    pos.Relocate(x, y, z + 0.1f, facing);
    return true;
}

void Announce(Map* map, std::string const& message)
{
    TC_LOG_INFO("scripts", "Hillsbrad field war: {}", message);
    Publish(message);
    for (auto const& ref : map->GetPlayers())
        if (Player* player = ref.GetSource())
            if (player->IsInWorld() && Inside(player))
                ChatHandler(player->GetSession()).SendSysMessage(message);
}

bool InArmy(Army const& army, ObjectGuid guid)
{
    return guid == army.leader || std::find(army.troops.begin(), army.troops.end(), guid) != army.troops.end();
}

bool Participant(Player* p)
{
    return p && p->IsInWorld() && p->GetMapId() == 0 && !p->IsGameMaster() && Inside(p);
}

void CreditDeath(Unit* killer, Unit* victim)
{
    if (!victim || !victim->IsInWorld() || victim->GetMapId() != 0 || !War.running)
        return;
    auto hits = War.hits.find(victim->GetGUID());
    if (hits == War.hits.end())
        return;
    Player* owner = killer ? killer->GetCharmerOrOwnerPlayerOrPlayerItself() : nullptr;
    bool pvp = victim->IsPlayer();
    if (Inside(victim))
        for (auto const& hit : hits->second)
        {
            Player* p = victim->GetMap()->GetPlayer(hit.first);
            if (!Participant(p) || hit.second - War.remaining > 15000)
                continue;
            Contribution& c = War.scores[p->GetGUID()];
            if (pvp)
            {
                uint32& last = c.pvpCredit[victim->GetGUID()];
                if (last && last - War.remaining < 120000)
                    continue;
                last = War.remaining;
            }
            if (p == owner)
            {
                c.points += pvp ? 30 : 10;
                if (victim->GetExactDist2d(War.armies[p->GetTeamId()].base) <= CommanderRadius)
                    c.points += 15;
            }
            else
                c.points += pvp ? 15 : 5;
        }
    War.hits.erase(hits);
}

class hillsbrad_combat final : public UnitScript
{
public:
    hillsbrad_combat() : UnitScript("hillsbrad_combat") { }

    void OnDamage(Unit* attacker, Unit* victim, uint32& damage) override
    {
        if (!damage || !attacker || !victim || !victim->IsInWorld() || victim->GetMapId() != 0 || !War.running ||
            !Inside(victim) || !Inside(attacker))
            return;
        Player* p = attacker->GetCharmerOrOwnerPlayerOrPlayerItself();
        if (!Participant(p))
            return;
        Army const& enemy = War.armies[1 - p->GetTeamId()];
        if (Player* other = victim->ToPlayer())
        {
            if (!Participant(other) || other->GetTeamId() == p->GetTeamId() ||
                p->GetSession()->GetAccountId() == other->GetSession()->GetAccountId())
                return;
        }
        else if (!InArmy(enemy, victim->GetGUID()))
            return;

        Contribution& c = War.scores[p->GetGUID()];
        c.Touch(War.remaining);
        War.hits[victim->GetGUID()][p->GetGUID()] = War.remaining;
        War.wounded[victim->GetGUID()] = War.remaining;
        if (victim->GetGUID() == enemy.leader)
        {
            c.siege += std::min<uint32>(damage, victim->GetHealth());
            c.points += c.siege / 10000 * 10;
            c.siege %= 10000;
        }
    }

    void OnHeal(Unit* healer, Unit* target, uint32& gain) override
    {
        if (!gain || !healer || !target || !target->IsInWorld() || target->GetMapId() != 0 || !War.running ||
            !Inside(healer) || !Inside(target))
            return;
        Player* p = healer->GetCharmerOrOwnerPlayerOrPlayerItself();
        if (!Participant(p) || p == target)
            return;
        if (Player* ally = target->ToPlayer())
        {
            if (!Participant(ally) || ally->GetTeamId() != p->GetTeamId())
                return;
        }
        else if (!InArmy(War.armies[p->GetTeamId()], target->GetGUID()))
            return;
        auto hit = War.wounded.find(target->GetGUID());
        if (hit == War.wounded.end() || hit->second - War.remaining > 15000)
            return;
        Contribution& c = War.scores[p->GetGUID()];
        c.Touch(War.remaining);
        c.healing += gain;
        c.points += c.healing / 10000 * 5;
        c.healing %= 10000;
    }
};

class hillsbrad_kills final : public PlayerScript
{
public:
    hillsbrad_kills() : PlayerScript("hillsbrad_kills") { }
    void OnPVPKill(Player* killer, Player* victim) override { CreditDeath(killer, victim); }
    void OnPlayerKilledByCreature(Creature* killer, Player* victim) override { CreditDeath(killer, victim); }
};

// Only use native area/chain spells with an enabled targeting hook.
bool AreaReady(uint32 id)
{
    uint32 script = sObjectMgr->GetScriptId("spell_hillsbrad_field_area");
    auto bounds = sObjectMgr->GetSpellScriptsBounds(id);
    for (auto it = bounds.first; it != bounds.second; ++it)
        if (script && it->second.first == script && it->second.second)
            return true;
    return false;
}

class spell_hillsbrad_field_area : public SpellScript
{
    PrepareSpellScript(spell_hillsbrad_field_area);

    bool Load() override
    {
        Unit* caster = GetCaster();
        return caster && caster->IsInWorld() && !caster->IsPlayer() && caster->GetMapId() == 0 && War.running &&
            (InArmy(War.armies[0], caster->GetGUID()) || InArmy(War.armies[1], caster->GetGUID()));
    }

    void Filter(std::list<WorldObject*>& targets)
    {
        Unit* caster = GetCaster();
        unsigned side = InArmy(War.armies[0], caster->GetGUID()) ? 0 : 1;
        bool friendly = GetSpellInfo()->Id == BattleShout || GetSpellInfo()->Id == Prayer;
        if (friendly)
        {
            // Field units do not belong to a player party.
            targets.clear();
            for (ObjectGuid guid : War.armies[side].troops)
                if (Creature* member = caster->GetMap()->GetCreature(guid))
                    if (member->IsAlive() && caster->GetDistance(member) <= 20.0f &&
                        caster->IsValidAssistTarget(member))
                        targets.push_back(member);
            if (Creature* boss = caster->GetMap()->GetCreature(War.armies[side].leader))
                if (!boss->HasUnitFlag(UNIT_FLAG_NON_ATTACKABLE) && caster->GetDistance(boss) <= 20.0f)
                    targets.push_back(boss);
        }
        // Never add bystanders to a fight. The primary enemy player is
        // the only player eligible for secondary hostile effects.
        targets.remove_if([&](WorldObject* object)
        {
            Unit* unit = object ? object->ToUnit() : nullptr;
            if (!War.running || !unit || !unit->IsAlive() || !Inside(unit) || !Inside(caster) ||
                !caster->IsWithinLOSInMap(unit))
                return true;
            if (!friendly && !unit->isTargetableForAttack())
                return true;
            if (unit->IsPlayer())
                return friendly || unit != caster->GetVictim() || !caster->IsValidAttackTarget(unit);
            return !InArmy(War.armies[friendly ? side : 1 - side], unit->GetGUID()) ||
                (!friendly && !caster->IsValidAttackTarget(unit));
        });
    }

    bool Validate(SpellInfo const* info) override
    {
        // Disable this binding if the local DBC cannot be filtered.
        bool matched = false;
        for (auto& hook : OnObjectAreaTargetSelect)
        {
            if (!hook.GetAffectedEffectsMask(info))
                return false;
            matched = true;
        }
        return matched;
    }

    void Register() override
    {
        // Match this build's DBC selectors, including cone and secondary chain targets.
        if (SpellInfo const* info = sSpellMgr->GetSpellInfo(m_scriptSpellId))
            for (SpellEffectInfo const& effect : info->GetEffects())
            {
                if (!effect.IsEffect())
                    continue;
                for (auto const& target : { effect.TargetA, effect.TargetB })
                {
                    auto category = target.GetSelectionCategory();
                    if (category == TARGET_SELECT_CATEGORY_AREA || category == TARGET_SELECT_CATEGORY_CONE ||
                        category == TARGET_SELECT_CATEGORY_NEARBY ||
                        (effect.ChainTargets > 1 && target.GetReferenceType() == TARGET_REFERENCE_TYPE_TARGET))
                        OnObjectAreaTargetSelect += SpellObjectAreaTargetSelectFn(spell_hillsbrad_field_area::Filter,
                            effect.EffectIndex, target.GetTarget());
                }
            }
    }
};

struct npc_hillsbrad_field_war : CreatureAI
{
    explicit npc_hillsbrad_field_war(Creature* c) : CreatureAI(c),
        role(RoleOf(c->GetEntry())), side(BaseEntry(c->GetEntry()) == Entries[role][1]),
        leader(role == Commander) { }

    Role const role;
    unsigned const side;
    bool const leader;
    bool passed = false;
    bool priestAttackDue = false;
    std::unordered_map<uint32, uint32> cooldowns;
    uint32 think = urand(50, 450), retry = 0, action = 0, retreat = 0, lastSkill = 0;
    Position snowCenter;
    uint32 snowTimer = 0, snowTicks = 0, snowSpell = 0;
    ObjectGuid aggressor;

    void MoveInLineOfSight(Unit*) override { }
    void AttackStart(Unit*) override { }

    void EnterEvadeMode(EvadeReason why) override
    {
        if (_EnterEvadeMode(why))
        {
            me->GetMotionMaster()->Clear();
            me->StopMoving();
            aggressor.Clear();
            retry = 0;
        }
    }

    bool Enemy(Unit const* target) const
    {
        if (!target || !target->IsAlive() || !target->IsInWorld() || !Inside(target))
            return false;
        Army const& other = War.armies[1 - side];
        ObjectGuid guid = target->GetGUID();
        if (guid == other.leader || std::find(other.troops.begin(), other.troops.end(), guid) != other.troops.end())
            return true;
        Player* player = target->GetCharmerOrOwnerPlayerOrPlayerItself();
        return player && player->GetTeamId() != side && !player->IsGameMaster() && Inside(player);
    }

    // 0 = mobile troop, 1 = lieutenant, 2 = bodyguard or reserve.
    unsigned post = 0;
    void SetData(uint32 type, uint32 value) override
    {
        if (type == 1)
            post = value;
    }

    bool Besieged() const { return War.armies[side].siege.open; }

    void ReturnToPost()
    {
        if (!retry && me->GetExactDist2d(me->GetHomePosition()) > 2.0f)
        {
            me->GetMotionMaster()->MovePoint(4, me->GetHomePosition());
            retry = 4000;
        }
    }

    void HoldHQ()
    {
        Position const& base = War.armies[side].base;
        if (me->GetExactDist2d(base) > 2.0f && !retry)
        {
            me->GetMotionMaster()->MovePoint(3, base);
            retry = 5000;
        }
    }

    bool UpdateCommander()
    {
        if (Besieged())
            return true;

        aggressor.Clear();
        if (!me->HasUnitFlag(UNIT_FLAG_NON_ATTACKABLE) || me->IsInCombat() || me->GetVictim())
        {
            me->SetUnitFlag(UNIT_FLAG_NON_ATTACKABLE);
            // Break combat without an evade/reset or any health adjustment.
            me->CombatStop(true);
            War.lastHit.erase(me->GetGUID());
            retry = 0;
        }
        HoldHQ();
        return false;
    }

    void JustDied(Unit* killer) override { CreditDeath(killer, me); }

    void DamageTaken(Unit* attacker, uint32& damage, DamageEffectType, SpellInfo const*) override
    {
        // Reject delayed damage after the siege grace period expires.
        if (me->GetMapId() != 0 || !War.running || !Inside(me) || !Enemy(attacker) ||
            (leader && (me->HasUnitFlag(UNIT_FLAG_NON_ATTACKABLE) || !Besieged())))
        {
            damage = 0;
            return;
        }
        if (damage)
            War.wounded[me->GetGUID()] = War.lastHit[me->GetGUID()] = War.remaining;
        if (attacker->GetCharmerOrOwnerPlayerOrPlayerItself())
        {
            aggressor = attacker->GetGUID();
            if (leader)
            {
                War.armies[side].threat = aggressor;
                War.armies[side].threatAt = War.remaining;
            }
        }
    }

    void DamageDealt(Unit* victim, uint32& damage, DamageEffectType) override
    {
        if (damage && victim && War.running && me->GetMapId() == 0 && Inside(me) && Inside(victim))
        {
            unsigned percent = post == 1 ? 260 : post == 2 ? 195 : leader ? 150 : 130;
            if (!post && !leader && War.armies[side].officers &&
                me->GetExactDist2d(War.armies[side].base) <= 65.0f)
                percent += 10;
            damage = uint32(uint64(damage) * percent / 100);
        }
        if (damage && victim && victim->IsPlayer() && me->GetMapId() == 0 &&
            War.running && Inside(me) && Enemy(victim))
            War.wounded[victim->GetGUID()] = War.lastHit[victim->GetGUID()] = War.remaining;
    }

    void HealDone(Unit* target, uint32& amount) override
    {
        if (role == Priest && target && me->GetMapId() == 0 && War.running && Inside(me) && Inside(target))
            amount += amount / 2;
    }

    void HealReceived(Unit* healer, uint32& amount) override
    {
        // Record support for a field unit, not the player's class or self-healing.
        if (amount && War.running && me->GetMapId() == 0 && Inside(me) && healer && healer->IsPlayer() &&
            healer->ToPlayer()->GetTeamId() == side && Inside(healer))
            War.lastHeal[healer->GetGUID()] = War.remaining;
    }

    bool Ranged() const { return role == Hunter || role == Mage || role == Priest; }

    bool CanEngage(Unit* target, float range) const
    {
        // IsAlive() remains true during Feign Death. Use the core's
        // fake-death-aware check for both acquisition and ongoing attacks.
        return target && target->IsInWorld() && target->isTargetableForAttack() && Inside(target) &&
            (!post || target->GetExactDist2d(me->GetHomePosition()) <= (post == 1 ? 28.0f : 22.0f)) &&
            me->GetDistance(target) <= range && me->IsValidAttackTarget(target) &&
            me->CanSeeOrDetect(target) && me->IsWithinLOSInMap(target);
    }

    float AggroRange() const
    {
        if (leader)
            return 8.0f;
        return role == Warrior ? 23.0f : 28.0f;
    }

    // Check nearby players even while fighting an NPC. Keep an eligible
    // player locked to avoid switching on every small change in distance.
    Player* SelectPlayer(Unit* victim)
    {
        float range = AggroRange();
        if (victim && victim->IsPlayer() && me->GetDistance(victim) <= range)
            return victim->ToPlayer(); // already validated in UpdateAI

        std::vector<Player*> players;
        me->GetPlayerListInGrid(players, range);
        Player* best = nullptr;
        for (Player* player : players)
        {
            if (!Enemy(player) || !CanEngage(player, range) || (leader && !me->IsWithinMeleeRange(player)))
                continue;
            best = player;
            range = me->GetDistance(player);
        }
        return best;
    }

    bool IsHealer(Unit* unit) const
    {
        if (!unit->IsPlayer())
            return BaseEntry(unit->GetEntry()) == Entries[Priest][1 - side];

        auto recent = War.lastHeal.find(unit->GetGUID());
        if (recent != War.lastHeal.end() && recent->second - War.remaining < HealerWindow)
            return true;
        if (Spell* spell = unit->GetCurrentSpell(CURRENT_GENERIC_SPELL))
            if (Unit* ally = spell->m_targets.GetUnitTarget())
                return ally != unit && Inside(ally) && spell->GetSpellInfo()->HasEffect(SPELL_EFFECT_HEAL);
        return false;
    }

    bool StunBlocked(Unit* unit) const
    {
        auto last = War.lastStun.find(unit->GetGUID());
        return unit->HasUnitState(UNIT_STATE_STUNNED) ||
            (last != War.lastStun.end() && last->second - War.remaining < StunSpacing);
    }

    Unit* SelectHealer(Unit* victim)
    {
        Unit* best = nullptr;
        float score = 1000.0f;
        auto consider = [&](Unit* candidate)
        {
            if (!Enemy(candidate) || !IsHealer(candidate) || StunBlocked(candidate) ||
                !CanEngage(candidate, AggroRange()))
                return;
            float cost = me->GetDistance(candidate);
            // Split the two rogues across healers before doubling up.
            for (Unit* attacker : candidate->getAttackers())
                if (attacker != me && BaseEntry(attacker->GetEntry()) == Entries[Rogue][side])
                {
                    cost += 64.0f;
                    break;
                }
            if (candidate == victim)
                cost -= 5.0f;
            if (cost < score)
            {
                score = cost;
                best = candidate;
            }
        };
        for (ObjectGuid guid : War.armies[1 - side].troops)
            consider(me->GetMap()->GetCreature(guid));
        std::vector<Player*> players;
        me->GetPlayerListInGrid(players, AggroRange());
        for (Player* player : players)
            consider(player);
        return best;
    }

    // Keep the encounter self-contained. No ambient creatures or bystanders
    // are picked up by the mage's multi-target attack.
    Unit* SelectEnemy()
    {
        Unit* best = nullptr;
        float score = 1000.0f;
        if (!aggressor.IsEmpty())
            if (Unit* unit = ObjectAccessor::GetUnit(*me, aggressor))
                if (Enemy(unit) && CanEngage(unit, leader ? 8.0f : 28.0f) &&
                    (!leader || me->IsWithinMeleeRange(unit)))
                    return unit;

        auto consider = [&](Creature* candidate)
        {
            if (!CanEngage(candidate, AggroRange()) ||
                (leader && !me->IsWithinMeleeRange(candidate)))
                return;
            float distance = me->GetDistance(candidate);
            if (role == Rogue && RoleOf(candidate->GetEntry()) == Priest)
                distance -= 32.0f;
            if (distance < score)
            {
                best = candidate;
                score = distance;
            }
        };
        Army const& other = War.armies[1 - side];
        for (ObjectGuid guid : other.troops)
            consider(me->GetMap()->GetCreature(guid));
        consider(me->GetMap()->GetCreature(other.leader));
        return best;
    }

    bool UnderAttack(Unit* ally) const
    {
        auto hit = War.lastHit.find(ally->GetGUID());
        if (hit != War.lastHit.end() && hit->second - War.remaining <= 3000)
            return true;
        for (Unit* attacker : ally->getAttackers())
            if (Enemy(attacker))
                return true;
        return false;
    }

    bool Heal(bool allowRoutine)
    {
        Unit* ally = nullptr;
        bool urgent = false;
        unsigned wounded = 0;
        float lowest = 100.0f;
        auto consider = [&](Unit* candidate, bool troop)
        {
            if (!candidate || !candidate->IsAlive() || !candidate->IsInWorld() ||
                !Inside(candidate) || candidate->IsFullHealth())
                return;
            float distance = me->GetDistance(candidate);
            float health = candidate->GetHealthPct();
            bool pressured = distance <= AggroRange() && UnderAttack(candidate);
            // Preserve routine healing for ordinary troops outside the
            // priority window. Only threatened players and HQs get support.
            if (!pressured && (!allowRoutine || !troop || health >= 85.0f || distance > 30.0f))
                return;
            if (!me->IsValidAssistTarget(candidate) || !me->CanSeeOrDetect(candidate) ||
                !me->IsWithinLOSInMap(candidate))
                return;
            if (troop && health < 80 && distance <= 20)
                ++wounded;
            if ((urgent && !pressured) || (urgent == pressured && health >= lowest))
                return;
            urgent = pressured;
            lowest = health;
            ally = candidate;
        };

        Army const& army = War.armies[side];
        for (ObjectGuid guid : army.troops)
            consider(me->GetMap()->GetCreature(guid), true);
        if (Creature* commander = me->GetMap()->GetCreature(army.leader))
            if (!commander->HasUnitFlag(UNIT_FLAG_NON_ATTACKABLE))
                consider(commander, false);
        std::vector<Player*> players;
        me->GetPlayerListInGrid(players, AggroRange());
        for (Player* player : players)
            if (player && player->GetTeamId() == side && !player->IsGameMaster())
                consider(player, false);

        if (!ally)
            return false;
        if ((lowest < 50.0f || ally->getAttackers().size() >= 2) &&
            !ally->HasAura(Shield) && !ally->HasAura(WeakenedSoul) && Use(ally, Shield, 12000))
            return true;
        if (lowest < 40.0f && Use(ally, GreaterHeal, 8000))
            return true;
        if (wounded >= 3 && lowest >= 50 && !ally->IsPlayer() && me->GetDistance(ally) <= 20 &&
            Area(me, Prayer, 12000))
            return true;
        if (urgent && ally->GetGUID() != army.leader && lowest >= 60 && !ally->HasAura(Renew) && Use(ally, Renew, 6000))
            return true;
        return Use(ally, FlashHeal, 1800);
    }

    bool Ready(uint32 spell) const
    {
        auto it = cooldowns.find(spell);
        return !action && (it == cooldowns.end() || !it->second);
    }

    void Recover(uint32 spell, uint32 cooldown)
    {
        lastSkill = spell;
        cooldowns[spell] = cooldown;
        action = 1500 + urand(0, 400);
    }

    bool Use(Unit* target, uint32 spell, uint32 cooldown)
    {
        if (!Ready(spell))
            return false;
        // Keep the cast bar and interrupt window for bolts and heals.
        bool castTime = spell == Fireball || spell == Frostbolt || spell == Smite ||
            spell == GreaterHeal || spell == FlashHeal || spell == Prayer;
        if (castTime && !me->IsStopped())
        {
            me->GetMotionMaster()->Clear();
            me->StopMoving();
            retry = 0;
        }
        TriggerCastFlags flags = castTime ? TriggerCastFlags(TRIGGERED_FULL_MASK &
            ~(TRIGGERED_CAST_DIRECTLY | TRIGGERED_IGNORE_CAST_IN_PROGRESS | TRIGGERED_IGNORE_CASTER_AURAS))
            : TRIGGERED_FULL_MASK;
        if (me->CastSpell(target, spell, flags) != SPELL_CAST_OK)
        {
            cooldowns[spell] = 1000;
            return false;
        }
        Recover(spell, cooldown);
        return true;
    }

    bool Area(Unit* target, uint32 spell, uint32 cooldown)
    {
        return Ready(spell) && AreaReady(spell) && Use(target, spell, cooldown);
    }

    // Count only the selected enemy and nearby hostile field troops.
    unsigned Cluster(Unit* victim, float radius, float range)
    {
        unsigned count = 1;
        for (ObjectGuid guid : War.armies[1 - side].troops)
        {
            Creature* c = me->GetMap()->GetCreature(guid);
            if (c && c != victim && c->GetDistance(victim) <= radius && CanEngage(c, range))
                ++count;
        }
        return count;
    }

    bool Casting(Unit* target) const
    {
        return target->IsNonMeleeSpellCast(false);
    }

    void WarriorSkills(Unit* target, float distance)
    {
        if (me->GetHealthPct() <= 30 && Use(me, ShieldWall, 60000))
            return;
        if (distance >= 8 && distance <= 22 && Use(target, Charge, 15000))
            return;
        if (!me->IsWithinMeleeRange(target))
            return;
        if (target->GetHealthPct() <= 20 && Use(target, Execute, 6000))
            return;
        if (target->isMoving() && !target->HasAura(Hamstring) && Use(target, Hamstring, 10000))
            return;
        if (Ready(Whirlwind) && Cluster(target, 8, 8) >= 3 && AreaReady(44949) && Area(me, Whirlwind, 10000))
            return;
        if (!target->HasAura(Rend) && (!Ready(MortalStrike) || urand(0, 1)) && Use(target, Rend, 13000))
            return;
        if (Use(target, MortalStrike, 7000))
            return;
        if (!target->HasAura(Rend) && Use(target, Rend, 13000))
            return;
        Use(target, Overpower, 5500);
    }

    void RogueSkills(Unit* target)
    {
        bool healer = IsHealer(target);
        bool melee = me->IsWithinMeleeRange(target);
        if (melee && Casting(target) && Use(target, Kick, 10000))
            return;
        if (melee && healer && !StunBlocked(target) &&
            (Use(target, CheapShot, RogueStunCooldown) || Use(target, KidneyShot, 20000)))
        {
            War.lastStun[target->GetGUID()] = War.remaining;
            me->RemoveAurasDueToSpell(Stealth);
            return;
        }
        if (me->GetHealthPct() <= 30 && Use(me, Evasion, 45000))
            return;
        if (healer && Ready(Blind))
            for (Unit* guard : me->getAttackers())
                if (guard != target && Enemy(guard) && CanEngage(guard, 9.0f) &&
                    !StunBlocked(guard) && !guard->HasAura(Blind) && Use(guard, Blind, 30000))
                    return;
        if (melee)
        {
            me->RemoveAurasDueToSpell(Stealth);
            if (!healer)
                Use(target, SinisterStrike, 4000);
        }
    }

    void CommanderSkills(Unit* target)
    {
        if (!me->HasAura(BattleShout) && Area(me, BattleShout, 60000))
            return;
        unsigned count = Cluster(target, 8, 8);
        if (count >= 3 && Area(target, IntimidatingShout, 30000))
            return;
        if (count >= 2 && Area(me, ThunderClap, 10000))
            return;
        if (!StunBlocked(target) && Area(target, Shockwave, 18000))
            return;
        Area(target, Cleave, 5000);
    }

    // Use the NPC movement system instead of player-only jump and blink spells.
    bool Escape(Unit* victim, uint32 skill)
    {
        if (!Ready(skill) || me->IsRooted())
            return false;
        Position back = me->GetPosition();
        me->MovePositionToFirstCollision(back, 11.0f, me->GetRelativeAngle(victim) + 3.141593f);
        if (back.GetExactDist2d(X, Y) > Radius || back.GetExactDist2d(me) < 3.0f ||
            std::abs(back.GetPositionZ() - me->GetPositionZ()) > 5.0f ||
            back.GetExactDist2d(victim) <= me->GetExactDist2d(victim))
            return false;
        me->GetMotionMaster()->Clear();
        me->StopMoving();
        if (skill == Blink)
            me->NearTeleportTo(back);
        else
        {
            me->GetMotionMaster()->MovePoint(4, back);
            retreat = 1500;
        }
        Recover(skill, skill == Blink ? 15000 : 10000);
        return true;
    }

    void HunterSkills(Unit* victim, float distance)
    {
        if (distance < 7)
        {
            if (me->IsWithinMeleeRange(victim) && !victim->HasAura(WingClip) && Use(victim, WingClip, 10000))
                return;
            if (Escape(victim, Disengage))
                return;
            DoMeleeAttackIfReady();
            return;
        }
        if (IsHealer(victim) && Use(victim, AimedShot, 10000))
            return;
        if ((distance < 13 || victim->isMoving()) && !victim->HasAura(ConcussiveShot) &&
            Use(victim, ConcussiveShot, 12000))
            return;
        if (Ready(MultiShot) && Cluster(victim, 8, 26) >= 3 && Area(victim, MultiShot, 10000))
            return;
        if (!victim->HasAura(SerpentSting) && Use(victim, SerpentSting, 15000))
            return;
        if (Use(victim, ArcaneShot, 6000) || Use(victim, AimedShot, 10000))
            return;
        Use(victim, Shoot, 2100);
    }

    // Cast the damage pulse, never an unfiltered persistent ground aura.
    bool StartBlizzard(Unit* target)
    {
        SpellInfo const* blizzard = sSpellMgr->GetSpellInfo(Blizzard);
        if (!blizzard)
            return false;
        for (SpellEffectInfo const& effect : blizzard->GetEffects())
        {
            if (!effect.TriggerSpell || !AreaReady(effect.TriggerSpell))
                continue;
            SpellInfo const* pulse = sSpellMgr->GetSpellInfo(effect.TriggerSpell);
            if (!pulse || !pulse->HasEffect(SPELL_EFFECT_SCHOOL_DAMAGE) || !pulse->IsTargetingArea())
                continue;
            snowCenter = target->GetPosition();
            if (me->CastSpell(snowCenter, effect.TriggerSpell, true) != SPELL_CAST_OK)
                continue;
            snowSpell = effect.TriggerSpell;
            snowTicks = 2;
            snowTimer = 1000;
            Recover(Blizzard, 14000);
            action = 3000;
            return true;
        }
        return false;
    }

    void MageSkills(Unit* victim, float distance)
    {
        if (Casting(victim) && Use(victim, Counterspell, 20000))
            return;
        if (distance < 7 && (Area(me, FrostNova, 18000) || Escape(victim, Blink)))
            return;
        if (Ready(Blizzard) && Cluster(victim, 8, 26) >= 3 && StartBlizzard(victim))
            return;
        if ((distance < 10 || victim->GetHealthPct() < 25 || victim->isMoving()) &&
            Use(victim, FireBlast, 8000))
            return;
        if (lastSkill != Frostbolt && !victim->HasAura(Frostbolt) && Use(victim, Frostbolt, 3500))
            return;
        if (lastSkill != Fireball && Use(victim, Fireball, 3500))
            return;
        if (!Use(victim, FireBlast, 8000))
            Use(victim, Frostbolt, 3500);
    }

    void Fight(Unit* victim)
    {
        float distance = me->GetDistance(victim);
        if (!Ranged())
        {
            if (!action)
            {
                me->SetFacingToObject(victim);
                if (role == Warrior)
                    WarriorSkills(victim, distance);
                else if (role == Rogue)
                    RogueSkills(victim);
                else
                    CommanderSkills(victim);
            }
            DoMeleeAttackIfReady();
            return;
        }

        if (retreat)
            return;
        if (distance > 26.0f)
        {
            if (!retry)
            {
                me->GetMotionMaster()->MoveChase(victim, 17.0f);
                retry = 2000;
            }
            return;
        }
        if (!me->IsStopped() || me->GetMotionMaster()->GetCurrentMovementGeneratorType() == CHASE_MOTION_TYPE)
        {
            me->GetMotionMaster()->Clear();
            me->StopMoving();
        }
        if (action)
            return;
        me->SetFacingToObject(victim);
        if (role == Hunter)
            HunterSkills(victim, distance);
        else if (role == Mage)
            MageSkills(victim, distance);
        else if ((distance <= 8 && Cluster(victim, 8, 8) >= 2 && Area(me, PsychicScream, 28000)) ||
            Use(victim, Smite, 3000))
            priestAttackDue = false;
    }

    void UpdateAI(uint32 diff) override
    {
        if (me->GetMapId() != 0 || !War.running || !me->IsAlive())
            return;
        for (auto& skill : cooldowns)
            skill.second = skill.second > diff ? skill.second - diff : 0;
        for (uint32* timer : { &retry, &action, &retreat, &snowTimer })
            *timer = *timer > diff ? *timer - diff : 0;
        if (snowTicks && !snowTimer)
        {
            if (Inside(me) && AreaReady(snowSpell) && me->GetExactDist2d(snowCenter) <= 32.0f &&
                !me->HasUnitState(UNIT_STATE_STUNNED | UNIT_STATE_CONFUSED | UNIT_STATE_FLEEING))
            {
                me->CastSpell(snowCenter, snowSpell, true);
                --snowTicks;
                snowTimer = 1000;
            }
            else
                snowTicks = 0;
        }
        if (think > diff)
        {
            think -= diff;
            return;
        }
        think = urand(450, 550);
        if (post && me->GetExactDist2d(me->GetHomePosition()) > (post == 1 ? 31.0f : 25.0f))
        {
            if (me->IsInCombat())
                EnterEvadeMode(EVADE_REASON_NO_HOSTILES);
            ReturnToPost();
            return;
        }
        if (leader && !UpdateCommander())
            return;
        if (me->HasUnitState(UNIT_STATE_STUNNED | UNIT_STATE_CONFUSED | UNIT_STATE_FLEEING | UNIT_STATE_CASTING))
            return;
        Unit* victim = me->GetVictim();
        if (victim && (!Inside(me) || !Enemy(victim) || !CanEngage(victim, 32.0f) ||
            (leader && !me->IsWithinMeleeRange(victim))))
        {
            EnterEvadeMode(EVADE_REASON_NO_HOSTILES);
            victim = nullptr;
        }

        if (Inside(me))
        {
            Unit* target = role == Rogue ? SelectHealer(victim) : nullptr;
            Army const& own = War.armies[side];
            if (post == 2 && own.threatAt && own.threatAt - War.remaining <= 5000)
                if (Unit* threat = ObjectAccessor::GetUnit(*me, own.threat))
                    if (Enemy(threat) && CanEngage(threat, 28.0f))
                        target = threat;
            if (!target)
                target = SelectPlayer(victim);
            if (!target && !victim)
                target = SelectEnemy();

            if (target && target != victim)
            {
                me->SetNoCallAssistance(true);
                if (me->Attack(target, !Ranged()))
                {
                    me->GetMotionMaster()->Clear();
                    me->StopMoving();
                    if (role == Rogue)
                        me->GetMotionMaster()->MoveChase(target, 0.0f, 3.141593f);
                    else if (role == Warrior)
                        me->GetMotionMaster()->MoveChase(target);
                    victim = target;
                    retry = retreat = 0;
                    priestAttackDue = role == Priest && target->IsPlayer();
                }
            }

            // Urgent healing always takes the next available action, even
            // on first contact or immediately after another heal.
            if (role == Priest && !action && Heal(!victim || !priestAttackDue))
            {
                priestAttackDue = victim && victim->IsPlayer();
                return;
            }
        }
        if (victim)
        {
            Fight(victim);
            return;
        }

        if (me->IsInCombat())
            EnterEvadeMode(EVADE_REASON_NO_HOSTILES);
        if (leader)
        {
            HoldHQ();
            return;
        }

        if (post)
        {
            ReturnToPost();
            return;
        }
        if (role == Rogue && !me->HasAura(Stealth))
            Use(me, Stealth, 20000);
        if (!passed && me->GetExactDist(War.waypoint) <= 5.0f)
        {
            passed = true;
            retry = 0;
        }
        Position const& goal = passed ? War.armies[1 - side].base : War.waypoint;
        if (!retry || (retry < 6500 && me->GetMotionMaster()->GetCurrentMovementGeneratorType() != POINT_MOTION_TYPE))
        {
            me->GetMotionMaster()->MovePoint(passed ? 2 : 1, goal);
            retry = 8000;
        }
    }
};

Appearance PickLook(Army const& army, unsigned side, unsigned slot)
{
    Role role = Formation[slot];
    static constexpr uint32 preferred[Commander] = {
        ITEM_SUBCLASS_ARMOR_PLATE, ITEM_SUBCLASS_ARMOR_LEATHER, ITEM_SUBCLASS_ARMOR_MAIL,
        ITEM_SUBCLASS_ARMOR_CLOTH, ITEM_SUBCLASS_ARMOR_CLOTH
    };
    std::unordered_set<uint32> used;
    unsigned population[RaceLimit] = {};
    unsigned sexes[2] = {};
    for (unsigned i = 0; i < Limit; ++i)
        if (!army.slots[i].IsEmpty() && army.looks[i].display)
        {
            used.insert(army.looks[i].display);
            ++population[army.looks[i].race];
            if (Formation[i] == role)
                ++sexes[army.looks[i].sex];
        }

    // Random first gender, then balance each role. Prefer less represented
    // races, matching armor and displays not worn by a living teammate.
    unsigned first = sexes[0] == sexes[1] ? urand(0, 1) : unsigned(sexes[0] > sexes[1]);
    for (unsigned attempt = 0; attempt < 2; ++attempt)
    {
        unsigned sex = first ^ attempt;
        Appearance choice;
        unsigned best = 1000, ties = 0;
        for (unsigned race = 1; race < RaceLimit; ++race)
        {
            if (!(Allowed[role][side] & RaceBit(race)))
                continue;
            for (Outfit const& outfit : Looks.models[race][sex])
            {
                unsigned score = population[race] * 4 + (outfit.armor != preferred[role] ? 2 : 0) +
                    (outfit.robe != (role == Priest || role == Mage) ? 1 : 0);
                if (army.looks[slot].display == outfit.display)
                    score += 50;
                if (score > best)
                    continue;
                if (used.count(outfit.display))
                    score += 100;
                if (score < best)
                {
                    best = score;
                    ties = 0;
                }
                if (score == best && urand(1, ++ties) == 1)
                    choice = { race, sex, outfit.display };
            }
        }
        if (choice.display)
            return choice;
    }
    return {};
}

Creature* Spawn(Map* map, uint32 entry, Position const& pos, Appearance look = {}, unsigned post = 0)
{
    TempSummon* unit = map->SummonCreature(entry, pos);
    if (!unit)
        return nullptr;
    if (RoleOf(entry) == Commander)
    {
        unit->SetUnitFlag(UNIT_FLAG_NON_ATTACKABLE);
        uint32 display = unit->GetCreatureTemplate()->Modelid1;
        if (CreatureModelInfo const* model = sObjectMgr->GetCreatureModelInfo(display))
            look = { 0, uint32(model->gender), display };
    }
    if (look.display)
    {
        unit->SetNativeDisplayId(look.display);
        unit->SetDisplayId(look.display);
        unit->SetGender(Gender(look.sex));
    }
    unit->SetTempSummonType(TEMPSUMMON_MANUAL_DESPAWN);
    unit->SetReactState(REACT_PASSIVE);
    unit->SetNoCallAssistance(true);
    unit->SetPvP(true);
    unit->SetWalk(false);
    unit->SetHomePosition(pos);
    static constexpr uint32 weapons[RoleCount] = { 25, 2092, 25, 35, 36, 25 };
    Role role = RoleOf(entry);
    unit->SetVirtualItem(0, weapons[role]);
    if (role == Rogue || role == Warrior || role == Commander)
        unit->SetVirtualItem(1, role == Rogue ? 2092 : 2362);
    if (role == Hunter)
        unit->SetVirtualItem(2, 2504);
    unsigned multiplier = post == 1 ? 10 : post == 2 ? 6 : role == Commander ? 5 : 2;
    unit->HandleStatFlatModifier(UNIT_MOD_HEALTH, BASE_VALUE, float(unit->GetMaxHealth()) * (multiplier - 1), true);
    unit->SetFullHealth();
    if (role == Commander)
        unit->SetRegenerateHealth(false);
    if (post)
    {
        unit->AI()->SetData(1, post);
        unit->SetObjectScale(unit->GetObjectScale() * (post == 1 ? 1.45f : 1.2f));
    }
    unit->setActive(true);
    return unit;
}

bool Reinforce(Map* map, unsigned side, unsigned count)
{
    Army& army = War.armies[side];
    float direction = side ? -1.0f : 1.0f;
    // Keep each survivor's name and slot across reinforcement waves.
    for (ObjectGuid& guid : army.slots)
        if (std::find(army.troops.begin(), army.troops.end(), guid) == army.troops.end())
            guid.Clear();
    unsigned first = army.nextSlot;
    for (unsigned i = 0; i < Limit && count; ++i)
    {
        unsigned slot = (first + i) % Limit;
        Role role = Formation[slot];
        if (!army.slots[slot].IsEmpty())
            continue;
        Position pos;
        if (!Ground(map, pos, army.base.GetPositionX() + direction * (76.0f - 4.0f * (slot / 8)),
            Y + (float(slot % 8) - 3.5f) * 3.5f, army.base.GetOrientation()))
            return false;
        Appearance look = PickLook(army, side, slot);
        uint32 entry = Entries[role][side];
        if (look.display && slot < SlotsPerSide / 2)
        {
            uint32 recruit = FirstRecruit + side * SlotsPerSide + slot * 2 + look.sex;
            CreatureTemplate const* info = sObjectMgr->GetCreatureTemplate(recruit);
            if (info && info->ScriptID && info->ScriptID == sObjectMgr->GetScriptId("npc_hillsbrad_field_war"))
                entry = recruit;
            else
                TC_LOG_ERROR("scripts", "Hillsbrad: missing or conflicting recruit {}, using {}", recruit, entry);
        }
        Creature* unit = Spawn(map, entry, pos, look);
        --count;
        army.nextSlot = (slot + 1) % Limit;
        if (!unit)
            return false;
        army.slots[slot] = unit->GetGUID();
        army.looks[slot] = look;
        army.troops.push_back(unit->GetGUID());
    }
    return true;
}

// Defenders and temporary reserves share cleanup/targeting with the field
// army but never consume marching slots or count towards siege pressure.
Creature* Station(Map* map, unsigned side, float forward, float lateral, unsigned kind)
{
    Army& army = War.armies[side];
    Position pos;
    if (!Ground(map, pos, army.base.GetPositionX() + (side ? -forward : forward),
        Y + lateral, army.base.GetOrientation()))
        return nullptr;
    Creature* c = Spawn(map, Entries[Warrior][side], pos, {}, kind);
    if (c)
        army.troops.push_back(c->GetGUID());
    return c;
}

bool MaintainPosts(Map* map, unsigned side)
{
    Army& army = War.armies[side];
    army.officers = army.guards = 0;
    for (unsigned i = 0; i < Defenders; ++i)
    {
        Post& post = army.posts[i];
        bool officer = i < Officers;
        Creature* c = post.guid.IsEmpty() ? nullptr : map->GetCreature(post.guid);
        if (!c || !c->IsAlive())
        {
            if (!post.guid.IsEmpty())
            {
                post.killedAt = War.remaining;
                post.guid.Clear();
            }
            if (post.killedAt && post.killedAt - War.remaining < (officer ? 180000u : 120000u))
                continue;
            unsigned column = i % 4;
            c = Station(map, side, officer ? 40.0f : (i < 8 ? 12.0f : -5.0f),
                (float(column) - 1.5f) * (officer ? 9.0f : 6.0f), officer ? 1 : 2);
            if (!c)
                return false;
            post.guid = c->GetGUID();
            post.killedAt = 0;
        }
        if (officer)
            ++army.officers;
        else
            ++army.guards;
    }
    return true;
}

bool UpdateSiege(Map* map, unsigned side, Creature* boss)
{
    Army& army = War.armies[side];
    army.attackers = 0;
    for (ObjectGuid guid : War.armies[1 - side].slots)
        if (!guid.IsEmpty())
            if (Creature* c = map->GetCreature(guid))
                if (c->IsAlive() && c->IsInWorld() && Inside(c) && !c->GetCharmerOrOwnerPlayerOrPlayerItself()
                    && boss->GetExactDist(*c) <= 25.0f)
                    ++army.attackers;

    bool wasOpen = army.siege.open;
    army.siege.Sample(!army.officers && army.guards <= 2 && army.attackers >= 5, War.remaining);
    if (wasOpen != army.siege.open)
    {
        if (army.siege.open)
            boss->RemoveUnitFlag(UNIT_FLAG_NON_ATTACKABLE);
        else
        {
            boss->SetUnitFlag(UNIT_FLAG_NON_ATTACKABLE);
            boss->CombatStop(true);
            army.threatAt = 0;
            War.lastHit.erase(army.leader);
        }
        Announce(map, std::string(side ? "호드" : "얼라이언스") +
            (army.siege.open ? " 사령관 보호 해제!" : " 사령관 보호 복구!"));
    }

    constexpr float thresholds[] = {75, 50, 25, 10};
    while (army.phase < 4 && boss->GetHealthPct() <= thresholds[army.phase])
    {
        ++army.phase;
        if (army.phase == 1 || army.phase == 3)
        {
            for (unsigned i = 0; i < 6; ++i)
                if (!Station(map, side, army.phase == 1 ? 6.0f : -9.0f, (float(i) - 2.5f) * 4.0f, 2))
                    return false;
        }
        else if (army.phase == 2)
        {
            boss->CastSpell(boss, ShieldWall, true);
            if (AreaReady(ThunderClap))
                boss->CastSpell(boss, ThunderClap, true);
        }
        else
            boss->CastSpell(boss, Enrage, true);
    }
    return true;
}

enum class Outcome { Cancel, Alliance, Horde, Draw };

struct Rank
{
    uint32 minimum;
    char const* name;
    uint32 honor, fragments, rp;
};

constexpr Rank Ranks[] = {
    { 350, "전쟁영웅", 1000, 5, 4500 },
    { 200, "백인대장", 500, 3, 2000 },
    { 100, "정예병", 300, 2, 1000 },
    { 30, "일반병", 100, 1, 500 }
};

void GrantItem(Player* p, uint32 entry, uint32 count)
{
    if (!count)
        return;
    ItemPosCountVec dest;
    // AddItem alone can report success after storing only a partial stack.
    if (p->CanStoreNewItem(NULL_BAG, NULL_SLOT, dest, entry, count) != EQUIP_ERR_OK ||
        !p->AddItem(entry, count))
        p->SendItemRetrievalMail(entry, count);
}

void Reward(Player* p, Contribution const& c, Rank const& rank, Outcome outcome)
{
    bool win = outcome == (p->GetTeamId() == 0 ? Outcome::Alliance : Outcome::Horde);
    bool draw = outcome == Outcome::Draw;
    uint32 account = p->GetSession()->GetAccountId();
    uint32 rp = std::min(5000u, rank.rp + (win ? 500u : draw ? 200u : 100u));
    uint32 runes = win ? 3 : draw ? 2 : 1;
    uint32 fragments = rank.fragments + (win ? 5 : draw ? 3 : 2);
    uint32 gem = win ? urand(56919, 56923) : 0;
    uint32 shards[5] = {};
    if (win)
        for (unsigned i = 0; i < 5; ++i)
            ++shards[urand(0, 4)];
    bool bag = win && urand(1, 1000) == 1;

    uint32 honor = p->GetHonorPoints(), arena = p->GetArenaPoints();
    uint32 honorCap = sWorld->getIntConfig(CONFIG_MAX_HONOR_POINTS);
    uint32 arenaCap = sWorld->getIntConfig(CONFIG_MAX_ARENA_POINTS);
    uint32 target = std::min(honorCap, win ? 75000u : honor + rank.honor + (draw ? 500u : 300u));
    auto trans = CharacterDatabase.BeginTransaction();
    if (target > honor)
        p->ModifyHonorPoints(target - honor, trans);
    if (win && arena < arenaCap)
        p->ModifyArenaPoints(std::min(100u, arenaCap - arena), trans);
    honor = p->GetHonorPoints() - honor;
    arena = p->GetArenaPoints() - arena;

    // Keep the account credit and its unique per-battle receipt together.
    trans->PAppend("INSERT INTO hillsbrad_war_rewards "
        "(battle_id,account_id,character_guid,result,score,active_ms,honor_gain,arena_gain,rp,runes,fragments,"
        "gem,shard_56924,shard_56925,shard_56926,shard_56927,shard_56928,bag) "
        "VALUES ({},{},{},{},{},{},{},{},{},{},{},{},{},{},{},{},{},{})",
        War.id, account, p->GetGUID().GetCounter(), win ? 1 : draw ? 2 : 0, c.points, c.activeMs,
        honor, arena, rp, runes, fragments, gem, shards[0], shards[1], shards[2], shards[3], shards[4], int(bag));
    trans->PAppend("UPDATE appdata.account_data SET reg_point = reg_point + {} WHERE id = {}", rp, account);
    CharacterDatabase.CommitTransaction(trans);

    GrantItem(p, 22484, runes);
    GrantItem(p, 56940, fragments);
    if (win)
    {
        GrantItem(p, gem, 1);
        for (unsigned i = 0; i < 5; ++i)
            GrantItem(p, 56924 + i, shards[i]);
        if (bag)
        {
            GrantItem(p, 23162, 1);
            std::string message = "[힐스브래드] " + std::string(p->GetName()) + "님이 광활한 여행자의 가방을 획득했습니다!";
            sWorld->SendGlobalText(message.c_str(), nullptr);
        }
    }
    ChatHandler(p->GetSession()).SendSysMessage(std::string("[힐스브래드] ") + rank.name +
        " | 기여도 " + std::to_string(c.points) + " | 명예 +" + std::to_string(honor) +
        " | 투기장 +" + std::to_string(arena) + " | RP +" + std::to_string(rp));
}

void Settle(Map* map, Outcome outcome)
{
    std::unordered_map<uint32, Player*> best;
    for (auto const& ref : map->GetPlayers())
    {
        Player* p = ref.GetSource();
        if (!Participant(p))
            continue;
        auto it = War.scores.find(p->GetGUID());
        if (it == War.scores.end() || it->second.activeMs < 60000 || it->second.points < 30)
            continue;
        Player*& selected = best[p->GetSession()->GetAccountId()];
        if (!selected || it->second.points > War.scores.at(selected->GetGUID()).points)
            selected = p;
    }
    for (auto const& pair : best)
    {
        Player* p = pair.second;
        Contribution const& c = War.scores.at(p->GetGUID());
        for (Rank const& rank : Ranks)
            if (c.points >= rank.minimum)
            {
                Reward(p, c, rank, outcome);
                break;
            }
    }
}

void Finish(Map* map, std::string const& result, Outcome outcome = Outcome::Cancel)
{
    if (War.running && outcome != Outcome::Cancel)
        Settle(map, outcome);
    War.running = false;
    for (Army& army : War.armies)
    {
        auto remove = [map](ObjectGuid guid)
        {
            if (!guid.IsEmpty())
                if (Creature* c = map->GetCreature(guid))
                    c->DespawnOrUnsummon();
        };
        remove(army.leader);
        for (ObjectGuid guid : army.troops)
            remove(guid);
    }
    War = Encounter{};
    Announce(map, result);
    if (outcome != Outcome::Cancel)
        sWorld->SendGlobalText(result.c_str(), nullptr);
}

void Start(Map* map)
{
    if (!CharacterDatabase.Query("SELECT EXISTS(SELECT 1 FROM hillsbrad_war_rewards LIMIT 1), "
        "EXISTS(SELECT id, reg_point FROM appdata.account_data LIMIT 1)"))
        return Announce(map, "진영전 시작 실패 - 보상 기록 및 RP 테이블을 확인하세요.");
    for (uint32 entry : { 22484u, 56940u, 23162u, 56919u, 56920u, 56921u, 56922u, 56923u,
                          56924u, 56925u, 56926u, 56927u, 56928u })
        if (!sObjectMgr->GetItemTemplate(entry))
            return Announce(map, "진영전 시작 실패 - 보상 아이템 누락 " + std::to_string(entry));
    War.id = std::chrono::duration_cast<std::chrono::microseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
    for (auto const& pair : Entries)
    {
        for (uint32 entry : pair)
        {
            CreatureTemplate const* info = sObjectMgr->GetCreatureTemplate(entry);
            if (!info || !info->ScriptID || info->ScriptID != sObjectMgr->GetScriptId("npc_hillsbrad_field_war"))
                return Announce(map, "진영전 시작 실패 - NPC " + std::to_string(entry) + " 템플릿과 스크립트 연결을 확인하세요.");
        }
    }
    if (!Ground(map, War.waypoint, X, Y + TowerBypass, 0.0f))
        return Finish(map, "진영전 시작 실패 - 중앙 경유지 높이 오류");
    for (unsigned side : { 0u, 1u })
    {
        Army& army = War.armies[side];
        if (!Ground(map, army.base, X + (side ? BaseOffset : -BaseOffset), Y, side ? 3.141593f : 0.0f))
            return Finish(map, "진영전 시작 실패 - HQ 높이 오류");
        Creature* c = Spawn(map, Entries[Commander][side], army.base);
        if (!c)
            return Finish(map, "진영전 시작 실패 - 사령관 소환 오류");
        army.leader = c->GetGUID();
        if (!MaintainPosts(map, side) || !Reinforce(map, side, Limit))
            return Finish(map, "진영전 시작 실패 - 병력 소환 오류");
    }
    War.running = true;
    Announce(map, "부관 4명과 근위병 6명 이상을 처치하고 아군 야전 병력 5명 이상을 적 사령관 25야드 안에 10초간 유지하세요.");
    sWorld->SendGlobalText("[힐스브래드] 진영전 시작! 부관 4명과 근위병 6명 이상 처치 후 적 사령관 25야드 내 아군 야전 병력 5명 이상을 10초간 유지하세요.", nullptr);
}

// Unix days shifted by nine hours: independent of the host timezone.
constexpr uint64 KstOffset = 9 * 3600, DaySeconds = 86400;
constexpr uint32 Opening = 18 * 3600, Closing = 22 * 3600;
struct DailySchedule
{
    uint64 day = 0;
    uint32 start = 0, notices = 0;
    bool started = false, loaded = false;
    uint32 poll = 0;

    bool Due(uint32 diff)
    {
        if (poll > diff) { poll -= diff; return false; }
        poll = 1000;
        uint64 now = std::chrono::duration_cast<std::chrono::seconds>(
            std::chrono::system_clock::now().time_since_epoch()).count() + KstOffset;
        uint64 today = now / DaySeconds;
        uint32 second = now % DaySeconds;
        if (!loaded || day != today)
        {
            loaded = false;
            CharacterDatabase.DirectExecute(("INSERT IGNORE INTO hillsbrad_war_schedule "
                "(kst_day,start_second) VALUES (" + std::to_string(today) + "," +
                std::to_string(urand(Opening / 60, Closing / 60) * 60) + ")").c_str());
            auto row = CharacterDatabase.PQuery("SELECT start_second,started,notices FROM hillsbrad_war_schedule WHERE kst_day={}", today);
            if (!row) { poll = 60000; return false; }
            day = today;
            start = row->Fetch()[0].GetUInt32();
            started = row->Fetch()[1].GetUInt32() != 0;
            notices = row->Fetch()[2].GetUInt32();
            loaded = true;
        }
        if (started || second > Closing || War.running)
            return false;
        if (second >= start)
            return true;
        constexpr uint32 lead[] = {1800,600,300,60};
        uint32 mask = notices;
        int latest = -1;
        for (unsigned i = 0; i < 4; ++i)
            if (start - second <= lead[i] && !(notices & (1u << i)))
            { mask |= 1u << i; latest = i; }
        if (latest >= 0)
        {
            CharacterDatabase.DirectExecute(("UPDATE hillsbrad_war_schedule SET notices=" +
                std::to_string(mask) + " WHERE kst_day=" + std::to_string(day)).c_str());
            notices = mask;
            std::string msg = "[힐스브래드] 진영전 시작까지 약 " +
                std::to_string((start - second + 59) / 60) + "분 남았습니다.";
            sWorld->SendGlobalText(msg.c_str(), nullptr);
            // Only the 30-minute notice uses the shared battlefield push category.
            // If the server missed that window, do not send a late push.
            if (latest == 0 && sConfigMgr->GetIntDefault("RealmID", 0) == 1)
                SendFcmCategory(3, "outdoor_pvp", "[힐스브래드] 야외전장 시작 안내", msg, 0);
        }
        return false;
    }

    bool Claim()
    {
        // Persist before spawning: a crash cannot reopen today's automatic battle.
        if (!CharacterDatabase.DirectExecuteAndCheckAffectedRows(
            ("UPDATE hillsbrad_war_schedule SET started=1 WHERE started=0 AND kst_day=" +
             std::to_string(day)).c_str(), 1))
        {
            loaded = false;
            return false;
        }
        started = true;
        return true;
    }
};
DailySchedule Schedule;

std::string TroopStatus(Map* map, Army const& army)
{
    unsigned counts[RoleCount] = {};
    for (ObjectGuid guid : army.troops)
        if (Creature* c = map->GetCreature(guid))
            ++counts[RoleOf(c->GetEntry())];
    return std::to_string(army.troops.size()) + " [부관 " + std::to_string(army.officers) +
        " 근위 " + std::to_string(army.guards) + " 적 진입 " + std::to_string(army.attackers) +
        "/5] (수비대 포함 전사 " + std::to_string(counts[Warrior]) +
        " 도적 " + std::to_string(counts[Rogue]) + " 사냥꾼 " + std::to_string(counts[Hunter]) +
        " 마법사 " + std::to_string(counts[Mage]) + " 사제 " + std::to_string(counts[Priest]) + ")";
}

class hillsbrad_war_world final : public WorldScript
{
public:
    hillsbrad_war_world() : WorldScript("hillsbrad_war_world") { }
    void OnStartup() override { Looks.Load(); }

    // World::Update invokes this after map workers have completed. This core
    // dispatches only the first WorldMapScript for each map id.
    void OnUpdate(uint32 diff) override
    {
        Request command;
        {
            std::lock_guard<std::mutex> lock(Control);
            command = Pending;
            Pending = Request::None;
        }
        bool automatic = Schedule.Due(diff) && command == Request::None;
        if (!War.running && command == Request::None && !automatic)
            return;
        Map* map = sMapMgr->FindMap(0, 0);
        if (!map && automatic)
            map = sMapMgr->CreateBaseMap(0);
        if (!map)
        {
            War = Encounter{};
            Publish("진영전 중단 - 동부 왕국 맵이 로드되지 않았습니다.");
            return;
        }
        if (command == Request::Stop)
        {
            if (War.running)
                Finish(map, "힐스브래드 진영전 GM 종료");
            else
                Publish("진행 중인 진영전이 없습니다.");
            return;
        }
        if ((command == Request::Start || automatic) && !War.running)
        {
            if (automatic && !Schedule.Claim())
                return;
            Start(map);
            return;
        }
        if (!War.running)
            return;

        War.remaining = War.remaining > diff ? War.remaining - diff : 0;
        War.wave = War.wave > diff ? War.wave - diff : 0;
        if (War.check > diff && War.remaining && War.wave)
        {
            War.check -= diff;
            return;
        }
        War.check = 1000;
        auto prune = [](BattleTimes& times, uint32 window)
        {
            for (auto it = times.begin(); it != times.end();)
            {
                if (it->second - War.remaining > window)
                    it = times.erase(it);
                else
                    ++it;
            }
        };
        prune(War.wounded, 15000);
        prune(War.lastHit, 3000);
        prune(War.lastHeal, HealerWindow);
        prune(War.lastStun, StunSpacing);
        Creature* a = map->GetCreature(War.armies[0].leader);
        Creature* h = map->GetCreature(War.armies[1].leader);
        if (!a || !h)
            return Finish(map, "진영전 중단 - 사령관 개체 유실");
        if (!a->IsAlive() || !h->IsAlive())
            return Finish(map, !a->IsAlive() && !h->IsAlive() ? "진영전 무승부 - 양측 사령관 전사" :
                a->IsAlive() ? "힐스브래드 진영전 얼라이언스 승리!" : "힐스브래드 진영전 호드 승리!",
                a->IsAlive() ? Outcome::Alliance : h->IsAlive() ? Outcome::Horde : Outcome::Draw);
        if (!War.remaining)
            return Finish(map, "힐스브래드 진영전 시간 종료 - 무승부", Outcome::Draw);

        for (unsigned side : { 0u, 1u })
        {
            auto& troops = War.armies[side].troops;
            troops.erase(std::remove_if(troops.begin(), troops.end(), [map](ObjectGuid guid)
            {
                Creature* c = map->GetCreature(guid);
                if (c && c->IsAlive())
                    return false;
                if (c)
                    c->DespawnOrUnsummon();
                return true;
            }), troops.end());
            if (!MaintainPosts(map, side) || !UpdateSiege(map, side, side ? h : a))
                return Finish(map, "진영전 중단 - 본진 수비대 소환 오류");
            if (!War.wave && !Reinforce(map, side, Reinforcements))
                return Finish(map, "진영전 중단 - 지원군 소환 오류");
        }
        if (!War.wave)
            War.wave = Wave;
        auto hqStatus = [](Creature* c)
        {
            return std::to_string(uint32(c->GetHealthPct())) +
                (c->HasUnitFlag(UNIT_FLAG_NON_ATTACKABLE) ? "% [보호]" : "% [교전 가능]");
        };
        Publish("얼라 HQ " + hqStatus(a) + " / 병력 " +
            TroopStatus(map, War.armies[0]) + " | 호드 HQ " +
            hqStatus(h) + " / 병력 " +
            TroopStatus(map, War.armies[1]) + " | 남은 시간 " +
            std::to_string(War.remaining / 1000) + "초");
    }
};

class hillsbrad_war_commands final : public CommandScript
{
public:
    hillsbrad_war_commands() : CommandScript("hillsbrad_war_commands") { }
    static bool Submit(ChatHandler* handler, Request command)
    {
        if (!handler->GetPlayer() || handler->GetPlayer()->GetMapId() != 0)
        {
            handler->SendSysMessage("동부 왕국에서 실행하세요.");
            return true;
        }
        std::lock_guard<std::mutex> lock(Control);
        if (Pending == Request::None || command == Request::Stop)
        {
            Pending = command;
            handler->SendSysMessage("진영전 요청 접수. .fieldwar status 로 결과를 확인하세요.");
        }
        else
            handler->SendSysMessage("이전 요청을 처리 중입니다.");
        return true;
    }
    static bool Begin(ChatHandler* h) { return Submit(h, Request::Start); }
    static bool Stop(ChatHandler* h) { return Submit(h, Request::Stop); }
    static bool Status(ChatHandler* h)
    {
        std::lock_guard<std::mutex> lock(Control);
        h->SendSysMessage(Report);
        return true;
    }
    ChatCommandTable GetCommands() const override
    {
        static ChatCommandTable actions =
        {
            { "start", Begin, rbac::RBAC_PERM_COMMAND_EVENT_START, Console::No },
            { "stop", Stop, rbac::RBAC_PERM_COMMAND_EVENT_STOP, Console::No },
            { "status", Status, rbac::RBAC_PERM_COMMAND_EVENT_INFO, Console::No }
        };
        static ChatCommandTable commands = { { "fieldwar", actions } };
        return commands;
    }
};
}

void AddSC_custom_hillsbrad_field_war()
{
    using namespace HillsbradWar;
    RegisterCreatureAI(npc_hillsbrad_field_war);
    RegisterSpellScript(spell_hillsbrad_field_area);
    new hillsbrad_combat();
    new hillsbrad_kills();
    new hillsbrad_war_world();
    new hillsbrad_war_commands();
}
