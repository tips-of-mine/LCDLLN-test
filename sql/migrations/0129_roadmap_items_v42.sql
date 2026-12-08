-- Migration 0129 — Roadmap items v42 : nouvelles sortes de quêtes et Champ des épreuves du camp
-- de l'Oracle (lot 3 de l'atelier du propriétaire du 07/12/2026 : docs/world/QUETES.md).
--
-- Règle CLAUDE.md « Roadmap publique » : insertion idempotente par titre.
-- Réversible : DELETE FROM roadmap_items WHERE title IN
--   ('Des quêtes plus variées', 'Le Champ des épreuves du camp de l''Oracle',
--    'Quêtes d''escorte et d''infiltration');

SET NAMES utf8mb4;
SET FOREIGN_KEY_CHECKS = 0;

START TRANSACTION;

INSERT INTO roadmap_items (title, description, status, category, display_order)
SELECT v.title, v.description, v.status, v.category, v.display_order
FROM (
  SELECT 'Des quêtes plus variées' AS title,
         'Les quêtes ne se limitent plus à tuer, ramasser et parler : explorer un lieu, examiner des indices, libérer un prisonnier, actionner un levier, livrer des objets, courir contre la montre, survivre dans une zone, défendre une position contre des vagues. Certaines sont réservées à une faction ou à un niveau : le PNJ vous dit pourquoi. Une quête peut échouer, et vous pouvez en abandonner une depuis votre journal. Aider votre groupe sur une quête que vous avez déjà terminée rapporte une part d''expérience.' AS description,
         'completed' AS status, 'gameplay' AS category, 106 AS display_order
  UNION ALL
  SELECT 'Le Champ des épreuves du camp de l''Oracle',
         'Sur la plaine du camp de l''Oracle, au-delà des tentes, le Maître des épreuves vous attend : neuf quêtes pour faire le tour du champ, mener une enquête, porter des potions au veilleur, courir jusqu''au fanion, tenir quarante secondes dans la fosse aux scorpions ou défendre l''autel à plusieurs. Attention : la course, la fosse et l''autel ne se tentent qu''une fois.',
         'completed', 'gameplay', 107
  UNION ALL
  SELECT 'Quêtes d''escorte et d''infiltration',
         'Accompagner un personnage ou un convoi jusqu''à destination, et entrer dans un lieu sans se faire repérer par ses gardes.',
         'planned', 'gameplay', 108
) AS v
WHERE NOT EXISTS (SELECT 1 FROM roadmap_items r WHERE r.title = v.title);

COMMIT;

SET FOREIGN_KEY_CHECKS = 1;
