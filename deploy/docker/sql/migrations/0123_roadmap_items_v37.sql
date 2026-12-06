-- Migration 0123 — Roadmap items v37 : Magistrya (lac, ponton, commerces dans les étages)
-- et dégâts de chute (Lore v1.0.148, décisions du propriétaire du 06/12/2026).
--
-- Règle CLAUDE.md « Roadmap publique » : insertion idempotente par titre. L'exploit du
-- plongeoir est secret : il n'est pas annoncé ici.
-- Réversible : DELETE FROM roadmap_items WHERE title IN ('Magistrya : commerces dans les étages',
--   'Dégâts de chute');

SET NAMES utf8mb4;
SET FOREIGN_KEY_CHECKS = 0;

START TRANSACTION;

INSERT INTO roadmap_items (title, description, status, category, display_order)
SELECT v.title, v.description, v.status, v.category, v.display_order
FROM (
  SELECT 'Magistrya : commerces dans les étages' AS title,
         'Le lac de Magistrya est plus petit et son ponton plus court ; ses garde-corps retiennent les promeneurs. Toutes les boutiques sont maintenant dans la tour, à différents étages (marché en bas, auberge à mi-hauteur, banque, guilde, temple et école de magie sous le palais) ; l''écurie reste sur la rive.' AS description,
         'completed' AS status, 'monde' AS category, 100 AS display_order
  UNION ALL
  SELECT 'Dégâts de chute',
         'Tomber de haut fait mal : au-delà d''une dizaine de mètres, une chute sur le sol coûte de la vie et peut être mortelle. L''eau amortit toutes les chutes.',
         'completed', 'gameplay', 101
) AS v
WHERE NOT EXISTS (SELECT 1 FROM roadmap_items r WHERE r.title = v.title);

COMMIT;

SET FOREIGN_KEY_CHECKS = 1;
