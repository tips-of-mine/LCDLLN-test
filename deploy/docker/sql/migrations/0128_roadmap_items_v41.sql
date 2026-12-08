-- Migration 0128 — Roadmap items v41 : la salle des Échos devient un donjon, et les leviers,
-- herses, trappes et coffres du monde s'actionnent (lot 2 de l'atelier du propriétaire du
-- 07/12/2026 : docs/world/SALLE_DES_ECHOS.md, docs/world/BOITE_A_OUTILS.md §8).
--
-- Règle CLAUDE.md « Roadmap publique » : insertion idempotente par titre.
-- Réversible : DELETE FROM roadmap_items WHERE title IN
--   ('La salle des Échos : un vrai donjon', 'Leviers, herses, trappes et coffres');

SET NAMES utf8mb4;
SET FOREIGN_KEY_CHECKS = 0;

START TRANSACTION;

INSERT INTO roadmap_items (title, description, status, category, display_order)
SELECT v.title, v.description, v.status, v.category, v.display_order
FROM (
  SELECT 'La salle des Échos : un vrai donjon' AS title,
         'Derrière la porte de l''est de l''Oracle, l''Épreuve des Échos n''est plus une seule salle : votre groupe (jusqu''à 5 joueurs) descend du Seuil à l''arène par la salle du Chœur fêlé, le Puits des Questions et les Archives. Trois Voix à faire taire ensemble, un Archiviste protégé par ses porteurs, une énigme de quatre leviers, trois secrets à trouver, deux haltes pour souffler et un raccourci à ouvrir. Le Gardien des Échos se bat désormais en trois temps : dix minutes, à partir de votre entrée dans l''arène, pour interrompre son chant.' AS description,
         'completed' AS status, 'gameplay' AS category, 104 AS display_order
  UNION ALL
  SELECT 'Leviers, herses, trappes et coffres',
         'Les donjons s''animent : un levier lève une herse, une trappe ouvre un passage vers l''étage du dessous, un coffre s''ouvre et donne son butin à chaque membre du groupe. Tout le monde voit le même état, et certaines portes ne cèdent qu''à des leviers abaissés dans le bon ordre.',
         'completed', 'gameplay', 105
) AS v
WHERE NOT EXISTS (SELECT 1 FROM roadmap_items r WHERE r.title = v.title);

COMMIT;

SET FOREIGN_KEY_CHECKS = 1;
