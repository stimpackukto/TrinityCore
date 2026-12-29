-- Blasted Lands, site 3. The portal anchor may already have moved without its creatures.
-- Use absolute coordinates so reapplying the update cannot accumulate offsets.
START TRANSACTION;

UPDATE `custom_scourge_invasion_site`
SET `position_x` = -11413.8, `position_y` = -2795.53, `position_z` = 1.4657
WHERE `site_id` = 3 AND `zone_id` = 4 AND `map_id` = 0;

-- Preserve the four 32-yard offsets and all facings. CorrectStaticSpawnHeights()
-- resolves each individual ground height at worldserver startup.
UPDATE `creature`
SET `position_x` = CASE `guid`
        WHEN 300077 THEN -11381.8
        WHEN 300078 THEN -11445.8
        ELSE -11413.8 END,
    `position_y` = CASE `guid`
        WHEN 300079 THEN -2763.53
        WHEN 300080 THEN -2827.53
        ELSE -2795.53 END,
    `position_z` = 1.4657
WHERE `map` = 0
  AND ((`guid` = 300076 AND `id` = 960000)
    OR (`guid` BETWEEN 300077 AND 300080 AND `id` = 960020))
  AND `guid` IN (
      SELECT `guid` FROM `custom_scourge_invasion_spawn`
      WHERE `site_id` = 3 AND `zone_id` = 4
        AND ((`guid` = 300076 AND `spawn_role` = 0)
          OR (`guid` BETWEEN 300077 AND 300080 AND `spawn_role` = 1))
  );

COMMIT;
