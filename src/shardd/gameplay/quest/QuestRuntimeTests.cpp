// Tests du QuestRuntime — cycle de vie piloté par le joueur (SP1).
//
// Écrit une fixture JSON dans un répertoire temporaire unique (isolé du vrai
// contenu du dépôt) et pointe `paths.content` dessus via Config::SetValue,
// à l'instar de WorldEditorSessionTests.cpp (MakeTempContentDir). QuestRuntime
// n'expose pas de LoadFromText comme CreatureArchetypeLibrary : Init() lit
// toujours un fichier via FileSystem::ReadAllTextContent, donc le test passe
// par une vraie E/S disque (déterministe : un dossier temporaire par appel).

#include "src/shardd/gameplay/quest/QuestRuntime.h"
#include "src/shared/core/Config.h"
#include "src/shared/platform/FileSystem.h"

#include <filesystem>
#include <iostream>
#include <random>
#include <string>

using engine::server::QuestRuntime;
using engine::server::QuestStatus;
using engine::server::QuestState;
using engine::server::QuestStepType;
using engine::server::QuestProgressDelta;
using engine::server::QuestRepeatMode;

namespace
{
	int g_failures = 0;

	void Check(bool condition, const char* label)
	{
		if (!condition)
		{
			std::cerr << "[FAIL] " << label << "\n";
			++g_failures;
		}
	}

	/// Construit un répertoire temporaire unique sous temp_directory_path.
	/// Abort si la création échoue (test invalide sinon).
	std::filesystem::path MakeTempContentDir()
	{
		std::random_device rd;
		std::mt19937_64 rng(rd());
		const std::filesystem::path base = std::filesystem::temp_directory_path()
			/ ("lcdlln_quest_runtime_test_" + std::to_string(rng()));
		std::error_code ec;
		std::filesystem::create_directories(base, ec);
		if (ec)
		{
			std::cerr << "[FATAL] cannot create temp dir " << base.string() << ": " << ec.message() << "\n";
			std::abort();
		}
		return base;
	}

	/// Écrit `jsonBody` comme définitions de quêtes dans un content root
	/// temporaire isolé, construit une Config pointant dessus (`paths.content`)
	/// et retourne un QuestRuntime prêt à appeler Init(). Le chemin relatif
	/// reste le défaut (`quests/quest_definitions.json`) : seul le content
	/// root change, donc on ne touche pas server.quest_definitions_path.
	QuestRuntime MakeRuntimeWithFixture(const std::string& jsonBody)
	{
		const std::filesystem::path contentRoot = MakeTempContentDir();

		engine::core::Config config;
		config.SetValue("paths.content", engine::core::Config::Value{ contentRoot.string() });

		const bool written = engine::platform::FileSystem::WriteAllTextContent(
			config, "quests/quest_definitions.json", jsonBody);
		if (!written)
		{
			std::cerr << "[FATAL] cannot write quest fixture under " << contentRoot.string() << "\n";
			std::abort();
		}

		return QuestRuntime(config);
	}
}

int main()
{
	// Une définition minimale avec giver/turnIn.
	{
		const std::string json = R"JSON({
      "quests": [
        { "id": "q1", "giver": "npc:marn", "turnIn": "npc:marn",
          "prereqs": [], "steps": [ { "type": "kill", "target": "mob:1", "requiredCount": 2 } ],
          "rewards": { "xp": 10, "gold": 5, "items": [] } }
      ]
    })JSON";

		QuestRuntime runtime = MakeRuntimeWithFixture(json);
		Check(runtime.Init(), "Init charge une définition avec giver/turnIn");

		const auto* def = runtime.FindQuestDefinition("q1");
		Check(def != nullptr, "q1 trouvée");
		if (def != nullptr)
		{
			Check(def->giverId == "npc:marn", "giver parsé");
			Check(def->turnInId == "npc:marn", "turnIn parsé");
		}
	}

	// FIX.22 (11/12/2026) — chaîne « parler à » (camp de l'Oracle) dans l'ordre du handler
	// Talk du shard : l'étape « parler » est validée AVANT la liste du PNJ, la quête y est
	// donc « à rendre » dès le premier Talk ; après le rendu, la sync propose la suite
	// sans nouveau Talk.
	{
		const std::string json = R"JSON({
      "quests": [
        { "id": "appel", "giver": "npc:veilleur", "turnIn": "npc:pretresse", "prereqs": [],
          "steps": [ { "type": "talk", "target": "npc:pretresse", "requiredCount": 1 } ],
          "rewards": { "xp": 10, "gold": 0, "items": [] } },
        { "id": "echos", "giver": "npc:pretresse", "turnIn": "npc:pretresse", "prereqs": [ "appel" ],
          "steps": [ { "type": "kill", "target": "mob:gardien", "requiredCount": 1 } ],
          "rewards": { "xp": 20, "gold": 0, "items": [] } }
      ]
    })JSON";
		QuestRuntime runtime = MakeRuntimeWithFixture(json);
		Check(runtime.Init(), "FIX.22 : chaine chargee");
		std::vector<QuestState> states;
		std::vector<QuestProgressDelta> deltas;
		Check(runtime.SyncQuestStates(states, deltas) && states.size() == 2, "FIX.22 : sync initiale");
		QuestState* appel = nullptr;
		QuestState* echos = nullptr;
		for (QuestState& st : states)
		{
			if (st.questId == "appel") appel = &st;
			if (st.questId == "echos") echos = &st;
		}
		Check(appel != nullptr && echos != nullptr && echos->status == QuestStatus::Locked, "FIX.22 : suite verrouillee");
		if (appel != nullptr && echos != nullptr)
		{
			const auto* defAppel = runtime.FindQuestDefinition("appel");
			runtime.MarkAccepted(*appel, *defAppel, 1000);
			deltas.clear();
			runtime.ApplyEvent(states, QuestStepType::Talk, "npc:pretresse", 1, deltas);
			Check(appel->status == QuestStatus::ReadyToTurnIn && runtime.CanTurnIn(*appel, *defAppel, "npc:pretresse"),
				"FIX.22 : premier Talk -> a rendre au meme PNJ (avant construction de la liste)");
			Check(runtime.MarkCompleted(*appel, 2000), "FIX.22 : rendu");
			deltas.clear();
			Check(runtime.SyncQuestStates(states, deltas) && echos->status == QuestStatus::Offered,
				"FIX.22 : apres rendu, la suite est proposee sans nouveau Talk");
			bool echosDelta = false;
			for (const QuestProgressDelta& d : deltas)
				echosDelta = echosDelta || (d.questId == "echos" && d.status == QuestStatus::Offered);
			Check(echosDelta, "FIX.22 : delta de la suite envoye au client");
		}
	}

	// Rejet : quête sans giver.
	{
		const std::string bad = R"JSON({ "quests": [
          { "id": "nogiver", "turnIn": "npc:x", "prereqs": [],
            "steps": [ { "type": "talk", "target": "npc:x", "requiredCount": 1 } ],
            "rewards": { "xp": 1, "gold": 0, "items": [] } } ] })JSON";

		QuestRuntime badRuntime = MakeRuntimeWithFixture(bad);
		Check(!badRuntime.Init(), "Init rejette une quête sans giver");
	}

	// Rejet : quête sans turnIn.
	{
		const std::string bad = R"JSON({ "quests": [
          { "id": "noturnin", "giver": "npc:x", "prereqs": [],
            "steps": [ { "type": "talk", "target": "npc:x", "requiredCount": 1 } ],
            "rewards": { "xp": 1, "gold": 0, "items": [] } } ] })JSON";

		QuestRuntime badRuntime = MakeRuntimeWithFixture(bad);
		Check(!badRuntime.Init(), "Init rejette une quête sans turnIn");
	}

	// Transitions pilotées par le joueur : Offered → Active (accept) →
	// ReadyToTurnIn (dernière étape complétée, sans récompense auto) → turn-in.
	{
		const std::string json = R"JSON({
      "quests": [
        { "id": "q1", "giver": "npc:marn", "turnIn": "npc:marn",
          "prereqs": [], "steps": [ { "type": "kill", "target": "mob:1", "requiredCount": 2 } ],
          "rewards": { "xp": 10, "gold": 5, "items": [] } }
      ]
    })JSON";

		QuestRuntime runtime = MakeRuntimeWithFixture(json);
		Check(runtime.Init(), "Init charge q1 pour le test de transitions");

		std::vector<QuestState> states;
		std::vector<QuestProgressDelta> deltas;
		Check(runtime.SyncQuestStates(states, deltas), "sync OK");
		// q1 sans prérequis → Offered (PAS Active).
		Check(states.size() == 1 && states[0].status == QuestStatus::Offered,
		      "prérequis remplis → Offered");

		const auto* def = runtime.FindQuestDefinition("q1");
		Check(def != nullptr, "def q1");
		Check(runtime.CanAccept(states[0], *def, "npc:marn"), "accept au bon giver");
		Check(!runtime.CanAccept(states[0], *def, "npc:autre"), "refus mauvais giver");

		// Simuler l'accept : Offered → Active.
		states[0].status = QuestStatus::Active;

		// Progresser : 1 kill (pas assez) reste Active.
		deltas.clear();
		runtime.ApplyEvent(states, QuestStepType::Kill, "mob:1", 1, deltas);
		Check(states[0].status == QuestStatus::Active, "1/2 kill → reste Active");

		// 2e kill → ReadyToTurnIn, SANS reward dans le delta.
		deltas.clear();
		runtime.ApplyEvent(states, QuestStepType::Kill, "mob:1", 1, deltas);
		Check(states[0].status == QuestStatus::ReadyToTurnIn, "2/2 kill → ReadyToTurnIn");
		bool anyReward = false;
		for (const auto& d : deltas)
			if (d.rewardExperience != 0 || d.rewardGold != 0 || !d.rewardItems.empty()) anyReward = true;
		Check(!anyReward, "aucune récompense au passage ReadyToTurnIn");

		Check(runtime.CanTurnIn(states[0], *def, "npc:marn"), "turn-in au bon PNJ");
		Check(!runtime.CanTurnIn(states[0], *def, "npc:autre"), "refus turn-in mauvais PNJ");

		const auto* reward = runtime.TakeRewardOnTurnIn(*def);
		Check(reward != nullptr && reward->experience == 10, "reward exposé au turn-in");
	}

	// EXT-1 — Exclusion mutuelle : A exclut B. Fixture partagée pour les cas
	// (a)..(d). A et B sont sans prérequis (donc naturellement Offered), A
	// déclarant "excludes": ["qB"] ; B ne déclare rien (test de symétrie).
	{
		const std::string json = R"JSON({
      "quests": [
        { "id": "qA", "giver": "npc:marn", "turnIn": "npc:marn",
          "prereqs": [], "excludes": [ "qB" ],
          "steps": [ { "type": "kill", "target": "mob:1", "requiredCount": 1 } ],
          "rewards": { "xp": 10, "gold": 5, "items": [] } },
        { "id": "qB", "giver": "npc:marn", "turnIn": "npc:marn",
          "prereqs": [],
          "steps": [ { "type": "kill", "target": "mob:2", "requiredCount": 1 } ],
          "rewards": { "xp": 10, "gold": 5, "items": [] } }
      ]
    })JSON";

		QuestRuntime runtime = MakeRuntimeWithFixture(json);
		Check(runtime.Init(), "Init charge qA (excludes qB) + qB");

		const auto* defA = runtime.FindQuestDefinition("qA");
		const auto* defB = runtime.FindQuestDefinition("qB");
		Check(defA != nullptr && defB != nullptr, "qA et qB trouvées");
		if (defA != nullptr && defB != nullptr)
		{
			Check(defA->excludedQuestIds.size() == 1 && defA->excludedQuestIds[0] == "qB",
			      "excludes parsé sur qA");
			Check(defB->excludedQuestIds.empty(), "qB sans excludes (rétro-compat champ absent)");

			std::vector<QuestState> states;
			std::vector<QuestProgressDelta> deltas;
			Check(runtime.SyncQuestStates(states, deltas), "sync initiale OK");
			// (d) Aucune quête engagée → les deux sont seulement Offered → aucun blocage.
			const size_t iA = 0, iB = 1; // ordre = ordre des définitions
			Check(states.size() == 2, "deux états créés");
			bool bothOffered = states.size() == 2
				&& states[iA].status == QuestStatus::Offered
				&& states[iB].status == QuestStatus::Offered;
			Check(bothOffered, "(d) A et B Offered quand rien n'est engagé");
			Check(!runtime.IsBlockedByExclusion(states, *defB),
			      "(d) B non bloquée quand A seulement Offered");
			Check(!runtime.IsBlockedByExclusion(states, *defA),
			      "(d) A non bloquée quand B seulement Offered");

			// Engager A (Offered → Active), comme le ferait un accept.
			states[iA].status = QuestStatus::Active;

			// (b) IsBlockedByExclusion(B) vrai quand A engagée (Active).
			Check(runtime.IsBlockedByExclusion(states, *defB),
			      "(b) B bloquée quand A Active (sens direct : A exclut B)");
			// (c) Symétrie : B ne déclare pas A, mais reste bloquée.
			Check(runtime.IsBlockedByExclusion(states, *defB),
			      "(c) symétrie : B bloquée même sans déclarer A");
			// A n'est pas bloquée par elle-même.
			Check(!runtime.IsBlockedByExclusion(states, *defA),
			      "A non bloquée par sa propre exclusion");

			// (a) offer-sync : re-sync ne doit PAS repasser B à Offered (reste Locked).
			deltas.clear();
			Check(runtime.SyncQuestStates(states, deltas), "re-sync avec A engagée OK");
			Check(states[iB].status == QuestStatus::Locked,
			      "(a) offer-sync garde B Locked quand A engagée");

			// (b) idem quand A est Completed (statut terminal, toujours « engagée »).
			states[iA].status = QuestStatus::Completed;
			Check(runtime.IsBlockedByExclusion(states, *defB),
			      "(b) B bloquée quand A Completed");
		}
	}

	// EXT-1 (e) — Rétro-compat : une quête sans "excludes" se comporte à
	// l'identique (Offered malgré une autre quête engagée).
	{
		const std::string json = R"JSON({
      "quests": [
        { "id": "qX", "giver": "npc:marn", "turnIn": "npc:marn",
          "prereqs": [],
          "steps": [ { "type": "kill", "target": "mob:1", "requiredCount": 1 } ],
          "rewards": { "xp": 10, "gold": 5, "items": [] } },
        { "id": "qY", "giver": "npc:marn", "turnIn": "npc:marn",
          "prereqs": [],
          "steps": [ { "type": "kill", "target": "mob:2", "requiredCount": 1 } ],
          "rewards": { "xp": 10, "gold": 5, "items": [] } }
      ]
    })JSON";

		QuestRuntime runtime = MakeRuntimeWithFixture(json);
		Check(runtime.Init(), "(e) Init charge qX/qY sans excludes");

		const auto* defY = runtime.FindQuestDefinition("qY");
		Check(defY != nullptr, "(e) qY trouvée");

		std::vector<QuestState> states;
		std::vector<QuestProgressDelta> deltas;
		Check(runtime.SyncQuestStates(states, deltas), "(e) sync OK");
		Check(states.size() == 2, "(e) deux états créés");
		if (states.size() == 2)
		{
			states[0].status = QuestStatus::Active; // qX engagée
			deltas.clear();
			Check(runtime.SyncQuestStates(states, deltas), "(e) re-sync OK");
			// Sans excludes, qY reste proposée malgré qX engagée.
			Check(states[1].status == QuestStatus::Offered,
			      "(e) qY reste Offered (aucun excludes déclaré)");
			if (defY != nullptr)
			{
				Check(!runtime.IsBlockedByExclusion(states, *defY),
				      "(e) qY jamais bloquée sans excludes");
			}
		}
	}

	// EXT-2 — parse repeat/cooldownHours/autoComplete.
	{
		const std::string json = R"JSON({
      "quests": [
        { "id": "daily1", "giver": "npc:marn", "turnIn": "npc:marn",
          "prereqs": [], "repeat": "daily", "autoComplete": true,
          "steps": [ { "type": "kill", "target": "mob:1", "requiredCount": 1 } ],
          "rewards": { "xp": 10, "gold": 5, "items": [] } }
      ]
    })JSON";

		QuestRuntime runtime = MakeRuntimeWithFixture(json);
		Check(runtime.Init(), "EXT-2 Init charge daily1 (repeat=daily, autoComplete)");
		const auto* def = runtime.FindQuestDefinition("daily1");
		Check(def != nullptr, "EXT-2 daily1 trouvée");
		if (def != nullptr)
		{
			Check(def->repeatMode == QuestRepeatMode::Daily, "EXT-2 repeat=daily → Daily");
			Check(def->autoComplete, "EXT-2 autoComplete=true parsé");
		}
	}

	// EXT-2 — rétro-compat : sans champs repeat/autoComplete → None/false.
	{
		const std::string json = R"JSON({
      "quests": [
        { "id": "legacy1", "giver": "npc:marn", "turnIn": "npc:marn",
          "prereqs": [], "steps": [ { "type": "kill", "target": "mob:1", "requiredCount": 1 } ],
          "rewards": { "xp": 10, "gold": 5, "items": [] } }
      ]
    })JSON";

		QuestRuntime runtime = MakeRuntimeWithFixture(json);
		Check(runtime.Init(), "EXT-2 Init charge legacy1 (aucun champ EXT-2)");
		const auto* def = runtime.FindQuestDefinition("legacy1");
		Check(def != nullptr, "EXT-2 legacy1 trouvée");
		if (def != nullptr)
		{
			Check(def->repeatMode == QuestRepeatMode::None, "EXT-2 repeat absent → None (rétro-compat)");
			Check(!def->autoComplete, "EXT-2 autoComplete absent → false (rétro-compat)");
			Check(def->cooldownHours == 0, "EXT-2 cooldownHours absent → 0");
		}
	}

	// EXT-2 — cooldown valide (cooldownHours > 0).
	{
		const std::string json = R"JSON({
      "quests": [
        { "id": "cd1", "giver": "npc:marn", "turnIn": "npc:marn",
          "prereqs": [], "repeat": "cooldown", "cooldownHours": 6,
          "steps": [ { "type": "kill", "target": "mob:1", "requiredCount": 1 } ],
          "rewards": { "xp": 10, "gold": 5, "items": [] } }
      ]
    })JSON";

		QuestRuntime runtime = MakeRuntimeWithFixture(json);
		Check(runtime.Init(), "EXT-2 Init charge cd1 (cooldown 6h)");
		const auto* def = runtime.FindQuestDefinition("cd1");
		Check(def != nullptr, "EXT-2 cd1 trouvée");
		if (def != nullptr)
		{
			Check(def->repeatMode == QuestRepeatMode::Cooldown, "EXT-2 repeat=cooldown → Cooldown");
			Check(def->cooldownHours == 6, "EXT-2 cooldownHours=6 parsé");
		}
	}

	// EXT-2 — rejet : cooldown sans cooldownHours (défaut 0).
	{
		const std::string bad = R"JSON({ "quests": [
          { "id": "cdbad", "giver": "npc:marn", "turnIn": "npc:marn",
            "prereqs": [], "repeat": "cooldown",
            "steps": [ { "type": "kill", "target": "mob:1", "requiredCount": 1 } ],
            "rewards": { "xp": 1, "gold": 0, "items": [] } } ] })JSON";

		QuestRuntime runtime = MakeRuntimeWithFixture(bad);
		Check(!runtime.Init(), "EXT-2 Init rejette cooldown sans cooldownHours");
	}

	// EXT-2 — rejet : cooldown avec cooldownHours == 0.
	{
		const std::string bad = R"JSON({ "quests": [
          { "id": "cdzero", "giver": "npc:marn", "turnIn": "npc:marn",
            "prereqs": [], "repeat": "cooldown", "cooldownHours": 0,
            "steps": [ { "type": "kill", "target": "mob:1", "requiredCount": 1 } ],
            "rewards": { "xp": 1, "gold": 0, "items": [] } } ] })JSON";

		QuestRuntime runtime = MakeRuntimeWithFixture(bad);
		Check(!runtime.Init(), "EXT-2 Init rejette cooldown avec cooldownHours 0");
	}

	// EXT-2 — rejet : mode repeat invalide.
	{
		const std::string bad = R"JSON({ "quests": [
          { "id": "bogus", "giver": "npc:marn", "turnIn": "npc:marn",
            "prereqs": [], "repeat": "bogus",
            "steps": [ { "type": "kill", "target": "mob:1", "requiredCount": 1 } ],
            "rewards": { "xp": 1, "gold": 0, "items": [] } } ] })JSON";

		QuestRuntime runtime = MakeRuntimeWithFixture(bad);
		Check(!runtime.Init(), "EXT-2 Init rejette repeat invalide");
	}

	// EXT-2 — autoComplete : la dernière étape complétée passe Completed
	// (pas ReadyToTurnIn). Un jumeau autoComplete=false reste ReadyToTurnIn.
	{
		const std::string json = R"JSON({
      "quests": [
        { "id": "qauto", "giver": "npc:marn", "turnIn": "npc:marn",
          "prereqs": [], "autoComplete": true,
          "steps": [ { "type": "kill", "target": "mob:1", "requiredCount": 1 } ],
          "rewards": { "xp": 10, "gold": 5, "items": [] } },
        { "id": "qmanual", "giver": "npc:marn", "turnIn": "npc:marn",
          "prereqs": [], "autoComplete": false,
          "steps": [ { "type": "kill", "target": "mob:2", "requiredCount": 1 } ],
          "rewards": { "xp": 10, "gold": 5, "items": [] } }
      ]
    })JSON";

		QuestRuntime runtime = MakeRuntimeWithFixture(json);
		Check(runtime.Init(), "EXT-2 Init charge qauto/qmanual");

		std::vector<QuestState> states;
		std::vector<QuestProgressDelta> deltas;
		Check(runtime.SyncQuestStates(states, deltas), "EXT-2 sync OK");
		Check(states.size() == 2, "EXT-2 deux états créés");
		if (states.size() == 2)
		{
			// Accepter les deux (Offered → Active).
			states[0].status = QuestStatus::Active;
			states[1].status = QuestStatus::Active;

			// Compléter l'étape de qauto → Completed (auto).
			deltas.clear();
			runtime.ApplyEvent(states, QuestStepType::Kill, "mob:1", 1, deltas);
			Check(states[0].status == QuestStatus::Completed,
			      "EXT-2 autoComplete → Completed (pas ReadyToTurnIn)");
			bool sawAutoCompletedDelta = false;
			for (const auto& d : deltas)
				if (d.questId == "qauto" && d.status == QuestStatus::Completed) sawAutoCompletedDelta = true;
			Check(sawAutoCompletedDelta, "EXT-2 delta qauto porte le statut Completed");

			// Compléter l'étape de qmanual → ReadyToTurnIn (inchangé).
			deltas.clear();
			runtime.ApplyEvent(states, QuestStepType::Kill, "mob:2", 1, deltas);
			Check(states[1].status == QuestStatus::ReadyToTurnIn,
			      "EXT-2 autoComplete=false → ReadyToTurnIn (inchangé)");
		}
	}

	// EXT-2 — ShouldRepeatReset : helpers purs (now/completedAt fixes, pas d'horloge).
	{
		using engine::server::ShouldRepeatReset;
		using engine::server::UtcDayIndex;
		using engine::server::UtcWeekIndex;

		constexpr uint64_t kDayMs  = 86400000ULL;
		constexpr uint64_t kHourMs = 3600000ULL;

		// None → jamais de reset.
		Check(!ShouldRepeatReset(QuestRepeatMode::None, 0, 1000, 999999999ULL),
		      "EXT-2 ShouldRepeatReset None → false");

		// Repeatable → toujours vrai (même completedAt==now).
		Check(ShouldRepeatReset(QuestRepeatMode::Repeatable, 0, 42, 42),
		      "EXT-2 ShouldRepeatReset Repeatable → true");

		// Daily : même jour → false, jour suivant → true. On place completedAt juste
		// avant une borne minuit UTC (fin du jour N) et now juste après (début N+1).
		const uint64_t dayBoundary = 20000ULL * kDayMs; // minuit UTC du jour 20000
		Check(UtcDayIndex(dayBoundary - 1) == 19999ULL, "EXT-2 UtcDayIndex avant borne = 19999");
		Check(UtcDayIndex(dayBoundary) == 20000ULL, "EXT-2 UtcDayIndex à la borne = 20000");
		Check(!ShouldRepeatReset(QuestRepeatMode::Daily, 0, dayBoundary + 10, dayBoundary + 20),
		      "EXT-2 Daily même jour → false");
		Check(ShouldRepeatReset(QuestRepeatMode::Daily, 0, dayBoundary - 10, dayBoundary + 10),
		      "EXT-2 Daily jour suivant → true");

		// Weekly : borne lundi. UtcWeekIndex = (day + 3) / 7. Un jour d tel que
		// (d+3)%7==0 est un lundi : d=4 → (4+3)/7=1. Le jour 4 = lundi 1970-01-05
		// (l'epoch 0 est un jeudi). completedAt le dimanche (jour 3), now le lundi
		// (jour 4) : la borne de semaine est franchie.
		Check(UtcWeekIndex(3ULL * kDayMs) != UtcWeekIndex(4ULL * kDayMs),
		      "EXT-2 UtcWeekIndex change entre dimanche(j3) et lundi(j4)");
		Check(UtcWeekIndex(4ULL * kDayMs) == UtcWeekIndex(10ULL * kDayMs),
		      "EXT-2 UtcWeekIndex identique lundi(j4)..dimanche(j10)");
		Check(ShouldRepeatReset(QuestRepeatMode::Weekly, 0, 3ULL * kDayMs, 4ULL * kDayMs),
		      "EXT-2 Weekly passe la borne lundi → true");
		Check(!ShouldRepeatReset(QuestRepeatMode::Weekly, 0, 4ULL * kDayMs, 5ULL * kDayMs),
		      "EXT-2 Weekly même semaine → false");

		// Cooldown : écoulé >= heures → true, sinon false, completedAt==0 → false.
		const uint64_t base = 1000ULL * kDayMs;
		Check(ShouldRepeatReset(QuestRepeatMode::Cooldown, 6, base, base + 6 * kHourMs),
		      "EXT-2 Cooldown exactement 6h écoulées → true");
		Check(ShouldRepeatReset(QuestRepeatMode::Cooldown, 6, base, base + 7 * kHourMs),
		      "EXT-2 Cooldown 7h écoulées → true");
		Check(!ShouldRepeatReset(QuestRepeatMode::Cooldown, 6, base, base + 5 * kHourMs),
		      "EXT-2 Cooldown 5h < 6h → false");
		Check(!ShouldRepeatReset(QuestRepeatMode::Cooldown, 6, 0, base + 100 * kHourMs),
		      "EXT-2 Cooldown completedAt==0 → false (jamais complétée)");
	}

	// EXT-2 — ApplyRepeatResets : Completed daily ancien → Locked + delta + steps zéro ;
	// Completed None → inchangé ; Completed daily aujourd'hui → inchangé.
	{
		const std::string json = R"JSON({
      "quests": [
        { "id": "qdaily", "giver": "npc:marn", "turnIn": "npc:marn",
          "prereqs": [], "repeat": "daily",
          "steps": [ { "type": "kill", "target": "mob:1", "requiredCount": 3 } ],
          "rewards": { "xp": 10, "gold": 5, "items": [] } },
        { "id": "qonce", "giver": "npc:marn", "turnIn": "npc:marn",
          "prereqs": [],
          "steps": [ { "type": "kill", "target": "mob:2", "requiredCount": 2 } ],
          "rewards": { "xp": 10, "gold": 5, "items": [] } }
      ]
    })JSON";

		QuestRuntime runtime = MakeRuntimeWithFixture(json);
		Check(runtime.Init(), "EXT-2 Init charge qdaily/qonce pour ApplyRepeatResets");

		constexpr uint64_t kDayMs = 86400000ULL;
		const uint64_t nowMs = 30000ULL * kDayMs + 12 * 3600000ULL; // milieu du jour 30000

		// Cas 1 : qdaily Completed complétée hier → doit reset.
		{
			std::vector<QuestState> states;
			QuestState d{}; d.questId = "qdaily"; d.status = QuestStatus::Completed;
			d.stepProgressCounts = { 3u }; d.completedAtEpochMs = 29999ULL * kDayMs + 100; // jour 29999
			states.push_back(d);
			QuestState o{}; o.questId = "qonce"; o.status = QuestStatus::Completed;
			o.stepProgressCounts = { 2u }; o.completedAtEpochMs = 29999ULL * kDayMs + 100;
			states.push_back(o);

			std::vector<QuestProgressDelta> deltas;
			const bool changed = runtime.ApplyRepeatResets(states, nowMs, deltas);
			Check(changed, "EXT-2 ApplyRepeatResets signale un changement");
			Check(states[0].status == QuestStatus::Locked, "EXT-2 qdaily repasse Locked");
			Check(states[0].stepProgressCounts.size() == 1 && states[0].stepProgressCounts[0] == 0u,
			      "EXT-2 qdaily steps remis à zéro");
			// qonce (mode None) reste Completed.
			Check(states[1].status == QuestStatus::Completed, "EXT-2 qonce (None) reste Completed");
			Check(states[1].stepProgressCounts[0] == 2u, "EXT-2 qonce steps inchangés");
			bool sawDailyDelta = false, sawOnceDelta = false;
			for (const auto& dl : deltas)
			{
				if (dl.questId == "qdaily" && dl.status == QuestStatus::Locked) sawDailyDelta = true;
				if (dl.questId == "qonce") sawOnceDelta = true;
			}
			Check(sawDailyDelta, "EXT-2 delta Locked émis pour qdaily");
			Check(!sawOnceDelta, "EXT-2 aucun delta pour qonce (inchangée)");
		}

		// Cas 2 : qdaily complétée aujourd'hui → pas de reset.
		{
			std::vector<QuestState> states;
			QuestState d{}; d.questId = "qdaily"; d.status = QuestStatus::Completed;
			d.stepProgressCounts = { 3u }; d.completedAtEpochMs = 30000ULL * kDayMs + 1000; // même jour que now
			states.push_back(d);

			std::vector<QuestProgressDelta> deltas;
			const bool changed = runtime.ApplyRepeatResets(states, nowMs, deltas);
			Check(!changed, "EXT-2 ApplyRepeatResets : rien à reset le même jour");
			Check(states[0].status == QuestStatus::Completed, "EXT-2 qdaily complétée aujourd'hui reste Completed");
			Check(deltas.empty(), "EXT-2 aucun delta quand rien ne change");
		}
	}

	// EXT-3 — parse du flag partyShared (défaut false + true lu).
	{
		const std::string json = R"JSON({
      "quests": [
        { "id": "shared1", "giver": "npc:marn", "turnIn": "npc:marn",
          "prereqs": [], "partyShared": true,
          "steps": [ { "type": "kill", "target": "mob:1", "requiredCount": 1 } ],
          "rewards": { "xp": 10, "gold": 5, "items": [] } },
        { "id": "solo1", "giver": "npc:marn", "turnIn": "npc:marn",
          "prereqs": [],
          "steps": [ { "type": "kill", "target": "mob:2", "requiredCount": 1 } ],
          "rewards": { "xp": 10, "gold": 5, "items": [] } }
      ]
    })JSON";

		QuestRuntime runtime = MakeRuntimeWithFixture(json);
		Check(runtime.Init(), "EXT-3 Init charge shared1 (partyShared) + solo1");
		const auto* shared = runtime.FindQuestDefinition("shared1");
		const auto* solo = runtime.FindQuestDefinition("solo1");
		Check(shared != nullptr && solo != nullptr, "EXT-3 shared1/solo1 trouvées");
		if (shared != nullptr && solo != nullptr)
		{
			Check(shared->partyShared, "EXT-3 partyShared=true parsé");
			Check(!solo->partyShared, "EXT-3 partyShared absent → false (rétro-compat)");
		}
	}

	// EXT-3 — filtre ApplyEvent(onlyPartyShared) : deux quêtes Active avec une
	// étape kill matchante, une partyShared:true une :false. onlyPartyShared=true
	// n'avance QUE la partagée ; le défaut (false) avance les deux (non-régression).
	{
		const std::string json = R"JSON({
      "quests": [
        { "id": "qshared", "giver": "npc:marn", "turnIn": "npc:marn",
          "prereqs": [], "partyShared": true,
          "steps": [ { "type": "kill", "target": "mob:1", "requiredCount": 3 } ],
          "rewards": { "xp": 10, "gold": 5, "items": [] } },
        { "id": "qsolo", "giver": "npc:marn", "turnIn": "npc:marn",
          "prereqs": [], "partyShared": false,
          "steps": [ { "type": "kill", "target": "mob:1", "requiredCount": 3 } ],
          "rewards": { "xp": 10, "gold": 5, "items": [] } }
      ]
    })JSON";

		QuestRuntime runtime = MakeRuntimeWithFixture(json);
		Check(runtime.Init(), "EXT-3 Init charge qshared/qsolo pour le filtre");

		// Cas A : onlyPartyShared=true → seule qshared avance.
		{
			std::vector<QuestState> states;
			std::vector<QuestProgressDelta> deltas;
			Check(runtime.SyncQuestStates(states, deltas), "EXT-3 sync (filtre) OK");
			Check(states.size() == 2, "EXT-3 deux états créés (filtre)");
			if (states.size() == 2)
			{
				states[0].status = QuestStatus::Active; // qshared
				states[1].status = QuestStatus::Active; // qsolo

				deltas.clear();
				const bool advanced = runtime.ApplyEvent(
					states, QuestStepType::Kill, "mob:1", 1, deltas, /*onlyPartyShared=*/true);
				Check(advanced, "EXT-3 onlyPartyShared=true progresse au moins une quête");
				Check(states[0].stepProgressCounts[0] == 1u,
				      "EXT-3 onlyPartyShared=true avance qshared (partagée)");
				Check(states[1].stepProgressCounts[0] == 0u,
				      "EXT-3 onlyPartyShared=true n'avance PAS qsolo (non partagée)");
				bool sawSoloDelta = false;
				for (const auto& d : deltas)
					if (d.questId == "qsolo") sawSoloDelta = true;
				Check(!sawSoloDelta, "EXT-3 aucun delta pour qsolo sous onlyPartyShared=true");
			}
		}

		// Cas B (non-régression) : défaut (onlyPartyShared=false) → les deux avancent.
		{
			std::vector<QuestState> states;
			std::vector<QuestProgressDelta> deltas;
			Check(runtime.SyncQuestStates(states, deltas), "EXT-3 sync (défaut) OK");
			if (states.size() == 2)
			{
				states[0].status = QuestStatus::Active;
				states[1].status = QuestStatus::Active;

				deltas.clear();
				runtime.ApplyEvent(states, QuestStepType::Kill, "mob:1", 1, deltas);
				Check(states[0].stepProgressCounts[0] == 1u,
				      "EXT-3 défaut avance qshared");
				Check(states[1].stepProgressCounts[0] == 1u,
				      "EXT-3 défaut avance aussi qsolo (non-régression)");
			}
		}
	}

	// =====================================================================
	// QST-20 (02/01/2027) — un PNJ donne ses quêtes l'une après l'autre.
	// =====================================================================
	{
		using engine::server::QuestPlayerProfile;
		const std::string json = R"JSON({ "quests": [
        { "id": "a1", "giver": "npc:a", "turnIn": "npc:a", "steps": [ { "type": "kill", "target": "mob:1" } ], "rewards": { "xp": 1 } },
        { "id": "a_niv9", "giver": "npc:a", "turnIn": "npc:a", "minLevel": 9, "steps": [ { "type": "kill", "target": "mob:1" } ], "rewards": { "xp": 1 } },
        { "id": "a_groupe", "giver": "npc:a", "turnIn": "npc:a", "kind": "group", "steps": [ { "type": "kill", "target": "mob:1" } ], "rewards": { "xp": 1 } },
        { "id": "a2", "giver": "npc:a", "turnIn": "npc:a", "steps": [ { "type": "kill", "target": "mob:1" } ], "rewards": { "xp": 1 } },
        { "id": "a3", "giver": "npc:a", "turnIn": "npc:a", "steps": [ { "type": "kill", "target": "mob:1" } ], "rewards": { "xp": 1 } },
        { "id": "b1", "giver": "npc:b", "turnIn": "npc:b", "steps": [ { "type": "kill", "target": "mob:1" } ], "rewards": { "xp": 1 } } ] })JSON";
		QuestRuntime runtime = MakeRuntimeWithFixture(json);
		Check(runtime.Init(), "QST-20 : définitions chargées");
		std::vector<QuestState> states;
		std::vector<QuestProgressDelta> deltas;
		(void)runtime.SyncQuestStates(states, deltas);
		const QuestPlayerProfile novice{ "", "", 1 }, veteran{ "", "", 9 };
		const auto held = [&](const char* id, const QuestPlayerProfile& who) {
			return runtime.IsHeldByGiverQueue(states, *runtime.FindQuestDefinition(id), who);
		};
		const auto set = [&](const char* id, QuestStatus status) {
			for (QuestState& s : states)
				if (s.questId == id) { s.status = status; s.completionCount = status == QuestStatus::Completed ? 1u : s.completionCount; }
		};
		Check(!held("a1", novice) && held("a2", novice) && held("a3", novice), "QST-20 : seule la première est ouverte");
		Check(!held("b1", novice) && !held("a_groupe", novice), "QST-20 : autre PNJ et quête de groupe libres");
		set("a1", QuestStatus::Active);
		Check(held("a2", novice) && held("a3", novice) && !held("b1", novice), "QST-20 : en cours, les suivantes attendent");
		set("a1", QuestStatus::ReadyToTurnIn);
		Check(held("a2", novice), "QST-20 : pas encore rendue, la suivante attend");
		set("a1", QuestStatus::Completed);
		Check(!held("a2", novice) && held("a3", novice), "QST-20 : rendue, la suivante s'ouvre ; niveau trop bas = ne retient pas");
		Check(held("a2", veteran) && !held("a_niv9", veteran), "QST-20 : niveau atteint, la quête reprend sa place");
		set("a_groupe", QuestStatus::Active);
		Check(!held("a2", novice), "QST-20 : une quête de groupe en cours ne retient rien");
		set("a2", QuestStatus::Failed);
		Check(!held("a3", novice), "QST-20 : un échec définitif ne bloque pas la suite");
		// Joueur d'avant la règle, deux quêtes déjà en cours : il les garde, la troisième attend.
		set("a1", QuestStatus::Active); set("a2", QuestStatus::Active);
		Check(held("a3", novice), "QST-20 : anciennes quêtes multiples conservées");
	}

	// =====================================================================
	// Lot 3 (08/12/2026) — types, conditions, échec, abandon, historique,
	// nouveaux objectifs, délai, aide après réussite.
	// =====================================================================
	{
		using engine::server::CheckQuestEligibility;
		using engine::server::QuestEligibility;
		using engine::server::QuestKind;
		using engine::server::QuestPlayerProfile;
		const uint64_t kDayMs = 86400000ULL;
		const uint64_t t0 = 20000ULL * kDayMs + 3600000ULL; // un jour quelconque, 01:00 UTC

		const std::string json = R"JSON({
      "quests": [
        { "id": "cond", "giver": "npc:a", "turnIn": "npc:a", "kind": "faction",
          "factions": ["lune_noire", "justice"], "classes": ["mage"], "minLevel": 5, "maxLevel": 20,
          "steps": [ { "type": "talk", "target": "npc:a" } ], "rewards": { "xp": 100 } },
        { "id": "objets", "giver": "npc:a", "turnIn": "npc:a", "kind": "main",
          "steps": [
            { "type": "interact", "target": "mechanism:levier" },
            { "type": "investigate", "target": "object:indice", "requiredCount": 3 },
            { "type": "rescue", "target": "object:cage" },
            { "type": "explore", "target": "spot:belvedere" },
            { "type": "craft", "target": "item:7001", "requiredCount": 2 },
            { "type": "deliver", "target": "npc:b", "item": 2003, "requiredCount": 4 } ],
          "rewards": { "xp": 100 } },
        { "id": "course", "giver": "npc:a", "turnIn": "npc:a", "timeLimitSeconds": 90, "autoComplete": true,
          "steps": [ { "type": "explore", "target": "spot:arrivee" } ], "rewards": { "xp": 50 } },
        { "id": "survie", "giver": "npc:a", "turnIn": "npc:a", "failOnDeath": true,
          "steps": [ { "type": "survive", "target": "spot:fosse", "requiredCount": 30 } ], "rewards": { "xp": 50 } },
        { "id": "defense", "giver": "npc:a", "turnIn": "npc:a", "partyShared": true,
          "steps": [ { "type": "defend", "target": "spot:autel", "requiredCount": 9, "waveIntervalSeconds": 15,
                       "waves": [ { "archetype": 172, "count": 3 }, { "archetype": 177 } ] } ],
          "rewards": { "xp": 50 } },
        { "id": "jour", "giver": "npc:a", "turnIn": "npc:a", "repeat": "daily", "timeLimitSeconds": 60,
          "steps": [ { "type": "kill", "target": "mob:1" } ], "rewards": { "xp": 10 } },
        { "id": "suite", "giver": "npc:a", "turnIn": "npc:a", "prereqs": ["course"],
          "steps": [ { "type": "kill", "target": "mob:1" } ], "rewards": { "xp": 10 } }
      ]
    })JSON";
		QuestRuntime runtime = MakeRuntimeWithFixture(json);
		Check(runtime.Init(), "lot 3 : définitions avec les nouvelles clés chargées");

		// --- Lecture des clés
		const auto* cond = runtime.FindQuestDefinition("cond");
		const auto* objets = runtime.FindQuestDefinition("objets");
		const auto* defense = runtime.FindQuestDefinition("defense");
		const auto* course = runtime.FindQuestDefinition("course");
		const auto* survie = runtime.FindQuestDefinition("survie");
		Check(cond && objets && defense && course && survie, "lot 3 : définitions trouvées");
		if (!(cond && objets && defense && course && survie))
		{
			return 1;
		}
		Check(cond->kind == QuestKind::Faction && objets->kind == QuestKind::Main && course->kind == QuestKind::Secondary,
			"lot 3 : type lu, « secondary » par défaut");
		Check(cond->factions.size() == 2 && cond->classes.size() == 1 && cond->minLevel == 5 && cond->maxLevel == 20,
			"lot 3 : conditions d'accès lues");
		Check(course->timeLimitSeconds == 90 && survie->failOnDeath && !course->failOnDeath, "lot 3 : délai et échec à la mort lus");
		Check(objets->steps.size() == 6 && objets->steps[5].type == QuestStepType::Deliver && objets->steps[5].itemId == 2003
			&& objets->steps[5].requiredCount == 4, "lot 3 : étape de remise (objet, nombre)");
		Check(defense->steps[0].waves.size() == 2 && defense->steps[0].waves[0].count == 3 && defense->steps[0].waves[1].count == 1
			&& defense->steps[0].waveIntervalSeconds == 15 && defense->steps[0].requiredCount == 1,
			"lot 3 : vagues d'une défense, une seule réussite demandée");

		// --- Conditions d'accès
		Check(CheckQuestEligibility(*cond, QuestPlayerProfile{ "lune_noire", "mage", 10 }) == QuestEligibility::Ok, "lot 3 : conditions remplies");
		Check(CheckQuestEligibility(*cond, QuestPlayerProfile{ "empire", "mage", 10 }) == QuestEligibility::WrongFaction, "lot 3 : mauvaise faction");
		Check(CheckQuestEligibility(*cond, QuestPlayerProfile{ "", "mage", 10 }) == QuestEligibility::WrongFaction, "lot 3 : faction inconnue refusée");
		Check(CheckQuestEligibility(*cond, QuestPlayerProfile{ "justice", "guerrier", 10 }) == QuestEligibility::WrongClass, "lot 3 : mauvaise classe");
		Check(CheckQuestEligibility(*cond, QuestPlayerProfile{ "justice", "mage", 4 }) == QuestEligibility::LevelTooLow, "lot 3 : niveau trop bas");
		Check(CheckQuestEligibility(*cond, QuestPlayerProfile{ "justice", "mage", 21 }) == QuestEligibility::LevelTooHigh, "lot 3 : niveau trop haut");
		Check(CheckQuestEligibility(*cond, QuestPlayerProfile{ "justice", "mage", 5 }) == QuestEligibility::Ok
			&& CheckQuestEligibility(*cond, QuestPlayerProfile{ "justice", "mage", 20 }) == QuestEligibility::Ok, "lot 3 : bornes de niveau incluses");
		Check(CheckQuestEligibility(*objets, QuestPlayerProfile{ "", "", 1 }) == QuestEligibility::Ok, "lot 3 : quête sans condition ouverte à tous");

		// --- Conditions lunaires (décision du propriétaire du 12/12/2026) : clé `lunarPhases`.
		{
			QuestRuntime lunar = MakeRuntimeWithFixture(R"JSON({ "quests": [
        { "id": "pleine", "giver": "npc:a", "turnIn": "npc:a", "lunarPhases": [4, 3],
          "steps": [ { "type": "talk", "target": "npc:a" } ], "rewards": { "xp": 10 } } ] })JSON");
			Check(lunar.Init(), "lune 12/12/2026 : clé lunarPhases chargée");
			const auto* pleine = lunar.FindQuestDefinition("pleine");
			Check(pleine != nullptr && pleine->lunarPhases.size() == 2, "lune 12/12/2026 : phases lues");
			if (pleine != nullptr)
			{
				Check(CheckQuestEligibility(*pleine, QuestPlayerProfile{ "", "", 1, 4 }) == QuestEligibility::Ok
					&& CheckQuestEligibility(*pleine, QuestPlayerProfile{ "", "", 1, 3 }) == QuestEligibility::Ok,
					"lune 12/12/2026 : quête acceptable aux phases admises");
				Check(CheckQuestEligibility(*pleine, QuestPlayerProfile{ "", "", 1, 0 }) == QuestEligibility::WrongLunarPhase,
					"lune 12/12/2026 : quête grisée hors de ses phases");
				Check(CheckQuestEligibility(*pleine, QuestPlayerProfile{ "", "", 1 }) == QuestEligibility::Ok,
					"lune 12/12/2026 : phase inconnue, pas de blocage");
			}
			Check(CheckQuestEligibility(*objets, QuestPlayerProfile{ "", "", 1, 0 }) == QuestEligibility::Ok,
				"lune 12/12/2026 : quête sans condition lunaire ouverte à toute phase");
			QuestRuntime bad = MakeRuntimeWithFixture(R"JSON({ "quests": [
        { "id": "mauvaise", "giver": "npc:a", "turnIn": "npc:a", "lunarPhases": [8],
          "steps": [ { "type": "talk", "target": "npc:a" } ], "rewards": { "xp": 10 } } ] })JSON");
			Check(!bad.Init(), "lune 12/12/2026 : phase hors de 0..7 refusée au chargement");
		}

		auto Find = [](std::vector<QuestState>& states, const char* id) -> QuestState* {
			for (QuestState& st : states) if (st.questId == id) return &st;
			return nullptr;
		};
		std::vector<QuestState> states;
		std::vector<QuestProgressDelta> deltas;
		Check(runtime.SyncQuestStates(states, deltas) && states.size() == 7, "lot 3 : états créés");
		QuestState* qObjets = Find(states, "objets");
		QuestState* qCourse = Find(states, "course");
		QuestState* qSurvie = Find(states, "survie");
		QuestState* qDefense = Find(states, "defense");
		QuestState* qJour = Find(states, "jour");
		QuestState* qSuite = Find(states, "suite");
		Check(qObjets && qCourse && qSurvie && qDefense && qJour && qSuite, "lot 3 : états trouvés");
		if (!(qObjets && qCourse && qSurvie && qDefense && qJour && qSuite))
		{
			return 1;
		}
		Check(qSuite->status == QuestStatus::Locked, "lot 3 : suite verrouillée tant que la course n'est pas réussie");

		// --- Nouveaux objectifs
		runtime.MarkAccepted(*qObjets, *objets, t0);
		Check(qObjets->status == QuestStatus::Active && qObjets->acceptedAtEpochMs == t0, "lot 3 : acceptation horodatée");
		Check(runtime.ApplyEvent(states, QuestStepType::Interact, "mechanism:levier", 1, deltas)
			&& qObjets->stepProgressCounts[0] == 1, "lot 3 : interaction avec un mécanisme");
		Check(runtime.ApplyEvent(states, QuestStepType::Interact, "object:indice", 2, deltas)
			&& qObjets->stepProgressCounts[1] == 2, "lot 3 : enquête créditée par une interaction");
		Check(!runtime.ApplyEvent(states, QuestStepType::Investigate, "object:cage", 1, deltas)
			&& qObjets->stepProgressCounts[2] == 0, "lot 3 : un événement d'enquête ne crédite pas un sauvetage");
		Check(runtime.ApplyEvent(states, QuestStepType::Interact, "object:cage", 1, deltas)
			&& qObjets->stepProgressCounts[2] == 1, "lot 3 : sauvetage crédité par une interaction");
		Check(!runtime.ApplyEvent(states, QuestStepType::Enter, "spot:belvedere", 1, deltas), "lot 3 : entrer n'est pas explorer");
		Check(runtime.ApplyEvent(states, QuestStepType::Explore, "spot:belvedere", 1, deltas)
			&& qObjets->stepProgressCounts[3] == 1, "lot 3 : exploration d'un point");
		Check(runtime.ApplyEvent(states, QuestStepType::Craft, "item:7001", 5, deltas)
			&& qObjets->stepProgressCounts[4] == 2, "lot 3 : artisanat, plafonné au nombre demandé");
		Check(runtime.ApplyEvent(states, QuestStepType::Interact, "object:indice", 1, deltas)
			&& qObjets->stepProgressCounts[1] == 3, "lot 3 : dernier indice");
		// Remise : jamais par événement, seulement par ApplyStepCredit.
		Check(!runtime.ApplyEvent(states, QuestStepType::Deliver, "npc:b", 4, deltas) && qObjets->stepProgressCounts[5] == 0,
			"lot 3 : une remise ne se crédite pas par événement");
		Check(runtime.HasOpenStep(states, QuestStepType::Deliver, "npc:b") && !runtime.HasOpenStep(states, QuestStepType::Craft, "item:7001"),
			"lot 3 : étape encore ouverte / étape remplie");
		auto needs = runtime.CollectDeliveries(states, "npc:b");
		Check(needs.size() == 1 && needs[0].questId == "objets" && needs[0].stepIndex == 5 && needs[0].itemId == 2003
			&& needs[0].missingCount == 4, "lot 3 : remise attendue par le PNJ");
		Check(runtime.CollectDeliveries(states, "npc:a").empty(), "lot 3 : aucune remise pour un autre PNJ");
		Check(runtime.ApplyStepCredit(states, "objets", 5, 3, deltas) && qObjets->stepProgressCounts[5] == 3
			&& qObjets->status == QuestStatus::Active, "lot 3 : remise partielle");
		needs = runtime.CollectDeliveries(states, "npc:b");
		Check(needs.size() == 1 && needs[0].missingCount == 1, "lot 3 : reste à remettre");
		deltas.clear();
		Check(runtime.ApplyStepCredit(states, "objets", 5, 1, deltas) && qObjets->status == QuestStatus::ReadyToTurnIn,
			"lot 3 : dernière remise, quête prête à rendre");
		Check(!runtime.ApplyStepCredit(states, "objets", 5, 1, deltas) && !runtime.ApplyStepCredit(states, "objets", 99, 1, deltas)
			&& !runtime.ApplyStepCredit(states, "absente", 0, 1, deltas), "lot 3 : crédit refusé (quête non active, étape ou quête inconnue)");
		Check(runtime.MarkCompleted(*qObjets, t0 + 1000) && qObjets->completionCount == 1 && qObjets->completedAtEpochMs == t0 + 1000,
			"lot 3 : première réussite comptée");

		// --- Aide après réussite : une fois par jour UTC.
		Check(runtime.TryConsumeHelpReward(*qObjets, t0 + 2000) && qObjets->helpCount == 1, "lot 3 : première aide du jour récompensée");
		Check(!runtime.TryConsumeHelpReward(*qObjets, t0 + 3600000) && qObjets->helpCount == 1, "lot 3 : pas deux fois le même jour");
		Check(runtime.TryConsumeHelpReward(*qObjets, t0 + kDayMs) && qObjets->helpCount == 2, "lot 3 : de nouveau le lendemain");
		Check(!runtime.TryConsumeHelpReward(*qSurvie, t0), "lot 3 : pas d'aide sur une quête non terminée");

		// --- Délai (course) : échec définitif d'une quête unique, suite bloquée.
		runtime.MarkAccepted(*qCourse, *course, t0);
		Check(runtime.RemainingSeconds(*course, *qCourse, t0) == 90 && runtime.RemainingSeconds(*course, *qCourse, t0 + 89001) == 1
			&& runtime.RemainingSeconds(*course, *qCourse, t0 + 90000) == 0, "lot 3 : secondes restantes");
		deltas.clear();
		Check(!runtime.ApplyTimeouts(states, t0 + 89999, deltas) && qCourse->status == QuestStatus::Active, "lot 3 : délai non écoulé");
		Check(runtime.ApplyTimeouts(states, t0 + 90000, deltas) && qCourse->status == QuestStatus::Failed && qCourse->failCount == 1
			&& qCourse->failedAtEpochMs == t0 + 90000 && deltas.size() == 1 && deltas[0].status == QuestStatus::Failed,
			"lot 3 : délai écoulé, quête échouée");
		Check(!runtime.ApplyEvent(states, QuestStepType::Explore, "spot:arrivee", 1, deltas) && qCourse->status == QuestStatus::Failed,
			"lot 3 : une quête échouée ne progresse plus");
		deltas.clear();
		Check(!runtime.ApplyRepeatResets(states, t0 + 400 * kDayMs, deltas) && qCourse->status == QuestStatus::Failed,
			"lot 3 : échec définitif d'une quête unique");
		(void)runtime.SyncQuestStates(states, deltas);
		Check(qCourse->status == QuestStatus::Failed && qSuite->status == QuestStatus::Locked,
			"lot 3 : la synchronisation ne repropose pas une quête échouée, ni sa suite");
		Check(!runtime.FailQuest(states, "course", t0, deltas) && qCourse->failCount == 1, "lot 3 : pas d'échec deux fois");

		// --- Quête journalière échouée : de retour le lendemain.
		runtime.MarkAccepted(*qJour, *runtime.FindQuestDefinition("jour"), t0);
		deltas.clear();
		Check(runtime.ApplyTimeouts(states, t0 + 61000, deltas) && qJour->status == QuestStatus::Failed, "lot 3 : journalière échouée");
		deltas.clear();
		Check(!runtime.ApplyRepeatResets(states, t0 + 62000, deltas) && qJour->status == QuestStatus::Failed, "lot 3 : pas de retour le même jour");
		Check(runtime.ApplyRepeatResets(states, t0 + kDayMs, deltas) && qJour->status == QuestStatus::Locked && qJour->failCount == 1,
			"lot 3 : journalière échouée remise à zéro le lendemain, échec gardé à l'historique");
		(void)runtime.SyncQuestStates(states, deltas);
		Check(qJour->status == QuestStatus::Offered, "lot 3 : journalière de nouveau proposée");

		// --- Survie : secondes comptées, mort = échec.
		runtime.MarkAccepted(*qSurvie, *survie, t0);
		for (int second = 0; second < 29; ++second)
		{
			(void)runtime.ApplyEvent(states, QuestStepType::Survive, "spot:fosse", 1, deltas);
		}
		Check(qSurvie->stepProgressCounts[0] == 29 && qSurvie->status == QuestStatus::Active, "lot 3 : survie, 29 secondes comptées");
		deltas.clear();
		Check(runtime.ApplyDeath(states, t0 + 5000, deltas) && qSurvie->status == QuestStatus::Failed && deltas.size() == 1,
			"lot 3 : la mort fait échouer une quête « failOnDeath »");
		Check(qDefense->status == QuestStatus::Offered, "lot 3 : la mort ne touche pas une quête non acceptée");

		// --- Défense : un événement = la défense tenue ; abandon et reprise.
		runtime.MarkAccepted(*qDefense, *defense, t0);
		deltas.clear();
		Check(runtime.AbandonQuest(states, "defense", deltas) && qDefense->status == QuestStatus::Offered && qDefense->abandonCount == 1
			&& qDefense->acceptedAtEpochMs == 0 && deltas.size() == 1 && deltas[0].status == QuestStatus::Offered,
			"lot 3 : abandon, quête de nouveau proposée");
		Check(!runtime.AbandonQuest(states, "defense", deltas) && !runtime.AbandonQuest(states, "course", deltas)
			&& !runtime.AbandonQuest(states, "objets", deltas) && qDefense->abandonCount == 1,
			"lot 3 : on n'abandonne ni une quête proposée, ni échouée, ni terminée");
		runtime.MarkAccepted(*qDefense, *defense, t0);
		deltas.clear();
		Check(runtime.ApplyEvent(states, QuestStepType::Defend, "spot:autel", 1, deltas, /*onlyPartyShared=*/true)
			&& qDefense->status == QuestStatus::ReadyToTurnIn, "lot 3 : défense tenue, créditée aussi par le partage de groupe");
		deltas.clear();
		Check(runtime.FailQuest(states, "defense", t0, deltas) && qDefense->status == QuestStatus::Failed,
			"lot 3 : une quête prête à rendre peut encore échouer");

		// --- Exclusion : une quête échouée reste un choix fait.
		Check(std::string(engine::server::GetQuestStatusName(QuestStatus::Failed)) == "failed"
			&& std::string(engine::server::GetQuestStepTypeName(QuestStepType::Defend)) == "defend"
			&& std::string(engine::server::GetQuestKindName(QuestKind::Raid)) == "raid", "lot 3 : noms lisibles");
	}

	// Lot 3 — définitions refusées.
	{
		auto Rejects = [](const char* label, const std::string& quest) {
			QuestRuntime bad = MakeRuntimeWithFixture("{ \"quests\": [ " + quest + " ] }");
			Check(!bad.Init(), label);
		};
		const std::string head = R"JSON({ "id": "x", "giver": "npc:a", "turnIn": "npc:a", )JSON";
		Rejects("lot 3 : type de quête inconnu refusé", head + R"JSON("kind": "epique", "steps": [ { "type": "kill", "target": "mob:1" } ] })JSON");
		Rejects("lot 3 : remise sans objet refusée", head + R"JSON("steps": [ { "type": "deliver", "target": "npc:b" } ] })JSON");
		Rejects("lot 3 : défense sans vague refusée", head + R"JSON("steps": [ { "type": "defend", "target": "spot:a" } ] })JSON");
		Rejects("lot 3 : exploration hors d'un point refusée", head + R"JSON("steps": [ { "type": "explore", "target": "zone:3" } ] })JSON");
		Rejects("lot 3 : niveau maximal sous le minimal refusé", head + R"JSON("minLevel": 10, "maxLevel": 5, "steps": [ { "type": "kill", "target": "mob:1" } ] })JSON");
		Rejects("lot 3 : factions mal formées refusées", head + R"JSON("factions": "lune_noire", "steps": [ { "type": "kill", "target": "mob:1" } ] })JSON");
	}

	// Lot 3 — exclusion mutuelle : échouer une quête ne libère pas sa rivale.
	{
		const std::string json = R"JSON({ "quests": [
          { "id": "pour", "giver": "npc:a", "turnIn": "npc:a", "excludes": ["contre"], "timeLimitSeconds": 10,
            "steps": [ { "type": "kill", "target": "mob:1" } ] },
          { "id": "contre", "giver": "npc:a", "turnIn": "npc:a",
            "steps": [ { "type": "kill", "target": "mob:2" } ] } ] })JSON";
		QuestRuntime runtime = MakeRuntimeWithFixture(json);
		Check(runtime.Init(), "lot 3 : définitions exclusives chargées");
		std::vector<QuestState> states;
		std::vector<QuestProgressDelta> deltas;
		(void)runtime.SyncQuestStates(states, deltas);
		if (states.size() == 2 && runtime.FindQuestDefinition("pour")->excludedQuestIds.size() == 1)
		{
			runtime.MarkAccepted(states[0], *runtime.FindQuestDefinition("pour"), 1000);
			(void)runtime.SyncQuestStates(states, deltas);
			Check(states[1].status == QuestStatus::Locked, "lot 3 : la rivale est verrouillée pendant la quête");
			(void)runtime.ApplyTimeouts(states, 20000, deltas);
			(void)runtime.SyncQuestStates(states, deltas);
			Check(states[0].status == QuestStatus::Failed && states[1].status == QuestStatus::Locked,
				"lot 3 : la rivale reste verrouillée après l'échec");
		}
		else
		{
			Check(false, "lot 3 : fixture d'exclusion (clé « excludes ») invalide");
		}
	}

	// Lot 3 bis — escorte, infiltration, nouvelle tentative après un échec.
	{
		const std::string json = R"JSON({ "quests": [
          { "id": "escorte", "giver": "npc:a", "turnIn": "npc:a", "retrySeconds": 600,
            "steps": [ { "type": "escort", "target": "escort:pelerin" } ] },
          { "id": "ombre", "giver": "npc:a", "turnIn": "npc:a", "retrySeconds": 600,
            "steps": [ { "type": "infiltrate", "target": "spot:coffret", "alertZone": "enclos" },
                       { "type": "talk", "target": "npc:a" } ] },
          { "id": "definitive", "giver": "npc:a", "turnIn": "npc:a",
            "steps": [ { "type": "escort", "target": "escort:pelerin" } ] } ] })JSON";
		QuestRuntime runtime = MakeRuntimeWithFixture(json);
		Check(runtime.Init(), "lot 3 bis : définitions chargées");
		const engine::server::QuestDefinition* escorte = runtime.FindQuestDefinition("escorte");
		const engine::server::QuestDefinition* ombre = runtime.FindQuestDefinition("ombre");
		const engine::server::QuestDefinition* definitive = runtime.FindQuestDefinition("definitive");
		Check(escorte && ombre && definitive && escorte->steps[0].type == QuestStepType::Escort && escorte->retrySeconds == 600
			&& ombre->steps[0].type == QuestStepType::Infiltrate && ombre->steps[0].alertZone == "enclos"
			&& definitive->retrySeconds == 0, "lot 3 bis : types, zone gardée et délai de nouvelle tentative lus");
		if (escorte && ombre && definitive)
		{
			std::vector<QuestState> states;
			std::vector<QuestProgressDelta> deltas;
			(void)runtime.SyncQuestStates(states, deltas);
			auto find = [&states](const char* id) -> QuestState* {
				for (QuestState& st : states) if (st.questId == id) return &st;
				return nullptr;
			};
			const uint64_t t0 = 1000000;
			runtime.MarkAccepted(*find("escorte"), *escorte, t0);
			runtime.MarkAccepted(*find("ombre"), *ombre, t0);
			runtime.MarkAccepted(*find("definitive"), *definitive, t0);

			// Infiltration : en cours dans la zone, alerte d'une autre zone sans effet.
			Check(runtime.HasOpenInfiltration(states, "enclos") && !runtime.HasOpenInfiltration(states, "ailleurs"),
				"lot 3 bis : infiltration en cours dans sa zone seulement");
			deltas.clear();
			Check(!runtime.FailInfiltrations(states, "ailleurs", t0 + 1000, deltas) && find("ombre")->status == QuestStatus::Active,
				"lot 3 bis : l'alerte d'une autre zone ne fait rien échouer");
			Check(runtime.FailInfiltrations(states, "enclos", t0 + 2000, deltas) && find("ombre")->status == QuestStatus::Failed
				&& find("escorte")->status == QuestStatus::Active, "lot 3 bis : alerte générale, l'infiltration échoue seule");
			Check(!runtime.HasOpenInfiltration(states, "enclos"), "lot 3 bis : plus d'infiltration en cours après l'échec");

			// Escorte perdue : les deux quêtes qui visent ce convoi échouent.
			deltas.clear();
			Check(runtime.FailQuestsWithOpenStep(states, QuestStepType::Escort, "escort:pelerin", t0 + 3000, deltas)
				&& find("escorte")->status == QuestStatus::Failed && find("definitive")->status == QuestStatus::Failed
				&& deltas.size() == 2, "lot 3 bis : escorte perdue, quêtes échouées");
			Check(!runtime.FailQuestsWithOpenStep(states, QuestStepType::Escort, "escort:pelerin", t0 + 3500, deltas),
				"lot 3 bis : rien à faire échouer une seconde fois");

			// Nouvelle tentative : pas avant le délai ; ensuite la quête à `retrySeconds`
			// redevient proposée, la quête sans délai reste échouée (règle du lot 3).
			deltas.clear();
			// « ombre » a échoué à t0 + 2000, « escorte » à t0 + 3000 : rien avant t0 + 602000.
			Check(!runtime.ApplyRepeatResets(states, t0 + 2000 + 599999, deltas) && find("escorte")->status == QuestStatus::Failed
				&& find("ombre")->status == QuestStatus::Failed, "lot 3 bis : pas de nouvelle tentative avant le délai");
			Check(runtime.ApplyRepeatResets(states, t0 + 3000 + 600000, deltas), "lot 3 bis : nouvelle tentative au bout du délai");
			(void)runtime.SyncQuestStates(states, deltas);
			Check(find("escorte")->status == QuestStatus::Offered && find("ombre")->status == QuestStatus::Offered
				&& find("definitive")->status == QuestStatus::Failed && find("escorte")->failCount == 1,
				"lot 3 bis : quêtes de nouveau proposées, échec compté, quête sans délai toujours échouée");

			// Réussites : escorte créditée par événement, infiltration par le point atteint.
			runtime.MarkAccepted(*find("escorte"), *escorte, t0 + 700000);
			runtime.MarkAccepted(*find("ombre"), *ombre, t0 + 700000);
			deltas.clear();
			Check(runtime.ApplyEvent(states, QuestStepType::Escort, "escort:pelerin", 1, deltas)
				&& find("escorte")->status == QuestStatus::ReadyToTurnIn, "lot 3 bis : escorte arrivée, quête prête à rendre");
			Check(runtime.ApplyEvent(states, QuestStepType::Infiltrate, "spot:coffret", 1, deltas)
				&& find("ombre")->stepProgressCounts[0] == 1 && find("ombre")->status == QuestStatus::Active,
				"lot 3 bis : but de l'infiltration atteint");
			deltas.clear();
			Check(!runtime.FailInfiltrations(states, "enclos", t0 + 800000, deltas) && find("ombre")->status == QuestStatus::Active,
				"lot 3 bis : une alerte après le but atteint ne fait plus échouer");
		}
	}

	// Lot 3 bis — une infiltration sans zone gardée est refusée au chargement.
	{
		QuestRuntime runtime = MakeRuntimeWithFixture(R"JSON({ "quests": [
          { "id": "x", "giver": "npc:a", "turnIn": "npc:a",
            "steps": [ { "type": "infiltrate", "target": "spot:s" } ] } ] })JSON");
		Check(!runtime.Init() || runtime.FindQuestDefinition("x") == nullptr, "lot 3 bis : infiltration sans alertZone refusée");
	}

	// Lot 4 (10/12/2026) — mission d'opération : étape `operation`, créditée par l'événement
	// de sa cible ; la mission manquée fait échouer la quête, la mission d'un autre non.
	{
		QuestRuntime runtime = MakeRuntimeWithFixture(R"JSON({ "quests": [
          { "id": "aube", "giver": "npc:a", "turnIn": "npc:a", "retrySeconds": 600, "factions": [ "lumiere" ],
            "steps": [ { "type": "operation", "target": "operation:reliquaire:aube" } ] },
          { "id": "veille", "giver": "npc:a", "turnIn": "npc:a", "retrySeconds": 600,
            "steps": [ { "type": "operation", "target": "operation:reliquaire:veille" } ] } ] })JSON");
		Check(runtime.Init(), "lot 4 : définitions chargées");
		const engine::server::QuestDefinition* aube = runtime.FindQuestDefinition("aube");
		const engine::server::QuestDefinition* veille = runtime.FindQuestDefinition("veille");
		Check(aube && veille && aube->steps[0].type == QuestStepType::Operation
			&& aube->steps[0].targetId == "operation:reliquaire:aube", "lot 4 : étape d'opération lue");
		if (aube && veille)
		{
			std::vector<QuestState> states;
			std::vector<QuestProgressDelta> deltas;
			(void)runtime.SyncQuestStates(states, deltas);
			auto find = [&states](const char* id) -> QuestState* {
				for (QuestState& st : states) if (st.questId == id) return &st;
				return nullptr;
			};
			const uint64_t t0 = 1000000;
			runtime.MarkAccepted(*find("aube"), *aube, t0);
			runtime.MarkAccepted(*find("veille"), *veille, t0);
			Check(runtime.HasOpenStep(states, QuestStepType::Operation, "operation:reliquaire:aube")
				&& !runtime.HasOpenStep(states, QuestStepType::Operation, "operation:reliquaire:crepuscule"),
				"lot 4 : mission ouverte reconnue par sa cible");
			deltas.clear();
			Check(runtime.FailQuestsWithOpenStep(states, QuestStepType::Operation, "operation:reliquaire:aube", t0 + 1000, deltas)
				&& find("aube")->status == QuestStatus::Failed && find("veille")->status == QuestStatus::Active,
				"lot 4 : mission manquée : sa quête échoue, pas celle d'une autre mission");
			deltas.clear();
			runtime.ApplyEvent(states, QuestStepType::Operation, "operation:reliquaire:veille", 1, deltas);
			Check(find("veille")->status != QuestStatus::Active && find("veille")->status != QuestStatus::Failed,
				"lot 4 : mission réussie : étape créditée");
		}
	}

	if (g_failures != 0)
	{
		std::cerr << g_failures << " assertion(s) échouée(s)\n";
		return 1;
	}
	std::cout << "OK\n";
	return 0;
}
