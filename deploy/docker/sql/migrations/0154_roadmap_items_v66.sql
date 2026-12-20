-- Migration 0154 — Roadmap items v66 : corrections du playtest du 20/12/2026 au soir (livré).
-- Camp de l'Oracle plus dense (grandes tentes serrées, pavillons verts et bleus, ruelles et
-- petites places), torches plus lumineuses, poteaux à une planche par destination, chasse en
-- groupe moins écrasante, message de quête terminée, mer et falaises retravaillées.
--
-- Règle CLAUDE.md « Roadmap publique » : insertion idempotente par titre, sans id imposé.
-- Réversible : DELETE FROM roadmap_items WHERE title IN (
--   'Le camp de l''Oracle, un océan de tentes', 'Nuits mieux éclairées',
--   'Une planche par destination', 'Hardes à la mesure des débutants',
--   'Quête terminée annoncée', 'Horizon marin et falaises sculptées');

SET NAMES utf8mb4;
SET FOREIGN_KEY_CHECKS = 0;

START TRANSACTION;

INSERT INTO roadmap_items (title, description, status, category, display_order)
SELECT v.title, v.description, v.status, v.category, v.display_order
FROM (
  SELECT 'Le camp de l''Oracle, un océan de tentes' AS title,
         'Les tentes des pèlerins sont plus grandes et serrées les unes contre les autres, avec des pavillons verts et bleus ; on s''y faufile par d''étroites ruelles qui mènent à de petites places autour d''un feu, ou s''achèvent en cul-de-sac.' AS description,
         'completed' AS status, 'monde' AS category, 176 AS display_order
  UNION ALL
  SELECT 'Nuits mieux éclairées',
         'Torches de façade, braseros et feux portent plus loin : la nuit, rues et places des localités se lisent enfin.',
         'completed', 'graphismes', 177
  UNION ALL
  SELECT 'Une planche par destination',
         'Chaque poteau indicateur porte une planche par destination nommée, tournée vers elle, et le nom s''affiche sur la planche ; la lanterne du poteau brille la nuit.',
         'completed', 'monde', 178
  UNION ALL
  SELECT 'Hardes à la mesure des débutants',
         'Un animal attaqué n''appelle plus que ses congénères tout proches, trois au plus : la harde reste dangereuse sans être mortelle d''emblée.',
         'completed', 'gameplay', 179
  UNION ALL
  SELECT 'Quête terminée annoncée',
         'Rendre une quête l''annonce dans le chat, avec l''expérience et l''argent gagnés.',
         'completed', 'ui', 180
  UNION ALL
  SELECT 'Horizon marin et falaises sculptées',
         'La mer reste d''un bleu profond vue du haut des falaises et se prolonge jusqu''à l''horizon ; les falaises de craie ont des anses, des éperons, une arête nette et des éboulis à leur pied.',
         'completed', 'graphismes', 181
) AS v
WHERE NOT EXISTS (SELECT 1 FROM roadmap_items r WHERE r.title = v.title);

COMMIT;

SET FOREIGN_KEY_CHECKS = 1;
