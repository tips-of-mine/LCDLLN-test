-- Migration 0142 — Roadmap items v54 : corrections de la session de jeu du 15/12/2026 (livré).
-- Boutique des marchands, combat au clic, premières quêtes du hameau d'Orhendal, animaux,
-- interface et messages en français, tentes du camp de l'Oracle, végétation et brouillard.
--
-- Règle CLAUDE.md « Roadmap publique » : insertion idempotente par titre, sans id imposé.
-- Réversible : DELETE FROM roadmap_items WHERE title IN (
--   'Boutique des marchands', 'Premières quêtes à Orhendal', 'Animaux sauvages',
--   'Interface et messages en français', 'Camp de l''Oracle et paysages plus lisibles');

SET NAMES utf8mb4;
SET FOREIGN_KEY_CHECKS = 0;

START TRANSACTION;

INSERT INTO roadmap_items (title, description, status, category, display_order)
SELECT v.title, v.description, v.status, v.category, v.display_order
FROM (
  SELECT 'Boutique des marchands' AS title,
         'Parler à un marchand ouvre sa boutique : liste des articles avec leur prix, achat d''un clic, vente en glissant un objet de l''inventaire. Les touches 1 à 9 restent à la barre d''action, et un clic sur une créature la sélectionne et l''attaque.' AS description,
         'completed' AS status, 'gameplay' AS category, 124 AS display_order
  UNION ALL
  SELECT 'Premières quêtes à Orhendal',
         'Le doyen Marn et le capitaine du guet accueillent les nouveaux venus du hameau et leur confient leurs premières missions. Chaque peuple ne se voit plus proposer que ses propres quêtes d''accueil.',
         'completed', 'gameplay', 125
  UNION ALL
  SELECT 'Animaux sauvages',
         'Sangliers, loups et lapins ont enfin une silhouette d''animal au lieu d''un corps humain. Les nains sont à leur taille en attendant leur propre modèle.',
         'completed', 'graphismes', 126
  UNION ALL
  SELECT 'Interface et messages en français',
         'Barre d''action plus lisible (touches 1 à 0, noms qui ne débordent plus), fenêtre de combat avancé déplacée, carte du monde qui montre la ville de départ et les capitales, messages du serveur et noms des créatures en français.',
         'completed', 'ui', 127
  UNION ALL
  SELECT 'Camp de l''Oracle et paysages plus lisibles',
         'On ne traverse plus les tentes du camp de l''Oracle, les arbres ne deviennent plus transparents sans raison, les fleurs des prés sont à taille réelle et la vue de haut n''est plus noyée dans le brouillard.',
         'completed', 'monde', 128
) AS v
WHERE NOT EXISTS (SELECT 1 FROM roadmap_items r WHERE r.title = v.title);

COMMIT;

SET FOREIGN_KEY_CHECKS = 1;
