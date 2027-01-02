// Tests du catalogue des métiers + cohérence des données livrées dans game/data
// (17/12/2026). Lancé depuis la racine du dépôt ou depuis build/ (recherche de game/data en
// remontant) ; si les données sont introuvables, seule la partie données échoue.

#include "src/shared/core/Config.h"
#include "src/shared/crafting/ProfessionCatalog.h"
#include "src/shared/items/ItemCatalog.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

using engine::core::Config;
using engine::crafting::ProfessionCatalog;

namespace
{
	int g_failed = 0;
	#define REQUIRE(cond) do { \
		if (!(cond)) { std::fprintf(stderr, "[FAIL] %s:%d %s\n", __FILE__, __LINE__, #cond); ++g_failed; } \
	} while (0)

	/// Racine game/data trouvée en remontant depuis le dossier courant ; vide si absente.
	std::filesystem::path FindDataRoot()
	{
		std::filesystem::path p = std::filesystem::current_path();
		for (int i = 0; i < 6; ++i, p = p.parent_path())
			if (std::filesystem::exists(p / "game/data/crafting/professions.json"))
				return p / "game/data";
		return {};
	}

	std::string ReadText(const std::filesystem::path& p)
	{
		std::ifstream f(p, std::ios::binary);
		std::ostringstream o;
		o << f.rdbuf();
		return o.str();
	}

	void TestParsing()
	{
		ProfessionCatalog c;
		REQUIRE(!c.LoadProfessionsFromJson("{"));
		REQUIRE(!c.LoadProfessionsFromJson("{\"professions\":[]}"));
		REQUIRE(c.LoadProfessionsFromJson(R"({"professions":[
			{"key":"alchemy","name":"Alchimie","description":"d","icon":"i.png","trainer_archetypes":[273],"vendor_ids":[3,5]}]})"));
		REQUIRE(c.LoadRecipesFromJson(R"({"recipes":[
			{"id":"b","profession":"alchemy","skill_required":30,"output":{"item_id":2,"quantity":1},"craft_time":2,"ingredients":[{"item_id":1,"quantity":3}]},
			{"id":"a","name":"A","profession":"alchemy","skill_required":1,"output":{"item_id":3,"quantity":1},"craft_time":2,"ingredients":[{"item_id":1,"quantity":2}]}]})"));
		REQUIRE(c.Find("alchemy") != nullptr);
		REQUIRE(c.Find("cooking") == nullptr);
		const auto recipes = c.RecipesOf("alchemy");
		REQUIRE(recipes.size() == 2u && recipes[0]->id == "a" && recipes[1]->skillRequired == 30u);
		REQUIRE(c.TaughtAtVendor(5u).size() == 1u);
		REQUIRE(c.TaughtAtVendor(1u).empty());
		REQUIRE(c.IsTrainer(273u, "alchemy"));
		REQUIRE(!c.IsTrainer(270u, "alchemy"));
		REQUIRE(!c.IsTrainer(273u, "blacksmithing"));
	}

	void TestShippedData()
	{
		const std::filesystem::path root = FindDataRoot();
		REQUIRE(!root.empty());
		if (root.empty())
			return;
		ProfessionCatalog c;
		REQUIRE(c.LoadProfessionsFromJson(ReadText(root / "crafting/professions.json")));
		REQUIRE(c.LoadRecipesFromJson(ReadText(root / "crafting/recipes.json")));
		engine::items::ItemCatalog items;
		REQUIRE(items.LoadFromJson(ReadText(root / "items/items.json")));

		// Boutiques : prix d'achat de chaque objet par boutique.
		Config vendors;
		REQUIRE(vendors.LoadFromString(ReadText(root / "config/vendors.json")));
		std::map<uint32_t, std::map<uint32_t, int64_t>> sold;
		for (int v = 0; ; ++v)
		{
			const std::string vp = "vendors[" + std::to_string(v) + "]";
			const int64_t id = vendors.GetInt(vp + ".vendor_id", 0);
			if (id == 0)
				break;
			for (int i = 0; ; ++i)
			{
				const std::string ip = vp + ".items[" + std::to_string(i) + "]";
				const int64_t item = vendors.GetInt(ip + ".item_id", 0);
				if (item == 0)
					break;
				sold[static_cast<uint32_t>(id)][static_cast<uint32_t>(item)] = vendors.GetInt(ip + ".buy_price", 0);
				if (items.Find(static_cast<uint32_t>(item)) == nullptr)
				{
					std::fprintf(stderr, "[FAIL] boutique %lld : objet %lld absent du catalogue\n",
						static_cast<long long>(id), static_cast<long long>(item));
					++g_failed;
				}
			}
		}
		// Archétypes : jeton de dialogue (talkTarget) par identifiant.
		Config arch;
		REQUIRE(arch.LoadFromString(ReadText(root / "creatures/archetypes.json")));
		std::map<uint32_t, std::string> talk;
		for (int i = 0; ; ++i)
		{
			const std::string ap = "archetypes[" + std::to_string(i) + "]";
			const int64_t id = arch.GetInt(ap + ".id", -1);
			if (id < 0)
				break;
			talk[static_cast<uint32_t>(id)] = arch.GetString(ap + ".behavior.talkTarget", "");
		}
		REQUIRE(!talk.empty());

		std::map<uint32_t, bool> crafted;
		for (const auto& r : c.Recipes())
			crafted[r.outputItemId] = true;
		for (const auto& p : c.Professions())
		{
			REQUIRE(!p.name.empty() && !p.description.empty());
			REQUIRE(!p.trainerArchetypes.empty() && !p.vendorIds.empty());
			for (const uint32_t v : p.vendorIds)
				REQUIRE(sold.count(v) == 1u);
			// Chaque maître ouvre une boutique où son métier est proposé, sinon la leçon est
			// inaccessible en jeu.
			for (const uint32_t a : p.trainerArchetypes)
			{
				bool ok = false;
				for (const uint32_t v : p.vendorIds)
					ok = ok || talk[a] == "vendor:" + std::to_string(v);
				if (!ok)
				{
					std::fprintf(stderr, "[FAIL] maitre %u (%s) : talkTarget '%s'\n", a, p.key.c_str(), talk[a].c_str());
					++g_failed;
				}
			}
			// Première recette ouverte dès le niveau 1, et pas de trou qui bloquerait la montée :
			// une recette rapporte des points jusqu'à 100 niveaux au-dessus de son seuil.
			const auto recipes = c.RecipesOf(p.key);
			REQUIRE(!recipes.empty() && recipes.front()->skillRequired <= 1u);
			for (size_t i = 1; i < recipes.size(); ++i)
				REQUIRE(recipes[i]->skillRequired - recipes[i - 1]->skillRequired < 75u);
		}
		std::set<std::string> ids;
		for (const auto& r : c.Recipes())
		{
			REQUIRE(ids.insert(r.id).second);
			REQUIRE(!r.name.empty());
			REQUIRE(c.Find(r.professionKey) != nullptr || r.professionKey == engine::crafting::kCommonCookingKey);
			REQUIRE(items.Find(r.outputItemId) != nullptr);
			REQUIRE(!r.ingredients.empty());
			for (const auto& ing : r.ingredients)
			{
				// Ingrédient trouvable : vendu quelque part ou lui-même fabriqué.
				bool found = crafted.count(ing.itemId) != 0u;
				for (const auto& [v, offers] : sold)
					found = found || offers.count(ing.itemId) != 0u;
				// Peaux et matériaux de butin : présents au catalogue, pas forcément vendus.
				if (items.Find(ing.itemId) == nullptr || (!found && items.Find(ing.itemId)->description.empty()))
				{
					std::fprintf(stderr, "[FAIL] recette %s : ingredient %u introuvable\n", r.id.c_str(), ing.itemId);
					++g_failed;
				}
			}
		}
	}
}

int main()
{
	TestParsing();
	TestShippedData();
	if (g_failed == 0)
		std::printf("profession_catalog_tests OK\n");
	return g_failed == 0 ? 0 : 1;
}
