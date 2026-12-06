#pragma once

// Seconde carte (Les Enfers, docs/world/ENFERS.md) — réseau de portails entre cartes.
//
// Chaque carte en cellules publie `world/<monde>/portals.json` (GÉNÉRÉ par
// tools/world_gen) : ses portails, leur position GLOBALE (repère de la carte),
// leur rayon de déclenchement et le portail APPARIÉ de l'autre carte
// (`link` = "<monde>:<id>"). Les 5 Portes des enfers du continent sont reliées
// une à une aux 5 portails des Enfers.
//
// Règles (décisions du propriétaire) :
//   - toutes les races passent, dans les deux sens, par n'importe quelle porte ;
//   - un joueur MORT ne passe pas ;
//   - déclenchement dans le rayon du portail (~6 m) ;
//   - arrivée décalée (~8 m) du portail apparié, donc HORS de son rayon ;
//   - réarmement : il faut être sorti de tout rayon de portail depuis 5 s avant
//     qu'un portail se déclenche de nouveau (pas d'aller-retour en boucle).
//
// Lore v1.0.148 (décisions du 06/12/2026, docs/world/PORTAILS.md) — arche de la Tour Carrée
// vers la Lune :
//   - conditions FACULTATIVES d'un portail de départ : `free_factions` (factions qui passent
//     toujours) et `requires_quests` (quêtes acceptées, prêtes à rendre ou terminées, exigées
//     des autres) ; sans aucune des deux, le portail est ouvert à tous (Portes des enfers) ;
//     un refus n'est signalé qu'une fois par entrée dans le rayon (`denied_message`) ;
//   - point d'arrivée EXPLICITE facultatif (`arrival_x`, `arrival_z`) : quand on ARRIVE sur
//     ce portail, on est posé là (dans la Tour Carrée, entre l'arche et la porte) au lieu
//     d'être décalé au sud.
//
// Module PUR (Config + WorldCells, aucune dépendance réseau ni ServerApp) :
// testé seul (portal_network_tests). Pas thread-safe : thread de tick du shard.

#include "src/shared/world/WorldCells.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace engine::core { class Config; }

namespace engine::server
{
	/// Un portail d'une carte (une entrée de portals.json).
	struct PortalEndpoint
	{
		std::string id;              ///< identifiant du POI (ex. "poi_porte_1")
		std::string name;            ///< nom affiché (journaux, MJ)
		engine::world::cells::CellMap map = engine::world::cells::CellMap::Royaumes;
		double x = 0.0, y = 0.0, z = 0.0; ///< centre, repère GLOBAL de sa carte (m)
		float radiusMeters = 6.0f;   ///< rayon de déclenchement (m)
		float arrivalOffsetMeters = 8.0f; ///< décalage (m, vers le sud) du point d'arrivée
		/// Portail apparié : carte et identifiant (lien "<monde>:<id>").
		engine::world::cells::CellMap linkMap = engine::world::cells::CellMap::Royaumes;
		std::string linkId;
		/// v1.0.148 — factions de jeu qui franchissent toujours ce portail (ex. "lune_noire").
		std::vector<std::string> freeFactions;
		/// v1.0.148 — quêtes exigées des autres joueurs (toutes : acceptée, prête ou terminée).
		std::vector<std::string> requiredQuests;
		/// v1.0.148 — message système envoyé une fois par entrée dans le rayon en cas de refus.
		std::string deniedMessage;
		/// v1.0.148 — point d'arrivée explicite (repère GLOBAL, m) quand ce portail est la
		/// destination ; faux = arrivée décalée au sud de arrivalOffsetMeters.
		bool hasArrival = false;
		double arrivalX = 0.0, arrivalZ = 0.0;

		/// Vrai si le portail impose une condition (factions ou quêtes).
		bool IsConditional() const { return !freeFactions.empty() || !requiredQuests.empty(); }
	};

	/// Destination d'un passage de portail : point d'arrivée sur l'autre carte.
	struct PortalDestination
	{
		engine::world::cells::CellMap map = engine::world::cells::CellMap::Royaumes;
		double x = 0.0, y = 0.0, z = 0.0; ///< repère GLOBAL de la carte d'arrivée (m)
		std::string fromId;          ///< portail franchi
		std::string toId;            ///< portail d'arrivée
	};

	/// État de passage d'UN joueur (porté par la connexion côté shard).
	struct PortalTravelState
	{
		/// Faux juste après un passage (ou à la connexion) : aucun portail ne se
		/// déclenche tant que le joueur n'est pas resté 5 s hors de tout rayon.
		bool armed = false;
		/// Instant (ms, horloge monotone) de la sortie du dernier rayon ; nullopt
		/// tant que le joueur est encore dans un rayon (ou n'a pas été évalué).
		std::optional<uint64_t> outsideSinceMs;
		/// v1.0.148 — portail refusé dans le rayon duquel le joueur se tient encore (refus
		/// déjà signalé) ; vidé à la sortie du rayon.
		std::string deniedInsideId;
	};

	/// v1.0.148 — issue d'un PortalNetwork::UpdateWithConditions.
	struct PortalUpdateResult
	{
		std::optional<PortalDestination> destination; ///< transfert à faire maintenant
		const PortalEndpoint* denied = nullptr;       ///< refus à signaler (une fois par entrée)
	};

	class PortalNetwork final
	{
	public:
		/// Délai (ms) hors de tout rayon avant réarmement.
		static constexpr uint64_t kRearmDelayMs = 5000u;

		/// Ajoute les portails d'une carte depuis un texte portals.json (carte = champ
		/// "world"). Les portails sans lien valide sont ignorés. v1.0.148 : champs
		/// facultatifs free_factions[], requires_quests[], denied_message, arrival_x/arrival_z. \return false (rien
		/// ajouté) si JSON invalide, schema_version ≠ 1 ou monde inconnu.
		bool AddFromText(std::string_view json, std::string& outError);

		/// Charge `world/<monde>/portals.json` de chaque carte du registre depuis
		/// `paths.content` (remplace le contenu). Un fichier absent n'est pas une
		/// erreur (pas de portail sur cette carte) : il est cité dans \p outWarning.
		/// \return false si un fichier présent est invalide (table vide alors).
		bool LoadForCellWorld(const engine::core::Config& config, std::string& outError, std::string& outWarning);

		/// Oublie tous les portails.
		void Clear() { m_portals.clear(); }
		/// Nombre de portails chargés (toutes cartes).
		size_t Count() const { return m_portals.size(); }
		/// Nombre de portails dont le portail apparié est chargé (passage possible).
		size_t LinkedCount() const;
		/// Tous les portails chargés (annuaire MJ, journaux).
		const std::vector<PortalEndpoint>& All() const { return m_portals; }

		/// Portail \p id de la carte \p map, ou nullptr.
		const PortalEndpoint* Find(engine::world::cells::CellMap map, std::string_view id) const;
		/// Portail de la carte \p map dont le rayon contient le point (x, z), ou nullptr.
		const PortalEndpoint* PortalAt(engine::world::cells::CellMap map, double x, double z) const;
		/// Point d'arrivée quand on franchit \p from (portail apparié + décalage), ou
		/// nullopt si l'apparié n'est pas chargé.
		std::optional<PortalDestination> DestinationOf(const PortalEndpoint& from) const;

		/// À chaque position acceptée d'un joueur : réarmement (5 s hors de tout
		/// rayon), puis déclenchement si le joueur, vivant et armé, est dans le rayon
		/// d'un portail relié. Effet de bord : \p state (désarmé après un passage).
		/// \param map carte du joueur ; \param x, z position GLOBALE (m) ;
		/// \param alive faux pour un joueur mort (jamais de passage) ;
		/// \param nowMs horloge monotone (ms).
		/// \return la destination si le joueur doit être transféré maintenant.
		std::optional<PortalDestination> Update(PortalTravelState& state, engine::world::cells::CellMap map,
			double x, double z, bool alive, uint64_t nowMs) const;

		/// v1.0.148 — comme Update, avec les conditions du portail : \p factionId est la faction
		/// de jeu du joueur, \p questSatisfied dit si une quête est acceptée, prête à rendre ou
		/// terminée (nul = aucune). Un refus est rendu une seule fois par entrée dans le rayon
		/// (le joueur reste armé : il passe dès qu'il remplit les conditions et y revient).
		PortalUpdateResult UpdateWithConditions(PortalTravelState& state, engine::world::cells::CellMap map,
			double x, double z, bool alive, uint64_t nowMs, std::string_view factionId,
			const std::function<bool(std::string_view)>& questSatisfied) const;

		/// v1.0.148 — vrai si un joueur de faction \p factionId remplit les conditions de \p p.
		static bool ConditionsMet(const PortalEndpoint& p, std::string_view factionId,
			const std::function<bool(std::string_view)>& questSatisfied);

		/// Désarme \p state (après un passage, une connexion ou un téléport MJ).
		static void Disarm(PortalTravelState& state)
		{
			state.armed = false;
			state.outsideSinceMs.reset();
			state.deniedInsideId.clear();
		}

	private:
		std::vector<PortalEndpoint> m_portals;
	};
}
