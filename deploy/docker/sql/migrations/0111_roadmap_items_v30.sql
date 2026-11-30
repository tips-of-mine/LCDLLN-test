-- Migration 0111 — Roadmap items v30 : premier téléchargement plus léger
--
-- Règle CLAUDE.md « Roadmap publique » : une fonctionnalité visible livrée met à
-- jour la roadmap dans la même PR. Insertion idempotente par titre, sans id imposé.
--  - Nouveau codec de compression des cartes du terrain : l'installation complète
--    du jeu passe d'environ 28 Go à environ 18 Go à télécharger.
-- Réversible : DELETE FROM roadmap_items WHERE title = 'Un premier téléchargement plus léger';

SET NAMES utf8mb4;
SET FOREIGN_KEY_CHECKS = 0;

START TRANSACTION;

INSERT INTO roadmap_items (title, description, status, category, display_order)
SELECT v.title, v.description, v.status, v.category, v.display_order
FROM (
  SELECT 'Un premier téléchargement plus léger' AS title,
         'Les cartes du terrain (relief, textures du sol, herbe, forêts) sont désormais compressées avec un format conçu pour elles : l''installation complète du jeu demande environ 18 Go de téléchargement au lieu de 28. Les joueurs déjà installés n''ont rien à retélécharger.' AS description,
         'completed' AS status, 'infrastructure' AS category, 91 AS display_order
) AS v
WHERE NOT EXISTS (SELECT 1 FROM roadmap_items r WHERE r.title = v.title);

COMMIT;

SET FOREIGN_KEY_CHECKS = 1;
