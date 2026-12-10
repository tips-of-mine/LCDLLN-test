-- Migration 0135 — Roadmap items v47 : opérations entre factions (lot 4), donjons en trois
-- difficultés (lot 5), chariot d'escorte (docs/world/OPERATIONS.md, QUETES_DONJONS.md,
-- LORE_BD §16.81).
--
-- Règle CLAUDE.md « Roadmap publique » : insertion idempotente par titre.
-- Réversible : DELETE FROM roadmap_items WHERE title IN ('Opérations entre factions : le reliquaire disputé',
--   'Donjons en trois difficultés', 'Le pèlerin et son chariot');

SET NAMES utf8mb4;
SET FOREIGN_KEY_CHECKS = 0;

START TRANSACTION;

INSERT INTO roadmap_items (title, description, status, category, display_order)
SELECT v.title, v.description, v.status, v.category, v.display_order
FROM (
  SELECT 'Opérations entre factions : le reliquaire disputé' AS title,
         'Un nouveau genre d''événement : l''opération, où plusieurs factions ont chacune leur mission autour d''un même objet, unique. Première opération au camp de l''Oracle, sur la lice au-delà du pré des épreuves : un reliquaire repose au milieu d''un cercle de pierres. La Lumière, la Justice et les Chevaliers-Dragons doivent le porter au cairn de l''Aube ; la Lune Noire, la Légion, le Serpent et les Dzorak au cairn du Crépuscule ; l''Empire, les Elfes et les Nains veulent seulement l''éprouver, soixante secondes entre leurs mains. Le reliquaire échappe à qui le garde trop longtemps : on se relaie, ou on le ramasse là où un autre l''a laissé. Dix minutes au plus, puis l''opération se tient de nouveau cinq minutes plus tard. Missions à prendre chez le Maître des épreuves.' AS description,
         'completed' AS status, 'gameplay' AS category, 111 AS display_order
  UNION ALL
  SELECT 'Donjons en trois difficultés',
         'Un même donjon se joue désormais en difficulté normale, héroïque ou mythique, sans changer de lieu : créatures plus résistantes et plus dangereuses, minuteries plus courtes, davantage de butin et d''expérience, et un exploit par difficulté. Le premier joueur entré fixe la difficulté de l''exemplaire de son groupe (commande /difficulte). La salle des Échos, au camp de l''Oracle, est le premier donjon concerné : héroïque à partir du niveau 22, mythique à partir du niveau 25.',
         'completed', 'gameplay', 112
  UNION ALL
  SELECT 'Le pèlerin et son chariot',
         'L''épreuve d''escorte du camp de l''Oracle gagne son convoi : le pèlerin mène désormais un chariot bâché, qui le suit sur toute la route et s''arrête avec lui. Le jeu sait maintenant montrer des objets qui se déplacent dans le monde, comme ce chariot ou le reliquaire des opérations.',
         'completed', 'gameplay', 113
) AS v
WHERE NOT EXISTS (SELECT 1 FROM roadmap_items r WHERE r.title = v.title);

COMMIT;

SET FOREIGN_KEY_CHECKS = 1;
