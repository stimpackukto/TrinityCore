-- Quest 13043 only: do not knock back Nergeld or its driver with Roar (56748).
DELETE FROM spell_script_names WHERE spell_id = 56748 AND ScriptName = 'spell_icecrown_nergeld_roar';
INSERT INTO spell_script_names (spell_id, ScriptName) VALUES (56748, 'spell_icecrown_nergeld_roar');
