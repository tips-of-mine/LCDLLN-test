// quest_spots_tests — points et objets de quête (lot 3 du 08/12/2026). Module pur.
// Pattern repo : int main() + vérifications + code retour.

#include "src/shardd/world/QuestSpots.h"

#include <cstdio>
#include <string>

using engine::server::QuestSpotKind;
using engine::server::QuestSpots;
namespace cells = engine::world::cells;

namespace
{
	int g_fail = 0;
	void Check(bool ok, const char* what)
	{
		if (!ok) { std::printf("FAIL: %s\n", what); ++g_fail; }
	}
}

int main()
{
	const char* royaumes = R"({ "schema_version": 1, "world": "royaumes", "spot_count": 6, "spots": [
	  { "id": "belvedere", "kind": "spot", "name": "Belvedere", "x": 100, "y": 300, "z": 50, "radius_m": 6 },
	  { "id": "indice", "kind": "object", "x": 10, "y": 300, "z": 0, "radius_m": 2.5 },
	  { "id": "belvedere", "kind": "object", "x": 0, "y": 0, "z": 0 },
	  { "id": "bizarre", "kind": "catapulte", "x": 1, "y": 0, "z": 1 },
	  { "kind": "spot", "x": 2, "y": 0, "z": 2 } ] })";
	QuestSpots spots;
	std::string err;
	Check(spots.AddFromText(royaumes, err) && spots.Count() == 3, "trois entrees valides (nature inconnue et sans identifiant ignorees)");
	const size_t spot = spots.IndexOf(cells::CellMap::Royaumes, QuestSpotKind::Spot, "belvedere");
	const size_t object = spots.IndexOf(cells::CellMap::Royaumes, QuestSpotKind::Object, "indice");
	Check(spot != QuestSpots::kNone && object != QuestSpots::kNone
		&& spots.IndexOf(cells::CellMap::Royaumes, QuestSpotKind::Object, "belvedere") != spot,
		"un point et un objet de meme identifiant sont distincts");
	Check(spots.IndexOf(cells::CellMap::Interieurs, QuestSpotKind::Spot, "belvedere") == QuestSpots::kNone
		&& spots.IndexOf(cells::CellMap::Royaumes, QuestSpotKind::Spot, "indice") == QuestSpots::kNone,
		"recherche par carte et par nature");
	if (spot != QuestSpots::kNone && object != QuestSpots::kNone)
	{
		Check(spots.At(spot).name == "Belvedere" && spots.At(object).name == "indice", "nom lu, identifiant par defaut");
		Check(spots.Contains(spot, 104.0, 54.0) && !spots.Contains(spot, 106.1, 50.0) && spots.Contains(spot, 106.1, 50.0, 1.0),
			"disque du point, marge");
		Check(spots.Contains(object, 12.0, 0.0) && !spots.Contains(object, 13.0, 0.0)
			&& spots.Contains(object, 13.0, 0.0, QuestSpots::kObjectReachMarginM), "portee d'un objet, marge d'interaction");
	}
	Check(!spots.Contains(QuestSpots::kNone, 0.0, 0.0), "indice invalide");
	// Remplacement d'un identifiant déjà connu.
	Check(spots.AddFromText(R"({ "schema_version": 1, "world": "royaumes", "spots": [
	  { "id": "belvedere", "kind": "spot", "x": 500, "y": 0, "z": 500, "radius_m": 3 } ] })", err)
		&& spots.Count() == 3 && spots.Contains(spots.IndexOf(cells::CellMap::Royaumes, QuestSpotKind::Spot, "belvedere"), 500.0, 500.0),
		"identifiant deja connu remplace");
	QuestSpots bad;
	Check(!bad.AddFromText("{", err) && !bad.AddFromText(R"({ "schema_version": 2, "world": "royaumes" })", err)
		&& !bad.AddFromText(R"({ "schema_version": 1, "world": "ailleurs" })", err) && bad.Count() == 0,
		"JSON invalide, schema ou monde inconnu refuses");

	if (g_fail == 0) std::printf("quest_spots_tests OK\n");
	return g_fail == 0 ? 0 : 1;
}
