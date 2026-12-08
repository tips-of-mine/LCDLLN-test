// mechanisms_tests — objets à deux états (boîte à outils, 07/12/2026) : levier lié, herse,
// trappe, coffre, zone, suite ordonnée, remise à zéro. Module pur.
// Pattern repo : int main() + vérifications + code retour.

#include "src/shardd/world/Mechanisms.h"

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

	/// Levier lié à une herse, coffre, trappe libre, zone, énigme de trois leviers, puis
	/// deux entrées invalides (nature inconnue, sans identifiant).
	const char* kInterieurs = R"({ "schema_version": 1, "world": "interieurs", "mechanism_count": 12, "mechanisms": [
	  { "id": "levier_a", "name": "Levier de l'alcove", "kind": "lever", "x": 10, "y": 300, "z": 0, "radius_m": 2.0,
	    "opens": ["herse_a"], "event": "lever:levier_a", "notice": "Une grille se leve au loin." },
	  { "id": "herse_a", "kind": "gate", "x": 50, "y": 300, "z": 0 },
	  { "id": "coffre_a", "kind": "chest", "x": 55, "y": 300, "z": 0, "loot_source": 9101, "loot_share": "roll", "event": "open:coffre" },
	  { "id": "trappe_libre", "kind": "trapdoor", "x": 80, "y": 300, "z": 0, "reset_seconds": 60 },
	  { "id": "zone_arene", "kind": "zone", "x": 200, "y": 300, "z": 0, "radius_m": 20, "event": "enter:arene" },
	  { "id": "l1", "kind": "lever", "x": 0, "y": 0, "z": 10 },
	  { "id": "l2", "kind": "lever", "x": 0, "y": 0, "z": 20 },
	  { "id": "l3", "kind": "lever", "x": 0, "y": 0, "z": 30 },
	  { "id": "herse_enigme", "kind": "gate", "x": 0, "y": 0, "z": 40, "sequence": ["l2", "l1", "l3"], "event": "open:enigme" },
	  { "id": "inconnu", "kind": "catapulte", "x": 1, "y": 0, "z": 1 },
	  { "name": "sans id", "kind": "lever", "x": 2, "y": 0, "z": 2 } ] })";

	bool Has(const std::vector<size_t>& v, size_t i) { return std::find(v.begin(), v.end(), i) != v.end(); }
	bool HasEvent(const std::vector<std::string>& v, const char* e) { return std::find(v.begin(), v.end(), std::string(e)) != v.end(); }
}

int main()
{
	using engine::server::MechanismChange;
	using engine::server::MechanismKind;
	using engine::server::Mechanisms;
	using engine::server::MechanismStates;
	using engine::server::MechanismUseOutcome;
	using engine::world::cells::CellMap;

	Mechanisms defs;
	std::string err;
	Check(defs.AddFromText(kInterieurs, err), "chargement");
	Check(defs.Count() == 9, "9 mecanismes (nature inconnue et entree sans id ignorees)");
	Check(!defs.AddFromText(R"({ "schema_version": 2, "world": "interieurs", "mechanisms": [] })", err), "schema_version refuse");
	Check(!defs.AddFromText(R"({ "schema_version": 1, "world": "nulle_part", "mechanisms": [] })", err), "monde inconnu refuse");
	Check(!defs.AddFromText("{ pas du json", err) && defs.Count() == 9, "JSON invalide : rien ajoute");

	const size_t levier = defs.IndexOf(CellMap::Interieurs, "levier_a");
	const size_t herse = defs.IndexOf(CellMap::Interieurs, "herse_a");
	const size_t coffre = defs.IndexOf(CellMap::Interieurs, "coffre_a");
	const size_t trappe = defs.IndexOf(CellMap::Interieurs, "trappe_libre");
	const size_t zone = defs.IndexOf(CellMap::Interieurs, "zone_arene");
	const size_t l1 = defs.IndexOf(CellMap::Interieurs, "l1");
	const size_t l2 = defs.IndexOf(CellMap::Interieurs, "l2");
	const size_t l3 = defs.IndexOf(CellMap::Interieurs, "l3");
	const size_t enigme = defs.IndexOf(CellMap::Interieurs, "herse_enigme");
	Check(levier != Mechanisms::kNone && herse != Mechanisms::kNone && enigme != Mechanisms::kNone, "indices trouves");
	Check(defs.IndexOf(CellMap::Royaumes, "levier_a") == Mechanisms::kNone, "mecanisme propre a sa carte");
	Check(defs.At(coffre).lootSource == 9101u && defs.At(zone).kind == MechanismKind::Zone, "champs lus");
	Check(defs.At(coffre).lootRoll && !defs.At(levier).lootRoll, "gros coffre : butin tire ; defaut : personnel");

	// Qui peut etre actionne par un joueur.
	Check(defs.IsDirectlyUsable(levier) && defs.IsDirectlyUsable(coffre), "levier et coffre : actionnables");
	Check(!defs.IsDirectlyUsable(herse), "herse commandee par un levier : non actionnable");
	Check(defs.IsDirectlyUsable(trappe), "trappe sans levier : actionnable");
	Check(!defs.IsDirectlyUsable(zone) && !defs.IsDirectlyUsable(enigme), "zone et herse a suite : non actionnables");
	Check(!defs.IsDirectlyUsable(999), "indice invalide : non actionnable");

	// Levier lie : ouvre la herse, signale son evenement, une seule fois.
	MechanismStates s;
	Check(s.Empty() && !s.IsOpen(herse), "etat initial : tout ferme");
	Check(s.Use(defs, herse, 1000).outcome == MechanismUseOutcome::NotUsable && !s.IsOpen(herse), "herse : refus direct");
	MechanismChange c = s.Use(defs, levier, 1000);
	Check(c.outcome == MechanismUseOutcome::Opened && s.IsOpen(levier) && s.IsOpen(herse), "levier : ouvre la herse");
	Check(Has(c.changed, levier) && Has(c.changed, herse) && c.changed.size() == 2, "levier : deux etats changes");
	Check(HasEvent(c.events, "lever:levier_a") && c.events.size() == 1, "levier : evenement signale");
	Check(s.Use(defs, levier, 2000).outcome == MechanismUseOutcome::AlreadyOpen, "levier : deja ouvert");
	Check(s.Use(defs, 999, 2000).outcome == MechanismUseOutcome::Unknown, "indice invalide");

	// Coffre : une fois.
	c = s.Use(defs, coffre, 3000);
	Check(c.outcome == MechanismUseOutcome::Opened && Has(c.opened, coffre) && HasEvent(c.events, "open:coffre"), "coffre ouvert");
	Check(s.Use(defs, coffre, 3500).outcome == MechanismUseOutcome::AlreadyOpen, "coffre : une seule fois");

	// Zone : a l'entree d'un joueur, une fois, sur sa carte seulement.
	Check(s.EnterZones(defs, CellMap::Interieurs, 100.0, 0.0, 4000).changed.empty(), "hors de la zone : rien");
	Check(s.EnterZones(defs, CellMap::Royaumes, 200.0, 0.0, 4000).changed.empty(), "autre carte : rien");
	c = s.EnterZones(defs, CellMap::Interieurs, 190.0, 5.0, 4000);
	Check(c.outcome == MechanismUseOutcome::Opened && s.IsOpen(zone) && HasEvent(c.events, "enter:arene"), "zone declenchee");
	Check(s.EnterZones(defs, CellMap::Interieurs, 190.0, 5.0, 5000).changed.empty(), "zone : une seule fois");

	// Remise a zero (monde persistant) : la trappe se referme apres 60 s, pas le levier (0 = jamais).
	Check(s.Use(defs, trappe, 10'000).outcome == MechanismUseOutcome::Opened, "trappe ouverte");
	Check(s.Tick(defs, 69'000).changed.empty() && s.IsOpen(trappe), "trappe encore ouverte a 59 s");
	c = s.Tick(defs, 70'000);
	Check(Has(c.changed, trappe) && !s.IsOpen(trappe) && s.IsOpen(levier), "trappe refermee a 60 s, levier intact");
	Check(s.Use(defs, trappe, 71'000).outcome == MechanismUseOutcome::Opened, "trappe de nouveau actionnable");

	// Enigme : l2, l1, l3 dans l'ordre. Une erreur referme tout.
	MechanismStates e;
	Check(e.Use(defs, l1, 100).outcome == MechanismUseOutcome::SequenceReset && !e.IsOpen(l1), "l1 en premier : refus, rien d'ouvert");
	Check(e.Use(defs, l2, 200).outcome == MechanismUseOutcome::Opened && e.IsOpen(l2), "l2 : premier de la suite");
	c = e.Use(defs, l3, 300);
	Check(c.outcome == MechanismUseOutcome::SequenceReset && !e.IsOpen(l2) && !e.IsOpen(l3) && Has(c.changed, l2), "l3 trop tot : suite refermee");
	Check(e.Use(defs, l2, 400).outcome == MechanismUseOutcome::Opened, "reprise : l2");
	Check(e.Use(defs, l1, 500).outcome == MechanismUseOutcome::Opened && !e.IsOpen(enigme), "l1 : herse encore fermee");
	c = e.Use(defs, l3, 600);
	Check(c.outcome == MechanismUseOutcome::Opened && e.IsOpen(enigme) && Has(c.opened, enigme) && HasEvent(c.events, "open:enigme"),
		"l3 : la herse de l'enigme s'ouvre");
	const std::vector<size_t> open = e.OpenIndices();
	Check(open.size() == 4 && std::is_sorted(open.begin(), open.end()), "instantane : 4 ouverts, tries");

	// Les portees sont independantes (un exemplaire n'ouvre pas la herse d'un autre).
	MechanismStates other;
	Check(!other.IsOpen(herse) && !other.IsOpen(enigme), "autre exemplaire : tout ferme");

	Check(std::string(Mechanisms::KindName(MechanismKind::Trapdoor)) == "trapdoor", "nom de nature");

	if (g_fail != 0) { std::printf("mechanisms_tests : %d echec(s)\n", g_fail); return 1; }
	std::puts("mechanisms_tests : OK");
	return 0;
}
