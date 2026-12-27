/*
 * This file is part of the TrinityCore Project. See AUTHORS file for Copyright information
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License as published by the
 * Free Software Foundation; either version 2 of the License, or (at your
 * option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 * FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for
 * more details.
 *
 * You should have received a copy of the GNU General Public License along
 * with this program. If not, see <http://www.gnu.org/licenses/>.
 */

/* ScriptData
SDName: Stormwind_City
SD%Complete: 100
SDComment: Quest support: 1640, 1447, 434.
SDCategory: Stormwind City
EndScriptData */

/* ContentData
npc_tyrion
npc_tyrion_spybot
npc_marzon_silent_blade
npc_lord_gregor_lescovar
EndContentData */

#include "ScriptMgr.h"
#include "DBCStores.h"
#include "Map.h"
#include "GameObject.h"
#include "GameObjectAI.h"
#include "MotionMaster.h"
#include "ObjectMgr.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "QuestDef.h"
#include "ScriptedEscortAI.h"
#include "ScriptedGossip.h"
#include "TemporarySummon.h"
#include "WorldSession.h"

/*######
## npc_lord_gregor_lescovar
######*/

enum LordGregorLescovar
{
    SAY_GUARD_2         = 0,
    SAY_LESCOVAR_2      = 0,
    SAY_LESCOVAR_3      = 1,
    SAY_LESCOVAR_4      = 2,
    SAY_MARZON_1        = 0,
    SAY_MARZON_2        = 1,
    SAY_TYRION_2        = 1,

    NPC_STORMWIND_ROYAL = 1756,
    NPC_MARZON_BLADE    = 1755,
    NPC_TYRION          = 7766,

    QUEST_THE_ATTACK    = 434
};

class npc_lord_gregor_lescovar : public CreatureScript
{
public:
    npc_lord_gregor_lescovar() : CreatureScript("npc_lord_gregor_lescovar") { }

    CreatureAI* GetAI(Creature* creature) const override
    {
        return new npc_lord_gregor_lescovarAI(creature);
    }

    struct npc_lord_gregor_lescovarAI : public EscortAI
    {
        npc_lord_gregor_lescovarAI(Creature* creature) : EscortAI(creature)
        {
            Initialize();
        }

        void Initialize()
        {
            uiTimer = 0;
            uiPhase = 0;

            MarzonGUID.Clear();
        }

        uint32 uiTimer;
        uint32 uiPhase;

        ObjectGuid MarzonGUID;

        void Reset() override
        {
            Initialize();
        }

        void EnterEvadeMode(EvadeReason /*why*/) override
        {
            me->DisappearAndDie();

            if (Creature* pMarzon = ObjectAccessor::GetCreature(*me, MarzonGUID))
            {
                if (pMarzon->IsAlive())
                    pMarzon->DisappearAndDie();
            }
        }

        void JustEngagedWith(Unit* who) override
        {
            if (Creature* pMarzon = ObjectAccessor::GetCreature(*me, MarzonGUID))
            {
                if (pMarzon->IsAlive() && !pMarzon->IsInCombat())
                    pMarzon->AI()->AttackStart(who);
            }
        }

        void WaypointReached(uint32 waypointId, uint32 /*pathId*/) override
        {
            switch (waypointId)
            {
                case 14:
                    SetEscortPaused(true);
                    Talk(SAY_LESCOVAR_2);
                    uiTimer = 3000;
                    uiPhase = 1;
                    break;
                case 16:
                    SetEscortPaused(true);
                    if (Creature* pMarzon = me->SummonCreature(NPC_MARZON_BLADE, -8411.360352f, 480.069733f, 123.760895f, 4.941504f, TEMPSUMMON_CORPSE_TIMED_DESPAWN, 1s))
                    {
                        pMarzon->GetMotionMaster()->MovePoint(0, -8408.000977f, 468.611450f, 123.759903f);
                        MarzonGUID = pMarzon->GetGUID();
                    }
                    uiTimer = 2000;
                    uiPhase = 4;
                    break;
            }
        }
        //TO-DO: We don't have movemaps, also we can't make 2 npcs walks to one point propperly (and we can not use escort ai, because they are 2 different spawns and with same entry), because of it we make them, disappear.
        void DoGuardsDisappearAndDie()
        {
            std::list<Creature*> GuardList;
            me->GetCreatureListWithEntryInGrid(GuardList, NPC_STORMWIND_ROYAL, 8.0f);
            if (!GuardList.empty())
            {
                for (std::list<Creature*>::const_iterator itr = GuardList.begin(); itr != GuardList.end(); ++itr)
                {
                    if (Creature* pGuard = *itr)
                        pGuard->DisappearAndDie();
                }
            }
        }

        void UpdateAI(uint32 uiDiff) override
        {
            if (uiPhase)
            {
                if (uiTimer <= uiDiff)
                {
                    switch (uiPhase)
                    {
                        case 1:
                            if (Creature* pGuard = me->FindNearestCreature(NPC_STORMWIND_ROYAL, 8.0f, true))
                                pGuard->AI()->Talk(SAY_GUARD_2);
                            uiTimer = 3000;
                            uiPhase = 2;
                            break;
                        case 2:
                            DoGuardsDisappearAndDie();
                            uiTimer = 2000;
                            uiPhase = 3;
                            break;
                        case 3:
                            SetEscortPaused(false);
                            uiTimer = 0;
                            uiPhase = 0;
                            break;
                        case 4:
                            Talk(SAY_LESCOVAR_3);
                            uiTimer = 0;
                            uiPhase = 0;
                            break;
                        case 5:
                            if (Creature* pMarzon = ObjectAccessor::GetCreature(*me, MarzonGUID))
                                pMarzon->AI()->Talk(SAY_MARZON_1);
                            uiTimer = 3000;
                            uiPhase = 6;
                            break;
                        case 6:
                            Talk(SAY_LESCOVAR_4);
                            if (Player* player = GetPlayerForEscort())
                                player->AreaExploredOrEventHappens(QUEST_THE_ATTACK);
                            uiTimer = 2000;
                            uiPhase = 7;
                            break;
                        case 7:
                            if (Creature* pTyrion = me->FindNearestCreature(NPC_TYRION, 20.0f, true))
                                pTyrion->AI()->Talk(SAY_TYRION_2);
                            if (Creature* pMarzon = ObjectAccessor::GetCreature(*me, MarzonGUID))
                                pMarzon->SetFaction(FACTION_MONSTER);
                            me->SetFaction(FACTION_MONSTER);
                            uiTimer = 0;
                            uiPhase = 0;
                            break;
                    }
                } else uiTimer -= uiDiff;
            }
            EscortAI::UpdateAI(uiDiff);

            if (!UpdateVictim())
                return;

            DoMeleeAttackIfReady();
        }
    };
};

/*######
## npc_marzon_silent_blade
######*/

class npc_marzon_silent_blade : public CreatureScript
{
public:
    npc_marzon_silent_blade() : CreatureScript("npc_marzon_silent_blade") { }

    CreatureAI* GetAI(Creature* creature) const override
    {
        return new npc_marzon_silent_bladeAI(creature);
    }

    struct npc_marzon_silent_bladeAI : public ScriptedAI
    {
        npc_marzon_silent_bladeAI(Creature* creature) : ScriptedAI(creature)
        {
            me->SetWalk(true);
        }

        void Reset() override
        {
            me->RestoreFaction();
        }

        void JustEngagedWith(Unit* who) override
        {
            Talk(SAY_MARZON_2);

            if (me->IsSummon())
            {
                if (Unit* summoner = me->ToTempSummon()->GetSummonerUnit())
                {
                    if (summoner->GetTypeId() == TYPEID_UNIT && summoner->IsAlive() && !summoner->IsInCombat())
                        summoner->ToCreature()->AI()->AttackStart(who);
                }
            }
        }

        void EnterEvadeMode(EvadeReason /*why*/) override
        {
            me->DisappearAndDie();

            if (me->IsSummon())
            {
                if (Unit* summoner = me->ToTempSummon()->GetSummonerUnit())
                {
                    if (summoner->GetTypeId() == TYPEID_UNIT && summoner->IsAlive())
                        summoner->ToCreature()->DisappearAndDie();
                }
            }
        }

        void MovementInform(uint32 uiType, uint32 /*uiId*/) override
        {
            if (uiType != POINT_MOTION_TYPE)
                return;

            if (me->IsSummon())
            {
                Unit* summoner = me->ToTempSummon()->GetSummonerUnit();
                if (summoner && summoner->GetTypeId() == TYPEID_UNIT && summoner->IsAIEnabled())
                {
                    npc_lord_gregor_lescovar::npc_lord_gregor_lescovarAI* ai =
                        CAST_AI(npc_lord_gregor_lescovar::npc_lord_gregor_lescovarAI, summoner->GetAI());
                    if (ai)
                    {
                        ai->uiTimer = 2000;
                        ai->uiPhase = 5;
                    }
                    //me->ChangeOrient(0.0f, summoner);
                }
            }
        }

        void UpdateAI(uint32 /*diff*/) override
        {
            if (!UpdateVictim())
                return;

            DoMeleeAttackIfReady();
        }
    };
};

/*######
## npc_tyrion_spybot
######*/

enum TyrionSpybot
{
    SAY_QUEST_ACCEPT_ATTACK  = 0,
    SAY_SPYBOT_1             = 1,
    SAY_SPYBOT_2             = 2,
    SAY_SPYBOT_3             = 3,
    SAY_SPYBOT_4             = 4,
    SAY_TYRION_1             = 0,
    SAY_GUARD_1              = 1,
    SAY_LESCOVAR_1           = 3,

    NPC_PRIESTESS_TYRIONA    = 7779,
    NPC_LORD_GREGOR_LESCOVAR = 1754,
};

static constexpr uint32 PATH_ESCORT_LESCOVAR = 14034;

class npc_tyrion_spybot : public CreatureScript
{
public:
    npc_tyrion_spybot() : CreatureScript("npc_tyrion_spybot") { }

    CreatureAI* GetAI(Creature* creature) const override
    {
        return new npc_tyrion_spybotAI(creature);
    }

    struct npc_tyrion_spybotAI : public EscortAI
    {
        npc_tyrion_spybotAI(Creature* creature) : EscortAI(creature)
        {
            Initialize();
        }

        void Initialize()
        {
            uiTimer = 0;
            uiPhase = 0;
        }

        uint32 uiTimer;
        uint32 uiPhase;

        void Reset() override
        {
            Initialize();
        }

        void WaypointReached(uint32 waypointId, uint32 /*pathId*/) override
        {
            switch (waypointId)
            {
                case 1:
                    SetEscortPaused(true);
                    uiTimer = 2000;
                    uiPhase = 1;
                    break;
                case 5:
                    SetEscortPaused(true);
                    Talk(SAY_SPYBOT_1);
                    uiTimer = 2000;
                    uiPhase = 5;
                    break;
                case 17:
                    SetEscortPaused(true);
                    Talk(SAY_SPYBOT_3);
                    uiTimer = 3000;
                    uiPhase = 8;
                    break;
            }
        }

        void UpdateAI(uint32 uiDiff) override
        {
            if (uiPhase)
            {
                if (uiTimer <= uiDiff)
                {
                    switch (uiPhase)
                    {
                        case 1:
                            Talk(SAY_QUEST_ACCEPT_ATTACK);
                            uiTimer = 3000;
                            uiPhase = 2;
                            break;
                        case 2:
                            if (Creature* pTyrion = me->FindNearestCreature(NPC_TYRION, 10.0f))
                            {
                                if (Player* player = GetPlayerForEscort())
                                    pTyrion->AI()->Talk(SAY_TYRION_1, player);
                            }
                            uiTimer = 3000;
                            uiPhase = 3;
                            break;
                        case 3:
                            me->UpdateEntry(NPC_PRIESTESS_TYRIONA);
                            uiTimer = 2000;
                            uiPhase = 4;
                            break;
                        case 4:
                           SetEscortPaused(false);
                           uiPhase = 0;
                           uiTimer = 0;
                           break;
                        case 5:
                            if (Creature* pGuard = me->FindNearestCreature(NPC_STORMWIND_ROYAL, 10.0f, true))
                                pGuard->AI()->Talk(SAY_GUARD_1);
                            uiTimer = 3000;
                            uiPhase = 6;
                            break;
                        case 6:
                            Talk(SAY_SPYBOT_2);
                            uiTimer = 3000;
                            uiPhase = 7;
                            break;
                        case 7:
                            SetEscortPaused(false);
                            uiTimer = 0;
                            uiPhase = 0;
                            break;
                        case 8:
                            if (Creature* pLescovar = me->FindNearestCreature(NPC_LORD_GREGOR_LESCOVAR, 10.0f))
                                pLescovar->AI()->Talk(SAY_LESCOVAR_1);
                            uiTimer = 3000;
                            uiPhase = 9;
                            break;
                        case 9:
                            Talk(SAY_SPYBOT_4);
                            uiTimer = 3000;
                            uiPhase = 10;
                            break;
                        case 10:
                            if (Creature* pLescovar = me->FindNearestCreature(NPC_LORD_GREGOR_LESCOVAR, 10.0f))
                            {
                                if (Player* player = GetPlayerForEscort())
                                {
                                    if (EscortAI* ai = CAST_AI(EscortAI, pLescovar->AI()))
                                    {
                                        ai->LoadPath(PATH_ESCORT_LESCOVAR);
                                        ai->Start(false, player->GetGUID());
                                        ai->SetMaxPlayerDistance(200.0f);
                                    }
                                }
                            }
                            me->DisappearAndDie();
                            uiTimer = 0;
                            uiPhase = 0;
                            break;
                    }
                } else uiTimer -= uiDiff;
            }
            EscortAI::UpdateAI(uiDiff);

            if (!UpdateVictim())
                return;

            DoMeleeAttackIfReady();
        }
    };
};

/*######
## npc_tyrion
######*/

enum Tyrion
{
    NPC_TYRION_SPYBOT = 8856
};

static constexpr uint32 PATH_ESCORT_TYRION_SPYBOT = 70850;

class npc_tyrion : public CreatureScript
{
public:
    npc_tyrion() : CreatureScript("npc_tyrion") { }

    struct npc_tyrionAI : ScriptedAI
    {
        npc_tyrionAI(Creature* creature) : ScriptedAI(creature) { }

        void OnQuestAccept(Player* player, Quest const* quest) override
        {
            if (quest->GetQuestId() == QUEST_THE_ATTACK)
            {
                if (Creature* spybot = me->FindNearestCreature(NPC_TYRION_SPYBOT, 5.0f, true))
                {
                    if (EscortAI* ai = CAST_AI(EscortAI, spybot->AI()))
                    {
                        ai->LoadPath(PATH_ESCORT_TYRION_SPYBOT);
                        ai->Start(false, player->GetGUID());
                        ai->SetMaxPlayerDistance(200.0f);
                    }
                }
            }
        }
    };

    CreatureAI* GetAI(Creature* creature) const override
    {
        return new npc_tyrionAI(creature);
    }
};

// Fate, Up Against Your Will. Keep the public quest NPC in normal Stormwind.
namespace
{
    constexpr uint32 FatePortal = 913369;
    constexpr uint32 FatePhase = 60815;
    constexpr uint32 FateOrgrimmar = 1637;

    constexpr uint32 KillingTime = 13371;
    constexpr uint32 Broll = 32376;
    constexpr uint32 Tirisfal = 85;

    bool HasKillingTime(Player const* player)
    {
        QuestStatus status = player->GetQuestStatus(KillingTime);
        return player->GetTeam() == ALLIANCE && (status == QUEST_STATUS_INCOMPLETE || status == QUEST_STATUS_COMPLETE);
    }

    constexpr uint32 SiegeQuest = 13377;

    bool AtRallyStage(Player const* player)
    {
        if (player->GetTeam() != ALLIANCE || player->GetQuestRewardStatus(SiegeQuest))
            return false;

        QuestStatus const status = player->GetQuestStatus(SiegeQuest);
        return status == QUEST_STATUS_INCOMPLETE || status == QUEST_STATUS_COMPLETE ||
            HasKillingTime(player) || player->GetQuestRewardStatus(KillingTime);
    }

    bool RestoreBattlePhase(Player* player, uint32 zone)
    {
        if (!player->IsInWorld() || player->GetMapId() != 0 || (zone != Tirisfal && zone != 1497) ||
            !AtRallyStage(player))
            return false;

        // GM mode keeps its visibility override. Disabling it rebuilds the mask from auras.
        if (!player->HasAura(FatePhase) && (player->GetPhaseMask() == 1 ||
            player->GetPhaseMask() == 128 || player->IsGameMaster()))
            player->AddAura(FatePhase, player);
        return player->HasAura(FatePhase);
    }

    bool RallyPoint(Map* map, Position& pos, float offset = 0.0f)
    {
        // Tirisfal Glades 50.0, 68.6. Resolve height from this realm's terrain.
        float x = 50.0f, y = 68.6f;
        Zone2MapCoordinates(x, y, Tirisfal);
        if (map->GetId() != 0 || x < 1700.0f || x > 1850.0f || y < 700.0f || y > 850.0f)
            return false;

        x += offset;
        float z = map->GetHeight(x, y, 150.0f, true, 200.0f);
        if (!(z > -20.0f && z < 120.0f) || map->GetZoneId(128, x, y, z + 1.0f) != Tirisfal)
            return false;
        pos.Relocate(x, y, z + 0.5f, 3.14159f);
        return true;
    }

    constexpr uint32 SiegeKing = 32401;
    constexpr uint32 SiegeMage = 32402;
    constexpr uint32 SiegeGuard = 32391;
    constexpr uint32 SiegeBoss = 31530;

    // Faranell's normal-world spawn marks the lower Apothecarium floor.
    // Copy only its position; never modify or load the normal-phase creature.
    bool Apothecarium(Position& out)
    {
        static Position const anchor = []() -> Position
        {
            for (auto const& pair : sObjectMgr->GetAllCreatureData())
            {
                auto const& data = pair.second;
                if (data.id == 2055 && data.mapId == 0 && data.spawnPoint.GetPositionZ() < 0.0f &&
                    data.spawnPoint.GetPositionX() > 1200.0f && data.spawnPoint.GetPositionX() < 1900.0f &&
                    data.spawnPoint.GetPositionY() > 0.0f && data.spawnPoint.GetPositionY() < 700.0f)
                    return data.spawnPoint;
            }
            return {};
        }();
        out = anchor;
        return anchor.GetPositionX() > 0.0f;
    }

    bool OnSiege(Player const* player)
    {
        return player->GetTeam() == ALLIANCE && player->GetQuestStatus(SiegeQuest) == QUEST_STATUS_INCOMPLETE;
    }

    bool ReturnFromSiege(Player* player)
    {
        if (!player->IsAlive() || player->IsBeingTeleported() || player->IsInCombat() || player->GetVehicle())
            return false;
        return player->TeleportTo(0, -8445.0f, 335.0f, 122.58f, 5.29f);
    }

    struct RallyCommander : ScriptedAI
    {
        explicit RallyCommander(Creature* c) : ScriptedAI(c) { }

        bool OnGossipHello(Player* player) override
        {
            if (!OnSiege(player) && player->GetQuestStatus(SiegeQuest) != QUEST_STATUS_COMPLETE)
                return false;

            ClearGossipMenuFor(player);
            if (OnSiege(player))
                AddGossipItemFor(player, GOSSIP_ICON_CHAT, "공격 준비가 됐습니다. 국왕 폐하와 합류하겠습니다.", GOSSIP_SENDER_MAIN, GOSSIP_ACTION_INFO_DEF);
            AddGossipItemFor(player, GOSSIP_ICON_CHAT, "스톰윈드 왕궁으로 돌아가겠습니다.", GOSSIP_SENDER_MAIN, GOSSIP_ACTION_INFO_DEF + 1);
            SendGossipMenuFor(player, player->GetGossipTextId(me), me->GetGUID());
            return true;
        }

        bool OnGossipSelect(Player* player, uint32, uint32 listId) override
        {
            uint32 action = GetGossipActionFor(player, listId);
            CloseGossipMenuFor(player);
            if (player->GetTeam() != ALLIANCE || !player->HasAura(FatePhase) || player->GetPhaseMask() != 128)
                return true;
            if (action == GOSSIP_ACTION_INFO_DEF + 1 && (OnSiege(player) || player->GetQuestStatus(SiegeQuest) == QUEST_STATUS_COMPLETE))
            {
                ReturnFromSiege(player);
                return true;
            }
            if (action != GOSSIP_ACTION_INFO_DEF || !OnSiege(player))
                return true;
            if (!player->IsAlive() || player->IsInCombat() || player->IsBeingTeleported() || player->IsInFlight() || player->GetVehicle())
            {
                me->Whisper("전투나 탑승을 끝내고 다시 말을 걸어 주시오.", LANG_UNIVERSAL, player);
                return true;
            }

            Position pos;
            if (!Apothecarium(pos) || !sObjectMgr->GetCreatureTemplate(SiegeKing) ||
                !sObjectMgr->GetCreatureTemplate(SiegeMage) || !sObjectMgr->GetCreatureTemplate(SiegeGuard) ||
                !sObjectMgr->GetCreatureTemplate(SiegeBoss))
            {
                player->GetSession()->SendNotification("실험실 좌표 또는 작전 NPC 데이터가 없습니다. 2055, 32401, 32402, 32391, 31530을 확인하세요.");
                return true;
            }
            me->Whisper("선발대가 하수도를 돌파했소. 제이나가 열어 둔 길로 실험실에 진입하시오!", LANG_UNIVERSAL, player);
            if (!player->TeleportTo(0, pos.GetPositionX(), pos.GetPositionY(), pos.GetPositionZ() + 0.4f, pos.GetOrientation()))
                player->GetSession()->SendNotification("언더시티 진입에 실패했습니다. 다시 시도하세요.");
            return true;
        }
    };

    struct SiegeEnemy : ScriptedAI
    {
        explicit SiegeEnemy(Creature* c) : ScriptedAI(c) { }

        void DamageDealt(Unit*, uint32& damage, DamageEffectType) override
        {
            uint32 cap = me->GetEntry() == SiegeBoss ? 480 : 220;
            if (damage > cap)
                damage = cap;
        }

        void DamageTaken(Unit* attacker, uint32& damage, DamageEffectType, SpellInfo const*) override
        {
            if (!attacker || !me->IsAlive())
                return;
            if (Player* source = attacker->GetCharmerOrOwnerPlayerOrPlayerItself())
            {
                if (source->GetGUID() != me->GetPrivateObjectOwner())
                    damage = 0;
            }
            else if (damage >= me->GetHealth() && me->GetHealth() > 0)
                damage = me->GetHealth() - 1;
        }

        void UpdateAI(uint32 diff) override
        {
            if (!UpdateVictim())
                return;
            if (me->GetEntry() == SiegeBoss)
            {
                if (_poison <= diff)
                {
                    _poison = 8000;
                    DoCastVictim(744);
                }
                else
                    _poison -= diff;
            }
            DoMeleeAttackIfReady();
        }

    private:
        uint32 _poison = 4500;
    };

    struct SiegeLeader : ScriptedAI
    {
        explicit SiegeLeader(Creature* c) : ScriptedAI(c) { }

        void DamageDealt(Unit*, uint32& damage, DamageEffectType) override
        {
            if (damage > 350)
                damage = 350;
        }

        void SummonedCreatureDies(Creature* victim, Unit*) override
        {
            if (victim->GetGUID() == _enemy)
            {
                _enemy.Clear();
                ++_stage;
                _delay = 2500;
            }
        }

        void Finish()
        {
            for (ObjectGuid guid : { _enemy, _mage })
                if (!guid.IsEmpty())
                    if (Creature* c = ObjectAccessor::GetCreature(*me, guid))
                        c->DespawnOrUnsummon();
            me->DespawnOrUnsummon();
        }

        void UpdateAI(uint32 diff) override
        {
            if (_delay > diff)
            {
                _delay -= diff;
                return;
            }
            _delay = 1000;
            Player* player = ObjectAccessor::GetPlayer(*me, me->GetPrivateObjectOwner());
            if (!player || !player->IsAlive() || !player->HasAura(FatePhase) ||
                !me->IsWithinDistInMap(player, 55.0f))
            {
                Finish();
                return;
            }

            if (++_ticks > 900)
            {
                RallyRetreat(player);
                Finish();
                return;
            }
            if (_stage == 4 || (_stage != 3 && player->GetQuestStatus(SiegeQuest) == QUEST_STATUS_COMPLETE))
            {
                if (player->GetQuestStatus(SiegeQuest) == QUEST_STATUS_COMPLETE && ReturnFromSiege(player))
                    Finish();
                else if (player->GetQuestStatus(SiegeQuest) != QUEST_STATUS_COMPLETE)
                    Finish();
                return;
            }
            if (!OnSiege(player) && !(_stage == 3 && player->GetQuestStatus(SiegeQuest) == QUEST_STATUS_COMPLETE))
            {
                RallyRetreat(player);
                Finish();
                return;
            }

            if (_stage == 3)
            {
                // Some world databases represent this event by one proxy kill.
                if (Quest const* quest = sObjectMgr->GetQuestTemplate(SiegeQuest); quest && OnSiege(player))
                {
                    int32 credit = quest->RequiredNpcOrGo[0];
                    if (credit > 0 && quest->RequiredNpcOrGoCount[0] == 1 &&
                        !quest->RequiredNpcOrGo[1] && !quest->RequiredNpcOrGo[2] && !quest->RequiredNpcOrGo[3] &&
                        !player->GetReqKillOrCastCurrentCount(SiegeQuest, credit))
                        player->KilledMonsterCredit(uint32(credit));
                }
                if (OnSiege(player))
                    player->AreaExploredOrEventHappens(SiegeQuest);
                if (player->GetQuestStatus(SiegeQuest) != QUEST_STATUS_COMPLETE)
                {
                    player->GetSession()->SendNotification("퓨트리스 처치 후 퀘스트 목표를 확인하세요. 브롤에게 돌아갑니다.");
                    RallyRetreat(player);
                    Finish();
                    return;
                }
                me->Whisper("퓨트리스가 쓰러졌다. 왕궁으로 돌아가자. 그곳에서 내게 보고하라.", LANG_UNIVERSAL, player);
                _stage = 4;
                _delay = 5000;
                return;
            }

            if (_mage.IsEmpty())
            {
                TempSummon* mage = me->SummonCreature(SiegeMage, me->GetFirstCollisionPosition(2.0f, 1.57f),
                    TEMPSUMMON_TIMED_DESPAWN, 16min, 0, 0, player->GetGUID());
                if (!mage)
                {
                    RallyRetreat(player);
                    Finish();
                    return;
                }
                mage->SetFaction(FACTION_FRIENDLY);
                mage->SetReactState(REACT_PASSIVE);
                mage->SetImmuneToAll(true);
                mage->ReplaceAllNpcFlags(UNIT_NPC_FLAG_NONE);
                _mage = mage->GetGUID();
                me->Whisper("실험실을 장악하라! 내가 앞을 막을 테니 놈들을 쓰러뜨려라!", LANG_UNIVERSAL, player);
                _delay = 3000;
                return;
            }

            if (!_enemy.IsEmpty())
            {
                Creature* foe = ObjectAccessor::GetCreature(*me, _enemy);
                if (!foe || !me->IsWithinDistInMap(foe, 60.0f))
                {
                    RallyRetreat(player);
                    Finish();
                    return;
                }
                if (foe->IsAlive() && _ticks % 4 == 0 && foe->GetHealth() > 500)
                    if (Creature* mage = ObjectAccessor::GetCreature(*me, _mage))
                        mage->CastSpell(foe, 8407, true);
                if (foe->IsAlive() && me->GetVictim() == foe && me->IsWithinMeleeRange(foe))
                    DoMeleeAttackIfReady();
                return;
            }

            bool boss = _stage == 2;
            TempSummon* foe = me->SummonCreature(boss ? SiegeBoss : SiegeGuard,
                me->GetFirstCollisionPosition(4.0f, _stage == 1 ? 1.0f : 0.0f),
                TEMPSUMMON_TIMED_OR_DEAD_DESPAWN, 10min, 0, 0, player->GetGUID());
            if (!foe)
            {
                RallyRetreat(player);
                Finish();
                return;
            }
            _enemy = foe->GetGUID();
            foe->AIM_Initialize(new SiegeEnemy(foe));
            foe->SetFaction(14);
            foe->ReplaceAllNpcFlags(UNIT_NPC_FLAG_NONE);
            foe->SetImmuneToAll(false);
            foe->RemoveUnitFlag(UNIT_FLAG_NON_ATTACKABLE);
            foe->RemoveUnitFlag(UNIT_FLAG_UNINTERACTIBLE);
            foe->RemoveUnitFlag(UNIT_FLAG_PACIFIED);
            foe->RemoveUnitFlag(UNIT_FLAG_NON_ATTACKABLE_2);
            foe->SetReactState(REACT_DEFENSIVE);
            foe->SetLevel(player->GetLevel());
            foe->SetMaxHealth(boss ? 36000 : 8000);
            foe->SetFullHealth();
            foe->ResetPlayerDamageReq();
            foe->SetRegenerateHealth(false);
            foe->SetLootMode(0);
            foe->SetDisableReputationGain(true);
            if (boss)
                foe->Whisper("늦었군. 너희도 내 역병의 표본이 될 것이다!", LANG_UNIVERSAL, player);
            foe->AI()->AttackStart(player);
            me->Attack(foe, true);
        }

    private:
        static void RallyRetreat(Player* player)
        {
            Position pos;
            if (RallyPoint(player->GetMap(), pos))
                player->TeleportTo(0, pos.GetPositionX(), pos.GetPositionY(), pos.GetPositionZ(), 0.0f);
        }

        ObjectGuid _mage;
        ObjectGuid _enemy;
        uint32 _ticks = 0;
        uint32 _delay = 1500;
        uint8 _stage = 0;
    };

    void JoinSiege(Player* player)
    {
        if (!player->IsInWorld() || !player->IsAlive() || player->GetMapId() != 0 ||
            player->GetTeam() != ALLIANCE || player->IsBeingTeleported())
            return;
        Position room;
        if ((!OnSiege(player) && player->GetQuestStatus(SiegeQuest) != QUEST_STATUS_COMPLETE) ||
            !Apothecarium(room) || !player->IsWithinDist3d(&room, 55.0f))
            return;
        if (!player->HasAura(FatePhase) || player->GetPhaseMask() != 128)
            return;

        FindCreatureOptions options;
        options.CreatureId = SiegeKing;
        options.PrivateObjectOwnerGuid = player->GetGUID();
        options.IsAlive = true;
        if (player->FindNearestCreatureWithOptions(70.0f, options))
            return;
        if (player->GetQuestStatus(SiegeQuest) == QUEST_STATUS_COMPLETE)
        {
            ReturnFromSiege(player);
            return;
        }
        if (!OnSiege(player))
            return;

        TempSummon* king = player->SummonCreature(SiegeKing, player->GetFirstCollisionPosition(2.0f, 0.0f),
            TEMPSUMMON_TIMED_DESPAWN, 17min, 0, 0, player->GetGUID());
        if (!king)
        {
            player->GetSession()->SendNotification("작전 병력 소환에 실패했습니다. 왕궁으로 복귀합니다.");
            ReturnFromSiege(player);
            return;
        }
        king->AIM_Initialize(new SiegeLeader(king));
        king->SetReactState(REACT_PASSIVE);
        king->SetFaction(FACTION_FRIENDLY);
        king->SetImmuneToAll(true);
        king->ReplaceAllNpcFlags(UNIT_NPC_FLAG_NONE);
    }

    void EnsureRallyPoint(Player* player)
    {
        if (!player->IsInWorld() || player->GetMapId() != 0 || player->GetTeam() != ALLIANCE || !AtRallyStage(player))
            return;

        Position pos;
        if (!RallyPoint(player->GetMap(), pos) || !player->IsWithinDist3d(&pos, 40.0f))
            return;

        if ((!player->IsGameMaster() && player->GetPhaseMask() != 128) || !player->HasAura(FatePhase) ||
            player->FindNearestCreature(Broll, 50.0f))
            return;

        if (TempSummon* broll = player->SummonCreature(Broll, pos, TEMPSUMMON_TIMED_DESPAWN, 30min))
        {
            // Never inherit the summoning GM's all-phases mask.
            broll->SetPhaseMask(128, true);
            broll->AIM_Initialize(new RallyCommander(broll));
            broll->SetNpcFlag(UNIT_NPC_FLAG_GOSSIP);
            broll->SetFaction(FACTION_FRIENDLY);
            broll->SetReactState(REACT_PASSIVE);
            broll->SetImmuneToAll(true);
            broll->SetNpcFlag(UNIT_NPC_FLAG_QUESTGIVER);
        }
        else
            player->GetSession()->SendNotification("브롤 비어맨틀을 소환하지 못했습니다. NPC 32376을 확인하세요.");
    }

    void OpenRallyPortal(Creature* jaina, Player* player)
    {
        if (jaina->GetMapId() != 0 || !AtRallyStage(player))
            return;
        if (!jaina->FindNearestGameObject(FatePortal, 8.0f))
        {
            Position const pos = { -8446.12f, 332.768f, 122.163f, 5.29388f };
            if (!jaina->SummonGameObject(FatePortal, pos, QuaternionData::fromEulerAnglesZYX(pos.GetOrientation(), 0.0f, 0.0f), 60s))
            {
                jaina->Whisper("차원문을 열지 못했어요. 잠시 후 다시 말을 걸어 주세요.", LANG_UNIVERSAL, player);
                return;
            }
        }
        jaina->Whisper("차원문을 지나면 언더시티 외곽이에요. 브롤 비어맨틀에게 보고하세요.", LANG_UNIVERSAL, player);
    }

    bool HasFateQuest(Player const* player)
    {
        QuestStatus status = player->GetQuestStatus(13369);
        return player->GetTeam() == ALLIANCE && (status == QUEST_STATUS_INCOMPLETE || status == QUEST_STATUS_COMPLETE);
    }

    bool CanTravelForFate(Player const* player)
    {
        return player->IsAlive() && !player->IsInCombat() && !player->IsInFlight() &&
            !player->IsBeingTeleported() && !player->GetVehicle();
    }
}

struct npc_jaina_stormwind_13369 : public ScriptedAI
{
    explicit npc_jaina_stormwind_13369(Creature* creature) : ScriptedAI(creature)
    {
        me->SetReactState(REACT_PASSIVE);
        me->SetImmuneToAll(true);
    }

    bool OnGossipHello(Player* player) override
    {
        ClearGossipMenuFor(player);
        if (player->IsAlive() && AtRallyStage(player))
        {
            AddGossipItemFor(player, GOSSIP_ICON_CHAT, "언더시티로 가는 차원문을 열어 주세요.", GOSSIP_SENDER_MAIN, GOSSIP_ACTION_INFO_DEF + 2);
            SendGossipMenuFor(player, player->GetGossipTextId(me), me->GetGUID());
        }
        else if (player->IsAlive() && HasFateQuest(player))
        {
            AddGossipItemFor(player, GOSSIP_ICON_CHAT, "제이나 님, 오그리마에는 왜 가는 건가요?", GOSSIP_SENDER_MAIN, GOSSIP_ACTION_INFO_DEF);
            AddGossipItemFor(player, GOSSIP_ICON_CHAT, "준비됐습니다. 오그리마로 가는 차원문을 열어 주세요.", GOSSIP_SENDER_MAIN, GOSSIP_ACTION_INFO_DEF + 1);
            SendGossipMenuFor(player, player->GetGossipTextId(me), me->GetGUID());
        }
        return true;
    }

    bool OnGossipSelect(Player* player, uint32 /*menuId*/, uint32 gossipListId) override
    {
        uint32 action = GetGossipActionFor(player, gossipListId);
        CloseGossipMenuFor(player);
        if (action == GOSSIP_ACTION_INFO_DEF + 2 && CanTravelForFate(player))
        {
            OpenRallyPortal(me, player);
            return true;
        }
        if (!player->IsAlive() || !HasFateQuest(player))
            return true;

        if (action == GOSSIP_ACTION_INFO_DEF)
            me->Whisper("분노의 관문에서 무슨 일이 있었는지 스랄에게 직접 들어야 해요. 부디 호드를 자극하지 말아 주세요.", LANG_UNIVERSAL, player);
        else if (action == GOSSIP_ACTION_INFO_DEF + 1 && CanTravelForFate(player) && me->GetMapId() == 0)
        {
            GameObjectTemplate const* portal = sObjectMgr->GetGameObjectTemplate(FatePortal);
            if (!portal || sObjectMgr->GetScriptName(portal->ScriptId) != "go_fate_portal_13369")
            {
                me->Whisper("지금은 차원문을 열 수 없어요.", LANG_UNIVERSAL, player);
                return true;
            }

            if (me->FindNearestGameObject(FatePortal, 8.0f))
            {
                me->Whisper("곁에 열린 차원문으로 들어가세요.", LANG_UNIVERSAL, player);
                return true;
            }

            Position const pos = { -8446.12f, 332.768f, 122.163f, 5.29388f };
            if (me->SummonGameObject(FatePortal, pos, QuaternionData::fromEulerAnglesZYX(pos.GetOrientation(), 0.0f, 0.0f), 60s))
            {
                me->Whisper("차원문은 1분 동안 열려 있을 거예요. 오그리마에 도착하면 뒤쪽의 차원문으로 돌아올 수 있어요.", LANG_UNIVERSAL, player);
            }
        }
        return true;
    }

};

struct go_fate_portal_13369 : public GameObjectAI
{
    explicit go_fate_portal_13369(GameObject* go) : GameObjectAI(go) { }

    bool OnReportUse(Player* player) override
    {
        // Use the same interaction checks as CMSG_GAMEOBJ_USE.
        if (!player->IsBeingTeleported())
            me->Use(player);
        return true;
    }

    bool OnGossipHello(Player* player) override
    {
        if (player->IsBeingTeleported())
            return true;

        auto reject = [player](char const* reason)
        {
            player->GetSession()->SendNotification("%s", reason);
            return true;
        };

        if (player->GetTeam() != ALLIANCE || !CanTravelForFate(player))
            return reject("지금은 차원문을 이용할 수 없습니다. 전투, 사망 또는 탑승 상태를 확인하세요.");

        if (me->GetMapId() == 1)
        {
            if (!player->HasAura(FatePhase))
                return reject("귀환에 필요한 오그리마 위상이 없습니다.");
            if (!player->TeleportTo(0, -8445.0f, 335.0f, 122.58f, 5.29f))
                return reject("스톰윈드로 이동하지 못했습니다.");
            return true;
        }

        bool const toTirisfal = AtRallyStage(player);
        if (me->GetMapId() != 0 || (!toTirisfal && !HasFateQuest(player)))
            return reject("의지와 맞서는 운명 또는 시간 보내기 퀘스트가 필요합니다.");
        Position destination;
        if (toTirisfal && (!sObjectMgr->GetCreatureTemplate(Broll) || !RallyPoint(player->GetMap(), destination, -2.0f)))
            return reject("티리스팔 집결지의 지형 또는 브롤 비어맨틀 정보를 확인하지 못했습니다.");
        if (player->GetPhaseMask() != 1)
            return reject("스톰윈드 기본 위상에서만 출발할 수 있습니다. GM 모드와 현재 위상을 확인하세요.");

        if (!player->AddAura(FatePhase, player))
            return reject("임무 위상 주문 60815를 적용하지 못했습니다.");
        if (player->GetPhaseMask() != 128)
        {
            player->RemoveAurasDueToSpell(FatePhase);
            return reject("임무 전용 위상으로 전환되지 않아 이동을 취소했습니다.");
        }
        bool const sent = toTirisfal
            ? player->TeleportTo(0, destination.GetPositionX(), destination.GetPositionY(), destination.GetPositionZ() + 0.5f, 0.0f)
            : player->TeleportTo(1, 1921.13f, -4148.94f, 40.637f, 1.5708f);
        if (!sent)
        {
            player->RemoveAurasDueToSpell(FatePhase);
            return reject("차원문 이동에 실패했습니다.");
        }
        return true;
    }
};

class player_fate_portal_13369 : public PlayerScript
{
public:
    player_fate_portal_13369() : PlayerScript("player_fate_portal_13369") { }

    void OnQuestStatusChange(Player* player, uint32 questId) override
    {
        if ((questId == SiegeQuest || questId == KillingTime) && player->IsInWorld() &&
            RestoreBattlePhase(player, player->GetZoneId()) && player->GetZoneId() == Tirisfal)
            EnsureRallyPoint(player);

        if (questId == 13377 && player->GetQuestRewardStatus(13377) && player->GetMapId() == 0 &&
            player->GetTeam() == ALLIANCE && player->HasAura(FatePhase))
            player->RemoveAurasDueToSpell(FatePhase);

        if (questId == KillingTime && player->IsInWorld() && player->GetMapId() == 0 &&
            player->GetZoneId() == 1519 && HasKillingTime(player))
            if (Creature* jaina = player->FindNearestCreature(32346, 30.0f))
                if (!jaina->FindNearestGameObject(FatePortal, 8.0f))
                    OpenRallyPortal(jaina, player);
    }

    void OnPlayerResurrected(Player* player) override
    {
        if (player->IsInWorld() && player->GetMapId() == 0)
            OnUpdateZone(player, player->GetZoneId(), player->GetAreaId());
    }

    void OnLogin(Player* player, bool /*firstLogin*/) override
    {
        if (player->GetMapId() == 0)
            OnUpdateZone(player, player->GetZoneId(), player->GetAreaId());
        if (player->GetMapId() != 1 || player->GetTeam() != ALLIANCE ||
            !player->IsWithinDist3d(1921.13f, -4148.94f, 40.637f, 45.0f) ||
            player->GetPhaseMask() != 1 || player->HasAura(FatePhase))
            return;

        // Keep the return gate visible between handing in 13369 and reporting to Varian.
        if (HasFateQuest(player) || (player->GetQuestRewardStatus(13369) && !player->GetQuestRewardStatus(13370)))
            player->AddAura(FatePhase, player);
    }

    void OnUpdateZone(Player* player, uint32 zone, uint32 /*area*/) override
    {
        if (RestoreBattlePhase(player, zone))
        {
            if (zone == Tirisfal)
                EnsureRallyPoint(player);
            else
                JoinSiege(player);
            return;
        }
        if (player->GetTeam() == ALLIANCE && (player->GetMapId() != 1 || zone != FateOrgrimmar) && player->HasAura(FatePhase) && !player->IsBeingTeleported())
            player->RemoveAurasDueToSpell(FatePhase);
    }
};

void AddSC_stormwind_city()
{
    RegisterCreatureAI(npc_jaina_stormwind_13369);
    RegisterGameObjectAI(go_fate_portal_13369);
    new player_fate_portal_13369();
    new npc_tyrion();
    new npc_tyrion_spybot();
    new npc_lord_gregor_lescovar();
    new npc_marzon_silent_blade();
}
