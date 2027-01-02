// Combat SP1 — tests du catalogue d'archétypes de créatures (parse + validation).

#include "src/shardd/gameplay/creature/CreatureArchetypeLibrary.h"
#include "src/shared/core/Config.h"
#include "src/shared/core/Log.h"

#include <string>

namespace
{
	using engine::server::CreatureArchetype;
	using engine::server::CreatureArchetypeLibrary;

	/// Construit une library de test sans I/O (la Config vide n'est pas utilisée
	/// par LoadFromText, seulement par Init qui n'est pas exercé ici).
	CreatureArchetypeLibrary MakeLibrary()
	{
		engine::core::Config config;
		return CreatureArchetypeLibrary(config);
	}

	const char* kValidJson = R"({
  "archetypes": [
    {
      "id": 100,
      "name": "Sanglier des collines",
      "level": 2,
      "stats": { "hp": 60, "damage": 5, "accuracy": 80.0, "rangeMeters": 2.5,
                 "critRate": 2.0, "critMult": 1.5, "attackPeriodMs": 2000 },
      "xpReward": 10,
      "model": { "mesh": "orcs", "scale": 0.9 }
    },
    {
      "id": 101,
      "name": "Loup gris",
      "level": 3,
      "stats": { "hp": 80, "damage": 7, "accuracy": 85.0, "rangeMeters": 2.0,
                 "critRate": 3.0, "critMult": 1.5, "attackPeriodMs": 1500 },
      "xpReward": 14,
      "model": { "mesh": "humains" }
    }
  ]
})";

	bool TestValidCatalog()
	{
		CreatureArchetypeLibrary library = MakeLibrary();
		std::string error;
		if (!library.LoadFromText(kValidJson, error))
		{
			LOG_ERROR(Core, "[CreatureArchetypeLibraryTests] valid catalog rejected: {}", error);
			return false;
		}
		if (library.Count() != 2) return false;
		const CreatureArchetype* boar = library.Find(100);
		if (boar == nullptr) return false;
		if (boar->hp != 60 || boar->damage != 5 || boar->xpReward != 10) return false;
		if (boar->level != 2 || boar->meshKey != "orcs") return false;
		if (boar->attackPeriodMs != 2000) return false;
		if (boar->scale < 0.89f || boar->scale > 0.91f) return false;
		if (library.Find(999) != nullptr) return false;
		LOG_INFO(Core, "[CreatureArchetypeLibraryTests] valid catalog OK");
		return true;
	}

	bool TestScaleDefaultsToOne()
	{
		CreatureArchetypeLibrary library = MakeLibrary();
		std::string error;
		if (!library.LoadFromText(kValidJson, error)) return false;
		const CreatureArchetype* wolf = library.Find(101);
		if (wolf == nullptr) return false;
		// model.scale absent → défaut 1.0.
		if (wolf->scale < 0.999f || wolf->scale > 1.001f) return false;
		LOG_INFO(Core, "[CreatureArchetypeLibraryTests] scale default OK");
		return true;
	}

	/// Monde vivant — bloc behavior : PNJ d'ambiance non attaquable, vitesse propre ;
	/// archétype sans behavior = créature attaquable ; kind inconnu rejeté.
	bool TestBehavior()
	{
		const char* json = R"({ "archetypes": [
    { "id": 200, "name": "Villageois", "level": 1,
      "stats": { "hp": 50, "damage": 0, "accuracy": 0, "rangeMeters": 1.0, "critRate": 0, "critMult": 1.0, "attackPeriodMs": 2000 },
      "xpReward": 0, "model": { "mesh": "humains" },
      "behavior": { "kind": "ambient", "moveSpeed": 1.4 } },
    { "id": 100, "name": "Sanglier", "level": 2,
      "stats": { "hp": 60, "damage": 5, "accuracy": 80, "rangeMeters": 2.5, "critRate": 2, "critMult": 1.5, "attackPeriodMs": 2000 },
      "xpReward": 10, "model": { "mesh": "orcs" } } ] })";
		CreatureArchetypeLibrary library = MakeLibrary();
		std::string error;
		if (!library.LoadFromText(json, error)) { LOG_ERROR(Core, "[CreatureArchetypeLibraryTests] behavior rejected: {}", error); return false; }
		const CreatureArchetype* v = library.Find(200);
		const CreatureArchetype* b = library.Find(100);
		if (!v || !b) return false;
		if (!v->ambient || v->attackable || v->moveSpeedMetersPerSecond < 1.39f || v->moveSpeedMetersPerSecond > 1.41f) return false;
		if (b->ambient || !b->attackable || b->moveSpeedMetersPerSecond != 0.0f) return false;
		const char* bad = R"({ "archetypes": [ { "id": 201, "name": "X", "level": 1,
      "stats": { "hp": 5, "damage": 0, "accuracy": 0, "rangeMeters": 1, "critRate": 0, "critMult": 1, "attackPeriodMs": 1000 },
      "xpReward": 0, "model": { "mesh": "humains" }, "behavior": { "kind": "fantome" } } ] })";
		CreatureArchetypeLibrary lib2 = MakeLibrary();
		if (lib2.LoadFromText(bad, error)) return false;
		LOG_INFO(Core, "[CreatureArchetypeLibraryTests] behavior OK");
		return true;
	}

	/// Seconde carte (Les Enfers) — hostilité à vue par race : garde de la Légion
	/// hostile aux humains (rayon donné), qui peuvent riposter ; défauts et rejets.
	bool TestRaceHostility()
	{
		const char* json = R"({ "archetypes": [
    { "id": 241, "name": "Legionnaire", "level": 10,
      "stats": { "hp": 500, "damage": 12, "accuracy": 85, "rangeMeters": 2.0, "critRate": 2, "critMult": 1.5, "attackPeriodMs": 2200 },
      "xpReward": 0, "model": { "mesh": "humains" },
      "behavior": { "kind": "ambient", "attackable": false, "hostileToRaces": ["humains"], "aggroRadius": 15 } },
    { "id": 200, "name": "Villageois", "level": 1,
      "stats": { "hp": 50, "damage": 0, "accuracy": 0, "rangeMeters": 1.0, "critRate": 0, "critMult": 1.0, "attackPeriodMs": 2000 },
      "xpReward": 0, "model": { "mesh": "humains" }, "behavior": { "kind": "ambient" } } ] })";
		CreatureArchetypeLibrary library = MakeLibrary();
		std::string error;
		if (!library.LoadFromText(json, error)) { LOG_ERROR(Core, "[CreatureArchetypeLibraryTests] hostility rejected: {}", error); return false; }
		const CreatureArchetype* guard = library.Find(241);
		const CreatureArchetype* villager = library.Find(200);
		if (!guard || !villager) return false;
		if (!guard->IsHostileToRace("humains") || guard->IsHostileToRace("demons") || guard->IsHostileToRace("")) return false;
		if (guard->aggroRadiusMeters < 14.99f || guard->aggroRadiusMeters > 15.01f) return false;
		// Non attaquable par défaut, sauf par une race hostile (riposte).
		if (guard->mortal || guard->guard) return false; // clés absentes : ni mortel, ni garde
		if (guard->attackable || !guard->CanBeAttackedByRace("humains") || guard->CanBeAttackedByRace("orcs")) return false;
		if (!villager->hostileToRaces.empty() || villager->IsHostileToRace("humains")
			|| villager->aggroRadiusMeters != CreatureArchetype::kDefaultAggroRadiusMeters) return false;
		for (const char* bad : {
				R"({ "archetypes": [ { "id": 1, "name": "X", "level": 1, "stats": { "hp": 5, "damage": 0, "accuracy": 0, "rangeMeters": 1, "critRate": 0, "critMult": 1, "attackPeriodMs": 1000 }, "xpReward": 0, "model": { "mesh": "humains" }, "behavior": { "mortal": "oui" } } ] })",
				R"({ "archetypes": [ { "id": 1, "name": "X", "level": 1, "stats": { "hp": 5, "damage": 0, "accuracy": 0, "rangeMeters": 1, "critRate": 0, "critMult": 1, "attackPeriodMs": 1000 }, "xpReward": 0, "model": { "mesh": "humains" }, "behavior": { "hostileToRaces": "humains" } } ] })",
				R"({ "archetypes": [ { "id": 1, "name": "X", "level": 1, "stats": { "hp": 5, "damage": 0, "accuracy": 0, "rangeMeters": 1, "critRate": 0, "critMult": 1, "attackPeriodMs": 1000 }, "xpReward": 0, "model": { "mesh": "humains" }, "behavior": { "hostileToRaces": [""] } } ] })",
				R"({ "archetypes": [ { "id": 1, "name": "X", "level": 1, "stats": { "hp": 5, "damage": 0, "accuracy": 0, "rangeMeters": 1, "critRate": 0, "critMult": 1, "attackPeriodMs": 1000 }, "xpReward": 0, "model": { "mesh": "humains" }, "behavior": { "aggroRadius": 500 } } ] })" })
		{
			CreatureArchetypeLibrary lib = MakeLibrary();
			if (lib.LoadFromText(bad, error)) return false;
		}
		// v1.0.149 — garde lunaire : hostile à tout joueur hors de la Lune Noire (faction).
		{
			const char* lune = R"({ "archetypes": [
    { "id": 261, "name": "Garde lunaire", "level": 14,
      "stats": { "hp": 600, "damage": 14, "accuracy": 85, "rangeMeters": 2.0, "critRate": 2, "critMult": 1.5, "attackPeriodMs": 2200 },
      "xpReward": 0, "model": { "mesh": "humains" },
      "behavior": { "kind": "ambient", "attackable": false, "hostileExceptFactions": ["lune_noire"], "aggroRadius": 18 } } ] })";
			CreatureArchetypeLibrary lib = MakeLibrary();
			if (!lib.LoadFromText(lune, error)) return false;
			const CreatureArchetype* g = lib.Find(261);
			if (!g || !g->HasHostility() || g->IsHostileTo("humains", "lune_noire") || !g->IsHostileTo("humains", "lumiere")
				|| !g->IsHostileTo("elfes", "") || g->CanBeAttackedBy("humains", "lune_noire") || !g->CanBeAttackedBy("nains", "naine"))
				return false;
			if (guard->IsHostileTo("demons", "lumiere") || !guard->IsHostileTo("humains", "lune_noire") || villager->HasHostility())
				return false;
			const char* vide = R"({ "archetypes": [ { "id": 1, "name": "X", "level": 1, "stats": { "hp": 5, "damage": 0, "accuracy": 0, "rangeMeters": 1, "critRate": 0, "critMult": 1, "attackPeriodMs": 1000 }, "xpReward": 0, "model": { "mesh": "humains" }, "behavior": { "hostileExceptFactions": [] } } ] })";
			CreatureArchetypeLibrary bad = MakeLibrary();
			if (bad.LoadFromText(vide, error)) return false;
		}
		LOG_INFO(Core, "[CreatureArchetypeLibraryTests] race hostility OK");
		return true;
	}

	/// Playtest MOB-01 (20/12/2026) — groupe d'entraide (`behavior.pack`, `assistRadius`) et
	/// animaux craintifs (`behavior.flee`) ; valeurs invalides refusées.
	bool TestPackAndFlee()
	{
		std::string error;
		const char* text = R"({ "archetypes": [
    { "id": 100, "name": "Sanglier", "level": 2, "stats": { "hp": 60, "damage": 5, "accuracy": 80, "rangeMeters": 2.5, "critRate": 2, "critMult": 1.5, "attackPeriodMs": 2000 },
      "xpReward": 12, "model": { "mesh": "orcs" }, "behavior": { "pack": "sanglier", "assistRadius": 18, "countsAs": 104 } },
    { "id": 102, "name": "Lapin", "level": 1, "stats": { "hp": 12, "damage": 1, "accuracy": 60, "rangeMeters": 1.5, "critRate": 0.5, "critMult": 1.2, "attackPeriodMs": 2500 },
      "xpReward": 1, "model": { "mesh": "orcs" }, "behavior": { "flee": true } },
    { "id": 103, "name": "Bandit", "level": 4, "stats": { "hp": 90, "damage": 8, "accuracy": 80, "rangeMeters": 2, "critRate": 2, "critMult": 1.5, "attackPeriodMs": 2000 },
      "xpReward": 1, "model": { "mesh": "humains" } } ] })";
		CreatureArchetypeLibrary lib = MakeLibrary();
		if (!lib.LoadFromText(text, error)) return false;
		const CreatureArchetype* boar = lib.Find(100);
		const CreatureArchetype* rabbit = lib.Find(102);
		const CreatureArchetype* bandit = lib.Find(103);
		if (!boar || boar->packGroup != "sanglier" || boar->assistRadiusMeters != 18.0f || boar->alwaysFlee) return false;
		if (boar->countsAsArchetypeId != 104u || (rabbit && rabbit->countsAsArchetypeId != 0u)) return false; // MOB-03
		if (!rabbit || !rabbit->alwaysFlee || !rabbit->packGroup.empty() || rabbit->assistRadiusMeters != 8.0f) return false;
		if (!bandit || !bandit->packGroup.empty() || bandit->alwaysFlee) return false;
		for (const char* bad : {
				R"({ "archetypes": [ { "id": 1, "name": "X", "level": 1, "stats": { "hp": 5, "damage": 0, "accuracy": 0, "rangeMeters": 1, "critRate": 0, "critMult": 1, "attackPeriodMs": 1000 }, "xpReward": 0, "model": { "mesh": "orcs" }, "behavior": { "pack": "" } } ] })",
				R"({ "archetypes": [ { "id": 1, "name": "X", "level": 1, "stats": { "hp": 5, "damage": 0, "accuracy": 0, "rangeMeters": 1, "critRate": 0, "critMult": 1, "attackPeriodMs": 1000 }, "xpReward": 0, "model": { "mesh": "orcs" }, "behavior": { "flee": "oui" } } ] })",
				R"({ "archetypes": [ { "id": 1, "name": "X", "level": 1, "stats": { "hp": 5, "damage": 0, "accuracy": 0, "rangeMeters": 1, "critRate": 0, "critMult": 1, "attackPeriodMs": 1000 }, "xpReward": 0, "model": { "mesh": "orcs" }, "behavior": { "countsAs": 0 } } ] })",
				R"({ "archetypes": [ { "id": 1, "name": "X", "level": 1, "stats": { "hp": 5, "damage": 0, "accuracy": 0, "rangeMeters": 1, "critRate": 0, "critMult": 1, "attackPeriodMs": 1000 }, "xpReward": 0, "model": { "mesh": "orcs" }, "behavior": { "assistRadius": 0 } } ] })" })
		{
			CreatureArchetypeLibrary lib2 = MakeLibrary();
			if (lib2.LoadFromText(bad, error)) return false;
		}
		LOG_INFO(Core, "[CreatureArchetypeLibraryTests] pack and flee OK");
		return true;
	}

	bool TestMissingArchetypesArray()
	{
		CreatureArchetypeLibrary library = MakeLibrary();
		std::string error;
		if (library.LoadFromText(R"({ "autre": [] })", error)) return false;
		if (error.empty()) return false;
		if (library.Count() != 0) return false;
		LOG_INFO(Core, "[CreatureArchetypeLibraryTests] missing array rejected OK");
		return true;
	}

	bool TestDuplicateIdRejected()
	{
		CreatureArchetypeLibrary library = MakeLibrary();
		std::string error;
		const char* duplicateJson = R"({
  "archetypes": [
    { "id": 100, "name": "A", "level": 1,
      "stats": { "hp": 10, "damage": 1, "accuracy": 80.0, "rangeMeters": 2.0,
                 "critRate": 0.0, "critMult": 1.5, "attackPeriodMs": 2000 },
      "xpReward": 1, "model": { "mesh": "orcs" } },
    { "id": 100, "name": "B", "level": 1,
      "stats": { "hp": 10, "damage": 1, "accuracy": 80.0, "rangeMeters": 2.0,
                 "critRate": 0.0, "critMult": 1.5, "attackPeriodMs": 2000 },
      "xpReward": 1, "model": { "mesh": "orcs" } }
  ]
})";
		if (library.LoadFromText(duplicateJson, error)) return false;
		if (library.Count() != 0) return false;
		LOG_INFO(Core, "[CreatureArchetypeLibraryTests] duplicate id rejected OK");
		return true;
	}

	bool TestZeroHpRejected()
	{
		CreatureArchetypeLibrary library = MakeLibrary();
		std::string error;
		const char* zeroHpJson = R"({
  "archetypes": [
    { "id": 100, "name": "A", "level": 1,
      "stats": { "hp": 0, "damage": 1, "accuracy": 80.0, "rangeMeters": 2.0,
                 "critRate": 0.0, "critMult": 1.5, "attackPeriodMs": 2000 },
      "xpReward": 1, "model": { "mesh": "orcs" } }
  ]
})";
		if (library.LoadFromText(zeroHpJson, error)) return false;
		LOG_INFO(Core, "[CreatureArchetypeLibraryTests] zero hp rejected OK");
		return true;
	}

	bool TestZeroAttackPeriodRejected()
	{
		CreatureArchetypeLibrary library = MakeLibrary();
		std::string error;
		const char* zeroPeriodJson = R"({
  "archetypes": [
    { "id": 100, "name": "A", "level": 1,
      "stats": { "hp": 10, "damage": 1, "accuracy": 80.0, "rangeMeters": 2.0,
                 "critRate": 0.0, "critMult": 1.5, "attackPeriodMs": 0 },
      "xpReward": 1, "model": { "mesh": "orcs" } }
  ]
})";
		if (library.LoadFromText(zeroPeriodJson, error)) return false;
		LOG_INFO(Core, "[CreatureArchetypeLibraryTests] zero attackPeriodMs rejected OK");
		return true;
	}

	bool TestMissingModelRejected()
	{
		CreatureArchetypeLibrary library = MakeLibrary();
		std::string error;
		const char* missingModelJson = R"({
  "archetypes": [
    { "id": 100, "name": "A", "level": 1,
      "stats": { "hp": 10, "damage": 1, "accuracy": 80.0, "rangeMeters": 2.0,
                 "critRate": 0.0, "critMult": 1.5, "attackPeriodMs": 2000 },
      "xpReward": 1 }
  ]
})";
		if (library.LoadFromText(missingModelJson, error)) return false;
		LOG_INFO(Core, "[CreatureArchetypeLibraryTests] missing model rejected OK");
		return true;
	}
}

int main(int argc, char** argv)
{
	(void)argc; (void)argv;
	engine::core::LogSettings logSettings;
	logSettings.level = engine::core::LogLevel::Info;
	logSettings.console = true;
	engine::core::Log::Init(logSettings);

	const bool ok = TestValidCatalog()
		&& TestScaleDefaultsToOne()
		&& TestMissingArchetypesArray()
		&& TestDuplicateIdRejected()
		&& TestZeroHpRejected()
		&& TestZeroAttackPeriodRejected()
		&& TestMissingModelRejected()
		&& TestBehavior()
		&& TestRaceHostility()
		&& TestPackAndFlee();

	if (ok) LOG_INFO(Core, "[CreatureArchetypeLibraryTests] ALL OK");
	else LOG_ERROR(Core, "[CreatureArchetypeLibraryTests] FAIL");

	engine::core::Log::Shutdown();
	return ok ? 0 : 1;
}
