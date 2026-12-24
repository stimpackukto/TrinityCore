-- Cold Hearted (12856): controllable flight for Freed Proto-Drake (29709).
-- Captive Proto-Drake (29708) and other vehicles are unchanged.
START TRANSACTION;
UPDATE `creature_template_movement`
SET `Flight` = 2
WHERE `CreatureId` = 29709;

UPDATE `creature_template`
SET `speed_run` = 2.0
WHERE `entry` = 29709;
COMMIT;
