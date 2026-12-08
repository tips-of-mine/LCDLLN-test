// loot_rolls_tests — tirage du butin des gros coffres en groupe (décision du propriétaire du
// 08/12/2026) : besoin avant envie, le plus petit nombre l'emporte, tout le monde passe,
// échéance, départ d'un joueur, égalité. Module pur.
// Pattern repo : int main() + vérifications + code retour.

#include "src/shardd/loot/LootRolls.h"

#include <cstdio>
#include <memory>
#include <utility>
#include <vector>

namespace
{
	int g_fail = 0;
	void Check(bool ok, const char* what)
	{
		if (!ok) { std::printf("FAIL: %s\n", what); ++g_fail; }
	}

	/// Tirage rejouant une suite fixe (puis 50 quand elle est épuisée).
	engine::server::LootRolls::DrawFn Sequence(std::vector<uint32_t> values)
	{
		auto next = std::make_shared<size_t>(0);
		return [values = std::move(values), next]() -> uint32_t
		{
			return *next < values.size() ? values[(*next)++] : 50u;
		};
	}
}

int main()
{
	using namespace engine::server;
	const ItemStack sword{ 5105u, 1u };

	// Ouverture : refus des cas vides, doublons ignorés.
	{
		LootRolls rolls;
		Check(rolls.Open(7u, sword, {}, 0u) == 0u, "pas de joueur : refuse");
		Check(rolls.Open(7u, ItemStack{ 0u, 1u }, { 1u }, 0u) == 0u, "objet nul : refuse");
		Check(rolls.Open(7u, ItemStack{ 5105u, 0u }, { 1u }, 0u) == 0u, "quantite nulle : refuse");
		const uint64_t id = rolls.Open(7u, sword, { 1u, 2u, 2u, 0u }, 0u);
		Check(id != 0u && rolls.PendingCount() == 1u, "tirage ouvert");
		Check(rolls.Find(id) != nullptr && rolls.Find(id)->bids.size() == 2u, "doublon et identifiant nul ignores");
	}

	// Besoin avant envie : celui qui a besoin gagne, même seul contre deux envies.
	{
		LootRolls rolls;
		const uint64_t id = rolls.Open(7u, sword, { 1u, 2u, 3u }, 1000u);
		Check(rolls.Choose(id, 1u, 1u) == LootRollChoiceResult::Accepted, "envie acceptee");
		Check(rolls.Choose(id, 2u, 2u) == LootRollChoiceResult::Accepted, "besoin accepte");
		Check(rolls.Resolve(1500u, Sequence({})).empty(), "il manque une reponse : pas resolu");
		Check(rolls.Choose(id, 3u, 1u) == LootRollChoiceResult::Accepted, "envie acceptee (3)");
		const auto out = rolls.Resolve(1600u, Sequence({ 80u }));
		Check(out.size() == 1u && out[0].winnerClientId == 2u, "besoin l'emporte sur envie");
		Check(out[0].winnerChoice == LootRollChoice::Need && out[0].winnerDraw == 80u, "choix et nombre du gagnant");
		Check(out[0].participants.size() == 3u && out[0].item.itemId == 5105u && out[0].instanceId == 7u, "resultat complet");
		Check(rolls.PendingCount() == 0u, "tirage retire apres resolution");
	}

	// Plusieurs besoins : le PLUS PETIT nombre gagne.
	{
		LootRolls rolls;
		const uint64_t id = rolls.Open(7u, sword, { 1u, 2u, 3u }, 0u);
		rolls.Choose(id, 1u, 2u);
		rolls.Choose(id, 2u, 2u);
		rolls.Choose(id, 3u, 2u);
		const auto out = rolls.Resolve(10u, Sequence({ 64u, 12u, 97u }));
		Check(out.size() == 1u && out[0].winnerClientId == 2u && out[0].winnerDraw == 12u, "le plus petit nombre gagne");
	}

	// Personne n'a besoin : les envies deviennent prioritaires, même tirage.
	{
		LootRolls rolls;
		const uint64_t id = rolls.Open(7u, sword, { 1u, 2u, 3u }, 0u);
		rolls.Choose(id, 1u, 1u);
		rolls.Choose(id, 2u, 0u);
		rolls.Choose(id, 3u, 1u);
		const auto out = rolls.Resolve(10u, Sequence({ 40u, 39u }));
		Check(out.size() == 1u && out[0].winnerClientId == 3u, "envie : le plus petit nombre gagne");
		Check(out[0].winnerChoice == LootRollChoice::Greed && out[0].winnerDraw == 39u, "envie : choix et nombre");
	}

	// Égalité sur le plus petit nombre : les ex æquo retirent entre eux.
	{
		LootRolls rolls;
		const uint64_t id = rolls.Open(7u, sword, { 1u, 2u, 3u }, 0u);
		rolls.Choose(id, 1u, 2u);
		rolls.Choose(id, 2u, 2u);
		rolls.Choose(id, 3u, 2u);
		const auto out = rolls.Resolve(10u, Sequence({ 20u, 20u, 90u, 70u, 30u }));
		Check(out.size() == 1u && out[0].winnerClientId == 2u && out[0].winnerDraw == 30u, "egalite : nouveau tirage entre ex aequo");
	}

	// Tout le monde passe : personne ne reçoit l'objet.
	{
		LootRolls rolls;
		const uint64_t id = rolls.Open(7u, sword, { 1u, 2u }, 0u);
		rolls.Choose(id, 1u, 0u);
		rolls.Choose(id, 2u, 0u);
		const auto out = rolls.Resolve(10u, Sequence({}));
		Check(out.size() == 1u && out[0].winnerClientId == 0u && out[0].winnerDraw == 0u, "tous passent : personne");
	}

	// Échéance : les muets passent ; avant l'échéance rien ne se résout.
	{
		LootRolls rolls;
		const uint64_t id = rolls.Open(7u, sword, { 1u, 2u }, 1000u, 60u);
		rolls.Choose(id, 2u, 1u);
		Check(rolls.Resolve(60999u, Sequence({})).empty(), "avant l'echeance : en attente");
		const auto out = rolls.Resolve(61000u, Sequence({ 5u }));
		Check(out.size() == 1u && out[0].winnerClientId == 2u, "echeance : le muet passe");
	}

	// Réponses refusées.
	{
		LootRolls rolls;
		const uint64_t id = rolls.Open(7u, sword, { 1u, 2u }, 0u);
		Check(rolls.Choose(id + 99u, 1u, 2u) == LootRollChoiceResult::UnknownRoll, "tirage inconnu");
		Check(rolls.Choose(id, 9u, 2u) == LootRollChoiceResult::NotEligible, "joueur absent a l'ouverture");
		Check(rolls.Choose(id, 1u, 3u) == LootRollChoiceResult::InvalidChoice, "choix hors plage");
		Check(rolls.Choose(id, 1u, 2u) == LootRollChoiceResult::Accepted, "premier choix");
		Check(rolls.Choose(id, 1u, 0u) == LootRollChoiceResult::AlreadyAnswered, "un choix ne se change pas");
	}

	// Départ d'un joueur : il passe, même s'il avait dit besoin.
	{
		LootRolls rolls;
		const uint64_t id = rolls.Open(7u, sword, { 1u, 2u }, 0u);
		rolls.Choose(id, 1u, 2u);
		rolls.Choose(id, 2u, 1u);
		rolls.Forfeit(1u);
		const auto out = rolls.Resolve(10u, Sequence({ 33u }));
		Check(out.size() == 1u && out[0].winnerClientId == 2u && out[0].winnerChoice == LootRollChoice::Greed, "depart : le joueur parti passe");
	}

	// Joueur sorti de l'exemplaire (ou déconnecté) : il passe, le tirage se résout sans lui.
	{
		LootRolls rolls;
		const uint64_t id = rolls.Open(7u, sword, { 1u, 2u }, 0u);
		rolls.Choose(id, 1u, 2u);
		rolls.ForfeitAbsent([](uint32_t clientId, uint32_t instanceId) { return clientId == 2u && instanceId == 7u; });
		Check(rolls.Resolve(10u, Sequence({})).empty(), "le joueur present n'a pas repondu : en attente");
		rolls.Choose(id, 2u, 1u);
		const auto out = rolls.Resolve(11u, Sequence({ 9u }));
		Check(out.size() == 1u && out[0].winnerClientId == 2u, "absent : il passe, le present gagne");
	}

	// Deux objets : deux tirages indépendants, résolus chacun à son heure.
	{
		LootRolls rolls;
		const uint64_t a = rolls.Open(7u, sword, { 1u, 2u }, 0u);
		const uint64_t b = rolls.Open(7u, ItemStack{ 2003u, 3u }, { 1u, 2u }, 0u);
		Check(a != b && rolls.PendingCount() == 2u, "deux tirages distincts");
		rolls.Choose(a, 1u, 2u);
		rolls.Choose(a, 2u, 0u);
		const auto out = rolls.Resolve(10u, Sequence({ 7u }));
		Check(out.size() == 1u && out[0].rollId == a && rolls.PendingCount() == 1u, "seul le tirage complet est resolu");
		Check(rolls.Find(b) != nullptr && rolls.Find(a) == nullptr, "l'autre reste en attente");
	}

	// Nombre tiré hors plage : ramené entre 1 et 100.
	{
		LootRolls rolls;
		const uint64_t id = rolls.Open(7u, sword, { 1u }, 0u);
		rolls.Choose(id, 1u, 2u);
		const auto out = rolls.Resolve(10u, Sequence({ 4000u }));
		Check(out.size() == 1u && out[0].winnerDraw == 100u, "nombre ramene dans 1..100");
	}

	if (g_fail != 0) { std::printf("loot_rolls_tests : %d echec(s)\n", g_fail); return 1; }
	std::puts("loot_rolls_tests : OK");
	return 0;
}
