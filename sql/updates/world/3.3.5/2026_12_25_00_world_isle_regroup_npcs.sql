-- Persistent Isle services only; creatures are spawned dynamically by the battleground.
-- Model IDs are inherited from the existing Isle faction infantry templates.
-- Standard item_template purchase prices, no custom RP or extended costs.
SET NAMES utf8mb4;
INSERT IGNORE INTO `creature_template`
    (`entry`,`modelid1`,`modelid2`,`modelid3`,`modelid4`,`name`,`subname`,`minlevel`,`maxlevel`,`exp`,`faction`,`npcflag`,`BaseAttackTime`,`RangeAttackTime`,`unit_class`,`unit_flags`,`type`,`ScriptName`)
SELECT 9246280 + teams.team_id * 8 + roles.role_id, guard.modelid1, guard.modelid2, guard.modelid3, guard.modelid4,
       roles.role_name, '정복의 섬 재정비 구역', 80, 80, 2, teams.faction_id, roles.npc_flags, 2000, 2000, 1, 2, 7, roles.script_name
FROM (SELECT 0 AS team_id, 1732 AS faction_id, 34919 AS guard_id UNION ALL SELECT 1, 1735, 34918) teams
JOIN `creature_template` guard ON guard.entry = teams.guard_id
CROSS JOIN (
    SELECT 0 AS role_id, '군수품 상인' AS role_name, 128 AS npc_flags, '' AS script_name
    UNION ALL
    SELECT 1 AS role_id, '장비 수리병' AS role_name, 4224 AS npc_flags, '' AS script_name
    UNION ALL
    SELECT 2 AS role_id, '병참 장교' AS role_name, 128 AS npc_flags, '' AS script_name
    UNION ALL
    SELECT 3 AS role_id, '공병 장교' AS role_name, 4224 AS npc_flags, '' AS script_name
    UNION ALL
    SELECT 4 AS role_id, '군의관' AS role_name, 1 AS npc_flags, 'npc_ioc_regroup_service' AS script_name
    UNION ALL
    SELECT 5 AS role_id, '보급 장교' AS role_name, 128 AS npc_flags, '' AS script_name
    UNION ALL
    SELECT 6 AS role_id, '은행원' AS role_name, 131072 AS npc_flags, '' AS script_name
    UNION ALL
    SELECT 7 AS role_id, '작전 장교' AS role_name, 1 AS npc_flags, 'npc_ioc_regroup_service' AS script_name
) roles;

INSERT IGNORE INTO `npc_vendor` (`entry`,`slot`,`item`,`maxcount`,`incrtime`,`ExtendedCost`)
SELECT npc.entry, stock.slot_id, item.entry, 0, 0, 0
FROM (SELECT 0 AS team_id UNION ALL SELECT 1) teams
CROSS JOIN (
    SELECT 0 AS role_id, 0 AS slot_id, 33449 AS item_id
    UNION ALL
    SELECT 0 AS role_id, 1 AS slot_id, 33444 AS item_id
    UNION ALL
    SELECT 0 AS role_id, 2 AS slot_id, 33447 AS item_id
    UNION ALL
    SELECT 0 AS role_id, 3 AS slot_id, 33448 AS item_id
    UNION ALL
    SELECT 1 AS role_id, 0 AS slot_id, 5956 AS item_id
    UNION ALL
    SELECT 2 AS role_id, 0 AS slot_id, 41164 AS item_id
    UNION ALL
    SELECT 2 AS role_id, 1 AS slot_id, 41165 AS item_id
    UNION ALL
    SELECT 2 AS role_id, 2 AS slot_id, 17020 AS item_id
    UNION ALL
    SELECT 2 AS role_id, 3 AS slot_id, 17031 AS item_id
    UNION ALL
    SELECT 2 AS role_id, 4 AS slot_id, 17032 AS item_id
    UNION ALL
    SELECT 2 AS role_id, 5 AS slot_id, 17033 AS item_id
    UNION ALL
    SELECT 2 AS role_id, 6 AS slot_id, 21177 AS item_id
    UNION ALL
    SELECT 2 AS role_id, 7 AS slot_id, 44605 AS item_id
    UNION ALL
    SELECT 2 AS role_id, 8 AS slot_id, 44615 AS item_id
    UNION ALL
    SELECT 2 AS role_id, 9 AS slot_id, 37201 AS item_id
    UNION ALL
    SELECT 3 AS role_id, 0 AS slot_id, 2901 AS item_id
    UNION ALL
    SELECT 3 AS role_id, 1 AS slot_id, 5956 AS item_id
    UNION ALL
    SELECT 3 AS role_id, 2 AS slot_id, 6219 AS item_id
    UNION ALL
    SELECT 5 AS role_id, 0 AS slot_id, 34722 AS item_id
    UNION ALL
    SELECT 5 AS role_id, 1 AS slot_id, 33447 AS item_id
    UNION ALL
    SELECT 5 AS role_id, 2 AS slot_id, 33448 AS item_id
) stock
JOIN `creature_template` npc ON npc.entry = 9246280 + teams.team_id * 8 + stock.role_id
JOIN `item_template` item ON item.entry = stock.item_id AND item.BuyPrice > 0;
