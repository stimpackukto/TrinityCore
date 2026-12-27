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
#include "CellImpl.h"
#include "Containers.h"
#include "GameEventMgr.h"
#include "GridNotifiersImpl.h"
#include "MoveSpline.h"
#include "MoveSplineInit.h"
#include "CreatureAIImpl.h"
#include "Player.h"
#include "ScriptedCreature.h"
#include "SpellAuraEffects.h"
#include "SpellScript.h"
#include <algorithm>
#include <vector>

enum Mistletoe
{
    SPELL_CREATE_MISTLETOE          = 26206,
    SPELL_CREATE_HOLLY              = 26207,
    SPELL_CREATE_SNOWFLAKES         = 45036
};

// 26218 - Mistletoe
class spell_winter_veil_mistletoe : public SpellScript
{
    PrepareSpellScript(spell_winter_veil_mistletoe);

    bool Validate(SpellInfo const* /*spell*/) override
    {
        return ValidateSpellInfo(
        {
            SPELL_CREATE_MISTLETOE,
            SPELL_CREATE_HOLLY,
            SPELL_CREATE_SNOWFLAKES
        });
    }

    void HandleScript(SpellEffIndex /*effIndex*/)
    {
        GetCaster()->CastSpell(GetHitUnit(), RAND(SPELL_CREATE_HOLLY, SPELL_CREATE_MISTLETOE, SPELL_CREATE_SNOWFLAKES), true);
    }

    void Register() override
    {
        OnEffectHitTarget += SpellEffectFn(spell_winter_veil_mistletoe::HandleScript, EFFECT_0, SPELL_EFFECT_SCRIPT_EFFECT);
    }
};

enum PX238WinterWondervolt
{
    SPELL_PX_238_WINTER_WONDERVOLT_TRANSFORM_1  = 26157,
    SPELL_PX_238_WINTER_WONDERVOLT_TRANSFORM_2  = 26272,
    SPELL_PX_238_WINTER_WONDERVOLT_TRANSFORM_3  = 26273,
    SPELL_PX_238_WINTER_WONDERVOLT_TRANSFORM_4  = 26274
};

std::array<uint32, 4> const WonderboltTransformSpells =
{
    SPELL_PX_238_WINTER_WONDERVOLT_TRANSFORM_1,
    SPELL_PX_238_WINTER_WONDERVOLT_TRANSFORM_2,
    SPELL_PX_238_WINTER_WONDERVOLT_TRANSFORM_3,
    SPELL_PX_238_WINTER_WONDERVOLT_TRANSFORM_4
};

// 26275 - PX-238 Winter Wondervolt TRAP
class spell_winter_veil_px_238_winter_wondervolt : public SpellScript
{
    PrepareSpellScript(spell_winter_veil_px_238_winter_wondervolt);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo(WonderboltTransformSpells);
    }

    void HandleScript(SpellEffIndex /*effIndex*/)
    {
        Unit* target = GetHitUnit();

        for (uint32 spell : WonderboltTransformSpells)
            if (target->HasAura(spell))
                return;

        target->CastSpell(target, Trinity::Containers::SelectRandomContainerElement(WonderboltTransformSpells), true);
    }

    void Register() override
    {
        OnEffectHitTarget += SpellEffectFn(spell_winter_veil_px_238_winter_wondervolt::HandleScript, EFFECT_0, SPELL_EFFECT_SCRIPT_EFFECT);
    }
};

enum ReindeerTransformation
{
    SPELL_FLYING_REINDEER_310                   = 44827,
    SPELL_FLYING_REINDEER_280                   = 44825,
    SPELL_FLYING_REINDEER_60                    = 44824,
    SPELL_REINDEER_100                          = 25859,
    SPELL_REINDEER_60                           = 25858,
};

// 25860 - Reindeer Transformation
class spell_winter_veil_reindeer_transformation : public SpellScript
{
    PrepareSpellScript(spell_winter_veil_reindeer_transformation);

    bool Validate(SpellInfo const* /*spell*/) override
    {
        return ValidateSpellInfo(
        {
            SPELL_FLYING_REINDEER_310,
            SPELL_FLYING_REINDEER_280,
            SPELL_FLYING_REINDEER_60,
            SPELL_REINDEER_100,
            SPELL_REINDEER_60
        });
    }

    void HandleDummy(SpellEffIndex /* effIndex */)
    {
        Unit* caster = GetCaster();
        if (caster->HasAuraType(SPELL_AURA_MOUNTED))
        {
            float flyspeed = caster->GetSpeedRate(MOVE_FLIGHT);
            float speed = caster->GetSpeedRate(MOVE_RUN);

            caster->RemoveAurasByType(SPELL_AURA_MOUNTED);
            //5 different spells used depending on mounted speed and if mount can fly or not

            if (flyspeed >= 4.1f)
                // Flying Reindeer
                caster->CastSpell(caster, SPELL_FLYING_REINDEER_310, true); //310% flying Reindeer
            else if (flyspeed >= 3.8f)
                // Flying Reindeer
                caster->CastSpell(caster, SPELL_FLYING_REINDEER_280, true); //280% flying Reindeer
            else if (flyspeed >= 1.6f)
                // Flying Reindeer
                caster->CastSpell(caster, SPELL_FLYING_REINDEER_60, true); //60% flying Reindeer
            else if (speed >= 2.0f)
                // Reindeer
                caster->CastSpell(caster, SPELL_REINDEER_100, true); //100% ground Reindeer
            else
                // Reindeer
                caster->CastSpell(caster, SPELL_REINDEER_60, true); //60% ground Reindeer
        }
    }

    void Register() override
    {
        OnEffectHit += SpellEffectFn(spell_winter_veil_reindeer_transformation::HandleDummy, EFFECT_0, SPELL_EFFECT_DUMMY);
    }
};

namespace
{
constexpr uint32 RacerCredit = 49444;
constexpr uint32 RacerExplosion = 40162;
constexpr float SlamRadius = 2.0f;

bool IsControlledRacer(Creature const* car)
{
    return car && (car->GetEntry() == 27664 || car->GetEntry() == 40281) &&
        car->IsInWorld() && car->IsAlive() && car->IsSummon() &&
        car->GetCharmer() && car->GetCharmer()->IsPlayer();
}

// Project onto the actual segment travelled since the last update, including its ends.
float SlamContact(Position const& from, Position const& to, Position const& target)
{
    float const dx = to.GetPositionX() - from.GetPositionX();
    float const dy = to.GetPositionY() - from.GetPositionY();
    float const dz = to.GetPositionZ() - from.GetPositionZ();
    float const x = target.GetPositionX() - from.GetPositionX();
    float const y = target.GetPositionY() - from.GetPositionY();
    float const z = target.GetPositionZ() - from.GetPositionZ();
    float const lengthSq = dx * dx + dy * dy + dz * dz;
    float const dot = x * dx + y * dy + z * dz;
    if (lengthSq < 0.0001f || dot < 0.0f)
        return -1.0f;

    float const t = std::min(1.0f, dot / lengthSq);
    float const a = x - t * dx, b = y - t * dy, c = z - t * dz;
    return a * a + b * b + c * c <= SlamRadius * SlamRadius ? t : -1.0f;
}

// Owned by the car's event queue. Never retain a pointer to another car or its driver.
class RacerSlamEvent final : public BasicEvent
{
public:
    explicit RacerSlamEvent(Creature& car) : _car(car), _driver(car.GetCharmerGUID()),
        _spline(car.movespline->GetId()), _last(car.GetPosition()) { }

    bool Execute(uint64 /*time*/, uint32 /*diff*/) override
    {
        if (!IsControlledRacer(&_car) || _car.GetCharmerGUID() != _driver ||
            _car.movespline->GetId() != _spline || ++_checks > 40)
            return true;

        Position const current = _car.GetPosition();
        float const distance = current.GetExactDist(_last);
        if (distance > 21.0f)
            return true;

        if (distance > 0.01f)
        {
            // Possessed pets can be in the world container rather than the grid container.
            auto eligible = [this](Creature* other)
            {
                return IsControlledRacer(other) && other->GetCharmerGUID() != _driver;
            };
            std::vector<Creature*> nearby;
            Trinity::CreatureListSearcher<decltype(eligible)> searcher(&_car, nearby, eligible);
            Cell::VisitAllObjects(&_car, searcher, distance + SlamRadius);

            Creature* victim = nullptr;
            float first = 2.0f;
            for (Creature* candidate : nearby)
            {
                float const t = SlamContact(_last, current, candidate->GetPosition());
                if (t >= 0.0f && t < first && _car.IsWithinLOSInMap(candidate))
                {
                    first = t;
                    victim = candidate;
                }
            }

            if (victim)
            {
                _car.StopMoving();
                victim->CastSpell(victim, RacerExplosion, true);
                // Release possession immediately so a second hit cannot claim the same car.
                victim->RemoveCharmAuras();
                if (victim->IsInWorld())
                    victim->DespawnOrUnsummon();
                if (IsHolidayActive(HOLIDAY_FEAST_OF_WINTER_VEIL))
                    _car.CastSpell(&_car, RacerCredit, true);
                return true;
            }
            _last = current;
        }

        if (_car.movespline->Finalized())
            return true;

        _car.m_Events.AddEvent(this, _car.m_Events.CalculateTime(50ms), false);
        return false;
    }

private:
    Creature& _car;
    ObjectGuid const _driver;
    uint32 const _spline;
    Position _last;
    uint32 _checks = 0;
};
}

// 49297 - Racer Rocket Slam
class spell_winter_veil_racer_slam : public SpellScript
{
    PrepareSpellScript(spell_winter_veil_racer_slam);

    bool Validate(SpellInfo const* /*info*/) override
    {
        return ValidateSpellInfo({ RacerCredit, RacerExplosion });
    }

    void HandleSlam(SpellEffIndex index)
    {
        Creature* car = GetCaster()->ToCreature();
        if (!IsControlledRacer(car))
            return;

        // Replace only the unused target bunny. Keep the original cooldown and effect 1.
        PreventHitDefaultEffect(index);
        if (car->GetTransport() || car->HasUnitState(UNIT_STATE_ROOT | UNIT_STATE_STUNNED))
            return;

        Position destination = car->GetPosition();
        car->MovePositionToFirstCollision(destination, 20.0f, 0.0f);
        if (destination.GetExactDist(car->GetPosition()) < 0.1f)
            return;

        Movement::MoveSplineInit move(car);
        move.MoveTo(destination.GetPositionX(), destination.GetPositionY(), destination.GetPositionZ(), false);
        move.SetVelocity(25.0f);
        if (move.Launch() > 0)
            car->m_Events.AddEvent(new RacerSlamEvent(*car), car->m_Events.CalculateTime(50ms));
    }

    void Register() override
    {
        OnEffectHit += SpellEffectFn(spell_winter_veil_racer_slam::HandleSlam, EFFECT_0, SPELL_EFFECT_SUMMON);
    }
};

void AddSC_event_winter_veil()
{
    RegisterSpellScript(spell_winter_veil_racer_slam);
    RegisterSpellScript(spell_winter_veil_mistletoe);
    RegisterSpellScript(spell_winter_veil_px_238_winter_wondervolt);
    RegisterSpellScript(spell_winter_veil_reindeer_transformation);
}
