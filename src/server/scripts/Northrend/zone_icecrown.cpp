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

#include "ScriptMgr.h"
#include "CombatAI.h"
#include "Containers.h"
#include "Log.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "ObjectMgr.h"
#include "PassiveAI.h"
#include "Player.h"
#include "ScriptedCreature.h"
#include "ScriptedGossip.h"
#include "Spell.h"
#include "SpellAuras.h"
#include "SpellAuraEffects.h"
#include "SpellScript.h"
#include "TemporarySummon.h"
#include "Vehicle.h"
#include "WaypointManager.h"
#include "WorldSession.h"
#include <memory>

/*######
## npc_argent_valiant
######*/

enum ArgentValiant
{
    SPELL_CHARGE                = 63010,
    SPELL_SHIELD_BREAKER        = 65147,
    SPELL_KILL_CREDIT           = 63049
};

struct npc_argent_valiant : public ScriptedAI
{
    npc_argent_valiant(Creature* creature) : ScriptedAI(creature)
    {
        Initialize();
        creature->GetMotionMaster()->MovePoint(0, 8599.258f, 963.951f, 547.553f);
        creature->SetFaction(FACTION_FRIENDLY); //wrong faction in db?
    }

    void Initialize()
    {
        uiChargeTimer = 7000;
        uiShieldBreakerTimer = 10000;
    }

    uint32 uiChargeTimer;
    uint32 uiShieldBreakerTimer;

    void Reset() override
    {
        Initialize();
    }

    void MovementInform(uint32 uiType, uint32 /*uiId*/) override
    {
        if (uiType != POINT_MOTION_TYPE)
            return;

        me->SetFaction(FACTION_MONSTER);
    }

    void DamageTaken(Unit* pDoneBy, uint32& uiDamage, DamageEffectType /*damageType*/, SpellInfo const* /*spellInfo = nullptr*/) override
    {
        if (uiDamage > me->GetHealth() && pDoneBy && pDoneBy->GetTypeId() == TYPEID_PLAYER)
        {
            uiDamage = 0;
            pDoneBy->CastSpell(pDoneBy, SPELL_KILL_CREDIT, true);
            me->SetFaction(FACTION_FRIENDLY);
            me->DespawnOrUnsummon(5s);
            me->SetHomePosition(me->GetPositionX(), me->GetPositionY(), me->GetPositionZ(), me->GetOrientation());
            EnterEvadeMode();
        }
    }

    void UpdateAI(uint32 uiDiff) override
    {
        if (!UpdateVictim())
            return;

        if (uiChargeTimer <= uiDiff)
        {
            DoCastVictim(SPELL_CHARGE);
            uiChargeTimer = 7000;
        } else uiChargeTimer -= uiDiff;

        if (uiShieldBreakerTimer <= uiDiff)
        {
            DoCastVictim(SPELL_SHIELD_BREAKER);
            uiShieldBreakerTimer = 10000;
        } else uiShieldBreakerTimer -= uiDiff;

        DoMeleeAttackIfReady();
    }
};

/*######
## npc_guardian_pavilion
######*/

enum GuardianPavilion
{
    SPELL_TRESPASSER_H                            = 63987,
    AREA_SUNREAVER_PAVILION                       = 4676,

    AREA_SILVER_COVENANT_PAVILION                 = 4677,
    SPELL_TRESPASSER_A                            = 63986,
};

struct npc_guardian_pavilion : public ScriptedAI
{
    npc_guardian_pavilion(Creature* creature) : ScriptedAI(creature)
    {
        SetCombatMovement(false);
    }

    void MoveInLineOfSight(Unit* who) override

    {
        if (me->GetAreaId() != AREA_SUNREAVER_PAVILION && me->GetAreaId() != AREA_SILVER_COVENANT_PAVILION)
            return;

        if (!who || who->GetTypeId() != TYPEID_PLAYER || !me->IsHostileTo(who) || !me->isInBackInMap(who, 5.0f))
            return;

        if (who->HasAura(SPELL_TRESPASSER_H) || who->HasAura(SPELL_TRESPASSER_A))
            return;

        if (who->ToPlayer()->GetTeamId() == TEAM_ALLIANCE)
            who->CastSpell(who, SPELL_TRESPASSER_H, true);
        else
            who->CastSpell(who, SPELL_TRESPASSER_A, true);

    }
};

/*######
* npc_tournament_training_dummy
######*/
enum TournamentDummy
{
    NPC_CHARGE_TARGET         = 33272,
    NPC_MELEE_TARGET          = 33229,
    NPC_RANGED_TARGET         = 33243,

    SPELL_CHARGE_CREDIT       = 62658,
    SPELL_MELEE_CREDIT        = 62672,
    SPELL_RANGED_CREDIT       = 62673,

    SPELL_PLAYER_THRUST       = 62544,
    SPELL_PLAYER_BREAK_SHIELD = 62626,
    SPELL_PLAYER_CHARGE       = 62874,

    SPELL_RANGED_DEFEND       = 62719,
    SPELL_CHARGE_DEFEND       = 64100,
    SPELL_VULNERABLE          = 62665,

    SPELL_COUNTERATTACK       = 62709,

    EVENT_DUMMY_RECAST_DEFEND = 1,
    EVENT_DUMMY_RESET         = 2,
};

struct npc_tournament_training_dummy : ScriptedAI
{
    npc_tournament_training_dummy(Creature* creature) : ScriptedAI(creature)
    {
        Initialize();
        SetCombatMovement(false);
    }

    void Initialize()
    {
        isVulnerable = false;
    }

    EventMap events;
    bool isVulnerable;

    void Reset() override
    {
        me->SetControlled(true, UNIT_STATE_STUNNED);
        Initialize();

        events.Reset();
        events.ScheduleEvent(EVENT_DUMMY_RECAST_DEFEND, 5s);
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        if (!_EnterEvadeMode(why))
            return;

        Reset();
    }

    void DamageTaken(Unit* /*attacker*/, uint32& damage, DamageEffectType /*damageType*/, SpellInfo const* /*spellInfo = nullptr*/) override
    {
        damage = 0;
        events.RescheduleEvent(EVENT_DUMMY_RESET, 10s);
    }

    void SpellHit(WorldObject* caster, SpellInfo const* spellInfo) override
    {
        Unit* unitCaster = caster->ToUnit();
        if (!unitCaster)
            return;

        switch (me->GetEntry())
        {
            case NPC_CHARGE_TARGET:
                if (spellInfo->Id == SPELL_PLAYER_CHARGE)
                    if (isVulnerable)
                        DoCast(unitCaster, SPELL_CHARGE_CREDIT, true);
                break;
            case NPC_MELEE_TARGET:
                if (spellInfo->Id == SPELL_PLAYER_THRUST)
                {
                    DoCast(unitCaster, SPELL_MELEE_CREDIT, true);

                    if (Unit* target = unitCaster->GetVehicleBase())
                        DoCast(target, SPELL_COUNTERATTACK, true);
                }
                break;
            case NPC_RANGED_TARGET:
                if (spellInfo->Id == SPELL_PLAYER_BREAK_SHIELD)
                    if (isVulnerable)
                        DoCast(unitCaster, SPELL_RANGED_CREDIT, true);
                break;
        }

        if (spellInfo->Id == SPELL_PLAYER_BREAK_SHIELD)
            if (!me->HasAura(SPELL_CHARGE_DEFEND) && !me->HasAura(SPELL_RANGED_DEFEND))
                isVulnerable = true;
    }

    void UpdateAI(uint32 diff) override
    {
        events.Update(diff);

        switch (events.ExecuteEvent())
        {
            case EVENT_DUMMY_RECAST_DEFEND:
                switch (me->GetEntry())
                {
                    case NPC_CHARGE_TARGET:
                    {
                        if (!me->HasAura(SPELL_CHARGE_DEFEND))
                            DoCast(me, SPELL_CHARGE_DEFEND, true);
                        break;
                    }
                    case NPC_RANGED_TARGET:
                    {
                        Aura* defend = me->GetAura(SPELL_RANGED_DEFEND);
                        if (!defend || defend->GetStackAmount() < 3 || defend->GetDuration() <= 8000)
                            DoCast(me, SPELL_RANGED_DEFEND, true);
                        break;
                    }
                }
                isVulnerable = false;
                events.ScheduleEvent(EVENT_DUMMY_RECAST_DEFEND, 5s);
                break;
            case EVENT_DUMMY_RESET:
                if (UpdateVictim())
                {
                    EnterEvadeMode(EVADE_REASON_OTHER);
                    events.ScheduleEvent(EVENT_DUMMY_RESET, 10s);
                }
                break;
        }

        if (!UpdateVictim())
            return;

        if (!me->HasUnitState(UNIT_STATE_STUNNED))
            me->SetControlled(true, UNIT_STATE_STUNNED);
    }

    void MoveInLineOfSight(Unit* /*who*/) override { }

};

// Battle for Crusaders' Pinnacle
enum BlessedBanner
{
    SPELL_BLESSING_OF_THE_CRUSADE       = 58026,
    SPELL_THREAT_PULSE                  = 58113,
    SPELL_CRUSADERS_SPIRE_VICTORY       = 58084,
    SPELL_TORCH                         = 58121,

    NPC_BLESSED_BANNER                  = 30891,
    NPC_CRUSADER_LORD_DALFORS           = 31003,
    NPC_ARGENT_BATTLE_PRIEST            = 30919,
    NPC_ARGENT_MASON                    = 30900,
    NPC_REANIMATED_CAPTAIN              = 30986,
    NPC_SCOURGE_DRUDGE                  = 30984,
    NPC_HIDEOUS_PLAGEBRINGER            = 30987,
    NPC_HALOF_THE_DEATHBRINGER          = 30989,
    NPC_LK                              = 31013,

    BANNER_SAY                          = 0, // "The Blessed Banner of the Crusade has been planted.\n Defend the banner from all attackers!"
    DALFORS_SAY_PRE_1                   = 0, // "BY THE LIGHT! Those damned monsters! Look at what they've done to our people!"
    DALFORS_SAY_PRE_2                   = 1, // "Burn it down, boys. Burn it all down."
    DALFORS_SAY_START                   = 2, // "Let 'em come. They'll pay for what they've done!"
    DALFORS_YELL_FINISHED               = 3, // "We've done it, lads! We've taken the pinnacle from the Scourge! Report to Father Gustav at once and tell him the good news! We're gonna get to buildin' and settin' up! Go!"
    LK_TALK_1                           = 0, // "Leave no survivors!"
    LK_TALK_2                           = 1, // "Cower before my terrible creations!"
    LK_TALK_3                           = 2, // "Feast my children! Feast upon the flesh of the living!"
    LK_TALK_4                           = 3, // "Lay down your arms and surrender your souls!"

    EVENT_SPAWN                         = 1,
    EVENT_INTRO_1                       = 2,
    EVENT_INTRO_2                       = 3,
    EVENT_INTRO_3                       = 4,
    EVENT_MASON_ACTION                  = 5,
    EVENT_START_FIGHT                   = 6,
    EVENT_WAVE_SPAWN                    = 7,
    EVENT_HALOF                         = 8,
    EVENT_ENDED                         = 9,
};

Position const DalforsPos[3] =
{
    {6458.703f, 403.858f, 490.498f, 3.1205f}, // Dalfors spawn point
    {6422.950f, 423.335f, 510.451f, 0.0f}, // Dalfors intro pos
    {6426.343f, 420.515f, 508.650f, 0.0f}, // Dalfors fight pos
};

Position const Priest1Pos[2] =
{
    {6462.025f, 403.681f, 489.721f, 3.1007f}, // priest1 spawn point
    {6421.480f, 423.576f, 510.781f, 5.7421f}, // priest1 intro pos
};

Position const Priest2Pos[2] =
{
    {6463.969f, 407.198f, 489.240f, 2.2689f}, // priest2 spawn point
    {6419.778f, 421.404f, 510.972f, 5.7421f}, // priest2 intro pos
};

Position const Priest3Pos[2] =
{
    {6464.371f, 400.944f, 489.186f, 6.1610f}, // priest3 spawn point
    {6423.516f, 425.782f, 510.774f, 5.7421f}, // priest3 intro pos
};

Position const Mason1Pos[3] =
{
    {6462.929f, 409.826f, 489.392f, 3.0968f}, // mason1 spawn point
    {6428.163f, 421.960f, 508.297f, 0.0f}, // mason1 intro pos
    {6414.335f, 454.904f, 511.395f, 2.8972f}, // mason1 action pos
};

Position const Mason2Pos[3] =
{
    {6462.650f, 405.670f, 489.576f, 2.9414f}, // mason2 spawn point
    {6426.250f, 419.194f, 508.219f, 0.0f}, // mason2 intro pos
    {6415.014f, 446.849f, 511.395f, 3.1241f}, // mason2 action pos
};

Position const Mason3Pos[3] =
{
    {6462.646f, 401.218f, 489.601f, 2.7864f}, // mason3 spawn point
    {6423.855f, 416.598f, 508.305f, 0.0f}, // mason3 intro pos
    {6417.070f, 438.824f, 511.395f, 3.6651f}, // mason3 action pos
};

struct npc_blessed_banner : public ScriptedAI
{
    npc_blessed_banner(Creature* creature) : ScriptedAI(creature), Summons(me)
    {
        HalofSpawned = false;
        PhaseCount = 0;

        SetCombatMovement(false);
    }

    EventMap events;

    bool HalofSpawned;

    uint32 PhaseCount;

    SummonList Summons;

    ObjectGuid guidDalfors;
    ObjectGuid guidPriest[3];
    ObjectGuid guidMason[3];
    ObjectGuid guidHalof;

    void Reset() override
    {
        me->SetRegenerateHealth(false);
        DoCast(SPELL_THREAT_PULSE);
        Talk(BANNER_SAY);
        events.ScheduleEvent(EVENT_SPAWN, 3s);
    }

    void JustEngagedWith(Unit* /*who*/) override { }

    void MoveInLineOfSight(Unit* /*who*/) override { }

    void JustSummoned(Creature* summon) override
    {
        Summons.Summon(summon);
        if (summon->GetEntry() == NPC_SCOURGE_DRUDGE || summon->GetEntry() == NPC_REANIMATED_CAPTAIN || summon->GetEntry() == NPC_HIDEOUS_PLAGEBRINGER || summon->GetEntry() == NPC_HALOF_THE_DEATHBRINGER)
        {
            summon->SetHomePosition(DalforsPos[2]);
            summon->SetReactState(REACT_PASSIVE);
            summon->EngageWithTarget(me);
            SetAggressiveStateAfter(2s, summon, true);
        }
    }

    void JustDied(Unit* /*killer*/) override
    {
        Summons.DespawnAll();
        me->DespawnOrUnsummon();
    }

    void UpdateAI(uint32 diff) override
    {
        events.Update(diff);

        switch (events.ExecuteEvent())
        {
            case EVENT_SPAWN:
                {
                    if (Creature* Dalfors = DoSummon(NPC_CRUSADER_LORD_DALFORS, DalforsPos[0]))
                    {
                        guidDalfors = Dalfors->GetGUID();
                        Dalfors->GetMotionMaster()->MovePoint(0, DalforsPos[1]);
                    }
                    if (Creature* Priest1 = DoSummon(NPC_ARGENT_BATTLE_PRIEST, Priest1Pos[0]))
                    {
                        guidPriest[0] = Priest1->GetGUID();
                        Priest1->GetMotionMaster()->MovePoint(0, Priest1Pos[1]);
                    }
                    if (Creature* Priest2 = DoSummon(NPC_ARGENT_BATTLE_PRIEST, Priest2Pos[0]))
                    {
                        guidPriest[1] = Priest2->GetGUID();
                        Priest2->GetMotionMaster()->MovePoint(0, Priest2Pos[1]);
                    }
                    if (Creature* Priest3 = DoSummon(NPC_ARGENT_BATTLE_PRIEST, Priest3Pos[0]))
                    {
                        guidPriest[2] = Priest3->GetGUID();
                        Priest3->GetMotionMaster()->MovePoint(0, Priest3Pos[1]);
                    }
                    if (Creature* Mason1 = DoSummon(NPC_ARGENT_MASON, Mason1Pos[0]))
                    {
                        guidMason[0] = Mason1->GetGUID();
                        Mason1->GetMotionMaster()->MovePoint(0, Mason1Pos[1]);
                    }
                    if (Creature* Mason2 = DoSummon(NPC_ARGENT_MASON, Mason2Pos[0]))
                    {
                        guidMason[1] = Mason2->GetGUID();
                        Mason2->GetMotionMaster()->MovePoint(0, Mason2Pos[1]);
                    }
                    if (Creature* Mason3 = DoSummon(NPC_ARGENT_MASON, Mason3Pos[0]))
                    {
                        guidMason[2] = Mason3->GetGUID();
                        Mason3->GetMotionMaster()->MovePoint(0, Mason3Pos[1]);
                    }
                    events.ScheduleEvent(EVENT_INTRO_1, 15s);
                }
                break;
            case EVENT_INTRO_1:
                {
                    if (Creature* Dalfors = ObjectAccessor::GetCreature(*me, guidDalfors))
                        Dalfors->AI()->Talk(DALFORS_SAY_PRE_1);
                    events.ScheduleEvent(EVENT_INTRO_2, 5s);
                }
                break;
            case EVENT_INTRO_2:
                {
                    if (Creature* Dalfors = ObjectAccessor::GetCreature(*me, guidDalfors))
                    {
                        Dalfors->SetFacingTo(6.215f);
                        Dalfors->AI()->Talk(DALFORS_SAY_PRE_2);
                    }
                events.ScheduleEvent(EVENT_INTRO_3, 5s);
                }
                break;
            case EVENT_INTRO_3:
                {
                    if (Creature* Dalfors = ObjectAccessor::GetCreature(*me, guidDalfors))
                    {
                        Dalfors->GetMotionMaster()->MovePoint(0, DalforsPos[2]);
                        Dalfors->SetHomePosition(DalforsPos[2]);
                    }
                    if (Creature* Priest1 = ObjectAccessor::GetCreature(*me, guidPriest[0]))
                    {
                        Priest1->SetFacingTo(5.7421f);
                        Priest1->SetHomePosition(Priest1Pos[1]);
                    }
                    if (Creature* Priest2 = ObjectAccessor::GetCreature(*me, guidPriest[1]))
                    {
                        Priest2->SetFacingTo(5.7421f);
                        Priest2->SetHomePosition(Priest2Pos[1]);
                    }
                    if (Creature* Priest3 = ObjectAccessor::GetCreature(*me, guidPriest[2]))
                    {
                        Priest3->SetFacingTo(5.7421f);
                        Priest3->SetHomePosition(Priest3Pos[1]);
                    }
                    if (Creature* Mason1 = ObjectAccessor::GetCreature(*me, guidMason[0]))
                    {
                        Mason1->GetMotionMaster()->MovePoint(0, Mason1Pos[2]);
                        Mason1->SetHomePosition(Mason1Pos[2]);
                    }
                    if (Creature* Mason2 = ObjectAccessor::GetCreature(*me, guidMason[1]))
                    {
                        Mason2->GetMotionMaster()->MovePoint(0, Mason2Pos[2]);
                        Mason2->SetHomePosition(Mason2Pos[2]);
                    }
                    if (Creature* Mason3 = ObjectAccessor::GetCreature(*me, guidMason[2]))
                    {
                        Mason3->GetMotionMaster()->MovePoint(0, Mason3Pos[2]);
                        Mason3->SetHomePosition(Mason3Pos[2]);
                    }
                    events.ScheduleEvent(EVENT_START_FIGHT, 5s);
                    events.ScheduleEvent(EVENT_MASON_ACTION, 15s);
                }
                break;
            case EVENT_MASON_ACTION:
                {
                    if (Creature* Mason1 = ObjectAccessor::GetCreature(*me, guidMason[0]))
                    {
                        Mason1->SetFacingTo(2.8972f);
                        Mason1->AI()->SetData(1, 1); // triggers SAI actions on npc
                    }
                    if (Creature* Mason2 = ObjectAccessor::GetCreature(*me, guidMason[1]))
                    {
                        Mason2->SetFacingTo(3.1241f);
                        Mason2->AI()->SetData(1, 1); // triggers SAI actions on npc
                    }
                    if (Creature* Mason3 = ObjectAccessor::GetCreature(*me, guidMason[2]))
                    {
                        Mason3->SetFacingTo(3.6651f);
                        Mason3->AI()->SetData(1, 1); // triggers SAI actions on npc
                    }
                }
                break;
            case EVENT_START_FIGHT:
                {
                    if (Creature* LK = GetClosestCreatureWithEntry(me, NPC_LK, 100))
                        LK->AI()->Talk(LK_TALK_1);
                    if (Creature* Dalfors = ObjectAccessor::GetCreature(*me, guidDalfors))
                        Dalfors->AI()->Talk(DALFORS_SAY_START);
                    events.ScheduleEvent(EVENT_WAVE_SPAWN, 1s);
                }
                break;
            case EVENT_WAVE_SPAWN:
                {
                    if (PhaseCount == 3)
                    {
                        if (Creature* LK = GetClosestCreatureWithEntry(me, NPC_LK, 100))
                            LK->AI()->Talk(LK_TALK_2);
                    }
                    else if (PhaseCount == 6)
                    {
                        if (Creature* LK = GetClosestCreatureWithEntry(me, NPC_LK, 100))
                            LK->AI()->Talk(LK_TALK_3);
                    }
                    DoSummon(NPC_SCOURGE_DRUDGE, Mason3Pos[0]);
                    if (urand(0, 1) == 0)
                    {
                        DoSummon(NPC_HIDEOUS_PLAGEBRINGER, Mason1Pos[0]);
                        DoSummon(NPC_HIDEOUS_PLAGEBRINGER, Mason2Pos[0]);
                    }
                    else
                    {
                        DoSummon(NPC_REANIMATED_CAPTAIN, Mason1Pos[0]);
                        DoSummon(NPC_REANIMATED_CAPTAIN, Mason2Pos[0]);
                    }

                    PhaseCount++;

                    if (PhaseCount < 8)
                        events.ScheduleEvent(EVENT_WAVE_SPAWN, 10s, 20s);
                    else
                        events.ScheduleEvent(EVENT_HALOF, 10s, 20s);
                }
                break;
            case EVENT_HALOF:
                {
                    if (Creature* LK = GetClosestCreatureWithEntry(me, NPC_LK, 100))
                        LK->AI()->Talk(LK_TALK_4);

                    DoSummon(NPC_SCOURGE_DRUDGE, Mason1Pos[0]);
                    DoSummon(NPC_SCOURGE_DRUDGE, Mason2Pos[0]);

                    if (Creature* tempsum = DoSummon(NPC_HALOF_THE_DEATHBRINGER, DalforsPos[0]))
                    {
                        HalofSpawned = true;
                        guidHalof = tempsum->GetGUID();
                    }
                }
                break;
            case EVENT_ENDED:
                {
                    Summons.DespawnAll();
                    me->DespawnOrUnsummon();
                }
                break;
        }

        if (PhaseCount == 8)
            if (Creature* Halof = ObjectAccessor::GetCreature(*me, guidHalof))
                if (Halof->isDead())
                {
                    DoCast(me, SPELL_CRUSADERS_SPIRE_VICTORY, true);
                    Summons.DespawnEntry(NPC_HIDEOUS_PLAGEBRINGER);
                    Summons.DespawnEntry(NPC_REANIMATED_CAPTAIN);
                    Summons.DespawnEntry(NPC_SCOURGE_DRUDGE);
                    Summons.DespawnEntry(NPC_HALOF_THE_DEATHBRINGER);
                    if (Creature* Dalfors = ObjectAccessor::GetCreature(*me, guidDalfors))
                        Dalfors->AI()->Talk(DALFORS_YELL_FINISHED);
                    events.ScheduleEvent(EVENT_ENDED, 10s);
                }
    }
};

/*######
## Borrowed Technology - Id: 13291, The Solution Solution (daily) - Id: 13292, Volatility - Id: 13239, Volatiliy - Id: 13261 (daily)
######*/

enum BorrowedTechnologyAndVolatility
{
    // Spells
    SPELL_GRAB             = 59318,
    SPELL_PING_BUNNY       = 59375,
    SPELL_IMMOLATION       = 54690,
    SPELL_EXPLOSION        = 59335,
    SPELL_RIDE             = 59319,

    // Points
    POINT_GRAB_DECOY       = 1,
    POINT_FLY_AWAY         = 2,

    // Events
    EVENT_FLY_AWAY         = 1
};

struct npc_frostbrood_skytalon : public VehicleAI
{
    npc_frostbrood_skytalon(Creature* creature) : VehicleAI(creature) { }

    EventMap events;

    void IsSummonedBy(WorldObject* summoner) override
    {
        me->GetMotionMaster()->MovePoint(POINT_GRAB_DECOY, summoner->GetPositionX(), summoner->GetPositionY(), summoner->GetPositionZ());
    }

    void MovementInform(uint32 type, uint32 id) override
    {
        if (type != POINT_MOTION_TYPE)
            return;

        if (id == POINT_GRAB_DECOY)
            if (TempSummon* summon = me->ToTempSummon())
                if (Unit* summoner = summon->GetSummonerUnit())
                    DoCast(summoner, SPELL_GRAB);
    }

    void UpdateAI(uint32 diff) override
    {
        VehicleAI::UpdateAI(diff);
        events.Update(diff);

        while (uint32 eventId = events.ExecuteEvent())
        {
            if (eventId == EVENT_FLY_AWAY)
            {
                Position randomPosOnRadius;
                randomPosOnRadius.m_positionZ = (me->GetPositionZ() + 40.0f);
                me->GetNearPoint2D(nullptr, randomPosOnRadius.m_positionX, randomPosOnRadius.m_positionY, 40.0f, me->GetAbsoluteAngle(me));
                me->GetMotionMaster()->MovePoint(POINT_FLY_AWAY, randomPosOnRadius);
            }
        }
    }

    void SpellHit(WorldObject* /*caster*/, SpellInfo const* spellInfo) override
    {
        switch (spellInfo->Id)
        {
            case SPELL_EXPLOSION:
                DoCast(me, SPELL_IMMOLATION);
                break;
            case SPELL_RIDE:
                DoCastAOE(SPELL_PING_BUNNY);
                events.ScheduleEvent(EVENT_FLY_AWAY, 100ms);
                break;
        }
    }
};

/*######
## Quest 12887, 12892: It's All Fun and Games
######*/

// 55288 - It's All Fun and Games: The Ocular On Death
class spell_icecrown_the_ocular_on_death : public SpellScript
{
    PrepareSpellScript(spell_icecrown_the_ocular_on_death);

    bool Validate(SpellInfo const* spellInfo) override
    {
        return ValidateSpellInfo({ uint32(spellInfo->GetEffect(EFFECT_0).CalcValue()) });
    }

    void HandleScript(SpellEffIndex /*effIndex*/)
    {
        if (Player* target = GetHitPlayer())
            target->CastSpell(target, uint32(GetEffectValue()));
    }

    void Register() override
    {
        OnEffectHitTarget += SpellEffectFn(spell_icecrown_the_ocular_on_death::HandleScript, EFFECT_0, SPELL_EFFECT_SCRIPT_EFFECT);
    }
};

/*######
## Quest 14077, 14144: The Light's Mercy
######*/

// 66411 - Summon Tualiq Proxy
class spell_icecrown_summon_tualiq_proxy : public SpellScript
{
    PrepareSpellScript(spell_icecrown_summon_tualiq_proxy);

    void SetDest(SpellDestination& dest)
    {
        Position const offset = { 0.0f, 0.0f, 30.0f, 0.0f };
        dest.RelocateOffset(offset);
    }

    void Register() override
    {
        OnDestinationTargetSelect += SpellDestinationTargetSelectFn(spell_icecrown_summon_tualiq_proxy::SetDest, EFFECT_0, TARGET_DEST_CASTER);
    }
};

/*######
## Quest 14076 & 14092: Breakfast Of Champions
######*/

enum BreakfastOfChampions
{
    SPELL_SUMMON_DEEP_JORMUNGAR     = 66510,
    SPELL_STORMFORGED_MOLE_MACHINE  = 66492
};

// 66512 - Pound Drum
class spell_icecrown_pound_drum : public SpellScript
{
    PrepareSpellScript(spell_icecrown_pound_drum);

    bool Validate(SpellInfo const* /*spell*/) override
    {
        return ValidateSpellInfo({ SPELL_SUMMON_DEEP_JORMUNGAR, SPELL_STORMFORGED_MOLE_MACHINE });
    }

    void HandleSummon()
    {
        GetCaster()->CastSpell(GetCaster(), roll_chance_i(50) ? SPELL_SUMMON_DEEP_JORMUNGAR : SPELL_STORMFORGED_MOLE_MACHINE, true);
    }

    void Register() override
    {
        OnCast += SpellCastFn(spell_icecrown_pound_drum::HandleSummon);
    }
};

/*######
## Quest 14112 & 14145: What Do You Feed a Yeti, Anyway?
######*/

enum ChumTheWaterSummons
{
    SPELL_SUMMON_ANGRY_KVALDIR           = 66737,
    SPELL_SUMMON_NORTH_SEA_MAKO          = 66738,
    SPELL_SUMMON_NORTH_SEA_THRESHER      = 66739,
    SPELL_SUMMON_NORTH_SEA_BLUE_SHARK    = 66740
};

std::array<uint32, 4> const ChumTheWaterSummonSpells =
{
    SPELL_SUMMON_ANGRY_KVALDIR,
    SPELL_SUMMON_NORTH_SEA_MAKO,
    SPELL_SUMMON_NORTH_SEA_THRESHER,
    SPELL_SUMMON_NORTH_SEA_BLUE_SHARK
};

// 66741 - Chum the Water
class spell_icecrown_chum_the_water : public SpellScript
{
    PrepareSpellScript(spell_icecrown_chum_the_water);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo(ChumTheWaterSummonSpells);
    }

    void HandleScript(SpellEffIndex /*effIndex*/)
    {
        Unit* caster = GetCaster();
        caster->CastSpell(caster, Trinity::Containers::SelectRandomContainerElement(ChumTheWaterSummonSpells));
    }

    void Register() override
    {
        OnEffectHit += SpellEffectFn(spell_icecrown_chum_the_water::HandleScript, EFFECT_0, SPELL_EFFECT_SCRIPT_EFFECT);
    }
};

/*######
## Quest 13121: Through the Eye
######*/

enum ThroughTheEye
{
    SPELL_SUMMON_IMAGE_OF_VARDMADRA        = 57891,
    SPELL_SUMMON_IMAGE_OF_SHADOW_CULTIST   = 57885,
    SPELL_USING_THE_EYE_OF_THE_LK          = 57889,
    TEXT_USING_THE_EYE_OF_THE_LK           = 31493
};

// 25732 - Through the Eye: Eye of the Lich King
class spell_icecrown_through_the_eye_the_eye_of_the_lk : public AuraScript
{
    PrepareAuraScript(spell_icecrown_through_the_eye_the_eye_of_the_lk);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_SUMMON_IMAGE_OF_VARDMADRA, SPELL_SUMMON_IMAGE_OF_SHADOW_CULTIST }) &&
            sObjectMgr->GetBroadcastText(TEXT_USING_THE_EYE_OF_THE_LK);
    }

    void AfterApply(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        if (Player* target = GetTarget()->ToPlayer())
            target->Unit::Whisper(TEXT_USING_THE_EYE_OF_THE_LK, target, true);
    }

    void AfterRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        Unit* target = GetTarget();
        target->CastSpell(target, SPELL_SUMMON_IMAGE_OF_VARDMADRA, true);
        target->CastSpell(target, SPELL_SUMMON_IMAGE_OF_SHADOW_CULTIST, true);
    }

    void Register() override
    {
        AfterEffectApply += AuraEffectApplyFn(spell_icecrown_through_the_eye_the_eye_of_the_lk::AfterApply, EFFECT_0, SPELL_AURA_PERIODIC_TRIGGER_SPELL, AURA_EFFECT_HANDLE_REAL);
        AfterEffectRemove += AuraEffectApplyFn(spell_icecrown_through_the_eye_the_eye_of_the_lk::AfterRemove, EFFECT_0, SPELL_AURA_PERIODIC_TRIGGER_SPELL, AURA_EFFECT_HANDLE_REAL);
    }
};

// 57884 - Through the Eye: Kill Credit to Master
class spell_icecrown_through_the_eye_kill_credit_to_master : public SpellScript
{
    PrepareSpellScript(spell_icecrown_through_the_eye_kill_credit_to_master);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_USING_THE_EYE_OF_THE_LK });
    }

    void HandleScript(SpellEffIndex /*effIndex*/)
    {
        GetHitUnit()->RemoveAurasDueToSpell(SPELL_USING_THE_EYE_OF_THE_LK);
    }

    void Register() override
    {
        OnEffectHitTarget += SpellEffectFn(spell_icecrown_through_the_eye_kill_credit_to_master::HandleScript, EFFECT_1, SPELL_EFFECT_SCRIPT_EFFECT);
    }
};

/*######
## Quest 13008: Scourge Tactics
######*/

// 56515 - Summon Freed Crusader
class spell_icecrown_summon_freed_crusader : public SpellScript
{
    PrepareSpellScript(spell_icecrown_summon_freed_crusader);

    bool Validate(SpellInfo const* spellInfo) override
    {
        return ValidateSpellInfo({ uint32(spellInfo->GetEffect(EFFECT_0).CalcValue()) });
    }

    void HandleScript(SpellEffIndex /*effIndex*/)
    {
        GetHitUnit()->CastSpell(GetCaster(), uint32(GetEffectValue()), true);
    }

    void Register() override
    {
        OnEffectHitTarget += SpellEffectFn(spell_icecrown_summon_freed_crusader::HandleScript, EFFECT_0, SPELL_EFFECT_SCRIPT_EFFECT);
    }
};

/*######
## Quest 13236, 13395: Army of the Damned
######*/

enum ArmyOfTheDamned
{
    SPELL_GIFT_OF_THE_LICH_KING     = 58915,
    SPELL_CONSUME_MINIONS           = 58919
};

// 58916 - Gift of the Lich King
class spell_icecrown_gift_of_the_lich_king : public SpellScript
{
    PrepareSpellScript(spell_icecrown_gift_of_the_lich_king);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_GIFT_OF_THE_LICH_KING });
    }

    void HandleScript(SpellEffIndex /*effIndex*/)
    {
        GetCaster()->CastSpell(GetHitUnit(), SPELL_GIFT_OF_THE_LICH_KING);
    }

    void Register() override
    {
        OnEffectHitTarget += SpellEffectFn(spell_icecrown_gift_of_the_lich_king::HandleScript, EFFECT_0, SPELL_EFFECT_SCRIPT_EFFECT);
    }
};

// 58917 - Consume Minions
class spell_icecrown_consume_minions : public SpellScript
{
    PrepareSpellScript(spell_icecrown_consume_minions);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_CONSUME_MINIONS });
    }

    void HandleScript(SpellEffIndex /*effIndex*/)
    {
        GetCaster()->CastSpell(GetHitUnit(), SPELL_CONSUME_MINIONS);
    }

    void Register() override
    {
        OnEffectHitTarget += SpellEffectFn(spell_icecrown_consume_minions::HandleScript, EFFECT_0, SPELL_EFFECT_SCRIPT_EFFECT);
    }
};

/*######
## Quest 12995: Leave Our Mark
######*/

enum LeaveOurMark
{
    NPC_LEAVE_OUR_MARK_KILL_CREDIT_BUNNY     = 30220
};

// 23301 - Ebon Blade Banner
class spell_icecrown_ebon_blade_banner : public SpellScript
{
    PrepareSpellScript(spell_icecrown_ebon_blade_banner);

    void HandleScript(SpellEffIndex /*effIndex*/)
    {
        if (Player* caster = GetCaster()->ToPlayer())
            caster->KilledMonsterCredit(NPC_LEAVE_OUR_MARK_KILL_CREDIT_BUNNY);
    }

    void Register() override
    {
        OnEffectHitTarget += SpellEffectFn(spell_icecrown_ebon_blade_banner::HandleScript, EFFECT_1, SPELL_EFFECT_SCRIPT_EFFECT);
    }
};

/*######
## Quest 13400: The Hunter and the Prince
######*/

enum TheHunterAndThePrince
{
    SPELL_ILLIDAN_KILL_CREDIT      = 61748
};

// 61752 - Illidan Kill Credit Master
class spell_icecrown_illidan_kill_credit_master : public SpellScript
{
   PrepareSpellScript(spell_icecrown_illidan_kill_credit_master);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_ILLIDAN_KILL_CREDIT });
    }

    void HandleDummy(SpellEffIndex /*effIndex*/)
    {
        Unit* caster = GetCaster();
        if (caster->IsVehicle())
            if (Unit* passenger = caster->GetVehicleKit()->GetPassenger(0))
                passenger->CastSpell(passenger, SPELL_ILLIDAN_KILL_CREDIT, true);
    }

    void Register() override
    {
        OnEffectHitTarget += SpellEffectFn(spell_icecrown_illidan_kill_credit_master::HandleDummy, EFFECT_0, SPELL_EFFECT_DUMMY);
    }
};

/*######
## Quest 13280, 13283: King of the Mountain
######*/

enum KingOfTheMountain
{
    NPC_KING_OF_THE_MOUNTAINT_KC         = 31766,
    SPELL_PLANT_HORDE_BATTLE_STANDARD    = 59643,
    SPELL_HORDE_BATTLE_STANDARD_STATE    = 59642,
    SPELL_ALLIANCE_BATTLE_STANDARD_STATE = 4339,
    SPELL_JUMP_ROCKET_BLAST              = 4340
};

// 4338 - Plant Alliance Battle Standard
// 59643 - Plant Horde Battle Standard
class spell_icecrown_plant_battle_standard : public SpellScript
{
    PrepareSpellScript(spell_icecrown_plant_battle_standard);

    void HandleDummy(SpellEffIndex /*effIndex*/)
    {
        Unit* caster = GetCaster();
        Unit* target = GetHitUnit();
        uint32 triggeredSpellID = SPELL_ALLIANCE_BATTLE_STANDARD_STATE;

        caster->HandleEmoteCommand(EMOTE_ONESHOT_ROAR);
        if (caster->IsVehicle())
            if (Unit* player = caster->GetVehicleKit()->GetPassenger(0))
                player->ToPlayer()->KilledMonsterCredit(NPC_KING_OF_THE_MOUNTAINT_KC);

        if (GetSpellInfo()->Id == SPELL_PLANT_HORDE_BATTLE_STANDARD)
            triggeredSpellID = SPELL_HORDE_BATTLE_STANDARD_STATE;

        target->RemoveAllAuras();
        target->CastSpell(target, triggeredSpellID, true);
    }

    void Register() override
    {
        OnEffectHitTarget += SpellEffectFn(spell_icecrown_plant_battle_standard::HandleDummy, EFFECT_0, SPELL_EFFECT_DUMMY);
    }
};

// 4336 - Jump Jets
class spell_icecrown_jump_jets : public SpellScript
{
    PrepareSpellScript(spell_icecrown_jump_jets);

    void HandleCast()
    {
        Unit* caster = GetCaster();
        if (caster->IsVehicle())
            if (Unit* rocketBunny = caster->GetVehicleKit()->GetPassenger(1))
                rocketBunny->CastSpell(rocketBunny, SPELL_JUMP_ROCKET_BLAST, true);
    }

    void Register() override
    {
        OnCast += SpellCastFn(spell_icecrown_jump_jets::HandleCast);
    }
};

/*######
## Quest 13291: Borrowed Technology / 13292: The Solution Solution (Daily) / 13239: Volatility / 13261: Volatiliy (Daily)
######*/

enum BorrowedTechnology
{
    SPELL_RIDE_FROST_WYRM         = 59319
};

// 59318 - Grab Fake Soldier
class spell_icecrown_grab_fake_soldier : public SpellScript
{
    PrepareSpellScript(spell_icecrown_grab_fake_soldier);

    bool Validate(SpellInfo const* /*spell*/) override
    {
        return ValidateSpellInfo({ SPELL_RIDE_FROST_WYRM });
    }

    void HandleDummy(SpellEffIndex /*effIndex*/)
    {
        if (!GetHitCreature())
            return;
        // TO DO: Being triggered is hack, but in checkcast it doesn't pass aurastate requirements.
        // Beside that the decoy won't keep it's freeze animation state when enter.
        GetHitCreature()->CastSpell(GetCaster(), SPELL_RIDE_FROST_WYRM, true);
    }

    void Register() override
    {
        OnEffectHitTarget += SpellEffectFn(spell_icecrown_grab_fake_soldier::HandleDummy, EFFECT_0, SPELL_EFFECT_DUMMY);
    }
};

// 59303 - Summon Frost Wyrm
class spell_icecrown_summon_frost_wyrm : public SpellScript
{
    PrepareSpellScript(spell_icecrown_summon_frost_wyrm);

    void SetDest(SpellDestination& dest)
    {
        // Adjust effect summon position
        Position const offset = { 0.0f, 0.0f, 20.0f, 0.0f };
        dest.RelocateOffset(offset);
    }

    void Register() override
    {
        OnDestinationTargetSelect += SpellDestinationTargetSelectFn(spell_icecrown_summon_frost_wyrm::SetDest, EFFECT_0, TARGET_DEST_CASTER_BACK);
    }
};

/*######
## Quest 12847: Second Chances
######*/

// 12601 - Second Chances: Summon Landgren's Soul Moveto Target Bunny
class spell_icecrown_summon_soul_moveto_bunny : public SpellScript
{
    PrepareSpellScript(spell_icecrown_summon_soul_moveto_bunny);

    void SetDest(SpellDestination& dest)
    {
        // Adjust effect summon position
        Position const offset = { 0.0f, 0.0f, 2.5f, 0.0f };
        dest.RelocateOffset(offset);
    }

    void Register() override
    {
        OnDestinationTargetSelect += SpellDestinationTargetSelectFn(spell_icecrown_summon_soul_moveto_bunny::SetDest, EFFECT_0, TARGET_DEST_CASTER);
    }
};

/*######
## Quest 13086: The Last Line Of Defense
######*/

enum TheLastLineOfDefense
{
    SPELL_POWERING_UP_THE_CORE     = 57608
};

// 57387 - Argent Cannon Assault
class spell_icecrown_argent_cannon_assault : public SpellScript
{
    PrepareSpellScript(spell_icecrown_argent_cannon_assault);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_POWERING_UP_THE_CORE });
    }

    void HandleAfterCast()
    {
        GetCaster()->CastSpell(GetCaster(), SPELL_POWERING_UP_THE_CORE, true);
    }

    void Register() override
    {
        AfterCast += SpellCastFn(spell_icecrown_argent_cannon_assault::HandleAfterCast);
    }
};

// 57385 - Argent Cannon
// 57412 - Reckoning Bomb
class spell_icecrown_cannons_target : public SpellScript
{
    PrepareSpellScript(spell_icecrown_cannons_target);

    bool Validate(SpellInfo const* spellInfo) override
    {
        return ValidateSpellInfo({ static_cast<uint32>(spellInfo->GetEffect(EFFECT_0).CalcValue()) });
    }

    void HandleDummy(SpellEffIndex /*effIndex*/)
    {
        if (WorldLocation const* pos = GetExplTargetDest())
            GetCaster()->CastSpell(pos->GetPosition(), GetEffectValue(), true);
    }

    void Register() override
    {
        OnEffectHit += SpellEffectFn(spell_icecrown_cannons_target::HandleDummy, EFFECT_0, SPELL_EFFECT_DUMMY);
    }
};

/*######
## Quest 13790, 13793, 13811, 13814: Among the Champions / 13665, 13745, 13750, 13756, 13761, 13767, 13772, 13777, 13782, 13787: The Grand Melee
######*/

class spell_icecrown_bested_trigger : public SpellScript
{
    PrepareSpellScript(spell_icecrown_bested_trigger);

    bool Validate(SpellInfo const* spellInfo) override
    {
        return ValidateSpellInfo({ uint32(spellInfo->GetEffect(EFFECT_0).CalcValue()) });
    }

    void HandleScript(SpellEffIndex /*effIndex*/)
    {
        Unit* target = GetHitUnit()->GetCharmerOrOwnerOrSelf();
        target->CastSpell(target, uint32(GetEffectValue()), true);
    }

    void Register() override
    {
        OnEffectHitTarget += SpellEffectFn(spell_icecrown_bested_trigger::HandleScript, EFFECT_0, SPELL_EFFECT_SCRIPT_EFFECT);
    }
};

/*######
## Quest 13264, 13276, 13288, 13289: That's Abominable!
######*/

enum ThatsAbominable
{
    AREA_THE_BROKEN_FRONT                       =  4507,
    AREA_MORD_RETHAR_THE_DEATH_GATE             =  4508,

    NPC_DRAKKARI_CHIEFTAINK                     = 29099,
    NPC_ICY_GHOUL                               = 31142,
    NPC_VICIOUS_GEIST                           = 31147,
    NPC_RISEN_ALLIANCE_SOLDIERS                 = 31205,
    NPC_RENIMATED_ABOMINATION                   = 31692,

    QUEST_FUEL_FOR_THE_FIRE                     = 12690,

    SPELL_BLOATED_ABOMINATION_FEIGN_DEATH       = 52593,
    SPELL_BURST_AT_THE_SEAMS_BONE               = 52516,
    SPELL_EXPLODE_ABOMINATION_MEAT              = 52520,
    SPELL_EXPLODE_ABOMINATION_BLOODY_MEAT       = 52523,
    SPELL_TROLL_EXPLOSION                       = 52565,
    SPELL_EXPLODE_TROLL_MEAT                    = 52578,
    SPELL_EXPLODE_TROLL_BLOODY_MEAT             = 52580,

    SPELL_BURST_AT_THE_SEAMS_59576              = 59576, //script/knockback, That's Abominable
    SPELL_BURST_AT_THE_SEAMS_59579              = 59579, //dummy
    SPELL_BURST_AT_THE_SEAMS_52510              = 52510, //script/knockback, Fuel for the Fire
    SPELL_BURST_AT_THE_SEAMS_52508              = 52508, //damage 20000
    SPELL_BURST_AT_THE_SEAMS_59580              = 59580, //damage 50000

    SPELL_ASSIGN_GHOUL_KILL_CREDIT_TO_MASTER    = 59590,
    SPELL_ASSIGN_GEIST_KILL_CREDIT_TO_MASTER    = 60041,
    SPELL_ASSIGN_SKELETON_KILL_CREDIT_TO_MASTER = 60039,

    SPELL_DRAKKARI_SKULLCRUSHER_CREDIT          = 52590,
    SPELL_SUMMON_DRAKKARI_CHIEFTAIN             = 52616,
    SPELL_DRAKKARI_CHIEFTAINK_KILL_CREDIT       = 52620
};

// 59576 - Burst at the Seams
class spell_icecrown_burst_at_the_seams_59576 : public SpellScript
{
    PrepareSpellScript(spell_icecrown_burst_at_the_seams_59576);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo(
        {
            SPELL_BURST_AT_THE_SEAMS_59576,
            SPELL_BLOATED_ABOMINATION_FEIGN_DEATH,
            SPELL_BURST_AT_THE_SEAMS_59579,
            SPELL_BURST_AT_THE_SEAMS_BONE,
            SPELL_EXPLODE_ABOMINATION_MEAT,
            SPELL_EXPLODE_ABOMINATION_BLOODY_MEAT
        });
    }

    void HandleScript(SpellEffIndex /*effIndex*/)
    {
        if (Creature* creature = GetCaster()->ToCreature())
        {
            creature->CastSpell(creature, SPELL_BLOATED_ABOMINATION_FEIGN_DEATH, true);
            creature->CastSpell(creature, SPELL_BURST_AT_THE_SEAMS_59579, true);
            creature->CastSpell(creature, SPELL_BURST_AT_THE_SEAMS_BONE, true);
            creature->CastSpell(creature, SPELL_BURST_AT_THE_SEAMS_BONE, true);
            creature->CastSpell(creature, SPELL_BURST_AT_THE_SEAMS_BONE, true);
            creature->CastSpell(creature, SPELL_EXPLODE_ABOMINATION_MEAT, true);
            creature->CastSpell(creature, SPELL_EXPLODE_ABOMINATION_BLOODY_MEAT, true);
            creature->CastSpell(creature, SPELL_EXPLODE_ABOMINATION_BLOODY_MEAT, true);
            creature->CastSpell(creature, SPELL_EXPLODE_ABOMINATION_BLOODY_MEAT, true);
        }
    }

    void Register() override
    {
        OnEffectHitTarget += SpellEffectFn(spell_icecrown_burst_at_the_seams_59576::HandleScript, EFFECT_0, SPELL_EFFECT_SCRIPT_EFFECT);
    }
};

// 59579 - Burst at the Seams
class spell_icecrown_burst_at_the_seams_59579 : public AuraScript
{
    PrepareAuraScript(spell_icecrown_burst_at_the_seams_59579);

    void HandleApply(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        Unit* target = GetTarget();
        target->CastSpell(target, SPELL_TROLL_EXPLOSION, true);
        target->CastSpell(target, SPELL_EXPLODE_ABOMINATION_MEAT, true);
        target->CastSpell(target, SPELL_EXPLODE_TROLL_MEAT, true);
        target->CastSpell(target, SPELL_EXPLODE_TROLL_MEAT, true);
        target->CastSpell(target, SPELL_EXPLODE_TROLL_BLOODY_MEAT, true);
        target->CastSpell(target, SPELL_BURST_AT_THE_SEAMS_BONE, true);
    }

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        Unit* target = GetTarget();
        if (Unit* caster = GetCaster())
        {
            switch (target->GetEntry())
            {
                case NPC_ICY_GHOUL:
                    target->CastSpell(caster, SPELL_ASSIGN_GHOUL_KILL_CREDIT_TO_MASTER, true);
                    break;
                case NPC_VICIOUS_GEIST:
                    target->CastSpell(caster, SPELL_ASSIGN_GEIST_KILL_CREDIT_TO_MASTER, true);
                    break;
                case NPC_RISEN_ALLIANCE_SOLDIERS:
                    target->CastSpell(caster, SPELL_ASSIGN_SKELETON_KILL_CREDIT_TO_MASTER, true);
                    break;
            }
        }
        target->CastSpell(target, SPELL_BURST_AT_THE_SEAMS_59580, true);
    }

    void Register() override
    {
        AfterEffectApply  += AuraEffectApplyFn(spell_icecrown_burst_at_the_seams_59579::HandleApply, EFFECT_0, SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
        AfterEffectRemove += AuraEffectApplyFn(spell_icecrown_burst_at_the_seams_59579::HandleRemove, EFFECT_0, SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

// 52593 - Bloated Abomination Feign Death
class spell_icecrown_bloated_abom_feign_death : public AuraScript
{
    PrepareAuraScript(spell_icecrown_bloated_abom_feign_death);

    void HandleApply(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        Unit* target = GetTarget();
        target->SetDynamicFlag(UNIT_DYNFLAG_DEAD);
        target->SetUnitFlag2(UNIT_FLAG2_FEIGN_DEATH);

        if (Creature* creature = target->ToCreature())
            creature->SetReactState(REACT_PASSIVE);
    }

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        Unit* target = GetTarget();
        if (Creature* creature = target->ToCreature())
            creature->DespawnOrUnsummon();
    }

    void Register() override
    {
        AfterEffectApply  += AuraEffectApplyFn(spell_icecrown_bloated_abom_feign_death::HandleApply, EFFECT_0, SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
        AfterEffectRemove += AuraEffectApplyFn(spell_icecrown_bloated_abom_feign_death::HandleRemove, EFFECT_0, SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

// 76245 - Area Restrict Abom
class spell_icecrown_area_restrict_abom : public SpellScript
{
    PrepareSpellScript(spell_icecrown_area_restrict_abom);

    void HandleScript(SpellEffIndex /*effIndex*/)
    {
        if (Creature* creature = GetHitCreature()) {
            uint32 area = creature->GetAreaId();
            if (area != AREA_THE_BROKEN_FRONT && area != AREA_MORD_RETHAR_THE_DEATH_GATE)
                creature->DespawnOrUnsummon();
        }
    }

    void Register() override
    {
        OnEffectHitTarget += SpellEffectFn(spell_icecrown_area_restrict_abom::HandleScript, EFFECT_0, SPELL_EFFECT_SCRIPT_EFFECT);
    }
};

// 59590 - Assign Ghoul Kill Credit to Master
// 60039 - Assign Skeleton Kill Credit to Master
// 60041 - Assign Geist Kill Credit to Master
class spell_icecrown_assign_credit_to_master : public SpellScript
{
    PrepareSpellScript(spell_icecrown_assign_credit_to_master);

    void HandleScript(SpellEffIndex /*effIndex*/)
    {
        if (Unit* target = GetHitUnit())
        {
            if (Unit* owner = target->GetOwner())
            {
                owner->CastSpell(owner, GetEffectValue(), true);
            }
        }
    }

    void Register() override
    {
        OnEffectHitTarget += SpellEffectFn(spell_icecrown_assign_credit_to_master::HandleScript, EFFECT_0, SPELL_EFFECT_SCRIPT_EFFECT);
    }
};

// 52510 - Burst at the Seams
class spell_icecrown_burst_at_the_seams_52510 : public SpellScript
{
    PrepareSpellScript(spell_icecrown_burst_at_the_seams_52510);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo(
        {
            SPELL_BURST_AT_THE_SEAMS_52510,
            SPELL_BURST_AT_THE_SEAMS_52508,
            SPELL_BURST_AT_THE_SEAMS_59580,
            SPELL_BURST_AT_THE_SEAMS_BONE,
            SPELL_EXPLODE_ABOMINATION_MEAT,
            SPELL_EXPLODE_ABOMINATION_BLOODY_MEAT
        });
    }

    bool Load() override
    {
        return GetCaster()->GetTypeId() == TYPEID_UNIT;
    }

    void HandleKnockBack(SpellEffIndex /*effIndex*/)
    {
        if (Unit* creature = GetHitCreature())
        {
            if (Unit* charmer = GetCaster()->GetCharmerOrOwner())
            {
                if (Player* player = charmer->ToPlayer())
                {
                    if (player->GetQuestStatus(QUEST_FUEL_FOR_THE_FIRE) == QUEST_STATUS_INCOMPLETE)
                    {
                        creature->CastSpell(creature, SPELL_BURST_AT_THE_SEAMS_BONE, true);
                        creature->CastSpell(creature, SPELL_EXPLODE_ABOMINATION_MEAT, true);
                        creature->CastSpell(creature, SPELL_EXPLODE_ABOMINATION_BLOODY_MEAT, true);
                        creature->CastSpell(creature, SPELL_BURST_AT_THE_SEAMS_52508, true);
                        creature->CastSpell(creature, SPELL_BURST_AT_THE_SEAMS_59580, true);

                        player->CastSpell(player, SPELL_DRAKKARI_SKULLCRUSHER_CREDIT, true);
                        uint16 count = player->GetReqKillOrCastCurrentCount(QUEST_FUEL_FOR_THE_FIRE, NPC_DRAKKARI_CHIEFTAINK);
                        if ((count % 20) == 0)
                            player->CastSpell(player, SPELL_SUMMON_DRAKKARI_CHIEFTAIN, true);
                    }
                }
            }
        }
    }

    void HandleScript(SpellEffIndex /*effIndex*/)
    {
        GetCaster()->ToCreature()->DespawnOrUnsummon(2s);
    }

    void Register() override
    {
        OnEffectHitTarget += SpellEffectFn(spell_icecrown_burst_at_the_seams_52510::HandleKnockBack, EFFECT_1, SPELL_EFFECT_KNOCK_BACK);
        OnEffectHitTarget += SpellEffectFn(spell_icecrown_burst_at_the_seams_52510::HandleScript, EFFECT_0, SPELL_EFFECT_SCRIPT_EFFECT);
    }
};

/*######
## Quest 13082: The Boon of A'dal
######*/

enum TheBoonOfAdal
{
    SPELL_SUMMON_SPIRIT_OF_BRIDENBRAD       = 57747,
    SPELL_SEE_QUEST_INVISIBILITY_1          = 57745,
    SPELL_SUMMON_ADAL                       = 57746,
    SPELL_SUMMON_MORI                       = 57782,
    SPELL_SUMMON_KURI                       = 57786,
    SPELL_SUMMON_LIGHT_BUNNY                = 57773
};

// 57787 - Forcecast Bridenbrad Ascension
class spell_icecrown_forcecast_bridenbrad_ascension : public SpellScript
{
    PrepareSpellScript(spell_icecrown_forcecast_bridenbrad_ascension);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo(
        {
            SPELL_SUMMON_SPIRIT_OF_BRIDENBRAD,
            SPELL_SEE_QUEST_INVISIBILITY_1,
            SPELL_SUMMON_ADAL,
            SPELL_SUMMON_MORI,
            SPELL_SUMMON_KURI,
            SPELL_SUMMON_LIGHT_BUNNY
        });
    }

    void HandleScript(SpellEffIndex /*effIndex*/)
    {
        Unit* target = GetHitUnit();
        target->CastSpell(target, SPELL_SUMMON_SPIRIT_OF_BRIDENBRAD);
        target->RemoveAurasDueToSpell(SPELL_SEE_QUEST_INVISIBILITY_1);
        target->CastSpell(target, SPELL_SUMMON_ADAL);
        target->CastSpell(target, SPELL_SUMMON_MORI);
        target->CastSpell(target, SPELL_SUMMON_KURI);
        target->CastSpell(target, SPELL_SUMMON_LIGHT_BUNNY);
    }

    void Register() override
    {
        OnEffectHitTarget += SpellEffectFn(spell_icecrown_forcecast_bridenbrad_ascension::HandleScript, EFFECT_0, SPELL_EFFECT_SCRIPT_EFFECT);
    }
};

/*######
## Quest 13043: The Sum Is Greater than the Parts - Nergeld (30403)
## Vehicle encounter previously handled by SmartAI action lists 3040300/3040301.
######*/

enum NergeldEncounter
{
    SPELL_NERGELD_FREEZE_ANIM = 59037,
    EVENT_NERGELD_UNFREEZE = 1,
    EVENT_NERGELD_FIRST_WAVE = 2,
    EVENT_NERGELD_SECOND_WAVE = 3,
    EVENT_NERGELD_THIRD_WAVE = 4,
    EVENT_NERGELD_FOURTH_WAVE = 5
};

struct npc_nergeld : public ScriptedAI
{
    npc_nergeld(Creature* creature) : ScriptedAI(creature) { }

    // Retain this encounter AI while the player controls the vehicle.
    // The default AI switches on charm and would discard the timed wave events.
    void OnCharmed(bool /*isNew*/) override { }

    EventMap _nergeldEvents;
    ObjectGuid _passengerGuid;
    bool _encounterStarted = false;

    void Reset() override
    {
        _nergeldEvents.Reset();
        _passengerGuid.Clear();
        _encounterStarted = false;
        me->SetReactState(REACT_PASSIVE);
        me->CastSpell(me, SPELL_NERGELD_FREEZE_ANIM, true);
    }

    void PassengerBoarded(Unit* passenger, int8 /*seatId*/, bool apply) override
    {
        if (!passenger || !passenger->ToPlayer())
            return;

        if (apply)
        {
            if (_encounterStarted)
                return;

            _encounterStarted = true;
            _passengerGuid = passenger->GetGUID();
            _nergeldEvents.Reset();
            Talk(0);
            // Player controls this vehicle: do not let NPC aggro initiate AI chase movement.
            me->SetReactState(REACT_PASSIVE);

            // Only remove the spawn animation after the rider is actually seated.
            _nergeldEvents.ScheduleEvent(EVENT_NERGELD_UNFREEZE, 2s);
            _nergeldEvents.ScheduleEvent(EVENT_NERGELD_FIRST_WAVE, 10s);
            _nergeldEvents.ScheduleEvent(EVENT_NERGELD_SECOND_WAVE, 30s);
            _nergeldEvents.ScheduleEvent(EVENT_NERGELD_THIRD_WAVE, 50s);
            _nergeldEvents.ScheduleEvent(EVENT_NERGELD_FOURTH_WAVE, 70s);
        }
        else if (passenger->GetGUID() == _passengerGuid)
        {
            _nergeldEvents.Reset();
            _passengerGuid.Clear();
            _encounterStarted = false;
            Talk(1);
            me->DespawnOrUnsummon(10s);
        }
    }

    void JustDied(Unit* /*killer*/) override
    {
        _nergeldEvents.Reset();
        _passengerGuid.Clear();
        _encounterStarted = false;
    }

    void UpdateAI(uint32 diff) override
    {
        _nergeldEvents.Update(diff);

        while (uint32 eventId = _nergeldEvents.ExecuteEvent())
        {
            if (!_encounterStarted)
                break;

            switch (eventId)
            {
                case EVENT_NERGELD_UNFREEZE:
                {
                    Unit* passenger = ObjectAccessor::GetUnit(*me, _passengerGuid);
                    if (passenger && passenger->GetVehicleBase() == me)
                        me->RemoveAurasDueToSpell(SPELL_NERGELD_FREEZE_ANIM);
                    break;
                }
                case EVENT_NERGELD_FIRST_WAVE:
                    me->SummonCreatureGroup(0);
                    break;
                case EVENT_NERGELD_SECOND_WAVE:
                    me->SummonCreatureGroup(1);
                    break;
                case EVENT_NERGELD_THIRD_WAVE:
                    me->SummonCreatureGroup(2);
                    break;
                case EVENT_NERGELD_FOURTH_WAVE:
                    me->SummonCreatureGroup(3);
                    break;
                default:
                    break;
            }
        }

        // Never issue AI chase/idle movement while a player is driving Nergeld.
        if (!_encounterStarted && UpdateVictim())
            DoMeleeAttackIfReady();
    }
};

// 56748 - Nergeld Roar
// Never knock back the vehicle itself or its rider; the client controls vehicle movement.
class spell_icecrown_nergeld_roar : public SpellScript
{
    PrepareSpellScript(spell_icecrown_nergeld_roar);

    void PreventVehicleKnockback(SpellEffIndex effIndex)
    {
        Unit* caster = GetCaster();
        Unit* target = GetHitUnit();
        if (!caster || !target || caster->GetEntry() != 30403)
            return;

        if (target == caster || target->GetVehicleBase() == caster)
            PreventHitDefaultEffect(effIndex);
    }

    void Register() override
    {
        OnEffectHitTarget += SpellEffectFn(spell_icecrown_nergeld_roar::PreventVehicleKnockback, EFFECT_0, SPELL_EFFECT_KNOCK_BACK);
    }
};

/*######
## Horde Infra-green Bomber (13373, 13374, 13376, 13406)
## Adapted from AzerothCore (GPL-2.0-or-later), zone_icecrown.cpp:
## https://github.com/azerothcore/azerothcore-wotlk/blob/3cc54445b02aca42bcae0478f572e47406bc5d33/src/server/scripts/Northrend/zone_icecrown.cpp
## TrinityCore uses waypoint_data and WaypointPathEnded, not SMART_WAYPOINT_MGR.
######*/

namespace
{
enum HordeInfraGreenBomber
{
    NPC_HORDE_BOMBER_SHORT = 31838,
    NPC_HORDE_BOMBER_LONG = 32513,

    QUEST_FRINGE_SCIENCE_BENEFITS = 13373,
    QUEST_AMPED_FOR_REVOLT = 13374,
    QUEST_TOTAL_OHMAGE = 13376,
    QUEST_RIDING_THE_WAVELENGTH = 13406,

    SPELL_HORDE_BOMBER_WAITING = 59779,
    SPELL_HORDE_BOMBER_SUMMON_SHORT = 59780,
    SPELL_HORDE_BOMBER_SUMMON_LONG = 61152,
    SPELL_HORDE_BOMBER_FLIGHT_ORDERS = 61281,
    SPELL_HORDE_BOMBER_ENGINEERING = 59193,
    SPELL_HORDE_BOMBER_BAY = 59194,
    SPELL_HORDE_BOMBER_TURRET = 59196,
    SPELL_HORDE_BOMBER_SHIELD = 59288,
    SPELL_HORDE_BOMBER_BURNING = 61171,
    SPELL_HORDE_BOMBER_FIRE = 51195,
    SPELL_HORDE_BOMBER_EXTINGUISH = 61172,
    SPELL_HORDE_BOMBER_PARACHUTE = 45472,

    HORDE_BOMBER_SEAT_BAY = 0,
    HORDE_BOMBER_SEAT_TURRET = 1,
    HORDE_BOMBER_SEAT_ENGINEERING = 2,
    HORDE_BOMBER_COMBAT_PHASE = 4,

    EVENT_HORDE_BOMBER_BOARD = 1,
    EVENT_HORDE_BOMBER_CHECK_RIDER,
    EVENT_HORDE_BOMBER_CHECK_DAMAGE,
    EVENT_HORDE_BOMBER_END
};

Unit* GetHordeInfraGreenBomber(Unit* unit)
{
    if (!unit)
        return nullptr;

    if (unit->GetEntry() == NPC_HORDE_BOMBER_SHORT || unit->GetEntry() == NPC_HORDE_BOMBER_LONG)
        return unit;

    Unit* parent = unit->GetVehicleBase();
    if (parent && (parent->GetEntry() == NPC_HORDE_BOMBER_SHORT || parent->GetEntry() == NPC_HORDE_BOMBER_LONG))
        return parent;

    return nullptr;
}

// Only grant the missing combat-phase bit; never replace a player's existing phases.
struct HordeBomberPhaseState
{
    void Apply(Player* player, Unit* bomber, bool forceClientSync = false)
    {
        if (!Active)
            return;

        uint32 const currentMask = player->GetPhaseMask();
        uint32 const combatMask = currentMask | HORDE_BOMBER_COMBAT_PHASE;
        if (currentMask != combatMask)
        {
            OriginalMask = currentMask;
            AppliedMask = combatMask;
        }

        // Nested stations must share the rider's phase, including unoccupied stations.
        if (bomber->GetPhaseMask() != combatMask)
            bomber->SetPhaseMask(combatMask, true);

        if (Vehicle* kit = bomber->GetVehicleKit())
            for (int8 seat = 0; seat < 8; ++seat)
                if (Unit* passenger = kit->GetPassenger(seat))
                    if (passenger->GetPhaseMask() != combatMask)
                        passenger->SetPhaseMask(combatMask, true);

        if (currentMask != combatMask)
        {
            player->SetPhaseMask(combatMask, true);
        }

        if ((forceClientSync || currentMask != combatMask) && player->GetSession())
            player->GetSession()->SendSetPhaseShift(combatMask);
    }

    void Restore(Player* player)
    {
        if (!Active)
            return;

        Active = false;

        // Respect later phase changes and any real phase aura which now supplies bit 4.
        if (!AppliedMask || player->IsGameMaster() || player->GetPhaseMask() != AppliedMask)
            return;

        for (AuraEffect const* effect : player->GetAuraEffectsByType(SPELL_AURA_PHASE))
            if (uint32(effect->GetMiscValue()) & HORDE_BOMBER_COMBAT_PHASE)
                return;

        player->SetPhaseMask(OriginalMask, true);
        if (player->GetSession())
            player->GetSession()->SendSetPhaseShift(OriginalMask);
    }

    uint32 OriginalMask = 0;
    uint32 AppliedMask = 0;
    bool Active = true;
};

// Owned by the rider's event processor, so a removed bomber cannot strand the phase.
// Allow the same three short missing-rider checks as the bomber's station-switch logic.
class HordeBomberPhaseEvent : public BasicEvent
{
public:
    HordeBomberPhaseEvent(Player* player, ObjectGuid bomberGuid, std::shared_ptr<HordeBomberPhaseState> state)
        : _player(player), _bomberGuid(bomberGuid), _state(std::move(state)) { }

    bool Execute(uint64, uint32) override
    {
        if (!_state->Active)
            return true;

        if (_player->IsInWorld() && _player->IsAlive() && _player->GetMapId() == 571)
        {
            Unit* bomber = GetHordeInfraGreenBomber(_player->GetVehicleBase());
            if (bomber && bomber->GetGUID() == _bomberGuid)
            {
                _missingChecks = 0;
                _state->Apply(_player, bomber);
                _player->m_Events.AddEventAtOffset(this, 1s);
                return false;
            }

            if (!bomber && ++_missingChecks < 3)
            {
                _player->m_Events.AddEventAtOffset(this, 1s);
                return false;
            }
        }

        if (_player->IsInWorld())
        {
            Unit* currentBomber = GetHordeInfraGreenBomber(_player->GetVehicleBase());
            if (currentBomber && currentBomber->GetGUID() != _bomberGuid)
                _state->Active = false;
            else
                _state->Restore(_player);
        }
        else
            _state->Active = false;

        return true;
    }

private:
    Player* _player;
    ObjectGuid _bomberGuid;
    std::shared_ptr<HordeBomberPhaseState> _state;
    uint8 _missingChecks = 0;
};

bool HasBomberQuest(Player const* player, uint32 questId)
{
    QuestStatus status = player->GetQuestStatus(questId);
    return status == QUEST_STATUS_INCOMPLETE || status == QUEST_STATUS_COMPLETE;
}
}

// 59779 - Waiting for Bomber. Keep the original gossip/quest checks in SmartAI,
// but turn its periodic-dummy aura into exactly one player-owned summon.
class spell_icecrown_horde_bomber_request : public AuraScript
{
    PrepareAuraScript(spell_icecrown_horde_bomber_request);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_HORDE_BOMBER_SUMMON_SHORT, SPELL_HORDE_BOMBER_SUMMON_LONG });
    }

    void RequestBomber(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        Player* player = GetTarget()->ToPlayer();
        if (!player || !player->IsAlive() || player->GetVehicle() || player->GetMapId() != 571)
            return;

        bool shortIncomplete = player->GetQuestStatus(QUEST_FRINGE_SCIENCE_BENEFITS) == QUEST_STATUS_INCOMPLETE
            || player->GetQuestStatus(QUEST_RIDING_THE_WAVELENGTH) == QUEST_STATUS_INCOMPLETE;
        bool longIncomplete = player->GetQuestStatus(QUEST_AMPED_FOR_REVOLT) == QUEST_STATUS_INCOMPLETE
            || player->GetQuestStatus(QUEST_TOTAL_OHMAGE) == QUEST_STATUS_INCOMPLETE;
        bool shortAccepted = HasBomberQuest(player, QUEST_FRINGE_SCIENCE_BENEFITS)
            || HasBomberQuest(player, QUEST_RIDING_THE_WAVELENGTH);
        bool longAccepted = HasBomberQuest(player, QUEST_AMPED_FOR_REVOLT)
            || HasBomberQuest(player, QUEST_TOTAL_OHMAGE);

        uint32 summonSpell = 0;
        if (shortIncomplete)
            summonSpell = SPELL_HORDE_BOMBER_SUMMON_SHORT;
        else if (longIncomplete)
            summonSpell = SPELL_HORDE_BOMBER_SUMMON_LONG;
        else if (shortAccepted)
            summonSpell = SPELL_HORDE_BOMBER_SUMMON_SHORT;
        else if (longAccepted)
            summonSpell = SPELL_HORDE_BOMBER_SUMMON_LONG;

        if (!summonSpell)
            return;

        CloseGossipMenuFor(player);
        player->CastSpell(player, summonSpell, true);
    }

    void Register() override
    {
        AfterEffectApply += AuraEffectApplyFn(spell_icecrown_horde_bomber_request::RequestBomber, EFFECT_0, SPELL_AURA_PERIODIC_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

struct npc_icecrown_horde_infra_green_bomber : public NullCreatureAI
{
    explicit npc_icecrown_horde_infra_green_bomber(Creature* creature) : NullCreatureAI(creature)
    {
        me->SetReactState(REACT_PASSIVE);
    }

    Player* GetOwnerPlayer() const
    {
        if (TempSummon* summon = me->ToTempSummon())
            if (Unit* owner = summon->GetSummonerUnit())
                return owner->ToPlayer();

        return nullptr;
    }

    bool IsOwnerAboard(Player* owner) const
    {
        return owner && GetHordeInfraGreenBomber(owner->GetVehicleBase()) == me;
    }

    void IsSummonedBy(WorldObject* summoner) override
    {
        Player* owner = summoner ? summoner->ToPlayer() : nullptr;
        if (!owner || me->GetMapId() != 571 || !me->GetVehicleKit() || !sWaypointMgr->GetPath(me->GetEntry()))
        {
            _events.ScheduleEvent(EVENT_HORDE_BOMBER_END, 1ms);
            return;
        }

        me->SetFaction(owner->GetFaction());
        me->SetDisableGravity(true);
        me->SetCanFly(true);
        me->AddUnitMovementFlag(MOVEMENTFLAG_FLYING);
        me->SetWalk(false);
        me->SetSpeedRate(MOVE_FLIGHT, 1.2f);

        // Wait for all nested seat vehicles to finish installing.
        _events.ScheduleEvent(EVENT_HORDE_BOMBER_BOARD, 3s);
    }

    void FinishFlight()
    {
        if (_finished)
            return;

        _finished = true;
        _events.Reset();

        if (Player* owner = GetOwnerPlayer())
        {
            owner->RemoveAurasDueToSpell(SPELL_HORDE_BOMBER_WAITING);
            if (IsOwnerAboard(owner))
            {
                owner->ExitVehicle();
                if (owner->IsAlive() && !owner->HasAura(SPELL_HORDE_BOMBER_PARACHUTE))
                    owner->CastSpell(owner, SPELL_HORDE_BOMBER_PARACHUTE, true);
            }

            if (_phaseState)
            {
                Unit* currentBomber = GetHordeInfraGreenBomber(owner->GetVehicleBase());
                if (currentBomber && currentBomber != me)
                    _phaseState->Active = false;
                else
                    _phaseState->Restore(owner);
            }
        }

        me->DespawnOrUnsummon(1ms);
    }

    void JustDied(Unit* /*killer*/) override
    {
        FinishFlight();
    }

    void WaypointPathEnded(uint32 /*nodeId*/, uint32 pathId) override
    {
        if (_started && !_finished && pathId == me->GetEntry())
            _events.ScheduleEvent(EVENT_HORDE_BOMBER_END, 1ms);
    }

    void DamageTaken(Unit* attacker, uint32& damage, DamageEffectType /*damageType*/, SpellInfo const* /*spellInfo*/) override
    {
        if (_started && !_finished && attacker && attacker != me)
        {
            // The bomber itself is the damage recipient. Apply its shared shield
            // here as well for damage paths that bypass the school-absorb handler.
            // The parent aura's absorb handler deliberately leaves this to the AI.
            if (damage)
                if (Aura* shield = me->GetAura(SPELL_HORDE_BOMBER_SHIELD))
                {
                    uint32 const stacks = shield->GetStackAmount();
                    uint32 const absorbed = CalculatePct(damage, stacks / 2);
                    TC_LOG_INFO("scripts", "HordeBomber absorb: entry={} target={} stacks={} incoming={} absorbed={} source=AI", me->GetEntry(), me->GetEntry(), stacks, damage, absorbed);
                    damage -= absorbed;
                    shield->ModStackAmount(-1);
                }

            TC_LOG_INFO("scripts", "HordeBomber hit: entry={} attacker={} remainingDamage={} shield={}", me->GetEntry(), attacker->GetEntry(), damage, me->GetAuraCount(SPELL_HORDE_BOMBER_SHIELD));

            if (damage && !_fireCooldownMs && me->HealthBelowPct(80) && urand(1, 100) <= 25)
                SpreadFire();
        }
    }

    void SpreadFire()
    {
        Vehicle* kit = me->GetVehicleKit();
        if (!kit)
            return;

        if (Unit* engineering = kit->GetPassenger(HORDE_BOMBER_SEAT_ENGINEERING))
            if (!engineering->HasAura(SPELL_HORDE_BOMBER_BURNING))
            {
                me->TextEmote("Your vehicle is burning!", GetOwnerPlayer(), true);
                engineering->AddAura(SPELL_HORDE_BOMBER_BURNING, engineering);
            }

        for (int8 seat = 3; seat <= 5; ++seat)
            if (Unit* banner = kit->GetPassenger(seat))
                if (!banner->HasAura(SPELL_HORDE_BOMBER_FIRE))
                {
                    banner->AddAura(SPELL_HORDE_BOMBER_FIRE, banner);
                    if (banner->HasAura(SPELL_HORDE_BOMBER_FIRE))
                        _fireCooldownMs = 10000;
                    TC_LOG_INFO("scripts", "HordeBomber ignite: entry={} seat={} burning={}", me->GetEntry(), int32(seat), banner->HasAura(SPELL_HORDE_BOMBER_FIRE));
                    break;
                }
    }

    void EnsureCombatPhase(Player* owner)
    {
        bool const newState = !_phaseState || !_phaseState->Active;
        if (newState)
        {
            _phaseState = std::make_shared<HordeBomberPhaseState>();
            owner->m_Events.AddEventAtOffset(new HordeBomberPhaseEvent(owner, me->GetGUID(), _phaseState), 1s);
        }

        // Resurrection, zone phasing and cancelled player events must not leave a live sortie in phase 1.
        _phaseState->Apply(owner, me, newState);
    }

    void TryBoard()
    {
        Player* owner = GetOwnerPlayer();
        Vehicle* kit = me->GetVehicleKit();
        if (!owner || !owner->IsAlive() || !owner->IsInMap(me) || !kit)
        {
            FinishFlight();
            return;
        }

        if (IsOwnerAboard(owner))
        {
            _started = true;
            owner->RemoveAurasDueToSpell(SPELL_HORDE_BOMBER_WAITING);
            owner->CastSpell(owner, SPELL_HORDE_BOMBER_FLIGHT_ORDERS, true);
            EnsureCombatPhase(owner);
            // Reassert the flight flags after the asynchronous seat installation.
            me->SetDisableGravity(true);
            me->SetCanFly(true);
            me->AddUnitMovementFlag(MOVEMENTFLAG_FLYING);
            me->SetWalk(false);
            // The nested station, not the occupied parent vehicle, controls the player.
            me->GetMotionMaster()->MovePath(me->GetEntry(), false);
            _events.ScheduleEvent(EVENT_HORDE_BOMBER_CHECK_RIDER, 1s);
            _events.ScheduleEvent(EVENT_HORDE_BOMBER_CHECK_DAMAGE, 4s);
            _events.ScheduleEvent(EVENT_HORDE_BOMBER_END, 15min);
            return;
        }

        // Never eject the player from any other vehicle or continue without a rider.
        if (owner->GetVehicle() || ++_boardAttempts > 5)
        {
            FinishFlight();
            return;
        }

        if (Unit* turret = kit->GetPassenger(HORDE_BOMBER_SEAT_TURRET))
            turret->HandleSpellClick(owner, 0);

        // Vehicle join is asynchronous in TrinityCore: confirm it before starting the path.
        _events.ScheduleEvent(EVENT_HORDE_BOMBER_BOARD, 1s);
    }

    void CheckRider()
    {
        Player* owner = GetOwnerPlayer();
        if (!owner || !owner->IsAlive() || !owner->IsInMap(me))
        {
            FinishFlight();
            return;
        }

        if (IsOwnerAboard(owner))
        {
            _missingRiderChecks = 0;
            EnsureCombatPhase(owner);
        }
        else if (++_missingRiderChecks >= 3)
        {
            FinishFlight();
            return;
        }

        if (Vehicle* kit = me->GetVehicleKit())
        {
            uint32 stacks = me->GetAuraCount(SPELL_HORDE_BOMBER_SHIELD);
            for (int8 seat = HORDE_BOMBER_SEAT_BAY; seat <= HORDE_BOMBER_SEAT_ENGINEERING; ++seat)
                if (Unit* station = kit->GetPassenger(seat))
                {
                    if (stacks)
                    {
                        if (station->GetAuraCount(SPELL_HORDE_BOMBER_SHIELD) != stacks)
                            station->SetAuraStack(SPELL_HORDE_BOMBER_SHIELD, station, stacks);
                    }
                    else
                        station->RemoveAurasDueToSpell(SPELL_HORDE_BOMBER_SHIELD);
                }
        }

        _events.ScheduleEvent(EVENT_HORDE_BOMBER_CHECK_RIDER, 1s);
    }

    void CheckDamage()
    {
        uint32 fireCount = 0;
        if (Vehicle* kit = me->GetVehicleKit())
            for (int8 seat = 3; seat <= 5; ++seat)
                if (Unit* banner = kit->GetPassenger(seat))
                    if (banner->HasAura(SPELL_HORDE_BOMBER_FIRE))
                        ++fireCount;

        if (fireCount)
        {
            TC_LOG_INFO("scripts", "HordeBomber burn: entry={} fires={} damage={} shield={}", me->GetEntry(), fireCount, 3000 * fireCount, me->GetAuraCount(SPELL_HORDE_BOMBER_SHIELD));
            Unit::DealDamage(me, me, 3000 * fireCount, nullptr, DIRECT_DAMAGE, SPELL_SCHOOL_MASK_FIRE);
        }
        else
        {
            if (Vehicle* kit = me->GetVehicleKit())
                if (Unit* engineering = kit->GetPassenger(HORDE_BOMBER_SEAT_ENGINEERING))
                    engineering->RemoveAurasDueToSpell(SPELL_HORDE_BOMBER_BURNING);

            me->ModifyHealth(2000);
        }

        if (!_finished)
            _events.ScheduleEvent(EVENT_HORDE_BOMBER_CHECK_DAMAGE, 4s);
    }

    void UpdateAI(uint32 diff) override
    {
        if (_finished)
            return;

        // The ignition cooldown persists even if every fire is extinguished.
        _fireCooldownMs = diff >= _fireCooldownMs ? 0 : _fireCooldownMs - diff;
        _events.Update(diff);
        while (uint32 eventId = _events.ExecuteEvent())
        {
            switch (eventId)
            {
                case EVENT_HORDE_BOMBER_BOARD:
                    TryBoard();
                    break;
                case EVENT_HORDE_BOMBER_CHECK_RIDER:
                    CheckRider();
                    break;
                case EVENT_HORDE_BOMBER_CHECK_DAMAGE:
                    CheckDamage();
                    break;
                case EVENT_HORDE_BOMBER_END:
                    FinishFlight();
                    break;
                default:
                    break;
            }

            if (_finished)
                return;
        }
    }

private:
    EventMap _events;
    std::shared_ptr<HordeBomberPhaseState> _phaseState;
    uint32 _fireCooldownMs = 0;
    uint8 _boardAttempts = 0;
    uint8 _missingRiderChecks = 0;
    bool _started = false;
    bool _finished = false;
};

// 59193, 59194, 59196 - switch between the three nested station vehicles.
class spell_icecrown_horde_bomber_station : public SpellScript
{
    PrepareSpellScript(spell_icecrown_horde_bomber_station);

    void SwitchStation(SpellEffIndex effIndex)
    {
        Unit* caster = GetCaster();
        Unit* bomber = GetHordeInfraGreenBomber(caster->GetVehicleBase());
        if (!bomber)
            return;

        PreventHitDefaultEffect(effIndex);
        Vehicle* kit = bomber->GetVehicleKit();
        if (!kit || !caster->GetVehicleKit())
            return;

        Unit* rider = caster->GetVehicleKit()->GetPassenger(0);
        if (!rider || !rider->ToPlayer())
            return;

        int8 seat = HORDE_BOMBER_SEAT_BAY;
        if (GetSpellInfo()->Id == SPELL_HORDE_BOMBER_ENGINEERING)
            seat = HORDE_BOMBER_SEAT_ENGINEERING;
        else if (GetSpellInfo()->Id == SPELL_HORDE_BOMBER_TURRET)
            seat = HORDE_BOMBER_SEAT_TURRET;

        if (Unit* station = kit->GetPassenger(seat))
            if (station != caster && station->GetVehicleKit() && !station->GetVehicleKit()->GetPassenger(0))
                station->HandleSpellClick(rider, 0);
    }

    void Register() override
    {
        OnEffectHitTarget += SpellEffectFn(spell_icecrown_horde_bomber_station::SwitchStation, EFFECT_0, SPELL_EFFECT_DUMMY);
    }
};

// 59061 - charge the parent bomber shield.
class spell_icecrown_horde_bomber_charge_shield : public SpellScript
{
    PrepareSpellScript(spell_icecrown_horde_bomber_charge_shield);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_HORDE_BOMBER_SHIELD });
    }

    void ChargeShield(SpellEffIndex effIndex)
    {
        Unit* bomber = GetHordeInfraGreenBomber(GetCaster()->GetVehicleBase());
        if (!bomber)
            return;

        PreventHitDefaultEffect(effIndex);
        bomber->CastSpell(bomber, SPELL_HORDE_BOMBER_SHIELD, true);
        if (Aura* aura = bomber->GetAura(SPELL_HORDE_BOMBER_SHIELD))
            if (GetEffectValue() > 1)
                aura->ModStackAmount(GetEffectValue() - 1);
    }

    void Register() override
    {
        OnEffectHitTarget += SpellEffectFn(spell_icecrown_horde_bomber_charge_shield::ChargeShield, EFFECT_0, SPELL_EFFECT_DUMMY);
    }
};

// 59288 - shield stacks reduce incoming damage; one stack is consumed per hit.
class spell_icecrown_horde_bomber_shield : public AuraScript
{
    PrepareAuraScript(spell_icecrown_horde_bomber_shield);

    void CalculateAmount(AuraEffect const* /*aurEff*/, int32& amount, bool& /*canBeRecalculated*/)
    {
        if (GetHordeInfraGreenBomber(GetUnitOwner()))
            amount = -1;
    }

    void Absorb(AuraEffect* /*aurEff*/, DamageInfo& damageInfo, uint32& absorbAmount)
    {
        Unit* bomber = GetHordeInfraGreenBomber(GetTarget());
        if (!bomber)
            return;

        // Parent damage is reduced in DamageTaken, including damage paths that
        // do not run this hook. Never absorb it a second time here.
        if (GetTarget() == bomber)
        {
            absorbAmount = 0;
            return;
        }

        // The stations mirror the parent bomber's shield for the rider UI.
        // All absorbed hits must consume the same authoritative stack pool.
        Aura* shield = bomber->GetAura(SPELL_HORDE_BOMBER_SHIELD);
        if (!shield)
        {
            // A station may still display the previous stack count until CheckRider.
            absorbAmount = 0;
            return;
        }

        absorbAmount = CalculatePct(damageInfo.GetDamage(), shield->GetStackAmount() / 2);
        TC_LOG_INFO("scripts", "HordeBomber absorb: entry={} target={} stacks={} incoming={} absorbed={}", bomber->GetEntry(), GetTarget()->GetEntry(), uint32(shield->GetStackAmount()), damageInfo.GetDamage(), absorbAmount);
        shield->ModStackAmount(-1);
    }

    void Register() override
    {
        DoEffectCalcAmount += AuraEffectCalcAmountFn(spell_icecrown_horde_bomber_shield::CalculateAmount, EFFECT_0, SPELL_AURA_SCHOOL_ABSORB);
        OnEffectAbsorb += AuraEffectAbsorbFn(spell_icecrown_horde_bomber_shield::Absorb, EFFECT_0);
    }
};

// 61093 - put out fires on the parent bomber's visual passengers.
class spell_icecrown_horde_bomber_fight_fire : public SpellScript
{
    PrepareSpellScript(spell_icecrown_horde_bomber_fight_fire);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_HORDE_BOMBER_FIRE, SPELL_HORDE_BOMBER_EXTINGUISH, SPELL_HORDE_BOMBER_BURNING });
    }

    void FightFire(SpellEffIndex effIndex)
    {
        Unit* caster = GetCaster();
        Unit* bomber = GetHordeInfraGreenBomber(caster);
        if (!bomber)
            bomber = GetHordeInfraGreenBomber(caster->GetVehicleBase());

        if (!bomber || !bomber->GetVehicleKit())
        {
            TC_LOG_INFO("scripts", "HordeBomber extinguish: no bomber found for caster={}", caster->GetEntry());
            return;
        }

        PreventHitDefaultEffect(effIndex);
        Vehicle* kit = bomber->GetVehicleKit();
        uint8 fireCountBefore = 0;
        Unit* fireTarget = nullptr;
        for (int8 seat = 3; seat <= 5; ++seat)
            if (Unit* banner = kit->GetPassenger(seat))
                if (banner->HasAura(SPELL_HORDE_BOMBER_FIRE))
                {
                    ++fireCountBefore;
                    if (!fireTarget)
                        fireTarget = banner;
                }

        bool success = false;
        if (fireTarget)
        {
            caster->CastSpell(fireTarget, SPELL_HORDE_BOMBER_EXTINGUISH, true);
            if (urand(1, 100) <= 80)
                fireTarget->RemoveAurasDueToSpell(SPELL_HORDE_BOMBER_FIRE);
            success = !fireTarget->HasAura(SPELL_HORDE_BOMBER_FIRE);
        }

        // Recount actual auras instead of assuming that the visual target was cleared.
        uint8 fireCount = 0;
        for (int8 seat = 3; seat <= 5; ++seat)
            if (Unit* banner = kit->GetPassenger(seat))
                if (banner->HasAura(SPELL_HORDE_BOMBER_FIRE))
                    ++fireCount;

        if (!fireCount)
            if (Unit* engineering = kit->GetPassenger(HORDE_BOMBER_SEAT_ENGINEERING))
                engineering->RemoveAurasDueToSpell(SPELL_HORDE_BOMBER_BURNING);

        TC_LOG_INFO("scripts", "HordeBomber extinguish: entry={} attempted={} success={} before={} remaining={}", bomber->GetEntry(), fireTarget != nullptr, success, uint32(fireCountBefore), uint32(fireCount));
    }

    void Register() override
    {
        OnEffectHitTarget += SpellEffectFn(spell_icecrown_horde_bomber_fight_fire::FightFire, EFFECT_0, SPELL_EFFECT_DUMMY);
    }
};

// 59622 - launch the actual anti-air rocket at the selected destination.
class spell_icecrown_horde_bomber_rocket : public SpellScript
{
    PrepareSpellScript(spell_icecrown_horde_bomber_rocket);

    void LaunchRocket(SpellEffIndex effIndex)
    {
        Unit* caster = GetCaster();
        if (!GetHordeInfraGreenBomber(caster->GetVehicleBase()))
            return;

        PreventHitDefaultEffect(effIndex);
        if (WorldLocation const* destination = GetExplTargetDest())
            if (int32 rocket = GetEffectInfo(effIndex).CalcValue(caster); rocket > 0)
                caster->CastSpell(destination->GetPosition(), uint32(rocket), true);
    }

    void Register() override
    {
        OnEffectLaunch += SpellEffectFn(spell_icecrown_horde_bomber_rocket::LaunchRocket, EFFECT_0, SPELL_EFFECT_DUMMY);
    }
};

void AddSC_icecrown()
{
    RegisterCreatureAI(npc_icecrown_horde_infra_green_bomber);
    RegisterSpellScript(spell_icecrown_horde_bomber_request);
    RegisterSpellScript(spell_icecrown_horde_bomber_station);
    RegisterSpellScript(spell_icecrown_horde_bomber_charge_shield);
    RegisterSpellScript(spell_icecrown_horde_bomber_shield);
    RegisterSpellScript(spell_icecrown_horde_bomber_fight_fire);
    RegisterSpellScript(spell_icecrown_horde_bomber_rocket);
    RegisterCreatureAI(npc_nergeld);
    RegisterSpellScript(spell_icecrown_nergeld_roar);
    RegisterCreatureAI(npc_argent_valiant);
    RegisterCreatureAI(npc_guardian_pavilion);
    RegisterCreatureAI(npc_tournament_training_dummy);
    RegisterCreatureAI(npc_blessed_banner);
    RegisterCreatureAI(npc_frostbrood_skytalon);
    RegisterSpellScript(spell_icecrown_the_ocular_on_death);
    RegisterSpellScript(spell_icecrown_summon_tualiq_proxy);
    RegisterSpellScript(spell_icecrown_pound_drum);
    RegisterSpellScript(spell_icecrown_chum_the_water);
    RegisterSpellScript(spell_icecrown_through_the_eye_the_eye_of_the_lk);
    RegisterSpellScript(spell_icecrown_through_the_eye_kill_credit_to_master);
    RegisterSpellScript(spell_icecrown_summon_freed_crusader);
    RegisterSpellScript(spell_icecrown_gift_of_the_lich_king);
    RegisterSpellScript(spell_icecrown_consume_minions);
    RegisterSpellScript(spell_icecrown_ebon_blade_banner);
    RegisterSpellScript(spell_icecrown_illidan_kill_credit_master);
    RegisterSpellScript(spell_icecrown_plant_battle_standard);
    RegisterSpellScript(spell_icecrown_jump_jets);
    RegisterSpellScript(spell_icecrown_grab_fake_soldier);
    RegisterSpellScript(spell_icecrown_summon_frost_wyrm);
    RegisterSpellScript(spell_icecrown_summon_soul_moveto_bunny);
    RegisterSpellScript(spell_icecrown_argent_cannon_assault);
    RegisterSpellScript(spell_icecrown_cannons_target);
    RegisterSpellScript(spell_icecrown_bested_trigger);
    RegisterSpellScript(spell_icecrown_burst_at_the_seams_59576);
    RegisterSpellScript(spell_icecrown_burst_at_the_seams_59579);
    RegisterSpellScript(spell_icecrown_bloated_abom_feign_death);
    RegisterSpellScript(spell_icecrown_area_restrict_abom);
    RegisterSpellScript(spell_icecrown_assign_credit_to_master);
    RegisterSpellScript(spell_icecrown_burst_at_the_seams_52510);
    RegisterSpellScript(spell_icecrown_forcecast_bridenbrad_ascension);
}
