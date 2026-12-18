// CharacterWindowLogic — implémentation. Voir le header.

#include "src/client/ui_common/CharacterWindowLogic.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iterator>

namespace engine::client
{
	std::vector<SpellDisplay> BuildEffectiveSpellKit(const std::string& classId,
		const std::vector<std::string>& knownSkillIds,
		const std::vector<ClassSkillDisplay>* classSkills,
		const std::vector<SpellDisplay>* profileKit)
	{
		std::vector<SpellDisplay> kit;
		if (profileKit != nullptr)
			kit = *profileKit;
		if (classId.empty() || classSkills == nullptr)
			return kit;
		// Playtest HUD-13 (18/12/2026) : les techniques de départ n'ont pas d'icône livrée et
		// s'affichaient en initiales (« FB », « CD ») à côté des icônes peintes de l'Arbre.
		// Repli : icône du premier palier de la branche de classe de même nature (zone → aoe,
		// cible ennemie → single, soi ou allié → def). Affichage seul.
		for (SpellDisplay& spell : kit)
		{
			if (!spell.iconPath.empty())
				continue;
			const char* branch = spell.areaEffect ? "aoe" : (spell.needsEnemyTarget ? "single" : "def");
			const auto it = std::find_if(classSkills->begin(), classSkills->end(),
				[&](const ClassSkillDisplay& cs) { return cs.branch == branch && cs.tier == 1u && !cs.iconFile.empty(); });
			if (it != classSkills->end())
				spell.iconPath = ToSpellDisplay(*it, classId).iconPath;
		}
		kit.reserve(kit.size() + knownSkillIds.size());
		for (const std::string& skillId : knownSkillIds)
		{
			const auto it = std::find_if(classSkills->begin(), classSkills->end(),
				[&](const ClassSkillDisplay& cs) { return cs.skillId == skillId; });
			if (it != classSkills->end())
				kit.push_back(ToSpellDisplay(*it, classId));
		}
		return kit;
	}

	std::string ClassDisplayName(std::string_view classId)
	{
		struct Entry { std::string_view id; const char* name; };
		static constexpr Entry kNames[] = {
			{ "arbaletrier", "Arbalétrier" }, { "archer_bois", "Archer des bois" },
			{ "brise_roc", "Brise-roc" }, { "demoniste", "Démoniste" },
			{ "gardien_ecailles", "Gardien des écailles" },
			{ "inquisiteur_chatieur", "Inquisiteur châtieur" },
			{ "inquisiteur_hospitalier", "Inquisiteur hospitalier" },
			{ "pretre_grace", "Prêtre de la grâce" }, { "pretre_jugement", "Prêtre du jugement" },
			{ "pretre_lune_noire", "Prêtre de la Lune Noire" },
			{ "sorcier_sang", "Sorcier de sang" }, { "voleur_tenebreux", "Voleur ténébreux" },
		};
		for (const Entry& e : kNames)
			if (e.id == classId)
				return e.name;
		std::string out(classId);
		std::replace(out.begin(), out.end(), '_', ' ');
		if (!out.empty() && out[0] >= 'a' && out[0] <= 'z')
			out[0] = static_cast<char>(out[0] - 'a' + 'A');
		return out;
	}

	uint32_t FirstPendingSkillLevel(const ClassSkillTreeState& tree)
	{
		uint32_t first = 0u;
		for (const SkillTreeBranch& branch : tree.branches)
			for (const SkillTreeCell& cell : branch.tiers)
				if (cell.status == SkillCellStatus::Available && (first == 0u || cell.skill.level < first))
					first = cell.skill.level;
		return first;
	}

	uint32_t CountPendingSkillChoices(const ClassSkillTreeState& tree)
	{
		// Un niveau propose une technique par branche : on compte les niveaux, pas les cases.
		std::vector<uint32_t> levels;
		for (const SkillTreeBranch& branch : tree.branches)
			for (const SkillTreeCell& cell : branch.tiers)
				if (cell.status == SkillCellStatus::Available
					&& std::find(levels.begin(), levels.end(), cell.skill.level) == levels.end())
					levels.push_back(cell.skill.level);
		return static_cast<uint32_t>(levels.size());
	}

	uint32_t SkillTreePageOf(uint32_t level)
	{
		return level == 0u ? 0u : (level - 1u) / kSkillTreeLevelsPerPage;
	}

	const char* BagFilterLabel(BagFilter f)
	{
		switch (f)
		{
		case BagFilter::All:         return "Tout";
		case BagFilter::Weapons:     return "Armes";
		case BagFilter::Armor:       return "Armures";
		case BagFilter::Jewels:      return "Bijoux";
		case BagFilter::Consumables: return "Consommables";
		case BagFilter::Misc:        return "Divers";
		case BagFilter::Count:       break;
		}
		return "";
	}

	bool MatchesBagFilter(BagFilter f, engine::items::ItemType type)
	{
		using engine::items::ItemType;
		switch (f)
		{
		case BagFilter::Weapons:     return type == ItemType::Weapon;
		case BagFilter::Armor:       return type == ItemType::Armor;
		case BagFilter::Jewels:      return type == ItemType::Accessory;
		case BagFilter::Consumables: return type == ItemType::Consumable;
		case BagFilter::Misc:        return type != ItemType::Weapon && type != ItemType::Armor
			&& type != ItemType::Accessory && type != ItemType::Consumable;
		case BagFilter::All:
		case BagFilter::Count:       break;
		}
		return true;
	}

	std::vector<StatDelta> CompareBonus(const engine::items::StatBonus& c, const engine::items::StatBonus& w)
	{
		std::vector<StatDelta> out;
		auto add = [&](const char* label, float a, float b, int decimals)
		{
			const float d = a - b;
			if (std::fabs(d) > 0.0001f)
				out.push_back(StatDelta{ label, d, decimals });
		};
		add("PV", static_cast<float>(c.hp), static_cast<float>(w.hp), 0);
		add("Ressource", static_cast<float>(c.resource), static_cast<float>(w.resource), 0);
		add("Endurance", static_cast<float>(c.stamina), static_cast<float>(w.stamina), 0);
		add("Dégâts", static_cast<float>(c.damage), static_cast<float>(w.damage), 0);
		add("Précision", static_cast<float>(c.accuracy), static_cast<float>(w.accuracy), 0);
		add("Portée", c.range, w.range, 1);
		add("Critique", c.critRate, w.critRate, 1);
		add("Mult. critique", c.critMult, w.critMult, 2);
		add("Marche", c.speedWalk, w.speedWalk, 1);
		add("Course", c.speedRun, w.speedRun, 1);
		add("Sprint", c.speedSprint, w.speedSprint, 1);
		add("Perception", static_cast<float>(c.perception), static_cast<float>(w.perception), 0);
		add("Discrétion", static_cast<float>(c.stealth), static_cast<float>(w.stealth), 0);
		return out;
	}

	std::string FormatDelta(const StatDelta& d)
	{
		char buf[32];
		std::snprintf(buf, sizeof(buf), "%+.*f", d.decimals, static_cast<double>(d.value));
		std::string s(buf);
		std::replace(s.begin(), s.end(), '.', ',');
		return s;
	}

	std::vector<ExploitFamily> GroupExploits(const std::vector<ExploitEntryView>& entries)
	{
		struct Rule { const char* prefix; const char* title; const char* subtitle; };
		// Préfixes des codes insérés par les migrations 0008, 0074, 0086, 0125 et 0134.
		static constexpr Rule kRules[] = {
			{ "bug_reports_",  "Rapporteur",    "Anomalies utiles signalées" },
			{ "signup_anniv_", "Fidélité",      "Années de jeu" },
			{ "birthday_",     "Anniversaires", "Fêtés en jeu" },
			{ "salle_",        "Donjons",       "Difficultés vaincues" },
			{ "exploit_",      "Exploration",   "Les Royaumes à pied" },
			{ "",              "Hauts faits",   "" },
		};
		std::vector<ExploitFamily> families;
		for (const Rule& r : kRules)
			families.push_back(ExploitFamily{ r.title, r.subtitle, {}, 0u });
		for (const ExploitEntryView& e : entries)
		{
			for (size_t i = 0; i < std::size(kRules); ++i)
			{
				if (!std::string_view(e.code).starts_with(kRules[i].prefix))
					continue;
				families[i].entries.push_back(&e);
				if (e.unlockedAtUnix != 0u)
					++families[i].unlocked;
				break;
			}
		}
		std::erase_if(families, [](const ExploitFamily& f) { return f.entries.empty(); });
		return families;
	}

	std::string ExploitMedalLabel(std::string_view code)
	{
		size_t start = code.size();
		while (start > 0u && code[start - 1u] >= '0' && code[start - 1u] <= '9')
			--start;
		std::string digits(code.substr(start));
		const size_t firstNonZero = digits.find_first_not_of('0');
		return firstNonZero == std::string::npos ? std::string{} : digits.substr(firstNonZero);
	}
}
