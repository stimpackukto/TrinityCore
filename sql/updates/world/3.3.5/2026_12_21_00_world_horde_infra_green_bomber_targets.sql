-- Complete the Horde infra-green bomber world database fixes.
-- The preceding 2026_12_20_99_world_horde_infra_green_bomber* updates
-- already install the vehicle, spells, paths and airborne enemy AI.
-- Only the known manual target/visibility changes are applied here.
START TRANSACTION;

-- Combat-phase Stitched Brutes count as Bombardment Captains.
-- Preserve unrelated existing kill credits and leave the phase-1 variant alone.
UPDATE `creature_template`
SET `KillCredit1` = 32410
WHERE `entry` = 32179
  AND `KillCredit1` = 0
  AND `KillCredit2` <> 32410;

UPDATE `creature_template`
SET `KillCredit2` = 32410
WHERE `entry` = 32179
  AND `KillCredit1` NOT IN (0, 32410)
  AND `KillCredit2` = 0;

-- Match the tested long-distance visibility for the live and destroyed machines.
INSERT INTO `creature_template_addon` (`entry`, `visibilityDistanceType`)
VALUES (32154, 3), (32155, 3)
ON DUPLICATE KEY UPDATE `visibilityDistanceType` = VALUES(`visibilityDistanceType`);

-- Eight active war machines share their phase-1 wreck spawn positions.
-- Allocate new GUIDs instead of reserving a possibly occupied GUID range.
-- Skip existing combat-phase machines at these positions (including test DB rows).
INSERT INTO `creature`
(
    `id`, `map`, `zoneId`, `areaId`, `spawnMask`, `phaseMask`,
    `position_x`, `position_y`, `position_z`,
    `orientation`, `spawntimesecs`, `MovementType`
)
SELECT
    32154, src.`map`, src.`zoneId`, src.`areaId`,
    src.`spawnMask`, 4,
    src.`position_x`, src.`position_y`, src.`position_z`,
    src.`orientation`, src.`spawntimesecs`, 0
FROM `creature` AS src
LEFT JOIN `creature` AS dst
    ON dst.`id` = 32154
    AND dst.`map` = src.`map`
    AND (dst.`phaseMask` & 4) <> 0
    AND ABS(dst.`position_x` - src.`position_x`) < 0.1
    AND ABS(dst.`position_y` - src.`position_y`) < 0.1
    AND ABS(dst.`position_z` - src.`position_z`) < 0.1
WHERE src.`id` = 32155
  AND src.`map` = 571
  AND (src.`phaseMask` & 1) <> 0
  AND src.`guid` BETWEEN 123266 AND 123273
  AND dst.`guid` IS NULL;

COMMIT;
