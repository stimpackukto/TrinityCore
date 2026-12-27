-- The Killing Time: Broll is summoned at the Alliance staging point.
-- Keep the existing quest requirements and reward logic.
UPDATE creature_template SET npcflag = npcflag | 2 WHERE entry = 32376 AND (npcflag & 2) = 0;
INSERT INTO creature_questender (id, quest)
SELECT 32376, 13371 WHERE NOT EXISTS (SELECT 1 FROM creature_questender WHERE id = 32376 AND quest = 13371);
INSERT INTO creature_queststarter (id, quest)
SELECT 32376, 13377 WHERE NOT EXISTS (SELECT 1 FROM creature_queststarter WHERE id = 32376 AND quest = 13377);
