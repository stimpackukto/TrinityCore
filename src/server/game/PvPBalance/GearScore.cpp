#include "GearScore.h"
#include "Item.h"
#include "ItemTemplate.h"
#include "Player.h"
#include <cmath>

namespace
{
    constexpr double ReferenceItemLevel = 251.0;
    constexpr double ReferenceScore = 6000.0;
    constexpr double CombatSlotCount = 17.0;

    double CalculateItemPower(Item const* item)
    {
        if (!item || item->IsBroken())
            return 0.0;

        ItemTemplate const* itemTemplate = item->GetTemplate();
        if (!itemTemplate)
            return 0.0;

        if (itemTemplate->GetInventoryType() == INVTYPE_BODY ||
            itemTemplate->GetInventoryType() == INVTYPE_TABARD)
            return 0.0;

        return itemTemplate->GetItemLevelIncludingQuality() *
            ReferenceScore / (ReferenceItemLevel * CombatSlotCount);
    }
}

uint32 PvPBalance::GearScore::CalculateItem(Item const* item)
{
    return static_cast<uint32>(std::lround(CalculateItemPower(item)));
}

uint32 PvPBalance::GearScore::Calculate(Player const& player)
{
    double total = 0.0;
    for (uint8 slot = EQUIPMENT_SLOT_START; slot < EQUIPMENT_SLOT_END; ++slot)
    {
        if (slot == EQUIPMENT_SLOT_BODY || slot == EQUIPMENT_SLOT_TABARD)
            continue;

        Item const* item = player.GetItemByPos(INVENTORY_SLOT_BAG_0, slot);
        double power = CalculateItemPower(item);

        // A single two-handed weapon occupies both weapon slots. Do not
        // double-count it when an off-hand item is equipped (Titan's Grip).
        if (slot == EQUIPMENT_SLOT_MAINHAND && item &&
            item->GetTemplate() && item->GetTemplate()->GetInventoryType() == INVTYPE_2HWEAPON &&
            !player.GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_OFFHAND))
            power *= 2.0;

        total += power;
    }
    return static_cast<uint32>(std::lround(total));
}
