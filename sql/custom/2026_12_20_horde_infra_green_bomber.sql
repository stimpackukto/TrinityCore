-- Horde Infra-green Bomber quests: 13373, 13374, 13376, 13406.
-- Apply to the TEST world database manually after building the matching worldserver.
-- Requires zone_icecrown.cpp from the same patch. Safe to reapply.
-- Flight waypoints adapted from AzerothCore (GPL-2.0-or-later):
-- https://github.com/azerothcore/azerothcore-wotlk/blob/3cc54445b02aca42bcae0478f572e47406bc5d33/data/sql/base/db_world/waypoints.sql
START TRANSACTION;

-- Restore the original Horde bombardier gossip.
UPDATE creature_template
SET npcflag = npcflag | 1, gossip_menu_id = 10120, AIName = 'SmartAI'
WHERE entry = 31839;

INSERT IGNORE INTO gossip_menu (MenuID, TextID, VerifiedBuild)
VALUES (10120, 14047, 0);
INSERT IGNORE INTO gossip_menu_option
(MenuID, OptionID, OptionIcon, OptionText, OptionBroadcastTextID, OptionType, OptionNpcFlag)
VALUES (10120, 0, 0, 'Give me a bomber!', 32344, 1, 1);

-- Keep any existing unrelated conditions. These are the original quest-state alternatives.
INSERT IGNORE INTO conditions
(SourceTypeOrReferenceId, SourceGroup, SourceEntry, SourceId, ElseGroup,
 ConditionTypeOrReference, ConditionTarget, ConditionValue1, ConditionValue2, ConditionValue3, Comment)
VALUES
(15, 10120, 0, 0, 1, 47, 0, 13373, 10, 0, 'Bomber request - Fringe Science Benefits'),
(15, 10120, 0, 0, 2, 47, 0, 13374, 10, 0, 'Bomber request - Amped for Revolt'),
(15, 10120, 0, 0, 3, 47, 0, 13376, 10, 0, 'Bomber request - Total Ohmage'),
(15, 10120, 0, 0, 4, 47, 0, 13406, 10, 0, 'Bomber request - Riding the Wavelength');

-- Keep the existing Waiting for Bomber event. Trigger the aura and do not
-- reapply it while it is already waiting for a vehicle (SMARTCAST 2 | 32).
INSERT IGNORE INTO smart_scripts
(entryorguid, source_type, id, link, event_type, event_param1, event_param2,
 action_type, action_param1, action_param2, target_type, comment)
VALUES (31839, 0, 0, 0, 62, 10120, 0, 11, 59779, 34, 7,
 'Rizzy Ratchwiggle - Gossip select - Cast Waiting for Bomber');
UPDATE smart_scripts
SET action_param2 = action_param2 | 34
WHERE entryorguid = 31839 AND source_type = 0
  AND event_type = 62 AND event_param1 = 10120 AND event_param2 = 0
  AND action_type = 11 AND action_param1 = 59779;

-- Short and long Horde bombers: use the matching existing vehicle layout.
UPDATE creature_template
SET npcflag = npcflag | 16777216, VehicleId = 287,
    AIName = '', ScriptName = 'npc_icecrown_horde_infra_green_bomber',
    RegenHealth = 0
WHERE entry IN (31838, 32513);

UPDATE creature_template
SET npcflag = npcflag | 16777216
WHERE entry IN (31856, 31840, 32152);

INSERT INTO creature_template_movement (CreatureId, Ground, Swim, Flight, Rooted)
VALUES (31838, 0, 0, 2, 0), (32513, 0, 0, 2, 0)
ON DUPLICATE KEY UPDATE Ground = VALUES(Ground), Swim = VALUES(Swim),
    Flight = VALUES(Flight), Rooted = VALUES(Rooted);

-- Both bombers use the three nested station vehicles, visual passengers and pilot.
INSERT INTO vehicle_template_accessory
(entry, accessory_entry, seat_id, minion, description, summontype, summontimer)
VALUES
(31838, 31856, 0, 1, 'Horde Infra-green Bomber - accessory 0', 8, 0),
(31838, 31840, 1, 1, 'Horde Infra-green Bomber - accessory 1', 8, 0),
(31838, 32152, 2, 1, 'Horde Infra-green Bomber - accessory 2', 8, 0),
(31838, 32214, 3, 1, 'Horde Infra-green Bomber - accessory 3', 8, 0),
(31838, 32215, 4, 1, 'Horde Infra-green Bomber - accessory 4', 8, 0),
(31838, 32215, 5, 1, 'Horde Infra-green Bomber - accessory 5', 8, 0),
(31838, 32256, 6, 1, 'Horde Infra-green Bomber - accessory 6', 8, 0),
(31838, 32317, 7, 1, 'Horde Infra-green Bomber - accessory 7', 8, 0),
(32513, 31856, 0, 1, 'Horde Infra-green Bomber - accessory 0', 8, 0),
(32513, 31840, 1, 1, 'Horde Infra-green Bomber - accessory 1', 8, 0),
(32513, 32152, 2, 1, 'Horde Infra-green Bomber - accessory 2', 8, 0),
(32513, 32214, 3, 1, 'Horde Infra-green Bomber - accessory 3', 8, 0),
(32513, 32215, 4, 1, 'Horde Infra-green Bomber - accessory 4', 8, 0),
(32513, 32215, 5, 1, 'Horde Infra-green Bomber - accessory 5', 8, 0),
(32513, 32256, 6, 1, 'Horde Infra-green Bomber - accessory 6', 8, 0),
(32513, 32317, 7, 1, 'Horde Infra-green Bomber - accessory 7', 8, 0)
ON DUPLICATE KEY UPDATE accessory_entry = VALUES(accessory_entry),
    minion = VALUES(minion), summontype = VALUES(summontype), summontimer = VALUES(summontimer);

-- Use the actual station-specific ride spell. The parent ride spell is kept
-- for installing passengers into the parent vehicle.
DELETE FROM npc_spellclick_spells
WHERE npc_entry IN (31856, 31840, 32152) AND spell_id = 46598;
INSERT INTO npc_spellclick_spells (npc_entry, spell_id, cast_flags, user_type)
VALUES (31838, 46598, 1, 0), (32513, 46598, 1, 0),
       (31856, 59060, 1, 0), (31840, 59060, 1, 0), (32152, 59060, 1, 0)
ON DUPLICATE KEY UPDATE cast_flags = VALUES(cast_flags), user_type = VALUES(user_type);

-- Original station controls and actions; preserve any unrelated slots.
INSERT INTO creature_template_spell (CreatureID, `Index`, Spell, VerifiedBuild)
VALUES
(31840,0,59622,12340), (31840,1,61313,12340),
(31840,3,59196,12340), (31840,4,59194,12340), (31840,5,59193,12340),
(31856,0,59059,12340),
(31856,3,59196,12340), (31856,4,59194,12340), (31856,5,59193,12340),
(32152,0,59061,12340), (32152,1,61093,12340),
(32152,3,59196,12340), (32152,4,59194,12340), (32152,5,59193,12340)
ON DUPLICATE KEY UPDATE Spell = VALUES(Spell), VerifiedBuild = VALUES(VerifiedBuild);

INSERT INTO creature_template_addon (entry, auras)
VALUES (31840, '59458'), (31856, '59443')
ON DUPLICATE KEY UPDATE auras =
IF(FIND_IN_SET(VALUES(auras), REPLACE(COALESCE(auras, ''), ' ', ',')) > 0,
    auras, TRIM(CONCAT(COALESCE(auras, ''), ' ', VALUES(auras))));

INSERT IGNORE INTO spell_script_names (spell_id, ScriptName)
VALUES
(59779, 'spell_icecrown_horde_bomber_request'),
(59193, 'spell_icecrown_horde_bomber_station'),
(59194, 'spell_icecrown_horde_bomber_station'),
(59196, 'spell_icecrown_horde_bomber_station'),
(59061, 'spell_icecrown_horde_bomber_charge_shield'),
(59288, 'spell_icecrown_horde_bomber_shield'),
(61093, 'spell_icecrown_horde_bomber_fight_fire'),
(59622, 'spell_icecrown_horde_bomber_rocket');

-- TrinityCore reads waypoint_data (not AzerothCore's waypoints table).
-- Original short route: 69 points; original long route: 110 points.
DELETE FROM waypoint_data WHERE id IN (31838, 32513);
INSERT INTO waypoint_data
(id, point, position_x, position_y, position_z, orientation, delay, move_type, action, action_chance, wpguid)
VALUES
(31838, 1, 7753.45, 2044.47, 592.04, NULL, 0, 1, 0, 100, 0),
(31838, 2, 7766.17, 2004.16, 575.364, NULL, 0, 1, 0, 100, 0),
(31838, 3, 7804.4, 1951.74, 549.136, NULL, 0, 1, 0, 100, 0),
(31838, 4, 7825.09, 1928.68, 532.879, NULL, 0, 1, 0, 100, 0),
(31838, 5, 7866.31, 1885.58, 496.232, NULL, 0, 1, 0, 100, 0),
(31838, 6, 7895.59, 1845.43, 466.525, NULL, 0, 1, 0, 100, 0),
(31838, 7, 7883.56, 1804.89, 449.938, NULL, 0, 1, 0, 100, 0),
(31838, 8, 7837, 1801.84, 435.217, NULL, 0, 1, 0, 100, 0),
(31838, 9, 7815.85, 1813.61, 431.672, NULL, 0, 1, 0, 100, 0),
(31838, 10, 7772.53, 1841.07, 431.172, NULL, 0, 1, 0, 100, 0),
(31838, 11, 7739.59, 1852.73, 430.873, NULL, 0, 1, 0, 100, 0),
(31838, 12, 7701.6, 1856.26, 428.418, NULL, 0, 1, 0, 100, 0),
(31838, 13, 7658.51, 1855.49, 430.772, NULL, 0, 1, 0, 100, 0),
(31838, 14, 7634.45, 1847.34, 432.35, NULL, 0, 1, 0, 100, 0),
(31838, 15, 7587.81, 1815.65, 431.884, NULL, 0, 1, 0, 100, 0),
(31838, 16, 7577.23, 1780.84, 425.398, NULL, 0, 1, 0, 100, 0),
(31838, 17, 7588.97, 1748.31, 416.64, NULL, 0, 1, 0, 100, 0),
(31838, 18, 7606.15, 1728.53, 411.093, NULL, 0, 1, 0, 100, 0),
(31838, 19, 7635.87, 1700.63, 410.406, NULL, 0, 1, 0, 100, 0),
(31838, 20, 7661.84, 1677.63, 415.037, NULL, 0, 1, 0, 100, 0),
(31838, 21, 7683.93, 1657.1, 418.071, NULL, 0, 1, 0, 100, 0),
(31838, 22, 7730.4, 1647.6, 420.767, NULL, 0, 1, 0, 100, 0),
(31838, 23, 7760.93, 1663.64, 426.739, NULL, 0, 1, 0, 100, 0),
(31838, 24, 7817.86, 1688.59, 436.1, NULL, 0, 1, 0, 100, 0),
(31838, 25, 7857.05, 1734.45, 413.059, NULL, 0, 1, 0, 100, 0),
(31838, 26, 7865.85, 1752.09, 411.13, NULL, 0, 1, 0, 100, 0),
(31838, 27, 7873.44, 1803.01, 416.629, NULL, 0, 1, 0, 100, 0),
(31838, 28, 7853.76, 1838.35, 425.217, NULL, 0, 1, 0, 100, 0),
(31838, 29, 7816.59, 1856.3, 430.695, NULL, 0, 1, 0, 100, 0),
(31838, 30, 7778.95, 1853.29, 432.243, NULL, 0, 1, 0, 100, 0),
(31838, 31, 7750.59, 1828.18, 431.892, NULL, 0, 1, 0, 100, 0),
(31838, 32, 7735.12, 1799.6, 429.134, NULL, 0, 1, 0, 100, 0),
(31838, 33, 7720.96, 1767.72, 426.263, NULL, 0, 1, 0, 100, 0),
(31838, 34, 7709.29, 1745.03, 423.882, NULL, 0, 1, 0, 100, 0),
(31838, 35, 7687.72, 1717.87, 419.22, NULL, 0, 1, 0, 100, 0),
(31838, 36, 7663.97, 1692.6, 414.53, NULL, 0, 1, 0, 100, 0),
(31838, 37, 7639.08, 1668.44, 409.85, NULL, 0, 1, 0, 100, 0),
(31838, 38, 7606.57, 1637.13, 404.108, NULL, 0, 1, 0, 100, 0),
(31838, 39, 7614.29, 1603.57, 397.91, NULL, 0, 1, 0, 100, 0),
(31838, 40, 7624.51, 1570.93, 390.542, NULL, 0, 1, 0, 100, 0),
(31838, 41, 7634.43, 1530.19, 382.105, NULL, 0, 1, 0, 100, 0),
(31838, 42, 7613.33, 1494.48, 381.294, NULL, 0, 1, 0, 100, 0),
(31838, 43, 7584.1, 1491.31, 387.931, NULL, 0, 1, 0, 100, 0),
(31838, 44, 7555.27, 1497.66, 401.862, NULL, 0, 1, 0, 100, 0),
(31838, 45, 7523.53, 1511.46, 421.102, NULL, 0, 1, 0, 100, 0),
(31838, 46, 7489.08, 1510.24, 431.514, NULL, 0, 1, 0, 100, 0),
(31838, 47, 7477.76, 1486.37, 435.962, NULL, 0, 1, 0, 100, 0),
(31838, 48, 7498.74, 1445.82, 440.44, NULL, 0, 1, 0, 100, 0),
(31838, 49, 7532.11, 1412.9, 448.849, NULL, 0, 1, 0, 100, 0),
(31838, 50, 7563.08, 1404.79, 453.795, NULL, 0, 1, 0, 100, 0),
(31838, 51, 7601.4, 1415.79, 458.653, NULL, 0, 1, 0, 100, 0),
(31838, 52, 7626.93, 1435.78, 461.89, NULL, 0, 1, 0, 100, 0),
(31838, 53, 7641.68, 1453.63, 464.418, NULL, 0, 1, 0, 100, 0),
(31838, 54, 7660.38, 1501.85, 472.969, NULL, 0, 1, 0, 100, 0),
(31838, 55, 7668.88, 1535.63, 476.438, NULL, 0, 1, 0, 100, 0),
(31838, 56, 7676.59, 1569.65, 479.256, NULL, 0, 1, 0, 100, 0),
(31838, 57, 7685.44, 1599.73, 482.085, NULL, 0, 1, 0, 100, 0),
(31838, 58, 7698.4, 1631.93, 486.528, NULL, 0, 1, 0, 100, 0),
(31838, 59, 7713.19, 1663.23, 491.681, NULL, 0, 1, 0, 100, 0),
(31838, 60, 7743.51, 1725.39, 502.409, NULL, 0, 1, 0, 100, 0),
(31838, 61, 7760.73, 1755.16, 508.887, NULL, 0, 1, 0, 100, 0),
(31838, 62, 7777.56, 1785.01, 515.946, NULL, 0, 1, 0, 100, 0),
(31838, 63, 7787.84, 1815.11, 522.388, NULL, 0, 1, 0, 100, 0),
(31838, 64, 7788.78, 1851.14, 531.797, NULL, 0, 1, 0, 100, 0),
(31838, 65, 7785.71, 1884.7, 541.23, NULL, 0, 1, 0, 100, 0),
(31838, 66, 7783.92, 1918.17, 551.305, NULL, 0, 1, 0, 100, 0),
(31838, 67, 7782.55, 1974.89, 569.197, NULL, 0, 1, 0, 100, 0),
(31838, 68, 7779.93, 2000.37, 585.416, NULL, 0, 1, 0, 100, 0),
(31838, 69, 7887.33, 2057.64, 618.75, NULL, 0, 1, 0, 100, 0),
(32513, 1, 7740.12, 2037.47, 594.088, NULL, 0, 1, 0, 100, 0),
(32513, 2, 7742.67, 2023.95, 583.412, NULL, 0, 1, 0, 100, 0),
(32513, 3, 7740.06, 1991.28, 559.206, NULL, 0, 1, 0, 100, 0),
(32513, 4, 7728.47, 1976.46, 540.522, NULL, 0, 1, 0, 100, 0),
(32513, 5, 7710.74, 1968.24, 523.864, NULL, 0, 1, 0, 100, 0),
(32513, 6, 7684.83, 1956.37, 503.568, NULL, 0, 1, 0, 100, 0),
(32513, 7, 7633.76, 1925.8, 466.762, NULL, 0, 1, 0, 100, 0),
(32513, 8, 7608.49, 1909.46, 448.915, NULL, 0, 1, 0, 100, 0),
(32513, 9, 7583.64, 1878.65, 428.868, NULL, 0, 1, 0, 100, 0),
(32513, 10, 7594.58, 1848.98, 417.143, NULL, 0, 1, 0, 100, 0),
(32513, 11, 7623.07, 1838.43, 407.831, NULL, 0, 1, 0, 100, 0),
(32513, 12, 7660.62, 1844.98, 397.19, NULL, 0, 1, 0, 100, 0),
(32513, 13, 7678.44, 1849.78, 394.788, NULL, 0, 1, 0, 100, 0),
(32513, 14, 7709.07, 1857.01, 393.746, NULL, 0, 1, 0, 100, 0),
(32513, 15, 7736.76, 1861.04, 395.752, NULL, 0, 1, 0, 100, 0),
(32513, 16, 7787.22, 1866.39, 403.213, NULL, 0, 1, 0, 100, 0),
(32513, 17, 7837.2, 1851.71, 409.706, NULL, 0, 1, 0, 100, 0),
(32513, 18, 7852.85, 1828.93, 411.219, NULL, 0, 1, 0, 100, 0),
(32513, 19, 7853.23, 1800.17, 412.38, NULL, 0, 1, 0, 100, 0),
(32513, 20, 7829.07, 1770.52, 406.956, NULL, 0, 1, 0, 100, 0),
(32513, 21, 7811.85, 1768.51, 404.165, NULL, 0, 1, 0, 100, 0),
(32513, 22, 7799.06, 1768.1, 403.979, NULL, 0, 1, 0, 100, 0),
(32513, 23, 7766.45, 1769.32, 405.503, NULL, 0, 1, 0, 100, 0),
(32513, 24, 7731.83, 1774.18, 407.213, NULL, 0, 1, 0, 100, 0),
(32513, 25, 7672.1, 1781.93, 409.652, NULL, 0, 1, 0, 100, 0),
(32513, 26, 7636.9, 1764.66, 408.927, NULL, 0, 1, 0, 100, 0),
(32513, 27, 7622.94, 1733.91, 407.852, NULL, 0, 1, 0, 100, 0),
(32513, 28, 7637.13, 1701.48, 401.798, NULL, 0, 1, 0, 100, 0),
(32513, 29, 7656.35, 1687.47, 392.133, NULL, 0, 1, 0, 100, 0),
(32513, 30, 7683.72, 1664.33, 389.155, NULL, 0, 1, 0, 100, 0),
(32513, 31, 7704.89, 1644.36, 391.315, NULL, 0, 1, 0, 100, 0),
(32513, 32, 7723.43, 1616.93, 396.226, NULL, 0, 1, 0, 100, 0),
(32513, 33, 7725.81, 1591.86, 400.687, NULL, 0, 1, 0, 100, 0),
(32513, 34, 7715.29, 1556.66, 405.374, NULL, 0, 1, 0, 100, 0),
(32513, 35, 7700.13, 1537.58, 406.834, NULL, 0, 1, 0, 100, 0),
(32513, 36, 7669.18, 1514.83, 407.87, NULL, 0, 1, 0, 100, 0),
(32513, 37, 7645.32, 1502.62, 408.244, NULL, 0, 1, 0, 100, 0),
(32513, 38, 7597.58, 1487.31, 407.425, NULL, 0, 1, 0, 100, 0),
(32513, 39, 7563.26, 1480.56, 406.112, NULL, 0, 1, 0, 100, 0),
(32513, 40, 7530.64, 1468.65, 404.426, NULL, 0, 1, 0, 100, 0),
(32513, 41, 7509.13, 1449.03, 402.95, NULL, 0, 1, 0, 100, 0),
(32513, 42, 7486.21, 1414.11, 401.32, NULL, 0, 1, 0, 100, 0),
(32513, 43, 7477.96, 1391.06, 401.176, NULL, 0, 1, 0, 100, 0),
(32513, 44, 7468.21, 1357.44, 401.054, NULL, 0, 1, 0, 100, 0),
(32513, 45, 7454.79, 1315.26, 400.386, NULL, 0, 1, 0, 100, 0),
(32513, 46, 7441.42, 1292.08, 399.426, NULL, 0, 1, 0, 100, 0),
(32513, 47, 7413.4, 1266.08, 397.33, NULL, 0, 1, 0, 100, 0),
(32513, 48, 7384.47, 1254.93, 393.811, NULL, 0, 1, 0, 100, 0),
(32513, 49, 7352.79, 1259.18, 387.868, NULL, 0, 1, 0, 100, 0),
(32513, 50, 7330.17, 1269.94, 382.371, NULL, 0, 1, 0, 100, 0),
(32513, 51, 7313.91, 1280.48, 377.967, NULL, 0, 1, 0, 100, 0),
(32513, 52, 7287.94, 1302.62, 370.212, NULL, 0, 1, 0, 100, 0),
(32513, 53, 7247.12, 1334.65, 357.074, NULL, 0, 1, 0, 100, 0),
(32513, 54, 7222.75, 1346.71, 350.44, NULL, 0, 1, 0, 100, 0),
(32513, 55, 7191.05, 1359.21, 342.487, NULL, 0, 1, 0, 100, 0),
(32513, 56, 7146.12, 1365.7, 334.615, NULL, 0, 1, 0, 100, 0),
(32513, 57, 7118.05, 1354.57, 333.155, NULL, 0, 1, 0, 100, 0),
(32513, 58, 7095.1, 1336.85, 333.92, NULL, 0, 1, 0, 100, 0),
(32513, 59, 7082.05, 1313.63, 335.456, NULL, 0, 1, 0, 100, 0),
(32513, 60, 7081.52, 1280.37, 338.251, NULL, 0, 1, 0, 100, 0),
(32513, 61, 7098.09, 1251.42, 340.588, NULL, 0, 1, 0, 100, 0),
(32513, 62, 7115.06, 1235.56, 342.192, NULL, 0, 1, 0, 100, 0),
(32513, 63, 7140.75, 1236.72, 344.987, NULL, 0, 1, 0, 100, 0),
(32513, 64, 7147.52, 1246.17, 345.62, NULL, 0, 1, 0, 100, 0),
(32513, 65, 7161.72, 1280.15, 359.42, NULL, 0, 1, 0, 100, 0),
(32513, 66, 7182.57, 1286.26, 358.761, NULL, 0, 1, 0, 100, 0),
(32513, 67, 7190.92, 1275.2, 359.311, NULL, 0, 1, 0, 100, 0),
(32513, 68, 7202, 1246.16, 364.335, NULL, 0, 1, 0, 100, 0),
(32513, 69, 7228.05, 1205.15, 374.81, NULL, 0, 1, 0, 100, 0),
(32513, 70, 7257.44, 1201, 379.775, NULL, 0, 1, 0, 100, 0),
(32513, 71, 7283.25, 1207.12, 383.432, NULL, 0, 1, 0, 100, 0),
(32513, 72, 7313.53, 1231.6, 386.708, NULL, 0, 1, 0, 100, 0),
(32513, 73, 7320.05, 1252.78, 386.454, NULL, 0, 1, 0, 100, 0),
(32513, 74, 7325.5, 1287.34, 385.663, NULL, 0, 1, 0, 100, 0),
(32513, 75, 7336.36, 1325.32, 386.77, NULL, 0, 1, 0, 100, 0),
(32513, 76, 7358.37, 1348.92, 389.222, NULL, 0, 1, 0, 100, 0),
(32513, 77, 7377.21, 1357.82, 390.506, NULL, 0, 1, 0, 100, 0),
(32513, 78, 7411, 1366.82, 391.944, NULL, 0, 1, 0, 100, 0),
(32513, 79, 7478.71, 1383.7, 396.844, NULL, 0, 1, 0, 100, 0),
(32513, 80, 7508.38, 1396.75, 399.75, NULL, 0, 1, 0, 100, 0),
(32513, 81, 7549.64, 1435.9, 402.703, NULL, 0, 1, 0, 100, 0),
(32513, 82, 7579.53, 1488.62, 405.454, NULL, 0, 1, 0, 100, 0),
(32513, 83, 7594.04, 1530.21, 405.995, NULL, 0, 1, 0, 100, 0),
(32513, 84, 7597.78, 1580.15, 406.863, NULL, 0, 1, 0, 100, 0),
(32513, 85, 7599.84, 1629.51, 398.177, NULL, 0, 1, 0, 100, 0),
(32513, 86, 7600.09, 1641.16, 397.327, NULL, 0, 1, 0, 100, 0),
(32513, 87, 7601.76, 1706.16, 392.187, NULL, 0, 1, 0, 100, 0),
(32513, 88, 7609.87, 1734.02, 391.214, NULL, 0, 1, 0, 100, 0),
(32513, 89, 7629.48, 1766.95, 392.821, NULL, 0, 1, 0, 100, 0),
(32513, 90, 7654.89, 1787.01, 394.78, NULL, 0, 1, 0, 100, 0),
(32513, 91, 7687.36, 1798.35, 400.772, NULL, 0, 1, 0, 100, 0),
(32513, 92, 7723.2, 1803.61, 409.558, NULL, 0, 1, 0, 100, 0),
(32513, 93, 7739.02, 1803.96, 413.524, NULL, 0, 1, 0, 100, 0),
(32513, 94, 7772.81, 1801.73, 422.254, NULL, 0, 1, 0, 100, 0),
(32513, 95, 7806.51, 1798.3, 431.083, NULL, 0, 1, 0, 100, 0),
(32513, 96, 7839.75, 1795.2, 441.564, NULL, 0, 1, 0, 100, 0),
(32513, 97, 7880.53, 1792.37, 458.585, NULL, 0, 1, 0, 100, 0),
(32513, 98, 7915.31, 1795.76, 477.234, NULL, 0, 1, 0, 100, 0),
(32513, 99, 7948.23, 1808.57, 499.45, NULL, 0, 1, 0, 100, 0),
(32513, 100, 7966.47, 1831.04, 518.671, NULL, 0, 1, 0, 100, 0),
(32513, 101, 7971.64, 1849.81, 531.481, NULL, 0, 1, 0, 100, 0),
(32513, 102, 7972.72, 1865.6, 541.284, NULL, 0, 1, 0, 100, 0),
(32513, 103, 7960.29, 1916.23, 549.119, NULL, 0, 1, 0, 100, 0),
(32513, 104, 7938.55, 1934.97, 553.812, NULL, 0, 1, 0, 100, 0),
(32513, 105, 7889.36, 1953.47, 563.336, NULL, 0, 1, 0, 100, 0),
(32513, 106, 7855.36, 1959.24, 569.281, NULL, 0, 1, 0, 100, 0),
(32513, 107, 7821.29, 1965.55, 574.228, NULL, 0, 1, 0, 100, 0),
(32513, 108, 7812.15, 1967.28, 575.42, NULL, 0, 1, 0, 100, 0),
(32513, 109, 7774.67, 1986.76, 580.059, NULL, 0, 1, 0, 100, 0),
(32513, 110, 7887.33, 2057.64, 618.75, NULL, 0, 1, 0, 100, 0);

COMMIT;

-- Verification: expect 31838=69 and 32513=110, with 8 accessory seats each.
SELECT id, COUNT(*) AS point_count FROM waypoint_data WHERE id IN (31838, 32513) GROUP BY id;
SELECT entry, COUNT(*) AS seat_count FROM vehicle_template_accessory WHERE entry IN (31838, 32513) GROUP BY entry;
