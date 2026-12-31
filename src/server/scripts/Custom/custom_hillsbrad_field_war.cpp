// Hillsbrad field war. All encounter state and world objects belong to map 0.
#include "ScriptMgr.h"
#include "Chat.h"
#include "Creature.h"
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
constexpr float Radius = 100.0f, BaseOffset = 80.0f, TowerBypass = 22.0f;
constexpr uint32 Duration = 1200000, Wave = 30000;
constexpr unsigned Initial = 6, Reinforcements = 3, Limit = 15;
constexpr uint32 Soldier[2] = { 917610, 917611 };
constexpr uint32 Commander[2] = { 917612, 917613 };
static_assert(BaseOffset < Radius && TowerBypass < Radius && Initial <= Limit);

enum class Request { None, Start, Stop };
std::mutex Control;
Request Pending = Request::None;
std::string Report = "힐스브래드 진영전 대기 중";

void Publish(std::string const& message)
{
    std::lock_guard<std::mutex> lock(Control);
    Report = message;
}

struct Army
{
    ObjectGuid leader;
    std::vector<ObjectGuid> troops;
    Position base;
};

struct Encounter
{
    bool running = false;
    uint32 remaining = Duration, wave = Wave, check = 0;
    Army armies[2];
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

struct npc_hillsbrad_field_war : CreatureAI
{
    explicit npc_hillsbrad_field_war(Creature* c) : CreatureAI(c),
        side(c->GetEntry() == Soldier[1] || c->GetEntry() == Commander[1]),
        leader(c->GetEntry() == Commander[side]) { }

    unsigned const side;
    bool const leader;
    bool passed = false;
    uint32 think = 0, retry = 0;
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

    void DamageTaken(Unit* attacker, uint32& damage, DamageEffectType, SpellInfo const*) override
    {
        if (me->GetMapId() != 0 || !War.running || !Inside(me) || !Enemy(attacker))
        {
            damage = 0;
            return;
        }
        if (attacker->GetCharmerOrOwnerPlayerOrPlayerItself())
            aggressor = attacker->GetGUID();
    }

    Unit* SelectEnemy()
    {
        Unit* best = nullptr;
        float range = leader ? 8.0f : 23.0f;
        auto consider = [&](Unit* candidate)
        {
            if (!candidate || !candidate->IsAlive() || !Inside(candidate))
                return;
            float distance = me->GetDistance(candidate);
            if (distance > range || (leader && !me->IsWithinMeleeRange(candidate)) ||
                !me->IsValidAttackTarget(candidate) || !me->IsWithinLOSInMap(candidate))
                return;
            best = candidate;
            range = distance;
        };
        if (!aggressor.IsEmpty())
            if (Unit* unit = ObjectAccessor::GetUnit(*me, aggressor))
                if (Enemy(unit))
                    consider(unit);
        if (best)
            return best;
        Army const& other = War.armies[1 - side];
        for (ObjectGuid guid : other.troops)
            consider(me->GetMap()->GetCreature(guid));
        consider(me->GetMap()->GetCreature(other.leader));
        return best;
    }

    void UpdateAI(uint32 diff) override
    {
        if (me->GetMapId() != 0 || !War.running || !me->IsAlive())
            return;
        retry = retry > diff ? retry - diff : 0;
        if (think > diff)
        {
            think -= diff;
            return;
        }
        think = 500;
        Unit* victim = me->GetVictim();
        if (victim && (!Inside(me) || !Enemy(victim) || me->GetDistance(victim) > 32.0f ||
            !me->IsValidAttackTarget(victim) || !me->IsWithinLOSInMap(victim) ||
            (leader && !me->IsWithinMeleeRange(victim))))
        {
            EnterEvadeMode(EVADE_REASON_NO_HOSTILES);
            victim = nullptr;
        }

        if (!victim && Inside(me))
        {
            if (Unit* target = SelectEnemy())
            {
                me->SetNoCallAssistance(true);
                if (me->Attack(target, true))
                {
                    me->GetMotionMaster()->Clear();
                    me->StopMoving();
                    if (!leader)
                        me->GetMotionMaster()->MoveChase(target);
                    victim = target;
                    retry = 0;
                }
            }
        }
        if (victim)
        {
            DoMeleeAttackIfReady();
            return;
        }

        if (me->IsInCombat())
            EnterEvadeMode(EVADE_REASON_NO_HOSTILES);
        if (leader)
        {
            if (me->GetExactDist2d(War.armies[side].base) > 2.0f && !retry)
            {
                me->GetMotionMaster()->MovePoint(3, War.armies[side].base);
                retry = 5000;
            }
            return;
        }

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

Creature* Spawn(Map* map, uint32 entry, Position const& pos)
{
    TempSummon* unit = map->SummonCreature(entry, pos);
    if (!unit)
        return nullptr;
    unit->SetTempSummonType(TEMPSUMMON_MANUAL_DESPAWN);
    unit->SetReactState(REACT_PASSIVE);
    unit->SetNoCallAssistance(true);
    unit->SetPvP(true);
    unit->SetWalk(false);
    unit->SetHomePosition(pos);
    unit->setActive(true);
    return unit;
}

bool Reinforce(Map* map, unsigned side, unsigned count)
{
    Army& army = War.armies[side];
    float direction = side ? -1.0f : 1.0f;
    for (unsigned i = 0; i < count && army.troops.size() < Limit; ++i)
    {
        Position pos;
        if (!Ground(map, pos, army.base.GetPositionX() + direction * (5.0f + 3.0f * (i / 3)),
            Y + (float(i % 3) - 1.0f) * 3.5f, army.base.GetOrientation()))
            return false;
        Creature* unit = Spawn(map, Soldier[side], pos);
        if (!unit)
            return false;
        army.troops.push_back(unit->GetGUID());
    }
    return true;
}

void Finish(Map* map, std::string const& result)
{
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
}

void Start(Map* map)
{
    for (uint32 entry : { Soldier[0], Soldier[1], Commander[0], Commander[1] })
    {
        CreatureTemplate const* info = sObjectMgr->GetCreatureTemplate(entry);
        if (!info || !info->ScriptID || info->ScriptID != sObjectMgr->GetScriptId("npc_hillsbrad_field_war"))
            return Announce(map, "진영전 시작 실패 - NPC 템플릿과 스크립트 연결을 확인하세요.");
    }
    if (!Ground(map, War.waypoint, X, Y + TowerBypass, 0.0f))
        return Finish(map, "진영전 시작 실패 - 중앙 경유지 높이 오류");
    for (unsigned side : { 0u, 1u })
    {
        Army& army = War.armies[side];
        if (!Ground(map, army.base, X + (side ? BaseOffset : -BaseOffset), Y, side ? 3.141593f : 0.0f))
            return Finish(map, "진영전 시작 실패 - HQ 높이 오류");
        Creature* c = Spawn(map, Commander[side], army.base);
        if (!c)
            return Finish(map, "진영전 시작 실패 - 사령관 소환 오류");
        army.leader = c->GetGUID();
        if (!Reinforce(map, side, Initial))
            return Finish(map, "진영전 시작 실패 - 병력 소환 오류");
    }
    War.running = true;
    Announce(map, "힐스브래드 진영전 시작! 상대 사령관을 처치하세요.");
}

class hillsbrad_war_world final : public WorldScript
{
public:
    hillsbrad_war_world() : WorldScript("hillsbrad_war_world") { }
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
        if (!War.running && command == Request::None)
            return;
        Map* map = sMapMgr->FindMap(0, 0);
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
        if (command == Request::Start && !War.running)
        {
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
        Creature* a = map->GetCreature(War.armies[0].leader);
        Creature* h = map->GetCreature(War.armies[1].leader);
        if (!a || !h)
            return Finish(map, "진영전 중단 - 사령관 개체 유실");
        if (!a->IsAlive() || !h->IsAlive())
            return Finish(map, !a->IsAlive() && !h->IsAlive() ? "진영전 무승부 - 양측 사령관 전사" :
                a->IsAlive() ? "힐스브래드 진영전 얼라이언스 승리!" : "힐스브래드 진영전 호드 승리!");
        if (!War.remaining)
            return Finish(map, "힐스브래드 진영전 시간 종료 - 무승부");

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
            if (!War.wave && !Reinforce(map, side, Reinforcements))
                return Finish(map, "진영전 중단 - 지원군 소환 오류");
        }
        if (!War.wave)
            War.wave = Wave;
        Publish("얼라 HQ " + std::to_string(uint32(a->GetHealthPct())) + "% / 병력 " +
            std::to_string(War.armies[0].troops.size()) + " | 호드 HQ " +
            std::to_string(uint32(h->GetHealthPct())) + "% / 병력 " +
            std::to_string(War.armies[1].troops.size()) + " | 남은 시간 " +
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
    new hillsbrad_war_world();
    new hillsbrad_war_commands();
}
