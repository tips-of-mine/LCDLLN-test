-- Migration 0117 — Roadmap items v33 : maintenances annoncées
--
-- Règle CLAUDE.md « Roadmap publique » : une fonctionnalité visible livrée met à
-- jour la roadmap dans la même PR. Insertion idempotente par titre, sans id imposé.
--  - Statut du serveur rafraîchi en continu dans le launcher ; maintenances
--    planifiées annoncées dans le launcher, sur le portail et en actualité.
-- Réversible : DELETE FROM roadmap_items WHERE title = 'Les maintenances annoncées à l''avance';

SET NAMES utf8mb4;
SET FOREIGN_KEY_CHECKS = 0;

START TRANSACTION;

INSERT INTO roadmap_items (title, description, status, category, display_order)
SELECT v.title, v.description, v.status, v.category, v.display_order
FROM (
  SELECT 'Les maintenances annoncées à l''avance' AS title,
         'Le launcher suit l''état du serveur en direct et annonce les maintenances prévues (date, heure et raison), aussi affichées en bandeau sur le portail et publiées en actualité.' AS description,
         'completed' AS status, 'portail' AS category, 94 AS display_order
) AS v
WHERE NOT EXISTS (SELECT 1 FROM roadmap_items r WHERE r.title = v.title);

COMMIT;

SET FOREIGN_KEY_CHECKS = 1;
