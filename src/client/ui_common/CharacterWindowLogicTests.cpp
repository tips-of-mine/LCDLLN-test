// Tests des règles d'affichage de la fenêtre Personnage (17/12/2026).

#include "src/client/ui_common/CharacterWindowLogic.h"

#include <cstdio>
#include <string>
#include <vector>

using namespace engine::client;
using engine::items::ItemType;

namespace
{
	int g_failed = 0;
	#define REQUIRE(cond) do { \
		if (!(cond)) { std::fprintf(stderr, "[FAIL] %s:%d %s\n", __FILE__, __LINE__, #cond); ++g_failed; } \
	} while (0)

	ClassSkillDisplay Skill(const std::string& id, uint32_t level)
	{
		ClassSkillDisplay s;
		s.skillId = id;
		s.name = id;
		s.level = level;
		return s;
	}

	void TestKit()
	{
		std::vector<SpellDisplay> profile(2);
		profile[0].spellId = "garde";
		profile[1].spellId = "soif";
		const std::vector<ClassSkillDisplay> skills{ Skill("t1", 1u), Skill("t2", 2u) };
		// Arbitrage du 17/12/2026 : apprendre une technique conserve celles de départ.
		const auto kit = BuildEffectiveSpellKit("guerrier", { "t2", "inconnue" }, &skills, &profile);
		REQUIRE(kit.size() == 3u);
		REQUIRE(kit.size() == 3u && kit[0].spellId == "garde" && kit[2].spellId == "t2");
		REQUIRE(BuildEffectiveSpellKit("", {}, nullptr, &profile).size() == 2u);
		REQUIRE(BuildEffectiveSpellKit("guerrier", { "t1" }, nullptr, nullptr).empty());

		// Playtest HUD-13 (18/12/2026) : icône de repli des techniques de départ.
		std::vector<ClassSkillDisplay> branchSkills{ Skill("s1", 1u), Skill("a1", 1u) };
		branchSkills[0].branch = "single"; branchSkills[0].tier = 1u; branchSkills[0].iconFile = "Single.png";
		branchSkills[1].branch = "aoe"; branchSkills[1].tier = 1u; branchSkills[1].iconFile = "Aoe.png";
		std::vector<SpellDisplay> start(3);
		start[0].needsEnemyTarget = true;
		start[1].areaEffect = true;
		const auto withIcons = BuildEffectiveSpellKit("guerrier", {}, &branchSkills, &start);
		REQUIRE(withIcons.size() == 3u && withIcons[0].iconPath == "icons/skills/guerrier/Single.png");
		REQUIRE(withIcons.size() == 3u && withIcons[1].iconPath == "icons/skills/guerrier/Aoe.png");
		REQUIRE(withIcons.size() == 3u && withIcons[2].iconPath.empty()); // aucune branche « def » fournie
	}

	void TestTree()
	{
		ClassSkillTreeState t;
		for (const char* id : { "single", "aoe", "def" })
		{
			SkillTreeBranch b;
			b.id = id;
			for (uint32_t l = 1; l <= 4u; ++l)
				b.tiers.push_back(SkillTreeCell{ Skill(std::string(id) + std::to_string(l), l),
					l == 1u ? SkillCellStatus::Locked : (l <= 3u ? SkillCellStatus::Available : SkillCellStatus::Locked) });
			t.branches.push_back(b);
		}
		REQUIRE(CountPendingSkillChoices(t) == 2u); // niveaux 2 et 3, pas 6 cases
		REQUIRE(FirstPendingSkillLevel(t) == 2u);
		REQUIRE(CountPendingSkillChoices(ClassSkillTreeState{}) == 0u);
		REQUIRE(FirstPendingSkillLevel(ClassSkillTreeState{}) == 0u);
		REQUIRE(SkillTreePageOf(1u) == 0u && SkillTreePageOf(12u) == 0u && SkillTreePageOf(13u) == 1u && SkillTreePageOf(60u) == 4u);
		REQUIRE(ClassDisplayName("guerrier") == "Guerrier");
		REQUIRE(ClassDisplayName("classe_inconnue") == "Classe inconnue");
	}

	void TestBag()
	{
		REQUIRE(MatchesBagFilter(BagFilter::All, ItemType::Weapon));
		REQUIRE(MatchesBagFilter(BagFilter::Weapons, ItemType::Weapon));
		REQUIRE(!MatchesBagFilter(BagFilter::Misc, ItemType::Weapon));
		// Chaque type tombe dans exactement un filtre autre que « Tout ».
		for (const ItemType type : { ItemType::Weapon, ItemType::Armor, ItemType::Accessory, ItemType::Consumable, ItemType::Quest, ItemType::Misc })
		{
			int n = 0;
			for (int f = 1; f < static_cast<int>(BagFilter::Count); ++f)
				n += MatchesBagFilter(static_cast<BagFilter>(f), type) ? 1 : 0;
			REQUIRE(n == 1);
		}
		engine::items::StatBonus a, b;
		a.damage = 12;
		b.damage = 6;
		b.accuracy = 1;
		a.critRate = 0.3f;
		const auto d = CompareBonus(a, b);
		REQUIRE(d.size() == 3u);
		REQUIRE(d.size() == 3u && FormatDelta(d[0]) == "+6" && FormatDelta(d[1]) == "-1" && FormatDelta(d[2]) == "+0,3");
		REQUIRE(CompareBonus(a, a).empty());
	}

	void TestExploits()
	{
		const std::vector<ExploitEntryView> e{
			{ "bug_reports_010", "a", "", 5u }, { "bug_reports_001", "b", "", 0u },
			{ "salle_normale", "c", "", 0u }, { "nouveau", "d", "", 7u } };
		const auto f = GroupExploits(e);
		REQUIRE(f.size() == 3u);
		size_t total = 0;
		for (const auto& x : f)
			total += x.entries.size();
		REQUIRE(total == e.size()); // aucun exploit perdu
		REQUIRE(!f.empty() && f[0].entries.size() == 2u && f[0].unlocked == 1u);
		REQUIRE(!f.empty() && f.back().title == "Hauts faits");
		REQUIRE(ExploitMedalLabel("bug_reports_010") == "10");
		REQUIRE(ExploitMedalLabel("salle_normale").empty());
		REQUIRE(ExploitMedalLabel("").empty());
	}
}

int main()
{
	TestKit();
	TestTree();
	TestBag();
	TestExploits();
	if (g_failed == 0)
		std::printf("character_window_logic_tests OK\n");
	return g_failed == 0 ? 0 : 1;
}
