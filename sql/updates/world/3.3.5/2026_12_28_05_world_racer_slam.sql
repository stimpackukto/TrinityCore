-- Both Crashin' Thrashin' Racer variants use Racer Rocket Slam.
DELETE FROM `spell_script_names` WHERE `spell_id` = 49297 AND `ScriptName` = 'spell_winter_veil_racer_slam';
INSERT INTO `spell_script_names` (`spell_id`, `ScriptName`) VALUES (49297, 'spell_winter_veil_racer_slam');
