-- STIMPACK Scourge Invasion: move ONE Blasted Lands invasion site to accessible ground.
-- Requested location (GM .gps, 2026-12-15):
-- map=0, zone=4, X=-11413.809570, Y=-2795.526367, Z=1.465700, O=0.224080
--
-- Run manually against the WORLD database while worldserver is STOPPED.
-- Back up custom_scourge_invasion_site and creature before applying.
-- The nearest site in zone 4 is selected; other sites and zones are untouched.
-- All static creature spawns belonging to the same site are translated together,
-- preserving their original relative offsets. Orientations of other creatures
-- are preserved, while the central shard (spawn_role=0) uses the new facing.
-- On next worldserver startup, CorrectStaticSpawnHeights() adjusts spawn Z to
-- actual terrain and saves the corrected heights. Temporary site visuals are
-- summoned by the shard and require no separate gameobject update.

SET @scourge_target_map := 0;
SET @scourge_target_zone := 4;
SET @scourge_target_x := -11413.809570;
SET @scourge_target_y := -2795.526367;
SET @scourge_target_z := 1.465700;
SET @scourge_target_o := 0.224080;

-- Choose only the existing site nearest to the GM-tested ground position.
SET @scourge_site_id := (
    SELECT `site_id`
    FROM `custom_scourge_invasion_site`
    WHERE `map_id` = @scourge_target_map
      AND `zone_id` = @scourge_target_zone
    ORDER BY
        POWER(`position_x` - @scourge_target_x, 2)
      + POWER(`position_y` - @scourge_target_y, 2),
        `site_id`
    LIMIT 1
);

SET @scourge_old_x := (
    SELECT `position_x` FROM `custom_scourge_invasion_site`
    WHERE `site_id` = @scourge_site_id
      AND `zone_id` = @scourge_target_zone
      AND `map_id` = @scourge_target_map
);
SET @scourge_old_y := (
    SELECT `position_y` FROM `custom_scourge_invasion_site`
    WHERE `site_id` = @scourge_site_id
      AND `zone_id` = @scourge_target_zone
      AND `map_id` = @scourge_target_map
);
SET @scourge_old_z := (
    SELECT `position_z` FROM `custom_scourge_invasion_site`
    WHERE `site_id` = @scourge_site_id
      AND `zone_id` = @scourge_target_zone
      AND `map_id` = @scourge_target_map
);

SET @scourge_delta_x := @scourge_target_x - @scourge_old_x;
SET @scourge_delta_y := @scourge_target_y - @scourge_old_y;
SET @scourge_delta_z := @scourge_target_z - @scourge_old_z;

-- Output selected site and relocation delta for verification/logging.
SELECT @scourge_site_id AS `site_id_to_move`,
       @scourge_old_x AS `old_x`, @scourge_old_y AS `old_y`,
       @scourge_old_z AS `old_z`,
       @scourge_target_x AS `new_x`, @scourge_target_y AS `new_y`,
       @scourge_target_z AS `new_z`;

START TRANSACTION;

-- Creature locations must be updated BEFORE changing the site's anchor point.
UPDATE `creature` AS `c`
INNER JOIN `custom_scourge_invasion_spawn` AS `sp`
    ON `sp`.`guid` = `c`.`guid`
INNER JOIN `custom_scourge_invasion_site` AS `site`
    ON `site`.`site_id` = `sp`.`site_id`
SET `c`.`position_x` = `c`.`position_x` + @scourge_delta_x,
    `c`.`position_y` = `c`.`position_y` + @scourge_delta_y,
    `c`.`position_z` = `c`.`position_z` + @scourge_delta_z,
    `c`.`orientation` = CASE
        WHEN `sp`.`spawn_role` = 0 THEN @scourge_target_o
        ELSE `c`.`orientation`
    END
WHERE `site`.`site_id` = @scourge_site_id
  AND `site`.`zone_id` = @scourge_target_zone
  AND `site`.`map_id` = @scourge_target_map
  AND `c`.`map` = @scourge_target_map;

UPDATE `custom_scourge_invasion_site`
SET `position_x` = @scourge_target_x,
    `position_y` = @scourge_target_y,
    `position_z` = @scourge_target_z,
    `orientation` = @scourge_target_o
WHERE `site_id` = @scourge_site_id
  AND `zone_id` = @scourge_target_zone
  AND `map_id` = @scourge_target_map;

COMMIT;

-- Only the selected site should now have the requested anchor coordinates.
SELECT `site_id`, `map_id`, `zone_id`,
       `position_x`, `position_y`, `position_z`, `orientation`
FROM `custom_scourge_invasion_site`
WHERE `site_id` = @scourge_site_id
  AND `zone_id` = @scourge_target_zone
  AND `map_id` = @scourge_target_map;
