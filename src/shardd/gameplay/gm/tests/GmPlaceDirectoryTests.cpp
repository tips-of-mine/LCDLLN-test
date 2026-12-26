// ADM.1 — Tests : annuaire des lieux (/tp <lieu>, /places), état MJ d'un joueur
// (vitesse, vol, gel) et message GmStateUpdate (kind 104).

#include "src/shardd/gameplay/gm/GmPlaceDirectory.h"
#include "src/shardd/gameplay/gm/GmPlayerState.h"
#include "src/shared/network/ServerProtocol.h"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <string>

namespace
{
	int s_failCount = 0;

	void Check(bool ok, const std::string& msg)
	{
		if (!ok)
		{
			++s_failCount;
			std::cerr << "[FAIL] " << msg << std::endl;
		}
	}

	constexpr const char* kPlacesJson = R"({
  "schema_version": 1,
  "terrain": { "size_m": 20000, "origin_x": -10000, "origin_z": -10000 },
  "cities": [
    { "id": "lhynn", "name": "L'hynn", "kind": "capitale", "x": 1250.5, "z": -820.25 },
    { "id": "marn_village", "name": "Marn", "kind": "village", "x": 300, "z": 400 }
  ],
  "pois": [
    { "id": "lac_marn", "name": "Lac de Marn", "kind": "lac", "x": 320, "z": 460 },
    { "id": "foret_noire", "name": "Forêt Noire", "kind": "forêt", "x": -2000, "z": 50 }
  ],
  "regions": [
    { "id": "empire", "name": "Terres de l'Empereur", "x_min": 0, "x_max": 4000, "z_min": -2000, "z_max": 0 }
  ]
})";
}

int main()
{
	using namespace engine::server::gm;

	// --- Repli du texte ---
	Check(FoldPlaceText("L'Hynn") == "lhynn", "repli : apostrophe et majuscule");
	Check(FoldPlaceText("Forêt Noire") == "foretnoire", "repli : accent et espace");
	Check(FoldPlaceText("ÉCHO-Sud") == "echosud", "repli : majuscule accentuée et tiret");

	// --- Chargement ---
	GmPlaceDirectory dir;
	GmPlace start;
	start.id = "lhynn";
	start.name = "L'hynn";
	start.detail = "départ des humains";
	start.kind = GmPlaceKind::Start;
	start.x = 1250.0f;
	start.z = -820.0f;
	dir.Add(start);
	std::string err;
	Check(dir.LoadFromText(kPlacesJson, err), "chargement places.json : " + err);
	Check(dir.Size() == 6u, "2 villes + 2 lieux + 1 région + 1 départ conservé (" + std::to_string(dir.Size()) + ")");
	Check(!dir.LoadFromText("{ pas du json", err), "JSON invalide refusé");
	Check(dir.Size() == 1u, "après échec : seuls les départs restent");
	Check(dir.LoadFromText(kPlacesJson, err), "rechargement");

	// --- Recherche ---
	auto r = dir.Search("lhynn");
	Check(!r.empty() && r[0]->kind == GmPlaceKind::City && std::fabs(r[0]->x - 1250.5f) < 0.01f,
		"recherche exacte : la ville passe avant le départ du même nom");
	r = dir.Search("lac de marn");
	Check(!r.empty() && r[0]->id == "lac_marn", "recherche multi-mots sans majuscules");
	r = dir.Search("foret");
	Check(!r.empty() && r[0]->name == "Forêt Noire", "recherche sans accent");
	r = dir.Search("marn");
	Check(r.size() >= 2u && r[0]->name == "Marn", "nom exact avant « contient »");
	r = dir.Search("empereur");
	Check(!r.empty() && r[0]->kind == GmPlaceKind::Region && std::fabs(r[0]->x - 2000.0f) < 0.01f
		&& std::fabs(r[0]->z + 1000.0f) < 0.01f, "région : centre du rectangle");
	Check(dir.Search("zzz").empty() && dir.Search("").empty(), "recherche sans résultat");

	// --- ADM.2 : région contenant un point, lieu le plus proche ---
	const GmPlace* region = dir.RegionAt(1000.0f, -500.0f);
	Check(region != nullptr && region->id == "empire", "région contenant le point");
	Check(dir.RegionAt(-5000.0f, 5000.0f) == nullptr, "hors de toute région");
	float dist = 0.0f;
	const GmPlace* near = dir.Nearest(330.0f, 470.0f, dist);
	Check(near != nullptr && near->id == "lac_marn" && dist < 20.0f, "lieu le plus proche (régions ignorées)");


	// --- Liste ---
	const auto all = dir.List("");
	Check(all.size() == 6u, "liste complète");
	bool sorted = true;
	for (size_t i = 1; i < all.size(); ++i)
		sorted = sorted && FoldPlaceText(all[i - 1]->name) <= FoldPlaceText(all[i]->name);
	Check(sorted, "liste triée par nom");
	Check(dir.List("marn").size() == 2u, "liste filtrée");

	// --- État MJ ---
	GmPlayerState st;
	Check(!st.IsActive() && st.Flags() == 0u && st.EffectiveSpeedMultiplier() == 1.0f, "état neutre");
	st.speedMultiplier = 5.0f;
	Check(st.IsActive() && std::fabs(st.EffectiveSpeedMultiplier() - 5.0f) < 1e-5f, "vitesse ×5");
	st.flying = true;
	Check((st.Flags() & kGmFlagFly) != 0u, "drapeau vol");
	st.frozen = true;
	Check(st.EffectiveSpeedMultiplier() == 0.0f && (st.Flags() & kGmFlagFrozen) != 0u, "gel : vitesse nulle");
	st.frozen = false;
	st.mounted = true;
	Check(std::fabs(st.EffectiveSpeedMultiplier() - 5.0f * kGmDefaultMountMultiplier) < 1e-4f, "monture multipliée");
	Check(ClampSpeedMultiplier(50.0) == kGmMaxSpeedMultiplier && ClampSpeedMultiplier(0.01) == kGmMinSpeedMultiplier
		&& ClampSpeedMultiplier(0.0) < 0.0f && ClampSpeedMultiplier(-2.0) < 0.0f, "bornes de /speed");
	float dx = 0.0f;
	float dz = 0.0f;
	ForwardOffset(0.0f, 10.0f, dx, dz);
	Check(std::fabs(dx) < 1e-4f && std::fabs(dz - 10.0f) < 1e-4f, "avant à yaw 0 = +Z");
	ForwardOffset(1.5707963f, 10.0f, dx, dz);
	Check(std::fabs(dx - 10.0f) < 1e-3f && std::fabs(dz) < 1e-3f, "avant à yaw π/2 = +X");

	// --- GmStateUpdate (kind 104) ---
	engine::server::GmStateUpdateMessage msg{};
	msg.clientId = 42;
	msg.flags = kGmFlagFly | kGmFlagFrozen;
	msg.speedMultiplier = 3.5f;
	const auto packet = engine::server::EncodeGmStateUpdate(msg);
	engine::server::GmStateUpdateMessage back{};
	Check(engine::server::DecodeGmStateUpdate(packet, back) && back.clientId == 42 && back.flags == msg.flags
		&& std::fabs(back.speedMultiplier - 3.5f) < 1e-6f, "GmStateUpdate aller-retour");
	msg.speedMultiplier = NAN;
	engine::server::GmStateUpdateMessage bad{};
	Check(!engine::server::DecodeGmStateUpdate(engine::server::EncodeGmStateUpdate(msg), bad), "GmStateUpdate NaN refusé");

	// Seconde carte (Les Enfers) : lieux ajoutés avec leur carte, recherches par carte.
	{
		using engine::world::cells::CellMap;
		const size_t before = dir.Size();
		Check(dir.AppendFromText(R"({ "schema_version": 1, "world": "enfers",
		  "cities": [ { "id": "citadelle_legion", "name": "Citadelle de la Legion", "kind": "camp", "x": 0, "z": 3 } ],
		  "pois": [ { "id": "poi_enfers_porte_5", "name": "Portail V", "kind": "portail", "x": 30, "z": 300 } ] })", err),
			"ajout des lieux des enfers : " + err);
		Check(dir.Size() == before + 2u, "lieux des enfers ajoutés sans retirer ceux du continent");
		const auto hell = dir.Search("citadelle");
		Check(!hell.empty() && hell[0]->map == CellMap::Enfers, "lieu des enfers : carte enfers");
		Check(!dir.Search("Marn").empty() && dir.Search("Marn")[0]->map == CellMap::Royaumes, "lieu du continent : carte royaumes");
		float d = 0.0f;
		const GmPlace* nearHell = dir.Nearest(10.0f, 10.0f, d, CellMap::Enfers);
		Check(nearHell != nullptr && nearHell->id == "citadelle_legion", "plus proche sur la carte des enfers");
		const GmPlace* nearContinent = dir.Nearest(10.0f, 10.0f, d);
		Check(nearContinent != nullptr && nearContinent->map == CellMap::Royaumes, "plus proche sur le continent (carte par défaut)");
		Check(dir.RegionAt(2000.0f, 0.0f, CellMap::Enfers) == nullptr, "régions du continent absentes des enfers");
	}

	// v1.0.110 — lieux secrets (secret_places.json, "secret": true) : ajoutés, marqués
	// secret, détail préfixé ; les lieux publics restent non secrets.
	{
		const size_t before = dir.Size();
		Check(dir.AppendFromText(R"({ "schema_version": 1, "world": "royaumes", "secret": true,
		  "cities": [ { "id": "ville_thurvhal", "name": "Thurvhal", "kind": "bourg", "x": 5000, "z": 5000 } ],
		  "pois": [ { "id": "poi_grotte_xygga", "name": "Grotte du volcan endormi", "kind": "salle", "x": 6000, "z": 6000 } ] })", err),
			"ajout des lieux secrets : " + err);
		Check(dir.Size() == before + 2u, "lieux secrets ajoutés");
		const auto cave = dir.Search("grotte du volcan");
		Check(!cave.empty() && cave[0]->secret && cave[0]->detail == "secret · salle", "lieu secret marqué, détail préfixé");
		const auto pub = dir.Search("Marn");
		Check(!pub.empty() && !pub[0]->secret, "lieu public non secret");
	}

	// 13/12/2026 (playtest ORA-17) — point d'arrivée des téléportations (tp_x, tp_z) :
	// lu quand les deux clés sont là, sinon on arrive au centre du lieu.
	{
		Check(dir.AppendFromText(R"({ "schema_version": 1, "world": "royaumes",
		  "cities": [ { "id": "ville_oracle_camp", "name": "Camp de l'Oracle", "kind": "camp", "x": -250, "z": -1500,
		                "tp_x": -293.84, "tp_z": -1456.16 },
		              { "id": "ville_sans_tp", "name": "Bourg demi", "kind": "bourg", "x": 10, "z": 20, "tp_x": 99 } ],
		  "pois": [ { "id": "poi_tp", "name": "Rocher test", "kind": "monolithe", "x": 1, "z": 2, "tp_x": 3, "tp_z": 4 },
		              { "id": "poi_haut", "name": "Palais test", "kind": "palais", "x": 5, "z": 6, "tp_x": 7, "tp_z": 8, "tp_y": 420.5 } ] })", err),
			"ajout de lieux avec arrivée : " + err);
		const auto camp = dir.Search("camp de l'oracle");
		Check(!camp.empty() && camp[0]->hasArrival && std::fabs(camp[0]->TeleportX() + 293.84f) < 0.01f
			&& std::fabs(camp[0]->TeleportZ() + 1456.16f) < 0.01f && std::fabs(camp[0]->x + 250.0f) < 0.01f,
			"ville avec arrivée : téléportation sur tp_x/tp_z, centre gardé pour l'annuaire");
		const auto half = dir.Search("bourg demi");
		Check(!half.empty() && !half[0]->hasArrival && std::fabs(half[0]->TeleportX() - 10.0f) < 0.01f,
			"arrivée incomplète (tp_x seul) ignorée : centre du lieu");
		const auto rock = dir.Search("rocher test");
		Check(!rock.empty() && rock[0]->hasArrival && std::fabs(rock[0]->TeleportZ() - 4.0f) < 0.01f && !rock[0]->hasArrivalY, "lieu avec arrivée au sol");
		const auto high = dir.Search("palais test");
		Check(!high.empty() && high[0]->hasArrivalY && std::fabs(high[0]->arrivalY - 420.5f) < 0.01f,
			"MAG-13 : altitude d'arrivée d'un lieu bâti au-dessus du relief");
		const auto marn = dir.Search("Marn");
		Check(!marn.empty() && !marn[0]->hasArrival && std::fabs(marn[0]->TeleportX() - marn[0]->x) < 0.01f,
			"lieu sans arrivée : téléportation au centre");
	}

	// 14/12/2026 (playtest MAG-01) — le nom de la cité trouve la ville dont l'identifiant
	// finit par « _of_<cité> », avant un lieu voisin qui porte ce nom.
	{
		Check(dir.AppendFromText(R"({ "schema_version": 1, "world": "royaumes",
		  "cities": [ { "id": "sauken_glude_of_magistrya", "name": "Sauken Glude", "kind": "ville", "x": -30000, "z": -30000 } ],
		  "pois": [ { "id": "poi_tumulus_magistrya", "name": "Tumulus de la plaine de Magistrya", "kind": "sanctuaire", "x": -20000, "z": -30000 } ] })", err),
			"ajout de la ville-tour : " + err);
		const auto city = dir.Search("magistrya");
		Check(city.size() >= 2u && city[0]->id == "sauken_glude_of_magistrya", "/tp magistrya : la ville avant le tumulus");
		const auto listed = dir.List("Magistrya");
		Check(std::any_of(listed.begin(), listed.end(), [](const GmPlace* q) { return q->id == "sauken_glude_of_magistrya"; }),
			"/places magistrya : la ville listée");
	}

	if (s_failCount == 0)
		std::cout << "gm_place_directory_tests : tout est vert" << std::endl;
	return s_failCount == 0 ? 0 : 1;
}
