-- Quest 13369. Copy only the portal art, never the original faction teleport.
START TRANSACTION;
INSERT INTO gameobject_template
    (entry, type, displayId, name, IconName, castBarCaption, unk1, size, AIName, ScriptName, StringId)
SELECT 913369, 10, src.displayId, '외교 사절단 차원문', 'Interact', '', '', src.size, '', '', 'quest_13369_gate'
FROM gameobject_template src
WHERE src.entry = 193948 AND src.displayId > 0
  AND NOT EXISTS (SELECT 1 FROM gameobject_template WHERE entry = 913369);

-- Return gate in the Alliance event phase only. Do not rely on AUTO_INCREMENT.
INSERT INTO gameobject
    (guid, id, map, spawnMask, phaseMask, position_x, position_y, position_z, orientation,
     rotation0, rotation1, rotation2, rotation3, spawntimesecs, animprogress, state, StringId)
SELECT COALESCE(MAX(guid), 0) + 1, 913369, 1, 1, 128, 1921.75, -4151.15, 40.624, 1.570796,
       0, 0, 0.70710678, 0.70710678, 120, 255, 1, 'quest_13369_return'
FROM gameobject
HAVING COALESCE(MAX(guid), 0) < 16000000 AND COUNT(CASE WHEN id = 913369 THEN 1 END) = 0
   AND EXISTS (SELECT 1 FROM gameobject_template WHERE entry = 913369 AND StringId = 'quest_13369_gate');

-- Enable departures only when the return spawn exists.
UPDATE gameobject_template SET ScriptName = 'go_fate_portal_13369'
WHERE entry = 913369 AND StringId = 'quest_13369_gate'
  AND EXISTS (SELECT 1 FROM gameobject WHERE id = 913369 AND map = 1 AND phaseMask = 128 AND StringId = 'quest_13369_return');
COMMIT;
