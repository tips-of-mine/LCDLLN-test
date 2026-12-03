-- Migration 0116 — Roadmap items v33 : arbres, camp de l'Oracle, salles instanciées (lore v1.0.146)
--
-- Règle CLAUDE.md « Roadmap publique » : une fonctionnalité visible livrée met à
-- jour la roadmap dans la même PR. Insertion idempotente par titre, sans id imposé.
--  - Les arbres gardent la même forme de près comme de loin.
--  - Le camp de l'Oracle : huit portes, menhirs géants, salle de 200 m et son bassin.
--  - Salles instanciées : chaque groupe affronte la salle des Échos dans sa propre salle.
-- Réversible : DELETE FROM roadmap_items WHERE title IN ('Des arbres qui gardent leur forme',
--   'Le camp de l''Oracle et sa grande salle', 'Des salles rien qu''à votre groupe');

SET NAMES utf8mb4;
SET FOREIGN_KEY_CHECKS = 0;

START TRANSACTION;

INSERT INTO roadmap_items (title, description, status, category, display_order)
SELECT v.title, v.description, v.status, v.category, v.display_order
FROM (
  SELECT 'Des arbres qui gardent leur forme' AS title,
         'Un arbre ne change plus de forme quand on s''en approche ou qu''on s''en éloigne : de près comme de loin, il garde la même silhouette.' AS description,
         'completed' AS status, 'graphismes' AS category, 94 AS display_order
  UNION ALL
  SELECT 'Le camp de l''Oracle et sa grande salle',
         'Le rocher de l''Oracle retrouve ses huit portes (deux seulement s''ouvrent), une vingtaine de menhirs géants se dressent entre les tentes, et la grande porte mène, par un couloir de cristal et un grand escalier, à une salle de 200 m autour d''un vaste bassin.',
         'completed', 'monde', 95
  UNION ALL
  SELECT 'Des salles rien qu''à votre groupe',
         'Certaines portes mènent à une salle de quête ou de raid réservée à votre groupe : chaque groupe y joue sa propre partie. Première salle : la salle des Échos, derrière la porte est de l''Oracle.',
         'completed', 'gameplay', 96
) AS v
WHERE NOT EXISTS (SELECT 1 FROM roadmap_items r WHERE r.title = v.title);

COMMIT;

SET FOREIGN_KEY_CHECKS = 1;
