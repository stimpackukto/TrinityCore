-- Filter only casts made by registered Hillsbrad field war NPCs.
-- Preserve all other spell_script_names bindings, including class scripts.
DELETE FROM `spell_script_names` WHERE `ScriptName` = 'spell_hillsbrad_field_area';
INSERT INTO `spell_script_names` (`spell_id`, `ScriptName`) VALUES
(1680, 'spell_hillsbrad_field_area'),
(44949, 'spell_hillsbrad_field_area'),
(49048, 'spell_hillsbrad_field_area'),
(42917, 'spell_hillsbrad_field_area'),
(42938, 'spell_hillsbrad_field_area'),
(48072, 'spell_hillsbrad_field_area'),
(10890, 'spell_hillsbrad_field_area'),
(47436, 'spell_hillsbrad_field_area'),
(47502, 'spell_hillsbrad_field_area'),
(46968, 'spell_hillsbrad_field_area'),
(47520, 'spell_hillsbrad_field_area'),
(5246, 'spell_hillsbrad_field_area');
