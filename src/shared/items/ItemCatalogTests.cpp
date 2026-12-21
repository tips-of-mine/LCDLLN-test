#include "src/shared/items/BeltCapacity.h"
#include "src/shared/items/ItemCatalog.h"

#include <cstdio>
#include <string>
#include <vector>

using engine::items::EquipmentSlot;
using engine::items::ItemCatalog;
using engine::items::ItemDefinition;
using engine::items::ItemType;
using engine::items::StatBonus;

namespace
{
	int g_failed = 0;
	#define REQUIRE(cond) do { \
		if (!(cond)) { std::fprintf(stderr, "[FAIL] %s:%d %s\n", __FILE__, __LINE__, #cond); ++g_failed; } \
	} while (0)

	// Catalogue minimal en dur : 1 arme (mainhand, bonus dégât) + 1 consommable
	// (non équipable). Couvre parsing type/slot/bonus + IsEquippable.
	const char* kJson = R"JSON(
	{
	  "items": [
	    {
	      "id": 2004,
	      "name": "Epee courte",
	      "description": "Une lame courte.",
	      "icon": "items/epee.png",
	      "type": "weapon",
	      "slot": "mainhand",
	      "bonus": { "damage": 12, "accuracy": 3, "critRate": 0.02 }
	    },
	    {
	      "id": 3001,
	      "name": "Pomme",
	      "type": "consumable",
	      "slot": "none"
	    }
	  ]
	}
	)JSON";

	void Test_LoadAndFind()
	{
		ItemCatalog cat;
		REQUIRE(cat.LoadFromJson(kJson));
		REQUIRE(cat.Count() == 2);

		const ItemDefinition* epee = cat.Find(2004);
		REQUIRE(epee != nullptr);
		if (epee)
		{
			REQUIRE(epee->name == "Epee courte");
			REQUIRE(epee->type == ItemType::Weapon);
			REQUIRE(epee->slot == EquipmentSlot::MainHand);
			REQUIRE(epee->IsEquippable());
			REQUIRE(epee->bonus.damage == 12);
			REQUIRE(epee->bonus.accuracy == 3);
			REQUIRE(epee->bonus.critRate > 0.019f && epee->bonus.critRate < 0.021f);
			REQUIRE(epee->bonus.hp == 0); // champ absent => 0
		}
	}

	void Test_NonEquippable()
	{
		ItemCatalog cat;
		REQUIRE(cat.LoadFromJson(kJson));
		const ItemDefinition* pomme = cat.Find(3001);
		REQUIRE(pomme != nullptr);
		if (pomme)
		{
			REQUIRE(pomme->type == ItemType::Consumable);
			REQUIRE(pomme->slot == EquipmentSlot::None);
			REQUIRE(!pomme->IsEquippable());
		}
	}

	void Test_MissingIdReturnsNull()
	{
		ItemCatalog cat;
		REQUIRE(cat.LoadFromJson(kJson));
		REQUIRE(cat.Find(9999) == nullptr);
	}

	void Test_BonusAccumulation()
	{
		StatBonus a; a.hp = 15; a.damage = 5;
		StatBonus b; b.hp = 30; b.speedWalk = 0.2f;
		a += b;
		REQUIRE(a.hp == 45);
		REQUIRE(a.damage == 5);
		REQUIRE(a.speedWalk > 0.19f && a.speedWalk < 0.21f);
	}

	void Test_InvalidJson()
	{
		ItemCatalog cat;
		REQUIRE(!cat.LoadFromJson("{ ceci n'est pas du json"));
		REQUIRE(cat.Count() == 0);
	}

	// Garde anti-régression sur le VRAI catalogue (game/data/items/items.json).
	// CTest exécute depuis la racine du repo (WORKING_DIRECTORY=CMAKE_SOURCE_DIR),
	// donc le chemin relatif résout. Vérifie qu'aucune collision d'id ne rend un
	// objet de BUTIN équipable par erreur (bug 2026-07-13 : Minor Potion id 2002
	// héritait d'une armure torse à cause d'une collision d'id).
	void Test_RealCatalog_LootNotEquippable()
	{
		ItemCatalog cat;
		REQUIRE(cat.LoadFromFile("game/data/items/items.json"));
		REQUIRE(cat.Count() > 0);

		// Minor Potion (2002) = consommable de butin : JAMAIS équipable.
		const ItemDefinition* potion = cat.Find(2002);
		REQUIRE(potion != nullptr);
		if (potion)
		{
			REQUIRE(potion->type == ItemType::Consumable);
			REQUIRE(!potion->IsEquippable());
		}
		// Rusty Sword (2001) = arme (main droite).
		if (const ItemDefinition* sword = cat.Find(2001))
		{
			REQUIRE(sword->slot == EquipmentSlot::MainHand);
		}
	}

	// Demande de Hubert (21/12/2026) : passage d'une ceinture à 4 cases à une ceinture à 6,
	// puis à 8, sur le VRAI catalogue. Les trois ceintures s'équipent en Waist ; chaque
	// changement garde le contenu des premières cases et ajoute des cases vides ; revenir à
	// une ceinture plus petite masque les cases en trop sans les effacer.
	void Test_RealCatalog_BeltUpgrade_4_6_8()
	{
		using engine::items::BeltCapacityOf;
		using engine::items::VisibleBeltLayout;
		ItemCatalog cat;
		REQUIRE(cat.LoadFromFile("game/data/items/items.json"));
		const ItemDefinition* worn = cat.Find(engine::items::kStarterBeltItemId); // Ceinture usée
		const ItemDefinition* sturdy = cat.Find(5131);                           // Ceinture de cuir robuste
		const ItemDefinition* campaign = cat.Find(5132);                         // Ceinture de campagne
		REQUIRE(worn != nullptr && sturdy != nullptr && campaign != nullptr);
		if (worn == nullptr || sturdy == nullptr || campaign == nullptr)
			return;
		REQUIRE(worn->slot == EquipmentSlot::Waist);
		REQUIRE(sturdy->slot == EquipmentSlot::Waist);
		REQUIRE(campaign->slot == EquipmentSlot::Waist);
		REQUIRE(BeltCapacityOf(nullptr) == 0u);           // sans ceinture : aucune case
		REQUIRE(BeltCapacityOf(cat.Find(2002)) == 0u);    // une potion n'est pas une ceinture
		REQUIRE(BeltCapacityOf(worn) == 4u);
		REQUIRE(BeltCapacityOf(sturdy) == 6u);
		REQUIRE(BeltCapacityOf(campaign) == 8u);

		// 4 cases pleines (jetons « item:<id> » comme côté serveur).
		std::vector<std::string> stored = { "item:2002", "item:2003", "item:2010", "item:2009" };
		std::vector<std::string> visible = VisibleBeltLayout(stored, BeltCapacityOf(worn));
		REQUIRE(visible.size() == 4u && visible == stored);

		// 4 -> 6 : les 4 premières cases gardées, 2 cases vides en plus.
		visible = VisibleBeltLayout(stored, BeltCapacityOf(sturdy));
		REQUIRE(visible.size() == 6u);
		REQUIRE(visible[0] == "item:2002" && visible[3] == "item:2009");
		REQUIRE(visible[4].empty() && visible[5].empty());
		stored = visible;
		stored[4] = "item:2011";
		stored[5] = "item:2012";

		// 6 -> 8 : les 6 premières cases gardées, 2 cases vides en plus.
		visible = VisibleBeltLayout(stored, BeltCapacityOf(campaign));
		REQUIRE(visible.size() == 8u);
		REQUIRE(visible[4] == "item:2011" && visible[5] == "item:2012");
		REQUIRE(visible[6].empty() && visible[7].empty());
		stored = visible;
		stored[7] = "item:2013";

		// 8 -> 4 : 4 cases visibles, le contenu des cases 5 à 8 reste stocké (non effacé).
		visible = VisibleBeltLayout(stored, BeltCapacityOf(worn));
		REQUIRE(visible.size() == 4u && visible[0] == "item:2002");
		REQUIRE(stored.size() == 8u && stored[7] == "item:2013");
		// … et revient en repassant à 8 cases.
		visible = VisibleBeltLayout(stored, BeltCapacityOf(campaign));
		REQUIRE(visible.size() == 8u && visible[7] == "item:2013");
	}
}

int main()
{
	Test_LoadAndFind();
	Test_NonEquippable();
	Test_MissingIdReturnsNull();
	Test_BonusAccumulation();
	Test_InvalidJson();
	Test_RealCatalog_LootNotEquippable();
	Test_RealCatalog_BeltUpgrade_4_6_8();
	return g_failed == 0 ? 0 : 1;
}
