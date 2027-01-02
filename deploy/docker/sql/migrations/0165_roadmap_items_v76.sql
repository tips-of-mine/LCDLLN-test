-- Migration 0165 — Roadmap items v76 : METEO.4, CMB-11, gardes et SND-07 (livrés).
--
-- Règle CLAUDE.md « Roadmap publique » : insertion idempotente par titre, sans id imposé.
-- Réversible : DELETE FROM roadmap_items WHERE title IN ('De vraies tempêtes de sable', 'Voleur de poules !', 'La garde accourt');

SET NAMES utf8mb4;
SET FOREIGN_KEY_CHECKS = 0;

START TRANSACTION;

INSERT INTO roadmap_items (title, description, status, category, display_order)
SELECT v.title, v.description, v.status, v.category, v.display_order
FROM (
  SELECT 'De vraies tempêtes de sable' AS title,
         'Des rideaux de poussière traversent le désert et des filets de sable courent sur le sol. La brume des lacs de forêt devient une nappe continue, et les oiseaux se taisent la nuit.' AS description,
         'completed' AS status, 'monde' AS category, 212 AS display_order
  UNION ALL
  SELECT 'Voleur de poules !',
         'Une poule donne un poulet cru, à rôtir près d''un feu pour reprendre des forces. Mais elle a un propriétaire : dès la deuxième, il crie au voleur et appelle la garde.',
         'completed', 'gameplay', 213
  UNION ALL
  SELECT 'La garde accourt',
         'Les habitants agressés fuient vers la garde, qui entend leurs appels de bien plus loin. Elle menace d''abord, puis frappe si l''on insiste.',
         'completed', 'gameplay', 214
) AS v
WHERE NOT EXISTS (SELECT 1 FROM roadmap_items r WHERE r.title = v.title);

COMMIT;

SET FOREIGN_KEY_CHECKS = 1;
