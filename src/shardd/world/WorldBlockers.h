#pragma once
// Boîte à outils (10/12/2026) — murs invisibles vérifiés par le shard.
//
// Les bloqueurs d'une carte (rectangles orientés, world.blockers de zone.json côté client)
// sont aussi écrits par tools/world_gen dans `world/<monde>/blockers.json`, lu par le shard
// seul. Le shard refuse tout déplacement qui ENTRE dans un mur invisible ou le traverse :
// un client modifié ne passe plus à travers. Module pur (aucun réseau, aucune horloge) :
// le branchement est dans ServerApp::HandleInput (src/shardd/app/ServerAppConnection.cpp).
//
// Seuls les murs d'au moins kMinEnforcedHeightM de haut sont vérifiés : un garde-corps bas
// se franchit en sautant, et la hauteur officielle d'un saut peut différer de celle du
// client ; le vérifier créerait des refus à tort. Il reste tenu par le client seul.
// Documentation : docs/world/BOITE_A_OUTILS.md, « Format world.blockers ».

#include "src/shared/core/Config.h"
#include "src/shared/world/WorldCells.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace engine::server
{
	/// Un mur invisible d'une carte (une entrée de blockers.json).
	struct WorldBlocker
	{
		std::string id;                      ///< identifiant (journaux)
		engine::world::cells::CellMap map{}; ///< carte
		double x = 0.0, z = 0.0;             ///< centre du rectangle au sol (GLOBAL, m)
		double axisX = 1.0, axisZ = 0.0;     ///< axe long, unitaire
		double halfAlong = 1.0;              ///< demi-longueur (m)
		double halfThick = 0.15;             ///< demi-épaisseur (m)
		double baseY = 0.0;                  ///< altitude du bas (m)
		double height = 3.0;                 ///< hauteur (m)
	};

	/// Murs invisibles de toutes les cartes, et test de traversée.
	class WorldBlockers
	{
	public:
		/// Plafond de bloqueurs par fichier (garde-fou de lecture).
		static constexpr int64_t kMaxPerFile = 16384;
		/// Hauteur minimale d'un mur vérifié par le shard (m). En dessous : client seul.
		static constexpr double kMinEnforcedHeightM = 2.0;
		/// Marge sous le bas du mur (m) : un personnage dont les pieds sont jusqu'à cette
		/// distance sous le mur le heurte encore (hauteur d'un personnage).
		static constexpr double kBodyHeightM = 2.0;
		static constexpr size_t kNone = static_cast<size_t>(-1);

		/// Ajoute les bloqueurs d'une carte depuis un texte blockers.json (carte = champ
		/// "world"). Une entrée à coordonnées invalides, d'axe nul ou de taille nulle est
		/// ignorée, comme un mur trop bas pour être vérifié.
		/// \return false (rien ajouté) si JSON invalide, schema_version ≠ 1 ou monde inconnu.
		bool AddFromText(std::string_view json, std::string& outError);

		/// Charge `world/<monde>/blockers.json` de chaque carte depuis `paths.content`
		/// (remplace le contenu). Un fichier absent n'est pas une erreur (cité dans
		/// \p outWarning). \return false si un fichier présent est invalide (table vide).
		bool LoadForCellWorld(const engine::core::Config& config, std::string& outError, std::string& outWarning);

		void Clear() { m_blockers.clear(); }
		size_t Count() const { return m_blockers.size(); }
		const WorldBlocker& At(size_t index) const { return m_blockers[index]; }

		/// Premier mur de la carte \p map que le déplacement de (fromX, fromZ) à (toX, toZ)
		/// franchit, à l'altitude \p y des pieds à l'arrivée ; kNone si aucun. Un départ déjà
		/// DANS un mur n'est jamais refusé (réapparition, téléport : on peut en sortir).
		size_t FirstCrossed(engine::world::cells::CellMap map, double fromX, double fromZ,
			double toX, double toZ, double y) const;

	private:
		std::vector<WorldBlocker> m_blockers;
	};
}
