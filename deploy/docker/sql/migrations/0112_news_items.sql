-- Migration 0112 — Actualités du portail (table news_items).
--
-- Rédigées depuis /admin/news (game_master et au-dessus), affichées sur l'accueil
-- du portail, sur /actualites et dans le launcher (GET /api/news, 5 dernières).
--  - body     : texte court affiché tel quel (portail et launcher) ;
--  - link_url : lien facultatif, chemin du portail (« /roadmap ») ou adresse https:// ;
--  - published_at (UTC) : fixée à la première publication, jamais remise à jour.
--
-- Idempotent (CREATE TABLE IF NOT EXISTS).

SET NAMES utf8mb4;
SET FOREIGN_KEY_CHECKS = 0;

CREATE TABLE IF NOT EXISTS news_items (
    id           INT UNSIGNED     NOT NULL AUTO_INCREMENT,
    title        VARCHAR(120)     NOT NULL,
    body         VARCHAR(1000)    NOT NULL,
    link_url     VARCHAR(300)     NULL     COMMENT 'chemin du portail (/…) ou adresse https://',
    published    TINYINT(1)       NOT NULL DEFAULT 0,
    published_at DATETIME         NULL     COMMENT 'UTC, première publication',
    created_at   TIMESTAMP        NOT NULL DEFAULT CURRENT_TIMESTAMP,
    updated_at   TIMESTAMP        NOT NULL DEFAULT CURRENT_TIMESTAMP ON UPDATE CURRENT_TIMESTAMP,
    PRIMARY KEY (id),
    KEY idx_news_published (published, published_at)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;

SET FOREIGN_KEY_CHECKS = 1;
