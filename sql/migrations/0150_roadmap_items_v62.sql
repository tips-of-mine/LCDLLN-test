-- Migration 0150 — Roadmap items v62 : corrections du playtest du 18/12/2026 au soir (livré).
-- Quêtes d'Orhendal, revente du butin, journal de combat, fiche du personnage, interface,
-- feux de camp, journée du monde de deux heures.
--
-- Règle CLAUDE.md « Roadmap publique » : insertion idempotente par titre, sans id imposé.
-- Réversible : DELETE FROM roadmap_items WHERE title IN (
--   'Quêtes d''Orhendal', 'Revente du butin', 'Journal de combat en français',
--   'Fiche du personnage', 'Fenêtres et options', 'Feux de camp la nuit', 'Journée du monde de deux heures');

SET NAMES utf8mb4;
SET FOREIGN_KEY_CHECKS = 0;

START TRANSACTION;

INSERT INTO roadmap_items (title, description, status, category, display_order)
SELECT v.title, v.description, v.status, v.category, v.display_order
FROM (
  SELECT 'Quêtes d''Orhendal' AS title,
         'Le doyen Marn répond quand on se tient près de lui, le capitaine du guet s''appelle Ysmar Hautvent et les loups gris de sa quête rôdent à l''ouest du hameau, à quelques centaines de mètres.' AS description,
         'completed' AS status, 'gameplay' AS category, 158 AS display_order
  UNION ALL
  SELECT 'Revente du butin',
         'Chaque marchand rachète le butin de son métier : peaux à l''armurier, défenses, soie et bois de cerf au comptoir des artisans, bourses volées au marchand général. La fiche de l''objet indique où le vendre et à quel prix.',
         'completed', 'gameplay', 159
  UNION ALL
  SELECT 'Journal de combat en français',
         'Le panneau Combat avancé parle français, nomme les créatures et indique la fin du combat ; les récompenses s''affichent en pièces d''or, d''argent et de bronze.',
         'completed', 'ui', 160
  UNION ALL
  SELECT 'Fiche du personnage',
         'La fenêtre du personnage (F1) affiche votre niveau, votre nom, votre classe, votre peuple et votre ordre ; Ctrl+Tab passe d''un onglet à l''autre et les techniques de départ ont leur icône peinte.',
         'completed', 'ui', 161
  UNION ALL
  SELECT 'Fenêtres et options',
         'La fenêtre de butin se referme (bouton, Échap ou seule après quelques secondes), la dernière fenêtre ouverte passe devant, les Options proposent les écrans larges et le triple écran, et la molette fait défiler le chat.',
         'completed', 'ui', 162
  UNION ALL
  SELECT 'Feux de camp la nuit',
         'Les bûchers du camp de l''Oracle flambent la nuit, une lumière douce accompagne votre personnage dans l''obscurité et l''eau des fontaines se voit mieux.',
         'completed', 'graphismes', 163
  UNION ALL
  SELECT 'Journée du monde de deux heures',
         'Une journée complète, du lever au coucher puis à la nuit, dure désormais deux heures réelles.',
         'completed', 'monde', 164
) AS v
WHERE NOT EXISTS (SELECT 1 FROM roadmap_items r WHERE r.title = v.title);

COMMIT;

SET FOREIGN_KEY_CHECKS = 1;
