-- Migration 0126 — Roadmap items v39 : suivi des objectifs dans les donjons et les raids
-- (boîte à outils de construction de carte, demande du propriétaire du 06/12/2026).
--
-- Règle CLAUDE.md « Roadmap publique » : insertion idempotente par titre.
-- Réversible : DELETE FROM roadmap_items WHERE title = 'Suivi des objectifs en donjon';

SET NAMES utf8mb4;
SET FOREIGN_KEY_CHECKS = 0;

START TRANSACTION;

INSERT INTO roadmap_items (title, description, status, category, display_order)
SELECT v.title, v.description, v.status, v.category, v.display_order
FROM (
  SELECT 'Suivi des objectifs en donjon' AS title,
         'Dans une salle de quête ou de raid, un suivi en haut de l''écran indique ce qu''il reste à accomplir (par exemple le nombre de créatures à vaincre) et l''issue de l''épreuve. Première salle concernée : la salle des Échos.' AS description,
         'completed' AS status, 'gameplay' AS category, 102 AS display_order
) AS v
WHERE NOT EXISTS (SELECT 1 FROM roadmap_items r WHERE r.title = v.title);

COMMIT;

SET FOREIGN_KEY_CHECKS = 1;
