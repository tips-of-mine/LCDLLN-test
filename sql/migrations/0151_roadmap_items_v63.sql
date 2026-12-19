-- Migration 0151 — Roadmap items v63 : rythme de progression et récompenses des quêtes (livré).
-- Courbe d'expérience recalibrée, récompenses des quêtes et des créatures calculées selon le
-- niveau, or versé en bronze puis en argent puis en or, potions de bas niveau moins chères.
--
-- Règle CLAUDE.md « Roadmap publique » : insertion idempotente par titre, sans id imposé.
-- Réversible : DELETE FROM roadmap_items WHERE title IN (
--   'Progression plus longue', 'Récompenses selon le niveau');

SET NAMES utf8mb4;
SET FOREIGN_KEY_CHECKS = 0;

START TRANSACTION;

INSERT INTO roadmap_items (title, description, status, category, display_order)
SELECT v.title, v.description, v.status, v.category, v.display_order
FROM (
  SELECT 'Progression plus longue' AS title,
         'Chaque niveau demande désormais une heure à une heure et demie de jeu : l''expérience vient surtout des quêtes du niveau, complétées par les créatures vaincues en chemin. Les quêtes trop avancées attendent que vous ayez le niveau requis.' AS description,
         'completed' AS status, 'gameplay' AS category, 165 AS display_order
  UNION ALL
  SELECT 'Récompenses selon le niveau',
         'Les quêtes paient en bronze aux premiers niveaux, puis en argent et enfin en or à mesure que vous progressez ; les petites potions de soin coûtent moins cher chez les marchands.',
         'completed', 'gameplay', 166
) AS v
WHERE NOT EXISTS (SELECT 1 FROM roadmap_items r WHERE r.title = v.title);

COMMIT;

SET FOREIGN_KEY_CHECKS = 1;
