-- Migration 0161 — Roadmap items v72 : METEO.1 (livré). Météo par région, neige des hauteurs, vent,
-- étincelles des coups et des sorts, lumière de la salle de l'Oracle.
--
-- Règle CLAUDE.md « Roadmap publique » : insertion idempotente par titre, sans id imposé.
-- Réversible : DELETE FROM roadmap_items WHERE title IN (
--   'La pluie, l''orage et le brouillard', 'La neige tombe sur les hauteurs',
--   'Le vent souffle sur les Royaumes', 'Des coups et des sorts qui se voient',
--   'La salle de l''Oracle à la lueur des torches');

SET NAMES utf8mb4;
SET FOREIGN_KEY_CHECKS = 0;

START TRANSACTION;

INSERT INTO roadmap_items (title, description, status, category, display_order)
SELECT v.title, v.description, v.status, v.category, v.display_order
FROM (
  SELECT 'La pluie, l''orage et le brouillard' AS title,
         'Chaque région a désormais son propre temps, partagé par tous les joueurs qui s''y trouvent : averses, orages avec éclairs et tonnerre, brumes des marais, tempêtes de sable du désert. Sous un toit ou une tente, on est à l''abri.' AS description,
         'completed' AS status, 'monde' AS category, 201 AS display_order
  UNION ALL
  SELECT 'La neige tombe sur les hauteurs',
         'Les flocons tombent sur les montagnes et les terres froides du Nord, pendant qu''il pleut dans les vallées.',
         'completed', 'monde', 202
  UNION ALL
  SELECT 'Le vent souffle sur les Royaumes',
         'Le vent penche la pluie, agite bannières, herbes et feuillages, et s''entend quand il forcit.',
         'completed', 'graphismes', 203
  UNION ALL
  SELECT 'Des coups et des sorts qui se voient',
         'Étincelles à l''impact, éclats des coups critiques, lueurs des incantations, des soins et des malédictions.',
         'completed', 'graphismes', 204
  UNION ALL
  SELECT 'La salle de l''Oracle à la lueur des torches',
         'Murs et colonnes de la grande salle reçoivent maintenant la lumière des torches et des cristaux qui les entourent.',
         'completed', 'graphismes', 205
) AS v
WHERE NOT EXISTS (SELECT 1 FROM roadmap_items r WHERE r.title = v.title);

COMMIT;

SET FOREIGN_KEY_CHECKS = 1;
