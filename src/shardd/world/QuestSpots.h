#pragma once

// Points et objets de quête du monde (lot 3 du 08/12/2026, docs/world/QUETES.md).
//
// Un POINT (`spot`) est un disque du monde que les objectifs « explorer », « survivre » et
// « défendre » visent par `spot:<id>`. Un OBJET (`object`) est un objet du décor que le joueur
// examine ou actionne (touche E), visé par les objectifs « interagir », « enquêter » et
// « sauver » sous `object:<id>` ; contrairement à un objet à deux états (Mechanisms.h), il n'a
// aucun état : chaque joueur peut l'utiliser, autant de fois qu'il veut.
//
// Fichier `world/<monde>/quest_spots.json`, généré par la boîte à outils (PlaceQuestSpot,
// PlaceQuestObject), lu par le shard seul :
//   { "schema_version": 1, "world": "royaumes", "spot_count": 2,
//     "spots": [ { "id": "oracle_belvedere", "kind": "spot", "name": "Belvédère",
//                  "x": 10.0, "y": 300.0, "z": -4.0, "radius_m": 6.0 }, … ] }
//
// Module pur : aucun accès réseau, testé par quest_spots_tests.

#include "src/shared/core/Config.h"
#include "src/shared/world/WorldCells.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace engine::server
{
	/// Nature d'une entrée de quest_spots.json.
	enum class QuestSpotKind : uint8_t
	{
		Spot = 0,   ///< disque à atteindre, où survivre ou à défendre
		Object = 1, ///< objet à examiner ou actionner
	};

	/// Un point ou un objet de quête. Coordonnées GLOBALES de la carte (mètres).
	struct QuestSpotDef
	{
		std::string id;
		std::string name;
		QuestSpotKind kind = QuestSpotKind::Spot;
		engine::world::cells::CellMap map = engine::world::cells::CellMap::Royaumes;
		double x = 0.0;
		double y = 0.0;
		double z = 0.0;
		/// Point : rayon du disque. Objet : portée d'interaction.
		float radiusMeters = 3.0f;
	};

	/// Table des points et objets de quête de toutes les cartes (immuable après chargement).
	class QuestSpots final
	{
	public:
		/// Plafond d'entrées par fichier (garde-fou de lecture).
		static constexpr int64_t kMaxPerFile = 4096;
		/// Marge (m) ajoutée à la portée d'un objet : le client et le shard n'ont pas la même
		/// position du joueur à l'instant de l'appui.
		static constexpr double kObjectReachMarginM = 2.0;
		static constexpr size_t kNone = static_cast<size_t>(-1);

		/// Ajoute les entrées d'une carte depuis un texte quest_spots.json (carte = champ
		/// "world"). Une entrée sans identifiant, de nature inconnue ou à coordonnées invalides
		/// est ignorée ; un identifiant déjà connu de la carte est remplacé.
		/// \return false (rien ajouté) si JSON invalide, schema_version ≠ 1 ou monde inconnu.
		bool AddFromText(std::string_view json, std::string& outError);

		/// Charge `world/<monde>/quest_spots.json` de chaque carte depuis `paths.content`
		/// (remplace le contenu). Un fichier absent n'est pas une erreur (cité dans
		/// \p outWarning). \return false si un fichier présent est invalide (table vide).
		bool LoadForCellWorld(const engine::core::Config& config, std::string& outError, std::string& outWarning);

		void Clear() { m_defs.clear(); }
		size_t Count() const { return m_defs.size(); }
		const std::vector<QuestSpotDef>& All() const { return m_defs; }
		const QuestSpotDef& At(size_t index) const { return m_defs[index]; }

		/// Indice de l'entrée \p id de la carte \p map et de nature \p kind, ou kNone.
		size_t IndexOf(engine::world::cells::CellMap map, QuestSpotKind kind, std::string_view id) const;

		/// Vrai si le point (x, z) est dans le disque de l'entrée \p index, élargi de
		/// \p marginM mètres. Faux si l'indice est invalide.
		bool Contains(size_t index, double x, double z, double marginM = 0.0) const;

	private:
		std::vector<QuestSpotDef> m_defs;
	};
}
