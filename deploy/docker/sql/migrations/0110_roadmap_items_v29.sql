-- Migration 0110 — Roadmap items v29 : nouvelles icônes du jeu et du launcher
--
-- Règle CLAUDE.md « Roadmap publique » : une fonctionnalité visible livrée met à
-- jour la roadmap dans la même PR. Insertion idempotente par titre, sans id imposé.
-- Réversible : DELETE FROM roadmap_items WHERE title = 'De nouvelles icônes pour le jeu et le launcher';

SET NAMES utf8mb4;
SET FOREIGN_KEY_CHECKS = 0;

START TRANSACTION;

INSERT INTO roadmap_items (title, description, status, category, display_order)
SELECT v.title, v.description, v.status, v.category, v.display_order
FROM (
  SELECT 'De nouvelles icônes pour le jeu et le launcher' AS title,
         'Le jeu et le launcher ont chacun leur icône, sur le bureau comme dans la barre des tâches : un démon ailé dressé sur un pinacle, à contre-jour, pour le jeu, et le sceau d''un grimoire serti d''une gemme violette pour le launcher.' AS description,
         'completed' AS status, 'graphismes' AS category, 91 AS display_order
) AS v
WHERE NOT EXISTS (SELECT 1 FROM roadmap_items r WHERE r.title = v.title);

COMMIT;

SET FOREIGN_KEY_CHECKS = 1;
