#pragma once

// Déroulement d'une escorte de quête (lot 3 bis du 09/12/2026, docs/world/QUETES.md §13).
//
// Décisions du propriétaire (09/12/2026) : le PNJ escorté suit SEUL un trajet fixe et s'arrête
// dès qu'aucun participant n'est près de lui (Q2 a) ; il peut mourir, sa mort fait échouer
// l'escorte (Q1 a). Laissé seul trop longtemps (kAbandonMs), l'escorte est perdue.
//
// Module pur : le shard fournit ce qu'il observe (QuestEscortInput) et applique l'ordre rendu
// (avancer vers un point, attendre, créditer, faire échouer). Testé par quest_escort_tests.

#include <cstddef>
#include <cstdint>

namespace engine::server
{
	/// Ce que le shard observe d'une escorte à un instant.
	struct QuestEscortInput
	{
		uint64_t nowMs = 0;                ///< horloge monotone (ms)
		float npcX = 0.0f;                 ///< position du PNJ escorté (m)
		float npcZ = 0.0f;
		bool npcAlive = true;
		uint32_t participantsNear = 0;     ///< participants vivants à moins de kFollowRadiusM du PNJ
	};

	/// Ordre rendu par QuestEscortRun::Update.
	enum class QuestEscortOrder : uint8_t
	{
		None = 0,
		MoveTo = 1,     ///< marcher vers (targetX, targetZ)
		Hold = 2,       ///< s'arrêter : personne n'est assez près
		Arrived = 3,    ///< bout du trajet atteint : créditer, retirer le PNJ
		Failed = 4,     ///< PNJ mort ou abandonné : faire échouer, retirer le PNJ
	};

	struct QuestEscortStepResult
	{
		QuestEscortOrder order = QuestEscortOrder::None;
		float targetX = 0.0f;
		float targetZ = 0.0f;
		/// Vrai l'unique fois où le point `reachedPoint` vient d'être atteint (embuscades).
		bool pointReached = false;
		size_t reachedPoint = 0;
	};

	/// État d'UNE escorte en cours. Le trajet est fourni à chaque appel (points x, z).
	class QuestEscortRun final
	{
	public:
		/// Rayon (m) dans lequel un participant fait avancer le PNJ.
		static constexpr float kFollowRadiusM = 25.0f;
		/// Distance (m) à laquelle un point de passage est tenu pour atteint.
		static constexpr float kArriveRadiusM = 1.2f;
		/// Durée (ms) sans participant proche au bout de laquelle l'escorte est perdue.
		static constexpr uint64_t kAbandonMs = 90000;

		/// Fait avancer l'escorte. \param xs, zs coordonnées des \p pointCount points du trajet
		/// (≥ 2 ; le PNJ apparaît au point 0). Après Arrived ou Failed, ne rend plus que None.
		QuestEscortStepResult Update(const float* xs, const float* zs, size_t pointCount, const QuestEscortInput& input);

		bool Finished() const { return m_finished; }
		/// Indice du point vers lequel marche le PNJ (1 au départ).
		size_t NextPoint() const { return m_nextPoint; }

	private:
		bool m_finished = false;
		size_t m_nextPoint = 1;
		/// Instant depuis lequel personne n'est près du PNJ ; 0 = quelqu'un est là.
		uint64_t m_aloneSinceMs = 0;
	};
}
