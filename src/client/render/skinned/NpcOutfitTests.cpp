// Playtest 17/12/2026 — tests du choix d'habit des PNJ (fonctions pures).
// Pas de framework : code de retour 0 si tout passe.

#include "src/client/render/skinned/NpcOutfit.h"

#include <filesystem>
#include <iostream>

namespace
{
	int s_failCount = 0;

	void Check(bool cond, const char* msg)
	{
		if (!cond)
		{
			++s_failCount;
			std::cerr << "[FAIL] " << msg << std::endl;
		}
	}
}

int main()
{
	using namespace engine::render::skinned;

	Check(FoldFrenchLower("Prêtresse ÉLUE") == "pretresse elue", "repli des accents et de la casse");
	Check(FoldFrenchLower("Garde d'Orhendal") == "garde d'orhendal", "ASCII inchangé hors casse");

	// Rôles vus au playtest d'Orhendal et de Lhynn.
	Check(NpcOutfitForRole("Garde du guet", "Garde") == NpcOutfitKind::Guard, "garde du guet");
	Check(NpcOutfitForRole("Capitaine du guet", "Garde d'Orhendal") == NpcOutfitKind::Guard, "capitaine");
	Check(NpcOutfitForRole("Marchand", "Marchand") == NpcOutfitKind::Merchant, "marchand");
	Check(NpcOutfitForRole("Aubergiste", "") == NpcOutfitKind::Merchant, "aubergiste (nom seul)");
	Check(NpcOutfitForRole("Forgeron", "") == NpcOutfitKind::Artisan, "forgeron");
	Check(NpcOutfitForRole("Thrain Barbe-de-Fer", "Maitre de forge") == NpcOutfitKind::Artisan, "maitre de forge");
	Check(NpcOutfitForRole("Prêtresse", "") == NpcOutfitKind::Clergy, "pretresse accentuee");
	Check(NpcOutfitForRole("Shazka", "Chamane du clan") == NpcOutfitKind::Clergy, "chamane");
	Check(NpcOutfitForRole("Marn", "Doyen d'Orhendal") == NpcOutfitKind::Noble, "doyen");
	Check(NpcOutfitForRole("Grokhaar", "Chef de guerre du kraal") == NpcOutfitKind::Guard, "chef de guerre = garde avant chef");
	Check(NpcOutfitForRole("Villageoise", "Habitant") == NpcOutfitKind::Commoner, "villageoise");
	Check(NpcOutfitForRole("Colon", "") == NpcOutfitKind::Commoner, "colon");
	Check(NpcOutfitForRole("Pèlerin de la plaine", "") == NpcOutfitKind::Commoner, "pelerin accentue");
	Check(NpcOutfitForRole("Légionnaire", "") == NpcOutfitKind::Guard, "legionnaire accentue");
	Check(NpcOutfitForRole("Maître d'armes", "") == NpcOutfitKind::Guard, "maitre d'armes");
	// Le rôle prime sur le nom.
	Check(NpcOutfitForRole("Marchand", "Garde de la cite") == NpcOutfitKind::Guard, "role prioritaire");
	// Rien de reconnu : habit du joueur.
	Check(NpcOutfitForRole("Sylvanor", "Eclaireur sylvain") == NpcOutfitKind::Default, "eclaireur : defaut");
	Check(NpcOutfitForRole("", "") == NpcOutfitKind::Default, "vide : defaut");
	Check(NpcOutfitForRole("Iaelith", "Gardienne de la Colline") == NpcOutfitKind::Default, "gardienne n'est pas garde");

	// Chaque variante a un chemin ; Default n'en a pas.
	Check(NpcOutfitBaseColorPath(NpcOutfitKind::Default).empty(), "defaut sans texture");
	for (size_t k = 1; k <= kNpcOutfitVariantCount; ++k)
	{
		const std::string p = NpcOutfitBaseColorPath(static_cast<NpcOutfitKind>(k));
		Check(!p.empty(), "variante avec chemin");
		// ctest lance le test depuis la racine du dépôt (WORKING_DIRECTORY).
		Check(std::filesystem::exists(std::filesystem::path("game/data") / p), "texture livree");
	}

	if (s_failCount == 0)
		std::cout << "[npc_outfit_tests] OK" << std::endl;
	return s_failCount == 0 ? 0 : 1;
}
