#pragma once
// ADM.1 — Annuaire des lieux du monde pour les commandes de déplacement (/tp <lieu>,
// /places). Côté shard.
//
// Sources (même monde que world.active_zone) :
//   - `world/<monde>/places.json` (généré par tools/world_gen) : villes, lieux
//     remarquables, régions (centre du rectangle) ;
//   - les villes de départ de start_locations.json (toujours présentes sur un
//     shard « Royaumes ») si places.json manque.
// La recherche ignore la casse et les accents français (« Lhynn » trouve
// « L'hynn », « foret » trouve « Forêt ») : nom exact d'abord, puis identifiant,
// puis début de nom, puis nom contenant le texte.
//
// Lieux secrets (v1.0.110) : `world/<monde>/secret_places.json` (même schéma, clé
// "secret": true, généré par tools/world_gen, JAMAIS livré au client) est ajouté
// après places.json s'il existe ; ces lieux portent `secret = true` et un détail
// préfixé « secret · ».
//
// Seconde carte (Les Enfers) : chaque lieu porte sa carte (champ "world" de
// places.json) ; les lieux des Enfers s'ajoutent à ceux du continent
// (AppendFromContent) et /tp vers l'un d'eux change de carte.
//
// Module pur (Config + FileSystem) : testé par gm_place_directory_tests.

#include "src/shared/world/WorldCells.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace engine::core { class Config; }

namespace engine::server::gm
{
	/// Genre d'un lieu (ordre = priorité à score égal).
	enum class GmPlaceKind : uint8_t
	{
		City = 0,
		Poi = 1,
		Region = 2,
		Start = 3,
	};

	struct GmPlace
	{
		std::string id;
		std::string name;
		std::string detail;      ///< genre affiché (« capitale », « ruine », « région »…).
		GmPlaceKind kind = GmPlaceKind::City;
		float x = 0.0f;          ///< position monde (m).
		float z = 0.0f;
		/// ADM.2 — rectangle d'une région (m) ; faux pour les autres lieux.
		bool hasBounds = false;
		float xMin = 0.0f, xMax = 0.0f, zMin = 0.0f, zMax = 0.0f;
		/// Carte du lieu (Royaumes par défaut ; Enfers pour world/enfers/places.json).
		engine::world::cells::CellMap map = engine::world::cells::CellMap::Royaumes;
		/// v1.0.110 — lieu secret (lu depuis secret_places.json, réservé aux MJ).
		bool secret = false;
		/// 13/12/2026 (playtest ORA-17) — point d'arrivée des téléportations (`tp_x`, `tp_z`
		/// de places.json), quand le centre du lieu n'est pas un sol sûr (Camp de l'Oracle :
		/// centre = trou du dais). Faux : on arrive en (x, z).
		bool hasArrival = false;
		float arrivalX = 0.0f;   ///< position monde d'arrivée (m), si hasArrival.
		float arrivalZ = 0.0f;
		/// Playtest MAG-13 (25/12/2026) — altitude d'arrivée (`tp_y`, centre du joueur, m) d'un lieu
		/// bâti au-dessus du relief (palais au sommet de Magistrya). Faux : arrivée au sol.
		bool hasArrivalY = false;
		float arrivalY = 0.0f;

		/// Point où pose une téléportation vers ce lieu : l'arrivée si elle existe, sinon (x, z).
		float TeleportX() const { return hasArrival ? arrivalX : x; }
		/// \see TeleportX
		float TeleportZ() const { return hasArrival ? arrivalZ : z; }
	};

	/// Texte replié pour la recherche : minuscules ASCII, accents français retirés,
	/// apostrophes, tirets et espaces supprimés (« L'Hynn-Sud » → « lhynnsud »).
	std::string FoldPlaceText(std::string_view text);

	class GmPlaceDirectory final
	{
	public:
		/// Lit places.json depuis le texte (remplace le contenu). \return false si le
		/// JSON est invalide ou ne contient aucun lieu.
		bool LoadFromText(std::string_view json, std::string& outError);

		/// Charge `world/<worldId>/places.json` (paths.content), puis ajoute
		/// `secret_places.json` s'il existe (v1.0.110, absent = normal). \return false si
		/// places.json est absent ou invalide (annuaire vide : seuls les départs restent).
		/// Effet de bord : lecture disque.
		bool LoadFromContent(const engine::core::Config& config, std::string_view worldId, std::string& outError);

		/// Seconde carte — AJOUTE les lieux d'un autre places.json (texte) sans retirer
		/// les existants ; la carte des lieux est celle du champ "world".
		/// \return false (rien ajouté) si le JSON est invalide ou ne contient aucun lieu.
		bool AppendFromText(std::string_view json, std::string& outError);
		/// Seconde carte — AJOUTE les lieux de `world/<worldId>/places.json`, puis ceux de
		/// `secret_places.json` s'il existe (v1.0.110). Effet de bord : lecture disque.
		/// \return false si places.json est absent ou invalide.
		bool AppendFromContent(const engine::core::Config& config, std::string_view worldId, std::string& outError);

		/// Ajoute un lieu (villes de départ, tests).
		void Add(GmPlace place) { m_places.push_back(std::move(place)); }

		/// Lieux correspondant à \p query, du plus pertinent au moins pertinent (au plus
		/// \p maxResults). Vide si aucun.
		std::vector<const GmPlace*> Search(std::string_view query, size_t maxResults = 10u) const;

		/// Tous les lieux dont le nom contient \p filter (vide = tous), triés par nom.
		std::vector<const GmPlace*> List(std::string_view filter) const;

		/// ADM.2 — plus petite région de la carte \p map contenant (\p x, \p z), nullptr si aucune.
		const GmPlace* RegionAt(float x, float z,
			engine::world::cells::CellMap map = engine::world::cells::CellMap::Royaumes) const;

		/// ADM.2 — ville, départ ou lieu remarquable de la carte \p map le plus proche de
		/// (\p x, \p z) (les régions sont ignorées) ; \p outDistance en mètres. nullptr si vide.
		const GmPlace* Nearest(float x, float z, float& outDistance,
			engine::world::cells::CellMap map = engine::world::cells::CellMap::Royaumes) const;

		size_t Size() const { return m_places.size(); }
		bool Empty() const { return m_places.empty(); }

	private:
		/// v1.0.110 — ajoute `world/<worldId>/secret_places.json` s'il existe (lieux
		/// marqués secret). Absent ou invalide : rien ajouté, sans erreur.
		/// Effet de bord : lecture disque.
		void AppendSecretFromContent(const engine::core::Config& config, std::string_view worldId);

		std::vector<GmPlace> m_places;
	};
}
