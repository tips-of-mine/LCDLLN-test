-- Migration 0114 — Images des actualités (table news_images).
--
-- Jusqu'à 4 images par actualité, envoyées depuis /admin/news. Les fichiers sont
-- dans le volume Docker du portail (NEWS_IMAGES_DIR, volume lcdlln-news-images) ;
-- la table ne garde que leur nom aléatoire et leurs caractéristiques. Servies par
-- GET /api/news/images/<fichier> et affichées en vignettes (portail et launcher).
--
-- Idempotent (CREATE TABLE IF NOT EXISTS).

SET NAMES utf8mb4;
SET FOREIGN_KEY_CHECKS = 0;

CREATE TABLE IF NOT EXISTS news_images (
    id         INT UNSIGNED      NOT NULL AUTO_INCREMENT,
    news_id    INT UNSIGNED      NOT NULL,
    position   TINYINT UNSIGNED  NOT NULL COMMENT 'ordre d''affichage (0 = première)',
    file_name  VARCHAR(40)       NOT NULL COMMENT '32 hex + .png/.jpg, dans NEWS_IMAGES_DIR',
    mime       VARCHAR(20)       NOT NULL,
    width      SMALLINT UNSIGNED NOT NULL,
    height     SMALLINT UNSIGNED NOT NULL,
    bytes      INT UNSIGNED      NOT NULL,
    created_at TIMESTAMP         NOT NULL DEFAULT CURRENT_TIMESTAMP,
    PRIMARY KEY (id),
    UNIQUE KEY uq_news_images_file (file_name),
    KEY idx_news_images_news (news_id, position),
    CONSTRAINT fk_news_images_news FOREIGN KEY (news_id) REFERENCES news_items (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;

SET FOREIGN_KEY_CHECKS = 1;
