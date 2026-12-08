// encounter_runtime_tests — moteur de rencontre (07/12/2026) : phases par seuil de vie,
// bouclier tant que les renforts vivent, incantation interrompue ou aboutie, vagues
// périodiques, groupe lié. Module pur. Pattern repo : int main() + vérifications + code retour.

#include "src/shardd/gameplay/encounter/EncounterRuntime.h"

#include <algorithm>
#include <cstdio>
#include <string>

namespace
{
	int g_fail = 0;
	void Check(bool ok, const char* what)
	{
		if (!ok) { std::printf("FAIL: %s\n", what); ++g_fail; }
	}

	const char* kData = R"({ "schema_version": 1, "encounters": [
	  { "id": "gardien", "boss_archetype": 170, "done_notice": "Silence.",
	    "phases": [
	      { "id": "chant", "at_health_pct": 25, "notice": "Le chant commence.",
	        "summon": { "archetype": 174, "count": 3, "radius_m": 14 },
	        "cast": { "seconds": 25, "fail_event": "gardien:chant_acheve", "completed_notice": "Trop tard.", "interrupted_notice": "Le chant se brise." } },
	      { "id": "eclats", "at_health_pct": 60, "notice": "Il se brise en echos.",
	        "summon": { "archetype": 171, "count": 4 }, "shield_until_summons_dead": true } ] },
	  { "id": "archiviste", "boss_archetype": 173,
	    "phases": [ { "id": "voix", "at_health_pct": 100, "summon": { "archetype": 175, "count": 2 }, "shield_until_summons_dead": true,
	                  "reinforce": { "archetype": 171, "count": 2, "every_seconds": 20, "max_alive": 3 } } ] },
	  { "id": "choeur", "linked_archetype": 172, "window_seconds": 8, "revive_notice": "Ils se relevent." },
	  { "id": "", "boss_archetype": 1 },
	  { "id": "vide" },
	  { "id": "gardien", "boss_archetype": 999 } ] })";

	bool HasEvent(const std::vector<std::string>& v, const char* e) { return std::find(v.begin(), v.end(), std::string(e)) != v.end(); }
}

int main()
{
	using namespace engine::server;
	EncounterLibrary lib;
	std::string err, warn;
	Check(lib.AddFromText(kData, err, warn), "lecture");
	Check(lib.Count() == 3, "3 rencontres valides (sans id, sans contenu et doublon ignores)");
	Check(!warn.empty(), "avertissements sur les entrees ignorees");
	Check(!lib.AddFromText(R"({ "schema_version": 3, "encounters": [] })", err, warn), "schema_version refuse");
	Check(!lib.AddFromText("{ pas du json", err, warn) && lib.Count() == 3, "JSON invalide : rien ajoute");

	const EncounterDef* g = lib.FindByBoss(170);
	Check(g && g->phases.size() == 2 && g->phases[0].id == "eclats" && g->phases[1].id == "chant", "phases triees par seuil decroissant");
	Check(lib.FindByBoss(999) == nullptr && lib.FindByBoss(0) == nullptr, "boss inconnu");
	Check(lib.FindByLinked(172) != nullptr && lib.FindByLinked(170) == nullptr, "groupe lie trouve par archetype");
	if (!g) { std::puts("encounter_runtime_tests : rencontre absente"); return 1; }

	// --- Gardien : 100 % -> 60 % (eclats, bouclier) -> 25 % (chant) ---
	{
		BossEncounterState s;
		BossEncounterInput in; in.maxHealth = 1000; in.health = 1000; in.nowMs = 1000;
		BossEncounterActions a = s.Update(*g, in);
		Check(a.summons.empty() && a.events.empty() && !s.Shielded(), "pleine vie : rien");
		in.health = 610; in.nowMs = 2000;
		Check(s.Update(*g, in).events.empty(), "61 % : pas encore");
		in.health = 600; in.nowMs = 3000;
		a = s.Update(*g, in);
		Check(a.summons.size() == 1 && a.summons[0].archetypeId == 171 && a.summons[0].count == 4 && a.summons[0].countsForPhase, "60 % : 4 echos invoques");
		Check(a.shieldChanged && a.shielded && s.Shielded(), "60 % : bouclier leve");
		Check(HasEvent(a.events, "encounter:gardien:eclats") && a.notices.size() == 1, "60 % : evenement et annonce");
		// Tick suivant : les renforts viennent d'etre poses (0 compte) — le bouclier tient.
		in.nowMs = 3100; in.phaseSummonsAlive = 0;
		a = s.Update(*g, in);
		Check(!a.shieldChanged && s.Shielded(), "tick de pose : bouclier maintenu");
		in.nowMs = 3200; in.phaseSummonsAlive = 4;
		Check(!s.Update(*g, in).shieldChanged && s.Shielded(), "4 echos en vie : bouclier");
		in.nowMs = 9000; in.phaseSummonsAlive = 1;
		Check(s.Update(*g, in).summons.empty() && s.Shielded(), "1 echo en vie : toujours le bouclier, pas de nouvelle invocation");
		in.nowMs = 10'000; in.phaseSummonsAlive = 0;
		a = s.Update(*g, in);
		Check(a.shieldChanged && !a.shielded && !s.Shielded() && s.ActivePhase() == BossEncounterState::kNoPhase, "echos morts : bouclier leve, phase finie");

		// Chant interrompu.
		in.health = 250; in.nowMs = 20'000;
		a = s.Update(*g, in);
		uint64_t left = 0;
		Check(a.summons.size() == 1 && a.summons[0].archetypeId == 174 && a.summons[0].count == 3, "25 % : 3 echos resonants");
		Check(s.Casting(20'000, left) && left == 25'000 && !s.Shielded(), "25 % : incantation de 25 s, sans bouclier");
		in.nowMs = 20'100; in.phaseSummonsAlive = 0;
		Check(s.Update(*g, in).notices.empty() && s.Casting(20'100, left), "tick de pose : incantation maintenue");
		in.nowMs = 30'000; in.phaseSummonsAlive = 2;
		Check(s.Update(*g, in).events.empty() && s.Casting(30'000, left) && left == 15'000, "a 10 s : 15 s restantes");
		in.nowMs = 40'000; in.phaseSummonsAlive = 0;
		a = s.Update(*g, in);
		Check(a.events.empty() && a.notices.size() == 1 && a.notices[0] == "Le chant se brise." && !s.Casting(40'000, left), "resonants morts : chant interrompu");
		in.nowMs = 50'000;
		Check(s.Update(*g, in).events.empty(), "apres l'interruption : pas d'echec a l'heure prevue");

		// Mort du boss.
		in.bossAlive = false; in.health = 0; in.nowMs = 60'000;
		a = s.Update(*g, in);
		Check(HasEvent(a.events, "encounter:gardien:done") && a.notices.size() == 1 && s.Done(), "boss mort : fin signalee");
		Check(s.Update(*g, in).events.empty(), "fin signalee une seule fois");
	}

	// --- Gardien : chant abouti ---
	{
		BossEncounterState s;
		BossEncounterInput in; in.maxHealth = 1000; in.health = 1000; in.nowMs = 0;
		(void)s.Update(*g, in);
		in.health = 200; in.nowMs = 1000; // passe les deux seuils d'un coup
		BossEncounterActions a = s.Update(*g, in);
		Check(HasEvent(a.events, "encounter:gardien:eclats") && !HasEvent(a.events, "encounter:gardien:chant"), "deux seuils franchis : une phase a la fois");
		in.nowMs = 1100; (void)s.Update(*g, in);
		in.nowMs = 1200; in.phaseSummonsAlive = 0;
		a = s.Update(*g, in); // eclats morts -> phase finie, chant lance dans le meme Update
		Check(HasEvent(a.events, "encounter:gardien:chant") && a.shieldChanged && !a.shielded, "phase suivante enchainee");
		in.nowMs = 1300; (void)s.Update(*g, in);
		in.nowMs = 20'000; in.phaseSummonsAlive = 3;
		Check(s.Update(*g, in).events.empty(), "chant en cours");
		in.nowMs = 26'200;
		a = s.Update(*g, in);
		Check(HasEvent(a.events, "gardien:chant_acheve") && a.notices.size() == 1 && a.notices[0] == "Trop tard.", "chant abouti : evenement d'echec");
		in.nowMs = 27'000;
		Check(s.Update(*g, in).events.empty(), "evenement d'echec signale une seule fois");

		// Boss tue pendant un bouclier ou une incantation : tout est leve.
		BossEncounterState k;
		in = BossEncounterInput{}; in.maxHealth = 100; in.health = 50; in.nowMs = 10;
		(void)k.Update(*g, in);
		Check(k.Shielded(), "bouclier avant la mort");
		in.bossAlive = false; in.nowMs = 20;
		a = k.Update(*g, in);
		Check(a.shieldChanged && !a.shielded && !k.Shielded() && k.Done(), "mort sous bouclier : bouclier leve");
	}

	// --- Archiviste : phase des le debut, bouclier, vagues periodiques plafonnees ---
	{
		const EncounterDef* ar = lib.FindByBoss(173);
		BossEncounterState s;
		BossEncounterInput in; in.maxHealth = 500; in.health = 500; in.nowMs = 1000;
		BossEncounterActions a = s.Update(*ar, in);
		Check(a.summons.size() == 1 && a.summons[0].archetypeId == 175 && a.shielded, "100 % : porteurs invoques des le debut, bouclier");
		in.nowMs = 1100; (void)s.Update(*ar, in);
		in.nowMs = 5000; in.phaseSummonsAlive = 2;
		Check(s.Update(*ar, in).summons.empty(), "avant 20 s : pas de vague");
		in.nowMs = 21'000;
		a = s.Update(*ar, in);
		Check(a.summons.size() == 1 && a.summons[0].archetypeId == 171 && a.summons[0].count == 2 && !a.summons[0].countsForPhase, "20 s : vague de 2");
		in.nowMs = 41'000; in.reinforcementsAlive = 2;
		a = s.Update(*ar, in);
		Check(a.summons.size() == 1 && a.summons[0].count == 1, "plafond de 3 vivants : vague reduite a 1");
		in.nowMs = 61'000; in.reinforcementsAlive = 3;
		Check(s.Update(*ar, in).summons.empty(), "plafond atteint : pas de vague");
		in.nowMs = 81'000; in.phaseSummonsAlive = 0; in.reinforcementsAlive = 1;
		a = s.Update(*ar, in);
		Check(a.summons.empty() && a.shieldChanged && !a.shielded, "porteurs morts : plus de vague, bouclier leve");
	}

	// --- Groupe lie : fenetre de 8 s ---
	{
		const EncounterDef* ch = lib.FindByLinked(172);
		LinkedGroupState s;
		Check(s.Update(*ch, 3, 3, 1000) == LinkedGroupAction::None, "tous en vie : rien");
		Check(s.Update(*ch, 2, 3, 2000) == LinkedGroupAction::None, "premiere mort : la fenetre s'ouvre");
		Check(s.Update(*ch, 1, 3, 9000) == LinkedGroupAction::None, "7 s : encore dans la fenetre");
		Check(s.Update(*ch, 1, 3, 10'000) == LinkedGroupAction::Revive, "8 s avec un survivant : les morts se relevent");
		Check(s.Update(*ch, 3, 3, 10'100) == LinkedGroupAction::None, "releves : fenetre refermee");
		Check(s.Update(*ch, 2, 3, 20'000) == LinkedGroupAction::None, "nouvelle mort : nouvelle fenetre");
		Check(s.Update(*ch, 0, 3, 26'000) == LinkedGroupAction::Done && s.Done(), "tous abattus en 6 s : termine");
		Check(s.Update(*ch, 0, 3, 27'000) == LinkedGroupAction::None, "termine : signale une seule fois");
		LinkedGroupState empty;
		Check(empty.Update(*ch, 0, 0, 1) == LinkedGroupAction::None, "groupe sans membre : rien");
	}

	if (g_fail != 0) { std::printf("encounter_runtime_tests : %d echec(s)\n", g_fail); return 1; }
	std::puts("encounter_runtime_tests : OK");
	return 0;
}
