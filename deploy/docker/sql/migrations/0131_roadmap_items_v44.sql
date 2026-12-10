-- Migration 0131 — Roadmap items v44 : portes et portails de l'Oracle (retours du
-- propriétaire du 09/12/2026 sur captures en jeu : docs/world/PORTAILS.md, LORE_BD §16.79).
--
-- Règle CLAUDE.md « Roadmap publique » : insertion idempotente par titre.
-- Réversible : DELETE FROM roadmap_items WHERE title = 'Oracle : grande porte ouverte, portails plus lisibles';

SET NAMES utf8mb4;
SET FOREIGN_KEY_CHECKS = 0;

START TRANSACTION;

INSERT INTO roadmap_items (title, description, status, category, display_order)
SELECT v.title, v.description, v.status, v.category, v.display_order
FROM (
  SELECT 'Oracle : grande porte ouverte, portails plus lisibles' AS title,
         'La grande porte du sud-ouest du rocher de l''Oracle est désormais ouverte : on entre à pied dans la salle de l''Oracle, sans portail. Les portails n''ont plus de cercle lumineux au sol, celui de la salle des Échos est posé dans sa porte, et un portail commandé par un levier n''apparaît qu''une fois le levier abaissé. Dans un donjon, le décompte des objectifs quitte le centre de l''écran : il se range à droite, sous le suivi de quêtes, et se replie d''un clic. Le suivi de quêtes affiche enfin le texte de chaque étape.' AS description,
         'completed' AS status, 'gameplay' AS category, 108 AS display_order
) AS v
WHERE NOT EXISTS (SELECT 1 FROM roadmap_items r WHERE r.title = v.title);

COMMIT;

SET FOREIGN_KEY_CHECKS = 1;
