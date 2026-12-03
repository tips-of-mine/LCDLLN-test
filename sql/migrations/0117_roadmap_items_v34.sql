-- Migration 0117 — Roadmap items v34 : groupes visibles d'un serveur à l'autre (lot 3.4)
--
-- Règle CLAUDE.md « Roadmap publique » : insertion idempotente par titre.
-- Réversible : DELETE FROM roadmap_items WHERE title = 'Des groupes qui vous suivent partout';

SET NAMES utf8mb4;
SET FOREIGN_KEY_CHECKS = 0;

START TRANSACTION;

INSERT INTO roadmap_items (title, description, status, category, display_order)
SELECT v.title, v.description, v.status, v.category, v.display_order
FROM (
  SELECT 'Des groupes qui vous suivent partout' AS title,
         'Votre groupe reste uni quand certains de ses membres entrent dans une salle réservée : chacun voit les autres dans ses cadres de groupe, et l''on peut inviter un joueur où qu''il se trouve.' AS description,
         'completed' AS status, 'gameplay' AS category, 97 AS display_order
) AS v
WHERE NOT EXISTS (SELECT 1 FROM roadmap_items r WHERE r.title = v.title);

COMMIT;

SET FOREIGN_KEY_CHECKS = 1;
