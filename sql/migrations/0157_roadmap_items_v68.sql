-- Migration 0157 — Roadmap items v68 : trois lieux de la BD refaits après le playtest du 21/12/2026
-- (livré). Feyhin Lokcthat grande ville autour de son colisée, Magistrya plantée dans son marais,
-- Mont des Neuf Pics.
--
-- Règle CLAUDE.md « Roadmap publique » : insertion idempotente par titre, sans id imposé.
-- Réversible : DELETE FROM roadmap_items WHERE title IN (
--   'Feyhin Lokcthat, la cité des gladiateurs', 'Magistrya dans son marais', 'Le Mont des Neuf Pics');

SET NAMES utf8mb4;
SET FOREIGN_KEY_CHECKS = 0;

START TRANSACTION;

INSERT INTO roadmap_items (title, description, status, category, display_order)
SELECT v.title, v.description, v.status, v.category, v.display_order
FROM (
  SELECT 'Feyhin Lokcthat, la cité des gladiateurs' AS title,
         'Feyhin devient une grande ville qui couvre toute sa butte : le colisée trône au sommet à côté de la cathédrale, et la rivière s''étale en lac sous le long pont, avec un îlot rocheux.' AS description,
         'completed' AS status, 'monde' AS category, 186 AS display_order
  UNION ALL
  SELECT 'Magistrya dans son marais',
         'La tour-cité de Magistrya, haute de 400 m, sort d''un marais de roseaux : ses maisons du bas ont les pieds dans l''eau et une galerie de bois sur pilotis en fait le tour.',
         'completed', 'monde', 187
  UNION ALL
  SELECT 'Le Mont des Neuf Pics',
         'Au milieu d''un lac, une île hérissée de neuf pics noirs garde le monolithe des Grands Vents ; un pont de pierre à arches y mène.',
         'completed', 'monde', 188
) AS v
WHERE NOT EXISTS (SELECT 1 FROM roadmap_items r WHERE r.title = v.title);

COMMIT;

SET FOREIGN_KEY_CHECKS = 1;
