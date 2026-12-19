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
#include "ScriptedCreature.h"
#include "MotionMaster.h"
#include <list>
#include "SpellScript.h"
#include "Unit.h"

/*######
## Quest 5206: Marauders of Darrowshire
######*/

enum MaraudersOfDarrowshire
{
    SPELL_CREATE_RESONATING_SKULL   = 17269,
    SPELL_CREATE_BONE_DUST          = 17270
};

// 17271 - Test Fetid Skull
class spell_eastern_plaguelands_test_fetid_skull : public SpellScript
{
    PrepareSpellScript(spell_eastern_plaguelands_test_fetid_skull);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_CREATE_RESONATING_SKULL, SPELL_CREATE_BONE_DUST });
    }

    void HandleDummy(SpellEffIndex /*effIndex*/)
    {
        GetCaster()->CastSpell(GetCaster(), roll_chance_i(50) ? SPELL_CREATE_RESONATING_SKULL : SPELL_CREATE_BONE_DUST, TRIGGERED_IGNORE_POWER_AND_REAGENT_COST);
    }

    void Register() override
    {
        OnEffectHit += SpellEffectFn(spell_eastern_plaguelands_test_fetid_skull::HandleDummy, EFFECT_0, SPELL_EFFECT_DUMMY);
    }
};


/*######
## Quest 9165: Writ of Safe Passage - Guard Didier's supply caravan
######*/

enum DidierCaravan
{
    NPC_GUARD_DIDIER = 16226,
    NPC_CARAVAN_MULE = 16232,
    NPC_FIELD_MARSHAL_CHAMBERS = 16254,
    SPELL_MARK_OF_DIDIER = 28114,
    DATA_MULE_DIED = 1,
    EVENT_SUMMON_CHAMBERS = 1,
    CHAMBERS_PATH = 91650020
};

class npc_guard_didier : public CreatureScript
{
public:
    npc_guard_didier() : CreatureScript("npc_guard_didier") { }

    struct npc_guard_didierAI : public ScriptedAI
    {
        npc_guard_didierAI(Creature* creature) : ScriptedAI(creature) { }

        EventMap _events;
        bool _finished = false;
        bool _failed = false;

        void JustAppeared() override
        {
            _events.Reset();
            _finished = false;
            _failed = false;
            me->SetReactState(REACT_PASSIVE);
            me->RemoveNpcFlag(UNIT_NPC_FLAG_QUESTGIVER);
            me->GetMotionMaster()->MovePath(91650010, false);
        }

        void StopCaravan(bool despawnLeader)
        {
            me->GetMotionMaster()->MoveIdle();
            std::list<Creature*> mules;
            GetCreatureListWithEntryInGrid(mules, me, NPC_CARAVAN_MULE, 65.0f);
            for (Creature* mule : mules)
            {
                mule->RemoveAurasDueToSpell(SPELL_MARK_OF_DIDIER);
                mule->DespawnOrUnsummon(90s);
            }

            me->RemoveAurasDueToSpell(SPELL_MARK_OF_DIDIER);
            if (despawnLeader)
                me->DespawnOrUnsummon(90s);
        }

        void SetData(uint32 type, uint32 data) override
        {
            if (type != DATA_MULE_DIED || !data || _finished || _failed)
                return;

            _failed = true;
            _events.Reset();
            StopCaravan(true);
        }

        void JustDied(Unit* /*killer*/) override
        {
            _failed = true;
            _events.Reset();
            StopCaravan(false);
        }

        void JustEngagedWith(Unit* who) override
        {
            if (!who || _finished || _failed)
                return;

            me->SetReactState(REACT_AGGRESSIVE);
            AttackStart(who);
        }

        void DamageTaken(Unit* attacker, uint32& /*damage*/, DamageEffectType /*damageType*/, SpellInfo const* /*spellInfo*/) override
        {
            if (!attacker || _finished || _failed)
                return;

            me->SetReactState(REACT_AGGRESSIVE);
            AttackStart(attacker);
        }

        void MoveInLineOfSight(Unit* who) override
        {
            if (who && me->IsWithinDistInMap(who, 25.0f))
                ScriptedAI::MoveInLineOfSight(who);
        }

        void WaypointReached(uint32 waypointId, uint32 /*pathId*/) override
        {
            if (_failed || _finished)
                return;

            if (waypointId == 2)
                me->RemoveNpcFlag(UNIT_NPC_FLAG_QUESTGIVER);
            else if (waypointId == 6)
            {
                me->CastSpell(me, SPELL_MARK_OF_DIDIER, true);
                std::list<Creature*> mules;
                GetCreatureListWithEntryInGrid(mules, me, NPC_CARAVAN_MULE, 65.0f);
                for (Creature* mule : mules)
                    mule->CastSpell(mule, SPELL_MARK_OF_DIDIER, true);
            }
            else if (waypointId == 53)
            {
                _finished = true;
                me->GetMotionMaster()->MoveIdle();
                me->RemoveAurasDueToSpell(SPELL_MARK_OF_DIDIER);
                me->SetNpcFlag(UNIT_NPC_FLAG_QUESTGIVER);
                _events.ScheduleEvent(EVENT_SUMMON_CHAMBERS, 1ms);
            }
        }

        void UpdateAI(uint32 diff) override
        {
            _events.Update(diff);
            while (uint32 eventId = _events.ExecuteEvent())
            {
                if (eventId == EVENT_SUMMON_CHAMBERS && _finished && !_failed)
                {
                    if (Creature* chambers = me->SummonCreature(NPC_FIELD_MARSHAL_CHAMBERS,
                        2853.93f, -3872.10f, 108.221f, 4.13643f,
                        TEMPSUMMON_TIMED_DESPAWN, 11min))
                    {
                        chambers->setActive(true);
                        chambers->GetMotionMaster()->MovePath(CHAMBERS_PATH, false);
                    }
                }
            }

            if (UpdateVictim())
                DoMeleeAttackIfReady();
        }
    };

    CreatureAI* GetAI(Creature* creature) const override { return new npc_guard_didierAI(creature); }
};

class npc_caravan_mule : public CreatureScript
{
public:
    npc_caravan_mule() : CreatureScript("npc_caravan_mule") { }

    struct npc_caravan_muleAI : public ScriptedAI
    {
        npc_caravan_muleAI(Creature* creature) : ScriptedAI(creature) { }

        void Reset() override { me->SetReactState(REACT_PASSIVE); }

        void JustEngagedWith(Unit* who) override
        {
            if (!who)
                return;

            me->SetReactState(REACT_AGGRESSIVE);
            AttackStart(who);
        }

        void DamageTaken(Unit* attacker, uint32& /*damage*/, DamageEffectType /*damageType*/, SpellInfo const* /*spellInfo*/) override
        {
            if (!attacker)
                return;

            me->SetReactState(REACT_AGGRESSIVE);
            AttackStart(attacker);
        }

        void MoveInLineOfSight(Unit* who) override
        {
            if (who && me->IsWithinDistInMap(who, 25.0f))
                ScriptedAI::MoveInLineOfSight(who);
        }

        void JustDied(Unit* /*killer*/) override
        {
            if (Creature* didier = GetClosestCreatureWithEntry(me, NPC_GUARD_DIDIER, 65.0f))
                didier->AI()->SetData(DATA_MULE_DIED, 1);
        }

        void UpdateAI(uint32 /*diff*/) override
        {
            if (UpdateVictim())
                DoMeleeAttackIfReady();
        }
    };

    CreatureAI* GetAI(Creature* creature) const override { return new npc_caravan_muleAI(creature); }
};

void AddSC_eastern_plaguelands()
{
    RegisterSpellScript(spell_eastern_plaguelands_test_fetid_skull);
    new npc_guard_didier();
    new npc_caravan_mule();
}
