-- Enable projectile collision for the four airborne bomber-quest targets.
-- CREATURE_TYPE_FLAG_COLLIDE_WITH_MISSILES (0x00080000).
-- Preserve every other creature template flag and damage setting.
START TRANSACTION;

UPDATE `creature_template`
SET `type_flags` = `type_flags` | 524288
WHERE `entry` IN (31721, 32188, 32767, 32769);

COMMIT;
