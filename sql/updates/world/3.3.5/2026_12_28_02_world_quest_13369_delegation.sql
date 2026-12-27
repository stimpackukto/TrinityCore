-- Quest 13369. Use the existing meeting positions, isolated from phase 64.
-- Reserve three explicit IDs from the live maximum. Never trust AUTO_INCREMENT.
START TRANSACTION;
INSERT INTO creature
    (guid, id, map, zoneId, areaId, spawnMask, phaseMask, position_x, position_y, position_z,
     orientation, npcflag, ScriptName, StringId)
SELECT ids.base_guid + actor.slot, actor.entry, 1, 1637, 1637, 1, 128, actor.x, actor.y, actor.z,
       actor.facing, actor.flags, 'npc_fate_delegation_13369', actor.tag
FROM (SELECT COALESCE(MAX(guid), 0) AS base_guid FROM creature) ids
CROSS JOIN (
    SELECT 1 AS slot, 32363 AS entry, 1921.152 AS x, -4139.344 AS y, 40.583 AS z, 4.733 AS facing, 2 AS flags, 'quest_13369_thrall' AS tag
    UNION ALL SELECT 2, 32365, 1918.732, -4139.620, 40.608, 4.803, 0, 'quest_13369_sylvanas'
    UNION ALL SELECT 3, 31418, 1921.720, -4143.051, 40.623, 1.658, 0, 'quest_13369_jaina_org'
) actor
JOIN creature_template ct ON ct.entry = actor.entry
LEFT JOIN creature existing ON existing.id = actor.entry AND existing.map = 1
    AND existing.phaseMask = 128 AND existing.position_x BETWEEN 1910 AND 1932
    AND existing.position_y BETWEEN -4155 AND -4128
WHERE ids.base_guid <= 15999997 AND existing.guid IS NULL;

UPDATE creature_template SET npcflag = npcflag | 2 WHERE entry = 32363 AND (npcflag & 2) = 0;

-- Keep quest eligibility, completion and rewards under the normal quest system.
INSERT INTO creature_questender (id, quest)
SELECT 32363, 13369 WHERE NOT EXISTS (SELECT 1 FROM creature_questender WHERE id = 32363 AND quest = 13369);
INSERT INTO creature_queststarter (id, quest)
SELECT 32363, 13370 WHERE NOT EXISTS (SELECT 1 FROM creature_queststarter WHERE id = 32363 AND quest = 13370);
INSERT INTO creature_questender (id, quest)
SELECT 29611, 13370 WHERE NOT EXISTS (SELECT 1 FROM creature_questender WHERE id = 29611 AND quest = 13370);
COMMIT;
