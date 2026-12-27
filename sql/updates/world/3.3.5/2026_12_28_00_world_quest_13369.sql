-- Quest 13369, Stormwind Keep. Reuse the tagged test spawn, including guid 300117.
-- Assign a low explicit id even when AUTO_INCREMENT is above the core limit.
START TRANSACTION;
INSERT INTO creature
    (guid, id, map, zoneId, areaId, spawnMask, phaseMask, position_x, position_y, position_z, orientation, StringId)
SELECT COALESCE(MAX(guid), 0) + 1, 32346, 0, 1519, 1519, 1, 1, -8443.36, 332.2, 122.579, 2.23167, 'quest_13369_jaina'
FROM creature
HAVING COALESCE(MAX(guid), 0) < 16000000 AND COUNT(CASE WHEN id = 32346 THEN 1 END) = 0;

UPDATE creature_template
SET ScriptName = 'npc_jaina_stormwind_13369', npcflag = npcflag | 1
WHERE entry = 32346 AND AIName = '' AND COALESCE(ScriptName, '') IN ('', 'npc_jaina_stormwind_13369')
  AND EXISTS (SELECT 1 FROM creature WHERE id = 32346 AND map = 0 AND StringId = 'quest_13369_jaina');
COMMIT;
