-- Migration 0141 — Roadmap items v53 : corrections du playtest du 13/12/2026 (livré).
-- Salle de l'Oracle (sol, puits, fumée, colonnes et torches), artisans dans les villes,
-- interface (touche Échap, fenêtres de dialogue, écran de mort, textes accentués).
--
-- Règle CLAUDE.md « Roadmap publique » : insertion idempotente par titre, sans id imposé.
-- Réversible : DELETE FROM roadmap_items WHERE title IN (
--   'Salle de l''Oracle remaniée', 'Artisans dans les villes et hameaux', 'Interface plus sûre et textes accentués');

SET NAMES utf8mb4;
SET FOREIGN_KEY_CHECKS = 0;

START TRANSACTION;

INSERT INTO roadmap_items (title, description, status, category, display_order)
SELECT v.title, v.description, v.status, v.category, v.display_order
FROM (
  SELECT 'Salle de l''Oracle remaniée' AS title,
         'Le dais se monte à pied, le sol de la salle est plat, le puits central est profond (une chute y est mortelle) et une fumée pâle en monte. La salle est plus sombre, éclairée par des torches sur les colonnes, dont une nouvelle couronne autour du dais.' AS description,
         'completed' AS status, 'monde' AS category, 121 AS display_order
  UNION ALL
  SELECT 'Artisans dans les villes et hameaux',
         'Forgerons, armuriers, maîtres d''armes et apothicaires attendent devant leur boutique, un fossoyeur garde le cimetière et l''aubergiste travaille dans son auberge.',
         'completed', 'monde', 122
  UNION ALL
  SELECT 'Interface plus sûre et textes accentués',
         'La touche Échap ferme la fenêtre ouverte au lieu d''ouvrir le menu pour quitter, plus rien ne passe devant les dialogues, l''écran de mort est lisible et les textes du jeu sont accentués. La touche I ouvre l''inventaire.',
         'completed', 'ui', 123
) AS v
WHERE NOT EXISTS (SELECT 1 FROM roadmap_items r WHERE r.title = v.title);

COMMIT;

SET FOREIGN_KEY_CHECKS = 1;
