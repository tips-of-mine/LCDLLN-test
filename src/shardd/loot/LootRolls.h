#pragma once
// Tirage du butin des GROS coffres en groupe (décision du propriétaire du 08/12/2026).
//
// Règle :
//   - chaque joueur présent choisit, pour chaque objet du coffre : « J'ai besoin »,
//     « J'ai envie » ou « Je passe » ;
//   - la priorité va à ceux qui ont BESOIN. S'ils sont plusieurs, le serveur tire un
//     nombre de 1 à 100 pour chacun : le PLUS PETIT nombre l'emporte ;
//   - si personne n'a besoin, ceux qui ont ENVIE deviennent prioritaires, départagés par
//     le même tirage ;
//   - si tout le monde passe, personne ne reçoit l'objet ;
//   - un joueur qui ne répond pas avant l'échéance, ou qui quitte la partie, passe.
//
// Un tirage (LootRollSession) porte sur UNE pile d'objets et se résout dès que tous ont
// répondu, ou à l'échéance. Les petits coffres et les quêtes jouées seul ne passent pas par
// ici : le butin y est personnel (ServerApp::ApplyMechanismChange).
//
// Module PUR (aucune dépendance réseau ni ServerApp) : testé seul (loot_rolls_tests).
// Pas thread-safe : thread de tick du shard.
#include "src/shared/network/ReplicationTypes.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <vector>

namespace engine::server
{
	/// Choix d'un joueur. Valeurs du fil (LootRollResult, TalkRequest « lootroll: ») et de
	/// la fenêtre du client (src/client/loot/LootRollUi.h) : ne pas renuméroter.
	enum class LootRollChoice : uint8_t
	{
		Pass = 0,  ///< « Je passe »
		Greed = 1, ///< « J'ai envie »
		Need = 2,  ///< « J'ai besoin »
	};

	/// Réponse (ou absence de réponse) d'un joueur à un tirage.
	struct LootRollBid
	{
		uint32_t clientId = 0;
		bool answered = false;
		LootRollChoice choice = LootRollChoice::Pass;
	};

	/// Un tirage en cours : une pile d'objets proposée aux joueurs d'un exemplaire.
	struct LootRollSession
	{
		uint64_t rollId = 0;
		uint32_t instanceId = 0;      ///< exemplaire de carte instanciée du coffre
		ItemStack item{};
		uint64_t deadlineMs = 0;      ///< horloge monotone (ms) : au-delà, les muets passent
		std::vector<LootRollBid> bids; ///< un par joueur présent à l'ouverture
	};

	/// Résultat d'un tirage résolu.
	struct LootRollOutcome
	{
		uint64_t rollId = 0;
		uint32_t instanceId = 0;
		ItemStack item{};
		uint32_t winnerClientId = 0; ///< 0 : personne (tout le monde a passé)
		LootRollChoice winnerChoice = LootRollChoice::Pass;
		uint8_t winnerDraw = 0;      ///< nombre tiré par le gagnant (1..100), 0 si personne
		std::vector<uint32_t> participants; ///< joueurs à prévenir du résultat
	};

	/// Issue d'une réponse de joueur.
	enum class LootRollChoiceResult : uint8_t
	{
		Accepted = 0,
		UnknownRoll = 1,     ///< tirage inconnu ou déjà résolu
		NotEligible = 2,     ///< le joueur n'était pas présent à l'ouverture du coffre
		AlreadyAnswered = 3, ///< un choix ne se change pas
		InvalidChoice = 4,   ///< valeur hors Pass / Greed / Need
	};

	/// Tirages en cours du shard.
	class LootRolls final
	{
	public:
		/// Tirage d'un nombre de 1 à 100 (fourni par l'appelant : générateur du shard, ou
		/// suite fixe dans les tests).
		using DrawFn = std::function<uint32_t()>;

		/// Durée de réponse par défaut (s).
		static constexpr uint32_t kDefaultDurationSec = 60u;
		/// Plafond de tirages simultanés (garde-fou mémoire) : au-delà, Open refuse.
		static constexpr size_t kMaxSessions = 256u;

		/// Ouvre un tirage pour \p item entre les joueurs \p eligible (identifiants de
		/// connexion, doublons ignorés). \return l'identifiant du tirage, ou 0 si refusé
		/// (liste vide, quantité nulle, plafond atteint). Effet de bord : un tirage de plus.
		uint64_t Open(uint32_t instanceId, const ItemStack& item, const std::vector<uint32_t>& eligible,
			uint64_t nowMs, uint32_t durationSec = kDefaultDurationSec);

		/// Enregistre le choix \p choice (0 passe, 1 envie, 2 besoin) du joueur \p clientId.
		LootRollChoiceResult Choose(uint64_t rollId, uint32_t clientId, uint8_t choice);

		/// Le joueur \p clientId quitte la partie : il passe sur tous ses tirages en attente.
		void Forfeit(uint32_t clientId);

		/// Fait passer, sur chaque tirage, les joueurs que \p present ne reconnaît plus
		/// (déconnectés, ou sortis de l'exemplaire du coffre). À appeler avant Resolve.
		void ForfeitAbsent(const std::function<bool(uint32_t clientId, uint32_t instanceId)>& present);

		/// Résout et retire les tirages où tous ont répondu, ou échus à \p nowMs.
		/// \param draw tirage 1..100 ; une valeur hors plage est ramenée dans la plage.
		std::vector<LootRollOutcome> Resolve(uint64_t nowMs, const DrawFn& draw);

		/// Tirage en cours \p rollId, ou nullptr.
		const LootRollSession* Find(uint64_t rollId) const;
		size_t PendingCount() const { return m_sessions.size(); }

	private:
		static LootRollOutcome Decide(const LootRollSession& session, const DrawFn& draw);

		std::vector<LootRollSession> m_sessions;
		uint64_t m_nextRollId = 1;
	};
}
