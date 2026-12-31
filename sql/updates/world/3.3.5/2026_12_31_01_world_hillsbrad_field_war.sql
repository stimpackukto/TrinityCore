-- Temporary event units only. Reuse guard displays, never overwrite other custom entries.
INSERT INTO `creature_template`
(`entry`, `modelid1`, `name`, `subname`, `minlevel`, `maxlevel`, `exp`, `faction`,
 `scale`, `BaseAttackTime`, `RangeAttackTime`, `unit_class`, `type`, `HealthModifier`,
 `DamageModifier`, `RegenHealth`, `flags_extra`, `ScriptName`, `VerifiedBuild`)
SELECT fw.id, src.modelid1, fw.title, '힐스브래드 진영전', 80, 80, 2, fw.factionId,
       fw.sizeMod, 2000, 2000, 1, 7, fw.hpMod, fw.dmgMod, 0, 64, 'npc_hillsbrad_field_war', 0
FROM (
    SELECT 917610 AS id, 68 AS sourceId, '얼라이언스 보병' AS title, 1732 AS factionId, 1.0 AS sizeMod, 1 AS hpMod, 1 AS dmgMod
    UNION ALL SELECT 917611, 3296, '호드 보병', 1735, 1.0, 1, 1
    UNION ALL SELECT 917612, 68, '얼라이언스 야전 사령관', 1732, 1.35, 50, 3
    UNION ALL SELECT 917613, 3296, '호드 야전 사령관', 1735, 1.35, 50, 3
) fw
JOIN creature_template src ON src.entry = fw.sourceId AND src.modelid1 > 0
LEFT JOIN creature_template existing ON existing.entry = fw.id
WHERE existing.entry IS NULL;
