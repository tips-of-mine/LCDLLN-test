-- Migration 0140 — Roadmap items v52 (0139 réservée par la PR #1233) : conditions lunaires des quêtes et des raids (livré).
-- L'item « Quêtes et raids au rythme de la lune » (prévu, migration 0138) passe à « livré ».
-- Lore v1.0.157, docs/world/LORE_BD.md §16.83.
--
-- Règle CLAUDE.md « Roadmap publique » : changement de statut gardé par l'ancien statut
-- (une modification faite depuis /admin/roadmap n'est pas écrasée) ; insertion idempotente
-- par titre si l'item manque.
-- Réversible : UPDATE roadmap_items SET status = 'planned'
--   WHERE title = 'Quêtes et raids au rythme de la lune' AND status = 'completed';

SET NAMES utf8mb4;
SET FOREIGN_KEY_CHECKS = 0;

START TRANSACTION;

UPDATE roadmap_items
SET status = 'completed',
    description = 'La phase de la lune compte : la porte de l''Oracle qui correspond à la lune du moment brille davantage, et certaines quêtes et certains raids ne s''ouvrent qu''à des phases précises.'
WHERE title = 'Quêtes et raids au rythme de la lune' AND status = 'planned';

INSERT INTO roadmap_items (title, description, status, category, display_order)
SELECT v.title, v.description, v.status, v.category, v.display_order
FROM (
  SELECT 'Quêtes et raids au rythme de la lune' AS title,
         'La phase de la lune compte : la porte de l''Oracle qui correspond à la lune du moment brille davantage, et certaines quêtes et certains raids ne s''ouvrent qu''à des phases précises.' AS description,
         'completed' AS status, 'monde' AS category, 119 AS display_order
) AS v
WHERE NOT EXISTS (SELECT 1 FROM roadmap_items r WHERE r.title = v.title);

COMMIT;

SET FOREIGN_KEY_CHECKS = 1;
