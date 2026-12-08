// Lore v1.0.114 — réception de DiscoveryState (105) et DiscoveryEvent (106) dans UIModel :
// compteur des cimetières, lieux secrets découverts (liste remise à zéro par le premier
// paquet de l'état), file des événements et lignes de chat système.
//
// Style non-strippable (cerr/compteur/return 1) : rien n'est retiré en build NDEBUG.

#include "src/client/ui_common/UIModel.h"
#include "src/shared/network/ServerProtocol.h"

#include <iostream>
#include <string>
#include <vector>

namespace
{
	int g_failures = 0;

	/// Compte un échec et l'affiche si \p condition est faux.
	void Check(bool condition, const char* label)
	{
		if (!condition)
		{
			std::cerr << "[FAIL] " << label << "\n";
			++g_failures;
		}
	}

	/// Lieu de test d'identifiant \p id.
	engine::server::DiscoveredPlaceWire Place(const std::string& id)
	{
		engine::server::DiscoveredPlaceWire p;
		p.id = id;
		p.name = "Nom " + id;
		p.kind = "grotte";
		p.x = 10.0f;
		p.z = -20.0f;
		return p;
	}
}

int main()
{
	using namespace engine::server;
	engine::client::UIModelBinding binding;
	binding.Init();

	// Boîte à outils (07/12/2026) — MechanismState : état complet, changements, fermeture,
	// paquet mal formé ignoré, oubli à la nouvelle session.
	{
		MechanismStateMessage full{};
		full.full = true;
		full.states.push_back({ "levier_a", true });
		full.states.push_back({ "herse_a", true });
		const uint32_t rev0 = binding.GetModel().mechanismRevision;
		Check(binding.ApplyPacket(EncodeMechanismState(full)), "mécanismes : état complet reçu");
		Check(binding.GetModel().mechanismOpen.size() == 2 && binding.GetModel().mechanismOpen.count("herse_a") == 1
			&& binding.GetModel().mechanismRevision == rev0 + 1, "mécanismes : deux ouverts, révision avancée");
		MechanismStateMessage delta{};
		delta.states.push_back({ "coffre_a", true });
		delta.states.push_back({ "herse_a", false });
		Check(binding.ApplyPacket(EncodeMechanismState(delta)), "mécanismes : changements reçus");
		Check(binding.GetModel().mechanismOpen.count("coffre_a") == 1 && binding.GetModel().mechanismOpen.count("herse_a") == 0
			&& binding.GetModel().mechanismOpen.count("levier_a") == 1, "mécanismes : coffre ouvert, herse refermée, levier gardé");
		auto broken = EncodeMechanismState(full);
		broken.pop_back();
		Check(!binding.ApplyPacket(broken) && binding.GetModel().mechanismOpen.size() == 2, "mécanismes : paquet mal formé ignoré");
		MechanismStateMessage empty{};
		empty.full = true;
		Check(binding.ApplyPacket(EncodeMechanismState(empty)) && binding.GetModel().mechanismOpen.empty(),
			"mécanismes : état complet vide = tout fermé");
		Check(binding.ApplyPacket(EncodeMechanismState(full)), "mécanismes : état reçu de nouveau");
		binding.ClearMechanismStates();
		Check(binding.GetModel().mechanismOpen.empty(), "mécanismes oubliés à la nouvelle session");
	}

	// Butin des gros coffres (08/12/2026) — tirage proposé et résultat : mis en file, rendus
	// une seule fois, paquet mal formé ignoré.
	{
		LootRollOfferMessage offer{};
		offer.rollId = 7u; offer.itemId = 5105u; offer.quantity = 1u; offer.durationSec = 60u; offer.itemName = "Lame";
		Check(binding.ApplyPacket(EncodeLootRollOffer(offer)), "tirage : proposition reçue");
		offer.rollId = 8u;
		Check(binding.ApplyPacket(EncodeLootRollOffer(offer)), "tirage : seconde proposition reçue");
		auto brokenOffer = EncodeLootRollOffer(offer);
		brokenOffer.pop_back();
		Check(!binding.ApplyPacket(brokenOffer), "tirage : proposition mal formée ignorée");
		const auto offers = binding.TakeLootRollOffers();
		Check(offers.size() == 2 && offers[0].rollId == 7u && offers[1].rollId == 8u && offers[0].itemName == "Lame",
			"tirage : deux propositions rendues dans l'ordre");
		Check(binding.TakeLootRollOffers().empty(), "tirage : propositions rendues une seule fois");

		LootRollResultMessage result{};
		result.rollId = 7u; result.itemId = 5105u; result.quantity = 1u;
		result.winnerChoice = 2u; result.winnerDraw = 12u; result.winnerName = "Wismerhill"; result.itemName = "Lame";
		Check(binding.ApplyPacket(EncodeLootRollResult(result)), "tirage : résultat reçu");
		const auto results = binding.TakeLootRollResults();
		Check(results.size() == 1 && results[0].winnerName == "Wismerhill" && results[0].winnerDraw == 12u,
			"tirage : résultat rendu");
		Check(binding.TakeLootRollResults().empty(), "tirage : résultats rendus une seule fois");
	}

	// Boîte à outils — InstanceProgress : décompte reçu, remplacé, masqué ; paquet mal
	// formé ignoré (état conservé).
	{
		InstanceProgressMessage progress{};
		progress.active = true;
		progress.title = "la salle des Échos";
		progress.objectives.push_back({ "Spectres", 2, 12 });
		Check(binding.ApplyPacket(EncodeInstanceProgress(progress)),
			"décompte reçu");
		Check(binding.GetModel().instanceProgress.active && binding.GetModel().instanceProgress.objectives.size() == 1
			&& binding.GetModel().instanceProgress.objectives[0].current == 2,
			"décompte : premier objectif lu");
		progress.objectives[0].current = 3;
		progress.outcome = 1;
		Check(binding.ApplyPacket(EncodeInstanceProgress(progress)),
			"décompte remplacé");
		Check(binding.GetModel().instanceProgress.objectives[0].current == 3 && binding.GetModel().instanceProgress.outcome == 1,
			"décompte : avancement et issue lus");
		auto broken = EncodeInstanceProgress(progress);
		broken.pop_back();
		Check(!binding.ApplyPacket(broken),
			"décompte : paquet mal formé refusé");
		Check(binding.GetModel().instanceProgress.active,
			"décompte conservé après un paquet mal formé");
		Check(binding.ApplyPacket(EncodeInstanceProgress(InstanceProgressMessage{})),
			"décompte masqué reçu");
		Check(!binding.GetModel().instanceProgress.active,
			"décompte masqué");
		progress.outcome = 0;
		Check(binding.ApplyPacket(EncodeInstanceProgress(progress)),
			"décompte reçu de nouveau");
		binding.ClearInstanceProgress();
		Check(!binding.GetModel().instanceProgress.active && binding.GetModel().instanceProgress.objectives.empty(),
			"décompte oublié au Welcome");
	}

	// État en 2 paquets (4 lieux) : liste complète, compteur.
	std::vector<DiscoveredPlaceWire> places = { Place("a"), Place("b"), Place("c"), Place("d") };
	for (const auto& packet : EncodeDiscoveryStatePackets(124u, 666u, places))
		Check(binding.ApplyPacket(packet), "ApplyPacket(DiscoveryState)");
	const engine::client::UIDiscoveryState& d = binding.GetModel().discovery;
	Check(d.known && d.graveyardsVisited == 124u && d.graveyardsTotal == 666u && d.places.size() == 4u,
		"état complet reçu");

	// Nouvel état (reconnexion) : la liste repart de zéro.
	for (const auto& packet : EncodeDiscoveryStatePackets(1u, 666u, { Place("z") }))
		Check(binding.ApplyPacket(packet), "ApplyPacket(DiscoveryState) bis");
	Check(d.places.size() == 1u && d.places[0].id == "z" && d.graveyardsVisited == 1u, "premier paquet : remise à zéro");

	// Événements : compteur, lieu ajouté une fois, file.
	DiscoveryEventMessage visit{};
	visit.kind = DiscoveryEventKind::GraveyardVisited;
	visit.graveyardsVisited = 2u;
	visit.graveyardsTotal = 666u;
	visit.id = "hameau_marn";
	Check(binding.ApplyPacket(EncodeDiscoveryEvent(visit)), "ApplyPacket(DiscoveryEvent visite)");
	DiscoveryEventMessage found{};
	found.kind = DiscoveryEventKind::PlaceDiscovered;
	found.graveyardsVisited = 2u;
	found.graveyardsTotal = 666u;
	found.id = "ville_thurvhal";
	found.place = Place("ville_thurvhal");
	found.place.name = "Thurvhal";
	Check(binding.ApplyPacket(EncodeDiscoveryEvent(found)), "ApplyPacket(DiscoveryEvent lieu)");
	Check(binding.ApplyPacket(EncodeDiscoveryEvent(found)), "ApplyPacket(DiscoveryEvent lieu, doublon)");
	Check(d.graveyardsVisited == 2u && d.places.size() == 2u, "compteur à jour, lieu ajouté une seule fois");

	DiscoveryEventMessage exploit{};
	exploit.kind = DiscoveryEventKind::ExploitUnlocked;
	exploit.graveyardsVisited = 666u;
	exploit.graveyardsTotal = 666u;
	exploit.id = "exploit_pelerin_des_666_tombes";
	exploit.title = "Le Pèlerin des Six Cent Soixante-Six Tombes";
	Check(binding.ApplyPacket(EncodeDiscoveryEvent(exploit)), "ApplyPacket(DiscoveryEvent exploit)");

	const auto events = binding.TakeDiscoveryEvents();
	Check(events.size() == 4u && binding.TakeDiscoveryEvents().empty(), "file des événements vidée par Take");
	if (events.size() == 4u)
	{
		Check(engine::client::FormatDiscoveryEventLine(events[0]) == "Cimetière visité (2/666)", "ligne cimetière");
		Check(engine::client::FormatDiscoveryEventLine(events[1]) == "Lieu découvert : Thurvhal", "ligne lieu");
		Check(engine::client::FormatDiscoveryEventLine(events[3])
			== "Exploit débloqué : Le Pèlerin des Six Cent Soixante-Six Tombes", "ligne exploit");
	}

	if (g_failures == 0)
		std::cout << "[OK] ui_model_discovery_tests\n";
	return g_failures == 0 ? 0 : 1;
}
