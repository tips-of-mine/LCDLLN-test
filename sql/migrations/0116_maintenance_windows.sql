-- Migration 0116 — Plages de maintenance planifiées (table maintenance_windows).
--
-- Planifiées depuis /admin/maintenance (game_master et au-dessus). Pendant une
-- plage, GET /api/server-status répond « maintenance » ; la plage en cours ou la
-- prochaine est annoncée dans le launcher et en bandeau sur le portail.
--  - starts_at / ends_at : UTC ;
--  - news_id : actualité créée automatiquement à la planification (supprimée avec
--    la plage ; NULL si l'administrateur n'en a pas voulu ou l'a supprimée).
--
-- Idempotent (CREATE TABLE IF NOT EXISTS).

SET NAMES utf8mb4;
SET FOREIGN_KEY_CHECKS = 0;

CREATE TABLE IF NOT EXISTS maintenance_windows (
    id         INT UNSIGNED  NOT NULL AUTO_INCREMENT,
    starts_at  DATETIME      NOT NULL COMMENT 'UTC',
    ends_at    DATETIME      NOT NULL COMMENT 'UTC, strictement après starts_at',
    message    VARCHAR(300)  NOT NULL DEFAULT '',
    news_id    INT UNSIGNED  NULL,
    created_at TIMESTAMP     NOT NULL DEFAULT CURRENT_TIMESTAMP,
    PRIMARY KEY (id),
    KEY idx_maintenance_ends (ends_at),
    CONSTRAINT fk_maintenance_news FOREIGN KEY (news_id) REFERENCES news_items (id) ON DELETE SET NULL
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;

SET FOREIGN_KEY_CHECKS = 1;
