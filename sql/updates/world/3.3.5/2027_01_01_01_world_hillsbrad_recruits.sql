-- Client name cache is keyed by entry. Match Formation[] in custom_hillsbrad_field_war.cpp.
-- Each slot has two names (male then female). Copy the original role's combat data.
INSERT INTO creature_template
(`entry`, `modelid1`, `name`, `subname`, `minlevel`, `maxlevel`, `exp`, `faction`,
 `scale`, `BaseAttackTime`, `RangeAttackTime`, `unit_class`, `type`, `HealthModifier`,
 `DamageModifier`, `RegenHealth`, `flags_extra`, `ScriptName`, `VerifiedBuild`)
SELECT recruit.id, src.modelid1, recruit.title,
       CASE WHEN recruit.id < 917724 THEN '사우스쇼어 수비대' ELSE '타렌 밀농장 수비대' END,
       src.minlevel, src.maxlevel, src.exp, src.faction, src.scale, src.BaseAttackTime,
       src.RangeAttackTime, src.unit_class, src.type, src.HealthModifier, src.DamageModifier,
       src.RegenHealth, src.flags_extra, src.ScriptName, 0
FROM (
    SELECT 917700 AS id, 917610 AS sourceId, '에드릭' AS title
    UNION ALL SELECT 917701, 917610, '아델린'
    UNION ALL SELECT 917702, 917610, '브란나르'
    UNION ALL SELECT 917703, 917610, '헬가'
    UNION ALL SELECT 917704, 917610, '카엘렌'
    UNION ALL SELECT 917705, 917610, '레아스'
    UNION ALL SELECT 917706, 917610, '토빈'
    UNION ALL SELECT 917707, 917610, '미렌'
    UNION ALL SELECT 917708, 917614, '엘리온'
    UNION ALL SELECT 917709, 917614, '세라'
    UNION ALL SELECT 917710, 917616, '케일'
    UNION ALL SELECT 917711, 917616, '라이라'
    UNION ALL SELECT 917712, 917616, '로넌'
    UNION ALL SELECT 917713, 917616, '이솔데'
    UNION ALL SELECT 917714, 917614, '레빈'
    UNION ALL SELECT 917715, 917614, '니아'
    UNION ALL SELECT 917716, 917618, '테오렌'
    UNION ALL SELECT 917717, 917618, '엘리시아'
    UNION ALL SELECT 917718, 917620, '루시안'
    UNION ALL SELECT 917719, 917620, '마리엘'
    UNION ALL SELECT 917720, 917620, '세드릭'
    UNION ALL SELECT 917721, 917620, '아리아'
    UNION ALL SELECT 917722, 917618, '오린'
    UNION ALL SELECT 917723, 917618, '실비아'
    UNION ALL SELECT 917724, 917611, '그로카르'
    UNION ALL SELECT 917725, 917611, '드라카나'
    UNION ALL SELECT 917726, 917611, '모르칸'
    UNION ALL SELECT 917727, 917611, '아샤'
    UNION ALL SELECT 917728, 917611, '라고쉬'
    UNION ALL SELECT 917729, 917611, '우르가'
    UNION ALL SELECT 917730, 917611, '토르간'
    UNION ALL SELECT 917731, 917611, '자라크'
    UNION ALL SELECT 917732, 917615, '카르젠'
    UNION ALL SELECT 917733, 917615, '샤니'
    UNION ALL SELECT 917734, 917617, '로칸트'
    UNION ALL SELECT 917735, 917617, '나이라'
    UNION ALL SELECT 917736, 917617, '가르톡'
    UNION ALL SELECT 917737, 917617, '메이라'
    UNION ALL SELECT 917738, 917615, '아르덴'
    UNION ALL SELECT 917739, 917615, '벨라라'
    UNION ALL SELECT 917740, 917619, '탈레스'
    UNION ALL SELECT 917741, 917619, '실렌'
    UNION ALL SELECT 917742, 917621, '라자르'
    UNION ALL SELECT 917743, 917621, '벨라니스'
    UNION ALL SELECT 917744, 917621, '말릭'
    UNION ALL SELECT 917745, 917621, '세리아'
    UNION ALL SELECT 917746, 917619, '자르빈'
    UNION ALL SELECT 917747, 917619, '미자'
) recruit
JOIN creature_template src ON src.entry = recruit.sourceId AND src.ScriptName = 'npc_hillsbrad_field_war'
LEFT JOIN creature_template existing ON existing.entry = recruit.id
WHERE existing.entry IS NULL;
