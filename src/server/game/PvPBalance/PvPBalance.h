#ifndef STIMPACK_PVP_BALANCE_H
#define STIMPACK_PVP_BALANCE_H

#include "Define.h"

namespace PvPBalance
{
    struct TC_GAME_API TeamPower
    {
        uint32 PlayerCount = 0;
        uint32 VehicleCount = 0;

        uint64 EquipmentPower = 0;
        uint64 VehiclePower = 0;

        uint64 Total() const
        {
            return EquipmentPower + VehiclePower;
        }

        void AddPlayer(uint32 gearScore);
        void AddVehicle(uint32 power);
        void Clear();
    };

    struct PowerComparison
    {
        uint64 FirstPower = 0;
        uint64 SecondPower = 0;
        uint64 Difference = 0;

        // -1: first team weaker
        //  0: equal
        //  1: second team weaker
        int8 WeakerSide = 0;

        double PowerRatio = 1.0;
    };

    class TC_GAME_API BalanceEngine
    {
    public:

        static uint32 CalculateTenacityStack(
            uint64 firstTeamPower,
            uint64 secondTeamPower);

        static double CalculateBonusPercent(
            uint64 firstTeamPower,
            uint64 secondTeamPower);

        static PowerComparison Compare(
            TeamPower const& first,
            TeamPower const& second);
    };
}

#endif
