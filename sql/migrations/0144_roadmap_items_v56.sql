-- Migration 0144 — Roadmap items v56 : corrections de la session de jeu du 17/12/2026 (livré).
-- Habits des personnages selon leur rôle (gardes, marchands, artisans, prêtres, notables,
-- villageois), passants qui contournent tonneaux et étals, boutique plus lisible et stock à
-- jour après un achat.
--
-- Règle CLAUDE.md « Roadmap publique » : insertion idempotente par titre, sans id imposé.
-- Réversible : DELETE FROM roadmap_items WHERE title IN (
--   'Tenues selon le métier', 'Passants qui contournent le décor', 'Boutique plus lisible');

SET NAMES utf8mb4;
SET FOREIGN_KEY_CHECKS = 0;

START TRANSACTION;

INSERT INTO roadmap_items (title, description, status, category, display_order)
SELECT v.title, v.description, v.status, v.category, v.display_order
FROM (
  SELECT 'Tenues selon le métier' AS title,
         'Gardes en rouge, marchands en bleu, artisans en cuir, prêtres en blanc, notables en pourpre et villageois en lin : on reconnaît d''un coup d''œil le métier des habitants.' AS description,
         'completed' AS status, 'graphismes' AS category, 132 AS display_order
  UNION ALL
  SELECT 'Passants qui contournent le décor',
         'Villageois, gardes et marchands contournent les tonneaux, les caisses et les étals au lieu de passer au travers.',
         'completed', 'gameplay', 133
  UNION ALL
  SELECT 'Boutique plus lisible',
         'Les noms des objets ne chevauchent plus le prix, et le stock restant du marchand baisse dès que vous achetez.',
         'completed', 'ui', 134
) AS v
WHERE NOT EXISTS (SELECT 1 FROM roadmap_items r WHERE r.title = v.title);

COMMIT;

SET FOREIGN_KEY_CHECKS = 1;
