-- Migration 0109 — Roadmap items v28 : launcher en service, mises à jour par blocs
--
-- Règle CLAUDE.md « Roadmap publique » : une fonctionnalité visible livrée met à
-- jour la roadmap dans la même PR. Insertion idempotente par titre, sans id imposé ;
-- changement de statut gardé par l'ancien statut (une modification faite depuis
-- /admin/roadmap n'est jamais écrasée).
--  - Le launcher est en service (canaux test et live publiés le 29/11/2026) :
--    « en cours » → « livré ».
--  - Nouveau : les mises à jour ne téléchargent plus que les parties modifiées des
--    gros fichiers.
-- Réversible : UPDATE roadmap_items SET status = 'in_progress' WHERE title = 'Un launcher pour installer et mettre à jour le jeu';
--   DELETE FROM roadmap_items WHERE title = 'Des mises à jour plus légères';

SET NAMES utf8mb4;
SET FOREIGN_KEY_CHECKS = 0;

START TRANSACTION;

UPDATE roadmap_items
SET status = 'completed'
WHERE title = 'Un launcher pour installer et mettre à jour le jeu'
  AND status = 'in_progress';

INSERT INTO roadmap_items (title, description, status, category, display_order)
SELECT v.title, v.description, v.status, v.category, v.display_order
FROM (
  SELECT 'Des mises à jour plus légères' AS title,
         'Quand une mise à jour ne modifie qu''une petite partie d''un gros fichier (une route redessinée sur la carte, un modèle retouché), le launcher ne télécharge plus que les morceaux qui ont changé et réutilise le reste du fichier déjà installé. Chaque morceau, puis le fichier complet, sont vérifiés avant d''être installés.' AS description,
         'completed' AS status, 'infrastructure' AS category, 90 AS display_order
) AS v
WHERE NOT EXISTS (SELECT 1 FROM roadmap_items r WHERE r.title = v.title);

COMMIT;

SET FOREIGN_KEY_CHECKS = 1;
