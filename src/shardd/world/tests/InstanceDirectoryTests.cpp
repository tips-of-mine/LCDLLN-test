// instance_directory_tests — cartes instanciées (quêtes et raids), module pur.
// Règles du propriétaire du 02/12/2026 (lore v1.0.146). Pattern repo : int main() +
// vérifications + code retour.

#include "src/shardd/world/InstanceDirectory.h"

#include <cstdio>
#include <string>

namespace
{
	int g_fail = 0;
	void Check(bool ok, const char* what)
	{
		if (!ok) { std::printf("FAIL: %s\n", what); ++g_fail; }
	}

	/// Salle des Échos (raid de 10, gardien, minuterie de 30 min, action interdite du gardien),
	/// une quête et sa contre-quête, et deux entrées invalides.
	const char* kTemplates = R"({ "schema_version": 1, "templates": [
	  { "id": "salle_echos", "name": "Salle des Échos", "world": "interieurs", "capacity": 10,
	    "entry": { "x": 12, "y": 0, "z": -40, "yaw_deg": 180 }, "success_event": "kill:gardien_echos",
	    "fail": [ { "type": "timer", "seconds": 1800 }, { "type": "boss_event", "event": "gardien_echos:cri" } ] },
	  { "id": "quete_a", "world": "interieurs", "capacity": 3, "entry": { "x": 0, "z": 0 }, "success_event": "item:sceau",
	    "fail": [ { "type": "rival_success", "template": "quete_b" }, { "type": "inconnu" } ] },
	  { "id": "quete_b", "world": "interieurs", "capacity": 3, "entry": { "x": 0, "z": 0 }, "success_event": "item:sceau" },
	  { "id": "sans_carte", "capacity": 3 },
	  { "id": "salle_echos", "world": "doublon", "capacity": 2 } ] })";
	/// Boîte à outils (06/12/2026) — objectifs comptés : défi facultatif (« crypte ») et
	/// objectifs exigés (« fosse », sans événement de succès ; « antre », avec).
	const char* kObjectiveTemplates = R"({ "schema_version": 1, "templates": [
	  { "id": "crypte", "world": "interieurs", "capacity": 5, "entry": { "x": 0, "z": 0 }, "success_event": "kill:boss",
	    "objectives": [ { "event": "kill:spectre", "count": 3, "label": "Spectres" },
	                    { "event": "kill:boss", "count": 1, "label": "Gardien" },
	                    { "event": "", "count": 2 }, { "event": "kill:rat", "count": 0 } ],
	    "exploit": { "code": "exploit_crypte", "title": "Sans laisser d'ombre" } },
	  { "id": "fosse", "world": "interieurs", "capacity": 5, "entry": { "x": 0, "z": 0 }, "objectives_required": true,
	    "objectives": [ { "event": "kill:rat", "count": 2 } ] },
	  { "id": "antre", "world": "interieurs", "capacity": 5, "entry": { "x": 0, "z": 0 }, "objectives_required": true,
	    "success_event": "kill:boss", "objectives": [ { "event": "kill:garde", "count": 2, "label": "Gardes" } ] } ] })";

	/// Objectifs comptés : lecture, avancement borné, annonce, succès facultatif ou exigé.
	void TestObjectives()
	{
		using namespace engine::server;
		InstanceDirectory d;
		std::string err, warn;
		Check(d.AddTemplatesFromText(kObjectiveTemplates, err, warn), "objectifs : lecture des modeles");
		const InstanceTemplate* crypte = d.FindTemplate("crypte");
		Check(crypte && crypte->objectives.size() == 2 && crypte->objectives[0].count == 3
			&& crypte->objectives[0].label == "Spectres" && !crypte->objectivesRequired
			&& crypte->exploitCode == "exploit_crypte" && crypte->exploitTitle == "Sans laisser d'ombre",
			"objectifs : deux objectifs valides, exploit lu, objectifs invalides ignores");
		Check(warn.find("objectif") != std::string::npos, "objectifs : avertissement pour un objectif invalide");
		Check(d.FindTemplate("fosse") && d.FindTemplate("fosse")->objectives[0].label == "kill:rat",
			"objectifs : libelle par defaut = evenement");

		// Défi facultatif : le boss seul suffit au succès, sans exploit.
		const uint32_t a = d.Enter("crypte", InstanceDirectory::KeyForSolo(1), 1, 1000).instanceId;
		Check(a != 0 && d.Find(a)->objectiveProgress.size() == 2, "objectifs : compteurs a zero a la creation");
		d.ReportEvent(a, "kill:spectre", 1100);
		InstanceTickResult r = d.Tick(1200);
		Check(r.progressed.size() == 1 && r.progressed[0] == a && d.Find(a)->objectiveProgress[0] == 1 && r.decided.empty(),
			"objectifs : un spectre compte, exemplaire annonce");
		d.ReportEvent(a, "kill:loup", 1300);
		Check(d.Tick(1400).progressed.empty(), "objectifs : evenement non compte ignore");
		d.ReportEvent(a, "kill:boss", 1500);
		r = d.Tick(1600);
		Check(r.decided.size() == 1 && r.decided[0].outcome == InstanceOutcome::Succeeded && !r.decided[0].objectivesComplete
			&& d.Find(a)->objectiveProgress[1] == 1, "objectifs facultatifs : succes au boss, defi manque");
		d.ReportEvent(a, "kill:spectre", 1700);
		Check(d.Find(a)->objectiveProgress[0] == 1, "objectifs : plus de decompte apres l'issue");

		// Défi réussi : tous les objectifs avant le boss, compteur borné.
		const uint32_t b = d.Enter("crypte", InstanceDirectory::KeyForSolo(2), 2, 2000).instanceId;
		for (int i = 0; i < 5; ++i) d.ReportEvent(b, "kill:spectre", 2100);
		Check(d.Find(b)->objectiveProgress[0] == 3 && !InstanceDirectory::ObjectivesComplete(*crypte, *d.Find(b)),
			"objectifs : compteur borne par le nombre demande");
		d.ReportEvent(b, "kill:boss", 2200);
		r = d.Tick(2300);
		Check(r.decided.size() == 1 && r.decided[0].instanceId == b && r.decided[0].objectivesComplete,
			"objectifs facultatifs : defi reussi signale avec le succes");

		// Objectifs exigés sans événement de succès : le dernier objectif vaut succès.
		const uint32_t f = d.Enter("fosse", InstanceDirectory::KeyForSolo(3), 3, 3000).instanceId;
		d.ReportEvent(f, "kill:rat", 3100);
		Check(d.Tick(3200).decided.empty(), "objectifs exiges : pas de succes avant le dernier");
		d.ReportEvent(f, "kill:rat", 3300);
		r = d.Tick(3400);
		Check(r.decided.size() == 1 && r.decided[0].outcome == InstanceOutcome::Succeeded && r.decided[0].objectivesComplete,
			"objectifs exiges : succes au dernier objectif");

		// Objectifs exigés avec événement de succès : boss d'abord, puis les gardes.
		const uint32_t g = d.Enter("antre", InstanceDirectory::KeyForSolo(4), 4, 4000).instanceId;
		d.ReportEvent(g, "kill:boss", 4100);
		Check(d.Tick(4200).decided.empty() && d.Find(g)->successEventSeen, "objectifs exiges : le boss seul ne suffit pas");
		d.ReportEvent(g, "kill:garde", 4300);
		d.ReportEvent(g, "kill:garde", 4400);
		r = d.Tick(4500);
		Check(r.decided.size() == 1 && r.decided[0].instanceId == g && r.decided[0].outcome == InstanceOutcome::Succeeded,
			"objectifs exiges : succes quand boss et objectifs sont reunis, ordre libre");
	}

	/// Minuterie qui ne part qu'à un événement (07/12/2026 : entrée dans l'arène du boss).
	void TestTimerAfterEvent()
	{
		using namespace engine::server;
		const char* kArena = R"({ "schema_version": 1, "templates": [
		  { "id": "donjon", "world": "interieurs", "capacity": 5, "entry": { "x": 0, "y": 0, "z": 0 },
		    "success_event": "kill:boss",
		    "fail": [ { "type": "timer", "seconds": 600, "after_event": "enter:arene" } ] } ] })";
		InstanceDirectory d;
		std::string err, warn;
		Check(d.AddTemplatesFromText(kArena, err, warn), "minuterie d'arene : lecture");
		const InstanceTemplate* t = d.FindTemplate("donjon");
		Check(t && t->failTriggers.size() == 1 && t->failTriggers[0].afterEvent == "enter:arene", "minuterie d'arene : after_event lu");
		const uint32_t g = d.Enter("donjon", InstanceDirectory::KeyForSolo(7), 7, 1000).instanceId;
		// Une heure dans les couloirs : la minuterie n'est pas partie.
		Check(d.Tick(3'600'000).decided.empty(), "minuterie d'arene : pas d'echec avant l'arene");
		d.ReportEvent(g, "kill:garde", 3'600'500);
		Check(d.Tick(3'601'000).decided.empty(), "minuterie d'arene : un autre evenement ne la lance pas");
		d.ReportEvent(g, "enter:arene", 4'000'000);
		d.ReportEvent(g, "enter:arene", 4'300'000); // seconde entree : ne relance pas
		Check(d.Tick(4'599'000).decided.empty(), "minuterie d'arene : pas d'echec a 599 s");
		const InstanceTickResult r = d.Tick(4'600'000);
		Check(r.decided.size() == 1 && r.decided[0].outcome == InstanceOutcome::Failed && r.decided[0].reason == "timer",
			"minuterie d'arene : echec 600 s apres la premiere entree");
	}
}

int main()
{
	TestObjectives();
	TestTimerAfterEvent();
	using namespace engine::server;
	InstanceDirectory d;
	std::string err, warn;
	Check(d.AddTemplatesFromText(kTemplates, err, warn), "lecture des modeles");
	Check(d.TemplateCount() == 3, "3 modeles valides (sans carte et doublon ignores)");
	Check(!warn.empty(), "avertissements (condition inconnue, modele invalide, doublon)");
	const InstanceTemplate* echos = d.FindTemplate("salle_echos");
	Check(echos && echos->capacity == 10 && echos->failTriggers.size() == 2 && echos->entryZ == -40.0,
		"salle des Echos : capacite, conditions d'echec, arrivee");
	Check(d.FindTemplate("quete_a") && d.FindTemplate("quete_a")->failTriggers.size() == 1, "condition inconnue ignoree");
	{
		InstanceDirectory bad;
		std::string e2, w2;
		Check(!bad.AddTemplatesFromText("{ \"schema_version\": 2 }", e2, w2) && !e2.empty(), "version inattendue refusee");
		Check(!bad.AddTemplatesFromText("{ pas du json", e2, w2), "JSON invalide refuse");
	}

	// Zones : plage disjointe des cartes en cellules.
	Check(InstanceDirectory::ZoneIdOf(1) == 10'000'001u && InstanceDirectory::InstanceIdOfZone(10'000'001u) == 1u,
		"zone d'un exemplaire et retour");
	Check(InstanceDirectory::InstanceIdOfZone(1'000'000u) == 0u && InstanceDirectory::InstanceIdOfZone(2'500'000u) == 0u,
		"une zone de cellule n'est pas un exemplaire");
	Check(InstanceDirectory::KeyForSolo(7) != InstanceDirectory::KeyForParty(7), "cle solo distincte de la cle de groupe");

	const uint64_t groupA = InstanceDirectory::KeyForParty(100), groupB = InstanceDirectory::KeyForParty(200);
	uint64_t t = 1'000'000;

	// --- Démarrage à l'entrée du premier joueur, même groupe = même exemplaire.
	InstanceEnterResult a1 = d.Enter("salle_echos", groupA, 1, t);
	Check(a1.outcome == InstanceEnterOutcome::Admitted && a1.created && a1.instanceId != 0u, "premier joueur : exemplaire demarre");
	InstanceEnterResult a2 = d.Enter("salle_echos", groupA, 2, t + 5);
	Check(a2.outcome == InstanceEnterOutcome::Admitted && !a2.created && a2.instanceId == a1.instanceId, "meme groupe : meme exemplaire");
	InstanceEnterResult b1 = d.Enter("salle_echos", groupB, 3, t + 10);
	Check(b1.created && b1.instanceId != a1.instanceId, "autre groupe : autre exemplaire");
	InstanceEnterResult s1 = d.Enter("salle_echos", InstanceDirectory::KeyForSolo(9), 9, t + 10);
	Check(s1.created && s1.instanceId != a1.instanceId && s1.instanceId != b1.instanceId, "joueur seul : son propre exemplaire");
	Check(d.Enter("salle_echos", groupA, 1, t + 20).instanceId == a1.instanceId, "re-entree idempotente");
	Check(d.Enter("inconnu", groupA, 1, t).outcome == InstanceEnterOutcome::UnknownTemplate, "modele inconnu refuse");
	Check(d.InstanceOfPlayer(2) == a1.instanceId && d.InstanceOfPlayer(42) == 0u, "exemplaire d'un joueur");

	// --- Capacité (quête de 3).
	const uint64_t groupC = InstanceDirectory::KeyForParty(300);
	for (uint64_t ch = 10; ch < 13; ++ch) Check(d.Enter("quete_a", groupC, ch, t).outcome == InstanceEnterOutcome::Admitted, "quete : 3 admis");
	Check(d.Enter("quete_a", groupC, 13, t).outcome == InstanceEnterOutcome::Full, "quete : 4e joueur refuse (complet)");

	// --- Succès : renvoi 15 s plus tard, puis destruction.
	d.ReportEvent(a1.instanceId, "kill:autre", t + 100);
	Check(d.Find(a1.instanceId)->outcome == InstanceOutcome::Running, "evenement sans rapport : sans effet");
	d.ReportEvent(a1.instanceId, "kill:gardien_echos", t + 100);
	InstanceTickResult r = d.Tick(t + 101);
	Check(r.decided.size() == 1 && r.decided[0].outcome == InstanceOutcome::Succeeded && r.ejects.empty(), "succes annonce, pas encore de renvoi");
	Check(d.Enter("salle_echos", groupA, 4, t + 200).outcome == InstanceEnterOutcome::Closing, "exemplaire termine : entree refusee");
	r = d.Tick(t + 100 + InstanceDirectory::kCloseDelayMs - 1);
	Check(r.ejects.empty(), "renvoi pas avant 15 s");
	r = d.Tick(t + 100 + InstanceDirectory::kCloseDelayMs);
	Check(r.ejects.size() == 1 && r.ejects[0].players.size() == 2 && r.ejects[0].outcome == InstanceOutcome::Succeeded,
		"15 s apres le succes : les 2 joueurs renvoyes");
	Check(r.destroyed.size() == 1 && d.Find(a1.instanceId) == nullptr && d.InstanceOfPlayer(1) == 0u, "exemplaire detruit apres renvoi");
	InstanceEnterResult again = d.Enter("salle_echos", groupA, 1, t + 20'000);
	Check(again.created && again.instanceId != a1.instanceId, "retour du groupe : exemplaire neuf");

	// --- Échec : action interdite du boss.
	d.ReportEvent(b1.instanceId, "gardien_echos:cri", t + 30'000);
	r = d.Tick(t + 30'001);
	Check(r.decided.size() == 1 && r.decided[0].outcome == InstanceOutcome::Failed && r.decided[0].reason == "boss:gardien_echos:cri",
		"echec : action interdite du boss");

	// --- Échec : minuterie (30 min depuis le démarrage).
	r = d.Tick(t + 10 + 1800u * 1000u);
	bool timerFail = false;
	for (const auto& dd : r.decided) timerFail |= (dd.instanceId == s1.instanceId && dd.reason == "timer");
	Check(timerFail, "echec : minuterie ecoulee");

	// --- Échec : succès du rival (contre-quête).
	const uint64_t groupD = InstanceDirectory::KeyForParty(400);
	uint64_t t2 = t + 4'000'000;
	InstanceEnterResult qb = d.Enter("quete_b", groupD, 20, t2);
	const uint32_t qa = d.InstanceOfPlayer(10);
	d.ReportEvent(qb.instanceId, "item:sceau", t2 + 1);
	r = d.Tick(t2 + 2);
	bool rivalFail = false, rivalWin = false;
	for (const auto& dd : r.decided)
	{
		rivalFail |= (dd.instanceId == qa && dd.outcome == InstanceOutcome::Failed && dd.reason == "rival:quete_b");
		rivalWin |= (dd.instanceId == qb.instanceId && dd.outcome == InstanceOutcome::Succeeded);
	}
	Check(rivalWin && rivalFail, "echec : le groupe rival a reussi la contre-quete");

	// --- Exemplaire vide : meurt au bout de 10 min, puis repart de zéro.
	InstanceDirectory e;
	std::string e3, w3;
	(void)e.AddTemplatesFromText(kTemplates, e3, w3);
	const uint64_t t3 = 50'000;
	InstanceEnterResult x = e.Enter("salle_echos", groupA, 1, t3);
	e.Leave(x.instanceId, 1, t3 + 10);
	Check(e.Tick(t3 + 10 + InstanceDirectory::kEmptyLifetimeMs - 1).destroyed.empty(), "vide : vivant avant 10 min");
	InstanceEnterResult back = e.Enter("salle_echos", groupA, 2, t3 + 60'000);
	Check(!back.created && back.instanceId == x.instanceId, "retour avant 10 min : meme exemplaire");
	e.Leave(x.instanceId, 2, t3 + 70'000);
	InstanceTickResult dead = e.Tick(t3 + 70'000 + InstanceDirectory::kEmptyLifetimeMs);
	Check(dead.destroyed.size() == 1 && dead.ejects.empty() && e.LiveCount() == 0u, "vide depuis 10 min : detruit sans renvoi");
	InstanceEnterResult fresh = e.Enter("salle_echos", groupA, 2, t3 + 80'000 + InstanceDirectory::kEmptyLifetimeMs);
	Check(fresh.created, "apres la mort de l'exemplaire : nouveau depart de zero");

	// --- Un joueur ne peut être que dans un exemplaire.
	InstanceEnterResult y = e.Enter("quete_a", groupC, 2, t3 + 900'000);
	Check(e.InstanceOfPlayer(2) == y.instanceId && e.Find(fresh.instanceId)->players.empty(), "changement d'exemplaire : retire de l'ancien");

	// --- Arrivées générées (instance_entries.json) : un modèle sans `entry` n'admet personne
	//     tant que son arrivée n'est pas lue ; une arrivée sans modèle est signalée.
	{
		InstanceDirectory g;
		std::string e4, w4;
		Check(g.AddTemplatesFromText(R"({ "schema_version": 1, "templates": [
		  { "id": "salle_echos", "world": "interieurs", "capacity": 10, "success_event": "kill:170" } ] })", e4, w4),
			"modele sans arrivee lu");
		Check(g.FindTemplate("salle_echos") && !g.FindTemplate("salle_echos")->hasEntry, "modele sans arrivee : inactif");
		Check(g.Enter("salle_echos", InstanceDirectory::KeyForSolo(9), 9, 0).outcome == InstanceEnterOutcome::UnknownTemplate,
			"modele sans arrivee : entree refusee");
		w4.clear();
		Check(g.AddEntriesFromText(R"({ "schema_version": 1, "world": "interieurs", "entries": [
		  { "template": "salle_echos", "x": 15, "y": 300.05, "z": -2, "yaw_deg": -90 },
		  { "template": "inconnu", "x": 0, "y": 0, "z": 0 } ] })", e4, w4), "arrivees lues");
		const InstanceTemplate* t = g.FindTemplate("salle_echos");
		Check(t && t->hasEntry && t->entryX == 15.0 && t->entryY == 300.05 && t->entryZ == -2.0 && t->entryYawDeg == -90.0f,
			"arrivee generee appliquee");
		Check(!w4.empty(), "arrivee sans modele signalee");
		Check(!g.AddEntriesFromText(R"({ "schema_version": 3, "entries": [] })", e4, w4), "arrivees : version inattendue refusee");
		Check(g.Enter("salle_echos", InstanceDirectory::KeyForSolo(9), 9, 0).outcome == InstanceEnterOutcome::Admitted,
			"modele avec arrivee : entree admise");
	}

	// --- Lot 5 (10/12/2026) : difficultés d'un même modèle ; lot 4 : exemplaire partagé.
	{
		InstanceDirectory g;
		std::string e5, w5;
		Check(g.AddTemplatesFromText(R"({ "schema_version": 1, "templates": [
		  { "id": "donjon", "world": "interieurs", "capacity": 5, "entry": { "x": 1, "y": 0, "z": 1 },
		    "success_event": "kill:1", "fail": [ { "type": "timer", "seconds": 100 } ],
		    "difficulties": [
		      { "id": "heroic", "label": "héroïque", "health": 1.6, "damage": 1.35, "xp": 1.5, "timer": 0.5,
		        "loot_rolls": 1, "min_level": 20, "exploit": { "code": "donjon_heroique", "title": "Héroïque" } },
		      { "id": "mythic", "label": "mythique", "health": 999, "damage": 2 },
		      { "id": "heroic", "label": "doublon" },
		      { "id": "", "label": "vide" } ] },
		  { "id": "tertre", "world": "interieurs", "capacity": 3, "shared": true, "entry": { "x": 1, "y": 0, "z": 1 } } ] })", e5, w5),
			"modeles a difficultes lus");
		const InstanceTemplate* t = g.FindTemplate("donjon");
		Check(t && t->difficulties.size() == 3 && t->difficulties[0].id == "normal", "difficultes : normal en tete, doublon et vide ignores");
		Check(!w5.empty(), "difficultes ignorees signalees");
		Check(t && t->difficulties[1].healthMult == 1.6f && t->difficulties[1].extraLootRolls == 1 && t->difficulties[1].minLevel == 20
			&& t->difficulties[1].exploitCode == "donjon_heroique", "difficulte : coefficients lus");
		Check(t && t->difficulties[2].healthMult == 50.0f, "difficulte : coefficient borne");
		Check(t && InstanceDirectory::DifficultyIndex(*t, "mythic") == 2 && InstanceDirectory::DifficultyIndex(*t, "inconnue") == 0
			&& InstanceDirectory::DifficultyIndex(*t, "") == 0, "indice de difficulte");
		Check(InstanceDirectory::JoinDifficulty("donjon", "heroic") == "donjon@heroic"
			&& InstanceDirectory::JoinDifficulty("donjon", "normal") == "donjon"
			&& InstanceDirectory::JoinDifficulty("donjon", "") == "donjon", "identifiant transporte compose");
		std::string_view diff;
		Check(InstanceDirectory::SplitDifficulty("donjon@heroic", diff) == "donjon" && diff == "heroic", "identifiant transporte decoupe");
		Check(InstanceDirectory::SplitDifficulty("donjon", diff) == "donjon" && diff.empty(), "identifiant sans difficulte");

		// Le premier joueur fixe la difficulté ; le second du même groupe rejoint sans la changer.
		const uint64_t grp = InstanceDirectory::KeyForParty(77);
		const InstanceEnterResult a = g.Enter("donjon", grp, 1, 1000, 1);
		const InstanceEnterResult b2 = g.Enter("donjon", grp, 2, 2000, 2);
		Check(a.created && !b2.created && a.instanceId == b2.instanceId, "difficulte : un seul exemplaire par groupe");
		Check(g.Find(a.instanceId)->difficulty == 1 && g.DifficultyOfInstance(a.instanceId)->id == "heroic", "difficulte fixee a l'ouverture");
		Check(g.DifficultyOfInstance(999) == nullptr, "difficulte d'un exemplaire inconnu");
		// Indice hors bornes : repli sur normal.
		const InstanceEnterResult c2 = g.Enter("donjon", InstanceDirectory::KeyForSolo(3), 3, 1000, 9);
		Check(c2.created && g.Find(c2.instanceId)->difficulty == 0, "difficulte hors bornes : normale");
		// Minuterie : 100 s en normal, 50 s en héroïque (coefficient 0,5).
		(void)g.Tick(1000 + 60'000);
		Check(g.Find(a.instanceId)->outcome == InstanceOutcome::Failed, "minuterie heroique raccourcie");
		Check(g.Find(c2.instanceId)->outcome == InstanceOutcome::Running, "minuterie normale inchangee");

		// Exemplaire partagé : deux groupes distincts et un joueur seul se retrouvent ensemble.
		const InstanceEnterResult s1 = g.Enter("tertre", InstanceDirectory::KeyForParty(5), 10, 0);
		const InstanceEnterResult s2 = g.Enter("tertre", InstanceDirectory::KeyForParty(6), 11, 0);
		const InstanceEnterResult s3 = g.Enter("tertre", InstanceDirectory::KeyForSolo(12), 12, 0);
		Check(s1.created && !s2.created && !s3.created && s1.instanceId == s2.instanceId && s2.instanceId == s3.instanceId,
			"exemplaire partage : meme exemplaire pour tous");
		Check(g.Find(s1.instanceId)->groupKey == InstanceDirectory::kSharedKey, "exemplaire partage : cle commune");
		Check(g.Enter("tertre", InstanceDirectory::KeyForSolo(13), 13, 0).outcome == InstanceEnterOutcome::Full,
			"exemplaire partage : capacite du modele");
	}

	if (g_fail == 0) std::printf("instance_directory_tests : OK\n");
	return g_fail == 0 ? 0 : 1;
}
