-- Restore missing combat behavior for the Horde bomber quest's airborne enemies.
-- Use existing local entries and the existing Frostbrood Sentry spell.
-- Preserve phase masks, factions, movement paths, vehicle flags and existing SmartAI.
START TRANSACTION;

UPDATE creature_template
SET AIName = 'SmartAI'
WHERE entry IN (32188, 32769, 31721, 32767)
  AND ScriptName = ''
  AND AIName IN ('', 'SmartAI');

INSERT IGNORE INTO smart_scripts
(entryorguid, source_type, id, link, event_type, event_param1, event_param2,
 event_param3, event_param4, action_type, action_param1, action_param2,
 target_type, target_param1, target_param2, comment)
VALUES
(32188,0,100,0,1,5000,10000,3000,6000,49,0,0,19,31838,80,'Bomber encounter - Seek Horde bomber 31838'),
(32188,0,101,0,1,5000,10000,3000,6000,49,0,0,19,32513,80,'Bomber encounter - Seek Horde bomber 32513'),
(32188,0,102,0,9,0,50,1500,1500,11,60239,0,2,0,0,'Gargoyle Ambusher - Cast strike against victim'),
(32769,0,100,0,1,5000,10000,3000,6000,49,0,0,19,31838,80,'Bomber encounter - Seek Horde bomber 31838'),
(32769,0,101,0,1,5000,10000,3000,6000,49,0,0,19,32513,80,'Bomber encounter - Seek Horde bomber 32513'),
(32769,0,102,0,9,0,50,1500,1500,11,60239,0,2,0,0,'Gargoyle Ambusher - Cast strike against victim'),
(31721,0,100,0,1,5000,10000,3000,6000,49,0,0,19,31838,80,'Bomber encounter - Seek Horde bomber 31838'),
(31721,0,101,0,1,5000,10000,3000,6000,49,0,0,19,32513,80,'Bomber encounter - Seek Horde bomber 32513'),
(31721,0,102,0,0,0,2000,6000,8000,11,46406,0,2,0,0,'Frostbrood Sentry - Cast Bitter Blast against victim'),
(32767,0,100,0,1,5000,10000,3000,6000,49,0,0,19,31838,80,'Bomber encounter - Seek Horde bomber 31838'),
(32767,0,101,0,1,5000,10000,3000,6000,49,0,0,19,32513,80,'Bomber encounter - Seek Horde bomber 32513');

COMMIT;
