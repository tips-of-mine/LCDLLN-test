-- Migration 0160 — Roadmap items v71 : retours du playtest du 24/12/2026 (livré). Le pont de
-- Feyhin Lokcthat redevient le pont bas de la bande dessinée (tome 2), au ras de l'eau, et la
-- descente du plateau se fait par une route en lacets taillée à flanc de falaise.
--
-- Règle CLAUDE.md « Roadmap publique » : insertion idempotente par titre, sans id imposé ;
-- changement de statut gardé par l'ancien statut.
-- Réversible : DELETE FROM roadmap_items WHERE title = 'Le pont de Feyhin Lokcthat, comme dans la bande dessinée';

SET NAMES utf8mb4;
SET FOREIGN_KEY_CHECKS = 0;

START TRANSACTION;

INSERT INTO roadmap_items (title, description, status, category, display_order)
SELECT v.title, v.description, v.status, v.category, v.display_order
FROM (
  SELECT 'Le pont de Feyhin Lokcthat, comme dans la bande dessinée' AS title,
         'Le long pont de Feyhin Lokcthat est désormais fidèle aux planches : un pont de pierre bas, à arches multiples, au ras du lac. Pour descendre du plateau jusqu''à la tête de pont, la route serpente en lacets taillés à flanc de falaise, sous les murs de la cité.' AS description,
         'completed' AS status, 'monde' AS category, 195 AS display_order
) AS v
WHERE NOT EXISTS (SELECT 1 FROM roadmap_items r WHERE r.title = v.title);

COMMIT;

SET FOREIGN_KEY_CHECKS = 1;
