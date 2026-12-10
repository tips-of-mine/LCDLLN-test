-- Migration 0134 — Roadmap items v47 : lits, décors de donjon (lots 4 à 9), kits d'ambiance
-- (crypte, laboratoire, temple, grotte, caserne) et murs invisibles vérifiés par le serveur
-- (boîte à outils : docs/world/BOITE_A_OUTILS.md §4, §5, §7 et §9).
--
-- Règle CLAUDE.md « Roadmap publique » : insertion idempotente par titre.
-- Réversible : DELETE FROM roadmap_items WHERE title IN
--   ('S''allonger dans un lit', 'Grottes, laboratoires et cryptes prennent vie');

SET NAMES utf8mb4;
SET FOREIGN_KEY_CHECKS = 0;

START TRANSACTION;

INSERT INTO roadmap_items (title, description, status, category, display_order)
SELECT v.title, v.description, v.status, v.category, v.display_order
FROM (
  SELECT 'S''allonger dans un lit' AS title,
         'Après les chaises et les bancs, les lits : approchez d''un lit d''auberge, d''une paillasse ou d''un bat-flanc de geôle et appuyez sur E pour vous y allonger. Les autres joueurs vous voient couché. Un lit double accueille deux personnages.' AS description,
         'completed' AS status, 'monde' AS category, 111 AS display_order
  UNION ALL
  SELECT 'Grottes, laboratoires et cryptes prennent vie',
         'Cinquante-cinq nouveaux décors rejoignent le monde : stalactites, champignons géants, vasques, fourneaux d''alchimiste, cuves à spécimen, râteliers d''armes, épaves, gravats… Les couloirs de la salle des Échos deviennent de vraies grottes, le fond secret du Puits cache une crypte, le laboratoire du palais de Magistrya s''équipe, et sur la Lune les camps des légions et les obélisques de prière se garnissent.',
         'completed', 'monde', 112
) AS v
WHERE NOT EXISTS (SELECT 1 FROM roadmap_items r WHERE r.title = v.title);

COMMIT;

SET FOREIGN_KEY_CHECKS = 1;
