#pragma once

// Déroulement d'une défense de quête (lot 3 du 08/12/2026, docs/world/QUETES.md).
//
// Une étape « defend » (`spot:<id>`, vagues) se joue ainsi : la première vague part quand un
// participant vivant entre dans le point ; chaque vague suivante part quand la précédente est
// abattue ou après l'intervalle de l'étape ; la défense est TENUE quand toutes les vagues sont
// parties et qu'il ne reste aucune créature ; elle est PERDUE quand il n'y a plus aucun
// participant vivant dans le point pendant kGraceMs (tous morts ou partis).
//
// Module pur : le shard fournit ce qu'il observe (QuestDefenseInput) et applique l'ordre rendu
// (apparition d'une vague, crédit ou échec des quêtes). Testé par quest_defense_tests.

#include <cstddef>
#include <cstdint>

namespace engine::server
{
	/// Ce que le shard observe d'une défense à un instant.
	struct QuestDefenseInput
	{
		uint64_t nowMs = 0;               ///< horloge monotone (ms)
		uint32_t livingParticipants = 0;  ///< participants vivants dans le point
		uint32_t aliveMobs = 0;           ///< créatures des vagues encore en vie
	};

	/// Ordre rendu par QuestDefenseRun::Update.
	enum class QuestDefenseOrder : uint8_t
	{
		None = 0,
		SpawnWave = 1,   ///< faire apparaître la vague `waveIndex`
		Succeeded = 2,   ///< défense tenue : créditer les participants, détruire le déroulement
		Failed = 3,      ///< défense perdue : faire échouer les participants, retirer les créatures
	};

	struct QuestDefenseStepResult
	{
		QuestDefenseOrder order = QuestDefenseOrder::None;
		size_t waveIndex = 0;
	};

	/// État d'UNE défense en cours (un point, une carte ou un exemplaire).
	class QuestDefenseRun final
	{
	public:
		/// Délai (ms) sans participant vivant avant que la défense soit perdue.
		static constexpr uint64_t kGraceMs = 8000;

		/// Fait avancer la défense. \param waveCount nombre de vagues de l'étape (≥ 1).
		/// \param waveIntervalSeconds délai au bout duquel la vague suivante part même si la
		/// précédente vit encore. Après Succeeded ou Failed, le déroulement est terminé et ne
		/// rend plus que None.
		QuestDefenseStepResult Update(size_t waveCount, uint32_t waveIntervalSeconds, const QuestDefenseInput& input);

		bool Started() const { return m_started; }
		bool Finished() const { return m_finished; }
		/// Nombre de vagues déjà parties.
		size_t WavesSpawned() const { return m_nextWave; }

	private:
		bool m_started = false;
		bool m_finished = false;
		size_t m_nextWave = 0;
		uint64_t m_lastWaveMs = 0;
		/// Instant depuis lequel il n'y a plus de participant vivant ; 0 = il y en a.
		uint64_t m_emptySinceMs = 0;
	};
}
