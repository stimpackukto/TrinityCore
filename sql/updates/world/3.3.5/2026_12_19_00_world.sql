-- Quest 9165 (Writ of Safe Passage): Guard Didier's supply caravan ONLY.
-- Paths transcribed from VMaNGOS 20240201070527_world.sql (53 / 19 points).
-- All GUIDs are resolved in the target world DB; no VMaNGOS fixed GUIDs are used.
SET @DIDIER := (SELECT guid FROM creature WHERE id=16226 AND map=0 ORDER BY POW(position_x-2305.295166,2)+POW(position_y+5286.123535,2) LIMIT 1);
SET @DIDIER_NEW := (SELECT COALESCE(MAX(guid),0)+1 FROM creature);
INSERT INTO creature (guid,id,map,zoneId,areaId,spawnMask,phaseMask,modelid,equipment_id,position_x,position_y,position_z,orientation,spawntimesecs,wander_distance,currentwaypoint,curhealth,curmana,MovementType,npcflag,unit_flags,dynamicflags,ScriptName,StringId,VerifiedBuild)
SELECT @DIDIER_NEW,16226,0,0,0,1,1,0,0,2305.295166,-5286.123535,82.061813,1.22173,14400,0,0,1,0,2,0,0,0,'',NULL,12340
FROM DUAL WHERE @DIDIER IS NULL;
SET @DIDIER := COALESCE(@DIDIER,@DIDIER_NEW);
SET @MULE_BASE := (SELECT COALESCE(MAX(guid),0)+1 FROM creature);

-- Supply mules: insert only a missing spawn at each original position.
INSERT INTO creature (guid,id,map,zoneId,areaId,spawnMask,phaseMask,modelid,equipment_id,position_x,position_y,position_z,orientation,spawntimesecs,wander_distance,currentwaypoint,curhealth,curmana,MovementType,npcflag,unit_flags,dynamicflags,ScriptName,StringId,VerifiedBuild)
SELECT @MULE_BASE+0,16232,0,0,0,1,1,0,0,2305.88,-5290.34,82.3359,1.8326,14400,0,0,1,0,0,0,0,0,'',NULL,12340
WHERE @DIDIER IS NOT NULL AND NOT EXISTS (SELECT 1 FROM creature WHERE id=16232 AND map=0 AND POW(position_x-(2305.88),2)+POW(position_y-(-5290.34),2)<2.25);
INSERT INTO creature (guid,id,map,zoneId,areaId,spawnMask,phaseMask,modelid,equipment_id,position_x,position_y,position_z,orientation,spawntimesecs,wander_distance,currentwaypoint,curhealth,curmana,MovementType,npcflag,unit_flags,dynamicflags,ScriptName,StringId,VerifiedBuild)
SELECT @MULE_BASE+1,16232,0,0,0,1,1,0,0,2308.86,-5290.45,82.1197,1.79769,14400,0,0,1,0,0,0,0,0,'',NULL,12340
WHERE @DIDIER IS NOT NULL AND NOT EXISTS (SELECT 1 FROM creature WHERE id=16232 AND map=0 AND POW(position_x-(2308.86),2)+POW(position_y-(-5290.45),2)<2.25);
INSERT INTO creature (guid,id,map,zoneId,areaId,spawnMask,phaseMask,modelid,equipment_id,position_x,position_y,position_z,orientation,spawntimesecs,wander_distance,currentwaypoint,curhealth,curmana,MovementType,npcflag,unit_flags,dynamicflags,ScriptName,StringId,VerifiedBuild)
SELECT @MULE_BASE+2,16232,0,0,0,1,1,0,0,2306.39,-5294.27,82.0796,1.81514,14400,0,0,1,0,0,0,0,0,'',NULL,12340
WHERE @DIDIER IS NOT NULL AND NOT EXISTS (SELECT 1 FROM creature WHERE id=16232 AND map=0 AND POW(position_x-(2306.39),2)+POW(position_y-(-5294.27),2)<2.25);
INSERT INTO creature (guid,id,map,zoneId,areaId,spawnMask,phaseMask,modelid,equipment_id,position_x,position_y,position_z,orientation,spawntimesecs,wander_distance,currentwaypoint,curhealth,curmana,MovementType,npcflag,unit_flags,dynamicflags,ScriptName,StringId,VerifiedBuild)
SELECT @MULE_BASE+3,16232,0,0,0,1,1,0,0,2309.44,-5294.44,82.0796,1.72788,14400,0,0,1,0,0,0,0,0,'',NULL,12340
WHERE @DIDIER IS NOT NULL AND NOT EXISTS (SELECT 1 FROM creature WHERE id=16232 AND map=0 AND POW(position_x-(2309.44),2)+POW(position_y-(-5294.44),2)<2.25);
INSERT INTO creature (guid,id,map,zoneId,areaId,spawnMask,phaseMask,modelid,equipment_id,position_x,position_y,position_z,orientation,spawntimesecs,wander_distance,currentwaypoint,curhealth,curmana,MovementType,npcflag,unit_flags,dynamicflags,ScriptName,StringId,VerifiedBuild)
SELECT @MULE_BASE+4,16232,0,0,0,1,1,0,0,2308.2,-5297.16,82.0796,1.78024,14400,0,0,1,0,0,0,0,0,'',NULL,12340
WHERE @DIDIER IS NOT NULL AND NOT EXISTS (SELECT 1 FROM creature WHERE id=16232 AND map=0 AND POW(position_x-(2308.2),2)+POW(position_y-(-5297.16),2)<2.25);

-- Select one actual mule at each of the five original formation positions.
SET @M1 := (SELECT guid FROM creature WHERE id=16232 AND map=0 ORDER BY POW(position_x-(2305.88),2)+POW(position_y-(-5290.34),2) LIMIT 1);
SET @M2 := (SELECT guid FROM creature WHERE id=16232 AND map=0 ORDER BY POW(position_x-(2308.86),2)+POW(position_y-(-5290.45),2) LIMIT 1);
SET @M3 := (SELECT guid FROM creature WHERE id=16232 AND map=0 ORDER BY POW(position_x-(2306.39),2)+POW(position_y-(-5294.27),2) LIMIT 1);
SET @M4 := (SELECT guid FROM creature WHERE id=16232 AND map=0 ORDER BY POW(position_x-(2309.44),2)+POW(position_y-(-5294.44),2) LIMIT 1);
SET @M5 := (SELECT guid FROM creature WHERE id=16232 AND map=0 ORDER BY POW(position_x-(2308.2),2)+POW(position_y-(-5297.16),2) LIMIT 1);

UPDATE creature_template SET AIName='', ScriptName='npc_guard_didier', npcflag=1 WHERE entry=16226;
UPDATE creature_template SET AIName='', ScriptName='npc_caravan_mule' WHERE entry=16232;
UPDATE creature SET position_x=2305.295166, position_y=-5286.123535, position_z=82.061813, MovementType=2, spawntimesecs=14400 WHERE guid=@DIDIER AND id=16226;
UPDATE creature SET spawntimesecs=14400 WHERE guid IN (@M1,@M2,@M3,@M4,@M5) AND id=16232;

-- Existing creature addon fields are preserved except the Didier path link.
UPDATE creature_addon SET path_id=91650010 WHERE guid=@DIDIER;
INSERT INTO creature_addon (guid,path_id)
SELECT @DIDIER,91650010 FROM DUAL
WHERE @DIDIER IS NOT NULL AND NOT EXISTS (SELECT 1 FROM creature_addon WHERE guid=@DIDIER);

-- Exactly this caravan's formation. Other NPC formations are untouched.
DELETE FROM creature_formations WHERE memberGUID IN (@DIDIER,@M1,@M2,@M3,@M4,@M5);
INSERT INTO creature_formations (leaderGUID,memberGUID,dist,angle,groupAI) SELECT @DIDIER,@DIDIER,0,0,2 WHERE @DIDIER IS NOT NULL;
INSERT INTO creature_formations (leaderGUID,memberGUID,dist,angle,groupAI) SELECT @DIDIER,@M1,4,3.44,2 WHERE @DIDIER IS NOT NULL AND @M1 IS NOT NULL;
INSERT INTO creature_formations (leaderGUID,memberGUID,dist,angle,groupAI) SELECT @DIDIER,@M2,4,2.84,2 WHERE @DIDIER IS NOT NULL AND @M2 IS NOT NULL;
INSERT INTO creature_formations (leaderGUID,memberGUID,dist,angle,groupAI) SELECT @DIDIER,@M3,7,2.84,2 WHERE @DIDIER IS NOT NULL AND @M3 IS NOT NULL;
INSERT INTO creature_formations (leaderGUID,memberGUID,dist,angle,groupAI) SELECT @DIDIER,@M4,7,3.44,2 WHERE @DIDIER IS NOT NULL AND @M4 IS NOT NULL;
INSERT INTO creature_formations (leaderGUID,memberGUID,dist,angle,groupAI) SELECT @DIDIER,@M5,9,3.14,2 WHERE @DIDIER IS NOT NULL AND @M5 IS NOT NULL;

-- 53-step Didier route. Path IDs are quest-specific to avoid clobbering another path.
DELETE FROM waypoint_data WHERE id=91650010;
INSERT INTO waypoint_data (id,point,position_x,position_y,position_z,orientation,delay,move_type,action,action_chance,wpguid) VALUES
(91650010, 1, 2305.295166, -5286.123535, 82.061813, 4.834562, 17000, 0, 0, 100, 0),
(91650010, 2, 2305.295166, -5286.123535, 82.061813, 1.221730, 5000, 0, 0, 100, 0),
(91650010, 3, 2304.958740, -5278.051270, 82.037170, NULL, 0, 0, 0, 100, 0),
(91650010, 4, 2301.375732, -5254.054199, 83.622154, NULL, 0, 0, 0, 100, 0),
(91650010, 5, 2298.724121, -5233.995117, 84.466286, NULL, 0, 0, 0, 100, 0),
(91650010, 6, 2306.656738, -5214.951660, 84.244301, NULL, 0, 0, 0, 100, 0),
(91650010, 7, 2317.326904, -5209.731934, 81.727707, NULL, 0, 0, 0, 100, 0),
(91650010, 8, 2335.831787, -5202.361328, 79.599594, NULL, 0, 0, 0, 100, 0),
(91650010, 9, 2364.589600, -5189.858887, 76.927193, NULL, 0, 0, 0, 100, 0),
(91650010, 10, 2380.178711, -5156.090820, 74.656464, NULL, 0, 0, 0, 100, 0),
(91650010, 11, 2377.029053, -5124.200684, 77.953575, NULL, 0, 0, 0, 100, 0),
(91650010, 12, 2376.634033, -5092.105957, 76.032593, NULL, 0, 0, 0, 100, 0),
(91650010, 13, 2382.222412, -5075.435059, 82.843475, NULL, 0, 0, 0, 100, 0),
(91650010, 14, 2386.557373, -5065.139160, 84.901855, NULL, 0, 0, 0, 100, 0),
(91650010, 15, 2394.117432, -5047.335449, 80.057091, NULL, 0, 0, 0, 100, 0),
(91650010, 16, 2399.721680, -5016.627441, 74.901588, NULL, 0, 0, 0, 100, 0),
(91650010, 17, 2400.703369, -4984.254395, 73.275650, NULL, 0, 0, 0, 100, 0),
(91650010, 18, 2400.915283, -4947.792969, 74.345634, NULL, 0, 0, 0, 100, 0),
(91650010, 19, 2404.568848, -4928.093262, 76.535187, NULL, 0, 0, 0, 100, 0),
(91650010, 20, 2413.550537, -4883.351074, 64.905685, NULL, 0, 0, 0, 100, 0),
(91650010, 21, 2413.507324, -4834.812012, 63.854179, NULL, 0, 0, 0, 100, 0),
(91650010, 22, 2411.277832, -4790.530273, 60.641937, NULL, 0, 0, 0, 100, 0),
(91650010, 23, 2410.519043, -4778.381836, 61.382889, NULL, 0, 0, 0, 100, 0),
(91650010, 24, 2408.024414, -4741.952637, 63.337467, NULL, 0, 0, 0, 100, 0),
(91650010, 25, 2430.794434, -4716.634277, 71.718941, NULL, 0, 0, 0, 100, 0),
(91650010, 26, 2455.767822, -4698.756348, 78.026413, NULL, 0, 0, 0, 100, 0),
(91650010, 27, 2489.994873, -4664.620117, 75.591881, NULL, 0, 0, 0, 100, 0),
(91650010, 28, 2507.795410, -4655.414063, 75.979385, NULL, 0, 0, 0, 100, 0),
(91650010, 29, 2517.067871, -4631.546387, 80.027374, NULL, 0, 0, 0, 100, 0),
(91650010, 30, 2518.343262, -4603.447754, 77.496391, NULL, 0, 0, 0, 100, 0),
(91650010, 31, 2513.394043, -4572.058105, 75.425514, NULL, 0, 0, 0, 100, 0),
(91650010, 32, 2520.230469, -4541.020020, 77.527405, NULL, 0, 0, 0, 100, 0),
(91650010, 33, 2528.149170, -4514.039551, 80.497765, NULL, 0, 0, 0, 100, 0),
(91650010, 34, 2541.483887, -4476.216309, 79.061790, NULL, 0, 0, 0, 100, 0),
(91650010, 35, 2546.189453, -4441.178711, 82.113243, NULL, 0, 0, 0, 100, 0),
(91650010, 36, 2546.464844, -4422.007324, 81.168121, NULL, 0, 0, 0, 100, 0),
(91650010, 37, 2546.487549, -4410.370117, 77.741966, NULL, 0, 0, 0, 100, 0),
(91650010, 38, 2544.968506, -4378.061035, 77.424728, NULL, 0, 0, 0, 100, 0),
(91650010, 39, 2555.259766, -4340.996094, 68.400314, NULL, 0, 0, 0, 100, 0),
(91650010, 40, 2577.702637, -4314.516602, 73.101761, NULL, 0, 0, 0, 100, 0),
(91650010, 41, 2594.586182, -4294.723145, 77.103668, NULL, 0, 0, 0, 100, 0),
(91650010, 42, 2619.869141, -4293.396484, 83.690598, NULL, 0, 0, 0, 100, 0),
(91650010, 43, 2636.624756, -4286.478516, 90.460403, NULL, 0, 0, 0, 100, 0),
(91650010, 44, 2646.757324, -4257.995117, 87.120979, NULL, 0, 0, 0, 100, 0),
(91650010, 45, 2661.865234, -4235.863770, 84.231056, NULL, 0, 0, 0, 100, 0),
(91650010, 46, 2684.386475, -4221.544434, 90.944550, NULL, 0, 0, 0, 100, 0),
(91650010, 47, 2686.888672, -4188.853516, 84.214127, NULL, 0, 0, 0, 100, 0),
(91650010, 48, 2674.123291, -4155.041992, 85.489815, NULL, 0, 0, 0, 100, 0),
(91650010, 49, 2676.061523, -4092.239746, 88.066315, NULL, 0, 0, 0, 100, 0),
(91650010, 50, 2681.487549, -4064.493408, 88.375664, NULL, 0, 0, 0, 100, 0),
(91650010, 51, 2683.408447, -4048.497314, 89.064461, NULL, 0, 0, 0, 100, 0),
(91650010, 52, 2679.807373, -4019.243408, 93.605904, NULL, 5000, 0, 0, 100, 0),
(91650010, 53, 2679.807373, -4019.243408, 93.605904, 0.034907, 1000, 0, 0, 100, 0);

-- 19-step Field Marshal Chambers route, started by the Didier AI on arrival + 10 min.
DELETE FROM waypoint_data WHERE id=91650020;
INSERT INTO waypoint_data (id,point,position_x,position_y,position_z,orientation,delay,move_type,action,action_chance,wpguid) VALUES
(91650020, 1, 2853.928467, -3872.098877, 108.221283, NULL, 0, 0, 0, 100, 0),
(91650020, 2, 2834.571289, -3895.621826, 104.904747, NULL, 0, 0, 0, 100, 0),
(91650020, 3, 2830.124756, -3910.209229, 103.908966, NULL, 0, 0, 0, 100, 0),
(91650020, 4, 2829.032959, -3929.482178, 104.910095, NULL, 0, 0, 0, 100, 0),
(91650020, 5, 2831.123779, -3940.753418, 103.111458, NULL, 0, 0, 0, 100, 0),
(91650020, 6, 2836.838867, -3955.320557, 104.320290, NULL, 0, 0, 0, 100, 0),
(91650020, 7, 2840.606201, -3970.375488, 105.079987, NULL, 0, 0, 0, 100, 0),
(91650020, 8, 2821.207031, -3994.553711, 102.567543, NULL, 0, 0, 0, 100, 0),
(91650020, 9, 2807.023438, -4000.581299, 103.449745, NULL, 0, 0, 0, 100, 0),
(91650020, 10, 2780.914063, -4006.783203, 99.198311, NULL, 0, 0, 0, 100, 0),
(91650020, 11, 2765.598633, -4009.207031, 97.750809, NULL, 0, 0, 0, 100, 0),
(91650020, 12, 2750.116211, -4010.640869, 95.981270, NULL, 0, 0, 0, 100, 0),
(91650020, 13, 2707.572021, -4014.214844, 91.210472, NULL, 4000, 0, 0, 100, 0),
(91650020, 14, 2682.706299, -4018.704590, 93.053513, NULL, 0, 0, 0, 100, 0),
(91650020, 15, 2682.706299, -4018.704590, 93.053513, 3.325364, 9000, 0, 0, 100, 0),
(91650020, 16, 2694.409912, -4015.781738, 91.520943, NULL, 0, 0, 0, 100, 0),
(91650020, 17, 2697.940186, -4014.087891, 91.524277, NULL, 0, 0, 0, 100, 0),
(91650020, 18, 2701.572754, -4006.733643, 92.193382, NULL, 5000, 0, 0, 100, 0),
(91650020, 19, 2701.572754, -4006.733643, 92.193382, 5.881760, 1000, 0, 0, 100, 0);

-- Quest start becomes available when Didier arrives; completion goes to Metz.
INSERT IGNORE INTO creature_queststarter (id,quest) VALUES (16226,9165);
INSERT IGNORE INTO creature_questender (id,quest) VALUES (16212,9165);
