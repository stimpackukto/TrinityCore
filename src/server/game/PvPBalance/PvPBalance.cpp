#include "PvPBalance.h"

namespace PvPBalance
{
    void TeamPower::AddPlayer(uint32 gearScore)
    {
        ++PlayerCount;
        EquipmentPower += gearScore;
    }

    void TeamPower::AddVehicle(uint32 power)
    {
        ++VehicleCount;
        VehiclePower += power;
    }

    void TeamPower::Clear()
    {
        PlayerCount = 0;
        VehicleCount = 0;
        EquipmentPower = 0;
        VehiclePower = 0;
    }

    PowerComparison BalanceEngine::Compare(
        TeamPower const& first,
        TeamPower const& second)
    {
        PowerComparison result;

        result.FirstPower = first.Total();
        result.SecondPower = second.Total();

        if (result.FirstPower == result.SecondPower)
            return result;

        uint64 stronger;
        uint64 weaker;

        if (result.FirstPower < result.SecondPower)
        {
            result.WeakerSide = -1;
            stronger = result.SecondPower;
            weaker = result.FirstPower;
        }
        else
        {
            result.WeakerSide = 1;
            stronger = result.FirstPower;
            weaker = result.SecondPower;
        }

        result.Difference = stronger - weaker;
        result.PowerRatio =
            static_cast<double>(weaker) /
            static_cast<double>(stronger);

        return result;
    }
}

double PvPBalance::BalanceEngine::CalculateBonusPercent(
    uint64 firstTeamPower,
    uint64 secondTeamPower)
{
    if (!firstTeamPower || !secondTeamPower ||
        firstTeamPower == secondTeamPower)
        return 0.0;

    uint64 stronger = firstTeamPower > secondTeamPower
        ? firstTeamPower : secondTeamPower;

    uint64 weaker = firstTeamPower < secondTeamPower
        ? firstTeamPower : secondTeamPower;

    return (static_cast<double>(stronger) /
        static_cast<double>(weaker) - 1.0) * 100.0;
}

// Preserve the existing STIMPACK Tenacity thresholds.
// Compare total team equipment power instead of player count.
uint32 PvPBalance::BalanceEngine::CalculateTenacityStack(
    uint64 firstTeamPower,
    uint64 secondTeamPower)
{
    if (!firstTeamPower || !secondTeamPower ||
        firstTeamPower == secondTeamPower)
        return 0;

    uint64 stronger = firstTeamPower > secondTeamPower
        ? firstTeamPower : secondTeamPower;

    uint64 weaker = firstTeamPower < secondTeamPower
        ? firstTeamPower : secondTeamPower;

    double ratio = static_cast<double>(stronger) /
        static_cast<double>(weaker);

    if (ratio < 1.5)
        return 0;

    if (ratio < 2.0)
        return 1;

    if (ratio < 2.5)
        return 2;

    if (ratio < 3.0)
        return 3;

    if (ratio < 4.0)
        return 4;

    return 5;
}
