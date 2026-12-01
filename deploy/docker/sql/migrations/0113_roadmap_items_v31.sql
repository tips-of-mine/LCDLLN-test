-- Migration 0113 — Roadmap items v31 : actualités dans le portail et le launcher
--
-- Règle CLAUDE.md « Roadmap publique » : une fonctionnalité visible livrée met à
-- jour la roadmap dans la même PR. Insertion idempotente par titre, sans id imposé.
--  - Actualités rédigées par l'équipe, affichées sur l'accueil du portail, sur la
--    page Actualités et dans un nouvel onglet du launcher.
-- Réversible : DELETE FROM roadmap_items WHERE title = 'Les actualités de l''équipe dans le launcher';

SET NAMES utf8mb4;
SET FOREIGN_KEY_CHECKS = 0;

START TRANSACTION;

INSERT INTO roadmap_items (title, description, status, category, display_order)
SELECT v.title, v.description, v.status, v.category, v.display_order
FROM (
  SELECT 'Les actualités de l''équipe dans le launcher' AS title,
         'Les annonces de l''équipe s''affichent sur l''accueil du portail, sur une nouvelle page Actualités et dans le launcher, où un onglet « Actualités » côtoie désormais l''onglet « Mises à jour » (journal des versions).' AS description,
         'completed' AS status, 'portail' AS category, 92 AS display_order
) AS v
WHERE NOT EXISTS (SELECT 1 FROM roadmap_items r WHERE r.title = v.title);

COMMIT;

SET FOREIGN_KEY_CHECKS = 1;
