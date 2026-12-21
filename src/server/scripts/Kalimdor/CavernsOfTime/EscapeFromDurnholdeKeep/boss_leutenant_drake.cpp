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

#include "ScriptMgr.h"
#include "Creature.h"
#include "GameObject.h"
#include "GameObjectAI.h"
#include "InstanceScript.h"
#include "MotionMaster.h"
#include "SpellInfo.h"
#include "ScriptedCreature.h"
#include "old_hillsbrad.h"

enum Text
{
    SAY_ENTER                = 0,
    SAY_AGGRO                = 1,
    SAY_SLAY                 = 2,
    SAY_MORTAL               = 3,
    SAY_SHOUT                = 4,
    SAY_DEATH                = 5
};

enum Spells
{
    SPELL_WHIRLWIND          = 31909,
    SPELL_EXPLODING_SHOT     = 33792,
    SPELL_HAMSTRING          = 9080,
    SPELL_MORTAL_STRIKE      = 31911,
    SPELL_FRIGHTENING_SHOUT  = 33789
};

struct boss_lieutenant_drake : public BossAI
{
    boss_lieutenant_drake(Creature* creature) : BossAI(creature, DATA_LIEUTENANT_DRAKE) { }

    void InitializeAI() override
    {
        BossAI::InitializeAI();
        runSecondPath = false;
        pathId = NPC_LIEUTENANT_DRAKE * 10;
        me->GetMotionMaster()->MovePath(pathId, false);
    }

    void JustEngagedWith(Unit* who) override
    {
        _JustEngagedWith(who);
        Talk(SAY_AGGRO);
        scheduler.Schedule(4s, [this](TaskContext context)
        {
            DoCastSelf(SPELL_WHIRLWIND);
            context.Repeat(25s);
        }).Schedule(14s, [this](TaskContext context)
        {
            if (roll_chance_i(40))
            {
                Talk(SAY_SHOUT);
            }
            DoCastVictim(SPELL_FRIGHTENING_SHOUT);
            context.Repeat(25s);
        }).Schedule(9s, [this](TaskContext context)
        {
            if (roll_chance_i(40))
            {
                Talk(SAY_MORTAL);
            }
            DoCastVictim(SPELL_MORTAL_STRIKE);
            context.Repeat(10s);
        }).Schedule(18s, [this](TaskContext context)
        {
            DoCastVictim(SPELL_HAMSTRING);
            context.Repeat(25s);
        }).Schedule(1s, [this](TaskContext context)
        {
            if (Unit* target = SelectTarget(SelectTargetMethod::Random, 0, 40.0f, false, false))
            {
                DoCast(target, SPELL_EXPLODING_SHOT);
            }
            context.Repeat(25s);
        });
    }

    void KilledUnit(Unit* victim) override
    {
        if (victim->IsPlayer())
        {
            Talk(SAY_SLAY);
        }
    }

    void JustDied(Unit* /*killer*/) override
    {
        _JustDied();
        Talk(SAY_DEATH);
    }

    void WaypointReached(uint32 point, uint32 /*path*/) override
    {

        if (pathId == me->GetEntry() * 10)
        {
            switch (point)
            {
                case 8:
                    Talk(SAY_ENTER);
                    break;
                case 11:
                    pathId = (me->GetEntry() * 10) + 1;
                    runSecondPath = true;
                    break;
                default:
                    break;
            }
        }
    }

    void JustReachedHome() override
    {
        BossAI::JustReachedHome();
        me->GetMotionMaster()->MovePath(pathId, pathId == NPC_LIEUTENANT_DRAKE * 10 + 1);
    }

    void UpdateAI(uint32 diff) override
    {
        if (runSecondPath && !me->IsEngaged())
        {
            runSecondPath = false;
            me->GetMotionMaster()->MovePath(pathId, true);
        }

        if (!UpdateVictim())
            return;

        scheduler.Update(diff);
        if (me->HasUnitState(UNIT_STATE_CASTING))
            return;

        DoMeleeAttackIfReady();
    }

private:
    uint32 pathId = NPC_LIEUTENANT_DRAKE * 10;
    bool runSecondPath = false;
};

// AC counts the actual planting spell rather than opening the barrel gossip.
struct go_barrel_old_hillsbrad : public GameObjectAI
{
    go_barrel_old_hillsbrad(GameObject* go) : GameObjectAI(go) { }

    void SpellHit(WorldObject* /*caster*/, SpellInfo const* spell) override
    {
        if (spell->Id != 32744 || _planted)
            return;

        if (InstanceScript* instance = me->GetInstanceScript())
        {
            if (instance->GetData(TYPE_BARREL_DIVERSION) == DONE)
                return;
            _planted = true;
            me->SetFlag(GO_FLAG_NOT_SELECTABLE);
            instance->SetData(DATA_BOMBS_PLACED, 1);
        }
    }
private:
    bool _planted = false;
};

void AddSC_boss_lieutenant_drake()
{
    RegisterOldHillsbradCreatureAI(boss_lieutenant_drake);
    RegisterOldHillsbradGameObjectAI(go_barrel_old_hillsbrad);
}
