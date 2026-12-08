// quest_defense_tests — déroulement d'une défense de quête (lot 3 du 08/12/2026). Module pur.
// Pattern repo : int main() + vérifications + code retour.

#include "src/shardd/gameplay/quest/QuestDefense.h"

#include <cstdio>

using engine::server::QuestDefenseInput;
using engine::server::QuestDefenseOrder;
using engine::server::QuestDefenseRun;

namespace
{
	int g_fail = 0;
	void Check(bool ok, const char* what)
	{
		if (!ok) { std::printf("FAIL: %s\n", what); ++g_fail; }
	}
	QuestDefenseInput In(uint64_t nowMs, uint32_t living, uint32_t mobs) { return QuestDefenseInput{ nowMs, living, mobs }; }
}

int main()
{
	// Défense tenue : trois vagues, la suivante part quand la précédente est abattue.
	{
		QuestDefenseRun run;
		Check(run.Update(3, 20, In(1000, 0, 0)).order == QuestDefenseOrder::None && !run.Started(),
			"rien ne commence sans participant vivant");
		auto r = run.Update(3, 20, In(2000, 2, 0));
		Check(r.order == QuestDefenseOrder::SpawnWave && r.waveIndex == 0 && run.Started() && run.WavesSpawned() == 1,
			"premiere vague a l'arrivee d'un participant");
		Check(run.Update(3, 20, In(3000, 2, 3)).order == QuestDefenseOrder::None, "vague en cours : attente");
		r = run.Update(3, 20, In(9000, 2, 0));
		Check(r.order == QuestDefenseOrder::SpawnWave && r.waveIndex == 1, "vague abattue : la suivante part");
		// Intervalle écoulé alors que la vague vit encore : la suivante part quand même.
		Check(run.Update(3, 20, In(28999, 2, 2)).order == QuestDefenseOrder::None, "intervalle non ecoule");
		r = run.Update(3, 20, In(29000, 2, 2));
		Check(r.order == QuestDefenseOrder::SpawnWave && r.waveIndex == 2 && run.WavesSpawned() == 3,
			"intervalle ecoule : derniere vague");
		Check(run.Update(3, 20, In(30000, 1, 4)).order == QuestDefenseOrder::None, "toutes parties, creatures en vie : attente");
		Check(run.Update(3, 20, In(40000, 1, 0)).order == QuestDefenseOrder::Succeeded && run.Finished(),
			"plus aucune creature : defense tenue");
		Check(run.Update(3, 20, In(41000, 1, 0)).order == QuestDefenseOrder::None, "une defense terminee ne rend plus rien");
	}
	// Défense perdue : plus de participant vivant pendant le délai de grâce.
	{
		QuestDefenseRun run;
		(void)run.Update(2, 20, In(1000, 1, 0));
		Check(run.Update(2, 20, In(2000, 0, 3)).order == QuestDefenseOrder::None, "plus personne : delai de grace");
		Check(run.Update(2, 20, In(2000 + QuestDefenseRun::kGraceMs - 1, 0, 3)).order == QuestDefenseOrder::None,
			"delai de grace non ecoule");
		Check(run.Update(2, 20, In(2000 + QuestDefenseRun::kGraceMs, 0, 3)).order == QuestDefenseOrder::Failed && run.Finished(),
			"delai de grace ecoule : defense perdue");
	}
	// Un participant revient à temps : le délai repart de zéro.
	{
		QuestDefenseRun run;
		(void)run.Update(1, 20, In(1000, 1, 0));
		(void)run.Update(1, 20, In(2000, 0, 2));
		Check(run.Update(1, 20, In(6000, 1, 2)).order == QuestDefenseOrder::None, "retour d'un participant");
		Check(run.Update(1, 20, In(7000, 0, 2)).order == QuestDefenseOrder::None
			&& run.Update(1, 20, In(7000 + QuestDefenseRun::kGraceMs - 1, 0, 2)).order == QuestDefenseOrder::None,
			"le delai de grace repart de zero");
		Check(run.Update(1, 20, In(20000, 1, 0)).order == QuestDefenseOrder::Succeeded, "vague unique abattue : tenue");
	}
	// Aucune vague : rien.
	{
		QuestDefenseRun run;
		Check(run.Update(0, 20, In(1000, 3, 0)).order == QuestDefenseOrder::None && !run.Started(), "sans vague, rien");
	}

	if (g_fail == 0) std::printf("quest_defense_tests OK\n");
	return g_fail == 0 ? 0 : 1;
}
