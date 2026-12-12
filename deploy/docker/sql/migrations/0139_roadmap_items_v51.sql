-- Migration 0139 — Roadmap items v51 : rendu naturel du moteur (livré le 12/12/2026).
-- Couleurs plus naturelles, ombres douces, reflets, ambiance propre à chaque milieu,
-- feuillage translucide. Documentation : docs/rendu/RENDU_NATUREL.md.
--
-- Règle CLAUDE.md « Roadmap publique » : insertion idempotente par titre.
-- Réversible : DELETE FROM roadmap_items WHERE title IN
--   ('Des couleurs et une lumière plus naturelles', 'Ombres douces, reflets et sols mouillés',
--    'Chaque contrée a sa lumière');

SET NAMES utf8mb4;
SET FOREIGN_KEY_CHECKS = 0;

START TRANSACTION;

INSERT INTO roadmap_items (title, description, status, category, display_order)
SELECT v.title, v.description, v.status, v.category, v.display_order
FROM (
  SELECT 'Des couleurs et une lumière plus naturelles' AS title,
         'Le monde gagne des couleurs plus justes : les feux, la magie et les couchers de soleil gardent leurs teintes au lieu de virer au jaune, les ciels clairs restent bleus, et le feuillage s''illumine à contre-jour quand le soleil le traverse.' AS description,
         'completed' AS status, 'graphismes' AS category, 120 AS display_order
  UNION ALL
  SELECT 'Ombres douces, reflets et sols mouillés',
         'Les ombres sont nettes au pied des arbres et s''adoucissent au loin, les personnages et les objets sont mieux posés au sol, le métal et les dalles polies reflètent le décor, et sous la pluie le sol se mouille et des flaques reflètent le paysage.',
         'completed', 'graphismes', 121
  UNION ALL
  SELECT 'Chaque contrée a sa lumière',
         'Déserts chauds à l''air limpide, forêts aux ombres vertes traversées de rais de lumière, marais brumeux, montagnes à l''air pur, neiges froides, Enfers rougeoyants et Lune glacée : la lumière change en douceur quand vous passez d''une contrée à l''autre.',
         'completed', 'graphismes', 122
) AS v
WHERE NOT EXISTS (SELECT 1 FROM roadmap_items r WHERE r.title = v.title);

COMMIT;

SET FOREIGN_KEY_CHECKS = 1;
