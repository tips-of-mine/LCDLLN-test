-- Migration 0132 — Roadmap items v45 : escorte et infiltration (lot 3 bis de l'atelier
-- « quêtes, donjons, raids » ; docs/world/QUETES.md §13, LORE_BD §16.80).
--
-- Règle CLAUDE.md « Roadmap publique » : insertion idempotente par titre.
-- Réversible : DELETE FROM roadmap_items WHERE title = 'Quêtes : escortes et infiltrations';

SET NAMES utf8mb4;
SET FOREIGN_KEY_CHECKS = 0;

START TRANSACTION;

INSERT INTO roadmap_items (title, description, status, category, display_order)
SELECT v.title, v.description, v.status, v.category, v.display_order
FROM (
  SELECT 'Quêtes : escortes et infiltrations' AS title,
         'Deux nouveaux genres de quêtes. Escorter : un personnage suit sa route, s''arrête si vous vous éloignez, et peut tomber sous les coups d''une embuscade — à vous de le protéger. S''infiltrer : les gardes ne voient que devant eux, et moins loin si vous avancez accroupi ; une jauge vous prévient quand un garde vous regarde. Repéré, tout n''est pas perdu : faites taire le garde avant qu''il ne donne l''alarme. Une escorte ou une infiltration manquée se retente dix minutes plus tard. Deux épreuves à essayer chez le Maître des épreuves, au camp de l''Oracle : « Le pas du pèlerin » et « L''ombre de l''enclos ».' AS description,
         'completed' AS status, 'gameplay' AS category, 109 AS display_order
) AS v
WHERE NOT EXISTS (SELECT 1 FROM roadmap_items r WHERE r.title = v.title);

COMMIT;

SET FOREIGN_KEY_CHECKS = 1;
