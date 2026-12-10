-- Migration 0133 — Roadmap items v46 : geôles de Magistrya meublées et décors de rite
-- (boîte à outils, lot C3 et premier kit d'ambiance : docs/world/BOITE_A_OUTILS.md §4 et §9).
--
-- Règle CLAUDE.md « Roadmap publique » : insertion idempotente par titre.
-- Réversible : DELETE FROM roadmap_items WHERE title = 'Les geôles de Magistrya prennent vie';

SET NAMES utf8mb4;
SET FOREIGN_KEY_CHECKS = 0;

START TRANSACTION;

INSERT INTO roadmap_items (title, description, status, category, display_order)
SELECT v.title, v.description, v.status, v.category, v.display_order
FROM (
  SELECT 'Les geôles de Magistrya prennent vie' AS title,
         'Les cinq cellules de la prison de Magistrya sont désormais meublées : bat-flanc, paille, seau, fers, et quelques occupants oubliés depuis longtemps. La grande salle reçoit un poste de question (chevalet, table, vierge de fer, brasero), un carcan et un poteau. Vingt-trois nouveaux décors de rite et de magie rejoignent aussi les donjons à venir : cercle rituel, pierres runiques, orbe, chaudron, idole, bassin de divination, arche runique…' AS description,
         'completed' AS status, 'monde' AS category, 110 AS display_order
) AS v
WHERE NOT EXISTS (SELECT 1 FROM roadmap_items r WHERE r.title = v.title);

COMMIT;

SET FOREIGN_KEY_CHECKS = 1;
