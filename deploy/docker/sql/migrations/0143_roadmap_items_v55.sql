-- Migration 0143 — Roadmap items v55 : corrections de la session de jeu du 16/12/2026 (livré).
-- Animaux (sens de marche, hors des villes, sélection au clic), personnages des villes animés,
-- boutique et inventaire (noms, icônes, Échap), messages en français.
--
-- Règle CLAUDE.md « Roadmap publique » : insertion idempotente par titre, sans id imposé.
-- Réversible : DELETE FROM roadmap_items WHERE title IN (
--   'Animaux plus naturels', 'Personnages des villes animés', 'Icônes des objets');

SET NAMES utf8mb4;
SET FOREIGN_KEY_CHECKS = 0;

START TRANSACTION;

INSERT INTO roadmap_items (title, description, status, category, display_order)
SELECT v.title, v.description, v.status, v.category, v.display_order
FROM (
  SELECT 'Animaux plus naturels' AS title,
         'Sangliers, loups et lapins avancent tête la première, restent hors des villes, villages et hameaux, et se sélectionnent d''un clic.' AS description,
         'completed' AS status, 'gameplay' AS category, 129 AS display_order
  UNION ALL
  SELECT 'Personnages des villes animés',
         'Les personnages qui donnent les quêtes (comme le capitaine du guet d''Orhendal) ont leur vraie apparence, respirent au repos et portent leur nom au-dessus de la tête.',
         'completed', 'graphismes', 130
  UNION ALL
  SELECT 'Icônes des objets',
         'Chaque objet du jeu a désormais son icône peinte dans l''inventaire et en boutique, et la boutique se ferme avec Échap.',
         'completed', 'ui', 131
) AS v
WHERE NOT EXISTS (SELECT 1 FROM roadmap_items r WHERE r.title = v.title);

COMMIT;

SET FOREIGN_KEY_CHECKS = 1;
