-- Migration 0149 — Roadmap items v61 : corrections du playtest du 18/12/2026 (livré).
-- Eau des fontaines et des bassins, pierre sculptée patinée, mini-carte (zoom, orientation),
-- fluidité de l'image, saisie du chat, fumée bleutée du puits de l'Oracle.
--
-- Règle CLAUDE.md « Roadmap publique » : insertion idempotente par titre, sans id imposé ;
-- mise à jour gardée par l'ancienne description (une modification faite depuis /admin/roadmap
-- n'est pas écrasée).
-- Réversible : DELETE FROM roadmap_items WHERE title IN (
--   'Eau des fontaines et des bassins', 'Pierre sculptée patinée', 'Mini-carte : zoom et orientation',
--   'Image plus fluide', 'Saisie du chat');

SET NAMES utf8mb4;
SET FOREIGN_KEY_CHECKS = 0;

START TRANSACTION;

INSERT INTO roadmap_items (title, description, status, category, display_order)
SELECT v.title, v.description, v.status, v.category, v.display_order
FROM (
  SELECT 'Eau des fontaines et des bassins' AS title,
         'L''eau des fontaines, des bassins, des puits et des abreuvoirs est transparente : on voit le fond s''assombrir avec la profondeur, de fines rides bougent à la surface et le ciel s''y reflète.' AS description,
         'completed' AS status, 'graphismes' AS category, 153 AS display_order
  UNION ALL
  SELECT 'Pierre sculptée patinée',
         'Fontaines, statues, colonnes et bornes sont taillées dans une pierre patinée par la pluie, avec ses coulures et ses lichens ; les joints des pavés sont en terre sombre.',
         'completed', 'graphismes', 154
  UNION ALL
  SELECT 'Mini-carte : zoom et orientation',
         'Un clic sur la glissière de la mini-carte ou la molette change son échelle (de 200 à 1 000 m) ; la flèche du personnage suit votre regard ; un clic sur la mini-carte ne déclenche plus d''attaque.',
         'completed', 'ui', 155
  UNION ALL
  SELECT 'Image plus fluide',
         'Avec la synchronisation verticale, les déplacements et les animations ne saccadent plus.',
         'completed', 'graphismes', 156
  UNION ALL
  SELECT 'Saisie du chat',
         'Entrée sur une ligne vide referme la saisie du chat : le clavier revient au jeu.',
         'completed', 'ui', 157
) AS v
WHERE NOT EXISTS (SELECT 1 FROM roadmap_items r WHERE r.title = v.title);

UPDATE roadmap_items
SET description = 'Une fumée bleutée et animée monte du grand trou au centre du dais, dans la salle de l''Oracle : dense au cœur, elle s''élargit en montant et se défait en volutes.'
WHERE title = 'Fumée du puits de l''Oracle'
  AND description = 'Une fumée animée monte du grand trou au centre du dais, dans la salle de l''Oracle : dense au cœur, elle s''élargit en montant et se défait en volutes.';

COMMIT;

SET FOREIGN_KEY_CHECKS = 1;
