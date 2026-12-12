-- Migration 0137 — Roadmap items v49 : le radar guide vers la quête suivie, et un journal
-- de quêtes repensé (FIX.23 : docs/correctifs/FIX.23_journal_suivi_radar.md).
--
-- Règle CLAUDE.md « Roadmap publique » : insertion idempotente par titre.
-- Réversible : DELETE FROM roadmap_items WHERE title IN
--   ('Le radar vous guide vers votre quête', 'Un journal de quêtes plus lisible');

SET NAMES utf8mb4;
SET FOREIGN_KEY_CHECKS = 0;

START TRANSACTION;

INSERT INTO roadmap_items (title, description, status, category, display_order)
SELECT v.title, v.description, v.status, v.category, v.display_order
FROM (
  SELECT 'Le radar vous guide vers votre quête' AS title,
         'Choisissez une quête dans le journal : le bord du radar s''illumine dans sa direction, d''autant plus large que vous approchez, avec l''icône de la cible et sa distance en mètres. Une quête terminée vous mène en vert jusqu''au personnage à qui la rendre. Dans le rayon du radar, chaque cible a son icône.' AS description,
         'completed' AS status, 'gameplay' AS category, 116 AS display_order
  UNION ALL
  SELECT 'Un journal de quêtes plus lisible',
         'Le journal et le suivi des quêtes prennent l''allure de parchemins : objectifs cochés, récompenses, minuteur, abandon confirmé. Le suivi montre jusqu''à trois quêtes à la fois, et les conversations avec les personnages ne se coupent plus quand on se tient un peu loin.',
         'completed', 'gameplay', 117
) AS v
WHERE NOT EXISTS (SELECT 1 FROM roadmap_items r WHERE r.title = v.title);

COMMIT;

SET FOREIGN_KEY_CHECKS = 1;
