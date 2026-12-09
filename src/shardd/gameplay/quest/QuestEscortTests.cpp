// quest_escort_tests — déroulement d'une escorte (lot 3 bis du 09/12/2026). Module pur.
// Pattern repo : int main() + vérifications + code retour.

#include "src/shardd/gameplay/quest/QuestEscort.h"

#include <cstdio>

using engine::server::QuestEscortInput;
using engine::server::QuestEscortOrder;
using engine::server::QuestEscortRun;
using engine::server::QuestEscortStepResult;

namespace
{
	int g_fail = 0;
	void Check(bool ok, const char* what)
	{
		if (!ok) { std::printf("FAIL: %s\n", what); ++g_fail; }
	}
}

int main()
{
	// Trajet en L : (0,0) -> (10,0) -> (10,10).
	const float xs[] = { 0.0f, 10.0f, 10.0f };
	const float zs[] = { 0.0f, 0.0f, 10.0f };

	// Trajet complet avec un participant proche.
	{
		QuestEscortRun run;
		QuestEscortInput in;
		in.nowMs = 1000; in.participantsNear = 1;
		QuestEscortStepResult r = run.Update(xs, zs, 3, in);
		Check(r.order == QuestEscortOrder::MoveTo && r.targetX == 10.0f && r.targetZ == 0.0f && !r.pointReached
			&& run.NextPoint() == 1, "depart : marche vers le point 1");
		in.npcX = 9.5f; in.nowMs = 6000;
		r = run.Update(xs, zs, 3, in);
		Check(r.order == QuestEscortOrder::MoveTo && r.pointReached && r.reachedPoint == 1 && r.targetZ == 10.0f
			&& run.NextPoint() == 2, "point 1 atteint une fois, marche vers le point 2");
		r = run.Update(xs, zs, 3, in);
		Check(r.order == QuestEscortOrder::MoveTo && !r.pointReached, "le point atteint n'est signale qu'une fois");
		in.npcX = 10.0f; in.npcZ = 9.4f; in.nowMs = 12000;
		r = run.Update(xs, zs, 3, in);
		Check(r.order == QuestEscortOrder::Arrived && r.pointReached && r.reachedPoint == 2 && run.Finished(),
			"dernier point : escorte arrivee");
		r = run.Update(xs, zs, 3, in);
		Check(r.order == QuestEscortOrder::None, "escorte terminee : plus aucun ordre");
	}

	// Le PNJ attend quand personne n'est près, repart au retour, et l'abandon fait échouer.
	{
		QuestEscortRun run;
		QuestEscortInput in;
		in.nowMs = 1000; in.participantsNear = 0;
		Check(run.Update(xs, zs, 3, in).order == QuestEscortOrder::Hold, "personne a portee : le PNJ attend");
		in.nowMs = 1000 + QuestEscortRun::kAbandonMs - 1;
		Check(run.Update(xs, zs, 3, in).order == QuestEscortOrder::Hold && !run.Finished(), "attente avant le delai d'abandon");
		in.participantsNear = 2; in.nowMs += 500;
		Check(run.Update(xs, zs, 3, in).order == QuestEscortOrder::MoveTo, "un participant revient : le PNJ repart");
		// Le compteur d'abandon repart de zéro après un retour.
		in.participantsNear = 0; in.nowMs += 1000;
		const uint64_t aloneAt = in.nowMs;
		Check(run.Update(xs, zs, 3, in).order == QuestEscortOrder::Hold, "de nouveau seul : attente");
		in.nowMs = aloneAt + QuestEscortRun::kAbandonMs;
		Check(run.Update(xs, zs, 3, in).order == QuestEscortOrder::Failed && run.Finished(), "abandonne trop longtemps : escorte perdue");
	}

	// La mort du PNJ fait échouer l'escorte, même avec des participants proches.
	{
		QuestEscortRun run;
		QuestEscortInput in;
		in.nowMs = 1000; in.participantsNear = 3; in.npcAlive = false;
		Check(run.Update(xs, zs, 3, in).order == QuestEscortOrder::Failed && run.Finished(), "PNJ mort : escorte perdue");
	}

	// Trajet invalide : aucun ordre, rien ne se termine.
	{
		QuestEscortRun run;
		QuestEscortInput in;
		in.participantsNear = 1;
		Check(run.Update(xs, zs, 1, in).order == QuestEscortOrder::None && run.Update(nullptr, zs, 3, in).order == QuestEscortOrder::None
			&& !run.Finished(), "trajet invalide ignore");
	}

	if (g_fail == 0) std::printf("quest_escort_tests OK\n");
	return g_fail == 0 ? 0 : 1;
}
