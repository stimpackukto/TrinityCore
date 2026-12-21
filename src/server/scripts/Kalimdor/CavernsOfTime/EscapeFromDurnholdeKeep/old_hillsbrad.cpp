/*
 * This file is part of the AzerothCore Project. See AUTHORS file for Copyright information
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 * FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for
 * more details.
 *
 * You should have received a copy of the GNU General Public License along
 * with this program. If not, see <http://www.gnu.org/licenses/>.
 */

#include "old_hillsbrad.h"
#include "ScriptMgr.h"
#include "InstanceScript.h"
#include "GameObject.h"
#include "Creature.h"
#include "ObjectAccessor.h"
#include "Map.h"
#include "MotionMaster.h"
#include "WaypointManager.h"
#include "Random.h"
#include "Player.h"
#include "ScriptedCreature.h"
#include "ScriptedEscortAI.h"
#include "ScriptedGossip.h"

/*enum Erozion
{
    QUEST_ENTRY_HILLSBRAD   = 10282,
    QUEST_ENTRY_DIVERSION   = 10283,
    QUEST_ENTRY_ESCAPE      = 10284,
    QUEST_ENTRY_RETURN      = 10285,
    ITEM_ENTRY_BOMBS        = 25853
};
*/
enum Says
{
    SAY_START_EVENT_PART1           = 0,
    SAY_ARMORY                      = 1,
    SAY_SKARLOC_MEET                = 2,
    SAY_SKARLOC_TAUNT               = 3,
    SAY_START_EVENT_PART2           = 4,
    SAY_MOUNTS_UP                   = 5,
    SAY_CHURCH_END                  = 6,
    SAY_MEET_TARETHA                = 7,
    SAY_EPOCH_WONDER                = 8,
    SAY_EPOCH_KILL_TARETHA          = 9,
    SAY_EVENT_COMPLETE              = 10,
    SAY_RANDOM_LOW_HP               = 11,
    SAY_RANDOM_DIE                  = 12,
    SAY_RANDOM_AGGRO                = 13,
    SAY_RANDOM_KILL                 = 14,
    SAY_LEAVE_COMBAT                = 15,
    SAY_KILL_ARMORER                = 16,
    SAY_GO_ARMORED                  = 17,
    SAY_ENTER_CHURCH                = 18,
    SAY_GREET_TARETHA               = 19,
    SAY_CHAT_TARETHA1               = 20,
    SAY_EMOTE_HORSE                 = 21,
    SAY_EMOTE_HORSE_2               = 22,
    SAY_LEAD                        = 23,

    SAY_TARETHA_FREE                = 0,
    SAY_TARETHA_ESCAPED             = 1,
    SAY_TARETHA_TALK1               = 2,
    SAY_TARETHA_TALK2               = 3,

    SAY_ARMORER_THRALL              = 0,

    SAY_LOOKOUT_SAW                 = 0,
    SAY_LOOKOUT_GO                  = 1,
    SAY_LOOKOUT_CHURCH              = 2,
    SAY_LOOKOUT_INN                 = 3,

    SAY_EPOCH_ENTER1                = 0,
    SAY_EPOCH_ENTER2                = 1,
    SAY_EPOCH_ENTER3                = 2,

    SAY_EROZION_1                   = 0,
    SAY_EROZION_2                   = 1,
    SAY_EROZION_3                   = 2,
};

enum Spells
{
    SPELL_STRIKE                = 14516,
    SPELL_SHIELD_BLOCK          = 12169,
    SPELL_SUMMON_EROZION_IMAGE  = 33954,

    SPELL_SHADOW_PRISON         = 33071,
    SPELL_SHADOW_SPIKE          = 33125,

    SPELL_TELEPORT              = 34776,
    SPELL_MEMORY_WIPE           = 33336,
    SPELL_MEMORY_WIPE_RESUME    = 33337,
    SPELL_KNOCKOUT_ARMORER      = 32890,
    SPELL_SALVATION             = 33790,
    SPELL_DUMMY_AURA            = 22805
};

enum Npcs
{
    NPC_TM_GUARDSMAN            = 18092,
    NPC_TM_PROTECTOR            = 18093,
    NPC_TM_LOOKOUT              = 18094,

    NPC_EPOCH_GUARDSMAN         = 23175,
    NPC_EPOCH_PROTECTOR         = 23179,
    NPC_EPOCH_LOOKOUT           = 23177,

    NPC_INFINITE_DEFILER        = 18171,
    NPC_INFINITE_SABOTEUR       = 18172,
    NPC_INFINITE_SLAYER         = 18170
};

enum Misc
{
    THRALL_WEAPON_ITEM          = 927,
    THRALL_SHIELD_ITEM          = 2129,
    THRALL_MODEL_UNEQUIPPED     = 17292,
    THRALL_MODEL_EQUIPPED       = 18165,

    ACTION_SET_IMMUNE_FLAG      = 1,
    ACTION_REMOVE_IMMUNE_FLAG   = 2,
    ACTION_TRANSFORM            = 3,
    ACTION_MOVE                 = 4,
    ACTION_START_COMBAT         = 5
};

#define SPEED_RUNNING           1.0f
#define SPEED_MOUNTED           1.6f

enum Events
{
    // Combat
    EVENT_CHECK_HEALTH          = 1,
    EVENT_SPELL_STRIKE          = 2,
    EVENT_SPELL_SHIELD_BLOCK    = 3,

    EVENT_OPEN_DOORS            = 6,
    EVENT_START_WP              = 7,

    EVENT_SET_FACING            = 9,
    EVENT_ARMORER_SAY           = 10,
    EVENT_THRALL_EMOTE          = 11,
    EVENT_KILL_ARMORER          = 12,
    EVENT_TALK_KILL_ARMORER     = 13,

    EVENT_DRESSING_KNEEL        = 20,
    EVENT_DRESSING_ARMOR        = 21,
    EVENT_DRESSING_STAND        = 22,
    EVENT_DRESSING_AXE          = 23,
    EVENT_DRESSING_SHIELD       = 24,
    EVENT_DRESSING_TALK         = 25,

    EVENT_ENTER_MOUNT           = 30,
    EVENT_TALK_START_RIDE       = 31,

    EVENT_LOOK_1                = 40,
    EVENT_MOVE_AROUND           = 41,
    EVENT_LOOK_2                = 42,
    EVENT_SUMMON_GUARDS         = 43,
    EVENT_LOOK_3                = 44,
    EVENT_SUMMON_TALK1          = 45,
    EVENT_LOOK_4                = 46,
    EVENT_SUMMON_TALK2          = 47,
    EVENT_GUARDS_MOVING         = 48,

    EVENT_LOOK_5                = 50,
    EVENT_SUMMON_GUARDS_2       = 51,
    EVENT_SUMMON_TALK3          = 52,

    EVENT_THRALL_TALK           = 60,
    EVENT_SUMMON_CHRONO         = 61,
    EVENT_THRALL_TALK_2         = 62,
    EVENT_TARETHA_FALL          = 63,
    EVENT_THRALL_TALK_3         = 64,
    EVENT_THRALL_MOVE_DOWN      = 65,

    EVENT_EPOCH_INTRO           = 70,
    EVENT_SUMMON_INFINITES      = 71,
    EVENT_TRANSFORM             = 72,
    EVENT_START_WAVE_1          = 73,
    EVENT_CHECK_WAVE_1          = 74,
    EVENT_CHECK_WAVE_2          = 75,
    EVENT_CHECK_WAVE_3          = 76,
    EVENT_CALL_EPOCH            = 77,

    EVENT_THRALL_FACE_TARETHA   = 80,
    EVENT_THRALL_TALK_4         = 81,
    EVENT_TARETHA_TALK_1        = 82,
    EVENT_THRALL_TALK_5         = 83,
    EVENT_SUMMON_EROZION        = 84,
    EVENT_EROZION_TALK_1        = 85,
    EVENT_EROZION_ACTION_1      = 86,
    EVENT_EROZION_TALK_2        = 87,
    EVENT_EROZION_ACTION_2      = 88,
    EVENT_EROZION_TALK_3        = 89,
    EVENT_THRALL_TALK_6         = 90,
    EVENT_THRALL_RUN_AWAY       = 91,
    EVENT_TARETHA_TALK_2        = 92,
    EVENT_EROZION_FLAGS         = 93,
    EVENT_RESUME_OUTRO          = 94
};

enum Erozion
{
    QUEST_ENTRY_HILLSBRAD   = 10282,
    QUEST_ENTRY_DIVERSION   = 10283,
    QUEST_ENTRY_ESCAPE      = 10284,
    QUEST_ENTRY_RETURN      = 10285,
    ITEM_ENTRY_BOMBS        = 25853,
    GOSSIP_MENU_EROZION     = 7769,
    GOSSIP_OPTION_BOMB      = 0  //I need a pack of Incendiary Bombs.
};
#define GOSSIP_HELLO_EROZION2   "[PH] Teleport please, i'm tired." //not in DB,maybe incorrect?

Position const ThrallRespawnPositionAfterSkarloc(2062.934f, 229.14508f, 64.57113f, 2.338741064071655273);
Position const ThrallRespawnPositionAfterHorseRide(2486.5637f, 624.09796f, 57.95088f, 4.136430263519287109);
Position const ThrallRespawnPositionAfterMeetingTaretha(2660.0847f, 659.54816f, 62.020317f, 5.864306449890136718);

/*######
## npc_erozion
######*/

struct npc_erozion : public ScriptedAI
{
    npc_erozion(Creature* creature) : ScriptedAI(creature), instance(creature->GetInstanceScript()) { }

    InstanceScript* instance;

    bool OnGossipSelect(Player* player, uint32 /*menuId*/, uint32 gossipListId) override
    {
        uint32 const action = player->PlayerTalkClass->GetGossipOptionAction(gossipListId);
        ClearGossipMenuFor(player);
        if (action == GOSSIP_ACTION_INFO_DEF + 1)
        {
            ItemPosCountVec dest;
            uint8 msg = player->CanStoreNewItem(NULL_BAG, NULL_SLOT, dest, ITEM_ENTRY_BOMBS, 1);
            if (msg == EQUIP_ERR_OK)
            {
                player->StoreNewItem(dest, ITEM_ENTRY_BOMBS, true);
            }
            SendGossipMenuFor(player, 9515, me->GetGUID());
        }
        if (action == GOSSIP_ACTION_INFO_DEF + 2)
            CloseGossipMenuFor(player);
        return true;
    }

    bool OnGossipHello(Player* player) override
    {
        InitGossipMenuFor(player, GOSSIP_MENU_EROZION);
        if (me->IsQuestGiver())
            player->PrepareQuestMenu(me->GetGUID());

        if (instance->GetData(TYPE_BARREL_DIVERSION) != DONE && !player->HasItemCount(ITEM_ENTRY_BOMBS))
            AddGossipItemFor(player, GOSSIP_MENU_EROZION, GOSSIP_OPTION_BOMB, GOSSIP_SENDER_MAIN, GOSSIP_ACTION_INFO_DEF + 1);

        if (player->GetQuestStatus(QUEST_ENTRY_RETURN) == QUEST_STATUS_COMPLETE)
            AddGossipItemFor(player, GOSSIP_ICON_CHAT, GOSSIP_HELLO_EROZION2, GOSSIP_SENDER_MAIN, GOSSIP_ACTION_INFO_DEF + 2);

        SendGossipMenuFor(player, 9778, me->GetGUID());

        return true;
    }
};

struct npc_thrall_old_hillsbrad : public EscortAI
{
        npc_thrall_old_hillsbrad(Creature* creature) : EscortAI(creature), summons(me)
        {
            instance = creature->GetInstanceScript();
            me->setActive(true);
            me->SetFarVisible(true);
        }

        void InitializeAI() override
        {
            me->SetRespawnCompatibilityMode(true);
            EscortAI::InitializeAI();
        }

        bool OnGossipHello(Player* player) override
        {
            if (!instance)
                return false;
            uint32 menu = 0, text = 0;
            switch (instance->GetData(DATA_ESCORT_PROGRESS))
            {
                case ENCOUNTER_PROGRESS_BARRELS:
                case ENCOUNTER_PROGRESS_THRALL_ARMORED:
                case ENCOUNTER_PROGRESS_AMBUSHES_1: menu = 7499; text = 9568; break;
                case ENCOUNTER_PROGRESS_SKARLOC_KILLED: menu = 7830; text = 9578; break;
                case ENCOUNTER_PROGRESS_TARREN_MILL: menu = 7840; text = 9597; break;
                case ENCOUNTER_PROGRESS_TARETHA_MEET: menu = 7853; text = 9614; break;
                default:
                    player->PrepareQuestMenu(me->GetGUID());
                    player->SendPreparedQuest(me->GetGUID());
                    return true;
            }
            InitGossipMenuFor(player, menu);
            if (me->IsQuestGiver())
                player->PrepareQuestMenu(me->GetGUID());
            AddGossipItemFor(player, menu, 0, GOSSIP_SENDER_MAIN, GOSSIP_ACTION_INFO_DEF + 1);
            SendGossipMenuFor(player, text, me->GetGUID());
            return true;
        }

        bool OnGossipSelect(Player* player, uint32 /*menuId*/, uint32 gossipListId) override
        {
            uint32 action = player->PlayerTalkClass->GetGossipOptionAction(gossipListId);
            if (!instance || !me->HasNpcFlag(UNIT_NPC_FLAG_GOSSIP))
                return false;
            uint32 progress = instance->GetData(DATA_ESCORT_PROGRESS);
            ClearGossipMenuFor(player);
            if (progress == ENCOUNTER_PROGRESS_SKARLOC_KILLED && action == GOSSIP_ACTION_INFO_DEF + 1)
            {
                InitGossipMenuFor(player, 7829);
                AddGossipItemFor(player, 7829, 0, GOSSIP_SENDER_MAIN, GOSSIP_ACTION_INFO_DEF + 2);
                SendGossipMenuFor(player, 9579, me->GetGUID());
                return true;
            }
            if (action != GOSSIP_ACTION_INFO_DEF + 1 && action != GOSSIP_ACTION_INFO_DEF + 2)
                return false;
            if (progress < ENCOUNTER_PROGRESS_BARRELS || progress > ENCOUNTER_PROGRESS_TARETHA_MEET)
                return false;
            CloseGossipMenuFor(player);
            me->RemoveNpcFlag(UNIT_NPC_FLAG_GOSSIP | UNIT_NPC_FLAG_QUESTGIVER);
            DoAction(progress);
            return true;
        }

        void DoAction(int32 param) override
        {
            switch (param)
            {
                case ENCOUNTER_PROGRESS_BARRELS:
                    events.ScheduleEvent(EVENT_OPEN_DOORS, 0ms);
                    events.ScheduleEvent(EVENT_START_WP, 3s);
                    break;
                case ENCOUNTER_PROGRESS_THRALL_ARMORED: ContinueEscort(11); break;
                case ENCOUNTER_PROGRESS_AMBUSHES_1: ContinueEscort(27); break;
                case ENCOUNTER_PROGRESS_SKARLOC_KILLED: ContinueEscort(30); break;
                case ENCOUNTER_PROGRESS_TARREN_MILL: ContinueEscort(61); break;
                case ENCOUNTER_PROGRESS_TARETHA_MEET:
                    if (!HasEscortState(STATE_ESCORT_ESCORTING))
                    {
                        StartSegment(95);
                        SetEscortPaused(true);
                    }
                    events.ScheduleEvent(EVENT_SUMMON_CHRONO, 0ms);
                    events.ScheduleEvent(EVENT_THRALL_TALK_2, 6s);
                    events.ScheduleEvent(EVENT_TARETHA_FALL, 11s);
                    events.ScheduleEvent(EVENT_THRALL_TALK_3, 15s);
                    events.ScheduleEvent(EVENT_THRALL_MOVE_DOWN, 17s);
                    break;
                case NPC_TARETHA:
                    if (instance->GetBossState(DATA_EPOCH_HUNTER) != DONE || _outroStarted)
                        break;
                    _outroStarted = true;
                    events.ScheduleEvent(EVENT_THRALL_FACE_TARETHA, 0ms);
                    events.ScheduleEvent(EVENT_THRALL_TALK_4, 4s);
                    events.ScheduleEvent(EVENT_TARETHA_TALK_1, 13s);
                    events.ScheduleEvent(EVENT_THRALL_TALK_5, 17s);
                    events.ScheduleEvent(EVENT_SUMMON_EROZION, 17500ms);
                    events.ScheduleEvent(EVENT_EROZION_TALK_1, 18s);
                    events.ScheduleEvent(EVENT_EROZION_ACTION_1, 24s);
                    events.ScheduleEvent(EVENT_EROZION_TALK_2, 29s);
                    events.ScheduleEvent(EVENT_EROZION_TALK_3, 40s);
                    events.ScheduleEvent(EVENT_EROZION_ACTION_2, 46s);
                    events.ScheduleEvent(EVENT_THRALL_TALK_6, 48s);
                    events.ScheduleEvent(EVENT_THRALL_RUN_AWAY, 51s);
                    events.ScheduleEvent(EVENT_TARETHA_TALK_2, 53s);
                    events.ScheduleEvent(EVENT_EROZION_FLAGS, 56s);
                    break;
            }
        }

        void WaypointStarted(uint32 waypointId, uint32 /*pathId*/) override
        {
            switch (waypointId)
            {
                case 30:
                    Talk(SAY_START_EVENT_PART2);
                    break;
            }
        }

        void WaypointReached(uint32 waypointId, uint32 /*pathId*/) override
        {
            switch (waypointId)
            {
                case 0:
                    Talk(SAY_START_EVENT_PART1);
                    break;
                case 8:
                    events.ScheduleEvent(EVENT_SET_FACING, 500ms);
                    events.ScheduleEvent(EVENT_ARMORER_SAY, 700ms);
                    events.ScheduleEvent(EVENT_THRALL_EMOTE, 1300ms);
                    break;
                case 9:
                    me->SetWalk(true);
                    events.ScheduleEvent(EVENT_KILL_ARMORER, 500ms);
                    events.ScheduleEvent(EVENT_TALK_KILL_ARMORER, 3s);
                    break;
                case 10:
                    me->SetWalk(false);
                    events.ScheduleEvent(EVENT_DRESSING_KNEEL, 500ms);
                    events.ScheduleEvent(EVENT_DRESSING_ARMOR, 3s);
                    events.ScheduleEvent(EVENT_DRESSING_STAND, 4s);
                    events.ScheduleEvent(EVENT_DRESSING_AXE, 7s);
                    events.ScheduleEvent(EVENT_DRESSING_SHIELD, 9s);
                    events.ScheduleEvent(EVENT_DRESSING_TALK, 12s);
                    break;
                case 18:
                    if (Creature* warden = me->SummonCreature(NPC_DURNHOLDE_WARDEN, 2149.4634f, 104.97559f, 73.632385f, 1.9065f, TEMPSUMMON_CORPSE_TIMED_DESPAWN, 30s))
                    {
                        warden->SetWalk(true);
                        warden->GetMotionMaster()->MovePoint(0, 2144.9893f, 117.81233f, 75.98518f);
                    }
                    if (Creature* veteran = me->SummonCreature(NPC_DURNHOLDE_VETERAN, 2147.3281f, 106.72353f, 74.34447f, 1.6904f, TEMPSUMMON_CORPSE_TIMED_DESPAWN, 30s))
                    {
                        veteran->SetWalk(true);
                        veteran->GetMotionMaster()->MovePoint(0, 2145.2092f, 124.361f, 76.13655f);
                    }
                    if (Creature* veteran = me->SummonCreature(NPC_DURNHOLDE_VETERAN, 2149.212f, 107.20052f, 74.15676f, 1.9887f, TEMPSUMMON_CORPSE_TIMED_DESPAWN, 30s))
                    {
                        veteran->SetWalk(true);
                        veteran->GetMotionMaster()->MovePoint(0, 2143.7898f, 119.41281f, 75.96626f);
                    }
                    if (Creature* mage = me->SummonCreature(NPC_DURNHOLDE_MAGE, 2147.624f, 104.61046f, 73.909294f, 1.6186f, TEMPSUMMON_CORPSE_TIMED_DESPAWN, 30s))
                    {
                        mage->SetWalk(true);
                        mage->GetMotionMaster()->MovePoint(0, 2146.975f, 118.05078f, 76.098465f);
                    }
                    break;
                case 27:
                    instance->SetData(DATA_ESCORT_PROGRESS, ENCOUNTER_PROGRESS_AMBUSHES_1);
                    break;
                case 28:
                    me->SummonCreature(NPC_CAPTAIN_SKARLOC, 1995.78f, 277.46f, 66.64f, 0.74f, TEMPSUMMON_CORPSE_TIMED_DESPAWN, 2min);
                    break;
                case 29:
                    SetEscortPaused(true);
                    Talk(SAY_SKARLOC_MEET);
                    break;
                case 30:
                    events.ScheduleEvent(EVENT_ENTER_MOUNT, 3s);
                    events.ScheduleEvent(EVENT_TALK_START_RIDE, 7s);
                    break;
                case 59:
                    instance->SetData(DATA_ESCORT_PROGRESS, ENCOUNTER_PROGRESS_TARREN_MILL);
                    if (Creature* mount = me->SummonCreature(NPC_SKARLOC_MOUNT, 2488.64f, 625.77f, 58.26f, 4.71f, TEMPSUMMON_TIMED_DESPAWN, 7s))
                    {
                        mount->SetImmuneToNPC(true);
                        mount->SetUnitFlag(UNIT_FLAG_NOT_SELECTABLE);
                    }
                    UnMountSelf();
                    _mounted = false;
                    me->SetWalk(true);
                    me->SetFacingTo(6.0388f);
                    break;
                case 60:
                    me->HandleEmoteCommand(EMOTE_ONESHOT_CHEER);
                    if (Creature* horse = me->FindNearestCreature(NPC_SKARLOC_MOUNT, 10.0f))
                    {
                        horse->GetMotionMaster()->MovePoint(0, 2501.15f, 572.14f, 54.13f);
                        horse->DespawnOrUnsummon(30s);
                    }
                    Talk(SAY_EMOTE_HORSE);
                    SetEscortPaused(true);
                    me->SetWalk(false);
                    me->SetNpcFlag(UNIT_NPC_FLAG_GOSSIP);
                    me->SetFacingTo(4.1364f);
                    break;
                case 64:
                    me->SetWalk(true);
                    break;
                case 67:
                    events.ScheduleEvent(EVENT_LOOK_1, 1200ms);
                    events.ScheduleEvent(EVENT_MOVE_AROUND, 3500ms);
                    events.ScheduleEvent(EVENT_LOOK_2, 5s);
                    events.ScheduleEvent(EVENT_SUMMON_GUARDS, 5100ms);
                    events.ScheduleEvent(EVENT_LOOK_3, 7s);
                    events.ScheduleEvent(EVENT_SUMMON_TALK1, 12s);
                    events.ScheduleEvent(EVENT_LOOK_4, 17s);
                    events.ScheduleEvent(EVENT_SUMMON_TALK2, 19s);
                    events.ScheduleEvent(EVENT_GUARDS_MOVING, 21s);
                    break;
                case 82:
                    events.ScheduleEvent(EVENT_LOOK_5, 500ms);
                    events.ScheduleEvent(EVENT_SUMMON_GUARDS_2, 1s);
                    events.ScheduleEvent(EVENT_SUMMON_TALK3, 1500ms);
                    break;
                case 91:
                    me->SummonCreature(NPC_TM_PROTECTOR, 2652.71f, 660.31f, 61.93f, 1.67f, TEMPSUMMON_MANUAL_DESPAWN);
                    me->SummonCreature(NPC_TM_LOOKOUT, 2648.96f, 662.59f, 61.93f, 0.79f, TEMPSUMMON_MANUAL_DESPAWN);
                    me->SummonCreature(NPC_TM_GUARDSMAN, 2657.36f, 662.34f, 61.93f, 2.68f, TEMPSUMMON_MANUAL_DESPAWN);
                    me->SummonCreature(NPC_TM_GUARDSMAN, 2656.39f, 659.77f, 61.93f, 2.61f, TEMPSUMMON_MANUAL_DESPAWN);
                    if (Creature* summon = FindSummon(NPC_TM_LOOKOUT))
                        summon->AI()->Talk(SAY_LOOKOUT_INN);
                    break;
                case 92:
                    me->SetWalk(true);
                    break;
                case 94:
                    summons.DespawnAll();
                    SetEscortPaused(true);
                    me->SetWalk(false);
                    instance->SetData(DATA_ESCORT_PROGRESS, ENCOUNTER_PROGRESS_TARETHA_MEET);
                    if (Creature* Taretha = ObjectAccessor::GetCreature(*me, instance->GetGuidData(DATA_TARETHA_GUID)))
                    {
                        Taretha->HandleEmoteCommand(EMOTE_ONESHOT_CHEER);
                        Taretha->AI()->Talk(SAY_TARETHA_ESCAPED);
                    }
                    events.ScheduleEvent(EVENT_THRALL_TALK, 4s);
                    break;
                case 101:
                    SetEscortPaused(true);
                    events.ScheduleEvent(EVENT_EPOCH_INTRO, 500ms);
                    events.ScheduleEvent(EVENT_SUMMON_INFINITES, 1500ms);
                    events.ScheduleEvent(EVENT_TRANSFORM, 8s);
                    events.ScheduleEvent(EVENT_START_WAVE_1, 25s);
                    break;
                case 103:
                    instance->SetData(DATA_ESCORT_PROGRESS, ENCOUNTER_PROGRESS_FINISHED);
                    me->SetVisible(false);
                    break;
            }
        }

        void MountSelf()
        {
            me->Mount(SKARLOC_MOUNT_MODEL);
            me->SetSpeedRate(MOVE_RUN, SPEED_MOUNTED);
        }

        void UnMountSelf()
        {
            me->Dismount();
            me->SetSpeedRate(MOVE_RUN, SPEED_RUNNING);
        }

        void MovementInform(uint32 type, uint32 point) override
        {
            EscortAI::MovementInform(type, point);
            if (type == POINT_MOTION_TYPE && point == 0xFFFFFF /*POINT_LAST_POINT*/)
            {
                if (roll_chance_i(30))
                    Talk(SAY_LEAVE_COMBAT);
                if (_mounted)
                    MountSelf();
                JustReachedHome();
            }
        }

        void JustEngagedWith(Unit*) override
        {
            combatEvents.Reset();
            combatEvents.ScheduleEvent(EVENT_CHECK_HEALTH, 500ms);
            combatEvents.ScheduleEvent(EVENT_SPELL_SHIELD_BLOCK, 8s);
            combatEvents.ScheduleEvent(EVENT_SPELL_STRIKE, 2s);

            if (roll_chance_i(50))
                Talk(SAY_RANDOM_AGGRO);

            if (me->IsMounted())
            {
                _mounted = true;
                UnMountSelf();
            }
        }

        void Reset() override
        {
            if (!instance || HasEscortState(STATE_ESCORT_ESCORTING))
                return;

            _mounted = false;
            _outroStarted = false;
            _barnWave = false;
            _churchWave = false;
            events.Reset();
            combatEvents.Reset();
            summons.DespawnAll();
            UnMountSelf();
            me->SetImmuneToAll(false);
            me->SetReactState(REACT_AGGRESSIVE);

            uint32 data = instance->GetData(DATA_ESCORT_PROGRESS);
            if (data >= ENCOUNTER_PROGRESS_FINISHED)
            {
                me->SetVisible(false);
                return;
            }

            me->SetNpcFlag(UNIT_NPC_FLAG_GOSSIP | UNIT_NPC_FLAG_QUESTGIVER);
            instance->SetData(DATA_THRALL_REPOSITION, 1);
            bool armed = data >= ENCOUNTER_PROGRESS_THRALL_ARMORED;
            me->SetDisplayId(armed ? THRALL_MODEL_EQUIPPED : THRALL_MODEL_UNEQUIPPED);
            me->SetVirtualItem(0, armed ? THRALL_WEAPON_ITEM : 0);
            me->SetVirtualItem(1, armed ? THRALL_SHIELD_ITEM : 0);

            if (data == ENCOUNTER_PROGRESS_SKARLOC_KILLED)
                if (Creature* mount = me->SummonCreature(NPC_SKARLOC_MOUNT, 2049.12f, 252.31f, 62.855f, me->GetOrientation(), TEMPSUMMON_MANUAL_DESPAWN))
                {
                    mount->SetImmuneToNPC(true);
                    mount->SetUnitFlag(UNIT_FLAG_NOT_SELECTABLE);
                }
            if (data == ENCOUNTER_PROGRESS_EPOCH_KILLED)
                events.ScheduleEvent(EVENT_RESUME_OUTRO, 3s);
        }

        void JustReachedHome() override
        {
            if (_barnWave)
            {
                _barnWave = false;
                Talk(SAY_LEAD);
            }
            else if (_churchWave)
            {
                _churchWave = false;
                Talk(SAY_CHURCH_END);
            }
        }

        void KilledUnit(Unit*) override
        {
            Talk(SAY_RANDOM_KILL);
        }

        void JustSummoned(Creature* summon) override
        {
            if (summon->GetEntry() == NPC_INFINITE_SLAYER || summon->GetEntry() == NPC_INFINITE_SABOTEUR || summon->GetEntry() == NPC_INFINITE_DEFILER)
                summon->GetMotionMaster()->MovePoint(10, 2634.25f, 672.01f, 54.445f);

            summons.Summon(summon);
        }

        void SummonedCreatureDespawn(Creature* summon) override { summons.Despawn(summon); }
        void SummonedCreatureDies(Creature* summon, Unit*) override { summons.Despawn(summon); }

        void JustDied(Unit* killer) override
        {
            if (killer && killer == me)
                return;

            summons.DespawnAll();
            Talk(SAY_RANDOM_DIE);
            instance->SetData(DATA_THRALL_REPOSITION, 3);
            if (instance->GetData(DATA_ATTEMPTS_COUNT) < 20)
                me->CastSpell(me, SPELL_SUMMON_EROZION_IMAGE, true);
            else
                me->SetRespawnTime(24 * 60 * 60);
        }

        void UpdateAI(uint32 diff) override
        {
            EscortAI::UpdateAI(diff);

            events.Update(diff);
            switch (events.ExecuteEvent())
            {
                case EVENT_OPEN_DOORS:
                    if (GameObject* doors = me->FindNearestGameObject(GO_PRISON_DOOR, 10.0f))
                        doors->SetGoState(GO_STATE_ACTIVE);
                    me->SummonCreature(NPC_DURNHOLDE_SENTRY, 2142.372f, 174.2907f, 66.30494f, 2.5656f, TEMPSUMMON_CORPSE_TIMED_DESPAWN, 30s);
                    me->SummonCreature(NPC_DURNHOLDE_SENTRY, 2138.178f, 168.6046f, 66.30494f, 2.4783f, TEMPSUMMON_CORPSE_TIMED_DESPAWN, 30s);
                    me->SummonCreature(NPC_DURNHOLDE_VETERAN, 2140.1458f, 169.23643f, 66.30494f, 2.4958f, TEMPSUMMON_CORPSE_TIMED_DESPAWN, 30s);
                    me->SummonCreature(NPC_DURNHOLDE_VETERAN, 2107.9377f, 192.07530f, 66.30494f, 2.5481f, TEMPSUMMON_CORPSE_TIMED_DESPAWN, 30s);
                    me->SummonCreature(NPC_DURNHOLDE_MAGE, 2142.3633f, 172.42600f, 66.30494f, 2.5481f, TEMPSUMMON_CORPSE_TIMED_DESPAWN, 30s);
                    me->SummonCreature(NPC_DURNHOLDE_MAGE, 2109.8518f, 195.14030f, 66.30493f, 2.4260f, TEMPSUMMON_CORPSE_TIMED_DESPAWN, 30s);
                    me->SummonCreature(NPC_DURNHOLDE_MAGE, 2108.4856f, 189.93457f, 66.30494f, 2.6878f, TEMPSUMMON_CORPSE_TIMED_DESPAWN, 30s);
                    break;
                case EVENT_START_WP:
                    me->SetWalk(false);
                    StartSegment(0);
                    break;
                case EVENT_SET_FACING:
                    if (Creature* armorer = me->FindNearestCreature(NPC_DURNHOLDE_ARMORER, 30.0f))
                    {
                        armorer->GetMotionMaster()->Clear();
                        armorer->GetMotionMaster()->MoveIdle();
                        armorer->SetFacingToObject(me);
                        me->SetFacingToObject(armorer);
                    }
                    break;
                case EVENT_ARMORER_SAY:
                    if (Creature* armorer = me->FindNearestCreature(NPC_DURNHOLDE_ARMORER, 30.0f))
                    {
                        armorer->AI()->Talk(SAY_ARMORER_THRALL);
                    }
                    break;
                case EVENT_THRALL_EMOTE:
                    me->HandleEmoteCommand(EMOTE_ONESHOT_EXCLAMATION);
                    break;
                case EVENT_KILL_ARMORER:
                    me->HandleEmoteCommand(EMOTE_ONESHOT_ATTACK_UNARMED);
                    if (Creature* armorer = me->FindNearestCreature(NPC_DURNHOLDE_ARMORER, 30.0f))
                    {
                        DoCast(armorer, SPELL_KNOCKOUT_ARMORER);
                        armorer->SetStandState(UNIT_STAND_STATE_DEAD);
                    }
                    break;
                case EVENT_TALK_KILL_ARMORER:
                    Talk(SAY_KILL_ARMORER);
                    break;
                case EVENT_DRESSING_KNEEL:
                    me->SetFacingTo(2.61f);
                    Talk(SAY_ARMORY);
                    me->SetStandState(UNIT_STAND_STATE_KNEEL);
                    break;
                case EVENT_DRESSING_ARMOR:
                    me->SetDisplayId(THRALL_MODEL_EQUIPPED);
                    break;
                case EVENT_DRESSING_STAND:
                    me->SetStandState(UNIT_STAND_STATE_STAND);
                    break;
                case EVENT_DRESSING_AXE:
                    me->SetVirtualItem(0, THRALL_WEAPON_ITEM);
                    break;
                case EVENT_DRESSING_SHIELD:
                    me->SetVirtualItem(1, THRALL_SHIELD_ITEM);
                    break;
                case EVENT_DRESSING_TALK:
                    instance->SetData(DATA_ESCORT_PROGRESS, ENCOUNTER_PROGRESS_THRALL_ARMORED);
                    DoCastSelf(SPELL_SALVATION);
                    me->SetFacingTo(5.6897f);
                    Talk(SAY_GO_ARMORED);
                    if (Creature* sentry = me->SummonCreature(NPC_DURNHOLDE_SENTRY, 2185.916f, 140.38835f, 88.299866f, 5.9238f, TEMPSUMMON_CORPSE_TIMED_DESPAWN, 30s))
                    {
                        sentry->SetWalk(true);
                        sentry->GetMotionMaster()->MovePoint(0, 2191.9712f, 138.11394f, 88.2125f);
                    }
                    if (Creature* warden = me->SummonCreature(NPC_DURNHOLDE_WARDEN, 2188.5586f, 138.88553f, 88.299866f, 1.6031f, TEMPSUMMON_CORPSE_TIMED_DESPAWN, 30s))
                    {
                        warden->SetWalk(true);
                        warden->GetMotionMaster()->MovePoint(0, 2188.5068f, 140.48346f, 88.21251f);
                    }
                    if (Creature* veteran = me->SummonCreature(NPC_DURNHOLDE_VETERAN, 2186.9856f, 142.199f, 88.299866f, 5.9049f, TEMPSUMMON_CORPSE_TIMED_DESPAWN, 30s))
                    {
                        veteran->SetWalk(true);
                        veteran->GetMotionMaster()->MovePoint(0, 2190.48f, 140.81056f, 88.21251f);
                    }
                    if (Creature* mage = me->SummonCreature(NPC_DURNHOLDE_MAGE, 2189.7336f, 140.64551f, 88.299866f, 3.9532f, TEMPSUMMON_CORPSE_TIMED_DESPAWN, 30s))
                    {
                        mage->SetWalk(true);
                        mage->GetMotionMaster()->MovePoint(0, 2187.8035f, 138.61118f, 88.21251f);
                    }
                    break;
                case EVENT_ENTER_MOUNT:
                    MountSelf();
                    if (Creature* mount = me->FindNearestCreature(NPC_SKARLOC_MOUNT, 10.0f))
                    {
                        me->SetFacingTo(mount->GetOrientation());
                        mount->DespawnOrUnsummon();
                    }
                    break;
                case EVENT_TALK_START_RIDE:
                    Talk(SAY_MOUNTS_UP);
                    break;
                case EVENT_LOOK_1:
                    me->SetFacingTo(5.0090f);
                    me->SetImmuneToNPC(true);
                    break;
                case EVENT_MOVE_AROUND:
                    me->GetMotionMaster()->MovePoint(0, 2477.146f, 695.041f, 55.801f);
                    break;
                case EVENT_LOOK_2:
                    me->SetFacingTo(2.0071f);
                    break;
                case EVENT_SUMMON_GUARDS:
                    me->SetWalk(false);
                    me->SummonCreature(NPC_TM_PROTECTOR, 2501.5708f, 699.38086f, 55.64138f, 3.8571f, TEMPSUMMON_CORPSE_TIMED_DESPAWN, 30s);
                    me->SummonCreature(NPC_TM_LOOKOUT, 2500.7002f, 698.26746f, 55.618248f, 3.7350f, TEMPSUMMON_CORPSE_TIMED_DESPAWN, 30s);
                    if (Creature* guardsman = me->SummonCreature(NPC_TM_GUARDSMAN, 2500.0908f, 699.9389f, 55.629555f, 4.2935f, TEMPSUMMON_CORPSE_TIMED_DESPAWN, 30s))
                    {
                        guardsman->CastSpell(guardsman, SPELL_DUMMY_AURA, true);
                    }
                    me->SummonCreature(NPC_TM_GUARDSMAN, 2499.0579f, 698.99725f, 55.611156f, 4.5727f, TEMPSUMMON_CORPSE_TIMED_DESPAWN, 30s);
                    ApplySummonAction(ACTION_SET_IMMUNE_FLAG);
                    break;
                case EVENT_LOOK_3:
                    me->SetFacingTo(0.3490f);
                    break;
                case EVENT_SUMMON_TALK1:
                    if (Creature* summon = FindSummon(NPC_TM_LOOKOUT))
                        summon->AI()->Talk(SAY_LOOKOUT_SAW);
                    me->SetFacingTo(0.4363f);
                    break;
                case EVENT_LOOK_4:
                    me->SetFacingTo(4.7510f);
                    me->HandleEmoteCommand(EMOTE_ONESHOT_NO);
                    Talk(SAY_EMOTE_HORSE_2);
                    break;
                case EVENT_SUMMON_TALK2:
                    me->SetFacingTo(0.4363f);
                    if (Creature* summon = FindSummon(NPC_TM_LOOKOUT))
                        summon->AI()->Talk(SAY_LOOKOUT_GO);
                    me->SetImmuneToNPC(true);
                    break;
                case EVENT_GUARDS_MOVING:
                    me->SetImmuneToNPC(false);
                    ApplySummonAction(ACTION_REMOVE_IMMUNE_FLAG);
                    _barnWave = true;
                    break;
                case EVENT_LOOK_5:
                    me->SetFacingTo(0.4886f);
                    Talk(SAY_ENTER_CHURCH);
                    break;
                case EVENT_SUMMON_GUARDS_2:
                    me->SummonCreature(NPC_TM_PROTECTOR, 2630.75f, 664.80f, 54.28f, 4.37f, TEMPSUMMON_CORPSE_TIMED_DESPAWN, 30s);
                    me->SummonCreature(NPC_TM_LOOKOUT, 2632.20f, 661.98f, 54.30f, 4.37f, TEMPSUMMON_CORPSE_TIMED_DESPAWN, 30s);
                    me->SummonCreature(NPC_TM_GUARDSMAN, 2630.02f, 662.75f, 54.28f, 4.37f, TEMPSUMMON_CORPSE_TIMED_DESPAWN, 30s);
                    me->SummonCreature(NPC_TM_GUARDSMAN, 2632.86f, 664.05f, 54.31f, 4.37f, TEMPSUMMON_CORPSE_TIMED_DESPAWN, 30s);
                    _churchWave = true;
                    break;
                case EVENT_SUMMON_TALK3:
                    if (Creature* summon = FindSummon(NPC_TM_LOOKOUT))
                        summon->AI()->Talk(SAY_LOOKOUT_CHURCH);
                    break;
                case EVENT_THRALL_TALK:
                    Talk(SAY_MEET_TARETHA);
                    me->SetNpcFlag(UNIT_NPC_FLAG_GOSSIP);
                    break;
                case EVENT_SUMMON_CHRONO:
                    if (Creature* epoch = me->SummonCreature(NPC_EPOCH_HUNTER, 2640.49f, 696.15f, 64.31f, 4.51f, TEMPSUMMON_MANUAL_DESPAWN))
                    {
                        epoch->SetImmuneToAll(true);
                        epoch->AI()->Talk(SAY_EPOCH_ENTER1);
                    }
                    break;
                case EVENT_THRALL_TALK_2:
                    me->SetFacingTo(2.60f);
                    Talk(SAY_EPOCH_WONDER);
                    break;
                case EVENT_TARETHA_FALL:
                    if (Creature* epoch = FindSummon(NPC_EPOCH_HUNTER))
                        epoch->AI()->Talk(SAY_EPOCH_ENTER2);
                    if (Creature* Taretha = ObjectAccessor::GetCreature(*me, instance->GetGuidData(DATA_TARETHA_GUID)))
                    {
                        Taretha->CastSpell(Taretha, SPELL_SHADOW_SPIKE);
                        Taretha->SetStandState(UNIT_STAND_STATE_DEAD);
                    }
                    break;
                case EVENT_THRALL_TALK_3:
                    if (Creature* Taretha = ObjectAccessor::GetCreature(*me, instance->GetGuidData(DATA_TARETHA_GUID)))
                    {
                        me->SetFacingToObject(Taretha);
                    }
                    Talk(SAY_EPOCH_KILL_TARETHA);
                    break;
                case EVENT_THRALL_MOVE_DOWN:
                    SetEscortPaused(false);
                    break;
                case EVENT_EPOCH_INTRO:
                    if (Creature* epoch = FindSummon(NPC_EPOCH_HUNTER))
                    {
                        me->SetFacingToObject(epoch);
                        epoch->SetFacingToObject(me);
                        epoch->AI()->Talk(SAY_EPOCH_ENTER3);
                    }
                    break;
                case EVENT_SUMMON_INFINITES:
                    me->SummonCreature(NPC_EPOCH_LOOKOUT, 2647.57f, 701.17f, 56.215f, 4.3f, TEMPSUMMON_MANUAL_DESPAWN);
                    me->SummonCreature(NPC_EPOCH_GUARDSMAN, 2629.46f, 704.76f, 56.286f, 4.98f, TEMPSUMMON_MANUAL_DESPAWN);
                    me->SummonCreature(NPC_EPOCH_PROTECTOR, 2640.14f, 709.44f, 56.135f, 4.70f, TEMPSUMMON_MANUAL_DESPAWN);
                    ApplySummonAction(ACTION_SET_IMMUNE_FLAG);
                    ApplySummonAction(ACTION_MOVE);
                    break;
                case EVENT_TRANSFORM:
                    ApplySummonAction(ACTION_TRANSFORM);
                    ApplySummonAction(ACTION_SET_IMMUNE_FLAG);
                    break;
                case EVENT_START_WAVE_1:
                    events.ScheduleEvent(EVENT_CHECK_WAVE_1, 500ms);
                    ApplySummonAction(ACTION_REMOVE_IMMUNE_FLAG);
                    ApplySummonAction(ACTION_START_COMBAT);
                    break;
                case EVENT_CHECK_WAVE_1:
                    if (!HasLivingWaveEnemies())
                    {
                        me->SummonCreature(NPC_INFINITE_SABOTEUR, 2599.57f, 683.72f, 55.975f, 0.05f, TEMPSUMMON_MANUAL_DESPAWN);
                        me->SummonCreature(NPC_INFINITE_SLAYER, 2599.57f, 677.0f, 55.975f, 0.05f, TEMPSUMMON_MANUAL_DESPAWN);
                        me->SummonCreature(NPC_INFINITE_DEFILER, 2592.57f, 680.0f, 55.975f, 0.05f, TEMPSUMMON_MANUAL_DESPAWN);
                        ApplySummonAction(ACTION_START_COMBAT);
                        events.ScheduleEvent(EVENT_CHECK_WAVE_2, 500ms);
                        break;
                    }
                    events.ScheduleEvent(EVENT_CHECK_WAVE_1, 500ms);
                    break;
                case EVENT_CHECK_WAVE_2:
                    if (!HasLivingWaveEnemies())
                    {
                        me->SummonCreature(NPC_INFINITE_SLAYER, 2642.62f, 701.43f, 55.965f, 4.46f, TEMPSUMMON_MANUAL_DESPAWN);
                        me->SummonCreature(NPC_INFINITE_SLAYER, 2638.62f, 701.43f, 55.965f, 4.46f, TEMPSUMMON_MANUAL_DESPAWN);
                        me->SummonCreature(NPC_INFINITE_SABOTEUR, 2638.62f, 705.43f, 55.965f, 4.46f, TEMPSUMMON_MANUAL_DESPAWN);
                        me->SummonCreature(NPC_INFINITE_DEFILER, 2642.62f, 705.43f, 55.965f, 4.46f, TEMPSUMMON_MANUAL_DESPAWN);
                        ApplySummonAction(ACTION_START_COMBAT);
                        events.ScheduleEvent(EVENT_CHECK_WAVE_3, 500ms);
                        break;
                    }
                    events.ScheduleEvent(EVENT_CHECK_WAVE_2, 500ms);
                    break;
                case EVENT_CHECK_WAVE_3:
                    if (!HasLivingWaveEnemies())
                    {
                        me->SetHomePosition(2634.79f, 672.964f, 54.8577f, 1.33f);
                        me->GetMotionMaster()->MoveTargetedHome();
                        events.ScheduleEvent(EVENT_CALL_EPOCH, 8s);
                        break;
                    }
                    events.ScheduleEvent(EVENT_CHECK_WAVE_3, 500ms);
                    break;
                case EVENT_CALL_EPOCH:
                    if (Creature* epoch = FindSummon(NPC_EPOCH_HUNTER))
                    {
                        epoch->SetImmuneToAll(false);
                        epoch->GetMotionMaster()->MovePoint(0, *me);
                        epoch->AI()->DoZoneInCombat();
                        if (!epoch->GetVictim())
                            epoch->AI()->AttackStart(me);
                    }
                    break;
                case EVENT_THRALL_FACE_TARETHA:
                    {
                        if (instance->GetBossState(DATA_EPOCH_HUNTER) != DONE)
                            break;
                        Map::PlayerList const& players = me->GetMap()->GetPlayers();
                        if (!players.IsEmpty())
                            for (Map::PlayerList::const_iterator itr = players.begin(); itr != players.end(); ++itr)
                                if (Player* player = itr->GetSource())
                                    player->KilledMonsterCredit(20156);

                        if (Creature* Taretha = ObjectAccessor::GetCreature(*me, instance->GetGuidData(DATA_TARETHA_GUID)))
                        {
                            me->SetFacingToObject(Taretha);
                        }
                        me->SetImmuneToNPC(true);
                        break;
                    }
                case EVENT_THRALL_TALK_4:
                    me->SetEmoteState(EMOTE_STATE_TALK);
                    Talk(SAY_GREET_TARETHA);
                    break;
                case EVENT_TARETHA_TALK_1:
                    me->SetEmoteState(EMOTE_STATE_NONE);
                    if (Creature* Taretha = ObjectAccessor::GetCreature(*me, instance->GetGuidData(DATA_TARETHA_GUID)))
                    {
                        Taretha->HandleEmoteCommand(EMOTE_ONESHOT_TALK);
                        Taretha->AI()->Talk(SAY_TARETHA_TALK1);
                    }
                    break;
                case EVENT_THRALL_TALK_5:
                    Talk(SAY_CHAT_TARETHA1);
                    break;
                case EVENT_SUMMON_EROZION:
                    if (Creature* erozion = me->SummonCreature(NPC_EROZION, 2646.31f, 680.01f, 55.36f, 3.76f, TEMPSUMMON_MANUAL_DESPAWN))
                        erozion->ReplaceAllNpcFlags(UNIT_NPC_FLAG_NONE);
                    break;
                case EVENT_EROZION_TALK_1:
                    if (Creature* erozion = FindSummon(NPC_EROZION))
                    {
                        erozion->CastSpell(erozion, SPELL_TELEPORT, true);
                        erozion->AI()->Talk(SAY_EROZION_1);
                    }
                    break;
                case EVENT_EROZION_ACTION_1:
                    if (Creature* erozion = FindSummon(NPC_EROZION))
                        erozion->CastSpell(erozion, SPELL_MEMORY_WIPE, false);
                    break;
                case EVENT_EROZION_TALK_2:
                    if (Creature* erozion = FindSummon(NPC_EROZION))
                        erozion->AI()->Talk(SAY_EROZION_2);
                    break;
                case EVENT_EROZION_TALK_3:
                    if (Creature* erozion = FindSummon(NPC_EROZION))
                        erozion->AI()->Talk(SAY_EROZION_3);
                    break;
                case EVENT_EROZION_ACTION_2:
                    if (Creature* erozion = FindSummon(NPC_EROZION))
                        erozion->CastSpell(erozion, SPELL_MEMORY_WIPE_RESUME, false);
                    break;
                case EVENT_THRALL_TALK_6:
                    Talk(SAY_EVENT_COMPLETE);
                    break;
                case EVENT_THRALL_RUN_AWAY:
                    ContinueEscort(102);
                    me->SetImmuneToAll(true);
                    me->SetReactState(REACT_PASSIVE);
                    break;
                case EVENT_TARETHA_TALK_2:
                    if (Creature* Taretha = ObjectAccessor::GetCreature(*me, instance->GetGuidData(DATA_TARETHA_GUID)))
                    {
                        Taretha->SetFacingToObject(me);
                        Taretha->AI()->Talk(SAY_TARETHA_TALK2);
                    }
                    break;
                case EVENT_RESUME_OUTRO:
                    if (Creature* taretha = ObjectAccessor::GetCreature(*me, instance->GetGuidData(DATA_TARETHA_GUID)))
                        taretha->AI()->DoAction(NPC_EPOCH_HUNTER);
                    break;
                case EVENT_EROZION_FLAGS:
                    if (Creature* erozion = FindSummon(NPC_EROZION))
                        erozion->SetNpcFlag(UNIT_NPC_FLAG_GOSSIP | UNIT_NPC_FLAG_QUESTGIVER);
                    break;
            }
        }

        void UpdateEscortAI(uint32 diff) override
        {
            if (!UpdateVictim())
                return;

            combatEvents.Update(diff);
            switch (combatEvents.ExecuteEvent())
            {
                case EVENT_CHECK_HEALTH:
                    if (me->HealthBelowPct(20))
                    {
                        Talk(SAY_RANDOM_LOW_HP);
                        break;
                    }
                    combatEvents.ScheduleEvent(EVENT_CHECK_HEALTH, 500ms);
                    break;
                case EVENT_SPELL_STRIKE:
                    me->CastSpell(me->GetVictim(), SPELL_STRIKE, false);
                    combatEvents.ScheduleEvent(EVENT_SPELL_STRIKE, 6s);
                    break;
                case EVENT_SPELL_SHIELD_BLOCK:
                    me->CastSpell(me, SPELL_SHIELD_BLOCK, false);
                    combatEvents.ScheduleEvent(EVENT_SPELL_SHIELD_BLOCK, 6s);
                    break;
            }

            DoMeleeAttackIfReady();
        }

        void StartSegment(uint32 first)
        {
            if (HasEscortState(STATE_ESCORT_ESCORTING))
                return;
            WaypointPath const* path = sWaypointMgr->GetPath(PATH_THRALL);
            if (!path)
                return;
            ResetPath();
            for (WaypointNode const& node : path->nodes)
                if (node.id >= first)
                    AddWaypoint(node.id, node.x, node.y, node.z, node.orientation.value_or(0.f), Milliseconds(node.delay), node.moveType == WAYPOINT_MOVE_TYPE_RUN);
            Start(true);
            SetDespawnAtEnd(false);
            SetDespawnAtFar(false);
        }

        void ContinueEscort(uint32 first)
        {
            if (HasEscortState(STATE_ESCORT_ESCORTING))
                SetEscortPaused(false);
            else
                StartSegment(first);
        }

        Creature* FindSummon(uint32 entry) const
        {
            for (ObjectGuid const& guid : summons)
                if (Creature* creature = ObjectAccessor::GetCreature(*me, guid))
                    if (creature->GetEntry() == entry && creature->IsAlive())
                        return creature;
            return nullptr;
        }

        bool HasLivingWaveEnemies() const
        {
            for (ObjectGuid const& guid : summons)
                if (Creature* creature = ObjectAccessor::GetCreature(*me, guid))
                    if (creature->IsAlive() && (creature->GetEntry() == NPC_EPOCH_GUARDSMAN ||
                        creature->GetEntry() == NPC_EPOCH_LOOKOUT || creature->GetEntry() == NPC_EPOCH_PROTECTOR ||
                        creature->GetEntry() == NPC_INFINITE_SLAYER || creature->GetEntry() == NPC_INFINITE_SABOTEUR ||
                        creature->GetEntry() == NPC_INFINITE_DEFILER))
                        return true;
            return false;
        }

        // AC uses SmartAI's DoAction/waypoint extensions for these event-only mobs.
        // Handle the same commands locally so TC SmartAI and unrelated spawns are unchanged.
        void ApplySummonAction(uint32 action)
        {
            std::vector<ObjectGuid> guids(summons.begin(), summons.end());
            uint8 guardsman = 0;
            for (ObjectGuid const& guid : guids)
                if (Creature* creature = ObjectAccessor::GetCreature(*me, guid))
                {
                    uint32 entry = creature->GetEntry();
                    bool town = entry == NPC_TM_GUARDSMAN || entry == NPC_TM_PROTECTOR || entry == NPC_TM_LOOKOUT;
                    bool disguised = entry == NPC_EPOCH_GUARDSMAN || entry == NPC_EPOCH_PROTECTOR || entry == NPC_EPOCH_LOOKOUT;
                    bool infinite = entry == NPC_INFINITE_SLAYER || entry == NPC_INFINITE_SABOTEUR || entry == NPC_INFINITE_DEFILER;
                    if (!creature->IsAlive() || (!town && !disguised && !infinite))
                        continue;
                    switch (action)
                    {
                        case ACTION_SET_IMMUNE_FLAG:
                            creature->SetImmuneToAll(true);
                            break;
                        case ACTION_REMOVE_IMMUNE_FLAG:
                            creature->SetImmuneToAll(false);
                            if (town)
                            {
                                uint32 path = entry == NPC_TM_GUARDSMAN ? 180920 + (guardsman++ % 2) : entry * 10;
                                creature->GetMotionMaster()->MovePath(path, false);
                            }
                            break;
                        case ACTION_MOVE:
                            creature->SetWalk(false);
                            if (entry == NPC_EPOCH_GUARDSMAN)
                                creature->GetMotionMaster()->MovePoint(1, 2631.97f, 692.97f, 55.89f);
                            else if (entry == NPC_EPOCH_PROTECTOR)
                                creature->GetMotionMaster()->MovePoint(1, 2638.23f, 697.06f, 55.875f);
                            else if (entry == NPC_EPOCH_LOOKOUT)
                                creature->GetMotionMaster()->MovePoint(1, 2643.37f, 696.66f, 55.805f);
                            break;
                        case ACTION_TRANSFORM:
                            if (disguised)
                                creature->UpdateEntry(entry == NPC_EPOCH_GUARDSMAN ? NPC_INFINITE_SLAYER :
                                    entry == NPC_EPOCH_LOOKOUT ? NPC_INFINITE_DEFILER : NPC_INFINITE_SABOTEUR);
                            break;
                        case ACTION_START_COMBAT:
                            if (disguised || infinite)
                            {
                                creature->SetImmuneToAll(false);
                                creature->AI()->DoZoneInCombat();
                                if (!creature->GetVictim())
                                    creature->AI()->AttackStart(me);
                            }
                            break;
                    }
                }
        }

    private:
        InstanceScript* instance;
        EventMap events;
        EventMap combatEvents;
        SummonList summons;

        bool _mounted = false;
        bool _outroStarted = false;
        bool _barnWave = false;
        bool _churchWave = false;
};

struct npc_taretha : public EscortAI
{
        npc_taretha(Creature* creature) : EscortAI(creature)
        {
            instance = creature->GetInstanceScript();
        }

        InstanceScript* instance;

        void DoAction(int32 /*param*/) override
        {
            me->SetStandState(UNIT_STAND_STATE_STAND);
            me->RemoveAllAuras();
            me->SetWalk(false);
            if (HasEscortState(STATE_ESCORT_ESCORTING))
                return;
            LoadPath(PATH_TARETHA);
            Start(false);
            SetDespawnAtEnd(false);
            SetDespawnAtFar(false);
        }

        void WaypointReached(uint32 waypointId, uint32 /*pathId*/) override
        {
            if (waypointId == 7)
            {
                me->SetWalk(true);
                Talk(SAY_TARETHA_FREE);
                me->HandleEmoteCommand(EMOTE_ONESHOT_CHEER);
                if (Creature* thrall = ObjectAccessor::GetCreature(*me, instance->GetGuidData(DATA_THRALL_GUID)))
                    thrall->AI()->DoAction(me->GetEntry());
            }
            else if (waypointId == 9)
                me->SetVisible(false);
        }

        void Reset() override
        {
            me->ReplaceAllNpcFlags(UNIT_NPC_FLAG_NONE);
            me->CastSpell(me, SPELL_SHADOW_PRISON, true);
        }

        void AttackStart(Unit*) override { }
        void MoveInLineOfSight(Unit*) override { }
};

void AddSC_old_hillsbrad()
{
    RegisterOldHillsbradCreatureAI(npc_erozion);
    RegisterOldHillsbradCreatureAI(npc_thrall_old_hillsbrad);
    RegisterOldHillsbradCreatureAI(npc_taretha);
}
