-- Migration 0155 — Roadmap items v67 : corrections du playtest du 21/12/2026 (livré).
-- Halo de soin vert et discret, ciel de jour sans liseré orange, mer plus profonde jusqu'à
-- l'horizon, camp de l'Oracle moins géométrique et visible de loin, colons qui ne traversent
-- plus le rocher, ceintures de 4, 6 et 8 emplacements vérifiées.
--
-- Règle CLAUDE.md « Roadmap publique » : insertion idempotente par titre, sans id imposé.
-- Réversible : DELETE FROM roadmap_items WHERE title IN (
--   'Halo de soin', 'Ciel de midi et mer profonde',
--   'Le camp de l''Oracle à perte de vue', 'Ceintures agrandies');

SET NAMES utf8mb4;
SET FOREIGN_KEY_CHECKS = 0;

START TRANSACTION;

INSERT INTO roadmap_items (title, description, status, category, display_order)
SELECT v.title, v.description, v.status, v.category, v.display_order
FROM (
  SELECT 'Halo de soin' AS title,
         'Boire une potion de soin enveloppe le personnage d''un léger halo vert, des pieds à la tête, au lieu d''un éclat blanc.' AS description,
         'completed' AS status, 'graphismes' AS category, 182 AS display_order
  UNION ALL
  SELECT 'Ciel de midi et mer profonde',
         'Le ciel de jour ne montre plus de trait orange à l''horizon, l''image est un peu moins éblouissante et la mer garde un bleu sombre jusqu''au bout de la vue.',
         'completed', 'graphismes', 183
  UNION ALL
  SELECT 'Le camp de l''Oracle à perte de vue',
         'Les tentes des pèlerins s''alignent en rangées ondulantes et irrégulières, restent visibles de loin, et les colons du camp contournent le rocher de l''Oracle au lieu de le traverser.',
         'completed', 'monde', 184
  UNION ALL
  SELECT 'Ceintures agrandies',
         'Passer d''une ceinture de 4 à 6 puis 8 emplacements ajoute des cases à la barre de ceinture sans rien perdre de ce qu''elle contient.',
         'completed', 'gameplay', 185
) AS v
WHERE NOT EXISTS (SELECT 1 FROM roadmap_items r WHERE r.title = v.title);

COMMIT;

SET FOREIGN_KEY_CHECKS = 1;
