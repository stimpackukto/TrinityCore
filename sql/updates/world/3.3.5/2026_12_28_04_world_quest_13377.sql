-- The Battle for the Undercity (Alliance). Leave rewards and the Horde chain intact.
START TRANSACTION;
INSERT INTO creature_questender (id, quest)
SELECT 29611, 13377 WHERE NOT EXISTS (SELECT 1 FROM creature_questender WHERE id = 29611 AND quest = 13377);
-- Require the encounter event in addition to existing quest objectives.
UPDATE quest_template_addon SET SpecialFlags = SpecialFlags | 2 WHERE ID = 13377;
COMMIT;
