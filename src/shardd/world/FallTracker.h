#pragma once

// Chutes des joueurs et défis de saut — v1.0.148 (décisions du propriétaire du 06/12/2026,
// LORE_BD §16.74).
//
// 1. DÉGÂTS DE CHUTE : un joueur qui retombe SUR LA TERRE (sol, toit, quai, palier) après
//    une chute de plus de kSafeFallMeters perd kDamagePerMeterFraction de sa vie maximale par
//    mètre au-delà ; l'EAU amortit toute chute (aucun dégât, quelle que soit la hauteur).
//    Le shard n'a ni terrain ni eau : il suit l'état d'animation rapporté par le client
//    (InputMessage::animationState, déjà transmis) et la position officielle :
//      - Jump / Fall : le joueur est en l'air ; on retient le point le plus haut atteint ;
//      - fin de la chute : Swim* = il est tombé dans l'eau ; tout autre état = il a touché
//        la terre (Land en temps normal) ;
//      - la hauteur de chute est l'écart entre le point le plus haut et la position à
//        l'arrivée ; un téléport (changement d'époque de mouvement) annule la chute en cours.
//    Limite connue (documentée) : un client modifié peut annoncer « nage » pour éviter les
//    dégâts ; le shard ne connaît pas l'eau (comme pour la remontée à la nage, MovementRules).
//
// 2. DÉFIS DE SAUT (world/<monde>/jump_challenges.json, écrit par tools/world_gen ; réservé
//    au serveur) : plongeoir du sommet de Magistrya. Une chute qui PART du plongeoir (point le
//    plus haut à moins de start_radius_m du bout de la planche, au-dessus du sommet - 3 m),
//    qui FINIT À LA NAGE dans le lac (entre le bord du socle et le bord du lac) et qui fait au
//    moins 80 % de la hauteur sommet → lac débloque l'exploit du défi.
//
// Module PUR (Config, aucune dépendance réseau ni ServerApp) : testé seul (fall_tracker_tests).
// Pas thread-safe : thread de tick du shard.

#include "src/shared/core/Config.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace engine::server
{
	/// Hauteur (m) en deçà de laquelle une chute sur la terre est sans dégât.
	inline constexpr float kSafeFallMeters = 10.0f;
	/// Part de la vie maximale perdue par mètre de chute au-delà de kSafeFallMeters
	/// (6 % : une chute de 27 m sur la terre tue un joueur en pleine santé).
	inline constexpr float kDamagePerMeterFraction = 0.06f;

	/// Issue d'une chute.
	enum class FallOutcome : uint8_t
	{
		None,          ///< pas de chute terminée à ce tick (ou chute annulée : téléport, mort)
		LandedGround,  ///< arrivée sur la terre (dégâts éventuels)
		LandedWater,   ///< arrivée dans l'eau (aucun dégât ; défis de saut)
	};

	/// Suivi de chute d'un joueur (un par client connecté).
	struct FallState
	{
		bool airborne = false;    ///< en l'air (Jump / Fall) au dernier échantillon
		uint16_t epoch = 0;       ///< époque de mouvement au départ de la chute
		float peakX = 0.0f, peakY = 0.0f, peakZ = 0.0f; ///< point le plus haut de la chute (m)
	};

	/// Chute terminée à ce tick.
	struct FallResult
	{
		FallOutcome outcome = FallOutcome::None;
		float heightMeters = 0.0f;                     ///< point le plus haut - arrivée (≥ 0)
		float peakX = 0.0f, peakY = 0.0f, peakZ = 0.0f; ///< point le plus haut (départ du saut)
	};

	/// Vrai si \p animState (valeur d'AvatarAnimState) est un état en l'air (Jump, Fall).
	bool IsAirborneAnim(uint8_t animState);
	/// Vrai si \p animState est un état de nage (SwimIdle, SwimForward).
	bool IsSwimAnim(uint8_t animState);

	/// Avance le suivi de chute avec l'échantillon courant (état d'animation, position
	/// officielle, époque de mouvement). \param active joueur vivant, au sol de la carte
	/// (ni à bord d'un bateau, ni en vol de MJ) : sinon le suivi est remis à zéro.
	/// \return la chute terminée à ce tick, s'il y en a une.
	FallResult UpdateFall(FallState& state, bool active, uint8_t animState, float x, float y, float z, uint16_t epoch);

	/// Dégâts (points de vie) d'une chute de \p heightMeters sur la terre pour un joueur de
	/// vie maximale \p maxHealth (0 en deçà de kSafeFallMeters ; au moins 1 au-delà).
	uint32_t FallDamage(float heightMeters, uint32_t maxHealth);

	/// Un défi de saut (plongeoir d'une ville-tour).
	struct JumpChallengeSite
	{
		std::string id;           ///< saut_<ville>
		std::string cityId;
		std::string exploitCode;  ///< code au catalogue `exploits`
		std::string exploitTitle; ///< titre affiché au déblocage
		double centerX = 0.0, centerZ = 0.0; ///< axe de l'aiguille (m, global)
		double summitY = 0.0;     ///< dallage du sommet (m)
		double waterY = 0.0;      ///< surface du lac (m)
		double socleRadiusM = 0.0;
		double lakeRadiusM = 0.0;
		double boardTipX = 0.0, boardTipZ = 0.0; ///< bout du plongeoir (m, global)
		double startRadiusM = 0.0;
	};

	/// Défis de saut d'un monde (jump_challenges.json).
	class JumpChallenges final
	{
	public:
		/// Marge (m) sous le sommet admise pour le départ (saut d'élan, petit dénivelé).
		static constexpr double kStartBelowSummitM = 3.0;
		/// Part minimale de la hauteur sommet → lac à avoir chutée.
		static constexpr double kMinHeightFraction = 0.8;
		/// Tolérance (×) sur le rayon du lac (rive bruitée de ±8 %).
		static constexpr double kLakeRadiusSlack = 1.1;

		/// Ajoute les défis d'un texte jump_challenges.json (schéma 1). Les défis incomplets
		/// (sans code d'exploit, rayons ou altitudes incohérents) sont ignorés.
		/// \return false (rien ajouté) si JSON invalide ou schéma inconnu.
		bool AddFromText(std::string_view json, std::string& outError);
		/// Charge world/<monde>/jump_challenges.json de chaque carte depuis `paths.content`
		/// (remplace le contenu ; un fichier absent n'est pas une erreur).
		bool LoadForCellWorld(const engine::core::Config& config, std::string& outError);

		void Clear() { m_sites.clear(); }
		size_t Count() const { return m_sites.size(); }
		const std::vector<JumpChallengeSite>& All() const { return m_sites; }

		/// Défi réussi par une chute terminée dans l'eau (\p fall : LandedWater) à la position
		/// d'arrivée (\p x, \p z) ; nullptr si aucun.
		const JumpChallengeSite* Match(const FallResult& fall, float x, float z) const;

	private:
		std::vector<JumpChallengeSite> m_sites;
	};
}
