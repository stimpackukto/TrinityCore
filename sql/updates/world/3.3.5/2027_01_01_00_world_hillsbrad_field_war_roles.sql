-- Hillsbrad field war, additional roles. Existing IDs owned by other scripts are left alone.
UPDATE creature_template SET name = CASE entry WHEN 917610 THEN '얼라이언스 전사' ELSE '호드 전사' END
WHERE ScriptName = 'npc_hillsbrad_field_war' AND
    ((entry = 917610 AND name = '얼라이언스 보병') OR (entry = 917611 AND name = '호드 보병'));

INSERT INTO creature_template
(`entry`, `modelid1`, `name`, `subname`, `minlevel`, `maxlevel`, `exp`, `faction`,
 `scale`, `BaseAttackTime`, `RangeAttackTime`, `unit_class`, `type`, `HealthModifier`,
 `DamageModifier`, `RegenHealth`, `flags_extra`, `ScriptName`, `VerifiedBuild`)
SELECT fw.id, src.modelid1, fw.title, src.subname, 80, 80, 2, src.faction,
       1.0, 2000, 2000, fw.unitClass, 7, fw.hpMod, 1, 0, 64, src.ScriptName, 0
FROM (
    SELECT 917614 AS id, 917610 AS sourceId, '얼라이언스 도적' AS title, 1 AS unitClass, 0.90 AS hpMod
    UNION ALL SELECT 917615, 917611, '호드 도적', 1, 0.90
    UNION ALL SELECT 917616, 917610, '얼라이언스 사냥꾼', 1, 0.90
    UNION ALL SELECT 917617, 917611, '호드 사냥꾼', 1, 0.90
    UNION ALL SELECT 917618, 917610, '얼라이언스 마법사', 8, 0.85
    UNION ALL SELECT 917619, 917611, '호드 마법사', 8, 0.85
    UNION ALL SELECT 917620, 917610, '얼라이언스 사제', 8, 0.85
    UNION ALL SELECT 917621, 917611, '호드 사제', 8, 0.85
) fw
JOIN creature_template src ON src.entry = fw.sourceId AND src.modelid1 > 0
    AND src.ScriptName = 'npc_hillsbrad_field_war'
LEFT JOIN creature_template existing ON existing.entry = fw.id
WHERE existing.entry IS NULL;
