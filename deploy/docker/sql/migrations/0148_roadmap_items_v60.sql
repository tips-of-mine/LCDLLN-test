-- Migration 0148 — Roadmap items v60 : corrections du playtest du 17/12/2026 (soir, livré).
-- Fumée animée du puits de l'Oracle, régénération des points de vie, mini-carte vivante,
-- messages de combat et butin en français, pavés patinés, fontaines en eau, ressac de la mer,
-- mer plus vivante, passants qui ne se bloquent plus.
--
-- Règle CLAUDE.md « Roadmap publique » : insertion idempotente par titre, sans id imposé ;
-- mise à jour gardée par l'ancienne description (une modification faite depuis /admin/roadmap
-- n'est pas écrasée).
-- Réversible : DELETE FROM roadmap_items WHERE title IN (
--   'Régénération des points de vie', 'Mini-carte vivante', 'Combat et butin en français',
--   'Pavés des villes patinés', 'Fontaines en eau', 'Ressac de la mer', 'Mer plus vivante',
--   'Passants qui ne se bloquent plus');

SET NAMES utf8mb4;
SET FOREIGN_KEY_CHECKS = 0;

START TRANSACTION;

INSERT INTO roadmap_items (title, description, status, category, display_order)
SELECT v.title, v.description, v.status, v.category, v.display_order
FROM (
  SELECT 'Régénération des points de vie' AS title,
         'Hors combat, vos points de vie remontent d''eux-mêmes en une trentaine de secondes.' AS description,
         'completed' AS status, 'gameplay' AS category, 145 AS display_order
  UNION ALL
  SELECT 'Mini-carte vivante',
         'La mini-carte montre les habitants, les créatures et les autres joueurs autour de vous.',
         'completed', 'ui', 146
  UNION ALL
  SELECT 'Combat et butin en français',
         'Le journal de combat nomme vos adversaires, le butin affiche le nom des objets, et une technique qui ne part pas dit pourquoi (cible, recharge, ressource, portée).',
         'completed', 'ui', 147
  UNION ALL
  SELECT 'Pavés des villes patinés',
         'Les rues et les places des villes sont pavées d''une pierre usée et salie par le temps, la pluie et les passants.',
         'completed', 'graphismes', 148
  UNION ALL
  SELECT 'Fontaines en eau',
         'Les fontaines des places ont retrouvé leur eau, comme les baquets ; les tonneaux ont leur couvercle.',
         'completed', 'monde', 149
  UNION ALL
  SELECT 'Ressac de la mer',
         'Le bruit des vagues a été refait : houle qui se creuse, rouleau qui casse, écume qui court sur le sable et galets qui roulent au retrait.',
         'completed', 'monde', 150
  UNION ALL
  SELECT 'Mer plus vivante',
         'Au large, la mer fonce vers le bleu profond, ses vagues ne sont plus des rayures régulières et elle se fond dans l''horizon.',
         'completed', 'graphismes', 151
  UNION ALL
  SELECT 'Passants qui ne se bloquent plus',
         'Deux habitants qui se croisent s''écartent l''un de l''autre au lieu de marcher sur place ; les créatures ne passent plus au travers des joueurs.',
         'completed', 'monde', 152
) AS v
WHERE NOT EXISTS (SELECT 1 FROM roadmap_items r WHERE r.title = v.title);

UPDATE roadmap_items
SET description = 'Une fumée animée monte du grand trou au centre du dais, dans la salle de l''Oracle : dense au cœur, elle s''élargit en montant et se défait en volutes.'
WHERE title = 'Fumée du puits de l''Oracle'
  AND description IN (
    'Une fumée translucide monte du grand trou au centre du dais, dans la salle de l''Oracle.',
    'Une fumée douce monte du grand trou au centre du dais, dans la salle de l''Oracle : dense au cœur, elle se fond dans l''air sur ses bords.');

COMMIT;

SET FOREIGN_KEY_CHECKS = 1;
