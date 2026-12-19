-- Quest 9165 caravan only: allow five mules to follow Didier and assist in combat.
-- TrinityCore flags: 0x200=follow leader, 0x1=members assist leader, 0x2=leader assists members.
UPDATE creature_formations
SET groupAI = 515
WHERE leaderGUID IN (
    SELECT guid FROM creature WHERE id = 16226 AND map = 0
      AND position_x BETWEEN 2304 AND 2307
      AND position_y BETWEEN -5288 AND -5284
)
AND memberGUID IN (
    SELECT guid FROM creature WHERE id IN (16226,16232) AND map = 0
);
