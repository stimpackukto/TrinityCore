-- One persistent Isle state per realm and existing PvP level bracket.
CREATE TABLE IF NOT EXISTS `custom_ioc_node_state` (
  `realm_id` INT UNSIGNED NOT NULL,
  `bracket_id` TINYINT UNSIGNED NOT NULL,
  `node_id` TINYINT UNSIGNED NOT NULL,
  `node_state` TINYINT UNSIGNED NOT NULL,
  `previous_banner` INT UNSIGNED NOT NULL DEFAULT 0,
  `capture_deadline` BIGINT UNSIGNED NOT NULL DEFAULT 0,
  PRIMARY KEY (`realm_id`, `bracket_id`, `node_id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;
