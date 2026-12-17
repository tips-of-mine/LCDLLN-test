-- 0145_roadmap_items_v57.sql — roadmap publique v57 (17/12/2026)
-- Refonte de la fenêtre Personnage, métiers jouables, touches F2 et F3.
-- Idempotent par titre (INSERT ... SELECT ... WHERE NOT EXISTS).
SET NAMES utf8mb4;
SET FOREIGN_KEY_CHECKS = 0;

START TRANSACTION;

INSERT INTO roadmap_items (title, description, status, category, display_order)
SELECT v.title, v.description, v.status, v.category, v.display_order
FROM (
  SELECT 'Fenêtre Personnage redessinée' AS title,
         'Grands onglets illustrés, équipement avec comparaison des objets, fiches de techniques, chemin de classe niveau par niveau et salle des exploits en médailles.' AS description,
         'completed' AS status, 'ui' AS category, 135 AS display_order
  UNION ALL
  SELECT 'Forge, alchimie et travail du cuir',
         'Apprenez jusqu''à deux métiers auprès des maîtres en ville, achetez vos ingrédients et fabriquez armes, armures et potions dans l''atelier (F3).',
         'completed', 'gameplay', 136
  UNION ALL
  SELECT 'Journal de quêtes sur F2',
         'Le journal reste fermé à l''entrée en jeu et s''ouvre quand vous le demandez. F3 ouvre l''atelier ; ces touches se changent dans les options.',
         'completed', 'ui', 137
  UNION ALL
  SELECT 'Nouvelle écriture du jeu',
         'Une police plus nette dans tous les écrans, avec de vrais accents.',
         'completed', 'ui', 138
) AS v
WHERE NOT EXISTS (SELECT 1 FROM roadmap_items r WHERE r.title = v.title);

COMMIT;

SET FOREIGN_KEY_CHECKS = 1;
