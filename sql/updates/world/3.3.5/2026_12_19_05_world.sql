-- Quest 10612: The Fel and the Furious.
-- Restore quest credit for Destroy Deathforged Infernal (38055) without
-- modifying other quests, spells, creatures or the generic spell system.
DELETE FROM spell_script_names
WHERE spell_id = 38055
  AND ScriptName = 'spell_shadowmoon_fel_reaver_destroy_infernals';
INSERT INTO spell_script_names (spell_id, ScriptName)
VALUES (38055, 'spell_shadowmoon_fel_reaver_destroy_infernals');
