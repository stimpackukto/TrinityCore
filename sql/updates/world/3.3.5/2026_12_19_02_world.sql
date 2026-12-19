-- Quest 13043: The Sum Is Greater than the Parts.
-- Switch only Nergeld (30403) from SmartAI to its dedicated C++ encounter AI.
-- Keep its vehicle, spellclick, summon groups, quest and historical SmartAI data intact.
UPDATE creature_template
SET AIName = '', ScriptName = 'npc_nergeld'
WHERE entry = 30403;
