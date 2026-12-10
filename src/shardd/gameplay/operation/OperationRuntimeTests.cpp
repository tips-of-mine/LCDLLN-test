// Lot 4 (10/12/2026) — tests du moteur d'opération multifactions (OperationRuntime.h) :
// lecture du fichier, inscription, objet unique (prise, port limité, reprise différée,
// chute, retour au repos), buts livrer / garder / empêcher, plusieurs missions réussies,
// durée maximale, repos puis nouvelle tenue.
#include "src/shardd/gameplay/operation/OperationRuntime.h"

#include <algorithm>
#include <cstdio>

namespace
{
	using namespace engine::server;
	int g_fail = 0;

	void Check(bool ok, const char* what)
	{
		if (!ok)
		{
			std::printf("ECHEC : %s\n", what);
			++g_fail;
		}
	}

	using Kind = OperationEvent::Kind;

	size_t Count(const std::vector<OperationEvent>& events, Kind kind)
	{
		return static_cast<size_t>(std::count_if(events.begin(), events.end(), [kind](const OperationEvent& e) { return e.kind == kind; }));
	}

	const OperationEvent* Find(const std::vector<OperationEvent>& events, Kind kind)
	{
		for (const OperationEvent& e : events)
			if (e.kind == kind) return &e;
		return nullptr;
	}

	const char* kJson = R"({ "schema_version": 1, "operations": [
	  { "id": "reliquaire", "name": "Le reliquaire disputé", "world": "royaumes", "area_spot": "aire",
	    "object": { "archetype": 184, "name": "le reliquaire" },
	    "duration_seconds": 600, "cooldown_seconds": 300, "carry_seconds": 20, "repick_seconds": 20, "return_seconds": 45,
	    "missions": [
	      { "id": "aube", "label": "Au cairn de l'Aube", "goal": "deliver", "delivery_spot": "cairn_aube" },
	      { "id": "crepuscule", "label": "Au cairn du Crépuscule", "goal": "deliver", "delivery_spot": "cairn_crepuscule" },
	      { "id": "veille", "label": "Éprouver le reliquaire", "goal": "hold", "hold_seconds": 30 },
	      { "id": "scelle", "label": "Que nul ne l'emporte", "goal": "deny" },
	      { "id": "aube", "label": "doublon", "goal": "deny" },
	      { "id": "sans_zone", "goal": "deliver" },
	      { "id": "sans_duree", "goal": "hold" },
	      { "id": "but inconnu", "goal": "danser" } ] },
	  { "id": "reliquaire", "world": "royaumes", "area_spot": "aire", "object": { "archetype": 1 },
	    "missions": [ { "id": "a", "goal": "deny" } ] },
	  { "id": "sans_mission", "world": "royaumes", "area_spot": "aire", "object": { "archetype": 1 }, "missions": [] },
	  { "id": "sans:objet", "world": "royaumes", "area_spot": "aire", "missions": [ { "id": "a", "goal": "deny" } ] } ] })";

	OperationCatalog Load()
	{
		OperationCatalog catalog;
		std::string error, warning;
		Check(catalog.AddFromText(kJson, error, warning), "fichier des operations lu");
		Check(!warning.empty(), "entrees ignorees signalees");
		// Positions que le shard tire des points de quête.
		if (catalog.Count() != 0)
		{
			OperationDef& d = catalog.MutableAt(0);
			d.missions[0].deliveryX = 100.0; d.missions[0].deliveryZ = 0.0; d.missions[0].deliveryRadiusM = 6.0f;
			d.missions[1].deliveryX = -100.0; d.missions[1].deliveryZ = 0.0; d.missions[1].deliveryRadiusM = 6.0f;
		}
		return catalog;
	}

	void TestCatalog()
	{
		OperationCatalog catalog = Load();
		Check(catalog.Count() == 1 && catalog.IndexOf("reliquaire") == 0 && catalog.IndexOf("inconnue") == OperationCatalog::kNone,
			"une operation valide, doublon et incompletes ignores");
		const OperationDef& d = catalog.At(0);
		Check(d.missions.size() == 4 && d.MissionIndexOf("veille") == 2 && d.MissionIndexOf("sans_zone") == OperationCatalog::kNone,
			"missions valides gardees, doublon et incompletes ignorees");
		Check(d.missions[0].goal == OperationGoal::Deliver && d.missions[0].deliverySpot == "cairn_aube"
			&& d.missions[2].goal == OperationGoal::Hold && d.missions[2].holdSeconds == 30 && d.missions[3].goal == OperationGoal::Deny,
			"buts et donnees des missions");
		Check(d.objectArchetypeId == 184 && d.objectName == "le reliquaire" && d.durationSeconds == 600 && d.carrySeconds == 20,
			"objet et durees");
		Check(OperationQuestTarget("reliquaire", "aube") == "operation:reliquaire:aube", "cible d'etape de quete");
		OperationCatalog bad;
		std::string error, warning;
		Check(!bad.AddFromText("{ pas du json", error, warning) && !bad.AddFromText(R"({ "schema_version": 2 })", error, warning),
			"JSON invalide et version inattendue refuses");
	}

	// Une livraison clôt l'opération ; une mission « garder » réussie avant elle reste réussie.
	void TestDeliverAndHold()
	{
		OperationCatalog catalog = Load();
		OperationRun run(&catalog.At(0), 0.0, 10.0, 0.0);
		std::vector<OperationEvent> ev;
		Check(run.Phase() == OperationPhase::Idle && run.ObjectState() == OperationObjectState::Absent, "au repos avant tout");
		Check(!run.Enroll(1, 0), "inscription refusee hors tenue");
		Check(run.Take(1, 0, ev) == OperationTakeResult::NotRunning, "prise refusee hors tenue");
		Check(run.Start(1000, ev) && !run.Start(1000, ev), "une seule ouverture");
		const OperationEvent* placed = Find(ev, Kind::ObjectPlaced);
		Check(Count(ev, Kind::Started) == 1 && placed != nullptr && placed->x == 0.0 && placed->y == 10.0,
			"ouverture : objet pose a son point de repos");
		Check(run.ObjectState() == OperationObjectState::AtRest && run.SecondsLeft(1000) == 600, "objet au repos, duree entiere");

		Check(run.Enroll(1, 0) && run.Enroll(2, 1) && run.Enroll(3, 2) && run.Enroll(4, 3) && !run.Enroll(5, 9), "inscriptions");
		Check(run.Enroll(1, 1) && run.MissionOf(1) == 0, "une seule mission par personnage : la premiere garde");
		Check(run.Take(9, 2000, ev) == OperationTakeResult::NotEnrolled, "prise refusee sans mission");

		// Le veilleur (mission « garder », 30 s) le prend : 20 s de port, chute, 20 s d'attente.
		ev.clear();
		Check(run.Take(3, 2000, ev) == OperationTakeResult::Taken && run.Carrier() == 3 && Count(ev, Kind::ObjectTaken) == 1, "prise");
		Check(run.Take(1, 2500, ev) == OperationTakeResult::AlreadyCarried, "objet unique : deja porte");
		ev.clear();
		for (uint64_t t = 3000; t <= 22000; t += 1000)
		{
			run.CarrierAt(5.0, 10.0, 5.0, t, ev);
			run.Tick(t, ev);
		}
		const OperationEvent* dropped = Find(ev, Kind::ObjectDropped);
		Check(dropped != nullptr && dropped->reason == "limit" && dropped->characterId == 3 && dropped->x == 5.0,
			"port trop long : l'objet tombe aux pieds du porteur");
		Check(run.ObjectState() == OperationObjectState::Dropped && run.Carrier() == 0, "objet a terre");
		Check(run.HoldSeconds(2) >= 19 && run.HoldSeconds(2) <= 20 && run.Outcome(2) == OperationMissionOutcome::Open, "cumul de la garde");
		Check(run.Take(3, 23000, ev) == OperationTakeResult::Locked, "reprise differee pour celui qui l'a lache");
		// Un rival le ramasse où il est tombé, puis le lâche (il sort de l'aire).
		ev.clear();
		Check(run.Take(2, 23000, ev) == OperationTakeResult::Taken, "un rival le ramasse");
		run.Release(2, 8.0, 10.0, 8.0, "left", 24000, ev);
		Check(run.ObjectState() == OperationObjectState::Dropped && Find(ev, Kind::ObjectDropped)->reason == "left", "lache volontaire");
		run.Release(1, 0.0, 0.0, 0.0, "left", 24000, ev);
		Check(run.ObjectState() == OperationObjectState::Dropped, "lacher sans le porter : sans effet");
		// Le veilleur le reprend après son délai et finit ses 30 s : sa mission réussit, l'opération continue.
		ev.clear();
		Check(run.Take(3, 43000, ev) == OperationTakeResult::Taken, "reprise apres le delai");
		for (uint64_t t = 44000; t <= 56000; t += 1000)
		{
			run.CarrierAt(8.0, 10.0, 8.0, t, ev);
			run.Tick(t, ev);
		}
		const OperationEvent* held = Find(ev, Kind::MissionSucceeded);
		Check(held != nullptr && held->mission == 2 && run.Outcome(2) == OperationMissionOutcome::Succeeded, "garde atteinte : mission reussie");
		Check(Find(ev, Kind::ObjectDropped) != nullptr && Find(ev, Kind::ObjectDropped)->reason == "done"
			&& run.Phase() == OperationPhase::Running, "mission finie : l'objet lui echappe, l'operation continue");
		Check(run.Take(3, 90000, ev) == OperationTakeResult::MissionDone, "mission finie : plus de prise");

		// Retour au repos d'un objet resté à terre.
		ev.clear();
		for (uint64_t t = 57000; t <= 110000; t += 1000) run.Tick(t, ev);
		Check(Count(ev, Kind::ObjectReturned) == 1 && run.ObjectState() == OperationObjectState::AtRest, "objet a terre : retour au repos");

		// L'Aube le porte : hors de sa zone rien ; dans la zone du rival rien ; dans la sienne, livré.
		ev.clear();
		Check(run.Take(1, 111000, ev) == OperationTakeResult::Taken, "prise par l'Aube");
		run.CarrierAt(-100.0, 10.0, 0.0, 112000, ev);
		Check(run.ObjectState() == OperationObjectState::Carried, "zone de livraison du rival : sans effet");
		run.CarrierAt(97.0, 10.0, 2.0, 113000, ev);
		Check(run.ObjectState() == OperationObjectState::Delivered && run.Phase() == OperationPhase::Cooldown, "livre : operation close");
		Check(run.Outcome(0) == OperationMissionOutcome::Succeeded && run.Outcome(1) == OperationMissionOutcome::Failed
			&& run.Outcome(2) == OperationMissionOutcome::Succeeded && run.Outcome(3) == OperationMissionOutcome::Failed,
			"plusieurs missions reussies (livrer, garder), les autres manquees");
		const OperationEvent* ended = Find(ev, Kind::Ended);
		Check(ended != nullptr && ended->reason == "delivered" && Count(ev, Kind::MissionFailed) == 2, "fin annoncee");
		Check(run.Take(2, 114000, ev) == OperationTakeResult::NotRunning && run.SecondsLeft(114000) == 0, "plus rien apres la fin");

		// Repos, puis nouvelle tenue : tout repart de zéro.
		ev.clear();
		run.Tick(200000, ev);
		Check(run.Phase() == OperationPhase::Cooldown && run.CooldownLeft(200000) == 213, "au repos");
		run.Tick(413000, ev);
		Check(run.Phase() == OperationPhase::Idle && Count(ev, Kind::Reopened) == 1 && run.Participants().empty(), "repos ecoule");
		ev.clear();
		Check(run.Start(500000, ev) && run.Outcome(0) == OperationMissionOutcome::Open && run.HoldSeconds(2) == 0
			&& run.MissionOf(1) == OperationCatalog::kNone, "nouvelle tenue : issues, cumul et inscrits remis a zero");
	}

	// Durée écoulée sans livraison : « empêcher » réussit, livrer et garder échouent.
	void TestTimeout()
	{
		OperationCatalog catalog = Load();
		OperationRun run(&catalog.At(0), 0.0, 0.0, 0.0);
		std::vector<OperationEvent> ev;
		run.Start(0, ev);
		run.Enroll(4, 3);
		run.Enroll(1, 0);
		// « Empêcher » peut porter l'objet (pour le tenir loin des autres) sans rien marquer.
		Check(run.Take(4, 1000, ev) == OperationTakeResult::Taken, "empecher : peut porter l'objet");
		ev.clear();
		for (uint64_t t = 2000; t <= 601000; t += 1000)
		{
			run.CarrierAt(0.0, 0.0, 0.0, t, ev);
			run.Tick(t, ev);
		}
		Check(run.Phase() == OperationPhase::Cooldown && Find(ev, Kind::Ended) != nullptr && Find(ev, Kind::Ended)->reason == "timeout",
			"duree ecoulee : operation close");
		Check(run.Outcome(3) == OperationMissionOutcome::Succeeded && run.Outcome(0) == OperationMissionOutcome::Failed
			&& run.Outcome(1) == OperationMissionOutcome::Failed && run.Outcome(2) == OperationMissionOutcome::Failed,
			"sans livraison : empecher reussit, le reste echoue");
		Check(run.ObjectState() == OperationObjectState::Absent, "objet retire a la fin");
	}

	// Un long arrêt du shard ne crédite pas des minutes de garde d'un coup.
	void TestTickClamp()
	{
		OperationCatalog catalog = Load();
		OperationRun run(&catalog.At(0), 0.0, 0.0, 0.0);
		std::vector<OperationEvent> ev;
		run.Start(0, ev);
		run.Enroll(3, 2);
		run.Take(3, 0, ev);
		run.Tick(15000, ev); // 15 s d'un coup : compté 2 s au plus
		Check(run.HoldSeconds(2) == 2 && run.Outcome(2) == OperationMissionOutcome::Open, "pas de temps borne");
	}
}

int main()
{
	TestCatalog();
	TestDeliverAndHold();
	TestTimeout();
	TestTickClamp();
	if (g_fail == 0) std::printf("operation_runtime_tests : OK\n");
	return g_fail == 0 ? 0 : 1;
}
