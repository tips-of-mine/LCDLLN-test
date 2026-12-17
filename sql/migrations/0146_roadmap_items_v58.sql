-- Migration 0146 — Roadmap items v58 : corrections de la session de jeu du 17/12/2026 (après-midi, livré).
-- Fumée du puits de l'Oracle visible, ombre entière des personnages, clics dans les fenêtres
-- sans action involontaire du personnage, passants qui ne s'attroupent plus autour des joueurs.
--
-- Règle CLAUDE.md « Roadmap publique » : insertion idempotente par titre, sans id imposé.
-- Réversible : DELETE FROM roadmap_items WHERE title IN (
--   'Fumée du puits de l''Oracle', 'Ombres des personnages', 'Clics dans les fenêtres sans effet sur le personnage', 'Passants qui ne s''attroupent plus');

SET NAMES utf8mb4;
SET FOREIGN_KEY_CHECKS = 0;

START TRANSACTION;

INSERT INTO roadmap_items (title, description, status, category, display_order)
SELECT v.title, v.description, v.status, v.category, v.display_order
FROM (
  SELECT 'Fumée du puits de l''Oracle' AS title,
         'Une fumée translucide monte du grand trou au centre du dais, dans la salle de l''Oracle.' AS description,
         'completed' AS status, 'monde' AS category, 140 AS display_order
  UNION ALL
  SELECT 'Ombres des personnages',
         'L''ombre des personnages au sol est désormais entière : jambes, corps et tête.',
         'completed', 'graphismes', 141
  UNION ALL
  SELECT 'Clics dans les fenêtres sans effet sur le personnage',
         'Valider un achat ou un choix dans une fenêtre ne fait plus frapper votre personnage ni tourner la caméra.',
         'completed', 'ui', 142
  UNION ALL
  SELECT 'Passants qui ne s''attroupent plus',
         'Les habitants vous saluent d''un regard puis reprennent leur chemin : un joueur immobile n''est plus entouré de passants.',
         'completed', 'monde', 143
) AS v
WHERE NOT EXISTS (SELECT 1 FROM roadmap_items r WHERE r.title = v.title);

COMMIT;

SET FOREIGN_KEY_CHECKS = 1;
