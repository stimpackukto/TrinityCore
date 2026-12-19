-- Quest 10612: The Fel and the Furious.
-- Bind only the three Fel Reaver Control Consoles to their original
-- five-minute possession spell through a dedicated GameObject AI.
UPDATE gameobject_template
SET ScriptName = 'go_fel_reaver_control_console'
WHERE entry IN (185034, 185057, 185058);
