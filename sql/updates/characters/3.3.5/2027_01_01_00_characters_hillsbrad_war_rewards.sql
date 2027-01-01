-- Hillsbrad field war: one receipt per account per battle, including the individual rolls.
CREATE TABLE IF NOT EXISTS `hillsbrad_war_rewards` (
  `battle_id` BIGINT UNSIGNED NOT NULL,
  `account_id` INT UNSIGNED NOT NULL,
  `character_guid` BIGINT UNSIGNED NOT NULL,
  `result` TINYINT UNSIGNED NOT NULL COMMENT '0 loss, 1 win, 2 draw',
  `score` INT UNSIGNED NOT NULL,
  `active_ms` INT UNSIGNED NOT NULL,
  `honor_gain` INT UNSIGNED NOT NULL,
  `arena_gain` INT UNSIGNED NOT NULL,
  `rp` INT UNSIGNED NOT NULL,
  `runes` TINYINT UNSIGNED NOT NULL,
  `fragments` TINYINT UNSIGNED NOT NULL,
  `gem` INT UNSIGNED NOT NULL,
  `shard_56924` TINYINT UNSIGNED NOT NULL,
  `shard_56925` TINYINT UNSIGNED NOT NULL,
  `shard_56926` TINYINT UNSIGNED NOT NULL,
  `shard_56927` TINYINT UNSIGNED NOT NULL,
  `shard_56928` TINYINT UNSIGNED NOT NULL,
  `bag` TINYINT UNSIGNED NOT NULL,
  `created_at` TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`battle_id`, `account_id`),
  KEY `account_history` (`account_id`, `created_at`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;
