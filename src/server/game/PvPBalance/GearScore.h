#ifndef STIMPACK_PVP_GEAR_SCORE_H
#define STIMPACK_PVP_GEAR_SCORE_H

#include "Define.h"

class Item;
class Player;

namespace PvPBalance
{
    // STIMPACK equipment power scale, not the historical GearScore addon formula.
    // A complete set of epic item-level 251 equipment scores approximately 6000.
    class TC_GAME_API GearScore
    {
    public:
        // Scores one equipped item; broken items contribute zero.
        static uint32 CalculateItem(Item const* item);

        // Call on the player's owning game thread. Reads equipped items only.
        static uint32 Calculate(Player const& player);
    };
}

#endif
