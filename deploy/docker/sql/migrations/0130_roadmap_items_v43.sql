-- Migration 0130 — Roadmap items v43 : petits coffres et gros coffres (décision du
-- propriétaire du 08/12/2026 : docs/world/BOITE_A_OUTILS.md §8, « Petit coffre, gros coffre »).
--
-- Règle CLAUDE.md « Roadmap publique » : insertion idempotente par titre.
-- Réversible : DELETE FROM roadmap_items WHERE title = 'Gros coffres : besoin, envie ou passe';

SET NAMES utf8mb4;
SET FOREIGN_KEY_CHECKS = 0;

START TRANSACTION;

INSERT INTO roadmap_items (title, description, status, category, display_order)
SELECT v.title, v.description, v.status, v.category, v.display_order
FROM (
  SELECT 'Gros coffres : besoin, envie ou passe' AS title,
         'En groupe, les petits coffres donnent à chacun son propre butin. Les gros coffres, eux, mettent chaque objet au tirage : chaque joueur choisit « J''ai besoin », « J''ai envie » ou « Je passe ». Ceux qui ont besoin passent d''abord ; à choix égal, le serveur tire un nombre pour chacun et le plus petit l''emporte. Si personne n''a besoin, ceux qui ont envie sont départagés de la même façon. Seul dans une quête, aucune question : le butin est pour vous.' AS description,
         'completed' AS status, 'gameplay' AS category, 107 AS display_order
) AS v
WHERE NOT EXISTS (SELECT 1 FROM roadmap_items r WHERE r.title = v.title);

COMMIT;

SET FOREIGN_KEY_CHECKS = 1;
