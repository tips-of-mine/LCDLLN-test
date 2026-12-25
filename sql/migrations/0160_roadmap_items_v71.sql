-- Migration 0160 — Roadmap items v71 : retours du playtest du 25/12/2026 (livré). Quêtes de départ
-- d'Orhendal, meneurs des hardes, ardoise de Feyhin, camp de l'Oracle, pont des Neuf Pics, lumière
-- de jour et interface.
--
-- Règle CLAUDE.md « Roadmap publique » : insertion idempotente par titre, sans id imposé.
-- Réversible : DELETE FROM roadmap_items WHERE title IN (
--   'Six nouvelles quêtes autour d''Orhendal', 'Le vieux mâle mène la harde',
--   'Feyhin Lokcthat sous l''ardoise bleue', 'Le Camp de l''Oracle au pied du rocher',
--   'Une lumière de jour plus naturelle', 'Des fenêtres plus lisibles');

SET NAMES utf8mb4;
SET FOREIGN_KEY_CHECKS = 0;

START TRANSACTION;

INSERT INTO roadmap_items (title, description, status, category, display_order)
SELECT v.title, v.description, v.status, v.category, v.display_order
FROM (
  SELECT 'Six nouvelles quêtes autour d''Orhendal' AS title,
         'Sacs perdus, chaudron à remplir, traces à la lisière, ronde du guet et campement suspect : Marn et le capitaine Ysmar Hautvent ont de quoi occuper les nouveaux Chevaliers dès le niveau 1.' AS description,
         'completed' AS status, 'gameplay' AS category, 195 AS display_order
  UNION ALL
  SELECT 'Le vieux mâle mène la harde',
         'Chaque harde de sangliers d''Orhendal a désormais son meneur : plus grand, plus résistant, et porteur d''un meilleur butin.',
         'completed', 'gameplay', 196
  UNION ALL
  SELECT 'Feyhin Lokcthat sous l''ardoise bleue',
         'Pierre grise et toits d''ardoise bleue pour la cité des gladiateurs, dont les hautes maisons se voient maintenant depuis la vallée ; mâts et bannières couronnent l''arène.',
         'completed', 'monde', 197
  UNION ALL
  SELECT 'Le Camp de l''Oracle au pied du rocher',
         'Les tentes viennent se serrer contre le rocher de l''Oracle, les pèlerins veillent autour des feux, et la grande salle retrouve ses parois sculptées et un dais plus proche de la bande dessinée.',
         'completed', 'monde', 198
  UNION ALL
  SELECT 'Une lumière de jour plus naturelle',
         'Couleurs plus franches en plein jour, couchers de soleil sans défaut vus de haut, terres lointaines fondues dans la brume et vents autour du sommet des Neuf Pics, dont le pont se franchit à pied.',
         'completed', 'graphismes', 199
  UNION ALL
  SELECT 'Des fenêtres plus lisibles',
         'Options en parchemin, textes plus foncés, journal de combat qui s''efface, bouton vers les nouveaux messages du chat et touche Échap qui ferme toujours la fenêtre de devant.',
         'completed', 'ui', 200
) AS v
WHERE NOT EXISTS (SELECT 1 FROM roadmap_items r WHERE r.title = v.title);

COMMIT;

SET FOREIGN_KEY_CHECKS = 1;
