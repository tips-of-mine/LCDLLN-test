-- Migration 0124 — Roadmap items v38 : la Lune, base de la Lune Noire, et l'arche de la Tour Carrée
--
-- Règle CLAUDE.md « Roadmap publique » : insertion idempotente par titre.
-- Réversible : DELETE FROM roadmap_items WHERE title IN ('La Lune, base de la Lune Noire',
--   'L''arche de la Tour Carrée', 'Transition entre les cartes');

SET NAMES utf8mb4;
SET FOREIGN_KEY_CHECKS = 0;

START TRANSACTION;

INSERT INTO roadmap_items (title, description, status, category, display_order)
SELECT v.title, v.description, v.status, v.category, v.display_order
FROM (
  SELECT 'La Lune, base de la Lune Noire' AS title,
         'Une nouvelle carte : la Lune. Au fond d''une immense cuvette se dresse le Palais de la Lune Noire, avec sa cité, son donjon du trône, ses serres et ses légions, sous une Terre bleue immobile dans le ciel. Les personnages de la Lune Noire y commencent leur aventure, entre champs de cratères, mers de poussière et nids de vers.' AS description,
         'completed' AS status, 'world' AS category, 101 AS display_order
  UNION ALL
  SELECT 'L''arche de la Tour Carrée',
         'Au cœur de la Tour Carrée, une arche aux flammes vertes mène à la Lune. La Lune Noire la franchit librement ; les autres doivent préparer « L''incursion de la Lune » avec le guetteur de Dhuzvelt, et là-haut, toute la garde leur est hostile.',
         'completed', 'gameplay', 102
  UNION ALL
  SELECT 'Transition entre les cartes',
         'Passer d''une carte à l''autre (Enfers, Lune, salles de quête) se fait désormais dans un court fondu, au lieu d''un changement brutal.',
         'completed', 'graphics', 103
) AS v
WHERE NOT EXISTS (SELECT 1 FROM roadmap_items r WHERE r.title = v.title);

COMMIT;

SET FOREIGN_KEY_CHECKS = 1;
