#pragma once

// Boîte à outils (décisions du propriétaire du 07/12/2026) — OBJETS À DEUX ÉTATS :
// levier, herse ou porte, trappe, coffre à butin, et zone de déclenchement.
//
// Un mécanisme est fermé ou ouvert. Son état est tenu par le shard (autorité serveur) et
// vu de tous les joueurs présents (message MechanismState, src/shared/network/ServerProtocol.h).
// Le fichier `world/<monde>/mechanisms.json` est GÉNÉRÉ par tools/world_gen (boîte à
// outils : PlaceLever, PlaceGate, PlaceTrapdoor, PlaceLootChest, PlaceTriggerZone) et lu
// par le shard ; le client lit les mêmes objets dans le zone.json de la cellule
// (`world.interactables.<i>.mechanism`) pour les afficher et proposer la touche d'interaction.
//
// Règles :
//   - levier  : le joueur l'actionne ; il s'ouvre (course du bras) et ouvre chaque
//               mécanisme de `opens` (herse, trappe, porte secrète) ;
//   - herse / porte (gate), trappe (trapdoor) : sans levier ni suite, le joueur l'ouvre
//               lui-même ; sinon seul le levier (ou la suite) l'ouvre. Ouvert, il rend
//               franchissables les passages qui l'exigent (DoorPassage::requiresMechanism :
//               passage vers l'autre côté de la herse, vers l'étage du dessous d'une trappe) ;
//   - suite (énigme) : une herse peut exiger des leviers actionnés DANS L'ORDRE
//               (`sequence`). Un levier actionné hors de son tour referme toute la suite ;
//   - coffre  : s'ouvre une fois ; le shard donne le butin de la table `loot_source`
//               (game/data/loot/loot_tables.txt). Petit coffre (`loot_share` absent ou
//               "personal") : à chacun le sien. Gros coffre ("roll") : en groupe, tirage
//               besoin / envie / passe (décision du propriétaire du 08/12/2026) ;
//   - zone    : s'« ouvre » seule quand un joueur vivant entre dans son rayon (une fois).
//
// Chaque ouverture peut signaler un événement (`event`) à la carte instanciée du joueur
// (InstanceDirectory::ReportEvent : objectif compté, départ d'une minuterie).
//
// Portée de l'état : un jeu d'états (MechanismStates) par exemplaire de carte instanciée
// (remis à zéro à chaque nouvel exemplaire), et un pour le monde persistant, où un
// mécanisme se referme seul après `reset_seconds` (0 = jamais).
//
// Module PUR (Config + WorldCells, aucune dépendance réseau ni ServerApp) : testé seul
// (mechanisms_tests). Pas thread-safe : thread de tick du shard.

#include "src/shared/world/WorldCells.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace engine::core { class Config; }

namespace engine::server
{
	/// Nature d'un mécanisme (valeurs stables : écrites dans mechanisms.json en toutes lettres).
	enum class MechanismKind : uint8_t
	{
		Lever = 0,    ///< "lever"    : levier actionné par le joueur
		Gate = 1,     ///< "gate"     : herse, grille ou porte
		Trapdoor = 2, ///< "trapdoor" : trappe au sol
		Chest = 3,    ///< "chest"    : coffre à butin
		Zone = 4,     ///< "zone"     : déclencheur de proximité, invisible
	};

	/// Un mécanisme d'une carte (une entrée de mechanisms.json).
	struct MechanismDef
	{
		std::string id;    ///< identifiant stable, unique dans sa carte (ex. "salle_echos_levier_alcove")
		std::string name;  ///< nom affiché (journaux, messages)
		engine::world::cells::CellMap map = engine::world::cells::CellMap::Royaumes;
		MechanismKind kind = MechanismKind::Lever;
		double x = 0.0, y = 0.0, z = 0.0; ///< position, repère GLOBAL de la carte (m)
		float radiusMeters = 2.5f;        ///< portée d'interaction, ou rayon de la zone (m)
		std::vector<std::string> opens;    ///< levier : mécanismes ouverts avec lui
		std::vector<std::string> sequence; ///< herse / trappe : leviers exigés dans cet ordre
		uint32_t lootSource = 0;           ///< coffre : source de la table de butin (0 = aucun butin)
		/// Coffre, "loot_share": "roll" (GROS coffre) : en groupe, chaque objet est tiré entre
		/// les joueurs présents (besoin / envie / passe, src/shardd/loot/LootRolls.h). Faux
		/// ("personal", défaut, PETIT coffre) : chacun reçoit son propre butin.
		bool lootRoll = false;
		std::string event;                 ///< événement signalé à la carte instanciée à l'ouverture (vide = aucun)
		uint32_t resetSeconds = 0;         ///< monde persistant : refermé après ce délai (s), 0 = jamais
		std::string notice;                ///< message système aux joueurs de la zone à l'ouverture (vide = aucun)
	};

	/// Table des mécanismes de toutes les cartes (immuable après chargement).
	class Mechanisms final
	{
	public:
		/// Plafond de mécanismes par fichier (garde-fou de lecture).
		static constexpr int64_t kMaxPerFile = 4096;

		/// Ajoute les mécanismes d'une carte depuis un texte mechanisms.json (carte = champ
		/// "world"). Une entrée sans identifiant, de nature inconnue ou à coordonnées
		/// invalides est ignorée ; un identifiant déjà connu de la carte est remplacé.
		/// \return false (rien ajouté) si JSON invalide, schema_version ≠ 1 ou monde inconnu.
		bool AddFromText(std::string_view json, std::string& outError);

		/// Charge `world/<monde>/mechanisms.json` de chaque carte depuis `paths.content`
		/// (remplace le contenu). Un fichier absent n'est pas une erreur (cité dans
		/// \p outWarning). \return false si un fichier présent est invalide (table vide).
		bool LoadForCellWorld(const engine::core::Config& config, std::string& outError, std::string& outWarning);

		void Clear() { m_defs.clear(); }
		size_t Count() const { return m_defs.size(); }
		const std::vector<MechanismDef>& All() const { return m_defs; }
		const MechanismDef& At(size_t index) const { return m_defs[index]; }

		/// Indice du mécanisme \p id de la carte \p map, ou kNone.
		size_t IndexOf(engine::world::cells::CellMap map, std::string_view id) const;
		static constexpr size_t kNone = static_cast<size_t>(-1);

		/// Vrai si un joueur peut actionner lui-même le mécanisme \p index : levier, coffre,
		/// ou herse / trappe qu'aucun levier n'ouvre et sans suite. Une zone ne s'actionne jamais.
		bool IsDirectlyUsable(size_t index) const;

		/// Nom de nature écrit dans le fichier ("lever", "gate", "trapdoor", "chest", "zone").
		static const char* KindName(MechanismKind kind);

	private:
		std::vector<MechanismDef> m_defs;
	};

	/// Issue d'une tentative d'actionner un mécanisme.
	enum class MechanismUseOutcome : uint8_t
	{
		Unknown = 0,       ///< indice invalide
		NotUsable = 1,     ///< commandé par un levier ou une suite, ou zone
		AlreadyOpen = 2,   ///< déjà ouvert : rien ne change
		Opened = 3,        ///< ouvert (et ses cibles avec lui)
		SequenceReset = 4, ///< levier actionné hors de son tour : la suite est refermée
	};

	/// Ce qu'une action (ou un tick) a changé.
	struct MechanismChange
	{
		MechanismUseOutcome outcome = MechanismUseOutcome::Unknown;
		std::vector<size_t> changed;     ///< indices dont l'état a changé (à rediffuser)
		std::vector<std::string> events; ///< événements à signaler à la carte instanciée
		std::vector<size_t> opened;      ///< indices passés à « ouvert » (messages, butin)
	};

	/// États des mécanismes d'UNE portée (un exemplaire de carte instanciée, ou le monde).
	class MechanismStates final
	{
	public:
		/// Vrai si le mécanisme \p index est ouvert.
		bool IsOpen(size_t index) const;

		/// Un joueur actionne le mécanisme \p index (portée et vie du joueur vérifiées par
		/// l'appelant). Ouvre le mécanisme, ses cibles (`opens`) et fait avancer les suites
		/// qui l'attendent. \param nowMs horloge monotone (ms). Effet de bord : états.
		MechanismChange Use(const Mechanisms& defs, size_t index, uint64_t nowMs);

		/// Un joueur vivant est en (x, z) sur la carte \p map : ouvre les zones fermées dont le
		/// rayon contient ce point. Effet de bord : états.
		MechanismChange EnterZones(const Mechanisms& defs, engine::world::cells::CellMap map,
			double x, double z, uint64_t nowMs);

		/// Referme les mécanismes ouverts depuis plus de `reset_seconds` (monde persistant ;
		/// un mécanisme à 0 ne se referme jamais). Effet de bord : états.
		MechanismChange Tick(const Mechanisms& defs, uint64_t nowMs);

		/// Indices ouverts (instantané pour un joueur qui arrive), triés.
		std::vector<size_t> OpenIndices() const;

		bool Empty() const { return m_open.empty() && m_progress.empty(); }

	private:
		struct OpenEntry { size_t index = 0; uint64_t sinceMs = 0; };
		struct Progress { size_t gate = 0; size_t done = 0; };

		bool Open(const Mechanisms& defs, size_t index, uint64_t nowMs, MechanismChange& change);
		void Close(size_t index, MechanismChange& change);
		size_t& ProgressOf(size_t gate);

		std::vector<OpenEntry> m_open;    ///< mécanismes ouverts
		std::vector<Progress> m_progress; ///< avancement des suites (par herse)
	};
}
