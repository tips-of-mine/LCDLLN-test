-- Migration 0159 — Roadmap items v70 : retours du playtest du 23/12/2026 (livré). Viaduc de Feyhin
-- Lokcthat d'un seul tenant, paysage continu vu de haut, ponts de pierre visibles de loin.
--
-- Règle CLAUDE.md « Roadmap publique » : insertion idempotente par titre, sans id imposé.
-- Réversible : DELETE FROM roadmap_items WHERE title IN (
--   'Le grand viaduc de Feyhin Lokcthat', 'Des paysages continus vus de haut');

SET NAMES utf8mb4;
SET FOREIGN_KEY_CHECKS = 0;

START TRANSACTION;

INSERT INTO roadmap_items (title, description, status, category, display_order)
SELECT v.title, v.description, v.status, v.category, v.display_order
FROM (
  SELECT 'Le grand viaduc de Feyhin Lokcthat' AS title,
         'Un long viaduc de pierre relie désormais le plateau de Feyhin Lokcthat à la campagne, au-dessus du lac : arches et piles suivent la pente du tablier, et on le traverse à pied d''un bout à l''autre.' AS description,
         'completed' AS status, 'monde' AS category, 193 AS display_order
  UNION ALL
  SELECT 'Des paysages continus vus de haut',
         'Depuis un sommet ou en vol, les terres lointaines se fondent dans la brume au lieu de s''arrêter net, le relief n''a plus de fentes et les ponts de pierre restent visibles de loin.',
         'completed', 'graphismes', 194
) AS v
WHERE NOT EXISTS (SELECT 1 FROM roadmap_items r WHERE r.title = v.title);

COMMIT;

SET FOREIGN_KEY_CHECKS = 1;
