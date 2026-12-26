// world_gen_tests — tests du générateur de monde « Royaumes » (CPU pur, CI Linux).
//
// 1. scatter.bin : round-trip bit-à-bit v1 et v2 (table de chunks) + rejets.
// 2. PNG : l'encodeur maison est relu par stb_image (décodeur du client).
// 3. Master réel (game/data/world/royaumes/world_master.json) : chargement OK,
//    échelle 10 km, une ville de départ par faction (v1.0.61 : hameaux dédiés
//    voisins de leur ville), villes de départ dans les cellules générées.
// 4. Génération de la cellule du hameau de Marn vers DEUX dossiers : octets
//    identiques (déterminisme), puis invariants (heightmap 2049², chunks,
//    plus de départ à Marn, spawners en coordonnées globales DANS la cellule).
// 5. Génération de la cellule voisine (ouest) : la colonne de frontière de la
//    heightmap est IDENTIQUE des deux côtés (raccord sans couture) ; puis d'une
//    cellule de départ de faction (Haeldorf) : spawn par défaut au sec.
// 6. État « reconstruction » (Kendrhir) : maisons, ruines et chantiers
//    mêlés, auberge en service, étais autour des chantiers ; v1.0.142 : apparence
//    d'après le tome 1 (rempart de rondins, tours, portes, contreforts, donjon,
//    maisons de planches, restes du siège) et clé `apparence` du master validée.
// 7. EAU.5 : cuvettes sous la mer isolées comblées (mer reliée conservée) ;
//    lac creusé d'après son polygone, rives au-dessus de l'eau même à flanc
//    de pente (digue), pas de digue sur un lit de rivière.
// 8. Seconde carte « enfers » : master (9 cellules 3×3 depuis la v1.0.71 : croix
//    volcanique et 4 coins montagneux ; départ de la Légion infernale, 5 portails
//    appariés aux Portes des enfers du continent), puis génération complète →
//    dossiers zones/enfers_*, zone ids 2 000 000+, cimetière neutre, mines des coins
//    tenues par la Légion (pas de nains), start_locations.json et portals.json.
// 9. v1.0.81 : lieux des Enfers des tomes 15-22 sur les bras de la croix (pas
//    sur la case de la Citadelle, toujours 5 portails) et 11 grottes de dragons
//    de Xygga dans le monde des Royaumes (Xygga en case volcanique, au sec, hors
//    des cases à ville, loin des routes).
// 10. v1.0.82 : entrée cachée des Ophidiens dans la jungle de Leviathan (N010_E010,
//    cellule générée) : salle au sec, hors case à ville, loin des routes et à plus de
//    15 km de toute grotte de dragon.
// 11. v1.0.83 : palette infernale des Enfers (aucune herbe, neige, forêt ni
//    broussaille ; lave jaune-orange sur la carte du monde) ; la cellule des
//    Royaumes N003_W009 garde herbe, masque d'herbe et forêt (palette historique).
// 12. v1.0.107 : gouffre caché de Deathtrap Canyon (S008_E010) : profondeur, fond plat,
//    parois, galerie, Thurvhal au fond (secrète, sans route), route 000074 intacte,
//    déterminisme, 3 cellules hors S008_E010 identiques octet pour octet au monde sans
//    gouffre, réapparition au cimetière du gouffre pour une mort dans le canyon (règle du
//    shard, RespawnRules.h) et inchangée ailleurs.
// 13. v1.0.149 : la Lune (master, cellule du palais, arche de la Tour Carrée, génération
//    complète ; TestLuneV1149).

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

#include "lib/PngWriter.h"
#include "lib/Toolbox.h"
#include "lib/WorldGen.h"
#include "lib/WorldGenContext.h"

#include "src/shared/world/LavaMask.h"
#include "src/shared/world/RespawnRules.h"
#include "src/shared/world/WorldCells.h"

#include "src/shared/world/instances/Buildings.h"
#include "src/shared/world/instances/ForestMask.h"
#include "src/shared/world/GroundMap.h"
#include "src/shared/world/instances/ScatterInstances.h"

#include <zone_builder/JsonDocument.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <functional>
#include <fstream>
#include <limits>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace
{
	int g_failures = 0;
	void Check(bool ok, const char* what)
	{
		if (!ok) { std::fprintf(stderr, "[FAIL] %s\n", what); ++g_failures; }
		else std::printf("[ OK ] %s\n", what);
	}

	std::vector<uint8_t> ReadBytes(const std::filesystem::path& p)
	{
		std::ifstream f(p, std::ios::binary);
		return std::vector<uint8_t>((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
	}
	std::string ReadText(const std::filesystem::path& p)
	{
		std::ifstream f(p, std::ios::binary);
		std::stringstream ss; ss << f.rdbuf(); return ss.str();
	}

	void TestScatterRoundTrip()
	{
		using namespace engine::world::instances;
		ScatterFile a;
		a.meshPaths = { "meshes/props/CommonTree_1.gltf", "meshes/props/Rock_Medium_2.gltf" };
		for (int i = 0; i < 50; ++i)
		{
			ScatterInstance in;
			in.meshIndex = static_cast<uint16_t>(i % 2);
			in.flags = static_cast<uint8_t>(i % 8);
			in.cullClass = static_cast<uint8_t>(i % 3);
			in.x = 1.25f * i; in.z = -0.5f * i; in.yOffset = -0.1f; in.yawDeg = 7.0f * i;
			in.scale = 1.0f + 0.01f * i; in.collisionRadius = 0.5f; in.tiltDeg = 2.0f;
			a.instances.push_back(in);
		}
		const std::vector<uint8_t> bytes = SaveScatterBin(a);
		ScatterFile b; std::string err;
		Check(LoadScatterBin(bytes, b, err), "scatter.bin : relecture OK");
		Check(b.meshPaths == a.meshPaths && b.instances.size() == a.instances.size(), "scatter.bin : tables identiques");
		Check(SaveScatterBin(b) == bytes, "scatter.bin : round-trip bit-a-bit");
		std::vector<uint8_t> bad = bytes; bad[0] ^= 0xFF;
		Check(!LoadScatterBin(bad, b, err), "scatter.bin : magic invalide rejete");
		std::vector<uint8_t> cut(bytes.begin(), bytes.end() - 5);
		Check(!LoadScatterBin(cut, b, err), "scatter.bin : fichier tronque rejete");
		ScatterFile c = a; c.instances[3].meshIndex = 9;
		Check(!LoadScatterBin(SaveScatterBin(c), b, err), "scatter.bin : meshIndex hors table rejete");
		// v2 : table de chunks 2x2 (instances triées par chunk).
		ScatterFile v2 = a;
		v2.chunks.originX = -10.0f; v2.chunks.originZ = 20.0f; v2.chunks.chunkSizeM = 500.0f;
		v2.chunks.cols = 2; v2.chunks.rows = 2;
		v2.chunks.ranges = { { 0, 10 }, { 10, 15 }, { 25, 0 }, { 25, 25 } };
		const std::vector<uint8_t> b2 = SaveScatterBin(v2);
		ScatterFile r2;
		Check(LoadScatterBin(b2, r2, err) && r2.chunks.cols == 2 && r2.chunks.ranges.size() == 4
			&& r2.chunks.ranges[3].first == 25 && r2.chunks.ranges[3].count == 25, "scatter.bin v2 : table de chunks relue");
		Check(SaveScatterBin(r2) == b2, "scatter.bin v2 : round-trip bit-a-bit");
		ScatterFile bad2 = v2; bad2.chunks.ranges[3].count = 99;
		Check(!LoadScatterBin(SaveScatterBin(bad2), r2, err), "scatter.bin v2 : plage hors instances rejetee");
		Check(SaveScatterBin(a)[4] == 1, "scatter.bin sans chunks : reste v1");
	}

	void TestPng()
	{
		const uint32_t W = 37, H = 23;
		std::vector<uint8_t> rgb(W * H * 3);
		for (uint32_t i = 0; i < rgb.size(); ++i) rgb[i] = static_cast<uint8_t>((i * 7) ^ (i / 13));
		for (uint32_t i = 0; i < 300; ++i) rgb[i] = 200; // plage répétée (chemin LZ77)
		const std::vector<uint8_t> png = tools::world_gen::EncodePngRgb(rgb, W, H);
		int w = 0, h = 0, n = 0;
		unsigned char* px = stbi_load_from_memory(png.data(), static_cast<int>(png.size()), &w, &h, &n, 3);
		Check(px != nullptr && w == static_cast<int>(W) && h == static_cast<int>(H), "PNG : decode par stb_image");
		bool same = px != nullptr;
		for (uint32_t i = 0; same && i < rgb.size(); ++i) same = px[i] == rgb[i];
		Check(same, "PNG : pixels identiques apres decodage");
		stbi_image_free(px);
	}

	// Chargement du master du dépôt et contrôles de sa validation (cellules, reliefs, positions, routes du lore…).
	void TestMaster()
	{
		tools::world_gen::WorldMaster m;
		std::string err;
		const bool ok = tools::world_gen::LoadWorldMaster(LCDLLN_CONTENT_DIR, "royaumes", m, err);
		if (!ok) std::fprintf(stderr, "  %s\n", err.c_str());
		Check(ok, "master royaumes : chargement et validation");
		Check(m.cities.size() >= 30, "master : au moins 30 agglomerations");
		// v1.0.118 : niveaux de référence des régions par faction de jeu (sync_levels.py),
		// triés par faction ; Terres de l'Empereur 10-30, Lune Noire et Dzorak 20-35.
		{
			size_t avecNiveaux = 0;
			bool empereur = false;
			for (const auto& r : m.regions)
			{
				if (!r.levels.empty()) ++avecNiveaux;
				bool trie = true;
				for (size_t b = 1; b < r.levels.size(); ++b) trie = trie && r.levels[b - 1].faction < r.levels[b].faction;
				Check(trie, "master : niveaux de region tries par faction");
				if (r.id != "terres_de_lempereur") continue;
				for (const auto& b : r.levels)
					empereur = empereur || (b.faction == "lune_noire" && b.minLevel == 20 && b.maxLevel == 35);
			}
			Check(avecNiveaux >= 17 && empereur, "master : niveaux des regions (v1.0.118, 17 regions, Empereur 20-35 pour la Lune Noire)");
		}
		// v1.0.61 : départs par FACTION (identifiants de game/data/races/factions.json) ;
		// la Légion infernale naît aux Enfers (world/enfers/world_master.json).
		std::set<std::string> factions;
		std::map<std::string, const tools::world_gen::CityDef*> startOf;
		for (const auto& c : m.cities) for (const auto& f : c.startFor) { factions.insert(f); startOf[f] = &c; }
		Check(factions == std::set<std::string>{ "lumiere", "justice", "dzorak", "dragons", "naine", "elfe", "legions_imperiales" },
			"master : une ville de depart par faction du continent (legion aux enfers)");
		// Chaque départ est un hameau dédié, dans une case voisine de sa ville de référence
		// (Palais des Maîtres des Dragons : sans ville au master, son sanctuaire, même case S003_W004).
		const std::map<std::string, std::string> nearCity = {
			{ "lumiere", "ville_altenberg" }, { "justice", "ville_sysigie" }, { "dzorak", "leviathan_jungle" },
			{ "dragons", "poi_sanctuaire_chevaliers_dragons" }, { "naine", "ville_ghrunke_dash" }, { "elfe", "ville_northind" },
			{ "legions_imperiales", "ville_lhynn" } };
		bool hamletsNear = true;
		for (const auto& [faction, cityId] : nearCity)
		{
			const tools::world_gen::CityDef* start = startOf.count(faction) ? startOf[faction] : nullptr;
			int refN = 0, refE = 0;
			bool found = false;
			for (const auto& c : m.cities)
				if (c.id == cityId) { found = tools::world_gen::ParseCellId(c.cell, refN, refE); }
			for (const auto& p : m.pois)
				if (!found && p.id == cityId) { found = tools::world_gen::ParseCellId(p.cell, refN, refE); }
			// v1.0.72 : Syllaërin (elfe) déplacé par le propriétaire deux cases à l'est de Northind ;
			// v1.0.127 : Altenberg passée sur la côte (N005_W013), Orhendal (N005_W011) à deux cases.
			const int reach = (faction == "elfe" || faction == "lumiere") ? 2 : 1;
			const bool near = start && found && start->kind == "hameau"
				&& std::abs(start->n - refN) <= reach && std::abs(start->e - refE) <= reach && (start->n != refN || start->e != refE);
			if (!near) std::fprintf(stderr, "  depart '%s' pas dans un hameau voisin de %s\n", faction.c_str(), cityId.c_str());
			hamletsNear = hamletsNear && near;
		}
		Check(hamletsNear, "master : departs = hameaux dedies voisins de leur ville (v1.0.61 ; Syllaërin a 2 cases, v1.0.72 ; Orhendal a 2 cases d'Altenberg, v1.0.127)");
		bool oldStartsCleared = true;
		for (const auto& c : m.cities)
			if (c.id == "hameau_marn" || c.id == "ville_whispers_hill" || c.id == "leviathan_jungle" || c.id == "ville_ghrunke_dash")
				oldStartsCleared = oldStartsCleared && c.startFor.empty();
		Check(oldStartsCleared, "master : anciens departs par race redevenus des villes normales");
		bool noTsaroth = true;
		for (const auto& c : m.cities) noTsaroth = noTsaroth && c.id != "ville_tsaroth";
		for (const auto& i : m.interactables) noTsaroth = noTsaroth && i.cityId != "ville_tsaroth";
		Check(noTsaroth, "master : camp de Tsaroth retire du continent (ville et PNJ)");
		Check(m.cellMap == engine::world::cells::CellMap::Royaumes, "master : carte des Royaumes");
		Check(m.scale.cellSizeM == 10000.0 && m.scale.heightmapRes == 2049, "master : cellules de 10 km, heightmap 2049");
		Check(m.generatedCells.size() >= 5, "master : au moins les 5 cellules de depart");
		// Les 5 Portes des enfers : cellule générée, lien vers un portail des Enfers.
		size_t linkedGates = 0;
		for (const auto& p : m.pois)
			if (p.kind == "portail" && p.link.rfind("enfers:", 0) == 0
				&& std::find(m.generatedCells.begin(), m.generatedCells.end(), p.cell) != m.generatedCells.end())
				++linkedGates;
		Check(linkedGates == 5, "master : 5 portes des enfers reliees, dans des cellules generees");
		// v1.0.52 : la grille couvre toute la carte du lore (marge de 2 colonnes de
		// mer de chaque cote) et chaque ville du master est dans le lore, hors de l'eau.
		namespace wc = engine::world::cells;
		Check(m.scale.northN == wc::kMaxN && m.scale.northN - static_cast<int>(m.gridRows.size()) + 1 == wc::kMinN,
			"master : rangees N(kMaxN)..S(kMinN) du lore");
		Check(m.scale.westE == wc::kMinE - 2 && m.scale.westE + m.scale.gridCols - 1 == wc::kMaxE + 2,
			"master : colonnes du lore + 2 colonnes de marge de chaque cote");
		bool citiesOk = true;
		for (const auto& c : m.cities)
		{
			const int r = m.scale.northN - c.n, col = c.e - m.scale.westE;
			if (!wc::IsInLoreGrid({ c.n, c.e }) || r < 0 || col < 0 || r >= static_cast<int>(m.gridRows.size()) || col >= m.scale.gridCols)
			{ citiesOk = false; std::fprintf(stderr, "  ville hors carte : %s\n", c.id.c_str()); continue; }
			const char code = m.gridRows[static_cast<size_t>(r)][static_cast<size_t>(col)];
			if (code == ' ' || code == '-') { citiesOk = false; std::fprintf(stderr, "  ville en mer : %s\n", c.id.c_str()); }
		}
		Check(citiesOk, "master : villes dans la carte du lore et hors de la mer");
		Check(m.cities.size() >= 80, "master : villes du lore integrees (v1.0.52)");
	}

	/// Seconde carte : master des Enfers (carré 3×3 de 9 cellules depuis la v1.0.71 :
	/// croix volcanique et 4 coins montagneux ; départ des démons, portails appariés
	/// aux 5 Portes des enfers du continent, tous sur la croix).
	void TestMasterEnfers()
	{
		namespace wc = engine::world::cells;
		tools::world_gen::WorldMaster m, royaumes;
		std::string err;
		const bool ok = tools::world_gen::LoadWorldMaster(LCDLLN_CONTENT_DIR, "enfers", m, err);
		if (!ok) std::fprintf(stderr, "  %s\n", err.c_str());
		Check(ok, "master enfers : chargement et validation");
		if (!ok) return;
		Check(m.cellMap == wc::CellMap::Enfers && !m.connectStartCities, "master enfers : carte des Enfers, sans corridor");
		const std::set<std::string> cross{ "N000_E000", "N001_E000", "N000_E001", "S001_E000", "N000_W001" };
		const std::set<std::string> corners{ "N001_W001", "N001_E001", "S001_W001", "S001_E001" };
		const std::set<std::string> generated(m.generatedCells.begin(), m.generatedCells.end());
		std::set<std::string> square(cross);
		square.insert(corners.begin(), corners.end());
		Check(generated == square && m.generatedCells.size() == 9u, "master enfers : 9 cellules (carre 3x3)");
		// Croix volcanique, coins en chaîne de montagnes (v1.0.71), le tout dans la grille.
		bool inGrid = true, biomes = true;
		for (const std::string& id : m.generatedCells)
		{
			int n = 0, e = 0;
			inGrid = inGrid && tools::world_gen::ParseCellId(id, n, e) && wc::IsInLoreGrid({ n, e }, wc::CellMap::Enfers);
			biomes = biomes && tools::world_gen::LoreCode(m, n, e) == (cross.count(id) ? 'V' : 'M');
		}
		Check(inGrid && biomes, "master enfers : cellules dans la grille, croix volcanique et coins montagneux");
		const tools::world_gen::CityDef* citadel = nullptr;
		for (const auto& c : m.cities)
			if (std::find(c.startFor.begin(), c.startFor.end(), "legion") != c.startFor.end()) citadel = &c;
		Check(citadel && citadel->cell == "N000_E000" && citadel->kind == "camp" && citadel->race == "demons",
			"master enfers : depart de la Legion infernale (demons) a la Citadelle (centre)");
		bool heralds = false, succube = false;
		for (const auto& i : m.interactables)
		{
			heralds = heralds || (i.dialogueId == "demon_heraut" && citadel && i.cityId == citadel->id);
			succube = succube || (i.dialogueId == "demon_ysviel" && citadel && i.cityId == citadel->id);
		}
		Check(heralds && succube, "master enfers : Maltheus et Ysviel a la Citadelle");
		// Appariement 1-1 avec les Portes du continent.
		Check(tools::world_gen::LoadWorldMaster(LCDLLN_CONTENT_DIR, "royaumes", royaumes, err), "master royaumes recharge");
		size_t paired = 0, portals = 0;
		for (const auto& p : m.pois)
		{
			if (p.kind != "portail") continue;
			++portals;
			for (const auto& q : royaumes.pois)
				if ("royaumes:" + q.id == p.link && q.link == "enfers:" + p.id && cross.count(p.cell)) ++paired;
		}
		Check(portals == 5 && paired == 5, "master enfers : 5 portails apparies aux portes du continent");
		// v1.0.71 : la Citadelle reste la seule ville (pas de hameau) ; des POI dans les 4 coins.
		size_t cornersWithPoi = 0;
		for (const std::string& c : corners)
			if (std::any_of(m.pois.begin(), m.pois.end(), [&](const auto& p) { return p.cell == c && p.kind != "portail"; }))
				++cornersWithPoi;
		Check(m.cities.size() == 1u && cornersWithPoi == 4u, "master enfers : une seule ville, un POI dans chaque coin");
	}

	/// v1.0.83 — palette infernale (T15-22) des 9 cellules générées dans \p out :
	/// splat sans canal herbe (R) ; canal A (neige) = lave depuis v1.0.123, présent dans
	/// la mer de lave (N000_W001) et repris (blocs moyennés) par `lava_mask.lvmk` ; zone.json avec
	/// `lava_layer` ; masque d'herbe et densité forestière
	/// nuls, décor sans broussaille, fleur, herbe ni arbre vivant ; carte du monde
	/// avec de la lave jaune-orange (mer de lave de N000_W001) et sans vert.
	void TestPaletteEnfersV1083(const std::filesystem::path& out)
	{
		bool noGrassSnow = true, noGrassMask = true, noForest = true, noGreenProps = true, rockAndDirt = true;
		bool lavaMaskOk = true, lavaLayer = true;
		uint64_t lavaMer = 0;
		for (const char* c : { "n000_e000", "n001_e000", "n000_e001", "s001_e000", "n000_w001",
			"n001_w001", "n001_e001", "s001_w001", "s001_e001" })
		{
			const std::string cell = std::string("enfers_") + c;
			const std::vector<uint8_t> splat = ReadBytes(out / "zones" / cell / "terrain_splat.slap");
			uint64_t dirt = 0, rock = 0;
			noGrassSnow = noGrassSnow && splat.size() > 12;
			uint64_t lava = 0;
			for (size_t k = 12; k + 3 < splat.size(); k += 4)
			{
				if (splat[k] != 0) { noGrassSnow = false; break; }
				dirt += splat[k + 1]; rock += splat[k + 2]; lava += splat[k + 3];
			}
			rockAndDirt = rockAndDirt && dirt > 0 && rock > 0;
			if (std::string(c) == "n000_w001") lavaMer = lava;
			// v1.0.123 — masque de lave du serveur : présent ssi la cellule a de la lave,
			// mêmes valeurs que le canal A du splat.
			const std::vector<uint8_t> lm = ReadBytes(out / "zones" / cell / "lava_mask.lvmk");
			if (lava == 0) lavaMaskOk = lavaMaskOk && lm.empty();
			else
			{
				// Blocs de F×F texels du splat (moyenne arrondie), 512² au plus.
				engine::world::LavaMask mask; std::string e2;
				uint32_t T = 0;
				std::memcpy(&T, splat.data() + 4, 4);
				const uint32_t F = std::max(1u, T / 512u);
				bool same = engine::world::LoadLavaMask(lm, mask, e2) && mask.size == T / F && mask.size <= 512u;
				for (uint32_t bj = 0; same && bj < mask.size; ++bj)
					for (uint32_t bi = 0; same && bi < mask.size; ++bi)
					{
						double s = 0.0;
						for (uint32_t dj = 0; dj < F; ++dj)
							for (uint32_t di = 0; di < F; ++di)
								s += splat[12 + ((static_cast<size_t>(bj * F + dj)) * T + bi * F + di) * 4 + 3];
						same = mask.lava[static_cast<size_t>(bj) * mask.size + bi] == static_cast<uint8_t>(std::lround(s / (F * F)));
					}
				lavaMaskOk = lavaMaskOk && same;
			}
			lavaLayer = lavaLayer && ReadText(out / "zones" / cell / "zone.json").find("\"lava_layer\": true") != std::string::npos;
			const std::vector<uint8_t> grass = ReadBytes(out / "zones" / cell / "terrain_grass.grms");
			noGrassMask = noGrassMask && grass.size() > 12
				&& std::all_of(grass.begin() + 12, grass.end(), [](uint8_t v) { return v == 0; });
			engine::world::instances::ForestMask fm; std::string e;
			noForest = noForest && engine::world::instances::LoadForestMask(ReadBytes(out / "zones" / cell / "terrain_forest.frms"), fm, e)
				&& std::all_of(fm.density.begin(), fm.density.end(), [](uint8_t v) { return v == 0; });
			engine::world::instances::ScatterFile sf;
			const bool okS = engine::world::instances::LoadScatterBin(ReadBytes(out / "instances" / ("zone_" + cell) / "scatter.bin"), sf, e);
			noGreenProps = noGreenProps && okS;
			for (const std::string& m : sf.meshPaths)
				for (const char* green : { "Bush_", "Fern_", "Flower_", "Grass_", "Clover_", "Mushroom_", "Plant_1", "Pine_", "CommonTree_", "TwistedTree_",
					"props/Tree_", "props/Crop_", "props/Reed_", "props/WaterLily_" })
					if (m.find(green) != std::string::npos) noGreenProps = false;
		}
		Check(noGrassSnow && rockAndDirt, "palette v1.0.83 : splat des Enfers sans herbe (terre et roche)");
		Check(lavaMer > 255u * 5000u && lavaMaskOk && lavaLayer,
			"lave v1.0.123 : canal A = lave (mer de lave), lava_mask.lvmk = blocs moyennes, zone.json lava_layer");
		Check(noGrassMask && noForest, "palette v1.0.83 : Enfers sans masque d'herbe ni foret");
		// SND.2b — sols des Enfers : terre, terre battue ou pierre (lave = croûte), jamais
		// d'herbe, de neige, de sable, de boue ni de marbre.
		{
			namespace ew = engine::world;
			bool onlyInfernal = true; size_t rockC = 0, dirtC = 0;
			for (const char* c : { "n000_e000", "n000_w001" })
			{
				ew::GroundMap gm; std::string ge;
				onlyInfernal = onlyInfernal && ew::LoadGroundMap(ReadBytes(out / "zones" / (std::string("enfers_") + c) / "terrain_ground.gndm"), gm, ge);
				for (uint8_t v : gm.classes)
				{
					const auto g = static_cast<ew::GroundClass>(v);
					rockC += g == ew::GroundClass::Rock ? 1 : 0;
					dirtC += g == ew::GroundClass::Dirt ? 1 : 0;
					if (g != ew::GroundClass::Rock && g != ew::GroundClass::Dirt && g != ew::GroundClass::PackedEarth) onlyInfernal = false;
				}
			}
			Check(onlyInfernal && rockC > 0 && dirtC > 0, "sols SND.2b : Enfers en terre, terre battue et pierre seulement");
		}
		Check(noGreenProps, "palette v1.0.83 : decor des Enfers sans broussaille, herbe ni arbre vivant");
		// Carte du monde : lave jaune-orange dans la mer de lave, aucun pixel vert dans le carré 3×3.
		{
			tools::zone_builder::JsonValue root; std::string e;
			const bool okJ = tools::zone_builder::ParseJsonDocument(ReadText(out / "world/enfers/places.json"), root, e);
			const auto* t = okJ ? tools::zone_builder::FindObjectMember(root, "terrain") : nullptr;
			const std::vector<uint8_t> png = ReadBytes(out / "world/enfers/world_map.png");
			int w = 0, h = 0, n = 0;
			unsigned char* px = png.empty() ? nullptr : stbi_load_from_memory(png.data(), static_cast<int>(png.size()), &w, &h, &n, 3);
			size_t lavaPx = 0, green = 0;
			bool merDeLave = false;
			if (px && t)
			{
				const double ox = tools::zone_builder::FindObjectMember(*t, "origin_x")->numberValue;
				const double oz = tools::zone_builder::FindObjectMember(*t, "origin_z")->numberValue;
				const double size = tools::zone_builder::FindObjectMember(*t, "size_m")->numberValue;
				// Pixel RGB de la carte du monde sous le point global (x, z) (indices bornés à l'image).
				auto at = [&](double x, double z) {
					const int i = std::clamp(static_cast<int>((x - ox) / size * w), 0, w - 1);
					const int j = std::clamp(static_cast<int>((z - oz) / size * h), 0, h - 1);
					return px + (static_cast<size_t>(j) * w + i) * 3;
				};
				for (double z = -14950.0; z < 15000.0; z += 100.0)
					for (double x = -14950.0; x < 15000.0; x += 100.0)
					{
						const unsigned char* c = at(x, z);
						if (c[0] > 200 && c[1] > 70 && c[2] < 90) ++lavaPx;
						if (c[1] > c[0]) ++green;
					}
				// Mer de lave : N000_W001, décalage (−2 750, −1 250) depuis le centre de la case.
				const unsigned char* c = at(-12750.0, -1250.0);
				merDeLave = c[0] > 200 && c[1] > 70 && c[2] < 90;
			}
			if (px) stbi_image_free(px);
			Check(merDeLave && lavaPx > 300, "palette v1.0.83 : carte des Enfers avec mer et fleuves de lave jaune-orange");
			Check(px && green == 0, "palette v1.0.83 : carte des Enfers sans vert (ni herbe ni foret)");
		}
	}

	/// Seconde carte : génération complète des Enfers (9 cellules) → dossiers et
	/// identifiants propres à la carte, sorties globales sous world/enfers/.
	void TestGenerationEnfers()
	{
		namespace fs = std::filesystem;
		namespace wc = engine::world::cells;
		const fs::path tmp = fs::temp_directory_path() / "lcdlln_world_gen_tests_enfers";
		std::error_code ec;
		fs::remove_all(tmp, ec);
		tools::world_gen::GenOptions o;
		o.contentRoot = LCDLLN_CONTENT_DIR;
		o.worldId = "enfers";
		o.outputRoot = tmp.string();
		tools::world_gen::GenReport r;
		std::string err;
		const bool ok = tools::world_gen::RunWorldGen(o, r, err);
		if (!ok) std::fprintf(stderr, "  %s\n", err.c_str());
		Check(ok && r.cells == 9, "enfers : generation des 9 cellules");
		if (!ok) return;
		Check(fs::exists(tmp / "zones/enfers_n000_e000/terrain_height.r16h") && !fs::exists(tmp / "zones/cell_n000_e000"),
			"enfers : dossiers zones/enfers_* (pas de cell_*)");
		// Spawners : zoneId de la cellule DANS la plage des Enfers ; gardes de la Légion.
		{
			tools::zone_builder::JsonValue root; std::string e;
			const bool okJ = tools::zone_builder::ParseJsonDocument(ReadText(tmp / "zones/enfers_n000_e000/spawners.json"), root, e);
			const auto* zid = okJ ? tools::zone_builder::FindObjectMember(root, "zoneId") : nullptr;
			Check(zid && static_cast<uint32_t>(zid->numberValue) == wc::CellZoneId({ 0, 0 }, wc::CellMap::Enfers)
				&& wc::MapIdOfZone(static_cast<uint32_t>(zid->numberValue)) == wc::kEnfersMapId,
				"enfers : spawners avec l'identifiant de zone des Enfers");
			const std::string text = ReadText(tmp / "zones/enfers_n000_e000/spawners.json");
			Check(text.find("\"archetypeId\": 241") != std::string::npos, "enfers : legionnaires a la Citadelle");
		}
		// v1.0.71 : faune de la tranche débutant (1 à 10) dans les 9 cellules, aucun
		// élémentaire de braise (164, niveau 12) ; diablotins et chiens des cendres présents.
		{
			bool noEmber = true, hasImp = false;
			for (const char* c : { "n000_e000", "n001_e000", "n000_e001", "s001_e000", "n000_w001",
				"n001_w001", "n001_e001", "s001_w001", "s001_e001" })
			{
				const std::string text = ReadText(tmp / ("zones/enfers_" + std::string(c) + "/spawners.json"));
				noEmber = noEmber && text.find("\"archetypeId\": 164,") == std::string::npos;
				hasImp = hasImp || text.find("\"archetypeId\": 150,") != std::string::npos
					|| text.find("\"archetypeId\": 151,") != std::string::npos;
			}
			Check(noEmber && hasImp, "enfers : faune de niveau 1 a 10 (pas d'elementaire de braise)");
		}
		// Cimetière neutre (toutes factions) à la Citadelle.
		{
			const std::string text = ReadText(tmp / "zones/enfers_n000_e000/respawn_points.txt");
			const std::string line = std::to_string(wc::CellZoneId({ 0, 0 }, wc::CellMap::Enfers)) + " graveyard ";
			const size_t at = text.find(line);
			const size_t eol = at == std::string::npos ? std::string::npos : text.find('\n', at);
			// v1.0.114 : faction '-' puis identifiant stable gy=<id> en fin de ligne.
			const std::string row = at == std::string::npos || eol == std::string::npos ? std::string() : text.substr(at, eol - at);
			Check(row.find(" - gy=") != std::string::npos,
				"enfers : cimetiere neutre a la Citadelle");
		}
		// Sorties globales de la carte.
		{
			const std::string starts = ReadText(tmp / "world/enfers/start_locations.json");
			Check(starts.find("\"world\": \"enfers\"") != std::string::npos && starts.find("\"demons\": {") != std::string::npos
				&& starts.find("\"start_factions\": \"legion\"") != std::string::npos && starts.find("\"legion\": {") != std::string::npos
				&& starts.find("\"race\": \"demons\"") != std::string::npos
				&& starts.find("enfers_n000_e000") != std::string::npos && starts.find("\"humains\": {") == std::string::npos,
				"enfers : start_locations.json (depart de la faction legion et repli demons, carte enfers)");
			tools::zone_builder::JsonValue root; std::string e;
			const bool okJ = tools::zone_builder::ParseJsonDocument(ReadText(tmp / "world/enfers/portals.json"), root, e);
			const auto* list = okJ ? tools::zone_builder::FindObjectMember(root, "portals") : nullptr;
			bool linked = list && list->type == tools::zone_builder::JsonType::Array && list->arrayValue.size() == 5u;
			for (size_t k = 0; linked && k < list->arrayValue.size(); ++k)
			{
				const auto* link = tools::zone_builder::FindObjectMember(list->arrayValue[k], "link");
				const auto* y = tools::zone_builder::FindObjectMember(list->arrayValue[k], "y");
				linked = link && link->stringValue.rfind("royaumes:poi_porte_", 0) == 0 && y && y->numberValue > 40.0;
			}
			Check(linked && r.portals == 5, "enfers : portals.json (5 portails relies, altitude du sol)");
			Check(fs::exists(tmp / "world/enfers/places.json") && fs::exists(tmp / "world/enfers/world_map.png"),
				"enfers : places.json et carte du monde");
			// Coins montagneux (v1.0.71) : générés, mines tenues par la Légion (pas de nains aux Enfers).
			const std::string places = ReadText(tmp / "world/enfers/places.json");
			Check(fs::exists(tmp / "zones/enfers_s001_e001/terrain_height.r16h")
				&& places.find("enfers_n001_w001_mine_") != std::string::npos
				&& places.find("\"race\": \"nains\"") == std::string::npos,
				"enfers : coins generes, mines de la Legion (aucun lieu nain)");
		}
		TestPaletteEnfersV1083(tmp);
		fs::remove_all(tmp, ec);
	}

	std::vector<uint16_t> ReadHeights(const std::filesystem::path& p, uint32_t& n)
	{
		const std::vector<uint8_t> b = ReadBytes(p);
		n = 0;
		if (b.size() < 12) return {};
		std::memcpy(&n, b.data() + 4, 4);
		std::vector<uint16_t> h(static_cast<size_t>(n) * n);
		if (b.size() < 12 + h.size() * 2) return {};
		std::memcpy(h.data(), b.data() + 12, h.size() * 2);
		return h;
	}

	// Liaison des villes de départ : A —(route 1)— B —(route 2)— C, et une route
	// D—E isolée. Départs : A, C, E. A et C sont reliés par les routes 1 et 2 (les
	// cellules qu'elles traversent sont ajoutées) ; E est signalée isolée.
	void TestStartCorridors()
	{
		using namespace tools::world_gen;
		GlobalWorld g;
		g.master.corridorMarginM = 0.0;
		g.master.connectStartCities = true; // v1.0.128 : AddStartCorridors ne fait rien sans ce drapeau
		auto city = [&](const char* id, bool start) {
			CityDef c; c.id = id; if (start) c.startFor = { std::string("faction_") + id }; g.cities.push_back(c);
		};
		city("A", true); city("B", false); city("C", true); city("D", false); city("E", true);
		auto road = [&](const char* a, const char* b, std::vector<Vec2> pts) {
			Road r; r.fromId = a; r.toId = b; r.points = std::move(pts); g.roads.push_back(r);
		};
		// Cellule (0,0) = [−5000, 5000[ ; (0,1) à l'est ; (0,2) encore à l'est.
		road("A", "B", { { 0.0, 0.0 }, { 6000.0, 0.0 } });      // (0,0) → (0,1)
		road("B", "C", { { 6000.0, 0.0 }, { 16000.0, 0.0 } });  // (0,1) → (0,2)
		road("D", "E", { { 0.0, 50000.0 }, { 100.0, 50000.0 } });
		Road local; local.path = true; local.fromId = "A"; local.toId = "E";
		local.points = { { 0.0, 0.0 }, { 0.0, 50000.0 } };
		g.roads.push_back(local); // chemin local : ignoré
		std::vector<std::string> ids = { "N000_E000" };
		AddStartCorridors(g, ids);
		std::set<std::string> s(ids.begin(), ids.end());
		Check(s.count("N000_E001") && s.count("N000_E002"), "liaison : cellules des routes A-B-C ajoutees");
		Check(!s.count("S005_E000"), "liaison : chemin local ignore, ville isolee non reliee");
		Check(ids.front() == "N000_E000" && s.size() == ids.size(), "liaison : ordre du master conserve, sans doublon");
		bool warned = false;
		for (const std::string& w : g.report.warnings) warned = warned || w.find("isolee") != std::string::npos;
		Check(warned, "liaison : ville de depart isolee signalee");
	}

	// Génération de quelques cellules dans un dossier temporaire et invariants des sorties (déterminisme, raccords, fichiers).
	void TestGenerationAndInvariants()
	{
		namespace fs = std::filesystem;
		const fs::path tmp = fs::temp_directory_path() / "lcdlln_world_gen_tests";
		std::error_code ec;
		fs::remove_all(tmp, ec);
		tools::world_gen::GenReport r1, r2, r3;
		std::string err;
		tools::world_gen::GenOptions o;
		o.contentRoot = LCDLLN_CONTENT_DIR;
		o.worldId = "royaumes";
		o.cells = { "N003_W009" };
		o.outputRoot = (tmp / "a").string();
		const bool ok1 = tools::world_gen::RunWorldGen(o, r1, err);
		if (!ok1) std::fprintf(stderr, "  %s\n", err.c_str());
		Check(ok1, "generation cellule N003_W009 (passe 1)");
		o.outputRoot = (tmp / "b").string();
		const bool ok2 = tools::world_gen::RunWorldGen(o, r2, err);
		Check(ok2, "generation cellule N003_W009 (passe 2)");
		if (!ok1 || !ok2) return;

		bool identical = r1.writtenFiles == r2.writtenFiles;
		for (const std::string& f : r1.writtenFiles)
			if (ReadBytes(tmp / "a" / f) != ReadBytes(tmp / "b" / f))
			{
				std::fprintf(stderr, "  difference : %s\n", f.c_str());
				identical = false;
			}
		Check(identical, "determinisme : sorties identiques octet pour octet");
		// v1.0.83 : la palette infernale ne touche pas les Royaumes (herbe, masque
		// d'herbe et neige possibles, pas de lave).
		{
			tools::world_gen::WorldMaster rm; std::string e;
			const bool okM = tools::world_gen::LoadWorldMaster(LCDLLN_CONTENT_DIR, "royaumes", rm, e);
			bool noLava = okM && !tools::world_gen::IsInfernalMap(rm);
			for (double z = -35000.0; noLava && z < -25000.0; z += 250.0)
				for (double x = -95000.0; x < -85000.0; x += 250.0)
					if (tools::world_gen::InfernalLavaAt(rm, x, z) != 0.0) { noLava = false; break; }
			const std::vector<uint8_t> splat = ReadBytes(tmp / "a" / "zones/cell_n003_w009/terrain_splat.slap");
			const std::vector<uint8_t> grass = ReadBytes(tmp / "a" / "zones/cell_n003_w009/terrain_grass.grms");
			uint64_t g = 0, gm = 0;
			for (size_t k = 12; k + 3 < splat.size(); k += 4) g += splat[k];
			for (size_t k = 12; k < grass.size(); ++k) gm += grass[k];
			Check(noLava && g > 0 && gm > 0, "palette v1.0.83 : Royaumes inchanges (herbe et masque d'herbe, sans lave)");
		}

		const fs::path out = tmp / "a";
		const std::string cell = "cell_n003_w009";
		const double x0 = -95000.0, z0 = -35000.0; // coin min de N003_W009
		// Heightmap : 2049² HAMP.
		uint32_t n = 0;
		const std::vector<uint16_t> hA = ReadHeights(out / "zones" / cell / "terrain_height.r16h", n);
		Check(n == 2049 && hA.size() == 2049u * 2049u, "heightmap 2049x2049 HAMP");
		// Décor : v2, table de chunks 20x20 cohérente, instances dans la cellule.
		{
			engine::world::instances::ScatterFile sf; std::string e;
			const bool ok = engine::world::instances::LoadScatterBin(ReadBytes(out / "instances" / ("zone_" + cell) / "scatter.bin"), sf, e);
			Check(ok, "scatter.bin genere : relecture OK");
			Check(sf.chunks.cols == 20 && sf.chunks.rows == 20, "scatter.bin : table de chunks 20x20 (500 m)");
			bool inside = !sf.instances.empty();
			for (const auto& in : sf.instances)
				if (in.x < x0 || in.x >= x0 + 10000.0 || in.z < z0 || in.z >= z0 + 10000.0) { inside = false; break; }
			Check(inside, "scatter.bin : toutes les instances dans la cellule");
			uint64_t covered = 0;
			for (const auto& r : sf.chunks.ranges) covered += r.count;
			Check(covered == sf.instances.size(), "scatter.bin : les chunks couvrent toutes les instances");
		}
		// Bâtiments : références résolues dans la bibliothèque.
		{
			std::vector<engine::world::instances::BuildingPlacement> pls; std::string e;
			Check(engine::world::instances::LoadBuildingsBin(ReadBytes(out / "instances" / ("zone_" + cell) / "buildings.bin"), pls, e),
				"buildings.bin genere : relecture OK");
			Check(pls.size() > 60, "buildings.bin : hameau + lieux proceduraux batis");
			const std::string maison = ReadText(out / "buildings/templates/maison.json");
			bool allResolved = true;
			for (const auto& p : pls)
			{
				if (p.templateType == "maison" && maison.find("\"id\": \"" + p.variantId + "\"") == std::string::npos) allResolved = false;
				if (p.templateType != "maison" && p.templateType != "tavern" && p.templateType != "house") allResolved = false;
			}
			Check(allResolved, "buildings.bin : types/variantes connus");
		}
		// v1.0.61 : le hameau de Marn n'est plus un départ (départs par faction) : pas
		// de spawn par défaut dans sa cellule ; --cells ne réécrit pas les sorties globales.
		{
			Check(!fs::exists(out / "world/royaumes/start_locations.json"), "--cells : sorties globales non reecrites");
			tools::zone_builder::JsonValue root; std::string e;
			const bool ok = tools::zone_builder::ParseJsonDocument(ReadText(out / "zones" / cell / "zone.json"), root, e);
			Check(ok, "zone.json : JSON valide");
			const auto* world = ok ? tools::zone_builder::FindObjectMember(root, "world") : nullptr;
			Check(world && world->type == tools::zone_builder::JsonType::Object && tools::zone_builder::FindObjectMember(*world, "dof") != nullptr,
				"zone.json : reglages world.* importes (dof, brouillard...)");
			Check(world && tools::zone_builder::FindObjectMember(*world, "default_spawn") == nullptr,
				"hameau de Marn : plus un depart (pas de default_spawn)");
			// SND.4 — grille des biomes pour les ambiances sonores.
			const auto* audio = ok ? tools::zone_builder::FindObjectMember(root, "audio") : nullptr;
			const auto* grid = audio ? tools::zone_builder::FindObjectMember(*audio, "biome_grid") : nullptr;
			Check(grid && grid->type == tools::zone_builder::JsonType::String
				&& grid->stringValue.size() == static_cast<size_t>(tools::world_gen::kBiomeGridSize * tools::world_gen::kBiomeGridSize),
				"zone.json : grille des biomes (ambiances sonores)");
		}
		// Spawners : zoneId de la cellule, ids uniques, positions dans la cellule, routines valides.
		{
			tools::zone_builder::JsonValue root; std::string e;
			const bool ok = tools::zone_builder::ParseJsonDocument(ReadText(out / "zones" / cell / "spawners.json"), root, e);
			Check(ok, "spawners.json : JSON valide");
			const auto* zid = ok ? tools::zone_builder::FindObjectMember(root, "zoneId") : nullptr;
			Check(zid && static_cast<uint32_t>(zid->numberValue) == engine::world::cells::CellZoneId({ 3, -9 }), "spawners : zoneId = identifiant de la cellule");
			const auto* sp = ok ? tools::zone_builder::FindObjectMember(root, "spawners") : nullptr;
			std::set<std::string> ids;
			bool routinesOk = sp != nullptr, inside = sp != nullptr;
			size_t withRoutine = 0;
			size_t withAgenda = 0;
			bool agendasOk = true;
			if (sp)
				for (const auto& s : sp->arrayValue)
				{
					ids.insert(tools::zone_builder::FindObjectMember(s, "id")->stringValue);
					const auto& pos = tools::zone_builder::FindObjectMember(s, "position")->arrayValue;
					if (pos[0].numberValue < x0 || pos[0].numberValue >= x0 + 10000.0 || pos[2].numberValue < z0 || pos[2].numberValue >= z0 + 10000.0) inside = false;
					// ETAPE4.4 — agenda : métier connu du shard et domicile présent.
					if (const auto* ag = tools::zone_builder::FindObjectMember(s, "agenda"))
					{
						++withAgenda;
						const auto* prof = tools::zone_builder::FindObjectMember(*ag, "profession");
						const auto* places = tools::zone_builder::FindObjectMember(*ag, "places");
						const auto* home = places ? tools::zone_builder::FindObjectMember(*places, "home") : nullptr;
						const std::string p = prof ? prof->stringValue : std::string();
						if (!home || home->arrayValue.empty()
							|| (p != "fermier" && p != "artisan" && p != "marchand" && p != "aubergiste" && p != "pretre" && p != "flaneur"))
							agendasOk = false;
					}
					const auto* rt = tools::zone_builder::FindObjectMember(s, "routine");
					if (!rt) continue;
					++withRoutine;
					const std::string kind = tools::zone_builder::FindObjectMember(*rt, "kind")->stringValue;
					const auto* path = tools::zone_builder::FindObjectMember(*rt, "path");
					if ((kind == "tour" || kind == "patrol") && (!path || path->arrayValue.size() < 2)) routinesOk = false;
				}
			Check(sp && ids.size() == sp->arrayValue.size(), "spawners : ids uniques");
			Check(inside, "spawners : positions globales dans la cellule");
			Check(routinesOk, "spawners : routines tour/patrol avec chemin >= 2 points");
			Check(withRoutine > 20, "spawners : PNJ d'ambiance presents");
			Check(withAgenda > 5 && agendasOk, "spawners : agendas de metier (metier connu, domicile)");
			// Playtest 17/12/2026 — obstacles du décor pour les PNJ du shard : [x, z, r], r dans ]0, 4].
			const auto* obs = ok ? tools::zone_builder::FindObjectMember(root, "obstacles") : nullptr;
			bool obsOk = obs != nullptr && obs->type == tools::zone_builder::JsonType::Array;
			if (obsOk)
				for (const auto& o : obs->arrayValue)
					if (o.type != tools::zone_builder::JsonType::Array || o.arrayValue.size() != 3u
						|| !(o.arrayValue[2].numberValue > 0.0) || o.arrayValue[2].numberValue > 4.0)
						obsOk = false;
			Check(obsOk && !obs->arrayValue.empty(), "spawners : obstacles du decor (tonneaux, etals) pres des PNJ");
		}

		// Raccord : la cellule voisine à l'ouest partage la colonne x = -95000.
		o.cells = { "N003_W010" };
		o.outputRoot = (tmp / "c").string();
		const bool ok3 = tools::world_gen::RunWorldGen(o, r3, err);
		if (!ok3) std::fprintf(stderr, "  %s\n", err.c_str());
		Check(ok3, "generation cellule voisine N003_W010");
		if (ok3)
		{
			uint32_t nB = 0;
			const std::vector<uint16_t> hB = ReadHeights(tmp / "c" / "zones/cell_n003_w010/terrain_height.r16h", nB);
			bool seam = nB == n && !hB.empty() && !hA.empty();
			int diff = 0;
			for (uint32_t j = 0; seam && j < n; ++j)
				if (hA[static_cast<size_t>(j) * n + 0] != hB[static_cast<size_t>(j) * n + (n - 1)]) ++diff;
			if (diff) std::fprintf(stderr, "  %d echantillons differents sur la frontiere\n", diff);
			Check(seam && diff == 0, "raccord : colonne frontiere identique entre cellules voisines");
		}
		// v1.0.61 : départ de faction (Légions Impériales, hameau de Haeldorf, N002_W010,
		// voisin de Lhynn) : spawn par défaut de la cellule dans la cellule, au sec.
		tools::world_gen::GenReport r4;
		o.cells = { "N002_W010" };
		o.outputRoot = (tmp / "d").string();
		const bool ok4 = tools::world_gen::RunWorldGen(o, r4, err);
		if (!ok4) std::fprintf(stderr, "  %s\n", err.c_str());
		Check(ok4, "generation cellule de depart N002_W010 (Haeldorf)");
		if (ok4)
		{
			const double sx0 = -105000.0, sz0 = -25000.0; // coin min de N002_W010
			tools::zone_builder::JsonValue root; std::string e;
			const bool okZ = tools::zone_builder::ParseJsonDocument(ReadText(tmp / "d" / "zones/cell_n002_w010/zone.json"), root, e);
			const auto* world = okZ ? tools::zone_builder::FindObjectMember(root, "world") : nullptr;
			const auto* sp = world ? tools::zone_builder::FindObjectMember(*world, "default_spawn") : nullptr;
			bool good = sp != nullptr;
			if (sp)
			{
				const double x = tools::zone_builder::FindObjectMember(*sp, "x")->numberValue;
				const double z = tools::zone_builder::FindObjectMember(*sp, "z")->numberValue;
				const double y = tools::zone_builder::FindObjectMember(*sp, "y")->numberValue;
				good = x >= sx0 && x < sx0 + 10000.0 && z >= sz0 && z < sz0 + 10000.0 && y > 41.0;
			}
			Check(good, "depart de faction (Haeldorf) : dans sa cellule et au sec");
		}
		fs::remove_all(tmp, ec);
	}

	/// État « reconstruction » (Kendrhir, N015_E012) : la ville mêle maisons
	/// habitées, ruines et chantiers (étais), et garde son auberge.
	void TestReconstruction()
	{
		namespace fs = std::filesystem;
		const fs::path tmp = fs::temp_directory_path() / "lcdlln_world_gen_tests_reconstruction";
		std::error_code ec;
		fs::remove_all(tmp, ec);
		tools::world_gen::GenReport r;
		std::string err;
		tools::world_gen::GenOptions o;
		o.contentRoot = LCDLLN_CONTENT_DIR;
		o.worldId = "royaumes";
		o.cells = { "N015_E012" };
		o.outputRoot = tmp.string();
		const bool ok = tools::world_gen::RunWorldGen(o, r, err);
		if (!ok) std::fprintf(stderr, "  %s\n", err.c_str());
		Check(ok, "reconstruction : generation cellule N015_E012 (Kendrhir)");
		if (!ok) return;

		const std::string cell = "cell_n015_e012";
		std::vector<engine::world::instances::BuildingPlacement> pls; std::string e;
		Check(engine::world::instances::LoadBuildingsBin(ReadBytes(tmp / "instances" / ("zone_" + cell) / "buildings.bin"), pls, e),
			"reconstruction : buildings.bin relu");
		const std::string suffix = "(Kendrhir)";
		int intactHouses = 0, ruins = 0, sites = 0, inns = 0;
		for (const auto& p : pls)
		{
			if (p.displayName.find(suffix) == std::string::npos) continue;
			const bool ruinVariant = p.variantId.rfind("ruine_", 0) == 0;
			if (p.templateType == "tavern") ++inns;
			else if (p.displayName.rfind("Chantier", 0) == 0 && ruinVariant) ++sites;
			else if (ruinVariant) ++ruins;
			else ++intactHouses;
		}
		Check(intactHouses > 0 && ruins > 0 && sites > 0, "reconstruction : maisons, ruines et chantiers melanges");
		Check(intactHouses > ruins && intactHouses > sites, "reconstruction : les maisons habitees restent majoritaires");
		Check(inns == 1, "reconstruction : auberge en service");

		engine::world::instances::ScatterFile sf;
		const bool okScatter = engine::world::instances::LoadScatterBin(ReadBytes(tmp / "instances" / ("zone_" + cell) / "scatter.bin"), sf, e);
		bool supports = false;
		for (const std::string& m : sf.meshPaths)
			if (m == "meshes/props/Prop_Support.gltf") supports = true;
		Check(okScatter && supports, "reconstruction : etais poses autour des chantiers");
		// v1.0.52 : champs cultives aussi autour des villes (Kendrhir est une ville).
		bool crops = false;
		for (const std::string& m : sf.meshPaths)
			if (m.rfind("meshes/props/Crop_", 0) == 0) crops = true; // parcelles de cultures (atelier décors)
		Check(okScatter && crops, "champs : cultures autour d'une ville");
		// Atelier décors : un panneau à pictogramme par service de Kendrhir (master,
		// clé services), à moins de 9 m d'un bâtiment de la ville (devant sa façade).
		{
			const char* expected[] = { "auberge", "forgeron", "marche", "temple", "banque" };
			int found = 0, nearOk = 0, signs = 0;
			for (const char* svc : expected)
				for (const std::string& m : sf.meshPaths)
					if (m == std::string("meshes/props/Sign_Service_") + svc + ".gltf") ++found;
			for (const auto& in : sf.instances)
			{
				if (sf.meshPaths[in.meshIndex].find("/Sign_Service_") == std::string::npos) continue;
				++signs;
				for (const auto& p : pls)
					if (p.displayName.find(suffix) != std::string::npos
						&& std::hypot(p.worldPosition.x - in.x, p.worldPosition.z - in.z) < 9.0) { ++nearOk; break; }
			}
			Check(okScatter && found == 5, "enseignes : panneaux des services de Kendrhir");
			Check(signs >= 10 && nearOk == signs, "enseignes : chaque panneau devant un batiment de la ville");
		}
		// Demande du propriétaire (22/11/2026) : tombes anciennes au cimetière (tas de
		// cailloux, croix de bois de qualité variable), autour du point de résurrection.
		{
			int cairns = 0, crosses = 0;
			for (const auto& in : sf.instances)
			{
				const std::string& m = sf.meshPaths[in.meshIndex];
				cairns += m.find("/Grave_Cairn_") != std::string::npos ? 1 : 0;
				crosses += m.find("/Cross_Wood_") != std::string::npos ? 1 : 0;
			}
			Check(cairns >= 10 && crosses >= 5, "cimetiere : tombes anciennes (cailloux et croix de bois)");
		}
		// FORET.1 — densité forestière écrite (Kendrhir est en forêt) et
		// cadrée sur la cellule ; plus aucun arbre de forêt dans scatter.bin.
		engine::world::instances::ForestMask fm;
		const bool okForest = engine::world::instances::LoadForestMask(
			ReadBytes(tmp / "zones" / cell / "terrain_forest.frms"), fm, e);
		int dense = 0;
		for (uint8_t v : fm.density) if (v >= 200) ++dense;
		Check(okForest && fm.width == engine::world::instances::kForestMaskResolution && fm.sizeM > 9000.0
			&& dense > 1000, "foret : carte de densite forestiere (pleine foret presente)");
		bool zoneKey = false;
		{
			std::ifstream z(tmp / "zones" / cell / "zone.json");
			std::stringstream ss; ss << z.rdbuf();
			zoneKey = ss.str().find("terrain_forest.frms") != std::string::npos;
		}
		Check(zoneKey, "foret : zone.json reference la densite forestiere");
		// SND.2b — nature du sol (sons de pas) : même grille que le splat, rues et routes
		// de Kendrhir en terre battue (sous de la terre au splat), herbe présente,
		// classes toutes connues ; zone.json et runtime_manifest la référencent.
		{
			namespace ew = engine::world;
			ew::GroundMap gm; std::string ge;
			const bool okGround = ew::LoadGroundMap(ReadBytes(tmp / "zones" / cell / "terrain_ground.gndm"), gm, ge);
			const std::vector<uint8_t> splat = ReadBytes(tmp / "zones" / cell / "terrain_splat.slap");
			uint32_t T = 0;
			if (splat.size() >= 12) std::memcpy(&T, splat.data() + 4, 4);
			size_t packed = 0, packedOnDirt = 0, grassC = 0, known = 0;
			if (okGround && gm.size == T && splat.size() == 12u + static_cast<size_t>(T) * T * 4u)
				for (size_t q = 0; q < gm.classes.size(); ++q)
				{
					const uint8_t v = gm.classes[q];
					known += (v > 0 && v < ew::kGroundClassCount) ? 1 : 0;
					grassC += v == static_cast<uint8_t>(ew::GroundClass::Grass) ? 1 : 0;
					if (v != static_cast<uint8_t>(ew::GroundClass::PackedEarth)) continue;
					++packed;
					const uint8_t* px = splat.data() + 12 + q * 4;
					packedOnDirt += (px[1] >= px[0] && px[1] >= px[2] && px[1] >= px[3]) ? 1 : 0;
				}
			Check(okGround && gm.size == T && known == gm.classes.size() && std::abs(gm.texelM * T - 10000.0) < 1.0,
				"sols SND.2b : terrain_ground.gndm sur la grille du splat, classes connues");
			Check(packed > 1000 && packedOnDirt * 100 >= packed * 95 && grassC > 1000,
				"sols SND.2b : rues et routes en terre battue (terre au splat), herbe presente");
			Check(ReadText(tmp / "zones" / cell / "zone.json").find("terrain_ground.gndm") != std::string::npos
				&& ReadText(tmp / "zones" / cell / "runtime_manifest.json").find("\"terrain_ground_map\"") != std::string::npos,
				"sols SND.2b : zone.json et runtime_manifest referencent la carte des sols");
		}
		// v1.0.142 — Kendrhir d'après le tome 1 (clé apparence du master) : rempart de
		// rondins de 20 m en reconstruction (pans d'origine, neufs, calcinés, brèches), tours,
		// une porte par route, contreforts dehors, donjon en chantier au nord, maisons de
		// planches majoritaires, restes du siège hors les murs et loin des portes.
		{
			tools::world_gen::Vec2 center{};
			int n = 0;
			for (const auto& p : pls)
				if (p.displayName.find(suffix) != std::string::npos) { center.x += p.worldPosition.x; center.z += p.worldPosition.z; ++n; }
			if (n > 0) center = center * (1.0 / n);
			auto count = [&](const char* mesh, double rMin, double rMax, double* rSum = nullptr) {
				int k = 0;
				for (const auto& in : sf.instances)
				{
					if (sf.meshPaths[in.meshIndex] != std::string("meshes/props/") + mesh + ".gltf") continue;
					const double r = std::hypot(in.x - center.x, in.z - center.z);
					if (r < rMin || r > rMax) continue;
					++k;
					if (rSum) *rSum += r;
				}
				return k;
			};
			double rWall = 0.0, rButt = 0.0;
			const int old = count("Rampart_Wood_1", 0, 200, &rWall), fresh = count("Rampart_Wood_New_1", 0, 200);
			const int burnt = count("Rampart_Wood_Burnt_1", 0, 200), breach = count("Rampart_Wood_Breach_1", 0, 200);
			const int butt = count("Rampart_Buttress_Wood_1", 0, 200, &rButt);
			Check(old > 20 && fresh > 5 && burnt > 5 && breach >= 3 && old + fresh + burnt + breach > 100,
				"Kendrhir v1.0.142 : rempart de rondins (pans d'origine, neufs, calcines, breches)");
			// Les clôtures des champs commencent à R + 9 m ; l'ancienne palissade était sur le cercle du rempart.
			Check(old > 0 && count("Prop_WoodenFence_Single", 0, rWall / old + 1.5) == 0, "Kendrhir v1.0.142 : plus de cloture basse en guise d'enceinte");
			Check(count("Tower_Rampart_Wood_1", 0, 200) >= 6 && count("Tower_Rampart_Wood_Ruined_1", 0, 200) >= 1,
				"Kendrhir v1.0.142 : tours de bois, dont des tours etetees");
			Check(count("Gate_Rampart_Wood_1", 0, 200) >= 2, "Kendrhir v1.0.142 : une porte par route qui arrive");
			Check(butt >= 4 && old > 0 && rButt / butt > rWall / old + 2.0, "Kendrhir v1.0.142 : contreforts poses cote exterieur");
			// Donjon : un seul, en chantier (ville en reconstruction), au nord du centre (-Z).
			int keeps = 0;
			bool north = false;
			for (const auto& in : sf.instances)
				if (sf.meshPaths[in.meshIndex].find("/Keep_Timber_Spire") != std::string::npos
					&& std::hypot(in.x - center.x, in.z - center.z) < 150.0)
				{
					++keeps;
					north = sf.meshPaths[in.meshIndex] == "meshes/props/Keep_Timber_Spire_Site_1.gltf" && in.z < center.z - 30.0;
				}
			Check(keeps == 1 && north, "Kendrhir v1.0.142 : donjon a fleche en chantier au nord de la ville");
			// Bâti de planches majoritaire parmi les maisons habitées.
			int plank = 0, houses = 0;
			for (const auto& p : pls)
			{
				if (p.displayName.find(suffix) == std::string::npos || p.templateType != "maison" || p.variantId.rfind("ruine_", 0) == 0) continue;
				++houses;
				plank += p.variantId.find("planches") != std::string::npos ? 1 : 0;
			}
			Check(houses > 0 && plank * 2 > houses, "Kendrhir v1.0.142 : maisons de planches majoritaires");
			int plankRuins = 0;
			for (const auto& p : pls)
				plankRuins += (p.displayName.find(suffix) != std::string::npos && p.variantId == "ruine_planches_6x8") ? 1 : 0;
			Check(plankRuins > 0, "Kendrhir v1.0.142 : ruines de planches (quartiers incendies)");
			// Restes du siège : hors les murs (au-delà du rempart et de ses contreforts).
			const int wreck = count("SiegeTower_Wreck_1", 125, 260), cats = count("Catapult_Burnt_1", 125, 260);
			Check(wreck == 1 && cats >= 1 && count("SiegeTower_Wreck_1", 0, 125) == 0 && count("Catapult_Burnt_1", 0, 125) == 0,
				"Kendrhir v1.0.142 : restes du siege hors les murs");
		}
		fs::remove_all(tmp, ec);
	}

	/// v1.0.142 — clé `apparence` du master : valeurs fermées (une faute dans le lore casse
	/// le chargement), seule Kendrhir en porte une (les autres villes restent sur les règles
	/// génériques, donc inchangées).
	void TestCityAppearance()
	{
		namespace fs = std::filesystem;
		tools::world_gen::WorldMaster m;
		std::string err;
		Check(tools::world_gen::LoadWorldMaster(LCDLLN_CONTENT_DIR, "royaumes", m, err), "apparence v1.0.142 : master royaumes charge");
		int withAppearance = 0;
		const tools::world_gen::CityDef* kendrhir = nullptr;
		for (const auto& c : m.cities)
		{
			const bool any = !c.apparence.enceinte.empty() || !c.apparence.donjon.empty() || !c.apparence.bati.empty() || c.apparence.vestigesSiege;
			withAppearance += any ? 1 : 0;
			if (c.id == "kendrhir_vale") kendrhir = &c;
		}
		Check(kendrhir && kendrhir->apparence.enceinte == "rempart_bois" && kendrhir->apparence.donjon == "tour_fleche"
			&& kendrhir->apparence.bati == "planches" && kendrhir->apparence.vestigesSiege,
			"apparence v1.0.142 : Kendrhir (rempart de bois, donjon, planches, vestiges)");
		// Playtest FEY-22 (25/12/2026) : ardoise bleue à Feyhin, et là seulement.
		bool feyhin = false;
		for (const auto& c : m.cities) feyhin = feyhin || (c.id == "ville_feyhin_lokcthat" && c.apparence.bati == "ardoise");
		Check(feyhin && withAppearance == 2, "FEY-22 : Feyhin en ardoise, Kendrhir en planches, aucune autre ville ne change");
		// Valeur inconnue : le chargement échoue avec un message explicite.
		const fs::path root = fs::temp_directory_path() / "lcdlln_world_gen_tests_apparence";
		std::error_code ec;
		fs::remove_all(root, ec);
		fs::create_directories(root / "world" / "royaumes", ec);
		std::string text = ReadText(fs::path(LCDLLN_CONTENT_DIR) / "world" / "royaumes" / "world_master.json");
		const std::string good = "\"enceinte\": \"rempart_bois\"";
		const size_t at = text.find(good);
		Check(at != std::string::npos, "apparence v1.0.142 : cle enceinte presente dans le master");
		if (at != std::string::npos)
		{
			text.replace(at, good.size(), "\"enceinte\": \"rempart_pierre\"");
			std::ofstream(root / "world" / "royaumes" / "world_master.json", std::ios::binary) << text;
			tools::world_gen::WorldMaster bad;
			std::string e;
			Check(!tools::world_gen::LoadWorldMaster(root.string(), "royaumes", bad, e) && e.find("apparence.enceinte") != std::string::npos,
				"apparence v1.0.142 : valeur inconnue refusee");
		}
		fs::remove_all(root, ec);
	}

	/// FIX.12 — tracés de la carte : routes globales, chemins locaux, rues
	/// (une arête par paire de noeuds) et bâtiments (emprise ou repli du rayon).
	void TestMapFeatures()
	{
		using namespace tools::world_gen;
		namespace mf = engine::world::mapfeatures;
		GlobalWorld g;
		Road major;
		major.major = true;
		major.widthM = 6.0;
		for (int i = 0; i <= 100; ++i) major.points.push_back({ static_cast<double>(i), 0.0 });
		g.roads.push_back(major);
		World w;
		Road clipped; // découpe d'une route globale : ne doit pas être réexportée
		clipped.points = { { 0.0, 0.0 }, { 50.0, 0.0 } };
		w.roads.push_back(clipped);
		Road path;
		path.path = true;
		path.points = { { 0.0, 10.0 }, { 30.0, 10.0 } };
		w.roads.push_back(path);
		SettlementLayout L;
		L.nodes = { { { 0.0, 0.0 }, { 1, 2 } }, { { 20.0, 0.0 }, { 0 } }, { { 0.0, 20.0 }, { 0 } } };
		w.layouts.push_back(L);
		BuildingPlacementDef house;
		house.position = { 5.0, 6.0 };
		house.yawDeg = 90.0;
		house.halfW = 2.0;
		house.halfD = 3.0;
		w.buildings.push_back(house);
		BuildingPlacementDef legacy; // historique : pas d'emprise, rayon 7
		legacy.footprintRadius = 7.0;
		w.buildings.push_back(legacy);
		// FIX.15 — une rivière, un lac du lore recopié dans la cellule (une seule
		// fois sur la carte) et un étang de cellule sans contour (cercle).
		River river;
		for (int i = 0; i <= 50; ++i) river.points.push_back({ static_cast<double>(i), 40.0 });
		river.widthM = { 4.0, 8.0, 12.0 };
		g.rivers.push_back(river);
		Lake lore;
		lore.name = "lac_du_lore";
		lore.center = { 100.0, 100.0 };
		lore.polygon = { { 90.0, 90.0 }, { 110.0, 90.0 }, { 110.0, 110.0 }, { 90.0, 110.0 } };
		g.lakes.push_back(lore);
		w.lakes.push_back(lore);
		Lake pond;
		pond.name = "etang";
		pond.center = { 200.0, 0.0 };
		pond.radiusM = 15.0;
		w.lakes.push_back(pond);
		const std::vector<World*> cells{ &w };
		const mf::MapFeatures f = BuildMapFeatures(g, cells);
		Check(f.roads.size() == 4u, "carte : 1 route + 1 chemin + 2 rues (decoupe ignoree, aretes uniques)");
		if (f.roads.size() == 4u)
		{
			Check(f.roads[0].kind == mf::MapRoadKind::Major && f.roads[0].PointCount() == 11u, "carte : route majeure allegee (pas 10 m)");
			Check(f.roads[1].kind == mf::MapRoadKind::Path, "carte : chemin local");
			Check(f.roads[2].kind == mf::MapRoadKind::Street && f.roads[3].kind == mf::MapRoadKind::Street, "carte : rues");
		}
		Check(f.buildings.size() == 2u, "carte : 2 batiments");
		if (f.buildings.size() == 2u)
		{
			Check(std::fabs(f.buildings[0].yawRad - 1.5707963f) < 1e-4f && f.buildings[0].halfD == 3.0f, "carte : emprise et cap du batiment");
			Check(std::fabs(f.buildings[1].halfW - 4.95f) < 0.01f, "carte : repli carre inscrit dans le rayon");
		}
		Check(f.waters.size() == 3u, "carte : 1 riviere + 2 lacs (lac du lore exporte une fois)");
		if (f.waters.size() == 3u)
		{
			Check(f.waters[0].kind == mf::MapWaterKind::River && f.waters[0].widthM == 8.0f, "carte : riviere, largeur mediane");
			Check(f.waters[1].kind == mf::MapWaterKind::Lake && f.waters[1].PointCount() == 4u, "carte : contour du lac du lore");
			Check(f.waters[2].kind == mf::MapWaterKind::Lake && f.waters[2].PointCount() == 24u, "carte : etang sans contour = cercle");
		}
	}
}

namespace
{
	/// v1.0.55 : fleuve de Sysigie (cours tracé à la main, île fluviale) et POI
	/// partageant une case (temple et Seuil de Lhynn) — couche macro seule.
	void TestRiverIslandAndSharedPois()
	{
		using namespace tools::world_gen;
		GlobalWorld g;
		std::string err;
		const bool ok = LoadWorldMaster(LCDLLN_CONTENT_DIR, "royaumes", g.master, err);
		if (!ok) std::fprintf(stderr, "  %s\n", err.c_str());
		Check(ok && !g.master.riverCourses.empty(), "fleuve : river_courses charge");
		if (!ok) return;
		BuildMacroTerrain(g);
		BuildMacroRivers(g);
		const CityDef* sys = g.FindCity("ville_sysigie");
		const River* mainArm = nullptr;
		const River* arm = nullptr;
		for (const River& r : g.rivers)
		{
			if (r.name == "fleuve_sysigie") mainArm = &r;
			if (r.name == "fleuve_sysigie_bras") arm = &r;
		}
		Check(sys && mainArm && arm, "fleuve : lit principal et second bras autour de Sysigie");
		if (!sys || !mainArm || !arm) return;
		// Angle balayé autour de la ville par chaque bras : ~+pi d'un côté, ~-pi de
		// l'autre ; leur différence ~2 pi = la ville est encerclée par l'eau.
		// v1.0.129 : le lit principal n'est mesuré qu'entre les deux confluents du bras
		// (ses points les plus proches des extrémités du bras) — en amont et en aval, le
		// cours tracé à la main peut tourner autour de la ville sans rien dire de l'île.
		auto nearest = [](const River& r, Vec2 q) {
			size_t best = 0;
			double bd = 1e18;
			for (size_t k = 0; k < r.points.size(); ++k)
				if (const double d = std::hypot(r.points[k].x - q.x, r.points[k].z - q.z); d < bd) { bd = d; best = k; }
			return best;
		};
		auto sweep = [&](const River& r, size_t from, size_t to) {
			double s = 0.0;
			for (size_t k = from + 1; k <= to && k < r.points.size(); ++k)
			{
				const double a0 = std::atan2(r.points[k - 1].z - sys->center.z, r.points[k - 1].x - sys->center.x);
				const double a1 = std::atan2(r.points[k].z - sys->center.z, r.points[k].x - sys->center.x);
				double d = a1 - a0;
				while (d > 3.141592653589793) d -= 6.283185307179586;
				while (d < -3.141592653589793) d += 6.283185307179586;
				s += d;
			}
			return s;
		};
		const size_t m0 = nearest(*mainArm, arm->points.front());
		const size_t m1 = nearest(*mainArm, arm->points.back());
		const double loop = std::fabs(sweep(*mainArm, std::min(m0, m1), std::max(m0, m1)) - sweep(*arm, 0, arm->points.size() - 1));
		Check(std::fabs(loop - 6.283185307179586) < 0.5, "fleuve : Sysigie sur une ile (deux bras qui l'encerclent)");
		double minD = 1e18;
		for (const River* r : { mainArm, arm })
			for (const Vec2& p : r->points) minD = std::min(minD, std::hypot(p.x - sys->center.x, p.z - sys->center.z));
		Check(minD > sys->radiusM + 6.0 + std::max(46.0, sys->radiusM * 0.6) + 40.0, "fleuve : bras hors du plateau urbain");
		Check(mainArm->waterY.back() < g.master.scale.seaLevelM + 0.5 && mainArm->widthM.back() >= 60.0,
			"fleuve : se jette dans la mer, largeur de grand fleuve");
		bool monotone = true;
		for (size_t k = 1; k < mainArm->waterY.size(); ++k) monotone = monotone && mainArm->waterY[k] <= mainArm->waterY[k - 1];
		Check(monotone, "fleuve : surface non croissante vers l'aval");
		// POI d'une même case écartés (case de Lhynn : temple et Seuil).
		const PoiDef* temple = nullptr;
		const PoiDef* seuil = nullptr;
		for (const PoiDef& p : g.pois)
		{
			if (p.id == "poi_temple_methraton") temple = &p;
			if (p.id == "poi_seuil_lhynn") seuil = &p;
		}
		Check(temple && seuil && temple->cell == seuil->cell
			&& std::hypot(temple->center.x - seuil->center.x, temple->center.z - seuil->center.z) >= 300.0,
			"POI : deux lieux de la meme case ecartes (temple et Seuil de Lhynn)");
	}

	/// v1.0.72 : reliefs locaux du master — Vaerdhun au sommet d'une colline, deux
	/// rivières qui naissent à son pied ; Vharholdt au fond d'une crevasse en
	/// cul-de-sac (routes par l'ouverture seulement, mine au fond) ; lieu décalé
	/// contre la côte ouest de sa case.
	void TestReliefs()
	{
		using namespace tools::world_gen;
		GlobalWorld g;
		std::string err;
		const bool ok = LoadWorldMaster(LCDLLN_CONTENT_DIR, "royaumes", g.master, err);
		if (!ok) std::fprintf(stderr, "  %s\n", err.c_str());
		Check(ok && g.master.reliefs.size() >= 2, "reliefs : section reliefs chargee");
		if (!ok) return;
		const WorldMaster& m = g.master;
		BuildMacroTerrain(g);
		BuildMacroRivers(g);
		BuildMacroRoads(g);
		const CityDef* ver = g.FindCity("town_0119");
		const CityDef* war = g.FindCity("hamlet_wardholt");
		const ReliefDef* hill = ReliefOfCity(m, "town_0119");
		const ReliefDef* crev = ReliefOfCity(m, "hamlet_wardholt");
		Check(ver && war && hill && crev && hill->type == "colline" && crev->type == "crevasse",
			"reliefs : colline de Vaerdhun, crevasse de Vharholdt");
		if (!ver || !war || !hill || !crev) return;
		// Distance horizontale (m) entre deux points.
		auto dist = [](Vec2 a, Vec2 b) { return std::hypot(a.x - b.x, a.z - b.z); };
		// Colline : ville au centre de sa case, au sommet, nettement au-dessus de son pied.
		Check(dist(ver->center, hill->center) < 1e-6 && dist(war->center, crev->center) < 1e-6,
			"reliefs : villes ancrees au centre de leur case");
		const double top = MacroHeight(m, ver->center.x, ver->center.z);
		bool dominates = true;
		for (int k = 0; k < 8; ++k)
		{
			const double a = k * 0.7853981633974483, r = hill->footRadiusM + 300.0;
			dominates = dominates && top - MacroHeight(m, ver->center.x + std::cos(a) * r, ver->center.z + std::sin(a) * r) > 80.0;
		}
		Check(dominates && ver->plateauY > top - 15.0, "reliefs : Vaerdhun au sommet (plus de 80 m au-dessus du pied)");
		// Deux rivières tracées à la main : nées au pied (jamais sur le flanc), jusqu'à la mer.
		int born = 0;
		for (const River& r : g.rivers)
		{
			if (r.name != "riviere_verdansur_sud" && r.name != "riviere_verdansur_nord") continue;
			double dmin = 1e18;
			for (const Vec2& p : r.points) dmin = std::min(dmin, dist(p, ver->center));
			if (dmin >= hill->footRadiusM && dist(r.points.front(), ver->center) < hill->footRadiusM + 600.0
				&& r.waterY.back() < m.scale.seaLevelM + 0.5)
				++born;
		}
		Check(born == 2, "reliefs : deux rivieres naissent au pied de la colline et vont a la mer");
		// Crevasse : fond plat sous la ville et la mine, parois sur les côtés et au fond,
		// ouverte vers Ordhrann.
		const Vec2 c = war->center, d = crev->dir, nrm{ -d.z, d.x };
		const double off = crev->halfWidthM + crev->wallM + 80.0;
		const double H = crev->heightM;
		// Élévation (m) apportée par la crevasse testée au point p.
		auto at = [&](Vec2 p) { return ReliefContribution(*crev, p.x, p.z); };
		Check(at(c) < 1e-9 && at(c - d * (crev->backM - 60.0)) < 1e-9 && at(c + nrm * off) > 0.9 * H && at(c - nrm * off) > 0.9 * H
			&& at(c - d * (crev->backM + off)) > 0.9 * H && at(c + d * (crev->footRadiusM * 0.6)) < 1e-9
			&& at(c + d * (crev->footRadiusM * 1.16 + CrevasseOuterSlopeM(*crev) + 50.0)) < 1e-9,
			"reliefs : Vharholdt au fond d'une crevasse en cul-de-sac");
		// Routes : aucune ne franchit le massif ; celles de Vharholdt sortent par l'ouverture.
		bool walled = true;
		size_t wardRoads = 0;
		for (const Road& r : g.roads)
		{
			if (r.fromId == war->id || r.toId == war->id) ++wardRoads;
			for (const Vec2& p : r.points) walled = walled && at(p) < 0.5 * H;
		}
		Check(walled && wardRoads >= 1, "reliefs : routes de Vharholdt par l'ouverture, massif jamais franchi");
		// Mine au fond de la crevasse (lieu de la cellule de Vharholdt).
		World w;
		InitCell(w, g, { war->n, war->e });
		BuildPlaces(w);
		const CityDef* mine = nullptr;
		for (const CityDef& p : w.cities)
			if (p.procedural == "mine" && p.id == w.cellName + "_" + crev->id + "_mine") mine = &p;
		Check(mine && mine->name == crev->mine && at(mine->center) < 1e-9
			&& dist(mine->center, c) > war->radiusM + 6.0 + std::max(46.0, war->radiusM * 0.6) + mine->radiusM,
			"reliefs : mine au fond de la crevasse, hors du plateau du hameau");
		// Lieu décalé (Sanctuaire des Brisants) : contre la côte ouest de sa case, au sec.
		const PoiDef* poi = nullptr;
		for (const PoiDef& p : g.pois)
			if (p.id == "poi_sanctuaire_des_brisants") poi = &p;
		const auto pc = poi ? engine::world::cells::CellCenter({ poi->n, poi->e }) : engine::world::cells::CellPoint{};
		Check(poi && poi->offsetX < -3000.0 && std::fabs(poi->center.x - (pc.x + poi->offsetX)) < 1e-6
			&& MacroHeight(m, poi->center.x, poi->center.z) > m.scale.seaLevelM + 3.0,
			"reliefs : POI decale contre la cote ouest de sa case, au sec");
	}

	/// v1.0.73 : trois villes moyennes (Hazhaëlin, Fhelvakt, Kholvard) sur des
	/// cellules générées, sites secs et reliés au réseau ; deux entrées de la Mine
	/// de la Traverse (galerie sous la chaîne N000_W008), décalées vers la chaîne,
	/// au sec et à l'écart des villes.
	void TestVillesV1073()
	{
		using namespace tools::world_gen;
		GlobalWorld g;
		std::string err;
		const bool ok = LoadWorldMaster(LCDLLN_CONTENT_DIR, "royaumes", g.master, err);
		if (!ok) std::fprintf(stderr, "  %s\n", err.c_str());
		Check(ok, "villes v1.0.73 : master charge");
		if (!ok) return;
		const WorldMaster& m = g.master;
		BuildMacroTerrain(g);
		BuildMacroRivers(g);
		BuildMacroRoads(g);
		// Distance horizontale (m) entre deux points.
		auto dist = [](Vec2 a, Vec2 b) { return std::hypot(a.x - b.x, a.z - b.z); };
		// Vrai si la case est listée dans generated_cells du master.
		auto generated = [&](const std::string& cell) {
			return std::find(m.generatedCells.begin(), m.generatedCells.end(), cell) != m.generatedCells.end();
		};
		// Distance (m) du point à la rivière macro la plus proche.
		auto riverDist = [&](Vec2 p) {
			double best = 1e18;
			for (const River& r : g.rivers)
				for (const Vec2& q : r.points) best = std::min(best, dist(p, q));
			return best;
		};
		const std::pair<const char*, const char*> towns[] = {
			{ "town_hazelgate", "N007_E002" }, { "town_fellwatch", "N009_W001" }, { "town_hollowgate", "S001_W007" } };
		for (const auto& [id, cell] : towns)
		{
			const CityDef* c = g.FindCity(id);
			int roads = 0;
			for (const Road& r : g.roads)
				if (r.fromId == id || r.toId == id) ++roads;
			Check(c && c->kind == "ville" && c->cell == cell && generated(cell) && c->startFor.empty()
				&& MacroHeight(m, c->center.x, c->center.z) > m.scale.seaLevelM + 3.0
				&& riverDist(c->center) > c->radiusM + 200.0 && roads >= 1,
				(std::string("villes v1.0.73 : ") + id + " ville moyenne sur cellule generee, au sec, reliee").c_str());
		}
		// Entrées de la mine : nord dans la case de Gredhaim (sud de la case), sud dans
		// celle de Kholvard (coin nord-ouest), toutes deux vers la chaîne N000_W008.
		const CityDef* grey = g.FindCity("hamlet_greyhedge");
		const CityDef* hollow = g.FindCity("town_hollowgate");
		const PoiDef* north = nullptr;
		const PoiDef* south = nullptr;
		for (const PoiDef& p : g.pois)
		{
			if (p.id == "poi_mine_traverse_nord") north = &p;
			if (p.id == "poi_mine_traverse_sud") south = &p;
		}
		Check(grey && hollow && north && south && north->cell == grey->cell && south->cell == hollow->cell
			&& north->kind == "salle" && south->kind == "salle",
			"villes v1.0.73 : deux entrees de la Mine de la Traverse (salle) dans les cases de Gredhaim et Kholvard");
		if (!grey || !hollow || !north || !south) return;
		const auto chain = engine::world::cells::CellCenter({ 0, -8 });
		const Vec2 chainCenter{ chain.x, chain.z };
		Check(dist(north->center, chainCenter) < dist(grey->center, chainCenter) - 2000.0
			&& dist(south->center, chainCenter) < dist(hollow->center, chainCenter) - 2000.0,
			"villes v1.0.73 : entrees decalees vers la chaine N000_W008");
		Check(MacroHeight(m, north->center.x, north->center.z) > m.scale.seaLevelM + 3.0
			&& MacroHeight(m, south->center.x, south->center.z) > m.scale.seaLevelM + 3.0
			&& dist(north->center, grey->center) > 2000.0 && dist(south->center, hollow->center) > 2000.0,
			"villes v1.0.73 : entrees au sec, a l'ecart des villes");
	}

	/// v1.0.76 : corrections du propriétaire (lot 5). Der Hem Shelbem descendue en
	/// S010_E010, Bhridrak (S004_W006) et Krakhol (S004_W002) déplacés hors de la
	/// région 3×3 de Drakhenhal : cellules générées, au sec, reliées par le générateur.
	/// Colonne E020 : désert de S001 à S003, terres arides (zone rocheuse) en S004.
	void TestCorrectionsV1076()
	{
		using namespace tools::world_gen;
		GlobalWorld g;
		std::string err;
		const bool ok = LoadWorldMaster(LCDLLN_CONTENT_DIR, "royaumes", g.master, err);
		if (!ok) std::fprintf(stderr, "  %s\n", err.c_str());
		Check(ok, "corrections v1.0.76 : master charge");
		if (!ok) return;
		const WorldMaster& m = g.master;
		BuildMacroTerrain(g);
		BuildMacroRivers(g);
		BuildMacroRoads(g);
		// Vrai si la case est listée dans generated_cells du master.
		auto generated = [&](const std::string& cell) {
			return std::find(m.generatedCells.begin(), m.generatedCells.end(), cell) != m.generatedCells.end();
		};
		const std::pair<const char*, const char*> moved[] = {
			{ "ville_der_hem_shelsem", "S010_E010" }, { "hamlet_bridlecrag", "S004_W006" }, { "hamlet_cragfold", "S004_W002" } };
		for (const auto& [id, cell] : moved)
		{
			const CityDef* c = g.FindCity(id);
			int roads = 0;
			for (const Road& r : g.roads)
				if (r.fromId == id || r.toId == id) ++roads;
			Check(c && c->cell == cell && generated(cell) && MacroHeight(m, c->center.x, c->center.z) > m.scale.seaLevelM + 3.0
				&& roads >= 1,
				(std::string("corrections v1.0.76 : ") + id + " en " + cell + ", cellule generee, au sec, reliee").c_str());
		}
		// Codes de la grille : rangée N - n, colonne e - W.
		auto code = [&](int n, int e) { return m.gridRows[static_cast<size_t>(m.scale.northN - n)][static_cast<size_t>(e - m.scale.westE)]; };
		Check(code(-1, 20) == '~' && code(-2, 20) == '~' && code(-3, 20) == '~' && code(-4, 20) == ':',
			"corrections v1.0.76 : S001_E020 a S003_E020 en desert, S004_E020 en terres arides (zone rocheuse)");
	}

	/// v1.0.74 : île du Nord (Île de la Trêve). Terre émergée sur les 20 cases de forêt
	/// isolées en mer, rivage entièrement dans les cellules générées (forêt + haut-fond),
	/// îlot central séparé par la baie, quatre villes au sec, ports au bord de l'eau,
	/// aucune route du générateur entre l'île et le continent ni vers l'îlot.
	void TestIleV1074()
	{
		using namespace tools::world_gen;
		GlobalWorld g;
		std::string err;
		const bool ok = LoadWorldMaster(LCDLLN_CONTENT_DIR, "royaumes", g.master, err);
		if (!ok) std::fprintf(stderr, "  %s\n", err.c_str());
		Check(ok, "ile v1.0.74 : master charge");
		if (!ok) return;
		const WorldMaster& m = g.master;
		BuildMacroTerrain(g);
		BuildMacroRivers(g);
		BuildMacroRoads(g);
		const double sea = m.scale.seaLevelM;
		// Identifiant de case du lore (« N003_W009 ») à partir de (n, e).
		auto cellId = [](int n, int e) {
			char b[16];
			std::snprintf(b, sizeof(b), "%c%03d_%c%03d", n >= 0 ? 'N' : 'S', std::abs(n), e >= 0 ? 'E' : 'W', std::abs(e));
			return std::string(b);
		};
		// Vrai si la case est listée dans generated_cells du master.
		auto generated = [&](const std::string& cell) {
			return std::find(m.generatedCells.begin(), m.generatedCells.end(), cell) != m.generatedCells.end();
		};
		bool region = false;
		for (const RegionDef& r : m.regions)
			region = region || (r.id == "ile_de_la_treve" && r.eMin == -15 && r.eMax == -9 && r.nMin == 16 && r.nMax == 23);
		Check(region, "ile v1.0.74 : region ile_de_la_treve (W015-W009, N016-N023)");
		// Cases de l'île : forêt émergée, haut-fond avec de l'eau, toutes générées.
		int forest = 0, shallow = 0, forestOk = 0, shallowOk = 0;
		for (int n = 15; n <= 23; ++n)
			for (int e = -16; e <= -8; ++e)
			{
				const char code = LoreCode(m, n, e);
				const auto c = engine::world::cells::CellCenter({ n, e });
				double hi = -1e9, lo = 1e9;
				for (int dz = -4000; dz <= 4000; dz += 1000)
					for (int dx = -4000; dx <= 4000; dx += 1000)
					{
						const double h = MacroHeight(m, c.x + dx, c.z + dz);
						hi = std::max(hi, h);
						lo = std::min(lo, h);
					}
				if (code == 'T') { ++forest; forestOk += generated(cellId(n, e)) && hi > sea + 10.0; }
				if (code == '-') { ++shallow; shallowOk += generated(cellId(n, e)) && lo < sea; }
			}
		Check(forest == 20 && forestOk == 20, "ile v1.0.74 : 20 cases de foret generees, terre emergee dans chacune");
		Check(shallow == 34 && shallowOk == 34, "ile v1.0.74 : 34 cases de haut-fond generees, avec de l'eau");
		// Le rivage ne sort pas des cellules générées : pas d'île coupée net à un mur.
		int landOutside = 0;
		for (double z = -235000.0; z <= -145000.0; z += 250.0)
			for (double x = -165000.0; x <= -75000.0; x += 250.0)
				if (MacroHeight(m, x, z) >= sea)
				{
					const int e = static_cast<int>(std::lround(x / 10000.0)), n = -static_cast<int>(std::lround(z / 10000.0));
					if (!generated(cellId(n, e))) ++landOutside;
				}
		Check(landOutside == 0, "ile v1.0.74 : toute la terre de l'ile est dans les cellules generees (rivage compris)");
		// Villes au sec ; îlot séparé de Brenhaval et du bras ouest par la baie.
		const std::pair<const char*, const char*> towns[] = { { "town_brinehaven", "N017_W010" }, { "town_duskmoor", "N022_W010" },
			{ "town_truceholm", "N019_W010" }, { "town_lanternhold", "N021_W014" } };
		for (const auto& [id, cell] : towns)
		{
			const CityDef* c = g.FindCity(id);
			Check(c && c->cell == cell && generated(cell) && c->startFor.empty() && MacroHeight(m, c->center.x, c->center.z) > sea + 3.0,
				(std::string("ile v1.0.74 : ") + id + " sur cellule generee, au sec").c_str());
		}
		// Vrai si le segment a → b passe au-dessus de la mer (200 échantillons du relief macro).
		auto crossesWater = [&](Vec2 a, Vec2 b) {
			for (int k = 1; k < 200; ++k)
			{
				const Vec2 p = a + (b - a) * (k / 200.0);
				if (MacroHeight(m, p.x, p.z) < sea) return true;
			}
			return false;
		};
		const CityDef* brine = g.FindCity("town_brinehaven");
		const CityDef* truce = g.FindCity("town_truceholm");
		const auto westArm = engine::world::cells::CellCenter({ 19, -13 });
		if (brine && truce)
			Check(crossesWater(brine->center, truce->center) && crossesWater(truce->center, { westArm.x, westArm.z }),
				"ile v1.0.74 : ilot separe de Brenhaval et du bras ouest par la baie");
		// Ports : au sec, à moins de 400 m de l'eau.
		for (const char* id : { "poi_port_brinehaven", "poi_port_truceholm", "poi_port_hayfen", "poi_port_orderfen" })
		{
			const PoiDef* p = nullptr;
			for (const PoiDef& q : g.pois) if (q.id == id) p = &q;
			bool near = false;
			if (p)
				for (int a = 0; a < 32 && !near; ++a)
					for (double r = 50.0; r <= 400.0 && !near; r += 50.0)
						near = MacroHeight(m, p->center.x + std::cos(a * 0.19635) * r, p->center.z + std::sin(a * 0.19635) * r) < sea;
			Check(p && p->kind == "port" && MacroHeight(m, p->center.x, p->center.z) >= sea && near,
				(std::string("ile v1.0.74 : ") + id + " au sec, au bord de l'eau").c_str());
		}
		// Aucune route ne quitte l'île ni ne relie l'îlot aux villes de l'île (liaisons
		// maritimes du lore). v1.0.105 : les routes du lore finissent aussi sur des POI de
		// l'île ; le sentier du lore 000220 de l'îlot (Truceholm → Gouffre de la baie)
		// reste sur l'îlot.
		auto onIsland = [&](const std::string& id) {
			int n = 0, e = 0;
			if (const CityDef* c = g.FindCity(id)) { n = c->n; e = c->e; }
			else
			{
				const auto p = std::find_if(g.pois.begin(), g.pois.end(), [&](const PoiDef& q) { return q.id == id; });
				if (p == g.pois.end()) return false;
				n = p->n; e = p->e;
			}
			return n >= 16 && n <= 23 && e >= -15 && e <= -9;
		};
		// v1.0.134 (routes soudées) : une extrémité de jonction (id vide, sur la route hôte) est
		// sur l'île si son point y est.
		auto endOnIsland = [&](const Road& r, bool atStart) {
			const std::string& id = atStart ? r.fromId : r.toId;
			if (!id.empty()) return onIsland(id);
			const Vec2 p = atStart ? r.points.front() : r.points.back();
			const int e = static_cast<int>(std::lround(p.x / 10000.0)), n = -static_cast<int>(std::lround(p.z / 10000.0));
			return n >= 16 && n <= 23 && e >= -15 && e <= -9;
		};
		int bad = 0, island = 0;
		for (const Road& r : g.roads)
		{
			if (endOnIsland(r, true) != endOnIsland(r, false)) ++bad;
			const bool truce = r.fromId == "town_truceholm" || r.toId == "town_truceholm";
			if (truce && (g.FindCity(r.fromId) && g.FindCity(r.toId))) ++bad; // îlot relié à une ville
			if (onIsland(r.fromId) && onIsland(r.toId) && !truce) ++island;
		}
		Check(bad == 0 && island >= 2, "ile v1.0.74 : routes de l'ile entre ses villes, aucune vers le continent ni l'ilot");
	}

	/// v1.0.77 : relief de l'Île de la Trêve (lot 6). 11 massifs sans ville (section
	/// reliefs, type massif) sur des cases restées en forêt : côte inchangée (mêmes
	/// terres émergées qu'en v1.0.76), pics de plus de 400 m sur les 7 cases de montagne
	/// du lore, falaises sur la mer ; les quatre villes restent au sec sur un site plat
	/// et reliées ; 11 temples (POI temple / sanctuaire) au sec, ceux des sommets en hauteur.
	void TestReliefIleV1077()
	{
		using namespace tools::world_gen;
		GlobalWorld g;
		std::string err;
		const bool ok = LoadWorldMaster(LCDLLN_CONTENT_DIR, "royaumes", g.master, err);
		if (!ok) std::fprintf(stderr, "  %s\n", err.c_str());
		Check(ok, "relief v1.0.77 : master charge");
		if (!ok) return;
		const WorldMaster& m = g.master;
		BuildMacroTerrain(g);
		BuildMacroRivers(g);
		BuildMacroRoads(g);
		const double sea = m.scale.seaLevelM;
		int massifs = 0, forestCode = 0;
		for (const ReliefDef& r : m.reliefs)
			if (r.type == "massif")
			{
				++massifs;
				forestCode += r.cityId.empty() && r.n >= 17 && r.n <= 22 && r.e >= -14 && r.e <= -10 && LoreCode(m, r.n, r.e) == 'T';
			}
		Check(massifs == 11 && forestCode == 11, "relief v1.0.77 : 11 massifs sur des cases de l'ile restees en foret (T)");
		// Côte inchangée : mêmes terres émergées avec et sans les massifs.
		WorldMaster flat = m;
		flat.reliefs.erase(std::remove_if(flat.reliefs.begin(), flat.reliefs.end(), [](const ReliefDef& r) { return r.type == "massif"; }),
			flat.reliefs.end());
		int coastDiff = 0, cliffs = 0;
		double top = 0.0;
		for (double z = -235000.0; z <= -155000.0; z += 250.0)
			for (double x = -160000.0; x <= -80000.0; x += 250.0)
			{
				const double h = MacroHeight(m, x, z);
				if ((h >= sea) != (MacroHeight(flat, x, z) >= sea)) ++coastDiff;
				top = std::max(top, h - sea);
				// Falaise : plus de 100 m au-dessus de la mer à moins de 500 m de l'eau.
				if (h > sea + 100.0)
					for (int a = 0; a < 8; ++a)
						if (MacroHeight(m, x + std::cos(a * 0.785) * 500.0, z + std::sin(a * 0.785) * 500.0) < sea) { ++cliffs; break; }
			}
		Check(coastDiff == 0, "relief v1.0.77 : cote inchangee (memes terres emergees qu'en v1.0.76)");
		Check(top > 500.0 && cliffs >= 20, "relief v1.0.77 : sommets de plus de 500 m, falaises sur la mer");
		for (auto [n, e] : { std::pair{ 22, -12 }, { 21, -13 }, { 20, -14 }, { 19, -13 }, { 18, -13 }, { 17, -12 }, { 20, -11 } })
		{
			const auto c = engine::world::cells::CellCenter({ n, e });
			double hi = 0.0;
			for (int dz = -4750; dz <= 4750; dz += 250)
				for (int dx = -4750; dx <= 4750; dx += 250) hi = std::max(hi, MacroHeight(m, c.x + dx, c.z + dz) - sea);
			Check(hi > 350.0, ("relief v1.0.77 : pic de plus de 350 m en N0" + std::to_string(n) + "_W0" + std::to_string(-e)).c_str());
		}
		// Villes : au sec, site plat (écart < 25 m au bord du plateau), reliées sauf l'îlot.
		for (const char* id : { "town_brinehaven", "town_duskmoor", "town_truceholm", "town_lanternhold" })
		{
			const CityDef* c = g.FindCity(id);
			if (!c) { Check(false, (std::string("relief v1.0.77 : ") + id + " introuvable").c_str()); continue; }
			const double h0 = MacroHeight(m, c->center.x, c->center.z);
			double worst = 0.0;
			for (int k = 0; k < 16; ++k)
			{
				const double a = k * 0.3927, R = c->radiusM + 60.0;
				worst = std::max(worst, std::fabs(MacroHeight(m, c->center.x + std::cos(a) * R, c->center.z + std::sin(a) * R) - h0));
			}
			int roads = 0;
			for (const Road& r : g.roads)
				if (r.fromId == id || r.toId == id) ++roads;
			Check(h0 > sea + 5.0 && worst < 25.0 && (roads >= 1 || std::string(id) == "town_truceholm"),
				(std::string("relief v1.0.77 : ") + id + " au sec, site plat, reliee").c_str());
		}
		// Temples : 8 temples et 3 sanctuaires sur l'île, au sec ; les sommets au-dessus de 250 m.
		int temples = 0, shrines = 0, dry = 0, high = 0;
		for (const PoiDef& p : g.pois)
		{
			if (p.id.rfind("poi_ile_", 0) != 0) continue;
			temples += p.kind == "temple";
			shrines += p.kind == "sanctuaire";
			const double h = MacroHeight(m, p.center.x, p.center.z) - sea;
			dry += h > 5.0;
			high += p.kind == "temple" && h > 250.0;
		}
		Check(temples == 8 && shrines == 3 && dry == 11 && high >= 7, "relief v1.0.77 : 11 temples de l'ile au sec, 7 au moins sur les sommets");
	}

	/// v1.0.78 : les cases de Vaerdhun (N010_W015) et du Sanctuaire des Brisants
	/// (N010_W016), dont le relief, les rivières et le POI existaient depuis la
	/// v1.0.72, sont générées : listées dans generated_cells, la ville et le lieu
	/// décalé sont bien rattachés à leur cellule.
	/// v1.0.79 : N010_W012 à N010_W014 sont aussi générées ; les 5 cases forment
	/// une rangée continue jusqu'à N010_W011 (déjà générée), Vaerdhun est donc
	/// accessible à pied depuis le reste du monde jouable.
	/// v1.0.80 : N009_W012, N011_W013 et N011_W014 sont aussi générées : le tracé
	/// de la route Syzygie → Vaerdhun (lore 000083) et celui de Vaerdhun →
	/// Treuvhal (lore 000024) sont entièrement dans des cellules générées, et
	/// Treuvhal (N011_W014) est accessible.
	void TestCellulesV1078()
	{
		using namespace tools::world_gen;
		GlobalWorld g;
		std::string err;
		const bool ok = LoadWorldMaster(LCDLLN_CONTENT_DIR, "royaumes", g.master, err);
		if (!ok) std::fprintf(stderr, "  %s\n", err.c_str());
		Check(ok, "cellules v1.0.78 : master charge");
		if (!ok) return;
		const WorldMaster& m = g.master;
		// Vrai si la case est listée dans generated_cells du master.
		auto generated = [&](const std::string& cell) {
			return std::find(m.generatedCells.begin(), m.generatedCells.end(), cell) != m.generatedCells.end();
		};
		Check(generated("N010_W015") && generated("N010_W016"), "cellules v1.0.78 : N010_W015 et N010_W016 generees");
		// v1.0.79 : raccordement par N010_W012..N010_W014 à N010_W011 (déjà générée).
		bool row = true;
		for (const char* c : { "N010_W011", "N010_W012", "N010_W013", "N010_W014", "N010_W015", "N010_W016" })
			row = row && generated(c);
		Check(row, "cellules v1.0.79 : rangee N010_W011 a N010_W016 generee (Vaerdhun relie a pied)");
		BuildMacroTerrain(g);
		BuildMacroRivers(g);
		BuildMacroRoads(g);
		const CityDef* ver = g.FindCity("town_0119");
		Check(ver && ver->cell == "N010_W015", "cellules v1.0.78 : Vaerdhun en N010_W015");
		// v1.0.80 : cases de la route Syzygie → Vaerdhun et de Treuvhal.
		Check(generated("N009_W012") && generated("N011_W013") && generated("N011_W014"),
			"cellules v1.0.80 : N009_W012, N011_W013 et N011_W014 generees");
		const CityDef* tru = g.FindCity("hamlet_0148");
		Check(tru && tru->cell == "N011_W014", "cellules v1.0.80 : Treuvhal en N011_W014");
		// Chaque point des routes Syzygie → Vaerdhun et Vaerdhun → Treuvhal est
		// dans une cellule générée (pas de tronçon derrière le mur invisible).
		auto cellOf = [](const Vec2& p) {
			const int e = static_cast<int>(std::lround(p.x / 10000.0)), n = -static_cast<int>(std::lround(p.z / 10000.0));
			char b[32];
			std::snprintf(b, sizeof(b), "%c%03d_%c%03d", n >= 0 ? 'N' : 'S', std::abs(n), e >= 0 ? 'E' : 'W', std::abs(e));
			return std::string(b);
		};
		// v1.0.134 (routes soudées) : les deux routes (lore 000083 et 000024) sont présentes,
		// sur leurs tronçons ou sur ceux qu'elles empruntent (Syzygie → Vaerdhun rejoint la route
		// Vaerdhun → Treuvhal avant Vaerdhun) ; tous ces tronçons sont dans des cellules générées.
		int outside = 0;
		std::set<std::string> present;
		for (const Road& r : g.roads)
		{
			std::vector<std::string> ids = r.alsoLoreIds;
			ids.push_back(r.loreId);
			bool mine = false;
			for (const std::string& id : ids)
				if (id == "000083" || id == "000024") { present.insert(id); mine = true; }
			if (!mine) continue;
			for (const Vec2& p : r.points)
				outside += !generated(cellOf(p));
		}
		const int routes = static_cast<int>(present.size());
		Check(routes == 2 && outside == 0, "cellules v1.0.80 : routes Syzygie - Vaerdhun et Vaerdhun - Treuvhal dans les cellules generees");
		// Lieu décalé : présent dans les lieux de sa cellule (N010_W016).
		World w;
		InitCell(w, g, { 10, -16 });
		bool found = false;
		for (const PoiDef& p : w.pois)
			found = found || p.id == "poi_sanctuaire_des_brisants";
		Check(found, "cellules v1.0.78 : Sanctuaire des Brisants dans les lieux de N010_W016");
	}

	/// v1.0.81 (lore, tomes 15-22) : lieux des Enfers et grottes des dragons de Xygga.
	/// Enfers : 7 POI de haut niveau sur les bras de la croix (palais de Lucifer,
	/// nef des âmes, plateau du rituel au nord ; mer de lave et Seuil des Plans à
	/// l'ouest ; canyon et plateaux des légions à l'est), aucun sur la case de la
	/// Citadelle hors du Portail V, aucun portail de plus (Seuil = « faille »).
	/// Royaumes : 11 grottes « salle » (Xygga dans une case volcanique 'V' et ses
	/// 10 premiers-nés), hors des cases à ville, au sec et à l'écart des routes.
	void TestLieuxV1081()
	{
		using namespace tools::world_gen;
		GlobalWorld hell;
		std::string err;
		const bool okE = LoadWorldMaster(LCDLLN_CONTENT_DIR, "enfers", hell.master, err);
		if (!okE) std::fprintf(stderr, "  %s\n", err.c_str());
		Check(okE, "lieux v1.0.81 : master enfers charge");
		if (!okE) return;
		BuildMacroTerrain(hell);
		const std::set<std::string> generatedE(hell.master.generatedCells.begin(), hell.master.generatedCells.end());
		// POI de la carte des Enfers par identifiant (nullptr si absent).
		auto findE = [&](const char* id) -> const PoiDef* {
			for (const PoiDef& p : hell.pois)
				if (p.id == id) return &p;
			return nullptr;
		};
		struct Want { const char* id; const char* cell; const char* kind; };
		const Want wantE[] = {
			{ "poi_enfers_palais_de_lucifer", "N001_E000", "temple" }, { "poi_enfers_nef_des_ames", "N001_E000", "salle" },
			{ "poi_enfers_plateau_du_rituel", "N001_E000", "sanctuaire" }, { "poi_enfers_mer_de_lave", "N000_W001", "volcan" },
			{ "poi_enfers_seuil_des_plans", "N000_W001", "faille" }, { "poi_enfers_canyon_des_falaises_rouges", "N000_E001", "defile" },
			{ "poi_enfers_plateaux_des_legions", "N000_E001", "camp" } };
		bool allE = true;
		for (const Want& w : wantE)
		{
			const PoiDef* p = findE(w.id);
			allE = allE && p && p->cell == w.cell && p->kind == w.kind && generatedE.count(p->cell)
				&& (std::fabs(p->offsetX) > 1.0 || std::fabs(p->offsetZ) > 1.0);
		}
		Check(allE, "lieux v1.0.81 : 7 lieux des Enfers sur les bras de la croix, dans des cellules generees");
		bool citadelFree = true;
		int portals = 0;
		for (const PoiDef& p : hell.pois)
		{
			portals += p.kind == "portail";
			if (p.cell == "N000_E000" && p.kind != "portail") citadelFree = false;
		}
		Check(citadelFree && portals == 5 && hell.master.cities.size() == 1u,
			"lieux v1.0.81 : case de la Citadelle sans nouveau lieu, 5 portails, une seule ville");
		// Lieux de la même case à plus de 300 m les uns des autres et des portails.
		bool spaced = true;
		for (size_t i = 0; i < hell.pois.size(); ++i)
			for (size_t j = i + 1; j < hell.pois.size(); ++j)
				if (hell.pois[i].cell == hell.pois[j].cell
					&& std::hypot(hell.pois[i].center.x - hell.pois[j].center.x, hell.pois[i].center.z - hell.pois[j].center.z) < 300.0)
					spaced = false;
		Check(spaced, "lieux v1.0.81 : lieux des Enfers espaces (300 m)");

		GlobalWorld g;
		const bool okR = LoadWorldMaster(LCDLLN_CONTENT_DIR, "royaumes", g.master, err);
		Check(okR, "lieux v1.0.81 : master royaumes charge");
		if (!okR) return;
		BuildMacroTerrain(g);
		BuildMacroRivers(g);
		BuildMacroRoads(g);
		const double sea = g.master.scale.seaLevelM;
		int caves = 0, dry = 0, farFromRoads = 0, noCity = 0;
		bool xyggaInVolcano = false;
		std::set<std::string> caveCells;
		for (const PoiDef& p : g.pois)
		{
			if (p.id != "poi_grotte_xygga" && p.id.rfind("poi_grotte_premier_ne_", 0) != 0) continue;
			++caves;
			caveCells.insert(p.cell);
			if (p.kind != "salle") continue;
			dry += MacroHeight(g.master, p.center.x, p.center.z) > sea + 5.0;
			bool city = false;
			for (const CityDef& c : g.cities) city = city || c.cell == p.cell;
			noCity += !city;
			double dmin = 1e18;
			for (const Road& r : g.roads)
				for (const Vec2& q : r.points) dmin = std::min(dmin, std::hypot(q.x - p.center.x, q.z - p.center.z));
			farFromRoads += dmin > 1500.0;
			if (p.id == "poi_grotte_xygga") xyggaInVolcano = LoreCode(g.master, p.n, p.e) == 'V';
		}
		Check(caves == 11 && caveCells.size() == 11u, "lieux v1.0.81 : 11 grottes de dragons dans 11 cases distinctes");
		Check(xyggaInVolcano, "lieux v1.0.81 : la grotte de Xygga est dans une case volcanique");
		Check(dry == 11 && noCity == 11 && farFromRoads == 11,
			"lieux v1.0.81 : grottes au sec, hors des cases a ville, a plus de 1,5 km des routes");
	}

	/// v1.0.82 (lore, tomes 15-22) : entrée cachée des Ophidiens, peuple ennemi souterrain.
	/// Une seule des trois entrées est dans une cellule générée (Puits des Lianes, N010_E010,
	/// jungle de Leviathan) : POI « salle » au sec, en forêt, hors des cases à ville, à plus de
	/// 1,5 km des routes (aucun chemin n'y mène) et à plus de 15 km de toute grotte de dragon
	/// (pas de conflit avec les dragons de Xygga, v1.0.81).
	void TestLieuxV1082()
	{
		using namespace tools::world_gen;
		GlobalWorld g;
		std::string err;
		const bool ok = LoadWorldMaster(LCDLLN_CONTENT_DIR, "royaumes", g.master, err);
		if (!ok) std::fprintf(stderr, "  %s\n", err.c_str());
		Check(ok, "lieux v1.0.82 : master royaumes charge");
		if (!ok) return;
		BuildMacroTerrain(g);
		BuildMacroRivers(g);
		BuildMacroRoads(g);
		const std::set<std::string> generated(g.master.generatedCells.begin(), g.master.generatedCells.end());
		int entrees = 0;
		const PoiDef* puits = nullptr;
		for (const PoiDef& p : g.pois)
			if (p.id.rfind("poi_ophidiens_", 0) == 0)
			{
				++entrees;
				if (p.id == "poi_ophidiens_puits_des_lianes") puits = &p;
			}
		Check(entrees == 1 && puits && puits->cell == "N010_E010" && puits->kind == "salle" && generated.count(puits->cell),
			"lieux v1.0.82 : une entree ophidienne (Puits des Lianes, salle) en N010_E010 generee");
		if (!puits) return;
		const char code = LoreCode(g.master, puits->n, puits->e);
		bool city = false;
		for (const CityDef& c : g.cities) city = city || c.cell == puits->cell;
		double droad = 1e18;
		for (const Road& r : g.roads)
			for (const Vec2& q : r.points) droad = std::min(droad, std::hypot(q.x - puits->center.x, q.z - puits->center.z));
		double dcave = 1e18;
		for (const PoiDef& p : g.pois)
			if (p.id == "poi_grotte_xygga" || p.id.rfind("poi_grotte_premier_ne_", 0) == 0)
				dcave = std::min(dcave, std::hypot(p.center.x - puits->center.x, p.center.z - puits->center.z));
		Check((code == 'T' || code == 't' || code == 'R') && MacroHeight(g.master, puits->center.x, puits->center.z) > g.master.scale.seaLevelM + 5.0,
			"lieux v1.0.82 : Puits des Lianes au sec, en foret");
		Check(!city && droad > 1500.0 && dcave > 15000.0,
			"lieux v1.0.82 : Puits des Lianes hors case a ville, a plus de 1,5 km des routes et 15 km des grottes de dragons");
	}

	/// v1.0.85 (lore, lot 13) : balises de danger (POI « monolithe ») sur le passage vers un
	/// contenu de plus haut niveau, dans des cellules générées. Cairn des Os noircis (N010_E012,
	/// au sud de la case, à plus de 3 km de la grotte du dragon qu'il ne désigne pas) ; Stèle des
	/// Flèches blanches (N008_W007, à plus de 2 km de la Porte 5) ; trois Bornes des Géants aux
	/// sorties de la poche de Whispers Hill (N011_E008, N012_E008), à moins de 500 m d'une route.
	void TestLieuxV1085()
	{
		using namespace tools::world_gen;
		GlobalWorld g;
		std::string err;
		const bool ok = LoadWorldMaster(LCDLLN_CONTENT_DIR, "royaumes", g.master, err);
		if (!ok) std::fprintf(stderr, "  %s\n", err.c_str());
		Check(ok, "lieux v1.0.85 : master royaumes charge");
		if (!ok) return;
		BuildMacroTerrain(g);
		BuildMacroRivers(g);
		BuildMacroRoads(g);
		const std::set<std::string> generated(g.master.generatedCells.begin(), g.master.generatedCells.end());
		// POI du continent par identifiant (nullptr si absent).
		auto find = [&](const char* id) -> const PoiDef* {
			for (const PoiDef& p : g.pois)
				if (p.id == id) return &p;
			return nullptr;
		};
		// Balises posées le long du réseau du GÉNÉRATEUR (v1.0.85-86). v1.0.105 : ce réseau
		// n'est plus tracé en entier (routes du lore, LORE_BD §16.34). v1.0.106 : les balises
		// de route ont une position manuelle au bord d'une route du lore (§16.35) ; le test
		// mesure de nouveau sur les routes réellement tracées en jeu (g.roads).
		auto roadDist = [&](const PoiDef& p) {
			double dmin = 1e18;
			for (const Road& r : g.roads)
				for (const Vec2& q : r.points) dmin = std::min(dmin, std::hypot(q.x - p.center.x, q.z - p.center.z));
			return dmin;
		};
		int balises = 0, valid = 0;
		for (const PoiDef& p : g.pois)
		{
			if (p.id.rfind("poi_balise_", 0) != 0) continue;
			++balises;
			valid += p.kind == "monolithe" && generated.count(p.cell)
				&& MacroHeight(g.master, p.center.x, p.center.z) > g.master.scale.seaLevelM + 5.0;
		}
		Check(balises == 5 && valid == 5, "lieux v1.0.85 : 5 balises monolithe au sec dans des cellules generees");
		const PoiDef* cairn = find("poi_balise_cairn_os_noircis");
		const PoiDef* grotte = find("poi_grotte_premier_ne_noir_ailes_brunes");
		Check(cairn && grotte && cairn->cell == "N010_E012" && grotte->cell == cairn->cell
				&& std::hypot(cairn->center.x - grotte->center.x, cairn->center.z - grotte->center.z) > 3000.0,
			"lieux v1.0.85 : Cairn des Os noircis en N010_E012, a plus de 3 km de la grotte");
		const PoiDef* stele = find("poi_balise_stele_fleches_blanches");
		const PoiDef* porte = find("poi_porte_5");
		Check(stele && porte && stele->cell == "N008_W007"
				&& std::hypot(stele->center.x - porte->center.x, stele->center.z - porte->center.z) > 2000.0,
			"lieux v1.0.85 : Stele des Fleches blanches en N008_W007, a plus de 2 km de la Porte 5");
		int bornes = 0;
		for (const char* id : { "poi_balise_borne_geants_nord", "poi_balise_borne_geants_ouest", "poi_balise_borne_geants_sud" })
		{
			const PoiDef* b = find(id);
			bornes += b && (b->cell == "N011_E008" || b->cell == "N012_E008") && roadDist(*b) < 500.0;
		}
		Check(bornes == 3, "lieux v1.0.85 : 3 Bornes des Geants dans la poche de Whispers Hill, a moins de 500 m d'une route");
		// Le balisage ne rapproche aucune grotte de dragon d'une route (v1.0.81).
		Check(grotte && roadDist(*grotte) > 1500.0, "lieux v1.0.85 : la grotte de N010_E012 reste a plus de 1,5 km des routes");
	}

	/// v1.0.86 (lore, lot 14) : un lieu [GD] (POI réel) sur chaque case jouable vide de la Baronnie
	/// de Moork (11), des Terres désolées de Tsaroth (15) et du Désert de l'Oracle (10). Jouable =
	/// `generated_cells` du master + corridors des départs (AddStartCorridors), comme en génération.
	/// Chaque POI est seul sur sa case (aucune ville), au sec, dans la boîte `regions` de sa région
	/// (sauf S004_E016 et S005_E016, Baronnie de Moork par le lore mais hors de la boîte du master).
	/// Balises : Borne des Monts de Moork et Stèle des Deux Fois Nés à moins de 500 m d'une route,
	/// Cairn des Coulées en case volcanique, Cairn des Caravaniers loin de la grotte du premier-né
	/// qu'il ne désigne pas. Tsaroth (S009_E011) reste sans POI ni ville (lieu sans service).
	void TestLieuxV1086()
	{
		using namespace tools::world_gen;
		GlobalWorld g;
		std::string err;
		const bool ok = LoadWorldMaster(LCDLLN_CONTENT_DIR, "royaumes", g.master, err);
		if (!ok) std::fprintf(stderr, "  %s\n", err.c_str());
		Check(ok, "lieux v1.0.86 : master royaumes charge");
		if (!ok) return;
		BuildMacroTerrain(g);
		BuildMacroRivers(g);
		BuildMacroRoads(g);
		std::vector<std::string> ids = g.master.generatedCells;
		AddStartCorridors(g, ids);
		const std::set<std::string> playable(ids.begin(), ids.end());
		struct Expected { const char* poi; const char* cell; const char* region; };
		static const Expected kLieux[] = {
			{ "poi_tour_guet_route_shadehold", "N002_E011", "baronnie_de_moorks" },
			{ "poi_ferme_fortifiee_pillee", "N000_E011", "baronnie_de_moorks" },
			{ "poi_camp_clans_insoumis", "S001_E011", "baronnie_de_moorks" },
			{ "poi_tertre_chefs_de_clan", "S003_E011", "baronnie_de_moorks" },
			{ "poi_puits_piste_du_sel", "S002_E012", "baronnie_de_moorks" },
			{ "poi_salines_baronnie", "S002_E013", "baronnie_de_moorks" },
			{ "poi_fosses_aux_vers", "S002_E014", "baronnie_de_moorks" },
			{ "poi_enclos_betes_de_guerre", "S003_E015", "baronnie_de_moorks" },
			{ "poi_fortin_imperial_ruine", "S003_E016", "baronnie_de_moorks" },
			{ "poi_relais_convois_ghrunke_dash", "S004_E016", nullptr },
			{ "poi_borne_monts_de_moork", "S005_E016", nullptr },
			{ "poi_tour_guet_effondree", "S006_E008", "terres_desolees" },
			{ "poi_puits_de_la_lisiere", "S006_E009", "terres_desolees" },
			{ "poi_ferme_fortifiee_abandonnee", "S007_E008", "terres_desolees" },
			{ "poi_bivouac_des_deserteurs", "S007_E009", "terres_desolees" },
			{ "poi_relais_piste_des_morts", "S008_E008", "terres_desolees" },
			{ "poi_mine_de_soufre_abandonnee", "S008_E009", "terres_desolees" },
			{ "poi_grotte_aux_chauves_souris", "S008_E011", "terres_desolees" },
			{ "poi_statues_voie_antique", "S009_E009", "terres_desolees" },
			{ "poi_stele_des_deux_fois_nes", "S009_E010", "terres_desolees" },
			{ "poi_plaine_des_cendres", "S009_E012", "terres_desolees" },
			{ "poi_lande_pierres_dressees", "S010_E011", "terres_desolees" },
			{ "poi_ravin_de_l_ichor", "S010_E012", "terres_desolees" },
			{ "poi_galerie_naine_abandonnee", "S006_E015", "terres_desolees" },
			{ "poi_forge_engloutie", "S007_E015", "terres_desolees" },
			{ "poi_cairn_des_coulees", "S008_E015", "terres_desolees" },
			{ "poi_campement_des_pelerins", "N000_E001", "desert_central" },
			{ "poi_cairn_des_caravaniers", "N000_E002", "desert_central" },
			{ "poi_menhirs_plaine_oracle", "N000_W001", "desert_central" },
			{ "poi_echoppes_faux_devins", "N001_W001", "desert_central" },
			{ "poi_oasis_palmes_noires", "N001_W002", "desert_central" },
			{ "poi_relais_des_caravanes", "N002_W002", "desert_central" },
			{ "poi_repaire_pillards_desert", "N002_W003", "desert_central" },
			{ "poi_tour_effondree_des_mages", "N003_W004", "desert_central" },
			{ "poi_puits_des_pelerins", "S001_E002", "desert_central" },
			{ "poi_tour_guet_garundel", "S001_E003", "desert_central" },
		};
		// POI du continent par identifiant (nullptr si absent).
		auto find = [&](const char* id) -> const PoiDef* {
			for (const PoiDef& p : g.pois)
				if (p.id == id) return &p;
			return nullptr;
		};
		// Balises posées le long du réseau du GÉNÉRATEUR (v1.0.85-86). v1.0.105 : ce réseau
		// n'est plus tracé en entier (routes du lore, LORE_BD §16.34). v1.0.106 : les balises
		// de route ont une position manuelle au bord d'une route du lore (§16.35) ; le test
		// mesure de nouveau sur les routes réellement tracées en jeu (g.roads).
		auto roadDist = [&](const PoiDef& p) {
			double dmin = 1e18;
			for (const Road& r : g.roads)
				for (const Vec2& q : r.points) dmin = std::min(dmin, std::hypot(q.x - p.center.x, q.z - p.center.z));
			return dmin;
		};
		// region nullptr : case de la Baronnie de Moork dans le lore (region_id des cellules), hors de
		// la boîte `regions` du master (n_min = -3) : S004_E016 et S005_E016.
		auto inRegion = [&](const PoiDef& p, const char* region) {
			if (!region) return true;
			for (const auto& r : g.master.regions)
				if (r.id == region) return p.e >= r.eMin && p.e <= r.eMax && p.n >= r.nMin && p.n <= r.nMax;
			return false;
		};
		int valid = 0;
		for (const Expected& x : kLieux)
		{
			const PoiDef* p = find(x.poi);
			bool alone = true;
			for (const CityDef& c : g.cities)
				if (p && c.n == p->n && c.e == p->e) alone = false;
			const bool good = p && p->cell == x.cell && playable.count(p->cell) && alone && inRegion(*p, x.region)
				&& MacroHeight(g.master, p->center.x, p->center.z) > g.master.scale.seaLevelM + 5.0;
			if (!good) std::fprintf(stderr, "  lieu v1.0.86 invalide : %s\n", x.poi);
			valid += good;
		}
		Check(valid == 36, "lieux v1.0.86 : 36 lieux au sec, seuls sur leur case jouable, dans leur region");
		const PoiDef* borne = find("poi_borne_monts_de_moork");
		const PoiDef* stele = find("poi_stele_des_deux_fois_nes");
		const PoiDef* coulees = find("poi_cairn_des_coulees");
		const PoiDef* caravaniers = find("poi_cairn_des_caravaniers");
		const PoiDef* grotte = find("poi_grotte_premier_ne_dore_enflamme");
		Check(borne && stele && coulees && caravaniers && borne->kind == "monolithe" && stele->kind == "monolithe"
				&& coulees->kind == "monolithe" && caravaniers->kind == "monolithe",
			"lieux v1.0.86 : 4 balises monolithe");
		Check(borne && stele && roadDist(*borne) < 500.0 && roadDist(*stele) < 500.0,
			"lieux v1.0.86 : Borne des Monts de Moork et Stele des Deux Fois Nes a moins de 500 m d'une route");
		Check(coulees && LoreCode(g.master, coulees->n, coulees->e) == 'V', "lieux v1.0.86 : Cairn des Coulees en case volcanique");
		Check(caravaniers && grotte && grotte->cell == "N002_E004"
				&& std::hypot(caravaniers->center.x - grotte->center.x, caravaniers->center.z - grotte->center.z) > 15000.0
				&& roadDist(*grotte) > 1500.0,
			"lieux v1.0.86 : Cairn des Caravaniers a plus de 15 km de la grotte, grotte toujours loin des routes");
		bool tsarothVide = true;
		for (const PoiDef& p : g.pois) tsarothVide = tsarothVide && p.cell != "S009_E011";
		for (const CityDef& c : g.cities) tsarothVide = tsarothVide && !(c.n == -9 && c.e == 11);
		Check(tsarothVide, "lieux v1.0.86 : Tsaroth (S009_E011) reste sans POI ni ville");
	}

	/// v1.0.87 (lore, lot 15) : un lieu [GD] (POI réel) sur chaque case jouable vide des Terres des
	/// Gigantomorphes (6 cases autour de l'enclave de Whispers Hill) et de la Via Magna (5). La Marche
	/// de l'Est n'a aucune case jouable vide (quêtes seulement). Jouable = `generated_cells` du master
	/// + corridors des départs (AddStartCorridors). Chaque POI est seul sur sa case (aucune ville, aucun
	/// autre POI), au sec, dans la boîte `regions` de sa région quand la case y est (les cases de la
	/// lisière sud des Gigantomorphes, N004_E010, S002_E003 et S002_E004 sont rattachées par le lore,
	/// hors de la boîte du master). L'enclave de Whispers Hill garde ses POI (aucun ajout en N011_E008
	/// ni N012_E008) et le Puits des Lianes (entrée ophidienne de N010_E010) reste à plus de 10 km du
	/// Cercle de pierres des géants.
	void TestLieuxV1087()
	{
		using namespace tools::world_gen;
		GlobalWorld g;
		std::string err;
		const bool ok = LoadWorldMaster(LCDLLN_CONTENT_DIR, "royaumes", g.master, err);
		if (!ok) std::fprintf(stderr, "  %s\n", err.c_str());
		Check(ok, "lieux v1.0.87 : master royaumes charge");
		if (!ok) return;
		BuildMacroTerrain(g);
		BuildMacroRivers(g);
		BuildMacroRoads(g);
		std::vector<std::string> ids = g.master.generatedCells;
		AddStartCorridors(g, ids);
		const std::set<std::string> playable(ids.begin(), ids.end());
		struct Expected { const char* poi; const char* cell; const char* region; };
		static const Expected kLieux[] = {
			{ "poi_coupe_des_bucherons", "N010_E007", nullptr },
			{ "poi_poste_avance_abandonne", "N010_E008", nullptr },
			{ "poi_carriere_des_geants", "N011_E007", nullptr },
			{ "poi_cercle_pierres_des_geants", "N011_E009", nullptr },
			{ "poi_camp_des_trappeurs", "N012_E007", nullptr },
			{ "poi_taniere_des_trolls", "N012_E009", nullptr },
			{ "poi_poste_relais_imperial", "N004_E010", nullptr },
			{ "poi_camp_des_detrousseurs", "N004_W003", "via_magna" },
			{ "poi_caravane_ensablee", "N004_W004", "via_magna" },
			{ "poi_bivouac_de_la_legion", "S002_E003", nullptr },
			{ "poi_sanctuaire_profane", "S002_E004", nullptr },
		};
		// POI du continent par identifiant (nullptr si absent).
		auto find = [&](const char* id) -> const PoiDef* {
			for (const PoiDef& p : g.pois)
				if (p.id == id) return &p;
			return nullptr;
		};
		// Vrai si le POI est dans la boîte de la région du master (toujours vrai sans région).
		auto inRegion = [&](const PoiDef& p, const char* region) {
			if (!region) return true;
			for (const auto& r : g.master.regions)
				if (r.id == region) return p.e >= r.eMin && p.e <= r.eMax && p.n >= r.nMin && p.n <= r.nMax;
			return false;
		};
		int valid = 0;
		for (const Expected& x : kLieux)
		{
			const PoiDef* p = find(x.poi);
			bool alone = true;
			for (const CityDef& c : g.cities)
				if (p && c.n == p->n && c.e == p->e) alone = false;
			for (const PoiDef& q : g.pois)
				if (p && &q != p && q.cell == p->cell) alone = false;
			const bool good = p && p->cell == x.cell && playable.count(p->cell) && alone && inRegion(*p, x.region)
				&& MacroHeight(g.master, p->center.x, p->center.z) > g.master.scale.seaLevelM + 5.0;
			if (!good) std::fprintf(stderr, "  lieu v1.0.87 invalide : %s\n", x.poi);
			valid += good;
		}
		Check(valid == 11, "lieux v1.0.87 : 11 lieux au sec, seuls sur leur case jouable");
		int enclave = 0;
		for (const PoiDef& p : g.pois)
			if (p.cell == "N011_E008" || p.cell == "N012_E008") ++enclave;
		Check(enclave == 5, "lieux v1.0.87 : enclave de Whispers Hill inchangee (5 POI)");
		const PoiDef* cercle = find("poi_cercle_pierres_des_geants");
		const PoiDef* puits = find("poi_ophidiens_puits_des_lianes");
		Check(cercle && puits && std::hypot(cercle->center.x - puits->center.x, cercle->center.z - puits->center.z) > 10000.0,
			"lieux v1.0.87 : Cercle de pierres des geants a plus de 10 km du Puits des Lianes");
	}

	/// v1.0.88 (lot 16) : ouverture de la Marche de l'Est. 45 cases ajoutées à `generated_cells`
	/// (cases des villes Horkher, Nykhfeld, Vlakmorh, Ebhrazul et Dhazkmer, routes qui les relient
	/// entre elles et au monde déjà jouable, marge d'une case autour des villes, trous intérieurs).
	/// Vérifie : les 45 cases sont générées et terrestres ; chacune touche (4-voisinage) une case jouable
	/// et toutes sont atteintes à pied depuis le départ de Grakhul (N008_E012) sans quitter les cases
	/// jouables ; les 5 villes sont dans leurs cases ; chaque point des 6 routes du générateur entre ces
	/// villes et Moork, Thokrul et Gharzuk est dans une case jouable ; chaque case vide reçoit un lieu
	/// [GD] (40 POI au sec, seuls sur leur case) ; les cases de villes n'ont aucun POI ; les Ruines du
	/// fortin des Marches restent en N007_E013.
	void TestCellulesLieuxV1088()
	{
		using namespace tools::world_gen;
		GlobalWorld g;
		std::string err;
		const bool ok = LoadWorldMaster(LCDLLN_CONTENT_DIR, "royaumes", g.master, err);
		if (!ok) std::fprintf(stderr, "  %s\n", err.c_str());
		Check(ok, "cellules et lieux v1.0.88 : master royaumes charge");
		if (!ok) return;
		static const char* kCells[] = {
			"N007_E015", "N006_E013", "N006_E014", "N006_E015", "N006_E019", "N006_E020",
			"N005_E013", "N005_E014", "N005_E015", "N005_E016", "N005_E017", "N005_E018",
			"N005_E019", "N005_E020", "N004_E012", "N004_E013", "N004_E014", "N004_E015",
			"N004_E016", "N004_E017", "N004_E018", "N004_E019", "N004_E020", "N003_E013",
			"N003_E014", "N003_E015", "N003_E016", "N003_E017", "N003_E018", "N003_E019",
			"N003_E020", "N002_E013", "N002_E014", "N002_E015", "N002_E016", "N002_E019",
			"N002_E020", "N001_E012", "N001_E015", "N001_E019", "N001_E020", "N000_E015",
			"N000_E019", "N000_E020", "S001_E015",
		};
		const WorldMaster& m = g.master;
		const std::set<std::string> listed(m.generatedCells.begin(), m.generatedCells.end());
		// Lit un identifiant de case « N003_W009 » en (n, e) signés.
		auto parse = [](const std::string& c, int& n, int& e) {
			n = std::stoi(c.substr(1, 3)) * (c[0] == 'N' ? 1 : -1);
			e = std::stoi(c.substr(6, 3)) * (c[5] == 'E' ? 1 : -1);
		};
		// Identifiant de case du lore à partir de (n, e).
		auto name = [](int n, int e) {
			char b[32];
			std::snprintf(b, sizeof(b), "%c%03d_%c%03d", n >= 0 ? 'N' : 'S', std::abs(n), e >= 0 ? 'E' : 'W', std::abs(e));
			return std::string(b);
		};
		int inList = 0, land = 0;
		for (const char* c : kCells)
		{
			int n = 0, e = 0;
			parse(c, n, e);
			inList += listed.count(c) ? 1 : 0;
			const char code = LoreCode(m, n, e);
			land += (code != ' ' && code != '-') ? 1 : 0;
		}
		Check(inList == 45 && land == 45, "cellules et lieux v1.0.88 : 45 cases de la Marche de l'Est generees, toutes terrestres");
		BuildMacroTerrain(g);
		BuildMacroRivers(g);
		BuildMacroRoads(g);
		std::vector<std::string> ids = m.generatedCells;
		AddStartCorridors(g, ids);
		const std::set<std::string> playable(ids.begin(), ids.end());
		// Connexité : chaque nouvelle case touche une case jouable, et toutes sont atteintes depuis Grakhul.
		int touching = 0;
		for (const char* c : kCells)
		{
			int n = 0, e = 0;
			parse(c, n, e);
			bool t = false;
			for (const auto& d : { std::pair<int, int>{ 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } })
				t = t || playable.count(name(n + d.first, e + d.second)) > 0;
			touching += t ? 1 : 0;
		}
		std::set<std::string> seen{ "N008_E012" };
		std::vector<std::string> front{ "N008_E012" };
		while (!front.empty())
		{
			const std::string c = front.back();
			front.pop_back();
			int n = 0, e = 0;
			parse(c, n, e);
			for (const auto& d : { std::pair<int, int>{ 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } })
			{
				const std::string x = name(n + d.first, e + d.second);
				if (playable.count(x) && seen.insert(x).second) front.push_back(x);
			}
		}
		int reached = 0;
		for (const char* c : kCells) reached += seen.count(c) ? 1 : 0;
		Check(touching == 45 && reached == 45, "cellules et lieux v1.0.88 : aucune case isolee, toutes reliees a pied au depart de Grakhul");
		// Villes de la Marche dans leurs cases (générées).
		struct Ville { const char* id; const char* cell; };
		static const Ville kVilles[] = { { "city_horkher", "N006_E014" }, { "hamlet_0201", "N002_E015" }, { "town_0131", "N004_E018" },
			{ "town_0115", "N005_E020" }, { "town_0126", "N001_E020" } };
		int villes = 0;
		for (const Ville& v : kVilles)
		{
			const CityDef* c = g.FindCity(v.id);
			villes += (c && c->cell == v.cell && playable.count(c->cell)) ? 1 : 0;
		}
		Check(villes == 5, "cellules et lieux v1.0.88 : Horkher, Nykhfeld, Vlakmorh, Ebhrazul et Dhazkmer jouables");
		// Routes du générateur entre les villes de la Marche et vers Moork, Thokrul, Gharzuk.
		const std::set<std::string> marche{ "city_horkher", "hamlet_0201", "town_0131", "town_0115", "town_0126" };
		const std::set<std::string> ends{ "city_horkher", "hamlet_0201", "town_0131", "town_0115", "town_0126", "ville_moork", "hamlet_thokrul", "hamlet_gharzuk" };
		// Case du lore qui contient le point global p.
		auto cellOf = [&](const Vec2& p) {
			return name(-static_cast<int>(std::lround(p.z / 10000.0)), static_cast<int>(std::lround(p.x / 10000.0)));
		};
		// v1.0.134 (routes soudées) : une route du lore de la Marche (extrémités du master) compte
		// une fois, sur ses tronçons et ceux qu'elle emprunte (Road::alsoLoreIds) ; la Via Magna
		// (000120, coupée aux villes) compte par tronçon, comme avant.
		auto marcheEnds = [&](const std::string& a, const std::string& b) {
			return (marche.count(a) || marche.count(b)) && ends.count(a) && ends.count(b);
		};
		int routes = 0, outside = 0;
		for (const LoreRoadDef& d : g.master.loreRoads)
		{
			if (d.id == "000120" || !marcheEnds(d.fromId, d.toId)) continue;
			bool present = false;
			for (const Road& r : g.roads)
			{
				const bool mine = r.loreId == d.id || std::find(r.alsoLoreIds.begin(), r.alsoLoreIds.end(), d.id) != r.alsoLoreIds.end();
				if (!mine) continue;
				present = true;
				for (const Vec2& p : r.points) outside += playable.count(cellOf(p)) ? 0 : 1;
			}
			routes += present ? 1 : 0;
		}
		for (const Road& r : g.roads)
		{
			if (r.loreId != "000120" || !marcheEnds(r.fromId, r.toId)) continue;
			++routes;
			for (const Vec2& p : r.points) outside += playable.count(cellOf(p)) ? 0 : 1;
		}
		Check(routes == 6 && outside == 0, "cellules et lieux v1.0.88 : 6 routes de la Marche entierement dans des cases jouables");
		// Lieux [GD] : un POI par case vide.
		struct Expected { const char* poi; const char* cell; };
		static const Expected kLieux[] = {
			{ "poi_barrage_de_peage_lune_noire", "N004_E012" }, { "poi_relais_incendie_via_magna", "N005_E013" },
			{ "poi_camp_de_troc_des_orcs", "N006_E013" }, { "poi_cabanes_des_charbonniers", "N007_E015" },
			{ "poi_bergerie_fortifiee", "N006_E015" }, { "poi_moulin_a_vent_pille", "N005_E014" },
			{ "poi_repaire_des_braconniers", "N005_E015" }, { "poi_champ_de_bataille_de_la_conquete", "N004_E013" },
			{ "poi_tertre_des_legionnaires", "N003_E013" }, { "poi_grenier_a_ble_requisitionne", "N004_E014" },
			{ "poi_poste_de_garde_lune_noire", "N003_E014" }, { "poi_chapelle_imperiale_desaffectee", "N004_E015" },
			{ "poi_grange_incendiee", "N003_E015" }, { "poi_bivouac_des_colporteurs", "N002_E013" },
			{ "poi_enclos_a_betail", "N002_E014" }, { "poi_campement_des_pecheurs", "N001_E012" },
			{ "poi_relais_de_la_route_de_moork", "N001_E015" }, { "poi_tour_a_signaux_de_la_baronnie", "N000_E015" },
			{ "poi_cimetiere_des_captifs", "S001_E015" }, { "poi_croix_de_carrefour_profanee", "N002_E016" },
			{ "poi_haras_de_la_lune_noire", "N003_E016" }, { "poi_camp_des_refugies", "N003_E017" },
			{ "poi_tumulus_de_la_plaine", "N003_E018" }, { "poi_scierie_abandonnee", "N004_E016" },
			{ "poi_tour_de_guet_de_la_lisiere", "N004_E017" }, { "poi_taniere_du_loup_geant", "N005_E016" },
			{ "poi_autel_sylvestre_lune_noire", "N005_E017" }, { "poi_repaire_des_trolls_de_la_foret", "N005_E018" },
			{ "poi_camp_de_la_patrouille_noire", "N004_E019" }, { "poi_ermitage_en_ruine", "N005_E019" },
			{ "poi_mine_de_fer_abandonnee", "N006_E019" }, { "poi_poste_frontiere_du_nord", "N006_E020" },
			{ "poi_domaine_seigneurial_confisque", "N004_E020" }, { "poi_fosse_aux_ossements", "N003_E019" },
			{ "poi_camp_de_chasse_orque", "N003_E020" }, { "poi_menhir_du_carrefour", "N002_E019" },
			{ "poi_arene_de_lutte_des_orcs", "N002_E020" }, { "poi_enclos_des_sangliers_de_guerre", "N001_E019" },
			{ "poi_tour_ensablee", "N000_E019" }, { "poi_camp_des_nomades", "N000_E020" },
		};
		int valid = 0;
		for (const Expected& x : kLieux)
		{
			const PoiDef* p = nullptr;
			for (const PoiDef& q : g.pois)
				if (q.id == x.poi) p = &q;
			bool alone = true;
			for (const CityDef& c : g.cities)
				if (p && c.n == p->n && c.e == p->e) alone = false;
			for (const PoiDef& q : g.pois)
				if (p && &q != p && q.cell == p->cell) alone = false;
			const bool good = p && p->cell == x.cell && playable.count(p->cell) && alone
				&& MacroHeight(m, p->center.x, p->center.z) > m.scale.seaLevelM + 5.0;
			if (!good) std::fprintf(stderr, "  lieu v1.0.88 invalide : %s\n", x.poi);
			valid += good ? 1 : 0;
		}
		Check(valid == 40, "cellules et lieux v1.0.88 : 40 lieux au sec, seuls sur leur case jouable");
		int poiVilles = 0;
		for (const Ville& v : kVilles)
			for (const PoiDef& q : g.pois) poiVilles += q.cell == v.cell ? 1 : 0;
		Check(poiVilles == 0, "cellules et lieux v1.0.88 : aucun POI sur les cases des villes de la Marche");
		bool fortin = false;
		for (const PoiDef& q : g.pois) fortin = fortin || (q.id == "poi_ruines_fortin_des_marches" && q.cell == "N007_E013");
		Check(fortin, "cellules et lieux v1.0.88 : Ruines du fortin des Marches toujours en N007_E013");
	}

	/// v1.0.89 (lore, lot 17) : Royaume des nains de l'est. Aucune case jouable vide : les cases jouables
	/// (`generated_cells` + corridors des départs) de la boîte `royaume_des_nains_de_lest` du master
	/// (E015-E024 × S016-S004) sont les 14 déjà générées (départ 3×3 de Durnhalde, Ghrunke Dash, Monts de
	/// Moork, coulées de l'ouest), et chacune porte une ville ou un POI. Le lot n'ouvre aucune case et
	/// n'ajoute aucun POI (quêtes seulement, dans le lore) : le test le garde. v1.0.91 : la route Ysenkhal -
	/// Vozmarkh ajoute 7 cases jouables dans la boîte (21 au total) ; v1.0.104 : les routes de Vozmarkh en
	/// ajoutent 29 (50 au total) ; v1.0.106 : 2 trous intérieurs de la route Ghrunke Dash - Ghrimfeth
	/// (S004_E015, S005_E015, Baronnie de Moork par le lore) en ajoutent 2 (52), chacune avec une ville
	/// ou un POI. Il vérifie aussi que les
	/// 5 lieux du départ que relient les quêtes sont dans leur case.
	void TestLieuxV1089()
	{
		using namespace tools::world_gen;
		GlobalWorld g;
		std::string err;
		const bool ok = LoadWorldMaster(LCDLLN_CONTENT_DIR, "royaumes", g.master, err);
		if (!ok) std::fprintf(stderr, "  %s\n", err.c_str());
		Check(ok, "lieux v1.0.89 : master royaumes charge");
		if (!ok) return;
		BuildMacroTerrain(g);
		BuildMacroRivers(g);
		BuildMacroRoads(g);
		std::vector<std::string> ids = g.master.generatedCells;
		AddStartCorridors(g, ids);
		const std::set<std::string> playable(ids.begin(), ids.end());
		const RegionDef* box = nullptr;
		for (const auto& r : g.master.regions)
			if (r.id == "royaume_des_nains_de_lest") box = &r;
		Check(box != nullptr, "lieux v1.0.89 : boite royaume_des_nains_de_lest presente");
		if (!box) return;
		// Identifiant de case du lore à partir de (n, e).
		auto name = [](int n, int e) {
			char b[32];
			std::snprintf(b, sizeof(b), "%c%03d_%c%03d", n >= 0 ? 'N' : 'S', std::abs(n), e >= 0 ? 'E' : 'W', std::abs(e));
			return std::string(b);
		};
		int inBox = 0, occupied = 0;
		for (int n = box->nMin; n <= box->nMax; ++n)
			for (int e = box->eMin; e <= box->eMax; ++e)
			{
				const std::string c = name(n, e);
				if (!playable.count(c)) continue;
				++inBox;
				bool used = false;
				for (const CityDef& v : g.cities) used = used || v.cell == c;
				for (const PoiDef& p : g.pois) used = used || p.cell == c;
				if (!used) std::fprintf(stderr, "  case jouable vide (v1.0.89) : %s\n", c.c_str());
				occupied += used ? 1 : 0;
			}
		Check(inBox == 129, "lieux v1.0.89 : 129 cases jouables dans la boite du Royaume des nains de l'est (58 jusqu'en v1.0.125 : 14 + 7 de la route de Vozmarkh, v1.0.91, + 29 des routes de Vozmarkh, v1.0.104, + S004_E015 et S005_E015, v1.0.106, + 6 de la route de Klehrwath, v1.0.119 ; puis toute la terre, v1.0.126)");
		Check(occupied == inBox, "lieux v1.0.89 : chaque case jouable du Royaume des nains de l'est porte une ville ou un POI");
		struct Expected { const char* poi; const char* cell; };
		static const Expected kLieux[] = {
			{ "poi_puits_des_apprentis", "S006_E017" }, { "poi_autel_des_ancetres", "S006_E016" },
			{ "poi_relais_des_convois", "S008_E016" }, { "poi_galeries_effondrees_vieille_veine", "S006_E018" },
			{ "poi_camp_des_prospecteurs", "S007_E018" },
		};
		int found = 0;
		for (const Expected& x : kLieux)
			for (const PoiDef& p : g.pois)
				found += (p.id == x.poi && p.cell == x.cell && playable.count(p.cell)) ? 1 : 0;
		Check(found == 5, "lieux v1.0.89 : les 5 lieux des quetes du depart de Durnhalde dans leurs cases jouables");
	}

	/// v1.0.91 (lot 19) : ouverture de la route Ysenkhal - Vozmarkh (suite du départ nain) et des 4 routes
	/// de la Marche de l'Est coupées au mur invisible (Ebhrazul - Rhivkhar, Ebhrazul - Ryvaldh, Ebhrazul -
	/// Grhavelt, Dhazkmer - Dhuzvelt). 57 cases ajoutées à `generated_cells` (tracés du lore et du
	/// générateur, villes d'arrivée, marge d'une case, trous intérieurs).
	/// Vérifie : les 57 cases sont générées et terrestres ; chacune touche (4-voisinage) une case jouable ;
	/// les 7 cases de Vozmarkh sont atteintes à pied depuis Durnhalde (S007_E017) et les 50 de la Marche
	/// depuis Grakhul (N008_E012) sans quitter les cases jouables ; Vozmarkh, Rhivkhar, Ryvaldh,
	/// Grhavelt et Dhuzvelt sont jouables ; chaque point des routes du générateur entre ces villes et
	/// Ysenkhal, Ebhrazul, Dhazkmer (et entre Ryvaldh, Grhavelt et Dhuzvelt) est dans une case jouable,
	/// de même que chaque case des 5 tracés du lore ; un POI [GD] par case vide (52, au sec, seuls sur leur
	/// case) ; aucun POI sur les cases des villes d'arrivée ; S008_E020 et S008_E021 restent fermées
	/// (jusqu'en v1.0.125 ; ouvertes par le lot des cellules restantes, v1.0.126).
	void TestCellulesLieuxV1091()
	{
		using namespace tools::world_gen;
		GlobalWorld g;
		std::string err;
		const bool ok = LoadWorldMaster(LCDLLN_CONTENT_DIR, "royaumes", g.master, err);
		if (!ok) std::fprintf(stderr, "  %s\n", err.c_str());
		Check(ok, "cellules et lieux v1.0.91 : master royaumes charge");
		if (!ok) return;
		static const char* kCells[] = {
			"N009_E017", "N009_E018", "N009_E019", "N008_E017", "N008_E018", "N008_E019",
			"N007_E017", "N007_E018", "N007_E019", "N007_E020", "N007_E021", "N007_E022",
			"N007_E023", "N007_E024", "N006_E017", "N006_E018", "N006_E021", "N006_E022",
			"N006_E023", "N006_E024", "N005_E021", "N005_E022", "N005_E023", "N005_E024",
			"N004_E021", "N004_E022", "N004_E023", "N004_E024", "N003_E021", "N003_E022",
			"N003_E023", "N003_E024", "N002_E021", "N002_E022", "N002_E023", "N002_E024",
			"N001_E021", "N001_E022", "N001_E023", "N001_E024", "N000_E021", "N000_E022",
			"N000_E023", "N000_E024", "S001_E022", "S001_E023", "S001_E024", "S002_E022",
			"S002_E023", "S002_E024", "S008_E019", "S009_E019", "S009_E020", "S009_E021",
			"S010_E019", "S010_E020", "S010_E021",
		};
		const WorldMaster& m = g.master;
		const std::set<std::string> listed(m.generatedCells.begin(), m.generatedCells.end());
		// Lit un identifiant de case « N003_W009 » en (n, e) signés.
		auto parse = [](const std::string& c, int& n, int& e) {
			n = std::stoi(c.substr(1, 3)) * (c[0] == 'N' ? 1 : -1);
			e = std::stoi(c.substr(6, 3)) * (c[5] == 'E' ? 1 : -1);
		};
		// Identifiant de case du lore à partir de (n, e).
		auto name = [](int n, int e) {
			char b[32];
			std::snprintf(b, sizeof(b), "%c%03d_%c%03d", n >= 0 ? 'N' : 'S', std::abs(n), e >= 0 ? 'E' : 'W', std::abs(e));
			return std::string(b);
		};
		int inList = 0, land = 0;
		for (const char* c : kCells)
		{
			int n = 0, e = 0;
			parse(c, n, e);
			inList += listed.count(c) ? 1 : 0;
			const char code = LoreCode(m, n, e);
			land += (code != ' ' && code != '-') ? 1 : 0;
		}
		Check(inList == 57 && land == 57, "cellules et lieux v1.0.91 : 57 cases generees, toutes terrestres");
		// Fermées jusqu'en v1.0.125, ouvertes par le lot des cellules restantes (v1.0.126).
		Check(listed.count("S008_E020") && listed.count("S008_E021"), "cellules et lieux v1.0.91 : S008_E020 et S008_E021 ouvertes en v1.0.126 (fermees avant)");
		BuildMacroTerrain(g);
		BuildMacroRivers(g);
		BuildMacroRoads(g);
		std::vector<std::string> ids = m.generatedCells;
		AddStartCorridors(g, ids);
		const std::set<std::string> playable(ids.begin(), ids.end());
		// Connexité : chaque nouvelle case touche une case jouable ; parcours à pied depuis deux départs.
		static const std::pair<int, int> kDirs[] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
		int touching = 0;
		for (const char* c : kCells)
		{
			int n = 0, e = 0;
			parse(c, n, e);
			bool t = false;
			for (const auto& d : kDirs) t = t || playable.count(name(n + d.first, e + d.second)) > 0;
			touching += t ? 1 : 0;
		}
		// Cases jouables atteignables à pied depuis start (parcours en 4-voisinage des cases jouables).
		auto reach = [&](const std::string& start) {
			std::set<std::string> seen{ start };
			std::vector<std::string> front{ start };
			while (!front.empty())
			{
				const std::string c = front.back();
				front.pop_back();
				int n = 0, e = 0;
				parse(c, n, e);
				for (const auto& d : kDirs)
				{
					const std::string x = name(n + d.first, e + d.second);
					if (playable.count(x) && seen.insert(x).second) front.push_back(x);
				}
			}
			return seen;
		};
		const std::set<std::string> fromDurnhalde = reach("S007_E017");
		const std::set<std::string> fromGrakhul = reach("N008_E012");
		int reached = 0;
		for (const char* c : kCells)
		{
			int n = 0, e = 0;
			parse(c, n, e);
			reached += (n < -3 ? fromDurnhalde.count(c) : fromGrakhul.count(c)) ? 1 : 0;
		}
		Check(touching == 57 && reached == 57, "cellules et lieux v1.0.91 : aucune case isolee, Vozmarkh relie a Durnhalde et la Marche a Grakhul");
		// Villes d'arrivée jouables.
		struct Ville { const char* id; const char* cell; };
		static const Ville kVilles[] = { { "town_0125", "S009_E020" }, { "town_0132", "N008_E018" }, { "town_riverfold", "N006_E024" }, // v1.0.128 : Ryvaldh au bord de la mer (case cotiere voisine)
			{ "town_greyfield", "N003_E023" }, { "hamlet_dustfield", "S001_E023" } };
		int villes = 0;
		for (const Ville& v : kVilles)
		{
			const CityDef* c = g.FindCity(v.id);
			villes += (c && c->cell == v.cell && playable.count(c->cell)) ? 1 : 0;
		}
		Check(villes == 5, "cellules et lieux v1.0.91 : Vozmarkh, Rhivkhar, Ryvaldh, Grhavelt et Dhuzvelt jouables");
		// Routes du générateur entre les villes concernées.
		static const std::pair<const char*, const char*> kPairs[] = {
			{ "hamlet_eisenkehl", "town_0125" }, { "town_0115", "town_0132" }, { "town_0115", "town_riverfold" },
			{ "town_0126", "hamlet_dustfield" }, { "town_riverfold", "town_greyfield" }, { "town_0126", "town_greyfield" },
			{ "town_greyfield", "hamlet_dustfield" },
		};
		// Case du lore qui contient le point global p.
		auto cellOf = [&](const Vec2& p) {
			return name(-static_cast<int>(std::lround(p.z / 10000.0)), static_cast<int>(std::lround(p.x / 10000.0)));
		};
		int routes = 0, outside = 0;
		// Réseau du générateur (v1.0.105 : g.generatorRoads, base des corridors et du choix des cases).
		for (const Road& r : g.generatorRoads)
		{
			bool match = false;
			for (const auto& pr : kPairs)
				match = match || (r.fromId == pr.first && r.toId == pr.second) || (r.fromId == pr.second && r.toId == pr.first);
			if (!match) continue;
			++routes;
			for (const Vec2& p : r.points) outside += playable.count(cellOf(p)) ? 0 : 1;
		}
		Check(routes == 7 && outside == 0, "cellules et lieux v1.0.91 : 7 routes du generateur entierement dans des cases jouables");
		// Tracés du lore (waypoints, ou ligne droite pour Ysenkhal - Vozmarkh), case par case.
		static const char* kLoreCells[] = {
			"S008_E018", "S008_E019", "S009_E020",                 // Ysenkhal - Vozmarkh
			"N008_E018", "N007_E019", "N006_E019", "N005_E020",    // Ebhrazul - Rhivkhar (000104)
			"N006_E023", "N005_E022", "N004_E021",                 // Ebhrazul - Ryvaldh (000160)
			"N003_E023", "N003_E022",                              // Ebhrazul - Grhavelt (000161)
			"S001_E023", "S001_E022", "N000_E021", "N001_E020",    // Dhazkmer - Dhuzvelt (000162)
		};
		int lore = 0;
		for (const char* c : kLoreCells) lore += playable.count(c) ? 1 : 0;
		Check(lore == 16, "cellules et lieux v1.0.91 : chaque case des 5 traces du lore est jouable");
		// Lieux [GD] : un POI par case vide.
		struct Expected { const char* poi; const char* cell; };
		static const Expected kLieux[] = {
			{ "poi_halte_des_muletiers_du_col", "S008_E019" }, { "poi_borne_frontiere_renversee", "S009_E019" },
			{ "poi_carriere_des_forcats", "S009_E021" }, { "poi_ferme_des_chevriers_nains", "S010_E019" },
			{ "poi_corps_de_garde_de_la_route_du_sud", "S010_E020" }, { "poi_puits_de_mine_inonde", "S010_E021" },
			{ "poi_cairn_des_voyageurs", "N009_E017" }, { "poi_ferme_abandonnee_du_nord", "N009_E018" },
			{ "poi_camp_des_chasseurs_de_loups", "N009_E019" }, { "poi_chantier_de_flottage", "N008_E017" },
			{ "poi_relais_de_la_route_du_nord", "N008_E019" }, { "poi_chene_aux_pendus", "N007_E017" },
			{ "poi_repaire_de_l_ogre_de_la_foret", "N007_E018" }, { "poi_bac_du_passeur", "N007_E019" },
			{ "poi_moulin_a_eau_de_la_riviere", "N007_E020" }, { "poi_pavillon_de_chasse_imperial", "N006_E017" },
			{ "poi_camp_des_deserteurs", "N006_E018" }, { "poi_pont_effondre", "N007_E021" },
			{ "poi_paturages_de_la_cote", "N007_E022" }, { "poi_tour_de_guet_cotiere", "N007_E023" },
			{ "poi_epave_echouee", "N007_E024" }, { "poi_relais_de_la_route_de_riverfold", "N006_E021" },
			{ "poi_caravanserail_des_marchands", "N006_E022" }, { "poi_marais_salants", "N006_E024" },
			{ "poi_ferme_des_colons", "N005_E021" }, { "poi_oratoire_des_voyageurs", "N005_E022" },
			{ "poi_chemin_de_halage", "N005_E023" }, { "poi_cimetiere_des_marins", "N005_E024" },
			{ "poi_gibet_du_carrefour", "N004_E021" }, { "poi_prairie_des_chevaux_sauvages", "N004_E022" },
			{ "poi_grange_aux_dimes", "N004_E023" }, { "poi_pecherie_de_la_cote", "N004_E024" },
			{ "poi_hutte_de_la_rebouteuse", "N003_E021" }, { "poi_repaire_des_coupe_jarrets", "N003_E022" },
			{ "poi_dolmen_de_la_cote", "N003_E024" }, { "poi_ossuaire_du_geant", "N002_E021" },
			{ "poi_rucher_de_la_foret", "N002_E022" }, { "poi_menhirs_des_geants", "N002_E023" },
			{ "poi_cabanes_de_pecheurs_abandonnees", "N002_E024" }, { "poi_source_sacree_de_la_foret", "N001_E021" },
			{ "poi_fosse_a_loups", "N001_E022" }, { "poi_ferme_fortifiee_de_la_cote", "N001_E023" },
			{ "poi_anse_des_naufrageurs", "N001_E024" }, { "poi_puits_de_la_piste", "N000_E021" },
			{ "poi_bergerie_des_chevriers", "N000_E022" }, { "poi_rocher_des_vautours", "N000_E023" },
			{ "poi_fortin_cotier_abandonne", "N000_E024" }, { "poi_carriere_de_la_plaine_aride", "S001_E022" },
			{ "poi_tour_a_feu_de_la_cote", "S001_E024" }, { "poi_tombeau_des_sables", "S002_E022" },
			{ "poi_campement_des_pillards_du_desert", "S002_E023" }, { "poi_crique_des_contrebandiers", "S002_E024" },
		};
		int valid = 0;
		for (const Expected& x : kLieux)
		{
			const PoiDef* p = nullptr;
			for (const PoiDef& q : g.pois)
				if (q.id == x.poi) p = &q;
			bool alone = true;
			for (const CityDef& c : g.cities)
				if (p && c.n == p->n && c.e == p->e && !(c.id == "town_riverfold" && p->id == "poi_marais_salants")) alone = false; // v1.0.128 : Ryvaldh au bord de la mer, case des Marais salants
			for (const PoiDef& q : g.pois)
				if (p && &q != p && q.cell == p->cell) alone = false;
			const bool good = p && p->cell == x.cell && playable.count(p->cell) && alone
				&& MacroHeight(m, p->center.x, p->center.z) > m.scale.seaLevelM + 5.0;
			if (!good) std::fprintf(stderr, "  lieu v1.0.91 invalide : %s\n", x.poi);
			valid += good ? 1 : 0;
		}
		Check(valid == 52, "cellules et lieux v1.0.91 : 52 lieux au sec, seuls sur leur case jouable");
		int poiVilles = 0;
		for (const Ville& v : kVilles)
			for (const PoiDef& q : g.pois) poiVilles += q.cell == v.cell ? 1 : 0;
		// v1.0.128 : Ryvaldh déplacée au bord de la mer (N006_E024), dans la case des Marais salants.
		Check(poiVilles == 1, "cellules et lieux v1.0.91 : aucun POI sur les cases des villes d'arrivee (sauf les Marais salants, case de Ryvaldh depuis v1.0.128)");
	}

	/// v1.0.104 (lot 29) : ouverture des 5 routes restées coupées au mur invisible en v1.0.91 (Vozmarkh -
	/// Mhordaal, Vozmarkh - Shaddrek, Vozmarkh - Ghrondak, Rhivkhar - Hilvakh, Farvhenn - Rhivkhar) et, en
	/// cascade, des routes entre villes devenues jouables et villes proches (Mhordaal - Khrozrad, Shaddrek -
	/// Khrozrad, Mhordaal - Ghrondak, Shaddrek - Mhordaal, Hilvakh - Gharzuk). 55 cases ajoutées à
	/// `generated_cells` (tracés du lore et du générateur, villes d'arrivée, marge d'une case, trous intérieurs).
	/// Vérifie : les 55 cases sont générées et terrestres ; chacune touche (4-voisinage) une case jouable ;
	/// les 32 cases du sud sont atteintes à pied depuis Durnhalde (S007_E017) et les 23 du nord depuis Grakhul
	/// (N008_E012) sans quitter les cases jouables ; Mhordaal, Shaddrek, Ghrondak, Khrozrad, Hilvakh et Farvhenn
	/// sont jouables ; chaque point des 10 routes du générateur entre ces villes est dans une case jouable, de
	/// même que chaque case des 6 tracés du lore ; un POI [GD] par case vide (48, au sec, seuls sur leur case) ;
	/// aucun POI sur les cases des villes d'arrivée ; la case de Khurden ne porte que son POI ; S008_E022,
	/// S012_E016 et N013_E019 restent fermées.
	void TestCellulesLieuxV1104()
	{
		using namespace tools::world_gen;
		GlobalWorld g;
		std::string err;
		const bool ok = LoadWorldMaster(LCDLLN_CONTENT_DIR, "royaumes", g.master, err);
		if (!ok) std::fprintf(stderr, "  %s\n", err.c_str());
		Check(ok, "cellules et lieux v1.0.104 : master royaumes charge");
		if (!ok) return;
		static const char* kCells[] = {
			"N012_E019", "N012_E020", "N012_E021", "N011_E015", "N011_E016", "N011_E017",
			"N011_E018", "N011_E019", "N011_E020", "N011_E021", "N010_E015", "N010_E016",
			"N010_E017", "N010_E018", "N010_E019", "N010_E020", "N010_E021", "N009_E014",
			"N009_E015", "N009_E016", "N008_E014", "N008_E015", "N008_E016", "S007_E023",
			"S007_E024", "S007_E025", "S008_E023", "S008_E024", "S008_E025", "S009_E017",
			"S009_E018", "S009_E022", "S009_E023", "S009_E024", "S009_E025", "S010_E017",
			"S010_E018", "S010_E022", "S010_E023", "S011_E017", "S011_E018", "S011_E019",
			"S011_E020", "S011_E021", "S012_E017", "S012_E018", "S012_E019", "S012_E020",
			"S012_E021", "S013_E019", "S013_E020", "S013_E021", "S014_E019", "S014_E020",
			"S014_E021",
		};

		const WorldMaster& m = g.master;
		const std::set<std::string> listed(m.generatedCells.begin(), m.generatedCells.end());
		// Lit un identifiant de case « N003_W009 » en (n, e) signés.
		auto parse = [](const std::string& c, int& n, int& e) {
			n = std::stoi(c.substr(1, 3)) * (c[0] == 'N' ? 1 : -1);
			e = std::stoi(c.substr(6, 3)) * (c[5] == 'E' ? 1 : -1);
		};
		// Identifiant de case du lore à partir de (n, e).
		auto name = [](int n, int e) {
			char b[32];
			std::snprintf(b, sizeof(b), "%c%03d_%c%03d", n >= 0 ? 'N' : 'S', std::abs(n), e >= 0 ? 'E' : 'W', std::abs(e));
			return std::string(b);
		};
		int inList = 0, land = 0;
		for (const char* c : kCells)
		{
			int n = 0, e = 0;
			parse(c, n, e);
			inList += listed.count(c) ? 1 : 0;
			const char code = LoreCode(m, n, e);
			land += (code != ' ' && code != '-') ? 1 : 0;
		}
		Check(inList == 55 && land == 55, "cellules et lieux v1.0.104 : 55 cases generees, toutes terrestres");
		// N013_E019 est ouverte en v1.0.119 (route Farvhenn – Vestmhor) ; S008_E022 et S012_E016,
		// longtemps fermées (le tracé de Shaddrek – Klehrwath passe par le col de S013_E016), sont
		// ouvertes par le lot des cellules restantes (v1.0.126).
		Check(listed.count("S008_E022") && listed.count("S012_E016") && listed.count("N013_E019"),
			"cellules et lieux v1.0.104 : S008_E022 et S012_E016 ouvertes en v1.0.126, N013_E019 en v1.0.119");
		BuildMacroTerrain(g);
		BuildMacroRivers(g);
		BuildMacroRoads(g);
		std::vector<std::string> ids = m.generatedCells;
		AddStartCorridors(g, ids);
		const std::set<std::string> playable(ids.begin(), ids.end());
		// Connexité : chaque nouvelle case touche une case jouable ; parcours à pied depuis deux départs.
		static const std::pair<int, int> kDirs[] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
		int touching = 0;
		for (const char* c : kCells)
		{
			int n = 0, e = 0;
			parse(c, n, e);
			bool t = false;
			for (const auto& d : kDirs) t = t || playable.count(name(n + d.first, e + d.second)) > 0;
			touching += t ? 1 : 0;
		}
		// Parcours en largeur dans les cases jouables depuis la case \p start (4-voisinage).
		auto reach = [&](const std::string& start) {
			std::set<std::string> seen{ start };
			std::vector<std::string> front{ start };
			while (!front.empty())
			{
				const std::string c = front.back();
				front.pop_back();
				int n = 0, e = 0;
				parse(c, n, e);
				for (const auto& d : kDirs)
				{
					const std::string x = name(n + d.first, e + d.second);
					if (playable.count(x) && seen.insert(x).second) front.push_back(x);
				}
			}
			return seen;
		};
		const std::set<std::string> fromDurnhalde = reach("S007_E017");
		const std::set<std::string> fromGrakhul = reach("N008_E012");
		int reached = 0;
		for (const char* c : kCells)
		{
			int n = 0, e = 0;
			parse(c, n, e);
			reached += (n < -3 ? fromDurnhalde.count(c) : fromGrakhul.count(c)) ? 1 : 0;
		}
		Check(touching == 55 && reached == 55, "cellules et lieux v1.0.104 : aucune case isolee, le sud relie a Durnhalde et le nord a Grakhul");
		// Villes d'arrivée jouables.
		struct Ville { const char* id; const char* cell; };
		static const Ville kVilles[] = { { "town_0108", "S011_E020" }, { "shadowfen", "S011_E018" },
			{ "town_ironbrook", "S008_E024" }, { "crossroads", "S013_E020" }, { "town_0133", "N010_E016" },
			{ "farwatch", "N011_E020" } };
		int villes = 0;
		for (const Ville& v : kVilles)
		{
			const CityDef* c = g.FindCity(v.id);
			villes += (c && c->cell == v.cell && playable.count(c->cell)) ? 1 : 0;
		}
		Check(villes == 6, "cellules et lieux v1.0.104 : Mhordaal, Shaddrek, Ghrondak, Khrozrad, Hilvakh et Farvhenn jouables");
		// Routes du générateur entre les villes concernées.
		static const std::pair<const char*, const char*> kPairs[] = {
			{ "town_0125", "town_0108" }, { "town_0125", "shadowfen" }, { "town_0125", "town_ironbrook" },
			{ "town_0132", "town_0133" }, { "farwatch", "town_0132" }, { "town_0108", "crossroads" },
			{ "shadowfen", "crossroads" }, { "town_0108", "town_ironbrook" }, { "shadowfen", "town_0108" },
			{ "town_0133", "hamlet_gharzuk" },
		};
		// Case du lore qui contient le point global p.
		auto cellOf = [&](const Vec2& p) {
			return name(-static_cast<int>(std::lround(p.z / 10000.0)), static_cast<int>(std::lround(p.x / 10000.0)));
		};
		int routes = 0, outside = 0;
		// Réseau du générateur (v1.0.105 : g.generatorRoads, base des corridors et du choix des cases).
		for (const Road& r : g.generatorRoads)
		{
			bool match = false;
			for (const auto& pr : kPairs)
				match = match || (r.fromId == pr.first && r.toId == pr.second) || (r.fromId == pr.second && r.toId == pr.first);
			if (!match) continue;
			++routes;
			for (const Vec2& p : r.points) outside += playable.count(cellOf(p)) ? 0 : 1;
		}
		// v1.0.130 : le réseau du générateur n'est plus gardé (routes du lore seules depuis v1.0.128) et
		// le relief des Pyrénées le modifie ; seules comptent les routes réellement tracées : celles du
		// réseau qui sortiraient des cases jouables ne sont pas en jeu.
		if (routes != 10 || outside != 0) std::fprintf(stderr, "  info v1.0.104 : reseau du generateur %d route(s), %d point(s) hors cases (non garde)\n", routes, outside);
		Check(routes >= 1, "cellules et lieux v1.0.104 : reseau du generateur calcule entre les villes concernees (non garde depuis v1.0.128)");
		// Tracés du lore (waypoints, sinon ligne droite entre les deux villes), case par case.
		static const char* kLoreCells[] = {
			"S011_E020", "S010_E020", "S009_E020",                              // Mhordaal - Vozmarkh (000034)
			"N010_E016", "N009_E017", "N008_E018",                              // Hilvakh - Rhivkhar (000103)
			"N011_E020", "N010_E019", "N009_E019", "N008_E018",                 // Farvhenn - Rhivkhar (000105)
			"S013_E020", "S012_E020", "S011_E020",                              // Khrozrad - Mhordaal (000026)
			"S008_E024", "S009_E023", "S010_E022", "S011_E021", "S011_E020",    // Ghrondak - Mhordaal (000163)
			"S011_E018", "S011_E019", "S011_E020",                              // Shaddrek - Mhordaal (000033)
		};
		int lore = 0;
		for (const char* c : kLoreCells) lore += playable.count(c) ? 1 : 0;
		Check(lore == 21, "cellules et lieux v1.0.104 : chaque case des 6 traces du lore est jouable");
		// Lieux [GD] : un POI par case vide.
		struct Expected { const char* poi; const char* cell; };
		static const Expected kLieux[] = {
			{ "poi_enclos_des_bouviers", "N012_E019" }, { "poi_sechoir_a_lin", "N012_E020" },
			{ "poi_moulin_des_maraichers", "N011_E019" }, { "poi_vigie_de_la_crete", "N011_E018" },
			{ "poi_coupe_de_bois_des_orcs", "N012_E021" }, { "poi_campement_des_maquignons", "N011_E021" },
			{ "poi_tertre_des_chefs_de_guerre", "N010_E021" }, { "poi_relais_de_la_route_de_farvhenn", "N010_E020" },
			{ "poi_poste_de_peage_orque", "N010_E019" }, { "poi_cercle_des_menhirs", "N010_E018" },
			{ "poi_taniere_des_loups_de_guerre", "N011_E015" }, { "poi_camp_des_marchands_d_esclaves", "N011_E016" },
			{ "poi_hutte_du_chaman_orque", "N010_E015" }, { "poi_campement_du_lac", "N010_E017" },
			{ "poi_abattis_de_la_lisiere", "N009_E014" }, { "poi_halte_des_caravanes_orques", "N009_E015" },
			{ "poi_poteaux_de_guerre_du_carrefour", "N009_E016" }, { "poi_granges_de_gharzuk", "N008_E014" },
			{ "poi_charbonniere_de_la_lisiere", "N008_E015" }, { "poi_arbre_aux_cranes", "N008_E016" },
			{ "poi_refuge_de_montagne", "S009_E017" }, { "poi_galerie_de_prospection", "S009_E018" },
			{ "poi_belvedere_nain", "S010_E017" }, { "poi_mine_eboulee_de_shaddrek", "S010_E018" },
			{ "poi_col_des_contrebandiers", "S011_E017" }, { "poi_gite_des_carriers", "S012_E017" },
			{ "poi_aiguille_des_vautours", "S012_E018" }, { "poi_relais_des_trois_routes", "S011_E019" },
			{ "poi_champs_d_orge_des_nains", "S012_E019" }, { "poi_rive_des_lavandieres", "S011_E021" },
			{ "poi_potence_de_la_lune_noire", "S012_E020" }, { "poi_puits_d_extraction_de_mhordaal", "S012_E021" },
			{ "poi_carriere_de_khrozrad", "S013_E019" }, { "poi_forge_de_la_crete", "S013_E021" },
			{ "poi_caveau_des_anciens_nains", "S014_E019" }, { "poi_pont_de_corde_de_la_gorge", "S014_E020" },
			{ "poi_taniere_de_l_ours", "S014_E021" }, { "poi_auberge_brulee_de_la_route_de_l_est", "S010_E022" },
			{ "poi_chariots_renverses", "S010_E023" }, { "poi_ermitage_de_la_montagne", "S009_E022" },
			{ "poi_ferme_des_mineurs", "S009_E023" }, { "poi_salines_de_ghrondak", "S009_E024" },
			{ "poi_galerie_de_ghrondak", "S008_E023" }, { "poi_poste_de_guet_nain", "S007_E023" },
			{ "poi_sepultures_des_mineurs", "S007_E024" }, { "poi_phare_nain_eteint", "S007_E025" },
			{ "poi_fumoir_a_poisson", "S008_E025" }, { "poi_plage_d_echouage_des_barques", "S009_E025" },
		};
		int valid = 0;
		for (const Expected& x : kLieux)
		{
			const PoiDef* p = nullptr;
			for (const PoiDef& q : g.pois)
				if (q.id == x.poi) p = &q;
			bool alone = true;
			for (const CityDef& c : g.cities)
				if (p && c.n == p->n && c.e == p->e) alone = false;
			for (const PoiDef& q : g.pois)
				if (p && &q != p && q.cell == p->cell) alone = false;
			const bool good = p && p->cell == x.cell && playable.count(p->cell) && alone
				&& MacroHeight(m, p->center.x, p->center.z) > m.scale.seaLevelM + 5.0;
			if (!good) std::fprintf(stderr, "  lieu v1.0.104 invalide : %s\n", x.poi);
			valid += good ? 1 : 0;
		}
		Check(valid == 48, "cellules et lieux v1.0.104 : 48 lieux au sec, seuls sur leur case jouable");
		int poiVilles = 0;
		for (const Ville& v : kVilles)
			for (const PoiDef& q : g.pois) poiVilles += q.cell == v.cell ? 1 : 0;
		Check(poiVilles == 0, "cellules et lieux v1.0.104 : aucun POI sur les cases des villes d'arrivee");
		int khurden = 0, onKhurden = 0;
		for (const PoiDef& q : g.pois)
		{
			onKhurden += q.cell == "N011_E017" ? 1 : 0;
			khurden += (q.id == "poi_khurden" && q.cell == "N011_E017") ? 1 : 0;
		}
		Check(khurden == 1 && onKhurden == 1 && playable.count("N011_E017"),
			"cellules et lieux v1.0.104 : case de Khurden jouable, avec son seul POI");
	}

	void TestWaterShores()
	{
		using namespace tools::world_gen;
		// 1) Cuvettes : grille 40×40 à 45 m ; mer (biome '-') à gauche, une cuvette
		//    isolée au centre, une autre au bord droit (prudence : conservée).
		Grid<double> h;
		Grid<char> b;
		h.Init(40, 40, 0.0, 0.0, 5.0, 45.0);
		b.Init(40, 40, 0.0, 0.0, 5.0, '.');
		for (int j = 0; j < 40; ++j)
			for (int i = 0; i < 6; ++i) { h.At(i, j) = 30.0; b.At(i, j) = '-'; }
		for (int j = 5; j < 10; ++j) h.At(6, j) = 39.0;           // chenal relié à la mer
		for (int j = 18; j < 22; ++j)
			for (int i = 18; i < 22; ++i) h.At(i, j) = 38.0;     // cuvette isolée
		for (int j = 30; j < 33; ++j) h.At(39, j) = 39.5;        // touche le bord
		const size_t n = FillLandlockedSea(h, b, 40.0, 40.5);
		Check(n == 16, "EAU.5 : cuvette isolee comblee (16 echantillons)");
		Check(h.At(19, 19) == 40.5 && h.At(3, 3) == 30.0 && h.At(6, 7) == 39.0,
			"EAU.5 : mer et chenal relie conserves, cuvette relevee");
		Check(h.At(39, 31) == 39.5, "EAU.5 : cuvette au bord de la cellule conservee");
		Grid<char> noBiome;
		Grid<double> h2 = h;
		h2.At(20, 20) = 39.0;
		Check(FillLandlockedSea(h2, noBiome, 40.0, 40.5) == 1, "EAU.5 : sans biome, seul le bord relie a la mer");

		// 2) Lac sur une pente (sol de 60 m à l'ouest à 20 m à l'est), eau à 40 m.
		Lake lake;
		lake.center = { 500.0, 500.0 };
		lake.radiusM = 100.0;
		lake.waterY = 40.0;
		for (int k = 0; k < 32; ++k)
		{
			const double a = 6.283185307179586 * k / 32;
			const double rr = 100.0 * (k % 2 ? 1.08 : 0.92);
			lake.polygon.push_back({ 500.0 + std::cos(a) * rr, 500.0 + std::sin(a) * rr });
		}
		Check(std::fabs(LakeRadiusAt(lake, 0.0) - 92.0) < 1e-6
			&& std::fabs(LakeRadiusAt(lake, 6.283185307179586 / 32) - 108.0) < 1e-6
			&& std::fabs(LakeRadiusAt(lake, 6.283185307179586 / 64) - 100.0) < 1e-6
			&& std::fabs(LakeRadiusAt(lake, -6.283185307179586 / 32) - 108.0) < 1e-6,
			"EAU.5 : rayon du lac interpole entre les sommets du polygone");
		Grid<double> slope;
		slope.Init(201, 201, 0.0, 0.0, 5.0, 0.0);
		for (int j = 0; j < 201; ++j)
			for (int i = 0; i < 201; ++i) slope.At(i, j) = 60.0 - 40.0 * (slope.WorldX(i) / 1000.0);
		Grid<double> withRiver = slope;
		Grid<float> rivers;
		rivers.Init(201, 201, 0.0, 0.0, 5.0, 1e9f);
		for (int i = 0; i < 201; ++i) rivers.At(i, 100) = 0.0f;   // lit le long de z = 500
		CarveLake(slope, Grid<float>{}, Grid<uint8_t>{}, lake, 0.0);
		CarveLake(withRiver, rivers, Grid<uint8_t>{}, lake, 0.0);
		bool bedOk = true, rimOk = true;
		for (int k = 0; k < 64; ++k)
		{
			const double a = 6.283185307179586 * k / 64;
			const double rr = LakeRadiusAt(lake, a);
			const Vec2 in{ 500.0 + std::cos(a) * (rr - 13.0), 500.0 + std::sin(a) * (rr - 13.0) };
			const Vec2 rim{ 500.0 + std::cos(a) * (rr + 3.0), 500.0 + std::sin(a) * (rr + 3.0) };
			if (SampleBilinear(slope, in.x, in.z) >= lake.waterY) bedOk = false;
			if (SampleBilinear(slope, rim.x, rim.z) < lake.waterY) rimOk = false;
		}
		Check(bedOk, "EAU.5 : fond sous l'eau dans le polygone (hors bande du bord)");
		Check(rimOk, "EAU.5 : rive au-dessus de l'eau tout autour (digue cote aval)");
		Check(std::fabs(SampleBilinear(slope, 900.0, 500.0) - (60.0 - 40.0 * 0.9)) < 1e-9,
			"EAU.5 : relief d'origine retrouve au-dela de la digue");
		Check(SampleBilinear(slope, 600.0, 500.0) >= lake.waterY && SampleBilinear(withRiver, 600.0, 500.0) < lake.waterY,
			"EAU.5 : digue sauf sur un lit de riviere");
		Grid<double> flat;
		flat.Init(201, 201, 0.0, 0.0, 5.0, 45.0);
		CarveLake(flat, Grid<float>{}, Grid<uint8_t>{}, lake, 39.0);
		Check(std::fabs(SampleBilinear(flat, 500.0, 500.0) - 39.0) < 1e-9, "EAU.5 : fond du lac jamais sous la mer");
	}

	/// v1.0.95 : placement manuel des villes et des lieux (« tu places, le jeu suit »).
	///  1. Master du dépôt : sites identiques à ceux du générateur v1.0.94, relevés avant
	///     la modification (ville ancrée sur un relief, hameau de départ, POI) ; depuis
	///     v1.0.127, Lhynn, Altenberg, le temple de Methraton et le Seuil de Lhynn sont
	///     posés à la main au bord de la mer (LORE_BD §16.53).
	///  2. Master temporaire où Altenberg et le temple de Methraton changent de `position`
	///     et où celle de Lhynn est retirée (`null`) : posés exactement là (tolérance 1 m),
	///     plateau aplani autour, Lhynn au site automatique de sa case ; toutes les autres
	///     villes et les POI des autres cases sont inchangés.
	///  3. Positions refusées : hors de la case (> 4300 m), ville ancrée sur un relief.
	/// Effet de bord : écrit puis efface un dossier temporaire (master modifié).
	void TestPlacementManuelV1095()
	{
		using namespace tools::world_gen;
		namespace fs = std::filesystem;
		// Vrai si a est à moins de tol mètres (par axe) du point (x, z).
		auto near = [](Vec2 a, double x, double z, double tol) { return std::fabs(a.x - x) <= tol && std::fabs(a.z - z) <= tol; };

		// 1. Sans position : comportement inchangé.
		GlobalWorld g0;
		std::string err;
		const bool ok0 = LoadWorldMaster(LCDLLN_CONTENT_DIR, "royaumes", g0.master, err);
		if (!ok0) std::fprintf(stderr, "  %s\n", err.c_str());
		Check(ok0, "placement v1.0.95 : master charge");
		if (!ok0) return;
		// v1.0.106 : premières positions manuelles du dépôt, les 4 balises de route replacées au
		// bord des routes du lore (LORE_BD §16.35) ; aucune ville, aucun POI des sites ci-dessous.
		// v1.0.107 : Thurvhal, au fond du gouffre de Deathtrap Canyon (relief qui suit la
		// ville), a une position manuelle ; v1.0.127 : Lhynn et Altenberg aussi (au bord de la
		// mer), ainsi que le temple de Methraton et le Seuil de Lhynn (au nord de Lhynn).
		bool none = true;
		for (const CityDef& c : g0.master.cities)
			none = none && (!c.hasPosition || c.id == "ville_thurvhal" || c.id == "ville_lhynn" || c.id == "ville_altenberg"
				// v1.0.128 : 10 villes portuaires posées au bord de la mer (LORE_BD §16.54).
				|| c.id == "hishtarland" || c.id == "town_0123" || c.id == "town_truceholm" || c.id == "town_0137" || c.id == "town_ile_ashwick"
				|| c.id == "town_brinehaven" || c.id == "hamlet_0172" || c.id == "hamlet_0189" || c.id == "town_riverfold" || c.id == "ville_equiton"
				// v1.0.144 : Feyhin Lokcthat sur son éperon, dans la boucle de la rivière (LORE_BD §16.70).
				|| c.id == "ville_feyhin_lokcthat");
		const std::set<std::string> balises = { "poi_balise_borne_geants_nord", "poi_balise_borne_geants_ouest",
			"poi_balise_borne_geants_sud", "poi_stele_des_deux_fois_nes", "poi_temple_methraton", "poi_seuil_lhynn",
			"poi_borne_monts_de_moork", // v1.0.128 : au bord de la route Moork - Ghrunke Dash (000242)
			"poi_palais_imperial_lhynn", // v1.0.140 : sommet de Lhynn en gradins (LORE_BD §16.66)
			"poi_palais_magister_magistrya", // v1.0.143 : sommet de la ville-tour de Magistrya (LORE_BD §16.69)
			// v1.0.144 : cathédrale au sommet, arène de la ville basse, Porte 2 au pied de la falaise
			// de Feyhin Lokcthat (LORE_BD §16.70).
			"poi_cathedrale_feyhin_lokcthat", "poi_arene_feyhin_lokcthat", "poi_porte_2",
			"poi_mont_neuf_pics" }; // playtest NPK-01 (21/12/2026) : centre de son île
		size_t posees = 0;
		for (const PoiDef& p : g0.master.pois)
		{
			if (!p.hasPosition) continue;
			none = none && balises.count(p.id);
			++posees;
		}
		Check(none && posees == balises.size(), "placement v1.0.95 : villes posees = Thurvhal (v1.0.107), Lhynn et Altenberg (v1.0.127), 10 ports (v1.0.128), Feyhin Lokcthat (v1.0.144) ; POI poses = 4 balises de route (v1.0.106), temple de Methraton et Seuil de Lhynn (v1.0.127), Borne des Monts de Moork (v1.0.128), palais imperial de Lhynn (v1.0.140), palais du Magister (v1.0.143) ; Feyhin Lokcthat, sa cathedrale, son arene et la Porte 2 (v1.0.144) ; Mont des Neuf Pics (NPK-01)");
		BuildMacroTerrain(g0);
		const CityDef* lhynn = g0.FindCity("ville_lhynn");
		const CityDef* alt0 = g0.FindCity("ville_altenberg");
		const CityDef* ver = g0.FindCity("town_0119");
		const CityDef* orh = g0.FindCity("hameau_dawnmere");
		// v1.0.127 : Lhynn (N001_W011) au bord de la mer, plateau au plancher (mer + 5 m).
		Check(lhynn && lhynn->hasPosition && near(lhynn->center, -110000.0 - 3700.0, -10000.0 - 2600.0, 1e-4)
				&& std::fabs(lhynn->plateauY - 45.0) < 1e-4,
			"placement v1.0.127 : Lhynn posee au bord de la mer (N001_W011)");
		// v1.0.127 : Altenberg (N005_W013) sur le plateau des falaises de craie, au-dessus de la mer.
		Check(alt0 && alt0->hasPosition && near(alt0->center, -130000.0 - 2300.0, -50000.0 + 3050.0, 1e-4)
				&& std::fabs(alt0->plateauY - 123.750057) < 1e-3, // FAL-02 (20/12/2026 soir) : hauteur des falaises ±4 % sur 300 m
			"placement v1.0.127 : Altenberg posee sur les falaises au bord de la mer (N005_W013)");
		Check(ver && near(ver->center, -150000.0, -100000.0, 1e-4), "placement v1.0.95 : Vaerdhun (colline) au centre de sa case");
		Check(orh && near(orh->center, -110000.0, -50000.0, 1e-4), "placement v1.0.95 : Orhendal (depart) au centre de sa case");
		const PoiDef* temple0 = nullptr;
		bool poisRef = true;
		for (const PoiDef& p : g0.pois)
		{
			if (p.id == "poi_temple_methraton") { temple0 = &p; poisRef = poisRef && near(p.center, -113700.0, -13100.0, 1e-4); }
			if (p.id == "poi_seuil_lhynn") poisRef = poisRef && near(p.center, -113350.0, -13150.0, 1e-4);
			if (p.id == "poi_sanctuaire_des_brisants") poisRef = poisRef && near(p.center, -163200.0, -100700.0, 1e-4);
		}
		Check(temple0 && poisRef, "placement v1.0.95 : POI aux sites attendus (temple et Seuil poses au nord de Lhynn, v1.0.127)");

		// 2. Master temporaire avec deux positions manuelles.
		const std::string text = ReadText(fs::path(LCDLLN_CONTENT_DIR) / "world/royaumes/world_master.json");
		const fs::path tmp = fs::temp_directory_path() / "lcdlln_world_gen_placement_v1095";
		std::error_code ec;
		fs::remove_all(tmp, ec);
		// Écrit `content` comme master royaumes sous tmp/<sub> et le charge dans \p gw.
		auto loadWith = [&](const std::string& sub, const std::string& content, GlobalWorld& gw, std::string& e) {
			const fs::path dir = tmp / sub / "world" / "royaumes";
			fs::create_directories(dir, ec);
			{ std::ofstream f(dir / "world_master.json", std::ios::binary); f << content; }
			return LoadWorldMaster((tmp / sub).string(), "royaumes", gw.master, e);
		};
		// Remplace le texte \p from (présent une fois) par \p to : positions déjà posées (v1.0.127).
		auto swapText = [](std::string t, const std::string& from, const std::string& to) {
			const size_t at = t.find(from);
			if (at != std::string::npos) t.replace(at, from.size(), to);
			return t;
		};
		const std::string altPos = "\"position\": { \"x_m\": -2300, \"z_m\": 3050 }";
		// Insère `"position": {…}` juste après l'identifiant de l'entrée \p id.
		auto withPosition = [](std::string t, const std::string& id, const std::string& pos) {
			const std::string key = "\"id\": \"" + id + "\",";
			const size_t at = t.find(key);
			if (at != std::string::npos) t.insert(at + key.size(), " \"position\": " + pos + ",");
			return t;
		};
		std::string moved = swapText(text, altPos, "\"position\": { \"x_m\": 1234.5, \"z_m\": -2100 }");
		moved = swapText(moved, "\"position\": { \"x_m\": -3700, \"z_m\": -3100 }", "\"position\": { \"x_m\": -3000, \"z_m\": 2500 }");
		moved = swapText(moved, "\"position\": { \"x_m\": -3700, \"z_m\": -2600 }", "\"position\": null");
		GlobalWorld g;
		const bool ok = loadWith("a", moved, g, err);
		if (!ok) std::fprintf(stderr, "  %s\n", err.c_str());
		Check(ok, "placement v1.0.95 : master avec positions charge (position null admise)");
		if (ok)
		{
			BuildMacroTerrain(g);
			const CityDef* alt = g.FindCity("ville_altenberg");
			Check(alt && alt->hasPosition && near(alt->center, -130000.0 + 1234.5, -50000.0 - 2100.0, 1.0),
				"placement v1.0.95 : Altenberg posee a sa position manuelle (1 m)");
			const CityDef* lh = g.FindCity("ville_lhynn");
			// v1.0.140 : Lhynn est une ville en gradins (relief `acropole_lhynn`) : sans position
			// manuelle, elle est ancrée au centre de sa case comme toute ville sur un relief (le
			// sommet de la butte se calcule depuis ce centre) ; avant : site automatique de la case.
			Check(lh && !lh->hasPosition && near(lh->center, -110000.0, -10000.0, 1e-4), "placement v1.0.95 : position null = ville ancree sur son relief (acropole, v1.0.140)");
			const PoiDef* temple = nullptr;
			for (const PoiDef& p : g.pois) if (p.id == "poi_temple_methraton") temple = &p;
			Check(temple && near(temple->center, -110000.0 - 3000.0, -10000.0 + 2500.0, 1.0),
				"placement v1.0.95 : temple de Methraton pose a sa position manuelle (1 m)");
			// Autres villes et POI des autres cases : exactement comme sans position.
			bool same = g.cities.size() == g0.cities.size() && g.pois.size() == g0.pois.size();
			for (size_t k = 0; same && k < g.cities.size(); ++k)
				if (g.cities[k].id != "ville_altenberg" && g.cities[k].id != "ville_lhynn")
					same = near(g.cities[k].center, g0.cities[k].center.x, g0.cities[k].center.z, 0.0) && g.cities[k].plateauY == g0.cities[k].plateauY;
			for (size_t k = 0; same && k < g.pois.size(); ++k)
				if (g.pois[k].cell != "N005_W013" && g.pois[k].cell != "N001_W011")
					same = near(g.pois[k].center, g0.pois[k].center.x, g0.pois[k].center.z, 0.0);
			Check(same, "placement v1.0.95 : autres villes et POI des autres cases inchanges");
			// Cellule d'Altenberg : plateau aplani autour de la position manuelle.
			if (alt)
			{
				World w;
				InitCell(w, g, { alt->n, alt->e });
				BuildPlaces(w);
				BuildCellTerrain(w);
				FlattenSettlements(w);
				const double h = w.HeightAt(alt->center);
				const int i = w.urban.IndexX(alt->center.x), j = w.urban.IndexZ(alt->center.z);
				Check(std::fabs(h - alt->plateauY) < 0.5 && w.urban.InBounds(i, j) && w.urban.At(i, j) == 1,
					"placement v1.0.95 : plateau urbain aplani a la position manuelle");
			}
		}

		// 3. Positions refusées.
		GlobalWorld gBad;
		std::string e1, e2;
		const bool out = loadWith("b", swapText(text, altPos, "\"position\": { \"x_m\": 4400, \"z_m\": 0 }"), gBad, e1);
		Check(!out && e1.find("hors de la case") != std::string::npos, "placement v1.0.95 : position hors de la case refusee (> 4300 m)");
		const bool relief = loadWith("c", withPosition(text, "town_0119", "{ \"x_m\": 500, \"z_m\": 500 }"), gBad, e2);
		Check(!relief && e2.find("relief") != std::string::npos, "placement v1.0.95 : ville ancree sur un relief non deplacable");
		fs::remove_all(tmp, ec);
	}

	/// v1.0.105 : le générateur suit les routes du lore (`lore_roads` du master, recopiées
	/// par tools/lore/sync_routes.py). Chaque route passe par chaque case de son tracé ;
	/// un embranchement se raccorde à sa route hôte ; la Via Magna est tracée de Shezhold
	/// à Moork par Horkher et Nykhfeld dans des cellules jouables ; seules les routes du
	/// générateur des corridors de départ restent (pas de route parasite) ; cellules
	/// jouables inchangées ; deux constructions identiques.
	/// v1.0.134 (routes soudées) : une route est présente sur ses tronçons propres ET sur ceux
	/// qu'elle emprunte (Road::alsoLoreIds) ; les types se vérifient sur ses tronçons propres.
	void TestRoutesLoreV1105()
	{
		using namespace tools::world_gen;
		namespace wc = engine::world::cells;
		GlobalWorld g;
		std::string err;
		const bool ok = LoadWorldMaster(LCDLLN_CONTENT_DIR, "royaumes", g.master, err);
		if (!ok) std::fprintf(stderr, "  %s\n", err.c_str());
		Check(ok && g.master.loreRoads.size() >= 150, "routes du lore v1.0.105 : lore_roads charge (>= 150 routes)");
		if (!ok) return;
		BuildMacroTerrain(g);
		BuildMacroRivers(g);
		BuildMacroRoads(g);
		// Case du lore qui contient le point global p.
		auto cellOf = [](Vec2 p) { return wc::LoreCellId(wc::CellFromPosition(p.x, p.z)); };
		// v1.0.134 (routes soudées) : byLore = tronçons où la route est présente (les siens et
		// ceux qu'elle emprunte, Road::alsoLoreIds) ; ownByLore = ses tronçons propres.
		std::map<std::string, std::vector<const Road*>> byLore, ownByLore;
		for (const Road& r : g.roads)
		{
			if (!r.loreId.empty()) { byLore[r.loreId].push_back(&r); ownByLore[r.loreId].push_back(&r); }
			for (const std::string& a : r.alsoLoreIds) byLore[a].push_back(&r);
		}
		// 1) Chaque route du lore est tracée et passe DANS chaque case de son tracé. Jusqu'à la
		//    v1.0.105, 000017 (Atmosphère → case enclavée du Palais des Maîtres des Dragons)
		//    ne l'était pas ; v1.0.106 : tracé imposé par la Passe des Dragons (S002_W003).
		size_t traced = 0, missed = 0;
		std::set<std::string> untraced;
		for (const LoreRoadDef& d : g.master.loreRoads)
		{
			const auto it = byLore.find(d.id);
			if (it == byLore.end()) { untraced.insert(d.id); continue; }
			++traced;
			std::set<std::string> cells;
			for (const Road* r : it->second)
				for (const Vec2& p : r->points) cells.insert(cellOf(p));
			for (size_t k = 1; k + 1 < d.waypoints.size(); ++k)
				if (!cells.count(d.waypoints[k])) { ++missed; std::fprintf(stderr, "  %s ne passe pas par %s\n", d.id.c_str(), d.waypoints[k].c_str()); }
		}
		Check(traced == g.master.loreRoads.size() && untraced.empty() && missed == 0,
			"routes du lore v1.0.105 : toutes tracees (000017 comprise depuis v1.0.106), chacune passe dans chaque case de son trace");
		// 2) Embranchements : 000155 part d'un point de 000079 (en S007_E006), 000130 arrive
		//    sur un point de la Via Magna 000120 (en S001_W009).
		auto startsOn = [&](const char* branch, const char* host, bool atStart, const char* cell) {
			const auto b = ownByLore.find(branch), h = byLore.find(host);
			if (b == ownByLore.end() || h == byLore.end()) return false;
			const Vec2 e = atStart ? b->second.front()->points.front() : b->second.back()->points.back();
			if (cellOf(e) != cell) return false;
			for (const Road* r : h->second)
				for (const Vec2& p : r->points)
					if (std::hypot(p.x - e.x, p.z - e.z) < 1e-6) return true;
			return false;
		};
		Check(startsOn("000155", "000079", true, "S007_E006") && startsOn("000130", "000120", false, "S001_W009"),
			"routes du lore v1.0.105 : embranchements raccordes a leur route hote, dans la case de jonction");
		// 3) Via Magna : coupée aux villes traversées ; de Shezhold à Moork par Horkher et
		//    Nykhfeld, entièrement dans des cellules jouables.
		std::vector<std::string> ids = g.master.generatedCells;
		AddStartCorridors(g, ids);
		const std::set<std::string> playable(ids.begin(), ids.end());
		Check(playable.size() == 1291, "routes du lore v1.0.105 : 1291 cellules jouables (413 + 68 cases de passage ouvertes en v1.0.106 + 16 cases des routes coupees en v1.0.119 + 245 des lots de routes v1.0.121-v1.0.122 + 7 des iles v1.0.124 + 542 cellules restantes v1.0.126)");
		const std::pair<const char*, const char*> via[] = {
			{ "town_0136", "city_horkher" }, { "city_horkher", "hamlet_0201" }, { "hamlet_0201", "ville_moork" } };
		// v1.0.134 : la Via Magna repart de Shezhold par sa propre chaussée (aller-retour vers la
		// ville soudé) : un tronçon « depuis a » commence en a, ou sur un point exact d'un tronçon
		// de la Via Magna qui dessert a.
		auto fromCity = [&](const Road* r, const std::string& a) {
			if (r->fromId == a) return true;
			if (!r->fromId.empty()) return false;
			for (const Road* h : ownByLore["000120"])
			{
				if (h == r || (h->fromId != a && h->toId != a)) continue;
				for (const Vec2& p : h->points)
					if (p.x == r->points.front().x && p.z == r->points.front().z) return true;
			}
			return false;
		};
		int viaOk = 0;
		for (const auto& [a, b] : via)
			for (const Road* r : ownByLore["000120"])
				if (fromCity(r, a) && r->toId == b && r->major && r->widthM >= 7.0)
				{
					bool in = true;
					for (const Vec2& p : r->points) in = in && playable.count(cellOf(p));
					viaOk += in;
				}
		Check(viaOk == 3, "routes du lore v1.0.105 : Via Magna Shezhold - Horkher - Nykhfeld - Moork tracee dans des cellules jouables");
		// 4) Pas de route parasite : hors routes du lore, seules des routes du générateur
		//    des corridors de départ, à l'identique ; N019_W012 (haut-fond de la baie de l'Île
		//    de la Trêve, route Brenhaval - Duzhmoroth du générateur, sans route au lore) n'a
		//    plus de route. (v1.0.105 : N011_W013, qui a une route du lore depuis v1.0.106.)
		const std::vector<size_t> corridor = StartCorridorRoads(g, g.generatorRoads, false);
		size_t generator = 0, parasite = 0;
		for (const Road& r : g.roads)
		{
			if (!r.loreId.empty()) continue;
			++generator;
			bool found = false;
			for (size_t k : corridor)
				found = found || (g.generatorRoads[k].fromId == r.fromId && g.generatorRoads[k].toId == r.toId
					&& g.generatorRoads[k].points.size() == r.points.size());
			parasite += !found;
		}
		bool hadRoad = false, hasRoad = false;
		for (const Road& r : g.generatorRoads) for (const Vec2& p : r.points) hadRoad = hadRoad || cellOf(p) == "N019_W012";
		for (const Road& r : g.roads) for (const Vec2& p : r.points) hasRoad = hasRoad || cellOf(p) == "N019_W012";
		// v1.0.128 : connect_start_cities faux, les routes des corridors sont devenues des routes
		// du lore (000242-000249) : plus aucune route du générateur n'est gardée.
		Check(generator == 0 && parasite == 0 && playable.count("N019_W012") && hadRoad && !hasRoad,
			"routes du lore v1.0.105 : plus de route du generateur depuis v1.0.128 (corridors au lore) ; case sans route du lore sans route parasite");
		// 5) Sentiers et voies : types respectés sur les tronçons propres de chaque route ; v1.0.134 :
		//    un sentier emprunté par une route (alias) est élargi en route.
		bool types = true;
		std::map<std::string, std::string> typeOf;
		for (const LoreRoadDef& d : g.master.loreRoads) typeOf[d.id] = d.type;
		for (const LoreRoadDef& d : g.master.loreRoads)
			for (const Road* r : ownByLore[d.id])
			{
				bool sharedWithRoad = false;
				for (const std::string& a : r->alsoLoreIds) sharedWithRoad = sharedWithRoad || typeOf[a] != "path";
				const bool pathOk = r->path == (d.type == "path") || (d.type == "path" && !r->path && sharedWithRoad);
				types = types && pathOk && (d.type != "imperial_road" || r->major);
			}
		Check(types, "routes du lore v1.0.105 : sentiers (3,2 m) et voie imperiale (7 m) selon le type du lore");
		// 6) Déterminisme : une seconde construction donne exactement le même réseau.
		GlobalWorld h;
		LoadWorldMaster(LCDLLN_CONTENT_DIR, "royaumes", h.master, err);
		BuildMacroTerrain(h);
		BuildMacroRivers(h);
		BuildMacroRoads(h);
		bool same = g.roads.size() == h.roads.size();
		for (size_t i = 0; same && i < g.roads.size(); ++i)
		{
			const Road& a = g.roads[i];
			const Road& b = h.roads[i];
			same = a.loreId == b.loreId && a.fromId == b.fromId && a.toId == b.toId && a.points.size() == b.points.size()
				&& a.profileY == b.profileY && a.alsoLoreIds == b.alsoLoreIds && a.path == b.path && a.widthM == b.widthM;
			for (size_t k = 0; same && k < a.points.size(); ++k) same = a.points[k].x == b.points[k].x && a.points[k].z == b.points[k].z;
		}
		Check(same, "routes du lore v1.0.105 : deux constructions identiques (deterministe)");
	}
	/// v1.0.106 (lot 30b) : routes manquantes après le passage aux routes du lore (LORE_BD §16.35).
	/// (a) chaque ville et hameau d'une cellule jouable touche une route du lore tracée en jeu (extrémité
	///     ou à moins de 400 m) ; tous sont reliés à pied, par des routes entièrement jouables, à l'un des
	///     départs, sauf les villes de l'Île de la Trêve (île, réseau propre) ;
	/// (b) les 5 balises de route (3 Bornes des Géants, Stèle des Deux Fois Nés, Borne des Monts de Moork)
	///     sont à moins de 500 m d'une route tracée, au sec ;
	/// (c) aucune route du lore ne sort des cellules jouables pour y revenir (passage par une case non
	///     générée) ; exceptions documentées : les routes qui mènent à une zone fermée (elles s'arrêtent
	///     au mur invisible) ;
	/// et : 68 cases ouvertes, terrestres ; 11 routes créées tracées ; 000017 par la Passe des Dragons ;
	/// 64 POI au sec, seuls sur leur case ; les 5 cases de haut-fond de la baie de l'Île de la Trêve
	/// (exception documentée) restent sans route.
	void TestRoutesManquantesV1106()
	{
		using namespace tools::world_gen;
		namespace wc = engine::world::cells;
		GlobalWorld g;
		std::string err;
		const bool ok = LoadWorldMaster(LCDLLN_CONTENT_DIR, "royaumes", g.master, err);
		if (!ok) std::fprintf(stderr, "  %s\n", err.c_str());
		Check(ok, "routes v1.0.106 : master royaumes charge");
		if (!ok) return;
		static const char* kCells[] = {
			"N000_W009", "S001_W009", "S001_W008", "S001_W010", "S002_W007", "S002_W008",
			"N000_W007", "N000_W006", "N001_W006", "N001_W005", "N002_W005", "N002_W004",
			"N001_W003", "N000_W003", "S001_W003", "S002_W003", "N000_E004", "N000_E005",
			"N000_E006", "N001_E006", "N002_E006", "N002_E007", "N003_E007", "N003_E008",
			"N004_E008", "S006_E014", "S005_E014", "S005_E013", "S004_E013", "S003_E013",
			"S003_E012", "S002_E005", "N009_E000", "N008_E000", "N008_E001", "N007_E001",
			"N009_E007", "N008_E008", "N008_E009", "N002_E012", "N002_W001", "N003_W001",
			"N003_E000", "N004_E000", "N004_E001", "N005_E001", "N005_E002", "N006_E002",
			"N000_E003", "N000_W002", "N001_W004", "N003_E012", "N003_W002", "N006_E001",
			"N009_E008", "S001_E005", "S002_W009", "S003_E005", "S003_E014", "S003_W007",
			"S004_E011", "S005_E015", "S003_W006", "S004_E012", "S004_E014", "S004_E015",
			"S005_E010", "S005_E012",
		};
		const WorldMaster& m = g.master;
		const std::set<std::string> listed(m.generatedCells.begin(), m.generatedCells.end());
		int inList = 0, land = 0, nCells = 0;
		for (const char* c : kCells)
		{
			++nCells;
			const int n = std::stoi(std::string(c).substr(1, 3)) * (c[0] == 'N' ? 1 : -1);
			const int e = std::stoi(std::string(c).substr(6, 3)) * (c[5] == 'E' ? 1 : -1);
			inList += listed.count(c) ? 1 : 0;
			const char code = LoreCode(m, n, e);
			land += (code != ' ' && code != '-') ? 1 : 0;
		}
		Check(nCells == 68 && inList == 68 && land == 68, "routes v1.0.106 : 68 cases de passage ouvertes, toutes terrestres");
		BuildMacroTerrain(g);
		BuildMacroRivers(g);
		BuildMacroRoads(g);
		std::vector<std::string> ids = m.generatedCells;
		AddStartCorridors(g, ids);
		const std::set<std::string> playable(ids.begin(), ids.end());
		// Case du lore qui contient le point global p.
		auto cellOf = [](Vec2 p) { return wc::LoreCellId(wc::CellFromPosition(p.x, p.z)); };
		// v1.0.134 (routes soudées) : une route est présente sur ses tronçons et sur ceux qu'elle
		// emprunte (Road::alsoLoreIds).
		std::map<std::string, std::vector<const Road*>> byLore;
		for (const Road& r : g.roads)
		{
			if (!r.loreId.empty()) byLore[r.loreId].push_back(&r);
			for (const std::string& a : r.alsoLoreIds) byLore[a].push_back(&r);
		}

		// Routes créées et 000017.
		int created = 0;
		for (const char* id : { "000228", "000229", "000230", "000231", "000232", "000233", "000234", "000235", "000236", "000237", "000238" })
			created += byLore.count(id) ? 1 : 0;
		bool pass = false;
		for (const Road* r : byLore["000017"])
			for (const Vec2& p : r->points) pass = pass || cellOf(p) == "S002_W003";
		Check(created == 11 && pass, "routes v1.0.106 : 11 routes creees tracees ; 000017 par la Passe des Dragons (S002_W003)");

		// (a) Villes et hameaux jouables touchés par une route du lore.
		auto distTo = [](const Road& r, Vec2 c) {
			double d = 1e18;
			for (const Vec2& q : r.points) d = std::min(d, std::hypot(q.x - c.x, q.z - c.z));
			return d;
		};
		// v1.0.107 : une ville secrète (Thurvhal, au fond du gouffre de Deathtrap Canyon) n'a
		// volontairement aucune route (test « gouffre v1.0.107 ») : hors de ce décompte.
		int villes = 0, touched = 0;
		for (const CityDef& c : g.cities)
		{
			if (!c.procedural.empty() || !playable.count(c.cell) || c.secret) continue;
			++villes;
			bool t = false;
			for (const auto& [id, rs] : byLore)
				for (const Road* r : rs) t = t || r->fromId == c.id || r->toId == c.id || distTo(*r, c.center) < 400.0;
			// v1.0.124 — Hishtarland et Dyprokh : îles desservies par une ligne maritime.
			t = t || c.id == "hishtarland" || c.id == "town_ile_ashwick";
			if (!t) std::fprintf(stderr, "  ville jouable sans route du lore : %s\n", c.id.c_str());
			touched += t ? 1 : 0;
		}
		Check(villes > 70 && touched == villes, "routes v1.0.106 : (a) chaque ville et hameau jouable touche une route du lore tracee (iles de Hishtarland et Dyprokh : ligne maritime)");
		// Réseau à pied : routes entièrement dans des cellules jouables, liées par une extrémité
		// commune (ville) ou une extrémité à moins de 120 m d'une autre route.
		std::vector<const Road*> net;
		for (const Road& r : g.roads)
		{
			bool in = true;
			for (const Vec2& p : r.points) in = in && playable.count(cellOf(p));
			if (in) net.push_back(&r);
		}
		std::vector<size_t> par(net.size());
		for (size_t i = 0; i < par.size(); ++i) par[i] = i;
		std::function<size_t(size_t)> root = [&](size_t a) { return par[a] == a ? a : par[a] = root(par[a]); };
		for (size_t i = 0; i < net.size(); ++i)
			for (size_t j = 0; j < net.size(); ++j)
			{
				if (i == j || root(i) == root(j)) continue;
				const Road& a = *net[i];
				const Road& b = *net[j];
				bool link = (!a.fromId.empty() && (a.fromId == b.fromId || a.fromId == b.toId))
					|| (!a.toId.empty() && (a.toId == b.fromId || a.toId == b.toId));
				for (const Vec2& e : { a.points.front(), a.points.back() })
					for (size_t k = 0; !link && k < b.points.size(); k += 4)
						link = std::hypot(b.points[k].x - e.x, b.points[k].z - e.z) < 120.0;
				if (link) par[root(i)] = root(j);
			}
		std::set<size_t> startRoots;
		for (size_t i = 0; i < net.size(); ++i)
			for (const CityDef& c : g.cities)
				if (!c.startFor.empty() && (net[i]->fromId == c.id || net[i]->toId == c.id)) startRoots.insert(root(i));
		int reliees = 0, ile = 0, iles = 0;
		for (const CityDef& c : g.cities)
		{
			if (!c.procedural.empty() || !playable.count(c.cell) || c.secret) continue;
			if (c.n >= 17 && c.e <= -9) { ++ile; continue; } // Île de la Trêve
			// v1.0.124 — îles de Hishtarland et de Dyprokh : desservies par une ligne
			// maritime (bateau au quai, v1.0.125), pas par la route.
			if (c.id == "hishtarland" || c.id == "town_ile_ashwick") { ++iles; continue; }
			bool r = false;
			for (size_t i = 0; i < net.size(); ++i)
				r = r || ((net[i]->fromId == c.id || net[i]->toId == c.id) && startRoots.count(root(i)));
			if (!r) std::fprintf(stderr, "  ville jouable hors du reseau des departs : %s\n", c.id.c_str());
			reliees += r ? 1 : 0;
		}
		Check(startRoots.size() == 1 && reliees + ile + iles == villes && ile == 4 && iles == 2,
			"routes v1.0.106 : (a) villes jouables reliees a pied aux departs (Orkh, Marn, Fhelvakt, Hazhaelin, Feyhin, Kholvard compris ; Ile de la Treve, Hishtarland et Dyprokh a part)");

		// (b) Balises de route.
		int balises = 0;
		for (const char* id : { "poi_balise_borne_geants_nord", "poi_balise_borne_geants_ouest", "poi_balise_borne_geants_sud",
			"poi_stele_des_deux_fois_nes", "poi_borne_monts_de_moork" })
			for (const PoiDef& p : g.pois)
			{
				if (p.id != id) continue;
				double d = 1e18;
				for (const Road& r : g.roads) d = std::min(d, distTo(r, p.center));
				const bool good = d < 500.0 && playable.count(p.cell) && MacroHeight(m, p.center.x, p.center.z) > m.scale.seaLevelM + 5.0;
				if (!good) std::fprintf(stderr, "  balise %s a %.0f m d'une route\n", id, d);
				balises += good ? 1 : 0;
			}
		Check(balises == 5, "routes v1.0.106 : (b) 5 balises de route a moins de 500 m d'une route tracee, au sec");

		// (c) Aucun passage d'une route du lore par une case non générée entre deux points jouables.
		int passages = 0, versFerme = 0;
		for (const auto& [id, rs] : byLore)
			for (const Road* r : rs)
			{
				bool seenIn = false, out = false, any = false;
				for (const Vec2& p : r->points)
				{
					const bool in = playable.count(cellOf(p)) > 0;
					if (in && out && seenIn) { ++passages; std::fprintf(stderr, "  passage hors zone : %s (%s)\n", id.c_str(), cellOf(p).c_str()); out = false; }
					if (in) seenIn = true; else if (seenIn) out = true;
					any = any || !in;
				}
				versFerme += any ? 1 : 0;
			}
		// Depuis v1.0.126 toute la terre est jouable : les routes vers une zone fermée (versFerme) ont
		// disparu, seul compte qu'aucune ne sorte des cellules jouables pour y revenir.
		std::fprintf(stderr, "  routes du lore sortant des cellules jouables : %d\n", versFerme);
		Check(passages == 0, "routes v1.0.106 : (c) aucune route du lore ne traverse une case non generee entre deux zones jouables");

		// Lieux [GD] : au sec, seuls sur leur case jouable.
		struct Expected { const char* poi; const char* cell; };
		static const Expected kLieux[] = {
			{ "poi_bornes_milliaires_de_la_via_magna", "N000_W009" }, { "poi_relais_de_poste_imperial", "S001_W009" },
			{ "poi_champs_de_la_couronne", "S001_W008" }, { "poi_pres_de_la_route_de_dhuzmar", "S001_W010" },
			{ "poi_moulin_a_vent_abandonne", "S002_W009" }, { "poi_halte_des_charrois_de_kholvard", "S002_W007" },
			{ "poi_fours_a_minerai_de_kholvard", "S002_W008" }, { "poi_ancienne_galerie_de_kholvard", "S003_W007" },
			{ "poi_abri_des_bergers_de_la_corniche", "S003_W006" }, { "poi_croix_des_pelerins_de_moros", "N000_W006" },
			{ "poi_puits_de_moros", "N001_W006" }, { "poi_tombeaux_des_caravaniers", "N001_W005" },
			{ "poi_fortin_de_la_via_magna", "N002_W005" }, { "poi_citerne_imperiale", "N002_W004" },
			{ "poi_nid_des_scarabees_geants", "N001_W004" }, { "poi_camp_des_pelerins_de_la_passe", "N001_W003" },
			{ "poi_bivouac_sous_l_atmosphere", "N000_W003" }, { "poi_passe_des_dragons", "S002_W003" },
			{ "poi_mas_abandonne_de_la_plaine", "N000_W002" }, { "poi_scierie_de_la_lisiere", "N000_E003" },
			{ "poi_lisiere_des_bucherons_de_garundel", "N000_E004" }, { "poi_chapelle_de_la_via_magna", "N000_E005" },
			{ "poi_campement_des_gardes_de_la_voie", "N000_E006" }, { "poi_relais_des_sables", "N001_E006" },
			{ "poi_arche_de_la_voie", "N002_E007" }, { "poi_tertre_des_voyageurs_perdus", "N003_E007" },
			{ "poi_bivouac_des_caravaniers_d_harrodh", "N003_E008" }, { "poi_postes_de_guet_d_harrodh", "N004_E008" },
			{ "poi_fumerolles_de_la_baronnie", "S006_E014" }, { "poi_gibet_de_la_baronnie", "S005_E014" },
			{ "poi_caravanserail_pille", "S005_E013" }, { "poi_camp_des_esclavagistes_de_moork", "S004_E013" },
			{ "poi_puits_amer", "S003_E013" }, { "poi_menhirs_du_sel", "S003_E012" },
			{ "poi_tranchee_des_forcats", "S003_E014" }, { "poi_tour_de_signaux_de_moork", "S004_E012" },
			{ "poi_bergerie_des_nomades", "S004_E014" }, { "poi_autel_de_la_lune_noire", "S004_E015" },
			{ "poi_abri_sous_roche_des_contrebandiers", "S005_E015" }, { "poi_tombes_ensablees", "S005_E012" },
			{ "poi_cercle_des_fees", "S002_E005" }, { "poi_souche_creuse_des_lutins", "S001_E005" },
			{ "poi_clairiere_des_mantes", "S003_E005" }, { "poi_ferme_des_orties", "S004_E011" },
			{ "poi_chaumiere_de_l_herboriste", "S005_E010" }, { "poi_empreintes_du_geant", "N009_E000" },
			{ "poi_camp_des_chasseurs_de_geants", "N008_E000" }, { "poi_ossements_de_geant", "N008_E001" },
			{ "poi_poste_de_guet_elfe", "N007_E001" }, { "poi_abattis_des_geants", "N009_E007" },
			{ "poi_fosse_aux_betes_de_feyhin", "N008_E008" }, { "poi_camp_des_rabatteurs_orcs", "N008_E009" },
			{ "poi_affut_des_chasseurs_de_feyhin", "N009_E008" }, { "poi_tour_de_guet_orque", "N002_E012" },
			{ "poi_parc_a_chevaux_des_orcs", "N003_E012" }, { "poi_tumulus_de_la_plaine_de_magistrya", "N003_W002" },
			{ "poi_halte_des_pelerins_de_l_oracle", "N002_W001" }, { "poi_vergers_abandonnes", "N003_W001" },
			{ "poi_champs_d_orge_d_arkhanyra", "N003_E000" }, { "poi_moulin_d_arkhanyra", "N004_E000" },
			{ "poi_menhir_aux_elfes", "N005_E001" }, { "poi_clairiere_des_chasseurs_elfes", "N005_E002" },
			{ "poi_ruines_du_domaine_elfique", "N006_E001" }, { "poi_cabane_du_garde_forestier", "N006_E002" },
		};
		int valid = 0, nLieux = 0;
		for (const Expected& x : kLieux)
		{
			++nLieux;
			const PoiDef* p = nullptr;
			for (const PoiDef& q : g.pois)
				if (q.id == x.poi) p = &q;
			bool alone = true;
			for (const CityDef& c : g.cities)
				if (p && c.procedural.empty() && c.n == p->n && c.e == p->e) alone = false;
			for (const PoiDef& q : g.pois)
				if (p && &q != p && q.cell == p->cell) alone = false;
			const bool good = p && p->cell == x.cell && playable.count(p->cell) && alone
				&& MacroHeight(m, p->center.x, p->center.z) > m.scale.seaLevelM + 5.0;
			if (!good) std::fprintf(stderr, "  lieu v1.0.106 invalide : %s\n", x.poi);
			valid += good ? 1 : 0;
		}
		Check(nLieux == 64 && valid == 64, "routes v1.0.106 : 64 lieux au sec, seuls sur leur case jouable");

		// Exception documentée : haut-fond de la baie de l'Île de la Trêve, sans route.
		int baie = 0;
		for (const char* c : { "N018_W012", "N019_W012", "N020_W012", "N021_W011", "N021_W012" })
		{
			bool road = false;
			for (const Road& r : g.roads) for (const Vec2& p : r.points) road = road || cellOf(p) == c;
			baie += (playable.count(c) && !road) ? 1 : 0;
		}
		Check(baie == 5, "routes v1.0.106 : 5 cases de haut-fond de la baie de l'Ile de la Treve jouables, sans route (exception documentee)");
	}

	/// v1.0.107 — Choix du cimetière de réapparition, copie de la règle du shard
	/// (ServerApp::HandleRespawnRequest) : cimetière ÉLIGIBLE (RespawnRules.h) le plus
	/// proche du lieu de mort en distance HORIZONTALE (X, Z), le premier à égalité.
	/// \param neutralRadiusM rayon neutre par défaut du shard (globals.*, 500 m).
	/// \return indice dans \p points, -1 si aucun (repli du shard : point d'entrée).
	int PickGraveyard(const std::vector<tools::world_gen::RespawnDef>& points, tools::world_gen::Vec2 death,
		const std::string& playerFaction, float neutralRadiusM = 500.0f)
	{
		int best = -1;
		float bestDistSq = std::numeric_limits<float>::max();
		for (size_t k = 0; k < points.size(); ++k)
		{
			const tools::world_gen::RespawnDef& p = points[k];
			if (p.type != "graveyard") continue;
			const float dx = static_cast<float>(p.position.x - death.x), dz = static_cast<float>(p.position.z - death.z);
			const float d2 = dx * dx + dz * dz;
			// Colonne faction du fichier : « - » = cimetière neutre (faction vide au shard).
			const std::string owner = p.faction == "-" ? std::string() : p.faction;
			if (!engine::world::IsGraveyardEligibleForRespawn(std::sqrt(d2), neutralRadiusM, owner, playerFaction)) continue;
			if (d2 < bestDistSq) { bestDistSq = d2; best = static_cast<int>(k); }
		}
		return best;
	}

	/// v1.0.112 — accélération de la génération, sans changer une seule donnée :
	///  1. bruit de gradient avec cache des mailles (GradNoise2) identique au bit près
	///     au calcul direct (4 hachages par point) ;
	///  2. grille de biomes du splat (SplatBiomeGrid) identique au calcul direct sur
	///     deux cellules (dont une côtière) ;
	///  3. cellules générées en parallèle (--jobs 2) : fichiers identiques octet pour
	///     octet à la génération séquentielle (--jobs 1).
	void TestAccelerationV1112()
	{
		using namespace tools::world_gen;
		namespace fs = std::filesystem;
		// 1. Référence : le calcul direct d'avant le cache (mêmes opérations flottantes).
		auto reference = [](double x, double z, uint64_t seed) {
			static const double kGx[16] = { 0.98007, 0.82944, 0.55253, 0.19151, -0.19867, -0.55860, -0.83349, -0.98149, -0.98007, -0.82944, -0.55253, -0.19151, 0.19867, 0.55860, 0.83349, 0.98149 };
			static const double kGz[16] = { 0.19867, 0.55860, 0.83349, 0.98149, 0.98007, 0.82944, 0.55253, 0.19151, -0.19867, -0.55860, -0.83349, -0.98149, -0.98007, -0.82944, -0.55253, -0.19151 };
			const double fx = std::floor(x), fz = std::floor(z);
			const int64_t ix = static_cast<int64_t>(fx), iz = static_cast<int64_t>(fz);
			const double tx = x - fx, tz = z - fz;
			auto smooth = [](double t) { return t * t * t * (t * (t * 6.0 - 15.0) + 10.0); };
			auto dot = [seed](int64_t a, int64_t b, double dx, double dz) {
				const unsigned k = static_cast<unsigned>(Hash(seed, static_cast<uint64_t>(a), static_cast<uint64_t>(b)) & 15u);
				return kGx[k] * dx + kGz[k] * dz;
			};
			const double sx = smooth(tx), sz = smooth(tz);
			const double v00 = dot(ix, iz, tx, tz), v10 = dot(ix + 1, iz, tx - 1.0, tz);
			const double v01 = dot(ix, iz + 1, tx, tz - 1.0), v11 = dot(ix + 1, iz + 1, tx - 1.0, tz - 1.0);
			const double a = v00 + (v10 - v00) * sx;
			const double b = v01 + (v11 - v01) * sx;
			return (a + (b - a) * sz) * 1.41421356;
		};
		bool same = true;
		Rng rng(20261113);
		for (int k = 0; k < 300000 && same; ++k)
		{
			const double x = rng.Range(-200.0, 200.0), z = rng.Range(-200.0, 200.0);
			const uint64_t seed = 1000 + rng.Below(40);
			same = GradNoise2(x, z, seed) == reference(x, z, seed);
		}
		Check(same, "acceleration v1.0.112 : bruit de gradient avec cache identique au bit pres (300 000 points)");

		// 2. Grille de biomes du splat.
		GlobalWorld g;
		std::string err;
		const bool ok = LoadWorldMaster(LCDLLN_CONTENT_DIR, "royaumes", g.master, err);
		if (!ok) std::fprintf(stderr, "  %s\n", err.c_str());
		Check(ok, "acceleration v1.0.112 : master charge");
		if (!ok) return;
		size_t bad = 0;
		for (const char* id : { "N003_W009", "S009_E010" })
		{
			int n = 0, e = 0;
			ParseCellId(id, n, e);
			World w;
			InitCell(w, g, { n, e });
			bad += CountSplatBiomeGridMismatches(w, 5);
		}
		if (bad) std::fprintf(stderr, "  %zu ecart(s)\n", bad);
		Check(bad == 0, "acceleration v1.0.112 : biomes du splat precalcules identiques au calcul direct");

		// 3. Cellules en parallèle : mêmes fichiers que la génération séquentielle.
		const fs::path tmp = fs::temp_directory_path() / "lcdlln_world_gen_jobs_v1112";
		std::error_code ec;
		fs::remove_all(tmp, ec);
		GenOptions o;
		o.contentRoot = LCDLLN_CONTENT_DIR;
		o.worldId = "royaumes";
		o.cells = { "N003_W009", "N004_W009" };
		GenReport r1, r2;
		o.outputRoot = (tmp / "seq").string(); o.jobs = 1;
		const bool ok1 = RunWorldGen(o, r1, err);
		o.outputRoot = (tmp / "par").string(); o.jobs = 2;
		const bool ok2 = RunWorldGen(o, r2, err);
		bool identical = ok1 && ok2 && r1.writtenFiles == r2.writtenFiles && r1.warnings == r2.warnings;
		for (const std::string& f : r1.writtenFiles)
			if (identical && ReadBytes(tmp / "seq" / f) != ReadBytes(tmp / "par" / f))
			{
				std::fprintf(stderr, "  difference : %s\n", f.c_str());
				identical = false;
			}
		Check(identical, "acceleration v1.0.112 : 2 cellules en parallele identiques a la generation sequentielle");
		fs::remove_all(tmp, ec);
	}

	/// v1.0.120 (décision du 14/11/2026) : falaises de craie (type Douvres) sur 7 cases de
	/// la côte ouest, relief `falaise` du master : cases et voisines côtières, paroi raide au
	/// bord de la mer (plus de 10 m de dénivelé sur 5 m quelque part en N007_W013), bande de
	/// paroi pour le splat, aucun effet loin des cases, relief identique d'un appel à l'autre.
	void TestFalaiseV1120()
	{
		using namespace tools::world_gen;
		WorldMaster m, plain;
		std::string err;
		const bool ok = LoadWorldMaster(LCDLLN_CONTENT_DIR, "royaumes", m, err)
			&& LoadWorldMaster(LCDLLN_CONTENT_DIR, "royaumes", plain, err);
		if (!ok) std::fprintf(stderr, "  %s\n", err.c_str());
		Check(ok, "falaises v1.0.120 : master charge");
		if (!ok) return;
		const ReliefDef* f = nullptr;
		for (const ReliefDef& r : m.reliefs) if (r.type == "falaise") f = &r;
		Check(f && f->id == "falaises_de_craie_ouest" && f->cells.size() > 7 && f->falaise
			&& std::fabs(f->heightM - 90.0) < 1e-9 && std::fabs(f->wallM - 24.0) < 1e-9,
			"falaises v1.0.120 : relief falaise (7 cases et leurs voisines cotieres, 90 m, paroi de 24 m)");
		plain.reliefs.erase(std::remove_if(plain.reliefs.begin(), plain.reliefs.end(),
			[](const ReliefDef& r) { return r.type == "falaise"; }), plain.reliefs.end());
		const engine::world::cells::CellPoint c = engine::world::cells::CellCenter({ 7, -13 });
		bool paroi = false, bande = false, stable = true;
		for (double z = c.z - 5000.0; z < c.z + 5000.0 && !(paroi && bande); z += 40.0)
		{
			double prev = MacroHeight(m, c.x - 5000.0, z);
			for (double x = c.x - 4995.0; x < c.x + 5000.0; x += 5.0)
			{
				const double h = MacroHeight(m, x, z);
				paroi = paroi || std::fabs(h - prev) > 10.0;
				bande = bande || FalaiseWallAt(m, x, z) > 0.9;
				prev = h;
			}
		}
		const engine::world::cells::CellPoint far = engine::world::cells::CellCenter({ 7, -9 });
		for (int k = 0; k < 50; ++k)
		{
			const double x = far.x - 4000.0 + 160.0 * k, z = far.z + 37.0 * k;
			stable = stable && MacroHeight(m, x, z) == MacroHeight(plain, x, z) && MacroHeight(m, x, z) == MacroHeight(m, x, z);
		}
		Check(paroi && bande, "falaises v1.0.120 : paroi raide et bande de craie en N007_W013");
		Check(stable, "falaises v1.0.120 : aucun effet loin des cases (N007_W009), relief deterministe");
	}

	/// v1.0.119 (décision du 14/11/2026) : routes coupées Farvhenn – Vestmhor (000106) et
	/// Shaddrek – Klehrwath (000071) ouvertes : 16 cases générées en plus, villages de
	/// Vestmhor, Dhemorr et Klehrwath jouables (Mhorgad reste fermé : ses routes mènent à des
	/// zones fermées), un lieu [GD] (POI) par case vide (12), tracé de 000071 imposé par le col.
	void TestRoutesCoupeesV1119()
	{
		using namespace tools::world_gen;
		WorldMaster m;
		std::string err;
		const bool ok = LoadWorldMaster(LCDLLN_CONTENT_DIR, "royaumes", m, err);
		if (!ok) std::fprintf(stderr, "  %s\n", err.c_str());
		Check(ok, "routes coupees v1.0.119 : master charge");
		if (!ok) return;
		const std::set<std::string> gen(m.generatedCells.begin(), m.generatedCells.end());
		const char* cases[] = { "N013_E017", "N013_E018", "N013_E019", "N014_E017", "N014_E018", "N014_E019",
			"N015_E018", "N015_E019", "S013_E015", "S013_E016", "S014_E014",
			"S014_E015", "S014_E016", "S015_E014", "S015_E015", "S015_E016" };
		size_t ouvertes = 0;
		for (const char* c : cases) ouvertes += gen.count(c);
		Check(ouvertes == 16u, "routes coupees v1.0.119 : 16 cases generees (Mhorgad N015_E017 et S013_E014 ouvertes ensuite, lot 1 v1.0.121)");
		size_t villages = 0;
		for (const CityDef& c : m.cities)
			if (c.id == "town_0112" || c.id == "town_0134" || c.id == "clearwater")
				villages += gen.count(c.cell);
		Check(villages == 3u, "routes coupees v1.0.119 : Vestmhor, Dhemorr et Klehrwath jouables");
		size_t lieux = 0;
		for (const PoiDef& p : m.pois)
			if (p.description.find("[GD v1.0.119") != std::string::npos && gen.count(p.cell)) ++lieux;
		Check(lieux == 12u, "routes coupees v1.0.119 : 12 lieux [GD] (POI) sur les cases vides");
		std::map<std::string, std::string> cellOf;
		for (const CityDef& c : m.cities) cellOf[c.id] = c.cell;
		bool routes = true;
		for (const LoreRoadDef& r : m.loreRoads)
			if (r.id == "000106" || r.id == "000071")
				routes = routes && gen.count(cellOf[r.fromId]) && gen.count(cellOf[r.toId]);
		bool col = false;
		for (const LoreRoadDef& r : m.loreRoads)
			if (r.id == "000071")
				col = r.waypoints.size() == 4 && r.waypoints[1] == "S012_E017" && r.waypoints[2] == "S013_E016";
		Check(routes && col, "routes coupees v1.0.119 : extremites jouables, 000071 par le col de Klehrwath (S012_E017, S013_E016)");
	}

	/// v1.0.121-v1.0.122 (décision du 14/11/2026 : toutes les routes coupées ouvertes par lots,
	/// cases sans cimetière admises). Lot 1 (routes courtes, v1.0.121) et lot 2 (le reste,
	/// v1.0.122) : 245 cases ouvertes, toutes dans `graveyards.village_only_cells` et dans
	/// `generated_cells` ; un lieu [GD] (POI) par case vide (82 au lot 1, 125 au lot 2) ;
	/// plus aucune route du lore (hors routes maritimes) entre une zone jouable et une zone
	/// fermée. Génération : une case vide « villages seulement » (N019_E018) n'a aucun
	/// cimetière ; celle de Saelvik (S014_E013) garde celui du village, aucun hameau n'en a.
	void TestRoutesLotsV1121()
	{
		using namespace tools::world_gen;
		namespace fs = std::filesystem;
		GlobalWorld g;
		std::string err;
		const bool ok = LoadWorldMaster(LCDLLN_CONTENT_DIR, "royaumes", g.master, err);
		if (!ok) std::fprintf(stderr, "  %s\n", err.c_str());
		Check(ok, "routes lots v1.0.121 : master charge");
		if (!ok) return;
		const WorldMaster& m = g.master;
		const std::set<std::string> gen(m.generatedCells.begin(), m.generatedCells.end());
		size_t vo = 0;
		for (const std::string& c : m.generatedCells)
		{
			int n = 0, e = 0;
			ParseCellId(c, n, e);
			vo += m.graveyardVillageOnlyCells.count({ n, e });
		}
		Check(m.graveyardVillageOnlyCells.size() == 794u && vo == 794u && gen.count("N015_E017") && gen.count("S013_E014"),
			"routes lots v1.0.121 : 245 + 7 (iles v1.0.124) + 542 (cellules restantes v1.0.126) cases villages seulement, toutes generees (Mhorgad N015_E017 et S013_E014 ouvertes)");
		size_t lieux1 = 0, lieux2 = 0;
		std::set<std::string> poiCells;
		for (const PoiDef& p : m.pois)
		{
			const bool l1 = p.description.find("[GD v1.0.121") != std::string::npos, l2 = p.description.find("[GD v1.0.122") != std::string::npos;
			if ((l1 || l2) && gen.count(p.cell)) { lieux1 += l1; lieux2 += l2; poiCells.insert(p.cell); }
		}
		Check(lieux1 == 82u && lieux2 == 125u && poiCells.size() == 207u,
			"routes lots v1.0.121 : 82 + 125 lieux [GD] (POI), un par case vide");
		g.contentRoot = LCDLLN_CONTENT_DIR;
		BuildMacroTerrain(g); BuildMacroRivers(g); BuildMacroRoads(g);
		std::vector<std::string> ids = m.generatedCells;
		AddStartCorridors(g, ids);
		const std::set<std::string> playable(ids.begin(), ids.end());
		std::map<std::string, std::string> cellOf;
		for (const CityDef& c : m.cities) cellOf[c.id] = c.cell;
		for (const PoiDef& p : m.pois) cellOf[p.id] = p.cell;
		size_t coupees = 0, vues = 0;
		for (const LoreRoadDef& r : m.loreRoads)
		{
			const auto a = cellOf.find(r.fromId), b = cellOf.find(r.toId);
			if (a == cellOf.end() || b == cellOf.end()) continue;
			++vues;
			if (playable.count(a->second) != playable.count(b->second))
			{
				std::fprintf(stderr, "  route coupee : %s (%s - %s)\n", r.id.c_str(), r.fromId.c_str(), r.toId.c_str());
				++coupees;
			}
		}
		Check(vues > 150 && coupees == 0, "routes lots v1.0.121 : plus aucune route du lore entre zone jouable et zone fermee");
		const fs::path tmp = fs::temp_directory_path() / "lcdlln_world_gen_routes_v1121";
		std::error_code ec;
		fs::remove_all(tmp, ec);
		g.outputRoot = tmp.string();
		// Pipeline complet d'une cellule (sans écriture).
		auto cell = [&](const std::string& id) {
			auto w = std::make_unique<World>();
			int n = 0, e = 0;
			ParseCellId(id, n, e);
			InitCell(*w, g, { n, e });
			BuildPlaces(*w); BuildCellTerrain(*w); FlattenSettlements(*w); CarveWater(*w); ApplyRoads(*w); FillSeaPockets(*w);
			std::string e2;
			ImportLegacyContent(*w, e2);
			BuildSettlements(*w); BuildLandmarks(*w); BuildBridges(*w); PlaceSignposts(*w); LightSettlements(*w); BuildMicroLandmarks(*w); BuildForestMask(*w); BuildVegetation(*w); BuildPopulation(*w);
			return w;
		};
		auto graves = [](const World& w) {
			std::vector<std::string> v;
			for (const RespawnDef& r : w.respawns) if (r.type == "graveyard") v.push_back(r.graveyardId);
			return v;
		};
		{
			auto w = cell("N019_E018");
			Check(!w->hasIsolatedGraveyard && graves(*w).empty(), "routes lots v1.0.121 : N019_E018 (case vide) sans cimetiere");
		}
		{
			auto w = cell("S014_E013");
			const std::vector<std::string> v = graves(*w);
			bool hamlet = false;
			for (const SettlementLayout& L : w->layouts) hamlet = hamlet || (L.hasGraveyard && L.cityId.find("_hameau_") != std::string::npos);
			Check(!hamlet && !w->hasIsolatedGraveyard && std::count(v.begin(), v.end(), std::string("town_0118")) == 1,
				"routes lots v1.0.121 : S014_E013 garde le cimetiere de Saelvik, aucun hameau n'en a");
		}
		{
			// Playtest QST-10 (19/12/2026) : Orhendal (hameau_dawnmere, départ des Chevaliers de la
			// Lumière) a 2 ou 3 groupes de 8 à 12 sangliers dans une même zone à l'est, 60 s.
			auto w = cell("N005_W011");
			const CityDef* orh = w->FindCity("hameau_dawnmere");
			std::vector<const SpawnerDef*> boars;
			for (const SpawnerDef& s : w->spawners)
				if (s.id.rfind("quete_hameau_dawnmere_sangliers_", 0) == 0) boars.push_back(&s);
			bool groupsOk = orh != nullptr && boars.size() >= 2 && boars.size() <= 3;
			for (const SpawnerDef* s : boars)
			{
				const double d = std::hypot(s->position.x - orh->center.x, s->position.z - orh->center.z);
				groupsOk = groupsOk && s->archetypeId == 100u && s->count >= 8u && s->count <= 12u && s->respawnSec == 60u
					&& d > 180.0 && d < 520.0 && s->position.x > orh->center.x;
				for (const SpawnerDef* o : boars)
					groupsOk = groupsOk && std::hypot(s->position.x - o->position.x, s->position.z - o->position.z) < 100.0;
			}
			Check(groupsOk, "QST-10 : Orhendal, 2 ou 3 groupes de 8 a 12 sangliers dans une meme zone a l'est (60 s)");
			// Playtest LUM-01 / PAN-01 / ORH-22 (20/12/2026) : Orhendal éclairé la nuit (torches aux
			// portes, braseros sur la place, torches sur perche aux abords), feu sous le chaudron
			// allumé jour et nuit, poteaux avec lanterne et flèches nommées.
			int doorTorches = 0, braziers = 0, approach = 0, lanterns = 0;
			bool cauldronFire = false;
			for (const PointLightDef& l : w->pointLights)
			{
				if (l.id.rfind("hameau_dawnmere_porte_", 0) == 0 && l.type == "torch_flame" && l.autoNight) ++doorTorches;
				if (l.id.rfind("hameau_dawnmere_brasero_", 0) == 0 && l.type == "fire_small" && l.autoNight) ++braziers;
				if (l.id.rfind("hameau_dawnmere_abords_", 0) == 0 && l.type == "torch_flame" && l.autoNight) ++approach;
				if (l.id == "hameau_dawnmere_feu_chaudron" && l.type == "fire_small" && !l.autoNight) cauldronFire = true;
				if (l.type == "lantern" && l.autoNight) ++lanterns;
			}
			bool namedArrow = false;
			for (const SignpostDef& sp : w->signposts)
				for (const SignpostArrow& a : sp.arrows) namedArrow = namedArrow || a.name == "Lhumbrecht";
			Check(doorTorches >= 5 && braziers >= 3 && approach >= 4 && cauldronFire,
				"LUM-01 : Orhendal a des torches aux portes, des braseros, des torches aux abords et un feu sous le chaudron");
			Check(lanterns >= 2 && namedArrow, "PAN-01 : poteaux d'Orhendal avec lanterne et fleche nommee (Lhumbrecht)");
			// Playtest PAN-02 (20/12/2026 soir) : plus de poteau à planches fixes ; autant de planches
			// fléchées que de destinations nommées, et la lumière des torches relevée (LUM-03).
			size_t arrows = 0, boards = 0, oldPosts = 0;
			for (const SignpostDef& sp : w->signposts) arrows += sp.arrows.size();
			for (const ScatterDef& sd : w->scatter)
			{
				boards += sd.mesh == "meshes/props/Signpost_Arrow_1.gltf" ? 1u : 0u;
				oldPosts += sd.mesh == "meshes/props/Signpost_1.gltf" ? 1u : 0u;
			}
			Check(arrows > 0 && boards == arrows && oldPosts == 0,
				"PAN-02 : une planche flechee par destination nommee, aucun poteau a planches fixes");
			bool strongTorch = false;
			for (const PointLightDef& l : w->pointLights)
				strongTorch = strongTorch || (l.id.rfind("hameau_dawnmere_porte_", 0) == 0 && l.radiusM >= 14.0 && l.intensity >= 6.0);
			Check(strongTorch, "LUM-03 : torches de facade d'Orhendal a portee et intensite relevees");
			// Playtest ORH-23 (20/12/2026) : le poulailler d'Orhendal a ses poules (archétype 277).
			bool hens = false;
			for (const SpawnerDef& sp : w->spawners)
				hens = hens || (sp.id.rfind("poules_", 0) == 0 && sp.archetypeId == 277u && sp.count >= 3u && sp.count <= 5u
					&& orh != nullptr && std::hypot(sp.position.x - orh->center.x, sp.position.z - orh->center.z) < orh->radiusM + 10.0);
			Check(hens, "ORH-23 : des poules autour du poulailler d'Orhendal");
			// Playtest MOB-03 (25/12/2026) : un vieux mâle par harde, au même endroit qu'elle.
			size_t chiefs = 0;
			for (const SpawnerDef& sp : w->spawners)
			{
				if (sp.id.rfind("quete_hameau_dawnmere_vieux_male_", 0) != 0) continue;
				for (const SpawnerDef* b : boars)
					chiefs += sp.archetypeId == 108u && sp.count == 1u
						&& std::hypot(sp.position.x - b->position.x, sp.position.z - b->position.z) < 0.5 ? 1u : 0u;
			}
			Check(!boars.empty() && chiefs == boars.size(), "MOB-03 : un vieux male par harde de sangliers");
			// Playtest QST-16 (25/12/2026) : chaque lieu des quêtes de niveau 1 est posé une fois, à
			// portée de marche du hameau, au sec.
			static const char* kQuestPlaces[] = { "orhendal_sac_a", "orhendal_sac_b", "orhendal_sac_c",
				"orhendal_trace_a", "orhendal_trace_b", "orhendal_trace_c", "orhendal_guet_nord",
				"orhendal_guet_ouest", "orhendal_guet_sud", "orhendal_camp_feu", "orhendal_camp_besace" };
			bool questPlaces = orh != nullptr;
			for (const char* id : kQuestPlaces)
			{
				int n = 0;
				for (const QuestSpotGenDef& q : w->questSpots)
				{
					if (q.id != id) continue;
					++n;
					const double dc = orh ? std::hypot(q.position.x - orh->center.x, q.position.z - orh->center.z) : 1e9;
					questPlaces = questPlaces && dc < 420.0 && !w->IsWater(q.position);
				}
				if (n != 1) std::printf("  lieu de quete %s : %d\n", id, n);
				questPlaces = questPlaces && n == 1;
			}
			Check(questPlaces, "QST-16 : les onze lieux des quetes d'Orhendal sont poses autour du hameau");
		}
		fs::remove_all(tmp, ec);
	}

	/// v1.0.126 (décision du 18/11/2026 : ouvrir un maximum des cellules restantes, sans perte
	/// de fonctionnalité) — toutes les cases de TERRE de la grille des Royaumes sont jouables
	/// (542 cases ouvertes : 1233 listées, 1291 avec les corridors, 1337 avec les cases de mer
	/// des bateaux) ; les 542 sont « villages seulement » ; 529 lieux [GD] (POI « [GD v1.0.126 »),
	/// un par case vide, chacun dans une case du lot et jamais deux dans la même case ; la
	/// Forteresse naine d'Heusgly (S006_E004) devient jouable ; la carte des Enfers garde ses
	/// 9 cellules (couronne de montagnes = mur du monde).
	void TestCellulesRestantesV1126()
	{
		using namespace tools::world_gen;
		GlobalWorld g;
		std::string err;
		const bool ok = LoadWorldMaster(LCDLLN_CONTENT_DIR, "royaumes", g.master, err);
		if (!ok) std::fprintf(stderr, "  %s\n", err.c_str());
		Check(ok, "cellules restantes v1.0.126 : master charge");
		if (!ok) return;
		const WorldMaster& m = g.master;
		g.contentRoot = LCDLLN_CONTENT_DIR;
		BuildMacroTerrain(g); BuildMacroRivers(g); BuildMacroRoads(g); BuildMacroSeaRoutes(g);
		std::vector<std::string> ids = m.generatedCells;
		AddStartCorridors(g, ids);
		const size_t avecCorridors = ids.size();
		const size_t villagesAvantMer = g.master.graveyardVillageOnlyCells.size();
		// Les trajets des bateaux ajoutent leurs cases (46, dont 2 de côte comptées « terre »).
		AddSeaRouteCells(g, ids);
		const std::set<std::string> playable(ids.begin(), ids.end());
		// Toutes les cases de terre (ni haute mer ' ' ni mer peu profonde '-') sont jouables.
		size_t land = 0, closedLand = 0;
		for (int r = 0; r < static_cast<int>(m.gridRows.size()); ++r)
			for (int c = 0; c < static_cast<int>(m.gridRows[r].size()); ++c)
			{
				const char ch = m.gridRows[r][c];
				if (ch == ' ' || ch == '-') continue;
				++land;
				const engine::world::cells::CellCoord cc{ m.scale.northN - r, m.scale.westE + c };
				closedLand += playable.count(engine::world::cells::LoreCellId(cc)) == 0;
			}
		size_t lieux = 0, horsLot = 0, villagesSeulement = 0;
		std::set<std::string> poiCells;
		const std::set<std::string> listed(m.generatedCells.begin(), m.generatedCells.end());
		for (const PoiDef& p : m.pois)
		{
			if (p.description.find("[GD v1.0.126") == std::string::npos) continue;
			++lieux;
			horsLot += listed.count(p.cell) == 0 || !poiCells.insert(p.cell).second;
			int n = 0, e = 0;
			ParseCellId(p.cell, n, e);
			villagesSeulement += m.graveyardVillageOnlyCells.count({ n, e });
		}
		Check(land == 1259u && closedLand == 0u && m.generatedCells.size() == 1291u && avecCorridors == 1291u
				&& playable.size() == 1340u && playable.count("S006_E004") && listed.count("S006_E004"),
			"cellules restantes v1.0.126 : les 1259 cases de terre jouables (1233 listees, 1291 avec les corridors — toutes listees depuis v1.0.128 —, 1340 avec les trajets maritimes depuis les ports de v1.0.128), Heusgly comprise");
		Check(lieux == 529u && horsLot == 0u && villagesSeulement == 529u && villagesAvantMer == 794u,
			"cellules restantes v1.0.126 : 529 lieux [GD], un par case vide du lot, cases villages seulement (794)");
		WorldMaster enfers;
		Check(LoadWorldMaster(LCDLLN_CONTENT_DIR, "enfers", enfers, err) && enfers.generatedCells.size() == 9u,
			"cellules restantes v1.0.126 : les Enfers gardent leurs 9 cellules (couronne = mur du monde)");
	}

	/// v1.0.124 (décision du 15/11/2026 : les 4 lignes, îles générées) puis v1.0.125 (« à bord
	/// en temps réel », bateaux visibles, passeur retiré) — master : 4 lignes maritimes,
	/// 11 escales, boats (2 par ligne, 1 par navette) et 30 s d'arrêt, un dialogue de capitaine
	/// du port par escale (game/data/dialogues/capitaine_port_<ligne>_<k>.json, sans action) et
	/// plus aucun fichier passeur_* ; îles de Hishtarland (5 cases) et de Dyprokh (2) générées.
	/// Macro : chaque étape a un trajet en mer ; les cellules de mer sous les trajets (46)
	/// s'ajoutent aux cellules jouables (749 en v1.0.125, 1291 depuis v1.0.126), « villages
	/// seulement », et couvrent les 11 escales
	/// (dont les ports [GD] de Zaltheim S009_W010 et d'Ostrevan N012_W007). Génération : le
	/// ponton de Hishtarland (S011_W006) est sur la terre au bord de la mer, son quai rejoint la
	/// pleine mer, capitaine posé ; la case de Brenhaval (N017_W010) a les pontons de ses 2 lignes.
	void TestSeaLinesV1125()
	{
		using namespace tools::world_gen;
		namespace fs = std::filesystem;
		GlobalWorld g;
		std::string err;
		const bool ok = LoadWorldMaster(LCDLLN_CONTENT_DIR, "royaumes", g.master, err);
		if (!ok) std::fprintf(stderr, "  %s\n", err.c_str());
		Check(ok, "lignes maritimes v1.0.125 : master charge");
		if (!ok) return;
		const WorldMaster& m = g.master;
		size_t stops = 0, dialogues = 0, boats = 0;
		bool arrets = true;
		for (const SeaLineDef& l : m.seaLines)
		{
			boats += static_cast<size_t>(l.boats);
			arrets = arrets && l.stopSeconds == 30;
			for (size_t k = 0; k < l.stops.size(); ++k)
			{
				++stops;
				const std::string txt = ReadText(fs::path(LCDLLN_CONTENT_DIR) / "dialogues" / ("capitaine_port_" + l.id + "_" + std::to_string(k) + ".json"));
				dialogues += !txt.empty() && txt.find("\"sea_travel\"") == std::string::npos && txt.find("au quai") != std::string::npos;
			}
		}
		size_t passeurs = 0;
		for (const auto& f : fs::directory_iterator(fs::path(LCDLLN_CONTENT_DIR) / "dialogues"))
			passeurs += f.path().filename().string().rfind("passeur_", 0) == 0;
		Check(m.seaLines.size() == 4u && stops == 11u && dialogues == 11u && passeurs == 0u && boats == 6u && arrets,
			"lignes maritimes v1.0.125 : 4 lignes, 11 escales, 6 bateaux, 30 s d'arret, 11 dialogues de capitaine du port, plus de passeur");
		const std::set<std::string> master(m.generatedCells.begin(), m.generatedCells.end());
		bool iles = true;
		for (const char* c : { "S010_W006", "S010_W007", "S011_W005", "S011_W006", "S011_W007", "N012_E002", "N012_E003" })
			iles = iles && master.count(c);
		Check(iles, "lignes maritimes v1.0.124 : iles de Hishtarland et de Dyprokh generees");
		g.contentRoot = LCDLLN_CONTENT_DIR;
		BuildMacroTerrain(g); BuildMacroRivers(g); BuildMacroRoads(g); BuildMacroSeaRoutes(g);
		bool trajets = g.seaRoutes.size() == 8u;
		for (const GlobalWorld::SeaRoute& r : g.seaRoutes) trajets = trajets && r.points.size() >= 2u;
		Check(trajets, "lignes maritimes v1.0.125 : 8 etapes, chacune avec un trajet en mer");
		std::vector<std::string> ids = m.generatedCells;
		AddStartCorridors(g, ids);
		const size_t before = ids.size();
		const size_t vo = g.master.graveyardVillageOnlyCells.size();
		const size_t added = AddSeaRouteCells(g, ids);
		const std::set<std::string> gen(ids.begin(), ids.end());
		size_t inGen = 0;
		for (const SeaLineDef& l : m.seaLines)
			for (const SeaLineStopDef& st : l.stops) inGen += gen.count(st.cell);
		// v1.0.128 : ports au bord de la mer (Ostrevan en N012_W008, Ekvhitorn, Zaltheim…) : 49 cases.
		Check(before == 1291u && added == 49u && ids.size() == 1340u && g.master.graveyardVillageOnlyCells.size() == vo + 49u
				&& inGen == 11u && gen.count("S009_W010") && gen.count("N012_W008"),
			"lignes maritimes v1.0.125 : 49 cellules de mer ajoutees (1340 jouables depuis v1.0.128, villages seulement), les 11 escales y sont");
		const fs::path tmp = fs::temp_directory_path() / "lcdlln_world_gen_sea_v1125";
		std::error_code ec;
		fs::remove_all(tmp, ec);
		g.outputRoot = tmp.string();
		auto cell = [&](const std::string& id) {
			auto w = std::make_unique<World>();
			int n = 0, e = 0;
			ParseCellId(id, n, e);
			InitCell(*w, g, { n, e });
			BuildPlaces(*w); BuildCellTerrain(*w); FlattenSettlements(*w); CarveWater(*w); ApplyRoads(*w); FillSeaPockets(*w);
			std::string e2;
			ImportLegacyContent(*w, e2);
			BuildSettlements(*w); BuildLandmarks(*w); BuildBridges(*w); BuildSeaPontons(*w);
			return w;
		};
		const double sea = m.scale.seaLevelM;
		{
			auto w = cell("S011_W006");
			bool okP = w->seaPontons.size() == 1u && w->seaPontons[0].lineId == "ligne_maritime_sud" && w->seaPontons[0].stopIndex == 2u;
			if (okP)
			{
				const World::SeaPonton& sp = w->seaPontons[0];
				const double yr = sp.yawDeg * 3.14159265358979323846 / 180.0;
				Vec2 open{};
				okP = sp.y > sea + 0.5 && !w->IsWater(sp.position)
					&& w->HeightAt({ sp.position.x + std::sin(yr) * 45.0, sp.position.z + std::cos(yr) * 45.0 }) < sea - 0.5
					&& std::fabs(std::hypot(sp.dock.x - sp.position.x, sp.dock.z - sp.position.z) - 30.0) < 0.01
					&& NearestOpenSea(g, sp.openSea, 1.0, open);
			}
			bool captain = false;
			for (const InteractableDef& d : w->interactables) captain = captain || d.dialogueId == "capitaine_port_ligne_maritime_sud_2";
			Check(okP && captain, "lignes maritimes v1.0.125 : ponton de Hishtarland au bord de la mer, quai vers la pleine mer, capitaine pose");
		}
		{
			auto w = cell("N017_W010");
			std::set<std::string> lines;
			for (const World::SeaPonton& sp : w->seaPontons) lines.insert(sp.lineId);
			Check(w->seaPontons.size() == 2u && lines.count("ligne_maritime_du_nord") && lines.count("navette_brinehaven_truceholm"),
				"lignes maritimes v1.0.124 : Brenhaval a les pontons de ses 2 lignes");
		}
		fs::remove_all(tmp, ec);
	}

	/// v1.0.111 : toujours 666 cimetières (décision du propriétaire, exploit du pèlerin).
	/// Master (`graveyards` : target 666, fill_empty_cells, 131 hameaux sans cimetière depuis v1.0.124) ;
	/// une cellule sans agglomération à cimetière (N011_E018) reçoit un cimetière isolé
	/// dans la case, au sec ; sans fill_empty_cells elle n'en a aucun ; un hameau de
	/// without_graveyard (N001_E011) n'a pas de cimetière mais la cellule en garde un.
	/// Le total exact (666) est vérifié par RunWorldGen sur une génération complète
	/// (et par la CI build-linux).
	void TestCimetieresV1111()
	{
		using namespace tools::world_gen;
		namespace fs = std::filesystem;
		GlobalWorld g, g0;
		std::string err;
		const bool ok = LoadWorldMaster(LCDLLN_CONTENT_DIR, "royaumes", g.master, err)
			&& LoadWorldMaster(LCDLLN_CONTENT_DIR, "royaumes", g0.master, err);
		if (!ok) std::fprintf(stderr, "  %s\n", err.c_str());
		Check(ok && g.master.graveyardTarget == 666 && g.master.graveyardFillEmptyCells
			&& g.master.graveyardExcluded.size() == 133u && g.master.graveyardExcluded.count("city_krak_de_jhenner") && g.master.graveyardExcluded.count("cell_n001_e011_hameau_0") && g.master.graveyardExcluded.count("cell_s003_e006_hameau_0")
			&& g.master.graveyardExcluded.count("cell_n014_e017_hameau_0"),
			"cimetieres v1.0.111 : master (666, cellules vides remplies, 132 hameaux sans cimetiere depuis v1.0.126, + le Krak de Jhenner en ruine depuis v1.0.128)");
		if (!ok) return;
		g0.master.graveyardFillEmptyCells = false;
		g.contentRoot = g0.contentRoot = LCDLLN_CONTENT_DIR;
		BuildMacroTerrain(g); BuildMacroRivers(g); BuildMacroRoads(g);
		BuildMacroTerrain(g0); BuildMacroRivers(g0); BuildMacroRoads(g0);
		const fs::path tmp = fs::temp_directory_path() / "lcdlln_world_gen_cimetieres_v1111";
		std::error_code ec;
		fs::remove_all(tmp, ec);
		// Génère la cellule id (pipeline complet, sans écriture) et rend son contexte.
		auto gen = [&](GlobalWorld& gw, const std::string& id) {
			auto w = std::make_unique<World>();
			int n = 0, e = 0;
			ParseCellId(id, n, e);
			gw.outputRoot = tmp.string();
			InitCell(*w, gw, { n, e });
			BuildPlaces(*w); BuildCellTerrain(*w); FlattenSettlements(*w); CarveWater(*w); ApplyRoads(*w); FillSeaPockets(*w);
			std::string e2;
			ImportLegacyContent(*w, e2);
			BuildSettlements(*w); BuildLandmarks(*w); BuildBridges(*w); BuildMicroLandmarks(*w); BuildForestMask(*w); BuildVegetation(*w); BuildPopulation(*w);
			return w;
		};
		auto graves = [](const World& w) {
			int n = 0;
			for (const RespawnDef& r : w.respawns) n += r.type == "graveyard" ? 1 : 0;
			return n;
		};
		{
			auto w = gen(g, "N011_E018");
			const Vec2 p = w->isolatedGraveyard;
			Check(w->hasIsolatedGraveyard && graves(*w) == 1 && p.x > w->terrainOriginX && p.x < w->terrainOriginX + w->terrainSizeM
				&& p.z > w->terrainOriginZ && p.z < w->terrainOriginZ + w->terrainSizeM && !w->IsWater(p)
				&& w->HeightAt(p) > w->master.scale.seaLevelM + 2.0,
				"cimetieres v1.0.111 : cimetiere isole dans N011_E018 (cellule sans agglomeration a cimetiere), au sec");
			auto w0 = gen(g0, "N011_E018");
			Check(!w0->hasIsolatedGraveyard && graves(*w0) == 0, "cimetieres v1.0.111 : sans fill_empty_cells, N011_E018 n'a aucun cimetiere");
		}
		{
			auto w = gen(g, "N001_E011");
			bool excluded = false, hamlet = false;
			for (const SettlementLayout& L : w->layouts)
				if (L.cityId == "cell_n001_e011_hameau_0") { hamlet = true; excluded = !L.hasGraveyard; }
			Check(hamlet && excluded && !w->hasIsolatedGraveyard && graves(*w) >= 1,
				"cimetieres v1.0.111 : hameau cell_n001_e011_hameau_0 sans cimetiere, la cellule en garde au moins un");
		}
		fs::remove_all(tmp, ec);
	}

	/// v1.0.114 : identifiant stable de chaque cimetière (jeton final `gy=<id>` de
	/// respawn_points.txt, exploit des 666 cimetières). Ligne importée réécrite (faction
	/// '-' ajoutée, ancien gy= remplacé) ; N003_W009 (cimetière importé du hameau de Marn
	/// et hameaux), N011_E018 (cimetière isolé) : chaque cimetière a un id, unique,
	/// identique d'une génération à l'autre.
	void TestIdentifiantsCimetieresV1114()
	{
		using namespace tools::world_gen;
		namespace fs = std::filesystem;
		Check(GraveyardLineTail("", "a") == " - gy=a" && GraveyardLineTail(" -", "a") == " - gy=a"
			&& GraveyardLineTail(" faction_x 300", "b") == " faction_x 300 gy=b"
			&& GraveyardLineTail(" - gy=ancien", "c") == " - gy=c",
			"cimetieres v1.0.114 : ligne importee (faction '-' ajoutee, gy= remplace)");
		GlobalWorld g;
		std::string err;
		const bool ok = LoadWorldMaster(LCDLLN_CONTENT_DIR, "royaumes", g.master, err);
		if (!ok) std::fprintf(stderr, "  %s\n", err.c_str());
		Check(ok, "cimetieres v1.0.114 : master charge");
		if (!ok) return;
		g.contentRoot = LCDLLN_CONTENT_DIR;
		BuildMacroTerrain(g); BuildMacroRivers(g); BuildMacroRoads(g);
		const fs::path tmp = fs::temp_directory_path() / "lcdlln_world_gen_cimetieres_v1114";
		std::error_code ec;
		fs::remove_all(tmp, ec);
		g.outputRoot = tmp.string();
		// Pipeline d'une cellule (sans écriture) ; rend les ids des cimetières de son
		// respawn_points.txt, dans l'ordre (vide = une ligne de cimetière sans id).
		auto ids = [&](const std::string& id, bool& allHaveId) {
			auto w = std::make_unique<World>();
			int n = 0, e = 0;
			ParseCellId(id, n, e);
			InitCell(*w, g, { n, e });
			BuildPlaces(*w); BuildCellTerrain(*w); FlattenSettlements(*w); CarveWater(*w); ApplyRoads(*w); FillSeaPockets(*w);
			std::string e2;
			ImportLegacyContent(*w, e2);
			BuildSettlements(*w); BuildLandmarks(*w); BuildBridges(*w); BuildMicroLandmarks(*w); BuildForestMask(*w); BuildVegetation(*w); BuildPopulation(*w);
			std::vector<std::string> out;
			std::istringstream in(RespawnPointsText(*w));
			for (std::string line; std::getline(in, line);)
			{
				if (line.empty() || line[0] == '#' || line.find(" graveyard ") == std::string::npos) continue;
				const size_t at = line.rfind(" gy=");
				if (at == std::string::npos || line.find(' ', at + 1) != std::string::npos) { allHaveId = false; continue; }
				out.push_back(line.substr(at + 4));
			}
			return out;
		};
		bool allHaveId = true;
		const std::vector<std::string> a = ids("N003_W009", allHaveId);
		const std::vector<std::string> b = ids("N003_W009", allHaveId);
		const std::vector<std::string> iso = ids("N011_E018", allHaveId);
		std::set<std::string> uniq(a.begin(), a.end());
		uniq.insert(iso.begin(), iso.end());
		Check(allHaveId && !a.empty() && !iso.empty(), "cimetieres v1.0.114 : chaque cimetiere porte gy=<id> en dernier jeton");
		Check(uniq.size() == a.size() + iso.size(), "cimetieres v1.0.114 : identifiants uniques");
		Check(a == b, "cimetieres v1.0.114 : identifiants deterministes (deux generations)");
		Check(std::find(a.begin(), a.end(), "hameau_marn") != a.end(),
			"cimetieres v1.0.114 : cimetiere importe = id de la ville d'ancrage (hameau_marn)");
		Check(iso.size() == 1u && iso[0] == "isole_cell_n011_e018", "cimetieres v1.0.114 : cimetiere isole isole_<cellule>");
		// Atelier décors (revue Codex, PR #1168) : la taverne importée de Marn (ville
		// d'ancrage) porte l'enseigne de l'auberge, du côté du centre du hameau.
		{
			auto w = std::make_unique<World>();
			int n = 0, e = 0;
			ParseCellId("N003_W009", n, e);
			InitCell(*w, g, { n, e });
			BuildPlaces(*w); BuildCellTerrain(*w); FlattenSettlements(*w); CarveWater(*w); ApplyRoads(*w); FillSeaPockets(*w);
			std::string e2;
			ImportLegacyContent(*w, e2);
			BuildSettlements(*w);
			const BuildingPlacementDef* inn = nullptr;
			for (const BuildingPlacementDef& b : w->buildings)
				if (b.cityId == "hameau_marn" && b.templateType == "tavern") inn = &b;
			int signs = 0, near = 0;
			for (const ScatterDef& s : w->scatter)
				if (s.mesh == "meshes/props/Sign_Service_auberge.gltf")
				{
					++signs;
					if (inn && std::hypot(s.position.x - inn->position.x, s.position.z - inn->position.z) < inn->footprintRadius + 2.5) ++near;
				}
			Check(inn != nullptr && signs == 1 && near == 1, "enseignes : auberge importee de Marn signalee");
		}
		fs::remove_all(tmp, ec);
	}

	/// v1.0.107 : le gouffre caché de Deathtrap Canyon et sa ville (lot 32 du propriétaire,
	/// LORE_BD §16.36). Master (ville secrète, relief `gouffre`), profondeur et parois,
	/// galerie, ville au fond, route 000074 et tout le réseau identiques au monde sans
	/// gouffre, cellule déterministe, 3 cellules hors S008_E010 identiques octet pour octet,
	/// torches et ambiance en données, places.json sans la ville secrète, réapparition.
	void TestGouffreV1107()
	{
		using namespace tools::world_gen;
		namespace fs = std::filesystem;
		namespace wc = engine::world::cells;
		GlobalWorld g1, g0;
		std::string err;
		const bool ok = LoadWorldMaster(LCDLLN_CONTENT_DIR, "royaumes", g1.master, err)
			&& LoadWorldMaster(LCDLLN_CONTENT_DIR, "royaumes", g0.master, err);
		if (!ok) std::fprintf(stderr, "  %s\n", err.c_str());
		Check(ok, "gouffre v1.0.107 : master charge");
		if (!ok) return;
		const WorldMaster& m = g1.master;
		const ReliefDef* r = nullptr;
		for (const ReliefDef& x : m.reliefs) if (x.id == "gouffre_des_revenus") r = &x;
		const CityDef* cm = nullptr;
		for (const CityDef& c : m.cities) if (c.id == "ville_thurvhal") cm = &c;
		Check(r && cm && r->type == "gouffre" && r->cityId == cm->id && cm->cell == "S008_E010" && cm->secret
			&& cm->startFor.empty() && cm->hasPosition && std::fabs(r->center.x - (100000.0 + cm->positionXM)) < 1e-9
			&& std::fabs(r->center.z - (80000.0 + cm->positionZM)) < 1e-9,
			"gouffre v1.0.107 : Thurvhal secrete en S008_E010, gouffre centre sur sa position manuelle");
		if (!r || !cm) return;
		// Monde de référence SANS gouffre (même master, ville et relief retirés).
		g0.master.cities.erase(std::remove_if(g0.master.cities.begin(), g0.master.cities.end(),
			[](const CityDef& c) { return c.id == "ville_thurvhal"; }), g0.master.cities.end());
		g0.master.reliefs.erase(std::remove_if(g0.master.reliefs.begin(), g0.master.reliefs.end(),
			[](const ReliefDef& x) { return x.type == "gouffre"; }), g0.master.reliefs.end());

		// 1. Profondeur : fond plat à floorY, depth_m sous le point le plus bas du pourtour,
		//    80 à 150 m sous le pourtour moyen ; parois d'au moins 80 m juste derrière le fond.
		const double rim = r->floorRadiusM * 1.13 + r->wallM + 100.0;
		double lowest = 1e18, mean = 0.0;
		for (int k = 0; k < 64; ++k)
		{
			const double a = k * 6.283185307179586 / 64.0;
			const double h = MacroHeight(g0.master, r->center.x + std::cos(a) * rim, r->center.z + std::sin(a) * rim);
			lowest = std::min(lowest, h); mean += h / 64.0;
		}
		Check(std::fabs(lowest - r->depthM - r->floorY) < 1e-6 && mean - r->floorY >= 80.0 && mean - r->floorY <= 150.0,
			"gouffre v1.0.107 : fond depth_m sous le bord le plus bas, 80 a 150 m sous le pourtour moyen");
		bool flat = true;
		for (int k = 0; k < 48; ++k)
		{
			const double a = k * 0.6180339887 * 6.283185307179586, d = r->floorRadiusM * 0.8 * std::sqrt((k + 0.5) / 48.0);
			flat = flat && std::fabs(MacroHeight(m, r->center.x + std::cos(a) * d, r->center.z + std::sin(a) * d) - r->floorY) < 1e-6;
		}
		double wallMin = 1e18;
		for (int k = 0; k < 64; ++k)
		{
			const double a = k * 6.283185307179586 / 64.0, d = GouffreFloorRadiusAt(*r, a) + r->wallM + 3.0;
			const Vec2 p{ r->center.x + std::cos(a) * d, r->center.z + std::sin(a) * d };
			if (GouffreGalleryDistance(*r, p, nullptr) < r->galleryHalfWidthM + r->galleryWallM + 30.0) continue; // embouchure
			wallMin = std::min(wallMin, MacroHeight(m, p.x, p.z) - r->floorY);
		}
		Check(flat && wallMin >= 80.0, "gouffre v1.0.107 : fond plat, parois abruptes (au moins 80 m a wall_m + 3 m du fond)");
		// 2. Galerie : sol au niveau du fond jusqu'à sa sortie, puis pente régulière ≤ 30 %
		//    jusqu'à l'entrée (les 60 derniers mètres suivent le terrain de l'entrée).
		const double total = r->galleryAlong.back(), run = total - r->galleryExitM;
		bool ramp = run > 0.0 && (r->entranceY - r->floorY) / run <= 0.30 && r->entranceY > r->floorY + 80.0;
		for (double a = 0.0; ramp && a <= total - 60.0; a += 5.0)
		{
			size_t k = 0;
			while (k + 2 < r->gallery.size() && r->galleryAlong[k + 1] < a) ++k;
			const Vec2 p = r->gallery[k] + (r->gallery[k + 1] - r->gallery[k]) * ((a - r->galleryAlong[k]) / (r->galleryAlong[k + 1] - r->galleryAlong[k]));
			const double want = r->floorY + (r->entranceY - r->floorY) * std::clamp((a - r->galleryExitM) / run, 0.0, 1.0);
			ramp = std::fabs(MacroHeight(m, p.x, p.z) - want) < 0.05;
		}
		Check(ramp && std::fabs(MacroHeight(m, r->gallery.back().x, r->gallery.back().z) - r->entranceY) < 1e-6,
			"gouffre v1.0.107 : galerie de la Fente en pente reguliere (<= 30 %) du fond a l'entree cachee");
		// Le gouffre ne creuse que dans sa boîte : ailleurs, relief identique au bit près.
		bool untouched = true;
		for (int k = 0; k < 400; ++k)
		{
			const double x = 85000.0 + (k % 20) * 1500.0 + 37.0, z = 65000.0 + (k / 20) * 1500.0 + 11.0;
			const bool inBox = std::fabs(x - r->center.x) <= r->footRadiusM && std::fabs(z - r->center.z) <= r->footRadiusM;
			if (!inBox) untouched = untouched && MacroHeight(m, x, z) == MacroHeight(g0.master, x, z);
		}
		Check(untouched, "gouffre v1.0.107 : relief macro identique hors de la boite du gouffre");

		// 3. Couche macro : ville au fond ; réseau routier, autres villes et POI identiques au
		//    monde sans gouffre (route 000074 comprise) ; rien ne passe dans le gouffre.
		BuildMacroTerrain(g1); BuildMacroRivers(g1); BuildMacroRoads(g1);
		BuildMacroTerrain(g0); BuildMacroRivers(g0); BuildMacroRoads(g0);
		const CityDef* town = g1.FindCity("ville_thurvhal");
		Check(town && std::hypot(town->center.x - r->center.x, town->center.z - r->center.z) < 1e-9
			&& std::fabs(town->plateauY - r->floorY) < 0.05 && town->radiusM + 90.0 < r->floorRadiusM * 0.87,
			"gouffre v1.0.107 : Thurvhal au centre du fond plat, cimetiere compris");
		// Vrai si deux réseaux routiers sont identiques au bit près (ids, extrémités, points, profil en long).
		auto sameRoads = [](const std::vector<Road>& a, const std::vector<Road>& b) {
			if (a.size() != b.size()) return false;
			for (size_t k = 0; k < a.size(); ++k)
			{
				if (a[k].loreId != b[k].loreId || a[k].fromId != b[k].fromId || a[k].toId != b[k].toId || a[k].points.size() != b[k].points.size()) return false;
				for (size_t q = 0; q < a[k].points.size(); ++q)
					if (a[k].points[q].x != b[k].points[q].x || a[k].points[q].z != b[k].points[q].z || a[k].profileY[q] != b[k].profileY[q]) return false;
			}
			return true;
		};
		const Road* r74 = nullptr;
		for (const Road& x : g1.roads) if (x.loreId == "000074") r74 = &x;
		bool r74InCanyon = false;
		if (r74) for (const Vec2& p : r74->points) r74InCanyon = r74InCanyon || (std::fabs(p.x - 100000.0) < 5000.0 && std::fabs(p.z - 80000.0) < 5000.0);
		Check(r74 && r74InCanyon && sameRoads(g1.roads, g0.roads) && sameRoads(g1.generatorRoads, g0.generatorRoads),
			"gouffre v1.0.107 : route 000074 par S008_E010 et tout le reseau routier identiques au monde sans gouffre");
		bool clear = true, linked = false;
		double entranceRoad = 1e18;
		for (const std::vector<Road>* rs : { &g1.roads, &g1.generatorRoads })
			for (const Road& x : *rs)
			{
				linked = linked || x.fromId == town->id || x.toId == town->id;
				for (const Vec2& p : x.points)
				{
					clear = clear && !InGouffre(*r, p, 150.0);
					entranceRoad = std::min(entranceRoad, std::hypot(p.x - r->gallery.back().x, p.z - r->gallery.back().z));
				}
			}
		Check(clear && !linked && entranceRoad > 500.0 && entranceRoad < 1000.0,
			"gouffre v1.0.107 : aucune route dans le gouffre ni vers Thurvhal ; entree cachee a 500-1000 m de la route");
		bool others = g1.cities.size() == g0.cities.size() + 1 && g1.pois.size() == g0.pois.size();
		for (size_t k = 0, j = 0; others && k < g1.cities.size(); ++k)
		{
			if (g1.cities[k].id == "ville_thurvhal") continue;
			others = g1.cities[k].id == g0.cities[j].id && g1.cities[k].center.x == g0.cities[j].center.x
				&& g1.cities[k].center.z == g0.cities[j].center.z && g1.cities[k].plateauY == g0.cities[j].plateauY;
			++j;
		}
		for (size_t k = 0; others && k < g1.pois.size(); ++k)
			others = g1.pois[k].center.x == g0.pois[k].center.x && g1.pois[k].center.z == g0.pois[k].center.z;
		std::vector<std::string> c1 = m.generatedCells, c0 = g0.master.generatedCells;
		AddStartCorridors(g1, c1); AddStartCorridors(g0, c0);
		Check(others && c1 == c0, "gouffre v1.0.107 : autres villes, POI et cellules jouables inchanges");

		// 4. Cellules (pipeline de RunWorldGen, sorties écrites pour comparaison octet pour octet).
		const fs::path tmp = fs::temp_directory_path() / "lcdlln_world_gen_gouffre_v1107";
		std::error_code ec;
		fs::remove_all(tmp, ec);
		g1.contentRoot = g0.contentRoot = LCDLLN_CONTENT_DIR;
		// Génère la cellule id dans tmp/sub (pipeline complet par cellule, sorties écrites) et rend son contexte.
		auto gen = [&](GlobalWorld& g, const std::string& id, const std::string& sub) {
			auto w = std::make_unique<World>();
			int n = 0, e = 0;
			ParseCellId(id, n, e);
			g.outputRoot = (tmp / sub).string();
			InitCell(*w, g, { n, e });
			BuildPlaces(*w); BuildCellTerrain(*w); FlattenSettlements(*w); CarveWater(*w); ApplyRoads(*w); FillSeaPockets(*w);
			std::string e2;
			ImportLegacyContent(*w, e2);
			BuildSettlements(*w); BuildLandmarks(*w); BuildBridges(*w); BuildMicroLandmarks(*w); BuildForestMask(*w); BuildVegetation(*w); BuildPopulation(*w);
			if (!WriteCellOutputs(*w, e2)) std::fprintf(stderr, "  %s\n", e2.c_str());
			return w;
		};
		// Vrai si tous les fichiers de a existent dans b avec le même contenu octet pour octet (au moins un fichier).
		auto sameDir = [&](const fs::path& a, const fs::path& b) {
			size_t n = 0;
			bool same = true;
			for (const auto& f : fs::recursive_directory_iterator(a))
			{
				if (!f.is_regular_file()) continue;
				const fs::path rel = fs::relative(f.path(), a);
				same = same && fs::exists(b / rel) && ReadBytes(f.path()) == ReadBytes(b / rel);
				++n;
			}
			return same && n > 0;
		};
		std::unique_ptr<World> w1 = gen(g1, "S008_E010", "a");
		std::unique_ptr<World> w1b = gen(g1, "S008_E010", "b");
		Check(sameDir(tmp / "a", tmp / "b"), "gouffre v1.0.107 : cellule S008_E010 deterministe (deux generations identiques)");
		const double hTown = w1->HeightAt(town->center);
		bool noPlace = true, noFauna = true;
		for (const CityDef& c : w1->cities)
			if (!c.procedural.empty()) noPlace = noPlace && !InGouffre(*r, c.center, c.radiusM);
		for (const SpawnerDef& sp : w1->spawners)
			if (sp.id.rfind("faune_", 0) == 0) noFauna = noFauna && !InGouffre(*r, sp.position, 0.0);
		Check(std::fabs(hTown - r->floorY) < 0.6 && noPlace && noFauna,
			"gouffre v1.0.107 : terrain de Thurvhal au fond ; ni lieu procedural ni faune dans le gouffre");
		const RespawnDef* gy = nullptr;
		for (const RespawnDef& x : w1->respawns)
			if (x.type == "graveyard" && std::hypot(x.position.x - r->center.x, x.position.z - r->center.z) < r->floorRadiusM * 0.8) gy = &x;
		Check(gy && gy->faction == "-" && std::fabs(gy->y - (r->floorY + 1.0)) < 0.6,
			"gouffre v1.0.107 : cimetiere NEUTRE au fond du gouffre (respawn_points.txt)");
		bool torchesOk = w1->pointLights.size() >= 20;
		size_t inGallery = 0, onFloor = 0;
		for (const PointLightDef& l : w1->pointLights)
		{
			const double dc = std::hypot(l.position.x - r->center.x, l.position.z - r->center.z);
			const bool floor = dc < r->floorRadiusM * 1.13 + 8.0;
			const bool gal = GouffreGalleryDistance(*r, l.position, nullptr) < r->galleryHalfWidthM + 2.0;
			onFloor += floor ? 1 : 0; inGallery += (!floor && gal) ? 1 : 0;
			torchesOk = torchesOk && (floor || gal) && std::hypot(l.position.x - r->gallery.back().x, l.position.z - r->gallery.back().z) > 55.0;
		}
		size_t torchMeshes = 0;
		for (const ScatterDef& sd : w1->scatter) torchMeshes += sd.mesh == "meshes/props/Torch_Metal.gltf" && InGouffre(*r, sd.position, 5.0) ? 1 : 0;
		const std::string zone = ReadText(tmp / "a" / "zones" / "cell_s008_e010" / "zone.json");
		Check(torchesOk && onFloor >= 8 && inGallery >= 8 && torchMeshes == w1->pointLights.size() && w1->ambianceZones.size() == 1
			&& zone.find("\"point_lights\"") != std::string::npos && zone.find("\"ambiance_zones\"") != std::string::npos,
			"gouffre v1.0.107 : torches (decor) au fond et dans la galerie, aucune dehors ; lumieres et ambiance sombre en donnees (zone.json)");

		// 5. Monde inchangé ailleurs : 3 cellules hors S008_E010 (voisines est et sud, nord-ouest),
		//    octets identiques avec et sans gouffre.
		std::vector<std::unique_ptr<World>> around;
		bool sameAround = true;
		for (const char* id : { "S008_E011", "S009_E010", "S007_E009" })
		{
			around.push_back(gen(g1, id, "c1"));
			gen(g0, id, "c0");
		}
		sameAround = sameDir(tmp / "c1", tmp / "c0");
		Check(sameAround, "gouffre v1.0.107 : S008_E011, S009_E010 et S007_E009 identiques octet pour octet au monde sans gouffre");

		// 6. places.json : Thurvhal et les lieux secrets (v1.0.110 : grottes des dragons,
		//    Puits des Lianes) hors du fichier public, écrits dans secret_places.json
		//    (réservé au serveur) ; plus de clé secret_cities dans places.json.
		{
			std::vector<World*> cells = { w1.get() };
			g1.outputRoot = (tmp / "g").string();
			std::string e3;
			const bool okG = WriteGlobalOutputs(g1, cells, e3);
			const std::string places = ReadText(tmp / "g" / "world" / "royaumes" / "places.json");
			const std::string secret = ReadText(tmp / "g" / "world" / "royaumes" / "secret_places.json");
			Check(okG && places.find("ville_thurvhal") == std::string::npos && places.find("secret_cities") == std::string::npos
				&& secret.find("\"id\": \"ville_thurvhal\"") != std::string::npos && secret.find("\"secret\": true") != std::string::npos,
				"gouffre v1.0.110 : Thurvhal absente de places.json, presente dans secret_places.json");
			size_t secretPois = 0;
			bool hidden = true;
			for (const PoiDef& p : g1.pois)
			{
				const std::string key = "\"id\": \"" + p.id + "\"";
				const bool inPublic = places.find(key) != std::string::npos;
				const bool inSecret = secret.find(key) != std::string::npos;
				if (p.secret) ++secretPois;
				if (p.secret ? (inPublic || !inSecret) : (!inPublic || inSecret)) hidden = false;
			}
			if (secretPois < 12u) std::fprintf(stderr, "  %zu POI secrets seulement\n", secretPois);
			Check(hidden && secretPois >= 12u,
				"lieux secrets v1.0.110 : POI secrets dans secret_places.json seulement, POI publics dans places.json seulement");
		}

		// 7. Réapparition (règle du shard) : graveyards des cellules jouables assez proches
		//    pour concurrencer le gouffre sur la zone du canyon = disque de 3 km autour du
		//    POI Deathtrap Canyon (gorge et crête de la route 000074) et le gouffre lui-même.
		std::vector<Vec2> zonePts;
		for (double dz = -3000.0; dz <= 3000.0; dz += 100.0)
			for (double dx = -3000.0; dx <= 3000.0; dx += 100.0)
				if (dx * dx + dz * dz <= 3000.0 * 3000.0) zonePts.push_back({ 100000.0 + dx, 80000.0 + dz });
		for (double dz = -600.0; dz <= 600.0; dz += 50.0)
			for (double dx = -600.0; dx <= 600.0; dx += 50.0)
				if (InGouffre(*r, { r->center.x + dx, r->center.z + dz }, 0.0)) zonePts.push_back({ r->center.x + dx, r->center.z + dz });
		for (const Vec2& p : r74->points)
			if (std::hypot(p.x - 100000.0, p.z - 80000.0) <= 3000.0) zonePts.push_back(p);
		double dmax = 0.0;
		for (const Vec2& p : zonePts) dmax = std::max(dmax, std::hypot(p.x - gy->position.x, p.z - gy->position.z));
		// Toute cellule jouable dont le carré s'approche de la zone à moins de dmax peut
		// porter un concurrent : on les génère toutes (les autres sont forcément plus loin).
		std::vector<RespawnDef> all = w1->respawns, without;
		std::set<std::string> extra = { "S008_E010", "S008_E011", "S009_E010", "S007_E009" };
		for (const std::unique_ptr<World>& w : around) all.insert(all.end(), w->respawns.begin(), w->respawns.end());
		size_t competitors = 0;
		for (const std::string& id : c1)
		{
			int n = 0, e = 0;
			if (extra.count(id) || !ParseCellId(id, n, e)) continue;
			const wc::CellPoint mn = wc::CellMinCorner({ n, e });
			const double ddx = std::max({ 0.0, (100000.0 - 3000.0) - (mn.x + 10000.0), mn.x - (r->center.x + 600.0) });
			const double ddz = std::max({ 0.0, (80000.0 - 3000.0) - (mn.z + 10000.0), mn.z - (80000.0 + 3000.0) });
			if (std::hypot(ddx, ddz) >= dmax) continue;
			extra.insert(id);
			std::unique_ptr<World> w = gen(g1, id, "r");
			all.insert(all.end(), w->respawns.begin(), w->respawns.end());
			++competitors;
		}
		for (const RespawnDef& x : all)
			if (!(x.type == gy->type && x.position.x == gy->position.x && x.position.z == gy->position.z)) without.push_back(x);
		size_t toGouffre = 0;
		for (const Vec2& p : zonePts)
			for (const char* fac : { "lumiere", "lune_noire", "" })
			{
				const int k = PickGraveyard(all, p, fac);
				toGouffre += (k >= 0 && all[static_cast<size_t>(k)].position.x == gy->position.x && all[static_cast<size_t>(k)].position.z == gy->position.z) ? 1 : 0;
			}
		Check(competitors >= 3 && toGouffre == zonePts.size() * 3,
			"gouffre v1.0.107 : mort dans le canyon (3 km autour de Deathtrap Canyon, route 000074, gouffre) -> cimetiere du gouffre, toutes factions");
		// Ailleurs : même cimetière qu'avant, à Der Hem Shelbem, au hameau de Frhozhol, au
		// cimetière de chaque hameau ou ville voisin et sur la route 000074 au-delà de 9 km.
		std::vector<Vec2> elsewhere;
		for (const char* id : { "ville_der_hem_shelsem", "hamlet_0193" })
			if (const CityDef* c = g1.FindCity(id)) elsewhere.push_back(c->center);
		for (const RespawnDef& x : without)
			if (x.type == "graveyard") elsewhere.push_back(x.position);
		for (const Vec2& p : r74->points)
			if (std::hypot(p.x - gy->position.x, p.z - gy->position.z) > 9000.0) elsewhere.push_back(p);
		bool unchanged = elsewhere.size() > 10;
		for (const Vec2& p : elsewhere)
		{
			const int a = PickGraveyard(all, p, "lumiere"), b = PickGraveyard(without, p, "lumiere");
			unchanged = unchanged && a >= 0 && b >= 0 && all[static_cast<size_t>(a)].position.x == without[static_cast<size_t>(b)].position.x
				&& all[static_cast<size_t>(a)].position.z == without[static_cast<size_t>(b)].position.z;
		}
		Check(unchanged, "gouffre v1.0.107 : reapparition inchangee ailleurs (villes et hameaux voisins, route a plus de 9 km)");
		fs::remove_all(tmp, ec);
	}
}

// Point d'entrée : lance tous les tests ; code de sortie 0 si tout passe.

	/// Lot carte v1.0.130 (décision du 19/11/2026 : une montagne fait au moins 1 400 m, sommets
	/// enneigés vers 3 400 m comme les Pyrénées, plus de grandes collines) : échelle d'altitude
	/// 3 600 m ; altitudes macro par code de case ; côte inchangée par les grandes collines ;
	/// toutes les routes du lore tracées (cols).
	void TestReliefV1130()
	{
		using namespace tools::world_gen;
		GlobalWorld g;
		std::string err;
		const bool ok = LoadWorldMaster(LCDLLN_CONTENT_DIR, "royaumes", g.master, err);
		if (!ok) std::fprintf(stderr, "  %s\n", err.c_str());
		Check(ok && g.master.scale.heightScaleM == 3600.0, "relief v1.0.130 : echelle d'altitude 3600 m");
		if (!ok) return;
		BuildMacroTerrain(g);
		std::map<char, std::vector<double>> v;
		for (int j = 0; j < g.coarse.height; j += 2)
			for (int i = 0; i < g.coarse.width; i += 2)
			{
				const int e = static_cast<int>(std::lround(g.coarse.WorldX(i) / 10000.0)), n = -static_cast<int>(std::lround(g.coarse.WorldZ(j) / 10000.0));
				v[LoreCode(g.master, n, e)].push_back(g.coarse.At(i, j));
			}
		auto pct = [&](char c, double q) { auto a = v[c]; std::sort(a.begin(), a.end()); return a.empty() ? 0.0 : a[static_cast<size_t>(q * (a.size() - 1))]; };
		Check(pct('^', 0.5) >= 1400.0, "relief v1.0.130 : montagnes, altitude mediane >= 1400 m");
		Check(pct('M', 0.9) >= 2000.0, "relief v1.0.130 : chaines, crêtes au-dela de 2000 m");
		Check(pct('*', 1.0) >= 3200.0 && pct('*', 1.0) <= 3550.0, "relief v1.0.130 : plus haut sommet entre 3200 et 3550 m (Aneto 3404 m)");
		Check(pct('.', 0.95) >= 250.0, "relief v1.0.130 : grandes collines dans les plaines");
		BuildMacroRivers(g);
		BuildMacroRoads(g);
		size_t cut = 0;
		for (const std::string& wmsg : g.report.warnings) cut += wmsg.find("pas de chemin") != std::string::npos ? 1 : 0;
		Check(cut == 0, "relief v1.0.130 : toutes les routes du lore tracees (cols)");
	}

	/// Lot carte v1.0.132 (décision du 19/11/2026 : tours, châteaux, phares, cascades et ponts
	/// avec une vraie forme générée) : genres au master, Château de Garundel bâti (enceinte,
	/// donjon couvert, logis, porte en arche, dalles marchables), Tour Carrée de la Lune Noire
	/// haute (≥ 60 m) ; cascades : trois vasques ; murs et sols par le catalogue de pièces.
	void TestLieuxBatisV1132()
	{
		using namespace tools::world_gen;
		GlobalWorld g;
		std::string err;
		const bool ok = LoadWorldMaster(LCDLLN_CONTENT_DIR, "royaumes", g.master, err);
		Check(ok, "lieux batis v1.0.132 : master royaumes charge");
		if (!ok) return;
		std::map<std::string, int> kinds;
		for (const PoiDef& p : g.master.pois) ++kinds[p.kind];
		Check(kinds["tour"] >= 30 && kinds["chateau"] >= 6 && kinds["phare"] >= 10 && kinds["cascade"] >= 8 && kinds["pont"] >= 6,
			"lieux batis v1.0.132 : tours, chateaux, phares, cascades et ponts au master");
		BuildMacroTerrain(g); BuildMacroRivers(g); BuildMacroRoads(g);
		auto gen = [&](const char* id) {
			auto w = std::make_unique<World>();
			int n = 0, e = 0;
			ParseCellId(id, n, e);
			InitCell(*w, g, { n, e });
			BuildPlaces(*w); BuildCellTerrain(*w); FlattenSettlements(*w); CarveWater(*w); ApplyRoads(*w); FillSeaPockets(*w);
			std::string e2;
			ImportLegacyContent(*w, e2);
			BuildSettlements(*w); BuildLandmarks(*w); BuildBridges(*w);
			return w;
		};
		auto count = [](const World& w, const char* mesh, uint8_t mask) {
			int c = 0;
			for (const ScatterDef& s : w.scatter) c += (s.mesh.find(mesh) != std::string::npos && (s.flags & mask) == mask) ? 1 : 0;
			return c;
		};
		{
			auto w = gen("S001_E004");
			Check(w->report.landmarks >= 1 && count(*w, "Wall_UnevenBrick_Straight", 3u) >= 200 && count(*w, "Roof_Tower_RoundTiles", 0u) >= 5
					&& count(*w, "Roof_RoundTiles_8x12", 0u) == 1 && count(*w, "Wall_Arch", 0u) >= 1 && count(*w, "Floor_Brick", 3u) >= 20,
				"lieux batis v1.0.132 : Chateau de Garundel (enceinte, 4 tours et donjon couverts, logis, porte, dalles marchables)");
		}
		{
			auto w = gen("S004_E020");
			double top = 0.0;
			for (const ScatterDef& s : w->scatter) if (s.mesh.find("Wall_UnevenBrick") != std::string::npos) top = std::max(top, s.yOffset);
			Check(w->report.landmarks >= 1 && top >= 60.0, "lieux batis v1.0.132 : Tour Carree de la Lune Noire haute de plus de 60 m");
		}
		{
			auto w = gen("N016_E010");
			int vasques = 0;
			for (const Lake& l : w->lakes) vasques += l.name.find("_vasque_") != std::string::npos ? 1 : 0;
			Check(vasques == 3, "lieux batis v1.0.132 : Cascade de Hazol, trois vasques en gradins");
		}
	}

	/// v1.0.140 (demande du 25/11/2026 : « le palais de l'empereur est sur une montagne ») :
	/// Lhynn en gradins (relief `acropole_lhynn`). Profil pur (plateforme à +80 m, talus
	/// linéaires, gradins de 20 m, pied à 296 m, rampe de pente 0,6 dans l'axe de l'escalier) ;
	/// cellule N001_W011 générée : sommet (plateforme de 56 m) et grand-place aux altitudes prévues, plateau de la
	/// ville basse inchangé (mer + 5 m), palais bâti (façade, 4 flèches, trône) avec collision
	/// du catalogue, 11 volées d'escalier, aucune maison sur la plateforme ; seule Lhynn a une
	/// acropole. Retours du propriétaire : ville dense et faubourgs, port, champs nombreux.
	void TestAcropoleLhynnV1140()
	{
		using namespace tools::world_gen;
		GlobalWorld g;
		std::string err;
		const bool ok = LoadWorldMaster(LCDLLN_CONTENT_DIR, "royaumes", g.master, err);
		Check(ok, "acropole v1.0.140 : master royaumes charge");
		if (!ok) return;
		const CityDef* lm = nullptr;
		int acropoles = 0;
		for (const CityDef& c : g.master.cities)
		{
			if (c.id == "ville_lhynn") lm = &c;
			acropoles += c.acropole.enabled ? 1 : 0;
		}
		// v1.0.144 : Feyhin Lokcthat est la seconde ville en gradins (TestFeyhinLokcthatV1144).
		Check(lm && lm->acropole.enabled && acropoles == 2, "acropole v1.0.140 : Lhynn ville en gradins (avec Feyhin Lokcthat, v1.0.144)");
		if (!lm || !lm->acropole.enabled) return;
		const AcropoleShape& a = lm->acropole;
		const auto ctr = engine::world::cells::CellCenter({ lm->n, lm->e });
		const Vec2 cityC{ ctr.x + lm->positionXM, ctr.z + lm->positionZM };
		Check(std::fabs(a.summit.x - (cityC.x - 104.0)) < 1e-6 && std::fabs(a.summit.z - cityC.z) < 1e-6
				&& std::fabs(a.stairDir.x - 1.0) < 1e-9 && std::fabs(a.FootRadiusM() - 310.0) < 1e-9,
			"acropole v1.0.145 : sommet 104 m a l'ouest de la ville, escalier vers l'est, pied a 310 m (plateforme de 70 m)");
		Check(std::fabs(AcropoleTerrace(a, 0.0) - 80.0) < 1e-9 && std::fabs(AcropoleTerrace(a, 69.0) - 80.0) < 1e-9
				&& std::fabs(AcropoleTerrace(a, 82.0) - 70.0) < 1e-9 && std::fabs(AcropoleTerrace(a, 118.0) - 60.0) < 1e-9
				&& std::fabs(AcropoleTerrace(a, 192.0) - 40.0) < 1e-9 && AcropoleTerrace(a, 372.0) == 0.0,
			"acropole v1.0.145 : profil des gradins (plateforme de 70 m a 80, talus, 60, 40, pied)");
		bool walkable = true;
		for (double d = 0.0; d < 300.0; d += 0.5)
			walkable = walkable && std::fabs(AcropoleTerrace(a, d + 0.5) - AcropoleTerrace(a, d)) <= 0.5 * 0.84 + 1e-9;
		Check(walkable, "acropole v1.0.140 : talus a 40 deg au plus (praticables)");
		const Vec2 s84 = a.summit + a.stairDir * 84.0;
		Check(std::fabs(AcropoleOffset(a, s84) - (80.0 - 0.6 * 14.0)) < 1e-6 && std::fabs(AcropoleOffset(a, a.summit + a.stairDir * 104.0) - 60.0) < 1e-6,
			"acropole v1.0.145 : rampe de l'escalier (pente 0,6 jusqu'au niveau de la grand-place, pied a 104 m)");
		BuildMacroTerrain(g); BuildMacroRivers(g); BuildMacroRoads(g); BuildMacroSeaRoutes(g); // pleine mer (port)
		auto w = std::make_unique<World>();
		InitCell(*w, g, { lm->n, lm->e });
		BuildPlaces(*w); BuildCellTerrain(*w); FlattenSettlements(*w); CarveWater(*w); ApplyRoads(*w); FillSeaPockets(*w);
		std::string e2;
		ImportLegacyContent(*w, e2);
		BuildSettlements(*w); BuildLandmarks(*w);
		const CityDef* c = nullptr;
		for (const CityDef& x : w->cities) if (x.id == "ville_lhynn") c = &x;
		Check(c != nullptr, "acropole v1.0.140 : Lhynn dans la cellule");
		if (c == nullptr) return;
		const double sea = g.master.scale.seaLevelM;
		Check(std::fabs(c->plateauY - (sea + 5.0)) < 1e-6, "acropole v1.0.140 : plateau de la ville basse inchange (mer + 5 m)");
		Check(std::fabs(w->HeightAt(a.summit) - (c->plateauY + 80.0)) < 1.5 && std::fabs(w->HeightAt(c->center) - (c->plateauY + 60.0)) < 1.5,
			"acropole v1.0.140 : palais a +80 m, grand-place a +60 m");
		double maxGrade = 0.0;
		for (double d = a.topRadiusM + 1.0; d < a.topRadiusM + 32.0; d += 2.0)
			maxGrade = std::max(maxGrade, std::fabs(w->HeightAt(a.summit + a.stairDir * (d + 2.0)) - w->HeightAt(a.summit + a.stairDir * d)) / 2.0);
		Check(maxGrade <= 0.7, "acropole v1.0.140 : rampe de l'escalier praticable (pente <= 0,7)");
		auto count = [&](const char* mesh, uint8_t flags) {
			int n = 0;
			for (const ScatterDef& s : w->scatter) n += (s.mesh.find(mesh) != std::string::npos && s.flags == flags) ? 1 : 0;
			return n;
		};
		Check(count("Palace_Imperial_Facade_1", 7u) == 1 && count("Palace_Imperial_Spire_1", 7u) == 4 && count("Throne_Wood_1", 1u) == 1
				&& count("Stairs_Monumental_1", 0u) == 11,
			"acropole v1.0.140 : palais bati (facade, 4 fleches, trone) et 11 volees d'escalier");
		// v1.0.145 (BD-T1 p.28, BD-T3 p.24) : salle du trône en longue nef couverte, porte
		// sculptée, estrade pyramidale, statues colossales, trône en hauteur sur l'estrade.
		{
			double throneY = -1.0, daisY = -1.0;
			Vec2 doorP{}, daisP{};
			for (const ScatterDef& s : w->scatter)
			{
				if (s.mesh.find("/Throne_Wood_1.gltf") != std::string::npos) throneY = s.yOffset;
				if (s.mesh.find("/Throne_Dais_Imperial_1.gltf") != std::string::npos) { daisY = s.yOffset; daisP = s.position; }
				if (s.mesh.find("/Door_Throne_Imperial_1.gltf") != std::string::npos) doorP = s.position;
			}
			const double nave = std::hypot(doorP.x - daisP.x, doorP.z - daisP.z);
			int naveWin = 0;
			for (const ScatterDef& s : w->scatter)
				naveWin += (s.mesh.find("Wall_UnevenBrick_Window_Thin_Round") != std::string::npos
					&& std::hypot(s.position.x - a.summit.x, s.position.z - a.summit.z) < a.topRadiusM) ? 1 : 0;
			std::fprintf(stderr, "  lhynn v1.0.145 : porte -> estrade %.1f m, trone a +%.2f m, baies %d\n", nave, throneY, naveWin);
			Check(count("Door_Throne_Imperial_1", 3u) == 1 && count("Throne_Dais_Imperial_1", 3u) == 1
					&& count("Statue_Hall_Hooded_1", 3u) >= 8 && count("Palace_Hall_Roof_1", 0u) == 1 && count("Window_Rose_1", 0u) >= 1,
				"lhynn v1.0.145 : nef de la salle du trone (porte sculptee, estrade, statues, toiture, rosace)");
			Check(nave > 50.0 && daisY >= 0.0 && throneY > 3.5 && naveWin >= 20,
				"lhynn v1.0.145 : nef de plus de 50 m, trone sur l'estrade (> 3,5 m), hautes baies");
		}
		bool clear = true;
		for (const BuildingPlacementDef& b : w->buildings)
			clear = clear && std::hypot(b.position.x - a.summit.x, b.position.z - a.summit.z) > a.topRadiusM;
		Check(clear, "acropole v1.0.140 : aucune maison sur la plateforme du palais");
		// Retours du propriétaire (« c'est la capitale ») : rues en arc sur les replats et faubourgs
		// à la place des champs, ville dense (121 bâtiments avant ces retours).
		int houses = 0;
		for (const BuildingPlacementDef& b : w->buildings)
			houses += b.cityId == "ville_lhynn" ? 1 : 0;
		Check(houses >= 450, "acropole v1.0.140 : capitale dense, faubourgs compris (au moins 450 batiments)");
		// Retours du propriétaire (« on ne voit pas le port ! », « rajoute plus de champs ») :
		// port avec navires à quai et grues ; champs de la capitale repoussés hors des faubourgs.
		Check(count("Ship_Cog_1", 0u) >= 4 && count("Crane_Wood_1", 1u) == 2 && count("Boardwalk_Deck_1", 3u) >= 100,
			"acropole v1.0.140 : port de Lhynn (navires amarres, grues, jetees)");
		int depots = 0;
		for (const BuildingPlacementDef& b : w->buildings) depots += b.displayName.rfind("Entrepot", 0) == 0 ? 1 : 0;
		Check(depots >= 4, "acropole v1.0.140 : entrepots du port poses (esplanade reservee jusqu'a 20 m seulement)");
		int crops = 0;
		for (const ScatterDef& sd : w->scatter) crops += sd.mesh.find("Crop_") != std::string::npos ? 1 : 0;
		Check(crops >= 1500, "acropole v1.0.140 : champs nombreux autour de la capitale");
		std::ifstream cat(std::string(LCDLLN_CONTENT_DIR) + "/collision/building_pieces.json");
		const std::string txt((std::istreambuf_iterator<char>(cat)), std::istreambuf_iterator<char>());
		Check(txt.find("\"palace_imperial_facade_1\"") != std::string::npos && txt.find("\"palace_imperial_spire_1\"") != std::string::npos,
			"acropole v1.0.140 : facade et fleche au catalogue de collision");
		Check(txt.find("\"door_throne_imperial_1\"") != std::string::npos && txt.find("\"throne_dais_imperial_1\"") != std::string::npos
				&& txt.find("\"statue_hall_hooded_1\"") != std::string::npos,
			"lhynn v1.0.145 : porte, estrade et statues de la nef au catalogue de collision");
	}

	/// v1.0.143 — Magistrya, ville-tour (BD-T2 p.19-27, LORE_BD §16.69) : aiguille de
	/// 600 m en cône étroit couverte de bâtiments distincts, cages d'escalier praticables du socle
	/// au palais (volées continues, paliers, rocher toujours dessous, rien dans les cages), lac
	/// centré et île hors de l'eau, ponton jusqu'à la rive, routes arrêtées sur la rive, geôles
	/// (prison), palais du Magister posé à plat au sommet, graphe des PNJ en 3D et routines à
	/// altitude réelle.
	/// v1.0.148 — Magistrya, décisions du propriétaire du 06/12/2026 (LORE_BD §16.74), sur la
	/// cellule déjà générée par TestVilleTourMagistryaV1143 (bâti, palais, population) : lac de
	/// 320 m (Q1 b) ; garde-corps du ponton solides et continus (Q4 a, franchissables en sautant :
	/// character_controller_stepup_tests) ; aucun commerce sur l'île ni au socle, une échoppe par
	/// service sur un palier de la tour en trois bandes (Q9 a), auberge au milieu de la tour
	/// (Q2), marchands et aubergiste à l'altitude réelle de leur palier, écurie sur la rive
	/// (Q3 a) ; plongeoir au sommet derrière le laboratoire (Q5 a) et défi de saut pour l'exploit
	/// secret (Q6 a, Q7 b) ; dégâts de chute : fall_tracker_tests (Q8 b).
	void TestMagistryaLacCommercesPlongeoirV1148(const tools::world_gen::World& w, const tools::world_gen::TowerShape& t,
		double socleY, const tools::world_gen::Lake& lake)
	{
		using namespace tools::world_gen;
		const Vec2 o = t.center;
		const double R = t.SocleR(), summitY = socleY + t.heightM;
		auto rOf = [&](Vec2 p) { return std::hypot(p.x - o.x, p.z - o.z); };
		auto yOf = [&](const ScatterDef& sc) { return w.HeightAt(sc.position) + sc.yOffset; };
		Check(std::fabs(t.lakeRadiusM - 240.0) < 1e-9 && std::fabs(lake.radiusM - 240.0) < 1e-9 && lake.marsh,
			"magistrya MAG-06 : marais de 240 m de rayon");
		// Garde-corps du ponton : solides (pièce du catalogue), des deux côtés, tous les 2 m
		// (couloir du ponton, au-delà du débarcadère).
		const Vec2 en{ std::cos(t.entryRad), std::sin(t.entryRad) };
		auto onPier = [&](Vec2 p) {
			const Vec2 d = p - o;
			const double along = d.x * en.x + d.z * en.z, side = std::fabs(d.x * -en.z + d.z * en.x);
			return along > t.baseRadiusM + 1.0 + kTowerLandingDeckM && along < lake.radiusM * 1.3 && side < 4.0;
		};
		int fences = 0, solidFences = 0, deck = 0;
		for (const ScatterDef& sc : w.scatter)
		{
			if (!onPier(sc.position)) continue;
			deck += sc.mesh == "meshes/props/Boardwalk_Deck_1.gltf" ? 1 : 0;
			if (sc.mesh != "meshes/props/Prop_WoodenFence_Single.gltf") continue;
			++fences;
			solidFences += (sc.flags & 3u) == 3u ? 1 : 0;
		}
		Check(fences >= 2 * (deck / 3) - 2 && solidFences == fences && fences > 80,
			"magistrya v1.0.148 : garde-corps du ponton solides et continus des deux cotes (Q4 a)");
		// Aucun étal ni bâtiment de commerce sur l'île (socle) ni autour sur la rive.
		int stalls = 0;
		for (const ScatterDef& sc : w.scatter)
			if ((sc.mesh.find("/Stall_Empty.gltf") != std::string::npos || sc.mesh.find("/Awning_Striped_1.gltf") != std::string::npos)
				&& rOf(sc.position) < lake.radiusM + 400.0) ++stalls;
		Check(stalls == 0, "magistrya v1.0.148 : aucun etal sur l'ile ni autour (commerces dans la tour)");
		// Enseignes : une par service (hors prison, cimetière) ; écurie sur la rive ; les autres
		// sur un palier de la tour, dans leur bande de hauteur ; auberge au milieu de la tour.
		struct Expect { const char* svc; double lo, hi; };
		const Expect expected[] = {
			// MAG-06 : bandes proportionnelles à la hauteur (4 %, 25 %, 58,3 %).
			{ "marche", 16.0, 100.0 }, { "potions", 16.0, 100.0 },
			{ "armes", 100.0, 233.2 }, { "armures", 100.0, 233.2 }, { "forgeron", 100.0, 233.2 }, { "infirmerie", 100.0, 233.2 },
			{ "auberge", 166.0, 233.2 },
			{ "banque", 233.2, 400.0 }, { "guilde", 233.2, 400.0 }, { "temple", 233.2, 400.0 }, { "ecole_magie", 233.2, 400.0 } };
		bool signsOk = true;
		for (const Expect& e : expected)
		{
			int n = 0;
			for (const ScatterDef& sc : w.scatter)
			{
				if (sc.mesh != std::string("meshes/props/Sign_Service_") + e.svc + ".gltf") continue;
				++n;
				const double h = yOf(sc) - socleY;
				signsOk = signsOk && h >= e.lo - 1e-6 && h < e.hi && rOf(sc.position) < t.baseRadiusM;
			}
			if (n != 1) { std::printf("  enseigne %s : %d\n", e.svc, n); signsOk = false; }
		}
		Check(signsOk, "magistrya v1.0.148 : une echoppe par service sur un palier, dans sa bande (bas, milieu, haut), auberge au milieu");
		int stable = 0;
		for (const ScatterDef& sc : w.scatter)
			if (sc.mesh == "meshes/props/Sign_Service_ecurie.gltf" && rOf(sc.position) > lake.radiusM && !w.IsWater(sc.position)) ++stable;
		Check(stable == 1, "magistrya v1.0.148 : ecurie sur la rive (Q3 a)");
		// Marchands et aubergiste à l'altitude réelle de leur palier (poste à un point).
		int floorMerchants = 0;
		bool innOk = false, postsOk = true;
		for (const SpawnerDef& sp : w.spawners)
		{
			const bool merchant = sp.id.find("amb_sauken_glude_of_magistrya_marchand_") == 0;
			const bool inn = sp.id == "amb_sauken_glude_of_magistrya_aubergiste";
			if (!merchant && !inn) continue;
			if (sp.realHeight)
			{
				postsOk = postsOk && sp.routineKind == "post" && sp.path.size() == 1 && sp.pathY.size() == 1
					&& std::fabs(sp.pathY[0] - sp.y) < 1e-9 && sp.y > socleY + 20.0 && sp.agendaProfession.empty();
				floorMerchants += merchant ? 1 : 0;
			}
			if (inn) innOk = sp.realHeight && sp.y - socleY > 166.0 && sp.y - socleY < 233.2;
		}
		Check(floorMerchants == 10 && postsOk, "magistrya v1.0.148 : marchands des echoppes a l'altitude reelle de leur palier");
		Check(innOk, "magistrya v1.0.148 : aubergiste au milieu de la tour");
		bool respawnOk = false;
		for (const RespawnDef& r : w.respawns)
			if (r.type == "inn" && rOf(r.position) < t.baseRadiusM) respawnOk = r.y - socleY > 166.0 && r.y - socleY < 234.0;
		Check(respawnOk, "magistrya v1.0.148 : reapparition a l'auberge sur son palier");
		// Plongeoir : dalles hors du parapet du palais, à l'opposé du portail, au niveau du sommet.
		const Vec2 bd{ std::cos(TowerBoardRad(t.entryRad)), std::sin(TowerBoardRad(t.entryRad)) };
		int boardTiles = 0;
		for (const ScatterDef& sc : w.scatter)
		{
			if (sc.mesh != "meshes/props/Bridge_Stone_Deck_1.gltf") continue;
			const Vec2 d = sc.position - o;
			const double along = d.x * bd.x + d.z * bd.z, side = std::fabs(d.x * -bd.z + d.z * bd.x);
			if (along > t.topRadiusM + 1.0 && side < 1.0 && std::fabs(yOf(sc) - summitY) < 0.1) ++boardTiles;
		}
		Check(boardTiles >= 3, "magistrya v1.0.148 : plongeoir de pierre en saillie au sommet, derriere le laboratoire (Q5 a)");
		// Défi de saut : bout du plongeoir, sommet, lac et exploit.
		Check(w.jumpChallenges.size() == 1, "magistrya v1.0.148 : un defi de saut dans la cellule");
		if (w.jumpChallenges.size() == 1)
		{
			const World::JumpChallenge& jc = w.jumpChallenges.front();
			Check(jc.exploitCode == std::string("exploit_six_cents_metres_de_foi") && std::fabs(jc.summitY - summitY) < 1e-6
					&& std::fabs(jc.waterY - lake.waterY) < 1e-6 && std::fabs(jc.socleRadiusM - R) < 1e-6 && std::fabs(jc.lakeRadiusM - lake.radiusM) < 1e-6
					&& std::fabs(rOf(jc.boardTip) - (t.topRadiusM - 0.5 + kTowerBoardLengthM)) < 1e-6,
				"magistrya v1.0.148 : defi du plongeoir (exploit, sommet, lac, socle, bout de la planche)");
			// Trajectoire d'un joueur qui s'élance en courant (13 m/s, gravité 20 m/s², vitesse
			// limite 55 m/s) : elle passe devant les façades de l'aiguille et finit dans le lac.
			bool clear = true;
			double r = 0.0, fallen = 0.0, vy = 0.0;
			for (double tt = 0.0; fallen < t.heightM + 1.6; tt += 0.01)
			{
				vy = std::min(55.0, vy + 20.0 * 0.01);
				fallen += vy * 0.01;
				r = rOf(jc.boardTip) + 13.0 * tt;
				const double h = t.heightM - fallen;
				if (h > 0.0 && r < t.EnvelopeR(h) + 1.0) clear = false;
			}
			Check(clear && r > R + 10.0 && r < lake.radiusM - 20.0, "magistrya v1.0.148 : un saut en courant du plongeoir finit dans le lac");
		}
	}

	void TestVilleTourMagistryaV1143()
	{
		using namespace tools::world_gen;
		GlobalWorld g;
		std::string err;
		const bool ok = LoadWorldMaster(LCDLLN_CONTENT_DIR, "royaumes", g.master, err);
		Check(ok, "ville-tour v1.0.143 : master royaumes charge");
		if (!ok) return;
		const CityDef* mc = nullptr;
		int towers = 0;
		for (const CityDef& c : g.master.cities)
		{
			if (c.id == "sauken_glude_of_magistrya") mc = &c;
			towers += c.tower.enabled ? 1 : 0;
		}
		Check(mc && mc->tower.enabled && mc->layout == "ville_tour" && towers == 1, "ville-tour v1.0.143 : Magistrya seule ville-tour");
		if (!mc || !mc->tower.enabled) return;
		const TowerShape& t = mc->tower;
		// Playtest MAG-02 (14/12/2026) : arrivée des téléportations sur la place du socle (hors de
		// l'aiguille et du palais), entre l'enveloppe des façades et le bord du socle.
		{
			// MAG-06 : place au milieu du débarcadère de bois, devant la cage 0.
			const Vec2 arr = TowerPlazaPoint(t);
			const double r = std::hypot(arr.x - t.center.x, arr.z - t.center.z);
			Check(r > t.baseRadiusM + 3.0 && r < t.baseRadiusM + 1.0 + kTowerLandingDeckM - 3.0,
				"ville-tour MAG-02 : arrivee des teleportations sur le debarcadere, hors de l'aiguille");
		}
		const int T = t.Tiers();
		const double Ht = t.TierM(), halfG = t.shaftM * 0.5;
		// Silhouette (MAG-06, 21/12/2026) : 400 m, cône étroit (95 m au pied, 30 m au sommet),
		// niveaux de 12,5 m.
		Check(std::fabs(t.heightM - 400.0) < 1e-9 && std::fabs(t.EnvelopeR(0.0) - 95.0) < 1e-9 && std::fabs(t.EnvelopeR(400.0) - 30.0) < 1e-9
				&& T == 32 && std::fabs(Ht - 12.5) < 1e-9 && t.SplitTier() == 16,
			"ville-tour MAG-06 : aiguille de 400 m, rayons 95 -> 30 m, 32 niveaux de 12,5 m");
		Check(std::fabs(TowerOffset(t, t.center) - (400.0 - 0.5)) < 1e-9 && TowerOffset(t, t.center + Vec2{ t.SocleR() + 1.0, 0.0 }) < -1e8
				&& std::fabs(TowerOffset(t, t.center + Vec2{ t.baseRadiusM + 5.0, 0.0 })) < 1e-9,
			"ville-tour v1.0.143 : rocher sous le dallage du sommet, socle plat, rien au-dela du socle");
		// Cages d'escalier (fonctions pures) : volées continues, paliers sous chaque arrivée et
		// chaque départ, rocher toujours sous les volées et les paliers, cages dans l'enveloppe.
		const double rise = Ht / 3.0;
		int toSummit = 0, flightsTotal = 0;
		bool continuous = true, rockBelow = true, inside = true, stepsOk = true;
		for (int j = 0; j < t.shaftsLow; ++j)
		{
			const std::vector<TowerFlight> fl = TowerShaftFlights(t, j);
			const std::vector<TowerLanding> la = TowerShaftLandings(t, j);
			flightsTotal += static_cast<int>(fl.size());
			if (TowerShaftTiers(t, j) == T) ++toSummit;
			continuous = continuous && la.size() == fl.size() + 1 && !fl.empty();
			const double a = TowerShaftAngle(t, j);
			const Vec2 u{ std::cos(a), std::sin(a) }, v{ -u.z, u.x };
			auto rockAt = [&](double r, double s) { return TowerOffset(t, t.center + u * r + v * s); };
			for (size_t g2 = 0; g2 < fl.size(); ++g2)
			{
				const TowerFlight& f = fl[g2];
				stepsOk = stepsOk && std::fabs(f.rise - rise) < 1e-9 && std::fabs(f.yBottom - g2 * rise) < 1e-6
					&& std::fabs(std::fabs(f.rTop - f.rBottom) - (kTowerStairFrontM + kTowerStairBackM) * TowerStairScale(t)) < 1e-9;
				const TowerLanding& lo = la[g2];
				const TowerLanding& hi = la[g2 + 1];
				continuous = continuous && f.rBottom >= lo.rIn - 1e-9 && f.rBottom <= lo.rOut + 1e-9 && std::fabs(lo.y - f.yBottom) < 1e-9
					&& f.rTop >= hi.rIn - 1e-9 && f.rTop <= hi.rOut + 1e-9 && std::fabs(hi.y - (f.yBottom + f.rise)) < 1e-9
					&& std::fabs(f.lane) + kTowerStairHalfWidthM * TowerStairScale(t) <= halfG;
				if (f.level > 0)
					for (double s : { -halfG, halfG })
						rockBelow = rockBelow && rockAt(std::min(f.rBottom, f.rTop), s) <= f.yBottom + 1e-6 && rockAt(std::max(f.rBottom, f.rTop), s) <= f.yBottom + 1e-6;
				inside = inside && std::max(f.rBottom, f.rTop) <= TowerShaftOuterR(t, f.tier) + 1e-9;
			}
			for (const TowerLanding& L0 : la)
			{
				if (L0.level > 0)
					for (double s : { -halfG, halfG })
						rockBelow = rockBelow && rockAt(L0.rIn, s) <= L0.y - 1.0 && rockAt(L0.rOut, s) <= L0.y - 1.0;
				inside = inside && L0.rOut <= TowerShaftOuterR(t, std::max(0, (L0.level - 1) / 3)) + 1e-9 && L0.rOut - L0.rIn >= kTowerLandingM - 1e-9;
			}
			if (TowerShaftTiers(t, j) == T) continuous = continuous && std::fabs(la.back().y - t.heightM) < 1e-6;
		}
		Check(continuous && stepsOk, "ville-tour v1.0.143 : volees d'un tiers de niveau, paliers continus sous chaque arrivee et chaque depart");
		Check(rockBelow, "ville-tour v1.0.143 : rocher toujours sous les volees et les paliers des cages");
		Check(inside, "ville-tour v1.0.143 : cages en retrait des facades voisines");
		Check(toSummit == 11, "ville-tour v1.0.143 : onze cages jusqu'au palais (la douzieme s'arrete sous le laboratoire)");
		BuildMacroTerrain(g); BuildMacroRivers(g); BuildMacroRoads(g);
		const Lake* lake = nullptr;
		for (const Lake& l : g.lakes) if (l.name == "lac_sauken_glude_of_magistrya") lake = &l;
		int caseLakes = 0;
		for (const Lake& l : g.lakes)
			caseLakes += (std::fabs(l.center.x - t.center.x) < 5000.0 && std::fabs(l.center.z - t.center.z) < 5000.0) ? 1 : 0;
		Check(lake && std::hypot(lake->center.x - t.center.x, lake->center.z - t.center.z) < 1e-6 && caseLakes == 1
				&& std::fabs(lake->islandRadiusM - (t.baseRadiusM + 1.0)) < 1e-9 && lake->marsh,
			"ville-tour MAG-06 : marais centre sur l'aiguille (seul lac de la case), l'eau au pied des facades");
		if (!lake) return;
		auto w = std::make_unique<World>();
		InitCell(*w, g, { mc->n, mc->e });
		BuildPlaces(*w); BuildCellTerrain(*w); FlattenSettlements(*w); CarveWater(*w); ApplyRoads(*w); FillSeaPockets(*w);
		std::string e2;
		ImportLegacyContent(*w, e2);
		BuildSettlements(*w); BuildLandmarks(*w);
		const CityDef* c = nullptr;
		for (const CityDef& x : w->cities) if (x.id == "sauken_glude_of_magistrya") c = &x;
		Check(c != nullptr, "ville-tour v1.0.143 : Magistrya dans la cellule");
		if (c == nullptr) return;
		const double socleY = c->plateauY, summitY = socleY + t.heightM;
		Check(std::fabs(socleY - (lake->waterY + kTowerSocleAboveWaterM)) < 1e-6 && std::fabs(c->radiusM - t.SocleR()) < 1e-6,
			"ville-tour v1.0.143 : socle au ras du lac, rayon de la ville = socle");
		const Vec2 entry{ std::cos(t.entryRad), std::sin(t.entryRad) };
		Check(std::fabs(w->HeightAt(t.center) - (summitY - 0.5)) < 1.5 && std::fabs(w->HeightAt(t.center + entry * (t.SocleR() - 6.0)) - socleY) < 1.0,
			"ville-tour v1.0.143 : rocher du sommet sous le dallage, socle au pied du ponton");
		// MAG-06 : plus de quai circulaire : l'eau du marais vient sous la galerie de bois, au pied
		// des façades ; marais peu profond (lit à 1,2 m), îlots de vase, fosse sous le plongeoir.
		Check(!w->IsWater(t.center + Vec2{ t.baseRadiusM - 2.0, 0.0 }) && w->IsWater(t.center + Vec2{ t.baseRadiusM + 3.0, 0.0 })
				&& w->IsWater(t.center + Vec2{ t.SocleR() + 60.0, 0.0 }),
			"ville-tour MAG-06 : l'eau au pied des facades, le marais entoure l'aiguille");
		{
			int open = 0, islets = 0, shallow = 0, pool = 0, poolDeep = 0;
			for (double x = -lake->radiusM; x <= lake->radiusM; x += 6.0)
				for (double z = -lake->radiusM; z <= lake->radiusM; z += 6.0)
				{
					const double d = std::hypot(x, z);
					if (d < t.baseRadiusM + 75.0 || d > lake->radiusM * 0.9 - 8.0) continue;
					const double depth = lake->waterY - w->HeightAt(t.center + Vec2{ x, z });
					if (lake->InDeepPool(x, z)) { ++pool; poolDeep += depth > kTowerPoolDepthM - 0.8 ? 1 : 0; continue; }
					++open;
					islets += depth < 0.0 ? 1 : 0;
					shallow += depth >= 0.0 && depth < kTowerMarshDepthM + 0.3 ? 1 : 0;
				}
			std::printf("  marais : %d points, %d ilots, %d peu profonds, fosse %d (%d profonds)\n", open, islets, shallow, pool, poolDeep);
			Check(open > 100 && islets > open / 20 && islets < open / 2 && islets + shallow >= open - open / 50 && pool > 20 && poolDeep >= pool - pool / 20,
				"ville-tour MAG-06 : marais peu profond, ilots de vase, fosse profonde sous le plongeoir");
			// MAG-09 (22/12/2026) : îlots herbeux qui émergent nettement (≥ 30 cm pour un tiers d'entre eux).
			int high = 0;
			for (double x = -lake->radiusM; x <= lake->radiusM; x += 6.0)
				for (double z = -lake->radiusM; z <= lake->radiusM; z += 6.0)
				{
					const double d = std::hypot(x, z);
					if (d < t.baseRadiusM + 75.0 || d > lake->radiusM * 0.9 - 8.0 || lake->InDeepPool(x, z)) continue;
					high += lake->waterY - w->HeightAt(t.center + Vec2{ x, z }) < -0.3 ? 1 : 0;
				}
			Check(high * 3 >= islets, "ville-tour MAG-09 : ilots qui emergent nettement du marais");
		}
		// MAG-07 (22/12/2026) : arrivée des téléportations (place du débarcadère) sur un sol à fleur
		// du plancher, pas dans l'eau sous les planches. MAG-08 : sous la galerie, plus aucun liseré
		// de roche au-dessus de l'eau (hors débarcadère et salle des geôles).
		{
			const Vec2 plaza = TowerPlazaPoint(t);
			const bool onDeck = w->HeightAt(plaza) > lake->waterY + 1.0 && std::fabs(w->HeightAt(plaza) - (socleY - 0.05)) < 0.35;
			const double stepA = 2.0 * 3.14159265358979 / std::max(1, t.shaftsLow);
			const double prisonA = t.entryRad - stepA * 2.5;
			int rim = 0, dryRim = 0;
			for (int k = 0; k < 240; ++k)
			{
				const double a = k * 2.0 * 3.14159265358979 / 240.0;
				const double r = t.baseRadiusM + 1.0 + 1.5;
				if (std::fabs(std::remainder(a - t.entryRad, 2.0 * 3.14159265358979)) * r < kTowerLandingHalfM + 3.0) continue;
				if (std::fabs(std::remainder(a - prisonA, 2.0 * 3.14159265358979)) * r < kTowerPrisonWidthM * 0.5 + 6.0) continue;
				++rim;
				dryRim += w->HeightAt(t.center + Vec2{ std::cos(a), std::sin(a) } * r) > lake->waterY - 0.1 ? 1 : 0;
			}
			std::printf("  debarcadere : sol %.2f m (socle %.2f) ; pied de la galerie : %d/%d points hors de l'eau\n",
				w->HeightAt(plaza), socleY, dryRim, rim);
			Check(onDeck, "ville-tour MAG-07 : arrivee des teleportations sur le debarcadere (sol a fleur du plancher)");
			Check(rim > 150 && dryRim == 0, "ville-tour MAG-08 : plus de lisere de roche au-dessus de l'eau sous la galerie");
			// MAG-10 (23/12/2026) : du pied des façades à la galerie, tout le sol est planchéié
			// (sauf le soubassement de pierre de la salle des geôles).  Tolérance : raccords d'angle du débarcadère (quelques cm²).
			int seen = 0, bare = 0;
			std::vector<const ScatterDef*> planks;
			for (const ScatterDef& s : w->scatter)
			{
				if (std::hypot(s.position.x - t.center.x, s.position.z - t.center.z) > t.baseRadiusM + 6.0) continue;
				if (s.mesh.find("/Boardwalk_Deck_1.gltf") != std::string::npos) planks.push_back(&s);
			}
			for (int k = 0; k < 720; ++k)
			{
				const double a = k * 2.0 * 3.14159265358979 / 720.0;
				// La plus en avant des façades possibles d'un bâtiment du bas (un niveau).
				for (double r = t.EnvelopeR(t.TierM()) + 0.1; r < t.baseRadiusM + 3.0; r += 0.5)
				{
					if (r > t.baseRadiusM && std::fabs(std::remainder(a - prisonA, 2.0 * 3.14159265358979)) * r < kTowerPrisonWidthM * 0.5 + 5.0) continue;
					const Vec2 q = t.center + Vec2{ std::cos(a), std::sin(a) } * r;
					bool covered = false;
					for (const ScatterDef* s : planks)
						covered = covered || std::hypot(s->position.x - q.x, s->position.z - q.z) < 1.42;
					++seen;
					bare += covered ? 0 : 1;
				}
			}
			std::printf("  pied des facades : %d/%d points sans planche\n", bare, seen);
			Check(seen > 1000 && bare <= 10, "ville-tour MAG-10 : planches de la galerie jusqu'au pied des facades");
		}
		auto count = [&](const char* mesh) {
			int n = 0;
			for (const ScatterDef& s : w->scatter) n += s.mesh.find(std::string("/") + mesh + ".gltf") != std::string::npos ? 1 : 0;
			return n;
		};
		// Budget (mesuré) : pièces de la ville-tour dans le rayon du socle.
		size_t towerPieces = 0;
		for (const ScatterDef& s : w->scatter)
			towerPieces += std::hypot(s.position.x - t.center.x, s.position.z - t.center.z) <= t.SocleR() ? 1 : 0;
		std::printf("  Magistrya : %zu pieces dans le socle (volees %d, dalles %d, toits %d, portes %d)\n", towerPieces,
			count("Stair_Interior_Rails"), count("Bridge_Stone_Deck_1"), count("Roof_Slate_4x4"), count("Door_1_Round"));
		Check(count("Stair_Interior_Rails") == flightsTotal, "ville-tour v1.0.143 : une volee posee par volee des cages");
		int walls = 0, families = 0;
		for (const char* f : { "Wall_Sandstone_", "Wall_OchreBrick_", "Wall_RedBrick_" })
		{
			int n = 0;
			for (const ScatterDef& s : w->scatter)
				n += s.mesh.find(f) != std::string::npos && std::hypot(s.position.x - t.center.x, s.position.z - t.center.z) < t.baseRadiusM + 1.0 ? 1 : 0;
			walls += n;
			families += n > 300 ? 1 : 0;
		}
		int pale = 0; // ni enduit blanc ni pierre grise : la ville est ocre orangé (BD-T2 p.19-20)
		for (const ScatterDef& s : w->scatter)
			pale += (s.mesh.find("/Wall_Plaster_") != std::string::npos || s.mesh.find("/Wall_DryStone_") != std::string::npos
				|| s.mesh.find("/Wall_UnevenBrick_") != std::string::npos) && std::hypot(s.position.x - t.center.x, s.position.z - t.center.z) <= t.SocleR() ? 1 : 0;
		Check(walls >= 6000 && families == 3 && pale == 0 && count("Roof_Slate_4x4") >= 800 && count("Turret_Corner_Ochre_1") >= 20,
			"ville-tour v1.0.143 : batiments distincts de pierre ocre (gres, brique ocre, brique rouge), toits a chaque retrait, tourelles d'angle");
		Check(count("Door_1_Round") >= 700 && count("Torch_Metal") >= 200 && towerPieces < 60000,
			"ville-tour v1.0.143 : portes decoratives sur les paliers, torches, budget de pieces tenu");
		// Façades et toits dans l'enveloppe, jamais dans le vide d'une cage ouverte.
		bool envelopeOk = true, shaftsClear = true;
		for (const ScatterDef& s : w->scatter)
		{
			const bool wall = s.mesh.find("/Wall_") != std::string::npos, roof = s.mesh.find("/Roof_Slate") != std::string::npos;
			if (!wall && !roof) continue;
			const Vec2 d = s.position - t.center;
			const double r = std::hypot(d.x, d.z);
			if (r >= t.baseRadiusM + 1.0) continue; // socle : geôles
			const double y = w->HeightAt(s.position) + s.yOffset - socleY;
			if (y >= t.heightM - 0.3) continue; // palais, sur la plateforme du sommet
			envelopeOk = envelopeOk && r <= t.EnvelopeR(y) + 0.6;
			const int k = std::clamp(static_cast<int>(std::floor((y + 0.2) / Ht)), 0, T - 1);
			for (int j = 0; j < t.shaftsLow; ++j)
			{
				if (!TowerShaftOpenAt(t, j, k)) continue;
				const double a = TowerShaftAngle(t, j);
				const Vec2 u{ std::cos(a), std::sin(a) }, v{ -u.z, u.x };
				const double along = d.x * u.x + d.z * u.z, side = d.x * v.x + d.z * v.z;
				if (along > TowerShaftOuterR(t, k) - 12.0 && along < TowerShaftOuterR(t, k) && std::fabs(side) < halfG - 0.05)
				{
					shaftsClear = false;
				}
			}
		}
		Check(envelopeOk, "ville-tour v1.0.143 : facades et toits dans l'enveloppe en cone (aucune saillie circulaire)");
		Check(shaftsClear, "ville-tour v1.0.143 : aucun mur ni toit dans le vide d'une cage ouverte");
		int houses = 0, inns = 0;
		for (const BuildingPlacementDef& b : w->buildings)
			if (b.cityId == c->id) { ++houses; inns += b.isInn ? 1 : 0; }
		// v1.0.148 : plus d'auberge au socle (auberge sur un palier, au milieu de la tour) ; lac de
		// 320 m : ponton d'environ 170 m (trois dalles de front tous les 2 m).
		Check(inns == 0 && houses == 0, "ville-tour v1.0.148 : aucun batiment au socle (auberge dans la tour)");
		// MAG-06 : débarcadère (7 × 8 dalles), galerie de bois de 5 m autour du pied (deux anneaux
		// de dalles, sauf débarcadère et geôles ; MAG-10 : prolongés jusqu'aux façades) et ponton d'environ 130 m.
		{
			int gallery = 0, pier = 0;
			const Vec2 en{ std::cos(t.entryRad), std::sin(t.entryRad) };
			for (const ScatterDef& s : w->scatter)
			{
				if (s.mesh.find("/Boardwalk_Deck_1.gltf") == std::string::npos) continue;
				const Vec2 d = s.position - t.center;
				const double r = std::hypot(d.x, d.z), along = d.x * en.x + d.z * en.z, side = std::fabs(d.x * -en.z + d.z * en.x);
				if (r <= t.SocleR() + 0.1) ++gallery;
				else if (along > t.baseRadiusM + 1.0 + kTowerLandingDeckM && side < 4.0) ++pier;
			}
			std::printf("  galerie : %d dalles, ponton %d\n", gallery, pier);
			Check(gallery >= 900 && gallery <= 1700 && pier >= 150 && pier <= 260 && count("Gallows_1") == 2 && count("Signpost_1") + count("Signpost_Pole_1") >= 1,
				"ville-tour MAG-06 : galerie de bois au pied des facades, ponton d'environ 130 m, gibets et poteau indicateur");
		}
		Check(count("Dungeon_Vault_1") == 5 && count("Dungeon_Grate_1") == 15 && count("Dungeon_Pillar_1") == 8 && count("Sign_Service_prison") == 1,
			"ville-tour MAG-06 : geoles voutees sur leur soubassement de pierre (prison)");
		// 10/12/2026 : kit d'ambiance « geôle » posé en plus (cellules meublées, poste de question).
		Check(count("Prison_Cot_1") == 5 && count("Straw_Pile_1") == 5 && count("Bucket_Slop_1") == 5
			&& count("Shackle_Block_1") == 1 && count("Skeleton_Lying_1") == 1 && count("Skeleton_Chained_1") == 1
			&& count("Iron_Maiden_1") == 1 && count("Torture_Table_1") == 1 && count("Torture_Rack_1") == 1
			&& count("Brazier_Irons_1") == 1 && count("Stocks_1") == 1 && count("Whipping_Post_1") == 1,
			"ville-tour : kit geole (cinq cellules meublees, poste de question, carcan et poteau)");
		// 10/12/2026 : kit d'ambiance « laboratoire » dans le palais (en plus du mobilier existant).
		Check(count("Athanor_1") == 1 && count("Bellows_1") == 1 && count("Specimen_Tank_1") == 1
			&& count("Alchemy_Table_1") == 1 && count("Herb_Rack_1") == 1 && count("Mortar_Pestle_1") == 1,
			"palais de Magistrya : kit laboratoire (athanor, soufflet, cuve, table d'alchimie, sechoir, mortier)");
		Check(count("Column_Twisted_Giant_1") == 8 && count("Throne_Wood_1") == 1 && count("Table_Stone_1") == 1 && count("Portal_Gothic_1") == 1,
			"ville-tour v1.0.143 : palais du Magister (colonnes torsadees, trone, laboratoire, portail)");
		double throneY = -1e9;
		for (const ScatterDef& s : w->scatter)
			if (s.mesh.find("/Throne_Wood_1.gltf") != std::string::npos) throneY = w->HeightAt(s.position) + s.yOffset;
		Check(std::fabs(throneY - (summitY + 0.37)) < 0.05, "ville-tour v1.0.143 : palais pose a plat a l'altitude du sommet");
		bool roadsOut = true;
		for (const Road& r : w->roads)
			for (const Vec2& p : r.points)
				roadsOut = roadsOut && (r.path || std::hypot(p.x - t.center.x, p.z - t.center.z) > lake->radiusM * 0.9);
		Check(roadsOut, "ville-tour v1.0.143 : routes du monde arretees sur la rive (aucune dans le lac)");
		// Graphe 3D : toutes les altitudes renseignées, connexe, du socle au sommet, arêtes
		// praticables (pente <= celle d'une volée).
		const SettlementLayout* lay = nullptr;
		for (const SettlementLayout& x : w->layouts) if (x.cityId == c->id) lay = &x;
		Check(lay && lay->hasGraveyard, "ville-tour v1.0.143 : cimetiere sur la rive");
		if (lay)
		{
			bool allY = true, edgesOk = true;
			double topNode = -1e9;
			for (const StreetNode& n : lay->nodes)
			{
				allY = allY && n.HasY();
				topNode = std::max(topNode, n.y - socleY);
				for (int l : n.links)
				{
					const StreetNode& m = lay->nodes[static_cast<size_t>(l)];
					const double dy = std::fabs(m.y - n.y), dxz = std::hypot(m.p.x - n.p.x, m.p.z - n.p.z);
					edgesOk = edgesOk && (dy < 0.6 || (dy <= rise + 1e-6 && dy / std::max(0.1, dxz) <= 0.8));
				}
			}
			std::vector<char> seen(lay->nodes.size(), 0);
			std::vector<int> stack{ 0 };
			seen[0] = 1;
			size_t reached = 1;
			while (!stack.empty())
			{
				const int n = stack.back(); stack.pop_back();
				for (int l : lay->nodes[static_cast<size_t>(n)].links)
					if (!seen[static_cast<size_t>(l)]) { seen[static_cast<size_t>(l)] = 1; ++reached; stack.push_back(l); }
			}
			Check(allY && reached == lay->nodes.size() && std::fabs(topNode - t.heightM) < 1e-6 && edgesOk,
				"ville-tour v1.0.143 : graphe des PNJ en 3D, connexe, du socle au palais, aretes praticables");
			Check(lay->homeDoors.size() == lay->homeDoorY.size() && lay->homeDoors.size() == lay->homeDoorNode.size() && lay->homeDoors.size() >= 700,
				"ville-tour v1.0.143 : logis sur les paliers (porte, altitude, noeud)");
		}
		// Routines : altitude réelle de chaque point, habitants dans les étages.
		BuildPopulation(*w);
		int real = 0, high = 0;
		bool pathsOk = true;
		for (const SpawnerDef& s : w->spawners)
		{
			if (s.id.find("amb_sauken_glude_of_magistrya_villageois_") != 0) continue;
			pathsOk = pathsOk && s.realHeight && s.pathY.size() == s.path.size() && s.agendaProfession.empty()
				&& std::fabs(s.y - s.pathY.front()) < 1e-9;
			real += s.realHeight ? 1 : 0;
			for (double y : s.pathY) if (y > socleY + 50.0) { ++high; break; }
		}
		Check(real >= 5 && pathsOk && high >= 1, "ville-tour v1.0.143 : habitants a altitude reelle (chemins 3D, sans agenda)");
		TestMagistryaLacCommercesPlongeoirV1148(*w, t, socleY, *lake);
		std::ifstream cat(std::string(LCDLLN_CONTENT_DIR) + "/collision/building_pieces.json");
		const std::string txt((std::istreambuf_iterator<char>(cat)), std::istreambuf_iterator<char>());
		Check(txt.find("\"column_twisted_giant_1\"") != std::string::npos && txt.find("\"stair_interior_rails\"") != std::string::npos
				&& txt.find("\"bridge_stone_deck_1\"") != std::string::npos && txt.find("\"wall_sandstone_straight\"") != std::string::npos
				&& txt.find("\"wall_ochrebrick_door_round\"") != std::string::npos,
			"ville-tour v1.0.143 : volees, dalles, murs et colonne au catalogue de collision");
	}

	/// v1.0.144 — Feyhin Lokcthat d'après le Tome 2 (LORE_BD §16.70) : ville perchée sur un éperon de
	/// trois gradins dans la boucle de la Rivière des deux lacs, ville basse au pied de la falaise,
	/// long pont de pierre sur la rivière élargie (plaine basse), arène et geôles creusées sous ses
	/// gradins, cathédrale au sommet, Porte 2 au pied de la falaise ; services arène et temple portés
	/// par leurs lieux bâtis ; collisions des nouvelles pièces au catalogue.
	void TestFeyhinLokcthatV1144()
	{
		using namespace tools::world_gen;
		GlobalWorld g;
		std::string err;
		const bool ok = LoadWorldMaster(LCDLLN_CONTENT_DIR, "royaumes", g.master, err);
		Check(ok, "feyhin v1.0.144 : master royaumes charge");
		if (!ok) return;
		const CityDef* fm = nullptr;
		for (const CityDef& c : g.master.cities) if (c.id == "ville_feyhin_lokcthat") fm = &c;
		// Playtest FEY-12 (22/12/2026, dessin en coupe du propriétaire) : grande ville sur un plateau
		// plat (rayon de ville 220 m), pente raide seulement sur les bords, sans ville basse.
		Check(fm && fm->acropole.enabled && fm->acropole.plateau && !fm->acropole.backTown && std::fabs(fm->acropole.cityRadiusM - 220.0) < 1e-9
				&& fm->acropole.bankM >= 30.0 && fm->kind == "grande_ville" && fm->hasPosition,
			"feyhin FEY-12 : grande ville sur un plateau plat, pente raide sur les bords (rayon 220 m)");
		if (!fm || !fm->acropole.enabled) return;
		const AcropoleShape a = fm->acropole;
		const RiverCourseDef* rc = nullptr;
		for (const RiverCourseDef& r : g.master.riverCourses) if (r.id == "cours_liaison_lacs") rc = &r;
		Check(rc && rc->widenings.size() == 1 && rc->widenings[0].widthM >= 110.0 && rc->widenings[0].lengthM >= 300.0 && rc->widenings[0].valleyM > 0.0
				&& rc->widenings[0].islet, "feyhin FEY-08 : riviere etalee en lac sous le pont (ilot), plaine basse");
		if (!rc || rc->widenings.empty()) return;
		const Vec2 W = rc->widenings[0].center;
		Check(std::fabs(ValleyLowered(g.master, W.x, W.z, 200.0) - rc->widenings[0].floorY) < 1e-6
				&& std::fabs(ValleyLowered(g.master, a.summit.x, a.summit.z, 200.0) - 200.0) < 1e-6,
			"feyhin v1.0.144 : plaine basse au pont, butte jamais entamee");
		BuildMacroTerrain(g); BuildMacroRivers(g); BuildMacroRoads(g);
		auto w = std::make_unique<World>();
		InitCell(*w, g, { fm->n, fm->e });
		BuildPlaces(*w); BuildCellTerrain(*w); FlattenSettlements(*w); CarveWater(*w); ApplyRoads(*w); FillSeaPockets(*w);
		std::string e2;
		ImportLegacyContent(*w, e2);
		BuildSettlements(*w); BuildLandmarks(*w); BuildBridges(*w);
		const CityDef* c = nullptr;
		for (const CityDef& x : w->cities) if (x.id == "ville_feyhin_lokcthat") c = &x;
		Check(c != nullptr && std::fabs(c->radiusM - 220.0) < 1e-9, "feyhin FEY-12 : ville dans la cellule, rayon 220 m");
		// Playtest FEY-01 (14/12/2026) : arrivée des téléportations (tp_x/tp_z de places.json) sur un
		// sol plat sans bâtiment (FEY-12 : la grand-place du plateau).
		{
			const Vec2 arr = AcropoleArrival(a);
			double maxDev = 0.0;
			for (int k = 0; k < 8; ++k)
				maxDev = std::max(maxDev, std::fabs(w->HeightAt(arr + Vec2{ std::cos(k * 0.785398), std::sin(k * 0.785398) } * 4.0) - w->HeightAt(arr)));
			bool free = true;
			for (const BuildingPlacementDef& b : w->buildings)
				free = free && std::hypot(b.position.x - arr.x, b.position.z - arr.z) > b.footprintRadius;
			Check(maxDev < 1.2 && free, "feyhin FEY-01 : arrivee des teleportations sur la grand-place (sol plat, sans batiment)");
			if (maxDev >= 1.2 || !free) std::printf("  ecart du sol a l'arrivee : %.2f m, libre=%d\n", maxDev, free ? 1 : 0);
		}
		if (c == nullptr) return;
		// FEY-12 : tout le plateau au même niveau (sol des bâtiments à ±1 m du plateau), bord en pente
		// raide mais jamais en falaise verticale (pente < 70° sur 5 m, de la crête au pied).
		const double topY = c->plateauY + a.heightM;
		double devPlateau = 0.0, steepest = 0.0;
		for (const BuildingPlacementDef& b : w->buildings)
			if (b.cityId == "ville_feyhin_lokcthat") devPlateau = std::max(devPlateau, std::fabs(w->HeightAt(b.position) - topY));
		for (int k = 0; k < 120; ++k)
		{
			const Vec2 u{ std::cos(k * 0.0523599), std::sin(k * 0.0523599) };
			for (double d = a.PlateauRadiusM() - 5.0; d < a.FootRadiusM() + 40.0; d += 5.0)
			{
				const Vec2 q0 = a.plateauCenter + u * d, q1 = a.plateauCenter + u * (d + 5.0);
				if (w->IsWater(q0) || w->IsWater(q1)) continue;
				steepest = std::max(steepest, std::fabs(w->HeightAt(q0) - w->HeightAt(q1)) / 5.0);
			}
		}
		std::printf("  plateau : ecart des batiments %.2f m, pente du bord max %.2f (%.0f deg)\n", devPlateau, steepest, std::atan(steepest) * 57.2958);
		// Playtest FEY-22 / FEY-21 (25/12/2026) : maisons sous l'ardoise ; maisons hautes au bord.
		{
			int slate = 0, houses = 0, tallRim = 0;
			for (const BuildingPlacementDef& b : w->buildings)
			{
				if (b.cityId != "ville_feyhin_lokcthat" || b.templateType != "maison") continue;
				++houses;
				slate += b.variantId.find("ardoise") != std::string::npos ? 1 : 0;
				tallRim += b.variantId == "maison_haute_pierre_ardoise_6x8"
					&& std::hypot(b.position.x - a.plateauCenter.x, b.position.z - a.plateauCenter.z) > a.PlateauRadiusM() - 45.0 ? 1 : 0;
			}
			std::printf("  ardoise : %d maisons sur %d, %d maisons hautes au bord du plateau\n", slate, houses, tallRim);
			Check(houses > 200 && slate == houses && tallRim >= 20, "feyhin FEY-22 / FEY-21 : ville d'ardoise, maisons hautes au bord du plateau");
			const auto ara = w->poiArrivals.find("poi_arene_feyhin_lokcthat"), aca = w->poiArrivals.find("poi_cathedrale_feyhin_lokcthat");
			Check(ara != w->poiArrivals.end() && aca != w->poiArrivals.end()
					&& std::hypot(ara->second.pos.x - aca->second.pos.x, ara->second.pos.z - aca->second.pos.z) > 40.0,
				"feyhin FEY-20 : arrivees distinctes devant l'arene et devant la cathedrale");
		}
		Check(devPlateau < 1.0, "feyhin FEY-12 : toute la ville au meme niveau sur le plateau");
		Check(steepest < 2.75, "feyhin FEY-12 : bord du plateau en pente raide, sans falaise verticale");
		// La rivière garde sa boucle autour du plateau (pas de lit dans la ville).
		double near = 1e9, widest = 0.0, waterAtBridge = 0.0;
		for (const River& r : w->rivers)
			for (size_t k = 0; k < r.points.size(); ++k)
			{
				near = std::min(near, std::hypot(r.points[k].x - a.plateauCenter.x, r.points[k].z - a.plateauCenter.z));
				if (std::hypot(r.points[k].x - W.x, r.points[k].z - W.z) < 30.0) { widest = std::max(widest, r.widthM[k]); waterAtBridge = r.waterY[k]; }
			}
		std::printf("  riviere : plus pres %.0f m du centre, largeur au pont %.0f m\n", near, widest);
		Check(near > a.PlateauRadiusM() + 20.0 && near < 450.0 && widest >= 110.0, "feyhin FEY-08 : riviere au pied du plateau, etalee en lac au pont");
		// Playtest FEY-13 (22/12/2026, lit de sable sec sous le long pont) : le fond de l'élargissement
		// est sous la surface de l'eau.
		{
			int wet = 0, tot = 0;
			for (double dx = -30.0; dx <= 30.0; dx += 10.0)
				for (double dz = -30.0; dz <= 30.0; dz += 10.0)
				{
					++tot;
					wet += w->HeightAt(W + Vec2{ dx, dz }) < waterAtBridge - 0.3 ? 1 : 0;
				}
			std::printf("  lac du pont : %d/%d points sous l'eau\n", wet, tot);
			Check(wet * 10 >= tot * 7, "feyhin FEY-13 : eau sous le long pont (fond sous la surface)");
		}
		auto count = [&](const char* mesh, Vec2 at, double radius) {
			int n = 0;
			for (const ScatterDef& sd : w->scatter)
				n += (sd.mesh.find(mesh) != std::string::npos && std::hypot(sd.position.x - at.x, sd.position.z - at.z) < radius) ? 1 : 0;
			return n;
		};
		Check(count("Bridge_Stone_Pier_1", W, 120.0) >= 4 && count("Bridge_Stone_Deck_1", W, 120.0) >= 40,
			"feyhin v1.0.144 : long pont de pierre (piles a avant-becs, tablier)");
		// Playtest FEY-16 / FEY-17 / FEY-19 (23/12/2026) : viaduc continu, praticable à pied (marches
		// sous le pas de 30 cm), raccordé au sol aux deux bouts ; les piles montent au tablier local ;
		// le sol reste naturel dessous (pas de remblai).
		{
			const Road* vr = nullptr;
			size_t va = 0, vb = 0;
			double best = 1e9;
			for (const Road& r : w->roads)
				for (size_t k = 0; k < r.viaduct.size(); ++k)
					if (r.viaduct[k] && std::hypot(r.points[k].x - W.x, r.points[k].z - W.z) < best)
					{
						best = std::hypot(r.points[k].x - W.x, r.points[k].z - W.z);
						vr = &r;
						va = vb = k;
					}
			Check(vr != nullptr && best < 40.0, "feyhin FEY-16 : la route du lac est portee par un viaduc");
			if (vr != nullptr)
			{
				while (va > 0 && vr->viaduct[va - 1]) --va;
				while (vb + 1 < vr->points.size() && vr->viaduct[vb + 1]) ++vb;
				std::vector<const ScatterDef*> decks, piers;
				for (const ScatterDef& sd : w->scatter)
				{
					if (std::hypot(sd.position.x - W.x, sd.position.z - W.z) > 600.0) continue;
					if (sd.mesh.find("/Bridge_Stone_Deck_1.gltf") != std::string::npos) decks.push_back(&sd);
					if (sd.mesh.find("/Bridge_Stone_Pier_1.gltf") != std::string::npos) piers.push_back(&sd);
				}
				auto yOf = [&](const ScatterDef& s) { return w->HeightAt(s.position) + s.yOffset; };
				// Hauteur du sol praticable au point q (dalle la plus haute qui le couvre).
				auto deckAt = [&](Vec2 q) {
					double y = -1e9;
					for (const ScatterDef* sd : decks)
						if (std::hypot(sd->position.x - q.x, sd->position.z - q.z) < 1.05) y = std::max(y, yOf(*sd));
					return y;
				};
				double len = 0.0, maxStep = 0.0, prev = -1e9, maxGap = 0.0;
				int holes = 0;
				for (size_t k = va; k < vb; ++k)
				{
					const Vec2 p0 = vr->points[k], p1 = vr->points[k + 1];
					const double seg = std::hypot(p1.x - p0.x, p1.z - p0.z);
					for (double s = 0.0; s < seg; s += 0.25)
					{
						const double y = deckAt(p0 + (p1 - p0) * (s / seg));
						if (y < -1e8) { ++holes; continue; }
						if (prev > -1e8) maxStep = std::max(maxStep, std::fabs(y - prev));
						prev = y;
					}
					len += seg;
				}
				for (const ScatterDef* sd : piers)
				{
					double top = -1e9;
					for (const ScatterDef* o2 : piers)
						if (std::hypot(o2->position.x - sd->position.x, o2->position.z - sd->position.z) < 0.5) top = std::max(top, yOf(*o2) + 6.0);
					double d = -1e9;
					for (const ScatterDef* k : decks)
						if (std::hypot(k->position.x - sd->position.x, k->position.z - sd->position.z) < 1.6) d = std::max(d, yOf(*k));
					if (d > -1e8) maxGap = std::max(maxGap, std::fabs(d - 0.35 - top));
				}
				const double stepA = vr->profileY[va] - w->HeightAt(vr->points[va]), stepB = vr->profileY[vb] - w->HeightAt(vr->points[vb]);
				std::printf("  viaduc : %.0f m, marche max %.2f m, %d trous, jeu pile/tablier %.2f m, seuils %.2f / %.2f m, tablier %.1f -> %.1f\n",
					len, maxStep, holes, maxGap, stepA, stepB, vr->profileY[va], vr->profileY[vb]);
				Check(maxStep < 0.3 && holes <= 12, "feyhin FEY-17 : tablier continu et praticable a pied");
				Check(maxGap < 0.6, "feyhin FEY-16 : les piles montent jusqu'au tablier");
				Check(std::fabs(stepA) < 0.8 && std::fabs(stepB) < 0.8, "feyhin FEY-19 : viaduc raccorde au sol aux deux bouts");
			}
		}
		// Playtest FEY-15 (22/12/2026) : un seul pont (plus de passerelle de bois sous le viaduc).
		Check(count("Boardwalk_Deck_1", W, 250.0) == 0, "feyhin FEY-15 : un seul pont sur le lac (pas de passerelle sous le long pont)");
		// Arène et geôles.
		const PoiDef* ar = nullptr;
		const PoiDef* ca = nullptr;
		const PoiDef* p2 = nullptr;
		for (const PoiDef& p : w->pois)
		{
			if (p.id == "poi_arene_feyhin_lokcthat") ar = &p;
			if (p.id == "poi_cathedrale_feyhin_lokcthat") ca = &p;
			if (p.id == "poi_porte_2") p2 = &p;
		}
		Check(ar && ca && p2 && ar->kind == "arene" && ca->kind == "cathedrale", "feyhin v1.0.144 : arene, cathedrale et Porte 2 dans la cellule");
		if (!ar || !ca || !p2) return;
		// FEY-09 : colisée et cathédrale rattachés au sommet ; FEY-12 : posés sur le plateau, écartés
		// l'un de l'autre, des maisons entre eux (dessin du propriétaire).
		Check(std::hypot(ar->center.x - a.summit.x, ar->center.z - a.summit.z) < 1.0 && std::hypot(ca->center.x - a.summit.x, ca->center.z - a.summit.z) < 1.0,
			"feyhin FEY-09 : arene et cathedrale rattachees au sommet");
		const Vec2 A = AcropoleArenaCenter(a);
		const Vec2 C = AcropoleCathedralCenter(a);
		Check(std::fabs(w->HeightAt(A) - topY) < 0.6 && std::fabs(w->HeightAt(C) - topY) < 0.6
				&& std::hypot(A.x - a.plateauCenter.x, A.z - a.plateauCenter.z) + kArenaStandsROuterM <= a.PlateauRadiusM()
				&& std::hypot(A.x - C.x, A.z - C.z) > kArenaStandsROuterM + kPlateauCathedralReserveM + 40.0,
			"feyhin FEY-12 : colisee et cathedrale sur le plateau, ecartes");
		{
			const Vec2 side = AcropoleSide(a);
			int between = 0;
			for (const BuildingPlacementDef& b : w->buildings)
			{
				const Vec2 d = b.position - a.summit;
				const double along = d.x * side.x + d.z * side.z, across = std::fabs(d.x * a.stairDir.x + d.z * a.stairDir.z);
				between += (along > -AcropoleArenaSideM(a) + kArenaStandsROuterM && along < AcropoleCathedralSideM(a) - kPlateauCathedralReserveM && across < 45.0) ? 1 : 0;
			}
			std::printf("  maisons entre le colisee et la cathedrale : %d\n", between);
			Check(between >= 10, "feyhin FEY-12 : des maisons entre le colisee et la cathedrale");
		}
		Check(count("Arena_Stands_1", A, 40.0) == 23 && count("Arena_Gate_1", A, 40.0) == 1 && count("Arena_Post_Brazier_1", A, 30.0) == 11
				&& count("Arena_Foundation_1", A, 40.0) == 5 && count("Sign_Service_arene", A, 60.0) == 1,
			"feyhin v1.0.144 : arene batie (23 modules de gradins, entree, 11 braseros, fondations, enseigne)");
		Vec2 vault{ 0.0, 0.0 };
		int vaults = 0;
		for (const ScatterDef& sd : w->scatter)
			if (sd.mesh.find("Dungeon_Vault_1") != std::string::npos && std::hypot(sd.position.x - A.x, sd.position.z - A.z) < 60.0) { vault = vault + sd.position; ++vaults; }
		Check(vaults == 3, "feyhin v1.0.144 : galerie des geoles (3 travees voutees)");
		if (vaults == 3)
		{
			vault = vault * (1.0 / 3.0);
			const double y0 = w->HeightAt(A);
			Check(std::fabs(w->HeightAt(vault) - (y0 - 4.6)) < 0.3 && count("Floor_UnevenBrick", A, 70.0) >= 100,
				"feyhin v1.0.144 : geoles creusees a 4,6 m sous la piste, fosse couverte de dalles");
		}
		bool clearA = true, clearP = true;
		for (const BuildingPlacementDef& b : w->buildings)
		{
			clearA = clearA && std::hypot(b.position.x - A.x, b.position.z - A.z) > ArenaFootprintM(*ar);
			clearP = clearP && std::hypot(b.position.x - p2->center.x, b.position.z - p2->center.z) > 20.0;
		}
		Check(clearA && clearP, "feyhin v1.0.144 : aucune maison sur l'arene ni sur la Porte 2");
		// Cathédrale au sommet, services portés par les lieux bâtis (une seule enseigne chacun).
		Check(count("Church_Nave_1", C, 40.0) == 1 && count("Spire_Church_1", C, 40.0) == 1 && count("Gargoyle_1", C, 40.0) == 4
				&& count("Church_Nave_1", A, 30.0) == 0,
			"feyhin FEY-09 : cathedrale au sommet, a cote du colisee (nef, clocher a fleche, gargouilles)");
		Check(count("Sign_Service_temple", C, 40.0) == 1 && count("Sign_Service_temple", c->center, 2000.0) == 1
				&& count("Sign_Service_arene", c->center, 2000.0) == 1, "feyhin v1.0.144 : enseignes du temple et de l'arene sur leurs lieux seulement");
		Check(count("Stairs_Street_1", c->center, 300.0) == 0 && count("Stairs_Monumental_1", c->center, 300.0) == 0 && count("Arch_Stone_1", c->center, 20.0) >= 2,
			"feyhin FEY-12 : plus d'escalier (plateau plat), place a colonnade");
		// FEY-12 : grande ville dense sur tout le plateau (chaque quart porte au moins 60 maisons),
		// maisons mitoyennes en rangées (la plupart touchent une voisine par un pignon).
		int houses = 0, joined = 0;
		int quarter[4] = { 0, 0, 0, 0 };
		std::vector<const BuildingPlacementDef*> fh;
		for (const BuildingPlacementDef& b : w->buildings)
			if (b.cityId == "ville_feyhin_lokcthat") fh.push_back(&b);
		for (const BuildingPlacementDef* b : fh)
		{
			++houses;
			const Vec2 d = b->position - a.plateauCenter;
			const double ang = std::atan2(d.z, d.x);
			++quarter[std::clamp(static_cast<int>((ang + 3.14159265358979) / (0.5 * 3.14159265358979)), 0, 3)];
			for (const BuildingPlacementDef* o : fh)
				if (o != b && std::hypot(o->position.x - b->position.x, o->position.z - b->position.z) < b->halfW + o->halfW + 0.8) { ++joined; break; }
		}
		std::printf("  Feyhin : %d batiments (par quart %d %d %d %d), %d mitoyens\n", houses, quarter[0], quarter[1], quarter[2], quarter[3], joined);
		Check(houses >= 700 && houses <= 1800 && *std::min_element(quarter, quarter + 4) >= 60,
			"feyhin FEY-12 : grande ville dense sur tout le plateau (700 a 1 800 batiments)");
		Check(joined * 10 >= houses * 6, "feyhin FEY-12 : maisons mitoyennes en rangees (au moins 60 %)");
		// FEY-08 : îlot rocheux dans le lac du pont (butte émergée, rochers, arbre).
		{
			int islet = 0;
			for (const ScatterDef& sd : w->scatter)
				if (sd.mesh.find("/Tree_Oak_Lone_1.gltf") != std::string::npos && std::hypot(sd.position.x - W.x, sd.position.z - W.z) < 200.0
					&& count("Rock_Water_", sd.position, 14.0) >= 6) ++islet;
			Check(islet == 1, "feyhin FEY-08 : ilot rocheux dans le lac, en aval du long pont");
		}
		std::ifstream cat(std::string(LCDLLN_CONTENT_DIR) + "/collision/building_pieces.json");
		const std::string txt((std::istreambuf_iterator<char>(cat)), std::istreambuf_iterator<char>());
		bool cataloged = true;
		for (const char* k : { "\"arena_stands_1\"", "\"arena_gate_1\"", "\"bridge_stone_pier_1\"", "\"church_nave_1\"", "\"spire_church_1\"", "\"dungeon_vault_1\"" })
			cataloged = cataloged && txt.find(k) != std::string::npos;
		Check(cataloged, "feyhin v1.0.144 : gradins, entree, pile de pont, cathedrale et voute au catalogue de collision");
	}

	/// Playtest NPK-01 (21/12/2026, décision du propriétaire) — Mont des Neuf Pics (BD) : île au
	/// milieu de son lac (lit non creusé sous l'île, pas d'eau sur l'île), neuf pics (aiguilles sur
	/// buttes rocheuses) qui laissent libre le secteur du pont, pins au pied, monolithe des Grands
	/// Vents et cercle de pierres dans la clairière centrale, pont de pierre à arches jusqu'à la
	/// rive (tablier continu au-dessus de l'eau, piles), rochers dans l'eau ; arrivée des
	/// téléportations dans la clairière.
	void TestMontNeufPicsNPK01()
	{
		using namespace tools::world_gen;
		GlobalWorld g;
		std::string err;
		const bool ok = LoadWorldMaster(LCDLLN_CONTENT_DIR, "royaumes", g.master, err);
		Check(ok, "neuf pics NPK-01 : master royaumes charge");
		if (!ok) return;
		const ReliefDef* r = nullptr;
		for (const ReliefDef& x : g.master.reliefs) if (x.type == "neuf_pics") r = &x;
		const PoiDef* poi = nullptr;
		for (const PoiDef& p : g.master.pois) if (p.id == "poi_mont_neuf_pics") poi = &p;
		Check(r && poi && r->cell == "N007_E005" && poi->hasPosition && std::fabs(poi->positionXM - r->offsetXM) < 1e-9
				&& std::fabs(poi->positionZM - r->offsetZM) < 1e-9
				&& r->footRadiusM >= r->topRadiusM + 120.0, "neuf pics NPK-01 : relief ancre sur le lieu (lac autour de l'ile)");
		if (!r || !poi) return;
		BuildMacroTerrain(g); BuildMacroRivers(g); BuildMacroRoads(g);
		const Lake* lake = nullptr;
		for (const Lake& l : g.lakes) if (l.name == "lac_" + r->id) lake = &l;
		Check(lake && std::fabs(lake->islandRadiusM - r->topRadiusM) < 1e-9, "neuf pics NPK-01 : lac centre sur l'ile");
		if (!lake) return;
		auto w = std::make_unique<World>();
		InitCell(*w, g, { r->n, r->e });
		BuildPlaces(*w); BuildCellTerrain(*w); FlattenSettlements(*w); CarveWater(*w); ApplyRoads(*w); FillSeaPockets(*w);
		std::string e2;
		ImportLegacyContent(*w, e2);
		BuildSettlements(*w); BuildLandmarks(*w); BuildBridges(*w);
		const Vec2 o = r->center;
		const double water = lake->waterY, R = r->topRadiusM;
		// Île hors de l'eau (centre, mi-rayon), lac tout autour.
		bool dry = true, wet = true;
		for (int k = 0; k < 16; ++k)
		{
			const Vec2 u{ std::cos(k * 0.3927), std::sin(k * 0.3927) };
			dry = dry && !w->IsWater(o + u * (0.5 * R)) && w->HeightAt(o + u * (0.5 * R)) > water + 1.0;
			const Vec2 q = o + u * (0.5 * (R + lake->radiusM));
			wet = wet && w->IsWater(q) && w->HeightAt(q) < water - 0.5;
		}
		Check(dry && wet && w->HeightAt(o) > water + 3.0, "neuf pics NPK-01 : ile emergee au milieu du lac");
		auto near = [&](const char* mesh, Vec2 at, double radius) {
			int n = 0;
			for (const ScatterDef& sd : w->scatter)
				n += sd.mesh.find(mesh) != std::string::npos && std::hypot(sd.position.x - at.x, sd.position.z - at.z) < radius ? 1 : 0;
			return n;
		};
		// NPK-02 (22/12/2026) : neuf massifs de basalte (aiguille principale Rock_Spire_Basalt_3),
		// hors du secteur du pont, la plus haute à height_m ; plus aucune aiguille de grès.
		int big = 0, sandstone = 0;
		double top = 0.0;
		bool clearBridge = true;
		for (const ScatterDef& sd : w->scatter)
		{
			if (std::hypot(sd.position.x - o.x, sd.position.z - o.z) > R) continue;
			sandstone += sd.mesh.find("/Rock_Spire_1.gltf") != std::string::npos || sd.mesh.find("/Rock_Spire_2.gltf") != std::string::npos
				|| sd.mesh.find("/Rock_Spire_3.gltf") != std::string::npos ? 1 : 0;
			if (sd.mesh.find("/Rock_Spire_Basalt_3.gltf") == std::string::npos) continue;
			++big;
			top = std::max(top, w->HeightAt(sd.position) + sd.yOffset + 43.8 * sd.scale - water);
			const Vec2 d = sd.position - o;
			const double along = d.x * r->dir.x + d.z * r->dir.z, side = std::fabs(-d.x * r->dir.z + d.z * r->dir.x);
			clearBridge = clearBridge && !(along > 0.0 && side < 25.0);
		}
		std::printf("  Neuf Pics : %d massifs de basalte, le plus haut a %.0f m au-dessus du lac\n", big, top);
		Check(big == 9 && sandstone == 0 && std::fabs(top - r->heightM) < 3.0 && clearBridge,
			"neuf pics NPK-02 : neuf pics de basalte, le plus haut a height_m, secteur du pont libre");
		Check(near("/Rock_Spire_Basalt_2.gltf", o, R) >= 27, "neuf pics NPK-02 : aiguilles secondaires autour de chaque pic");
		Check(near("/Pine_", o, R) >= 60, "neuf pics NPK-01 : pins au pied des pics");
		// NPK-03 : pic central, autel au sommet, escalier marchable jusqu'au pied.
		const double summit = w->HeightAt(o);
		Check(summit - water > kNeufPicsAltarRiseM && near("/Oracle_Menhir_Giant_1.gltf", o, 2.0) == 1
				&& near("/Altar_Stone_1.gltf", o, kNeufPicsTopRadiusM) == 1 && near("/Standing_Stone_", o, kNeufPicsTopRadiusM) == 7,
			"neuf pics NPK-03 : monolithe, autel et cercle de pierres au sommet du pic central");
		double steepest = 0.0, footGap = 1e9;
		for (double along = kNeufPicsTopRadiusM; along < kNeufPicsStairFootM - 2.0; along += 2.0)
			steepest = std::max(steepest, (w->HeightAt(o + r->dir * along) - w->HeightAt(o + r->dir * (along + 2.0))) / 2.0);
		// Pied : la rampe rejoint le sol de l'île (même niveau que 6 m plus loin dans l'axe).
		for (double along = kNeufPicsStairFootM - 6.0; along <= kNeufPicsStairFootM + 4.0; along += 1.0)
			footGap = std::min(footGap, std::fabs(w->HeightAt(o + r->dir * along) - w->HeightAt(o + r->dir * (along + 6.0))));
		std::printf("  pic central : sommet %.0f m au-dessus du lac, pente max de l'escalier %.2f, ecart au pied %.2f m, %d volees\n",
			summit - water, steepest, footGap, near("/Stairs_Street_1.gltf", o, kNeufPicsStairFootM + 4.0));
		Check(steepest < 0.75 && footGap < 1.5 && near("/Stairs_Street_1.gltf", o, kNeufPicsStairFootM + 4.0) >= 60,
			"neuf pics NPK-03 : escalier marchable du sommet au sol de l'ile");
		// Pont : tablier continu de l'île à la rive, au-dessus de l'eau ; piles ; arches.
		int deck = 0, overWater = 0, piers = 0, arches = 0;
		double minClear = 1e9;
		for (const ScatterDef& sd : w->scatter)
		{
			const Vec2 d = sd.position - o;
			const double along = d.x * r->dir.x + d.z * r->dir.z, side = std::fabs(-d.x * r->dir.z + d.z * r->dir.x);
			if (along < R - 10.0 || along > lake->radiusM * 1.4 || side > 4.0) continue;
			if (sd.mesh.find("/Bridge_Stone_Deck_1.gltf") != std::string::npos)
			{
				++deck;
				if (w->IsWater(sd.position)) { ++overWater; minClear = std::min(minClear, w->HeightAt(sd.position) + sd.yOffset - water); }
			}
			piers += sd.mesh.find("/Bridge_Stone_Pier_1.gltf") != std::string::npos ? 1 : 0;
			arches += sd.mesh.find("/Bridge_Stone_Arch_1.gltf") != std::string::npos ? 1 : 0;
		}
		std::printf("  pont : %d dalles (%d au-dessus de l'eau, degagement %.1f m), %d piles, %d arches\n", deck, overWater, minClear, piers, arches);
		Check(deck >= 3 * static_cast<int>((lake->radiusM - R) / 2.0) && overWater > 150 && minClear > 2.5 && piers >= 10 && arches >= 20,
			"neuf pics NPK-01 : pont de pierre a arches de l'ile a la rive");
		// Playtest NPK-04 (25/12/2026) : on franchit le pont à pied, de la rive à l'île (marches sous
		// le pas de 30 cm, aucun trou dans l'axe).
		{
			std::vector<std::pair<double, double>> axis; // (distance le long de l'axe, dessus de la dalle)
			for (const ScatterDef& sd : w->scatter)
			{
				if (sd.mesh.find("/Bridge_Stone_Deck_1.gltf") == std::string::npos) continue;
				const Vec2 d = sd.position - o;
				const double along = d.x * r->dir.x + d.z * r->dir.z, side = std::fabs(-d.x * r->dir.z + d.z * r->dir.x);
				if (along > R - 60.0 && side < 1.05) axis.emplace_back(along, w->HeightAt(sd.position) + sd.yOffset);
			}
			std::sort(axis.begin(), axis.end());
			double maxStep = 0.0, maxHole = 0.0;
			for (size_t k = 1; k < axis.size(); ++k)
			{
				if (axis[k].first - axis[k - 1].first < 0.3) continue; // dalles côte à côte
				maxStep = std::max(maxStep, std::fabs(axis[k].second - axis[k - 1].second));
				maxHole = std::max(maxHole, axis[k].first - axis[k - 1].first);
			}
			const auto sill = [&](const std::pair<double, double>& e, double out) {
				return axis.empty() ? 1e9 : std::fabs(e.second - w->HeightAt(o + r->dir * (e.first + out)));
			};
			const double sillIsland = axis.empty() ? 1e9 : sill(axis.front(), -1.5), sillShore = axis.empty() ? 1e9 : sill(axis.back(), 1.5);
			std::printf("  pont a pied : marche max %.2f m, ecart max entre dalles %.2f m, seuils %.2f / %.2f m\n", maxStep, maxHole, sillIsland, sillShore);
			Check(maxStep <= 0.3 && maxHole <= 2.1 && sillIsland < 0.6 && sillShore < 0.6, "neuf pics NPK-04 : pont franchissable a pied de la rive a l'ile");
		}
		Check(near("/Rock_Water_", o, lake->radiusM) >= 12, "neuf pics NPK-01 : rochers a demi immerges autour de l'ile");
		// Arrivée des téléportations (places.json) : au pied de l'escalier du pic central, sol sec.
		const Vec2 arr = NeufPicsArrival(o, r->dir);
		Check(!w->IsWater(arr) && near("/Rock_Spire_", arr, 15.0) == 0 && near("/Pine_", arr, 4.0) == 0,
			"neuf pics NPK-03 : arrivee des teleportations au pied de l'escalier");
	}

	/// v1.0.133 (remarque du 21/11/2026 : « je me suis collé à la muraille de Lhynn ») : sur terrain en
	/// pente, chaque colonne du rempart part du point le plus bas du sol sous elle (pas de jour dessous) et
	/// dépasse d'au moins 2,5 m le point le plus haut (on ne l'enjambe pas depuis l'amont). Forteresse
	/// naine d'Heusgly (S006_E004), la plus pentue des villes à remparts.
	void TestRempartsV1133()
	{
		using namespace tools::world_gen;
		GlobalWorld g;
		std::string err;
		const bool ok = LoadWorldMaster(LCDLLN_CONTENT_DIR, "royaumes", g.master, err);
		Check(ok, "remparts v1.0.133 : master royaumes charge");
		if (!ok) return;
		BuildMacroTerrain(g); BuildMacroRivers(g); BuildMacroRoads(g);
		auto w = std::make_unique<World>();
		int n = 0, e = 0;
		ParseCellId("S006_E004", n, e);
		InitCell(*w, g, { n, e });
		BuildPlaces(*w); BuildCellTerrain(*w); FlattenSettlements(*w); CarveWater(*w); ApplyRoads(*w); FillSeaPockets(*w);
		std::string e2;
		ImportLegacyContent(*w, e2);
		BuildSettlements(*w);
		const CityDef* city = nullptr;
		for (const CityDef& c : w->cities) if (c.id == "ville_forteresse_naine_heureux_t11") city = &c;
		Check(city != nullptr, "remparts v1.0.133 : Forteresse naine d'Heusgly dans la cellule");
		if (city == nullptr) return;
		// Colonnes du rempart (anneau R + 3 m) : pièces empilées au même point.
		std::map<std::pair<long long, long long>, std::pair<Vec2, std::vector<double>>> cols;
		for (const ScatterDef& sd : w->scatter)
		{
			if (sd.mesh.find("Wall_UnevenBrick_Straight") == std::string::npos || sd.scale < 0.99) continue;
			const double d = std::hypot(sd.position.x - city->center.x, sd.position.z - city->center.z);
			if (std::fabs(d - (city->radiusM + 3.0)) > 0.5) continue;
			auto& col = cols[{ std::llround(sd.position.x * 100.0), std::llround(sd.position.z * 100.0) }];
			col.first = sd.position;
			col.second.push_back(sd.yOffset);
		}
		int bad = 0, stacked = 0;
		for (const auto& [key, col] : cols)
		{
			(void)key;
			const Vec2 p = col.first;
			const double here = w->HeightAt(p);
			// Emprise du segment : ±1 m le long du mur, ±0,3 m en travers.
			const double dd = std::max(1e-6, std::hypot(p.x - city->center.x, p.z - city->center.z));
			const Vec2 rad{ (p.x - city->center.x) / dd, (p.z - city->center.z) / dd }, tan{ -rad.z, rad.x };
			double lo = 1e18, hi = -1e18;
			for (int q = 0; q < 15; ++q)
			{
				const double h = w->HeightAt(p + tan * ((q % 5 - 2) * 0.5) + rad * ((q / 5 - 1) * 0.3));
				lo = std::min(lo, h); hi = std::max(hi, h);
			}
			const double bottom = here + *std::min_element(col.second.begin(), col.second.end());
			const double top = here + *std::max_element(col.second.begin(), col.second.end()) + 3.12;
			stacked += col.second.size() > 1 ? 1 : 0;
			if (bottom > lo + 0.25 || top < hi + 2.5) ++bad;
		}
		std::printf("  Heusgly : %zu colonnes de rempart, %d a etages, %d hors regle\n", cols.size(), stacked, bad);
		Check(cols.size() >= 100 && bad == 0, "remparts v1.0.133 : rempart d'Heusgly sans jour dessous et jamais enjambable");
	}

	/// v1.0.135 (remarque du 21/11/2026 : « encore beaucoup de zones vides ») : dans une cellule de
	/// plaine (N005_W011, Terres de l'Empereur), la carte de forêt couvre les terres ouvertes en
	/// PRAIRIE (couvre-sol du client, sans arbre) avec des bosquets ; les valeurs forestières restent
	/// au-dessus du seuil de prairie ; des petits lieux (pierres levées, ruines, camps, champs) sont
	/// posés loin des routes et des villes.
	void TestRemplissageV1135()
	{
		using namespace tools::world_gen;
		namespace inst = engine::world::instances;
		GlobalWorld g;
		std::string err;
		const bool ok = LoadWorldMaster(LCDLLN_CONTENT_DIR, "royaumes", g.master, err);
		Check(ok, "remplissage v1.0.135 : master royaumes charge");
		if (!ok) return;
		BuildMacroTerrain(g); BuildMacroRivers(g); BuildMacroRoads(g);
		auto w = std::make_unique<World>();
		int n = 0, e = 0;
		ParseCellId("N005_W011", n, e);
		InitCell(*w, g, { n, e });
		BuildPlaces(*w); BuildCellTerrain(*w); FlattenSettlements(*w); CarveWater(*w); ApplyRoads(*w); FillSeaPockets(*w);
		std::string e2;
		ImportLegacyContent(*w, e2);
		BuildSettlements(*w); BuildLandmarks(*w); BuildBridges(*w); BuildMicroLandmarks(*w); BuildForestMask(*w);
		size_t meadow = 0, forest = 0, between = 0;
		for (uint8_t v : w->forestMask)
		{
			if (v == inst::kForestMaskMeadowValue) ++meadow;
			else if (v >= inst::kForestMaskMinForestValue) ++forest;
			else if (v != 0) ++between;
		}
		const double N = static_cast<double>(w->forestMask.size());
		std::printf("  N005_W011 : prairie %.1f %%, foret et bosquets %.1f %%, petits lieux %llu\n", 100.0 * meadow / N, 100.0 * forest / N,
			static_cast<unsigned long long>(w->report.microLandmarks));
		Check(meadow / N > 0.4, "remplissage v1.0.135 : terres ouvertes en prairie (couvre-sol du client)");
		Check(forest / N > 0.15, "remplissage v1.0.135 : forets, bosquets et haies");
		Check(between == 0, "remplissage v1.0.135 : aucune valeur forestiere sous le seuil de prairie");
		Check(w->report.microLandmarks >= 20, "remplissage v1.0.135 : petits lieux de decor (>= 20 par cellule de plaine)");
		int stones = 0;
		for (const ScatterDef& sd : w->scatter) stones += sd.mesh.find("Rock_Medium") != std::string::npos && sd.scale > 1.8 ? 1 : 0;
		Check(stones >= 7, "remplissage v1.0.135 : au moins un cercle de pierres levees");
	}

	/// Lot carte v1.0.131 (décision du 19/11/2026 : routes moins droites, « la nature n'est pas
	/// carrée ») : toutes les routes du lore tracées ; aucune route tirée au cordeau (écart < 8 m à la
	/// corde) sur 3 km ; les 5 balises de route à moins de 100 m de leur route.
	void TestRoutesV1131()
	{
		using namespace tools::world_gen;
		GlobalWorld g;
		std::string err;
		const bool ok = LoadWorldMaster(LCDLLN_CONTENT_DIR, "royaumes", g.master, err);
		Check(ok, "routes v1.0.131 : master royaumes charge");
		if (!ok) return;
		BuildMacroTerrain(g);
		BuildMacroRivers(g);
		BuildMacroRoads(g);
		size_t cut = 0;
		for (const std::string& wmsg : g.report.warnings) cut += wmsg.find("pas de chemin") != std::string::npos ? 1 : 0;
		Check(cut == 0, "routes v1.0.131 : toutes les routes du lore tracees");
		size_t straight = 0;
		for (const Road& r : g.roads)
		{
			if (r.loreId.empty()) continue;
			const size_t n = r.points.size();
			for (size_t a = 0; a + 750 < n; a += 75)
			{
				const Vec2 A = r.points[a], B = r.points[a + 750];
				if (std::hypot(B.x - A.x, B.z - A.z) < 2900.0) continue;
				double worst = 0.0;
				for (size_t k = a; k <= a + 750; k += 10) worst = std::max(worst, DistPointSegment(r.points[k], A, B, nullptr));
				if (worst < 8.0) ++straight;
			}
		}
		if (straight) std::fprintf(stderr, "  %zu portion(s) rectiligne(s)\n", straight);
		Check(straight == 0, "routes v1.0.131 : aucune route rectiligne sur 3 km");
		int near = 0;
		for (const char* id : { "poi_borne_monts_de_moork", "poi_stele_des_deux_fois_nes", "poi_balise_borne_geants_nord",
			"poi_balise_borne_geants_ouest", "poi_balise_borne_geants_sud" })
			for (const PoiDef& p : g.pois)
				if (p.id == id)
				{
					double best = 1e18;
					for (const Road& r : g.roads) for (const Vec2& q : r.points) best = std::min(best, std::hypot(q.x - p.center.x, q.z - p.center.z));
					near += best < 100.0 ? 1 : 0;
				}
		Check(near == 5, "routes v1.0.131 : les 5 balises au bord de leur route");
	}

	/// Lot carte v1.0.129 (décision du 19/11/2026 : les 8 rivières principales du lore tracées, des
	/// rivières plus petites pour remplir le monde, ponts de pierre ou de bois) : les 8 cours du lore
	/// sont au master et tracés ; les cours d'eau suivent le terrain (plus de segment rectiligne de
	/// plus de 3 km) ; plus de 100 ruisseaux ; aucun cours d'eau dans une ville ; ponts posés sur
	/// les traversées de Syzygie (N009_W011), tablier marchable de dalles.
	void TestEauV1129()
	{
		using namespace tools::world_gen;
		GlobalWorld g;
		std::string err;
		const bool ok = LoadWorldMaster(LCDLLN_CONTENT_DIR, "royaumes", g.master, err);
		if (!ok) std::fprintf(stderr, "  %s\n", err.c_str());
		Check(ok, "eau v1.0.129 : master royaumes charge");
		if (!ok) return;
		static const char* kCours[] = { "riv_liaison_lacs", "riv_lac_sud", "riv_ashwick", "riv_cascade_northind",
			"riv_cascade_bras_est", "riv_source_n008_w002", "riv_rivercross", "riv_southport" };
		int found = 0;
		for (const char* id : kCours)
			for (const RiverCourseDef& rc : g.master.riverCourses) found += rc.loreId == id ? 1 : 0;
		Check(found == 8 && g.master.riverCourses.size() == 11u, "eau v1.0.129 : 8 rivieres principales du lore au master (11 cours)");
		BuildMacroTerrain(g);
		BuildMacroRivers(g);
		int courses = 0, streams = 0;
		for (const River& r : g.rivers)
		{
			courses += r.name.rfind("cours_", 0) == 0 ? 1 : 0;
			streams += r.name.rfind("ruisseau_", 0) == 0 ? 1 : 0;
		}
		Check(courses >= 8, "eau v1.0.129 : les 8 cours tracés");
		Check(streams >= 100, "eau v1.0.129 : plus de 100 ruisseaux");
		// Tracé naturel : aucune portion tirée au cordeau (écart < 6 m à la corde) de plus de 3 km.
		size_t straight = 0;
		for (const River& r : g.rivers)
		{
			const size_t n = r.points.size();
			for (size_t a = 0; a + 500 < n; a += 50)
			{
				const Vec2 A = r.points[a], B = r.points[a + 500];
				if (std::hypot(B.x - A.x, B.z - A.z) < 2900.0) continue;
				double worst = 0.0;
				for (size_t k = a; k <= a + 500; k += 10) worst = std::max(worst, DistPointSegment(r.points[k], A, B, nullptr));
				if (worst < 6.0) ++straight;
			}
		}
		Check(straight == 0, "eau v1.0.129 : aucun cours d'eau tire au cordeau sur 3 km");
		int inCity = 0;
		for (const River& r : g.rivers)
			for (const Vec2& p : r.points)
				for (const CityDef& c : g.cities)
				{
					if (c.id == "ville_sysigie") continue; // ville-île entre les deux bras du fleuve
					// FEY-09 (21/12/2026) : une ville perchée qui couvre sa butte jusqu'à la rivière
					// (river_clearance_m) : la rivière passe au pied de la butte, jamais sur ses gradins.
					if (c.acropole.enabled && c.acropole.riverClearanceM > 0.0)
					{
						// FEY-12 : pied de la pente d'une ville en plateau, mesuré depuis son centre.
						const Vec2 ac = c.acropole.plateau ? c.acropole.plateauCenter : c.acropole.summit;
						if (std::hypot(p.x - ac.x, p.z - ac.z) < 0.9 * c.acropole.FootRadiusM()) { ++inCity; break; }
						continue;
					}
					if (std::hypot(p.x - c.center.x, p.z - c.center.z) < c.radiusM + 50.0) { ++inCity; break; }
				}
		Check(inCity == 0, "eau v1.0.129 : aucun cours d'eau dans une ville");
		// Ponts : cellule de Syzygie (le fleuve, ses deux bras et les routes de l'île).
		BuildMacroRoads(g);
		auto w = std::make_unique<World>();
		int n = 0, e = 0;
		ParseCellId("N009_W011", n, e);
		InitCell(*w, g, { n, e });
		BuildPlaces(*w); BuildCellTerrain(*w); FlattenSettlements(*w); CarveWater(*w); ApplyRoads(*w); FillSeaPockets(*w);
		std::string e2;
		ImportLegacyContent(*w, e2);
		BuildSettlements(*w); BuildBridges(*w);
		size_t deck = 0;
		// Atelier décors T2 (n° 81-83) : modules de pont (tablier de pierre, passerelle, cordes).
		size_t parapets = 0;
		for (const ScatterDef& s : w->scatter)
		{
			deck += (s.mesh.find("Bridge_Stone_Deck_1") != std::string::npos || s.mesh.find("Boardwalk_Deck_1") != std::string::npos
				|| s.mesh.find("Bridge_Rope_Deck_1") != std::string::npos) && (s.flags & 1u) ? 1 : 0;
			deck += s.mesh.find("Bridge_Stone_Hump_1") != std::string::npos && (s.flags & 1u) ? 4 : 0;   // une arche = 4 dalles
			parapets += s.mesh.find("Bridge_Stone_Parapet_1") != std::string::npos && (s.flags & 1u) ? 1 : 0;
		}
		Check(w->report.bridges >= 2 && deck >= 10, "eau v1.0.129 : ponts a Syzygie, tablier de dalles marchable");
		size_t humps = 0;
		for (const ScatterDef& s : w->scatter) humps += s.mesh.find("Bridge_Stone_Hump_1") != std::string::npos ? 1 : 0;
		Check(parapets >= 4 || humps >= 1, "atelier decors T2-T3 : garde-corps de pierre ou pont en dos d'ane");
	}

	/// Lot carte v1.0.136 (plan « Plan de l'Oracle, extérieur ») : le Camp de l'Oracle (N000_E000,
	/// `layout: "oracle"`) n'est plus un village générique : aucun bâtiment (maison européenne)
	/// dans le camp, au moins 40 tentes de pèlerins (océan de tentes, 240-350 m), 2 escaliers et
	/// 2 portes (v1.0.145 ; 8 avant), au moins 18 menhirs épars (420-900 m) dont des lueurs bleues, rocher
	/// d'au moins 50 m au-dessus de la plaine (parois au-delà de 45°), aucune route sur le rocher,
	/// échoppes le long du chemin du sud-ouest, services gardés (auberge et aubergiste, étals et
	/// marchands, un seul cimetière du camp), ni faune ni monstre dans le camp.
	/// v1.0.146 (décisions du propriétaire du 02/12/2026) — carte instanciée « interieurs » :
	/// la salle des Échos quitte le rocher pour la cellule N000_E000 de cette carte, jouée en un
	/// exemplaire par groupe (shard, InstanceDirectory).
	/// 07/12/2026 (lot 2 de l'atelier) — la salle devient un DONJON de six sections creusé dans
	/// une masse de roche (tools/world_gen/lib/OracleEchoHall.cpp) : Seuil, Chœur fêlé, Palier,
	/// Puits des Questions, Archives, Antichambre, puis l'arène du Gardien. Vérifie : parcours
	/// praticable de l'arrivée à l'arène (pentes ≤ 45°), longueur du parcours, secrets fermés
	/// (alcôve derrière sa herse, fond du Puits accessible par la trappe seule), créatures et
	/// mécanismes posés sur un sol plat, énigme des quatre leviers, raccourci, deux sorties.
	void TestInterieursV1146()
	{
		using namespace tools::world_gen;
		GlobalWorld g;
		std::string err;
		const bool ok = LoadWorldMaster(LCDLLN_CONTENT_DIR, "interieurs", g.master, err);
		g.contentRoot = LCDLLN_CONTENT_DIR;
		Check(ok && g.master.cellMap == engine::world::cells::CellMap::Interieurs, "interieurs v1.0.146 : master de la carte instanciee charge");
		if (!ok) { std::fprintf(stderr, "  %s\n", err.c_str()); return; }
		BuildMacroTerrain(g); BuildMacroRivers(g); BuildMacroRoads(g);
		auto w = std::make_unique<World>();
		InitCell(*w, g, { 0, 0 });
		BuildPlaces(*w); BuildCellTerrain(*w); FlattenSettlements(*w); CarveWater(*w); ApplyRoads(*w); FillSeaPockets(*w);
		std::string e2;
		ImportLegacyContent(*w, e2);
		BuildSettlements(*w); BuildLandmarks(*w); BuildBridges(*w); BuildPopulation(*w);
		const CityDef* c = w->FindCity("salle_echos");
		Check(c != nullptr, "interieurs v1.0.146 : salle des Echos generee dans N000_E000");
		if (!c) return;
		const Vec2 o = c->center;
		const double floorY = c->plateauY;
		Check(std::fabs(w->HeightAt(o) - floorY) < 0.6 && std::fabs(w->HeightAt(o + Vec2{ -15.0, 10.0 }) - floorY) < 0.6
			&& w->HeightAt(o + Vec2{ 0.0, 40.0 }) - floorY > 50.0 && w->HeightAt(o + Vec2{ 0.0, -60.0 }) - floorY > 50.0,
			"interieurs v1.0.146 : arene creusee dans la masse de roche (fermee au nord et au sud)");
		for (const std::string& warning : w->report.warnings)
			if (warning.find("salle des Echos") != std::string::npos) std::fprintf(stderr, "  %s\n", warning.c_str());
		const bool flat = std::none_of(w->report.warnings.begin(), w->report.warnings.end(),
			[](const std::string& s) { return s.find("salle des Echos") != std::string::npos; });
		Check(flat, "donjon des Echos : creatures, mecanismes, passages et arrivee sur un sol plat (autocontrole)");

		// --- Parcours : inondation du relief depuis l'arrivée, d'une maille à sa voisine quand
		//     la pente reste praticable (≤ 45° ≈ dénivelé < 0,9 maille). Les herses ne sont pas
		//     du relief : l'alcôve est atteinte ; le fond du Puits (falaise) ne l'est pas.
		Check(w->instanceEntries.size() == 1 && w->instanceEntries[0].templateId == "salle_echos",
			"interieurs v1.0.146 : une arrivee d'exemplaire, pour le modele salle_echos");
		if (w->instanceEntries.empty()) return;
		const Vec2 arrival = w->instanceEntries[0].position;
		const Grid<double>& H = w->height;
		std::vector<int> steps(static_cast<size_t>(H.width) * static_cast<size_t>(H.height), -1);
		{
			std::vector<int> queue;
			const int start = H.IndexZ(arrival.z) * H.width + H.IndexX(arrival.x);
			steps[static_cast<size_t>(start)] = 0;
			queue.push_back(start);
			for (size_t head = 0; head < queue.size(); ++head)
			{
				const int k = queue[head], i = k % H.width, j = k / H.width;
				const int di[4] = { 1, -1, 0, 0 }, dj[4] = { 0, 0, 1, -1 };
				for (int d = 0; d < 4; ++d)
				{
					const int ni = i + di[d], nj = j + dj[d];
					if (ni < 0 || nj < 0 || ni >= H.width || nj >= H.height) continue;
					const size_t nk = static_cast<size_t>(nj) * static_cast<size_t>(H.width) + static_cast<size_t>(ni);
					if (steps[nk] >= 0 || std::fabs(H.At(ni, nj) - H.At(i, j)) > H.step * 0.9) continue;
					steps[nk] = steps[static_cast<size_t>(k)] + 1;
					queue.push_back(static_cast<int>(nk));
				}
			}
		}
		auto StepsTo = [&](Vec2 p) {
			return steps[static_cast<size_t>(H.IndexZ(p.z)) * static_cast<size_t>(H.width) + static_cast<size_t>(H.IndexX(p.x))];
		};
		const int toArena = StepsTo(o);
		Check(toArena > 0 && toArena * H.step > 550.0,
			"donjon des Echos : l'arene est atteinte a pied depuis l'arrivee, par un parcours de plus de 550 m");
		Check(w->HeightAt(arrival) - floorY > 40.0, "donjon des Echos : le parcours descend du Seuil (48 m plus haut) a l'arene");

		// --- Créatures : toutes atteignables, dans l'ordre du parcours ; aucun habitant.
		int boss = 0, echoes = 0, voices = 0, archivist = 0, wanderers = 0, sentinels = 0, villagers = 0, unreachable = 0, far = 0;
		int archivistSteps = -1, voiceSteps = -1;
		for (const SpawnerDef& s : w->spawners)
		{
			const double d = std::hypot(s.position.x - o.x, s.position.z - o.z);
			boss += (s.archetypeId == 170u && d < 2.0) ? 1 : 0;
			echoes += (s.archetypeId == 171u && d < 20.0) ? 1 : 0;
			wanderers += s.archetypeId == 172u ? 1 : 0;
			sentinels += s.archetypeId == 177u ? 1 : 0;
			if (s.archetypeId == 174u) { ++archivist; archivistSteps = StepsTo(s.position); }
			if (s.archetypeId == 176u) { ++voices; voiceSteps = StepsTo(s.position); }
			villagers += s.routineKind.empty() ? 0 : 1;
			unreachable += StepsTo(s.position) < 0 ? 1 : 0;
			// Le shard ne recopie dans l'exemplaire que les spawners à moins de 600 m de l'arrivée.
			far += std::hypot(s.position.x - arrival.x, s.position.z - arrival.z) > 590.0 ? 1 : 0;
		}
		Check(boss == 1 && echoes == 4 && villagers == 0, "interieurs v1.0.146 : Gardien et 4 echos dans l'arene, aucun habitant");
		Check(voices == 3 && archivist == 1 && wanderers >= 12 && sentinels >= 3,
			"donjon des Echos : 3 Voix du Choeur, l'Archiviste, au moins 12 echos errants et 3 sentinelles");
		Check(unreachable == 0 && far == 0, "donjon des Echos : chaque creature est sur le parcours et a portee de l'arrivee (600 m)");
		Check(voiceSteps > 0 && voiceSteps < archivistSteps && archivistSteps < toArena,
			"donjon des Echos : Choeur fele, puis Archiviste, puis Gardien dans l'ordre du parcours");

		// --- Objets à deux états.
		auto Mech = [&](const std::string& id) -> const MechanismGenDef* {
			for (const MechanismGenDef& m : w->mechanisms) if (m.id == id) return &m;
			return nullptr;
		};
		int levers = 0, gates = 0, chests = 0, traps = 0, zones = 0, secrets = 0, bigChests = 0;
		std::set<std::string> mechIds;
		bool uniqueIds = true, chestsHaveLoot = true;
		for (const MechanismGenDef& m : w->mechanisms)
		{
			uniqueIds = mechIds.insert(m.id).second && uniqueIds;
			levers += m.kind == "lever"; gates += m.kind == "gate"; chests += m.kind == "chest";
			traps += m.kind == "trapdoor"; zones += m.kind == "zone";
			secrets += (m.kind == "chest" && m.event == "salle_echos:secret") ? 1 : 0;
			if (m.kind == "chest" && m.lootSource == 0u) chestsHaveLoot = false;
			bigChests += (m.kind == "chest" && m.lootRoll) ? 1 : 0;
		}
		Check(uniqueIds && levers == 6 && gates == 2 && chests == 4 && traps == 1 && zones == 1,
			"donjon des Echos : 6 leviers, 2 herses, 4 coffres, 1 trappe, 1 zone (identifiants uniques)");
		Check(secrets == 3 && chestsHaveLoot, "donjon des Echos : trois coffres de secret, chaque coffre a sa source de butin");
		{
			// Décision du propriétaire du 08/12/2026 : les coffres de secret sont de PETITS coffres
			// (à chacun le sien) ; la récompense de l'énigme est un GROS coffre (butin tiré).
			const MechanismGenDef* big = Mech("salle_echos_coffre_enigme");
			Check(bigChests == 1 && big != nullptr && big->lootRoll,
				"donjon des Echos : un seul gros coffre (recompense de l'enigme), butin tire entre les joueurs");
		}
		const MechanismGenDef* riddle = Mech("salle_echos_herse_archives");
		bool riddleOk = riddle && riddle->sequence.size() == 4 && riddle->event == "salle_echos:enigme";
		if (riddleOk)
		{
			std::set<std::string> distinct(riddle->sequence.begin(), riddle->sequence.end());
			riddleOk = distinct.size() == 4;
			for (const std::string& id : riddle->sequence)
			{
				const MechanismGenDef* l = Mech(id);
				riddleOk = riddleOk && l && l->kind == "lever" && l->opens.empty() && StepsTo(l->position) < StepsTo(riddle->position);
			}
			riddleOk = riddleOk && StepsTo(riddle->position) > archivistSteps - 4 && StepsTo(riddle->position) < toArena;
		}
		Check(riddleOk, "donjon des Echos : la herse des Archives exige quatre leviers distincts, poses avant elle sur le parcours");
		const MechanismGenDef* alcoveLever = Mech("salle_echos_levier_alcove");
		const MechanismGenDef* alcoveGate = Mech("salle_echos_herse_alcove");
		const MechanismGenDef* alcoveChest = Mech("salle_echos_coffre_alcove");
		Check(alcoveLever && alcoveGate && alcoveChest && alcoveLever->opens == std::vector<std::string>{ "salle_echos_herse_alcove" }
			&& alcoveGate->sequence.empty()
			&& std::hypot(alcoveChest->position.x - alcoveGate->position.x, alcoveChest->position.z - alcoveGate->position.z) > 12.0,
			"donjon des Echos : alcove secrete fermee par une herse que commande le levier du Palier");
		int gateWalls = 0, usableGates = 0;
		for (const InteractableDef& d : w->interactables)
			if (d.mechanism == "salle_echos_herse_alcove" || d.mechanism == "salle_echos_herse_archives")
			{
				gateWalls += d.gateHalfWidthM >= 3.5 ? 1 : 0;
				usableGates += d.mechanismUsable ? 1 : 0;
			}
		tools::world_gen::toolbox::FinalizeMechanisms(*w); // fait par l'écriture de la cellule
		for (const InteractableDef& d : w->interactables)
			if (d.mechanism == "salle_echos_herse_alcove") usableGates += d.mechanismUsable ? 1 : 0;
		Check(gateWalls == 2 && usableGates == 1,
			"donjon des Echos : les deux herses ferment leur baie ; aucune n'est actionnable a la main une fois la cellule ecrite");
		const MechanismGenDef* zone = Mech("salle_echos_zone_arene");
		Check(zone && zone->event == "enter:arene" && std::hypot(zone->position.x - o.x, zone->position.z - o.z) < 28.0
			&& StepsTo(zone->position) < toArena,
			"donjon des Echos : la zone d'entree de l'arene signale enter:arene (depart de la minuterie)");

		// --- Passages : deux sorties, trappe du Puits (aller simple gardé + remontée), raccourci.
		const PassageDef* down = nullptr; const PassageDef* up = nullptr; const PassageDef* go = nullptr; const PassageDef* back = nullptr;
		int exits = 0;
		bool exitsOk = true;
		for (const PassageDef& p : w->passages)
		{
			if (p.instanceExit)
			{
				++exits;
				exitsOk = exitsOk && p.requiredQuests.empty() && p.requiresMechanism.empty()
					&& std::hypot(p.position.x - arrival.x, p.position.z - arrival.z) > p.radiusM + 2.0;
			}
			if (p.id == "salle_echos_trappe_descente") down = &p;
			if (p.id == "salle_echos_puits_remontee") up = &p;
			if (p.id == "salle_echos_raccourci_aller") go = &p;
			if (p.id == "salle_echos_raccourci_retour") back = &p;
		}
		Check(w->passages.size() == 6 && exits == 2 && exitsOk,
			"donjon des Echos : deux sorties d'exemplaire (Seuil et arene), libres, hors de l'arrivee");
		Check(down && up && down->requiresMechanism == "salle_echos_trappe_puits" && StepsTo(down->position) > 0
			&& StepsTo(down->destination) < 0 && StepsTo(up->position) < 0 && StepsTo(up->destination) > 0 && up->requiresMechanism.empty()
			&& w->HeightAt(down->position) - w->HeightAt(down->destination) > 20.0,
			"donjon des Echos : le fond du Puits n'est atteint que par la trappe ouverte, et on en remonte librement");
		auto Clear = [](const PassageDef& a, const PassageDef& b) {
			return std::hypot(a.destination.x - b.position.x, a.destination.z - b.position.z) > b.radiusM + 2.0;
		};
		Check(go && back && go->requiresMechanism == "salle_echos_levier_raccourci" && back->requiresMechanism == go->requiresMechanism
			&& Mech(go->requiresMechanism) && Clear(*go, *back) && Clear(*back, *go)
			&& std::hypot(go->position.x - arrival.x, go->position.z - arrival.z) < 14.0
			&& StepsTo(go->destination) > archivistSteps && !go->deniedMessage.empty(),
			"donjon des Echos : raccourci Seuil <-> Antichambre garde par son levier, sans boucle de teleportation");
		// 09/12/2026 — un portail affiché doit être utilisable : les deux vortex du raccourci
		// portent la condition du levier (invisibles tant qu'il est fermé) ; tout autre vortex
		// de la carte (sorties, remontée du Puits) reste sans condition de mécanisme.
		{
			int gated = 0, gatedOnPassage = 0, others = 0;
			for (const VortexDef& v : w->vortices)
			{
				if (v.requiresMechanism.empty()) { ++others; continue; }
				++gated;
				for (const PassageDef* p : { go, back })
					if (p != nullptr && v.requiresMechanism == p->requiresMechanism
						&& std::hypot(v.position.x - p->position.x, v.position.z - p->position.z) < 0.1)
						++gatedOnPassage;
			}
			Check(gated == 2 && gatedOnPassage == 2 && others >= 2,
				"donjon des Echos 09/12/2026 : vortex du raccourci caches tant que le levier est ferme, les autres toujours visibles");
		}
		bool vortexOk = w->vortices.size() == 5;
		int raidVortices = 0;
		for (const VortexDef& v : w->vortices)
		{
			raidVortices += v.kind == VortexDef::Kind::Raid ? 1 : 0;
			vortexOk = vortexOk && v.requiredQuests.empty() && std::fabs(v.groundY - w->HeightAt(v.position)) < 0.6;
		}
		Check(vortexOk && raidVortices == 2,
			"interieurs 06/12/2026 : vortex toujours vifs, au sol ; violet du raid sur les deux sorties");
		int dark = 0;
		for (const AmbianceZoneDef& z : w->ambianceZones) dark += z.darkness > 0.5 ? 1 : 0;
		Check(dark == 1 && w->starts.empty(), "interieurs v1.0.146 : donjon sombre, aucun point de depart");
		Check(w->pointLights.size() >= 50 && w->pointLights.size() <= 120,
			"donjon des Echos : chaque section est eclairee (50 a 120 lumieres)");
	}

	/// v1.0.149 — LA LUNE (docs/world/PORTAILS.md) : master (9 cellules, départ de la Lune
	/// Noire, arche reliée à la Tour Carrée), cellule du palais (donjon, bibliothèque et archives,
	/// arche, vortex vert, arrivée explicite, gardes, cuvette de la cité, aucune végétation),
	/// arche au cœur de la Tour Carrée des Royaumes (vortex vert conditionnel, arrivée dans la
	/// tour), puis génération complète (portals.json, départ, zone.json lunaire, secrets).
	void TestLuneV1149()
	{
		using namespace tools::world_gen;
		namespace fs = std::filesystem;
		namespace wc = engine::world::cells;
		// --- Masters : liaison réciproque et conditions.
		{
			WorldMaster lune, roy;
			std::string err;
			const bool okL = LoadWorldMaster(LCDLLN_CONTENT_DIR, "lune", lune, err);
			if (!okL) std::fprintf(stderr, "  %s\n", err.c_str());
			const bool okR = LoadWorldMaster(LCDLLN_CONTENT_DIR, "royaumes", roy, err);
			Check(okL && okR && lune.cellMap == wc::CellMap::Lune && lune.generatedCells.size() == 9u && !lune.connectStartCities,
				"lune v1.0.149 : master de la Lune (9 cellules, sans corridor)");
			if (!okL || !okR) return;
			const PoiDef* arche = nullptr;
			const PoiDef* tour = nullptr;
			for (const PoiDef& p : lune.pois) if (p.id == "poi_lune_arche") arche = &p;
			for (const PoiDef& p : roy.pois) if (p.id == "poi_arche") tour = &p;
			Check(lune.cities.size() == 1u && lune.cities[0].startFor == std::vector<std::string>{ "lune_noire" }
				&& lune.cities[0].faction == "lune_noire" && lune.cities[0].kind == "capitale",
				"lune v1.0.149 : capitale de la Lune Noire, depart de la faction");
			Check(arche && tour && arche->link == "royaumes:poi_arche" && tour->link == "lune:poi_lune_arche" && tour->kind == "tour"
				&& std::fabs(arche->portalRadiusM - 2.5) < 1e-9 && std::fabs(tour->portalRadiusM - 2.5) < 1e-9
				&& arche->freeFactions.empty() && arche->requiredQuests.empty()
				&& tour->freeFactions == std::vector<std::string>{ "lune_noire" }
				&& tour->requiredQuests == std::vector<std::string>{ "lune_incursion" } && !tour->deniedMessage.empty(),
				"lune v1.0.149 : arche de la Tour Carree <-> arche de la Lune (Lune Noire libre, sinon quete d'incursion)");
		}
		// --- Cellule du palais (N000_E000).
		{
			GlobalWorld g;
			std::string err;
			const bool ok = LoadWorldMaster(LCDLLN_CONTENT_DIR, "lune", g.master, err);
			g.contentRoot = LCDLLN_CONTENT_DIR;
			if (!ok) return;
			BuildMacroTerrain(g); BuildMacroRivers(g); BuildMacroRoads(g);
			auto w = std::make_unique<World>();
			InitCell(*w, g, { 0, 0 });
			BuildPlaces(*w); BuildCellTerrain(*w); FlattenSettlements(*w); CarveWater(*w); ApplyRoads(*w); FillSeaPockets(*w);
			std::string e2;
			ImportLegacyContent(*w, e2);
			BuildSettlements(*w); BuildLandmarks(*w); BuildBridges(*w); BuildMicroLandmarks(*w); BuildForestMask(*w);
			BuildVegetation(*w); BuildShoreVegetation(*w); BuildPopulation(*w);
			const CityDef* c = w->FindCity("palais_lune_noire");
			const PoiDef* arche = nullptr;
			const PoiDef* donjon = nullptr;
			for (const PoiDef& p : w->pois)
			{
				if (p.id == "poi_lune_arche") arche = &p;
				if (p.id == "poi_lune_donjon") donjon = &p;
			}
			Check(c && arche && donjon, "lune v1.0.149 : capitale, arche et donjon dans N000_E000");
			if (!c || !arche || !donjon) return;
			auto dist = [](Vec2 a, Vec2 b) { return std::hypot(a.x - b.x, a.z - b.z); };
			// Cuvette de la cité : le rebord (≈ 820 m) domine le fond.
			double rim = 0.0;
			for (int k = 0; k < 8; ++k)
				rim += w->HeightAt(c->center + Vec2{ std::cos(k * 0.785398), std::sin(k * 0.785398) } * 820.0) / 8.0;
			Check(rim - w->HeightAt(c->center) > 25.0, "lune v1.0.149 : la cite au fond d'une cuvette (rebord plus haut)");
			int throne = 0, bookcases = 0, archGothic = 0, ochre = 0, trees = 0, bones = 0, treasure = 0;
			for (const ScatterDef& s : w->scatter)
			{
				throne += (s.mesh.find("Throne_Wood_1") != std::string::npos && dist(s.position, donjon->center) < 45.0) ? 1 : 0;
				bookcases += (s.mesh.find("Bookcase_Tall_1") != std::string::npos && dist(s.position, donjon->center) < 45.0) ? 1 : 0;
				treasure += (s.mesh.find("Treasure_Pile_1") != std::string::npos && dist(s.position, donjon->center) < 45.0) ? 1 : 0;
				archGothic += (s.mesh.find("Portal_Gothic_1") != std::string::npos && dist(s.position, arche->center) < 0.5) ? 1 : 0;
				ochre += (s.mesh.find("Wall_Sandstone_Straight") != std::string::npos && dist(s.position, arche->center) < 20.0) ? 1 : 0;
				// Plantes en pot de la cité admises (cultivées sous abri) ; aucune végétation au sol.
				trees += ((s.mesh.find("Tree") != std::string::npos && s.mesh.find("_Potted") == std::string::npos)
					|| s.mesh.find("Pine") != std::string::npos || s.mesh.find("Grass_") != std::string::npos
					|| s.mesh.find("Bush_") != std::string::npos) ? 1 : 0;
				bones += (s.mesh.find("Bones_Scatter") != std::string::npos && dist(s.position, c->center) > 600.0) ? 1 : 0;
			}
			Check(throne == 1 && bookcases >= 12 && treasure == 1, "lune v1.0.149 : donjon (salle du trone, bibliotheque, archives)");
			Check(archGothic == 1 && ochre >= 200, "lune v1.0.149 : arche gothique et anneau de piliers d'ocre");
			Check(trees == 0 && bones >= 10, "lune v1.0.149 : aucune vegetation, petits lieux lunaires (squelettes de vers)");
			const VortexDef* vx = nullptr;
			for (const VortexDef& v : w->vortices) if (dist(v.position, arche->center) < 0.5) vx = &v;
			Check(vx && vx->kind == VortexDef::Kind::Voyage && vx->requiredQuests.empty() && vx->freeFactions.empty(),
				"lune v1.0.149 : vortex vert sur l'arche, toujours vif");
			Check(arche->hasArrival && dist(arche->arrival, arche->center) > arche->portalRadiusM + 1.0
				&& dist(arche->arrival, c->center) < dist(arche->center, c->center),
				"lune v1.0.149 : arrivee devant l'arche, hors de son rayon, cote palais");
			int guards = 0, worms = 0, crawlers = 0, servants = 0;
			for (const SpawnerDef& s : w->spawners)
			{
				guards += (s.archetypeId == 261u && dist(s.position, donjon->center) < 60.0) ? 1 : 0;
				worms += (s.archetypeId == 180u && dist(s.position, arche->center) < 60.0) ? 1 : 0;
				crawlers += s.archetypeId == 181u ? 1 : 0;
				servants += s.archetypeId == 260u ? 1 : 0;
			}
			Check(guards >= 3 && worms == 1 && crawlers >= 4 && servants >= 10,
				"lune v1.0.149 : gardes lunaires, grands vers, vers des crateres, serviteurs");
			bool herald = false, mistress = false, lord = false;
			for (const InteractableDef& d : w->interactables)
			{
				herald = herald || d.npcTargetId == "npc:lune_vaeltharn";
				mistress = mistress || d.npcTargetId == "npc:lune_morgwen";
				lord = lord || d.npcTargetId == "npc:lune_haazheel";
			}
			Check(herald && mistress && lord && w->starts.size() == 1u && w->starts[0].faction == "lune_noire",
				"lune v1.0.149 : heraut, maitresse des vers, Haazheel ; depart de la Lune Noire");
		}
		// --- Tour Carrée (Royaumes S004_E020) : arche au cœur, vortex conditionnel, arrivée.
		{
			GlobalWorld g;
			std::string err;
			const bool ok = LoadWorldMaster(LCDLLN_CONTENT_DIR, "royaumes", g.master, err);
			g.contentRoot = LCDLLN_CONTENT_DIR;
			if (!ok) return;
			BuildMacroTerrain(g); BuildMacroRivers(g); BuildMacroRoads(g);
			auto w = std::make_unique<World>();
			InitCell(*w, g, { -4, 20 });
			BuildPlaces(*w); BuildCellTerrain(*w); FlattenSettlements(*w); CarveWater(*w); ApplyRoads(*w); FillSeaPockets(*w);
			std::string e2;
			ImportLegacyContent(*w, e2);
			BuildSettlements(*w); BuildLandmarks(*w);
			const PoiDef* tour = nullptr;
			for (const PoiDef& p : w->pois) if (p.id == "poi_arche") tour = &p;
			Check(tour != nullptr, "lune v1.0.149 : Tour Carree dans S004_E020");
			if (!tour) return;
			const Vec2 o = tour->center;
			int arch = 0;
			for (const ScatterDef& s : w->scatter)
				arch += (s.mesh.find("Portal_Gothic_1") != std::string::npos && std::hypot(s.position.x - o.x, s.position.z - o.z) < 0.5) ? 1 : 0;
			const VortexDef* vx = nullptr;
			for (const VortexDef& v : w->vortices) if (std::hypot(v.position.x - o.x, v.position.z - o.z) < 0.5) vx = &v;
			const double da = std::hypot(tour->arrival.x - o.x, tour->arrival.z - o.z);
			Check(arch == 1 && vx && vx->kind == VortexDef::Kind::Voyage
				&& vx->freeFactions == std::vector<std::string>{ "lune_noire" }
				&& vx->requiredQuests == std::vector<std::string>{ "lune_incursion" },
				"lune v1.0.149 : arche au coeur de la Tour Carree, vortex vert conditionnel");
			Check(tour->hasArrival && da > tour->portalRadiusM + 0.5 && da < 4.5,
				"lune v1.0.149 : arrivee depuis la Lune dans la tour (entre l'arche et la porte)");
		}
		// --- Génération complète de la Lune : sorties globales et zone.json.
		{
			const fs::path tmp = fs::temp_directory_path() / "lcdlln_world_gen_tests_lune";
			std::error_code ec;
			fs::remove_all(tmp, ec);
			GenOptions o;
			o.contentRoot = LCDLLN_CONTENT_DIR;
			o.worldId = "lune";
			o.outputRoot = tmp.string();
			GenReport r;
			std::string err;
			const bool ok = RunWorldGen(o, r, err);
			if (!ok) std::fprintf(stderr, "  %s\n", err.c_str());
			Check(ok && r.cells == 9 && r.portals == 1, "lune v1.0.149 : generation des 9 cellules, un portail");
			if (!ok) return;
			const std::string portals = ReadText(tmp / "world/lune/portals.json");
			Check(portals.find("\"link\": \"royaumes:poi_arche\"") != std::string::npos && portals.find("\"radius_m\": 2.5") != std::string::npos
				&& portals.find("\"arrival_x\"") != std::string::npos, "lune v1.0.149 : portals.json (arche, rayon, arrivee)");
			const std::string starts = ReadText(tmp / "world/lune/start_locations.json");
			Check(starts.find("\"start_factions\": \"lune_noire\"") != std::string::npos && starts.find("lune_n000_e000") != std::string::npos
				&& starts.find("\"humains\": {") == std::string::npos, "lune v1.0.149 : depart de la Lune Noire sur la Lune");
			const std::string zone = ReadText(tmp / "zones/lune_n000_e000/zone.json");
			Check(zone.find("\"lunar_layer\": true") != std::string::npos && zone.find("\"voyage\"") != std::string::npos,
				"lune v1.0.149 : zone.json (regolithe, vortex vert)");
			const std::string places = ReadText(tmp / "world/lune/places.json");
			const std::string secrets = ReadText(tmp / "world/lune/secret_places.json");
			Check(places.find("poi_lune_citernes") == std::string::npos && places.find("poi_lune_belvedere") == std::string::npos
				&& secrets.find("poi_lune_citernes") != std::string::npos && places.find("poi_lune_donjon") != std::string::npos,
				"lune v1.0.149 : lieux secrets hors de places.json (secret_places.json seulement)");
			tools::zone_builder::JsonValue root; std::string e;
			const bool okJ = tools::zone_builder::ParseJsonDocument(ReadText(tmp / "zones/lune_s001_e001/spawners.json"), root, e);
			const auto* zid = okJ ? tools::zone_builder::FindObjectMember(root, "zoneId") : nullptr;
			Check(zid && static_cast<uint32_t>(zid->numberValue) == wc::CellZoneId({ -1, 1 }, wc::CellMap::Lune)
				&& ReadText(tmp / "zones/lune_s001_e001/spawners.json").find("\"archetypeId\": 182") != std::string::npos,
				"lune v1.0.149 : zone ids de la Lune, ver-mere au nid");
			fs::remove_all(tmp, ec);
		}
	}

	void TestOracleV1136()
	{
		using namespace tools::world_gen;
		GlobalWorld g;
		std::string err;
		const bool ok = LoadWorldMaster(LCDLLN_CONTENT_DIR, "royaumes", g.master, err);
		// v1.0.146 : le camp lit la boîte des meshes (pans de toile posés au sol).
		g.contentRoot = LCDLLN_CONTENT_DIR;
		Check(ok, "oracle v1.0.136 : master royaumes charge");
		if (!ok) return;
		const CityDef* mc = nullptr;
		for (const CityDef& c : g.master.cities) if (c.id == "ville_oracle_camp") mc = &c;
		Check(mc && mc->layout == "oracle" && mc->cell == "N000_E000", "oracle v1.0.136 : camp de l'Oracle en mise en page oracle");
		if (!mc) return;
		BuildMacroTerrain(g); BuildMacroRivers(g); BuildMacroRoads(g);
		auto w = std::make_unique<World>();
		InitCell(*w, g, { 0, 0 });
		BuildPlaces(*w); BuildCellTerrain(*w); FlattenSettlements(*w); CarveWater(*w); ApplyRoads(*w); FillSeaPockets(*w);
		std::string e2;
		ImportLegacyContent(*w, e2);
		BuildSettlements(*w); BuildLandmarks(*w); BuildBridges(*w); BuildPopulation(*w);
		const CityDef* c = w->FindCity("ville_oracle_camp");
		const SettlementLayout* L = nullptr;
		for (const SettlementLayout& l : w->layouts) if (l.cityId == "ville_oracle_camp") L = &l;
		Check(c && L, "oracle v1.0.136 : camp genere dans N000_E000");
		if (!c || !L) return;
		const Vec2 o = c->center;
		auto dist = [&](Vec2 p) { return std::hypot(p.x - o.x, p.z - o.z); };
		int houses = 0;
		for (const BuildingPlacementDef& b : w->buildings) houses += (b.cityId == c->id || dist(b.position) < 700.0) ? 1 : 0;
		int tents = 0, stairs = 0, doors = 0, stones = 0, giantStones = 0, stallsSw = 0, blueStones = 0;
		int stairsNoCollision = 0;
		int canvas = 0, canvasAirborne = 0;
		const double aSw = 3.0 * 3.141592653589793 / 4.0;
		const Vec2 sw{ std::cos(aSw), std::sin(aSw) };
		for (const ScatterDef& s : w->scatter)
		{
			const double d = dist(s.position);
			// ORA-38 (13/12/2026) : une tente courte sur quatre est une tente haute (pavillon, rayée).
			const bool tentMesh = s.mesh.find("Tent_Pilgrim_") != std::string::npos
				|| s.mesh.find("Tent_Pavilion_1") != std::string::npos || s.mesh.find("Tent_Striped_1") != std::string::npos
				|| s.mesh.find("Tent_Round_") != std::string::npos; // ORA-50 (20/12/2026 soir)
			if (tentMesh && (s.flags & 1u) && d > 220.0 && d < 432.0) ++tents;
			// v1.0.146 : bloc arrondi plus long sur l'axe SE-NO (pied jusqu'à ≈ 178 m) : bas des
			// escaliers jusqu'à ≈ 226 m du centre.
			if (s.mesh.find("Stairs_Exterior_Straight") != std::string::npos && d < 240.0) ++stairs;
			// 06/12/2026 : marches solides (pièces du catalogue de collision, bits kSolid | kPiece).
			if (s.mesh.find("Stairs_Exterior_Straight") != std::string::npos && d < 240.0 && (s.flags & 3u) != 3u)
				++stairsNoCollision;
			// v1.0.141 : grandes portes peintes (8 dehors + 2 portes intérieures des salles).
			// 09/12/2026 : sept portes fermées (Oracle_Door_Grand) et la porte SO ouverte
			// (Oracle_Gate_Grand_Open) ; plus de porte intérieure au fond du couloir.
			if ((s.mesh.find("Oracle_Door_Grand") != std::string::npos || s.mesh.find("Oracle_Gate_Grand_Open") != std::string::npos)
				&& d < 170.0) ++doors;
			// v1.0.146 : une vingtaine de menhirs géants (≈ 40 m) mêlés aux tentes (BD-T2 p.44).
			if (s.mesh.find("Oracle_Menhir_") != std::string::npos)
			{
				++stones;
				giantStones += (s.mesh.find("Oracle_Menhir_Giant_") != std::string::npos && d > 220.0 && d < 420.0) ? 1 : 0;
			}
			// v1.0.146 : pans de toile (tentes pyramidales, pavillon, échoppes) : le client pose
			// le point le plus bas du pan incliné sur le sol puis ajoute yOffset ; un pan posé au
			// sol a donc un yOffset proche de 0 (avant : hauteur du pivot, tentes en l'air).
			if (s.mesh.find("Overhang_Roof_Plaster") != std::string::npos && s.tiltDeg > 30.0 && d < 900.0)
			{
				++canvas;
				canvasAirborne += std::fabs(s.yOffset) > 0.6 ? 1 : 0;
			}
			if (s.mesh.find("Stall_") != std::string::npos && d > 340.0 && d < 760.0)
			{
				const Vec2 q{ s.position.x - o.x, s.position.z - o.z };
				const double along = q.x * sw.x + q.z * sw.z, across = std::fabs(q.x * -sw.z + q.z * sw.x);
				stallsSw += (along > 0.0 && across < 15.0) ? 1 : 0;
			}
		}
		for (const PointLightDef& l : w->pointLights)
			blueStones += (l.id.find("_menhir_") != std::string::npos && l.b > l.r) ? 1 : 0;
		std::fprintf(stderr, "  oracle : maisons %d, tentes %d, marches %d, portes %d, menhirs %d (%d geants, %d lueurs), echoppes SO %d, pans de toile %d (%d en l'air)\n",
			houses, tents, stairs, doors, stones, giantStones, blueStones, stallsSw, canvas, canvasAirborne);
		Check(houses == 0, "oracle v1.0.136 : aucune maison europeenne dans le camp");
		// Retour propriétaire du 23/11/2026 : « pas assez de tentes autour » -> quinze rangs.
		Check(tents >= 1200, "oracle : ocean de tentes de pelerins (1200 tentes au moins)");
		// v1.0.141 : escaliers de 6 m (15 rangs de 2 pièces de 3 m). v1.0.146 (décision du
		// propriétaire du 02/12/2026, lore v1.0.113) : huit escaliers et huit grandes portes
		// dehors.
		// + grand escalier intérieur (8 rangs de 4 pièces) et porte du couloir.
		Check(stairs == 8 * 30 + 32 && doors == 8, "oracle 09/12/2026 : 8 escaliers de 6 m, 8 grandes portes (7 fermees, SO ouverte), grand escalier");
		// 06/12/2026 — aucune grande porte enterrée : le relief (≈ 4,9 m par point) lissait le fond
		// des entailles sur ≈ 7 m et couvrait jusqu'à 26 m de roche les portes hors de l'axe des
		// mailles. Sol sous toute l'empreinte de chaque porte au plus 0,5 m au-dessus de sa base ;
		// parois sculptées : 8 fonds d'entaille + 2 flancs et le fond du couloir.
		{
			int buried = 0, doorsSeen = 0, backWalls = 0;
			for (const ScatterDef& s : w->scatter)
			{
				const double d = dist(s.position);
				if (s.mesh.find("Oracle_Hall_Wall") != std::string::npos && d > 104.0 && d < 240.0) ++backWalls;
				if ((s.mesh.find("Oracle_Door_Grand") == std::string::npos && s.mesh.find("Oracle_Gate_Grand_Open") == std::string::npos)
					|| d > 240.0) continue;
				++doorsSeen;
				const double base = w->HeightAt(s.position) + s.yOffset;
				const Vec2 n{ (s.position.x - o.x) / d, (s.position.z - o.z) / d }, t{ -n.z, n.x };
				double worst = -1e9;
				for (double u = -5.0 * s.scale; u <= 5.0 * s.scale + 1e-9; u += 0.5)
					for (double v = -0.8; v <= 0.8 + 1e-9; v += 0.4)
						worst = std::max(worst, w->HeightAt(Vec2{ s.position.x + t.x * u + n.x * v, s.position.z + t.z * u + n.z * v }) - base);
				if (worst > 0.5) ++buried;
			}
			Check(doorsSeen == 8 && buried == 0, "oracle 09/12/2026 : aucune grande porte enterree dans le relief (8 portes du rocher)");
			// 8 parois de fond (celle du SO relevee au-dessus du linteau), 2 flancs du couloir,
			// 2 piedroits du passage de la porte SO ouverte.
			Check(backWalls == 12, "oracle 09/12/2026 : parois sculptees au fond des 8 entailles, aux flancs du couloir et du passage SO");
		}
		// 12/12/2026 (décision du propriétaire) — cycle lunaire des huit portes : chaque grande
		// porte porte sa phase (Oracle_Door_Grand_Phase_<p> fermée, Oracle_Gate_Grand_Open_Phase_<p>
		// ouverte au SO). Phase attendue selon la direction de la porte : N 0, NE 1, E 2, SE 3,
		// S 4, SO 5, O 6, NO 7 (X = est, Z = sud) ; huit phases distinctes.
		{
			int phased = 0, wrongPhase = 0;
			bool seen[8] = {};
			for (const ScatterDef& s : w->scatter)
			{
				// Nom stocké : « meshes/props/<id>.gltf » ; la phase suit « _Phase_ ».
				const bool closed = s.mesh.find("Oracle_Door_Grand_Phase_") != std::string::npos;
				const bool open = s.mesh.find("Oracle_Gate_Grand_Open_Phase_") != std::string::npos;
				if (!closed && !open) continue;
				++phased;
				const size_t at = s.mesh.find("_Phase_") + 7;
				const int phase = at < s.mesh.size() ? s.mesh[at] - '0' : -1;
				const double a = std::atan2(s.position.z - o.z, s.position.x - o.x);
				const int k = (static_cast<int>(std::lround(a / (3.141592653589793 / 4.0))) % 8 + 8) % 8;
				if (phase < 0 || phase > 7 || phase != (k + 2) % 8 || open != (k == 3)) ++wrongPhase;
				else seen[phase] = true;
			}
			int distinct = 0;
			for (bool b : seen) distinct += b ? 1 : 0;
			Check(phased == 8 && wrongPhase == 0 && distinct == 8,
				"oracle 12/12/2026 : cycle lunaire des 8 portes (N nouvelle lune, S pleine lune, croissance par l'est, SO ouverte)");
		}
		// Playtest ORA-01/02 (12/12/2026) : plus aucune bannière murale (Banner_1/2) posée en plein
		// air dans le camp ; bannières sur mât plantées au sol ; une bannière de service (pictogramme
		// peint) par service du camp, une par écurie (choix du propriétaire : une par enclos).
		{
			int wall = 0, standing = 0, airborne = 0;
			std::map<std::string, int> svc;
			for (const ScatterDef& s : w->scatter)
			{
				if (dist(s.position) > 700.0) continue;
				const size_t slash = s.mesh.find_last_of('/');
				const std::string file = slash == std::string::npos ? s.mesh : s.mesh.substr(slash + 1);
				if (file == "Banner_1.gltf" || file == "Banner_2.gltf") ++wall;
				const bool isStanding = file.rfind("Banner_Standing_", 0) == 0;
				const bool isService = file.rfind("Banner_Service_", 0) == 0;
				if (!isStanding && !isService) continue;
				++standing;
				airborne += std::fabs(s.yOffset) > 0.05 ? 1 : 0;
				if (isService) ++svc[file.substr(15, file.size() - 15 - 5)];
			}
			std::fprintf(stderr, "  oracle ORA-01/02 : bannieres murales %d, sur mat %d (en l'air %d), auberge %d, potions %d, armes %d, armures %d, temple %d, ecuries %d\n",
				wall, standing, airborne, svc["auberge"], svc["potions"], svc["armes"], svc["armures"], svc["temple"], svc["ecurie"]);
			Check(wall == 0, "oracle ORA-01 : aucune banniere murale en plein air dans le camp");
			Check(standing >= 20 && airborne == 0, "oracle ORA-01 : bannieres sur mat plantees au sol");
			Check(svc["auberge"] == 1 && svc["potions"] == 1 && svc["armes"] == 1 && svc["armures"] == 1 && svc["temple"] == 1,
				"oracle ORA-02 : une banniere a pictogramme par service du camp");
			Check(svc["ecurie"] == 5, "oracle ORA-02 : une banniere par enclos d'ecurie (5)");
			Check(svc.size() == 6, "oracle ORA-02 : aucune banniere d'un service absent du camp");
		}
		// 12/12/2026 (conditions lunaires) — une lumière de lune par porte, allumée par le client
		// pendant la seule phase de cette porte (lunar_phase = phase du médaillon), devant la
		// porte et à hauteur de la rosace.
		{
			int moonLights = 0, wrongLight = 0;
			bool seenLight[8] = {};
			for (const PointLightDef& l : w->pointLights)
			{
				if (l.lunarPhase < 0) continue;
				++moonLights;
				const double a = std::atan2(l.position.z - o.z, l.position.x - o.x);
				const int k = (static_cast<int>(std::lround(a / (3.141592653589793 / 4.0))) % 8 + 8) % 8;
				const bool ok = l.lunarPhase <= 7 && l.lunarPhase == (k + 2) % 8 && l.id.find("_lune_") != std::string::npos
					&& !l.autoNight && l.y > w->HeightAt(l.position) + 4.0;
				if (ok) seenLight[l.lunarPhase] = true; else ++wrongLight;
			}
			int lit = 0;
			for (bool b2 : seenLight) lit += b2 ? 1 : 0;
			Check(moonLights == 8 && wrongLight == 0 && lit == 8,
				"oracle 12/12/2026 : une lumiere de lune par porte, allumee a la seule phase de la porte");
		}
		Check(stairsNoCollision == 0, "oracle 06/12/2026 : marches des escaliers solides (on ne s'y enfonce plus)");
		Check(stones >= 18 && stones <= 22 && giantStones == stones && blueStones >= 9,
			"oracle v1.0.146 : une vingtaine de menhirs geants (40 m) meles aux tentes");
		// Playtest ORA-59 (25/12/2026) : plus de tente assemblée de pans de toit, ils flottaient.
		Check(canvas == 0 && canvasAirborne == 0, "ORA-59 : aucune tente assemblee de pans de toit (toiles flottantes)");
		Check(stallsSw >= 8, "oracle v1.0.136 : echoppes des faux devins le long du chemin du sud-ouest");
		// Rocher : sommet ≥ 50 m au-dessus de la plaine, paroi raide, plaine plate.
		const double plain = w->HeightAt(o + Vec2{ 0.0, 400.0 });
		double steep = 0.0;
		for (int k = 0; k < 8; ++k)
		{
			const double a = (k + 0.5) * 3.141592653589793 / 4.0;
			steep = std::max(steep, w->SlopeDegAt(o + Vec2{ std::cos(a), std::sin(a) } * 150.0));
		}
		// v1.0.141 : le centre est la salle de l'Oracle (creusée) ; le rocher est mesuré à 110 m
		// du centre, à l'ouest-nord-ouest (hors des salles).
		const Vec2 onRock = o + Vec2{ std::cos(4.5 * 3.141592653589793 / 4.0), std::sin(4.5 * 3.141592653589793 / 4.0) } * 110.0;
		Check(w->HeightAt(onRock) - plain >= 50.0 && steep > 45.0 && std::fabs(plain - c->plateauY) < 0.5,
			"oracle v1.0.136 : rocher dominant la plaine, parois infranchissables");
		int roadOnRock = 0;
		for (const Road& r : w->roads) for (const Vec2& p : r.points) roadOnRock += dist(p) < 205.0 ? 1 : 0;
		Check(roadOnRock == 0, "oracle v1.0.136 : aucune route sur le rocher (arret au chemin de ronde)");
		// Carte du monde (map_features) : les routes globales s'arrêtent aussi au chemin de ronde.
		{
			namespace mf = engine::world::mapfeatures;
			const std::vector<World*> cells{ w.get() };
			const mf::MapFeatures f = BuildMapFeatures(g, cells);
			int mapOnRock = 0;
			for (const mf::MapRoad& r : f.roads)
				if (r.kind != mf::MapRoadKind::Street)
					for (size_t k = 0; k + 1 < r.xz.size(); k += 2)
						mapOnRock += dist(Vec2{ r.xz[k], r.xz[k + 1] }) < 205.0 ? 1 : 0;
			Check(mapOnRock == 0, "oracle v1.0.136 : carte sans route sur le rocher");
		}
		// Services : auberge, étals (3 services + 8 échoppes), cimetière unique, PNJ associés.
		int inn = 0, merchants = 0, villagers = 0, fauna = 0, graveyards = 0;
		for (const SpawnerDef& s : w->spawners)
		{
			if (s.id == "amb_" + c->id + "_aubergiste") ++inn;
			if (s.id.find("amb_" + c->id + "_marchand_") == 0) ++merchants;
			if (s.id.find("amb_" + c->id + "_villageois_") == 0) ++villagers;
			// v1.0.141 : le raid de la salle des Échos (170, 171) n'est pas de la faune du camp.
			if (s.routineKind.empty() && dist(s.position) < 700.0 && s.archetypeId != 170u && s.archetypeId != 171u) ++fauna;
		}
		for (const RespawnDef& r : w->respawns) graveyards += (r.type == "graveyard" && r.graveyardId == c->id) ? 1 : 0;
		Check(inn == 1 && merchants >= 11 && L->stallFronts.size() >= 11 && villagers >= 10 && !L->homeDoors.empty(),
			"oracle v1.0.136 : services gardes (auberge, etals et marchands, pelerins)");
		Check(graveyards == 1 && L->hasGraveyard && dist(L->graveyard) > 360.0, "oracle v1.0.136 : un seul cimetiere, hors des tentes");
		Check(fauna == 0, "oracle v1.0.136 : ni faune ni monstre dans le camp (lieu neutre)");

		// ---- v1.0.141 (demande du propriétaire du 25/11/2026) : salles, portes, raid, camp.
		//      v1.0.146 (décisions du 02/12/2026) : salle de 200 m, 12 m sous les portes, bassin
		//      central de 100 m, couloir et grand escalier depuis la porte SO ; la salle des Échos
		//      est une carte instanciée (TestInterieursV1146).
		const double doorY = plain + 22.0, floorY = plain + 10.0;
		const Vec2 nSO{ -0.7071067811865476, 0.7071067811865476 };
		Check(std::fabs(w->HeightAt(o + Vec2{ 70.0, -40.0 }) - floorY) < 0.6 && std::fabs(w->HeightAt(o + Vec2{ -60.0, -60.0 }) - floorY) < 0.6,
			"oracle v1.0.146 : salle de l'Oracle de 200 m, 12 m sous les portes");
		// Playtest 13/12/2026 (ORA-42) : plus de bassin sous le dais, dallage plat jusqu'au puits.
		Check(w->HeightAt(o) < floorY - 59.0 && std::fabs(w->HeightAt(o + Vec2{ 45.0, 0.0 }) - floorY) < 0.3,
			"oracle ORA-42 : puits central profond, dallage plat sous le bord du dais");
		// Couloir au niveau des portes, puis grand escalier qui descend jusqu'au dallage.
		const double hCorr = w->HeightAt(o + nSO * 104.0) - doorY;
		const double hStairTop = w->HeightAt(o + nSO * 98.0) - floorY, hStairMid = w->HeightAt(o + nSO * 88.0) - floorY;
		std::fprintf(stderr, "  oracle v1.0.146 : couloir %+.1f m, escalier haut %.1f m, milieu %.1f m\n", hCorr, hStairTop, hStairMid);
		Check(std::fabs(hCorr) < 0.6 && hStairTop > 10.0 && hStairMid > 4.0 && hStairMid < 8.0,
			"oracle v1.0.146 : couloir de cristal puis grand escalier de descente (porte SO)");
		// Salle fermée par le rocher (accès par le couloir seulement) ; plus de cratère à l'est.
		double ring = 1e9;
		for (int k = 0; k < 16; ++k)
		{
			const double a = (k + 0.5) * 3.141592653589793 / 8.0;
			const Vec2 d{ std::cos(a), std::sin(a) };
			if (d.x * nSO.x + d.z * nSO.z > 0.9) continue; // axe du couloir
			ring = std::min(ring, w->HeightAt(o + d * 106.0) - floorY);
		}
		const double east = w->HeightAt(o + Vec2{ 115.0, 0.0 }) - doorY;
		std::fprintf(stderr, "  oracle v1.0.146 : pourtour de la salle %.1f m, roche a l'est %.1f m\n", ring, east);
		Check(ring > 25.0 && east > 20.0, "oracle v1.0.146 : salle fermee par le rocher, plus de salle des Echos dans le rocher");
		int walls = 0, vaults = 0, dais = 0, pillar = 0, colored4 = 0, colored5 = 0, pennants = 0, troughs = 0, slabs = 0;
		int roundGreen = 0, roundBlue = 0, bigTentsSeen = 0, bigTentsOk = 0, campFires = 0;
		int daisColumns = 0, torches = 0;
		for (const ScatterDef& s : w->scatter)
		{
			const double d = dist(s.position);
			// Parois de la salle seules (rayon ≈ 96 m) : les parois du fond des entailles et du couloir
			// (06/12/2026) sont comptées à part.
			walls += (s.mesh.find("Oracle_Hall_Wall") != std::string::npos && d < 100.0) ? 1 : 0;
			vaults += s.mesh.find("Oracle_Vault") != std::string::npos ? 1 : 0;
			// 13/12/2026 (playtest ORA-17) : dais de 24 secteurs (pièces marchables, dessus 0,25 m
			// au-dessus du dallage) et petite fumée du trou, solide (bord du trou gardé).
			if (s.mesh.find("Oracle_Hall_Dais_Sector") != std::string::npos && d < 1.0)
			{
				const bool piece = (s.flags & 3u) == 3u; // kSolid | kPiece
				const double top = w->HeightAt(s.position) + s.yOffset;
				dais += (piece && std::fabs(top - (floorY + 0.25)) < 0.05) ? 1 : 0;
			}
			// Playtest 13/12/2026 (ORA-18, ORA-32) : la fumée part du fond du puits (60 m sous le
			// dallage) et n'est plus solide : une chute dans le puits est mortelle.
			if (s.mesh.find("Oracle_Hole_Smoke") != std::string::npos && d < 1.0)
			{
				const double base = w->HeightAt(s.position) + s.yOffset;
				pillar += ((s.flags & 1u) == 0u && std::fabs(base - (floorY - 60.0)) < 0.05) ? 1 : 0;
			}
			// ORA-34 : couronne de 12 colonnes autour du dais (60 m) et torches murales.
			daisColumns += (s.mesh.find("Oracle_Hall_Column") != std::string::npos && std::fabs(d - 60.0) < 1.0) ? 1 : 0;
			torches += (s.mesh.find("Wall_Torch_Bracket_1") != std::string::npos && d < 100.0) ? 1 : 0;
			colored4 += s.mesh.find("Tent_Pilgrim_4") != std::string::npos ? 1 : 0;
			// Playtest ORA-50 / ORA-52 (20/12/2026 soir) : pavillons ronds vert et bleu ; tentes
			// agrandies (×1,5 et ×1,8) ; petites places des ruelles (un feu de camp chacune).
			roundGreen += s.mesh.find("Tent_Round_Green_1") != std::string::npos ? 1 : 0;
			roundBlue += s.mesh.find("Tent_Round_Blue_1") != std::string::npos ? 1 : 0;
			if (s.mesh.find("Tent_Pilgrim_1") != std::string::npos && d > 220.0 && d < 432.0) { ++bigTentsSeen; bigTentsOk += s.scale >= 1.45 ? 1 : 0; }
			if (s.mesh.find("Tent_Striped_1") != std::string::npos && d > 220.0 && d < 432.0) { ++bigTentsSeen; bigTentsOk += s.scale >= 1.74 ? 1 : 0; }
			campFires += (s.mesh.find("Bonfire_Stack_1") != std::string::npos && d > 220.0 && d < 440.0) ? 1 : 0;
			colored5 += s.mesh.find("Tent_Pilgrim_5") != std::string::npos ? 1 : 0;
			pennants += s.mesh.find("Pennant_Pole_1") != std::string::npos ? 1 : 0;
			troughs += s.mesh.find("Trough_Stone_1") != std::string::npos ? 1 : 0;
			slabs += s.mesh.find("Oracle_Crystal_Slab_") != std::string::npos ? 1 : 0;
		}
		std::fprintf(stderr, "  oracle v1.0.141 : parois %d, voutes %d, tentes rouges %d, bleues %d, fanions %d, abreuvoirs %d, dalles %d\n",
			walls, vaults, colored4, colored5, pennants, troughs, slabs);
		// v1.0.146 : 32 panneaux moins l'ouverture du grand escalier, une voûte.
		// 31 parois de la salle + 2 joues de l'escalier intérieur (ORA-61, 25/12/2026).
		Check(walls == 33 && vaults == 1 && dais == 24 && pillar == 1,
			"oracle ORA-17 : salle habillee (parois, voute, dais de 24 secteurs marchables, fumee du fond du puits)");
		Check(daisColumns == 12 && torches == 28,
			"oracle ORA-34 : 12 colonnes autour du dais, torches sur 16 colonnes de paroi et les 12 colonnes du dais");
		// Playtest ORA-42 / ORA-32 : dallage PLAT au pied du dais (plus de bassin), puits profond au centre.
		{
			double maxDev = 0.0;
			// De 25 m (creux du puits : 18 m + une maille de heightmap ≈ 4,9 m d'interpolation,
			// sous le dais marchable) à 70 m (le grand escalier de la porte SO commence à 76 m).
			for (double r = 25.0; r <= 70.0; r += 2.5)
				for (int k = 0; k < 24; ++k)
				{
					const double a = k * 3.14159265358979323846 / 12.0;
					const Vec2 q{ o.x + std::cos(a) * r, o.z + std::sin(a) * r };
					maxDev = std::max(maxDev, std::fabs(w->HeightAt(q) - floorY));
				}
			std::fprintf(stderr, "  oracle ORA-42 : ecart max du dallage %.2f m, fond du puits %.1f m sous le dallage\n",
				maxDev, floorY - w->HeightAt(o));
			Check(maxDev < 0.3 && floorY - w->HeightAt(o) > 59.0,
				"oracle ORA-42 : dallage plat jusqu'au dais (ecart < 0,3 m), puits mortel (> 59 m)");
		}
		// Arrivée des téléportations (/tp oracle) : sur le dallage, hors du dais et du grand escalier.
		{
			const Vec2 arr = OracleHallArrival(o);
			const double r = dist(arr);
			Check(r > 55.0 && r < 70.0 && std::fabs(w->HeightAt(arr) - floorY) < 0.6,
				"oracle ORA-17 : arrivee des teleportations sur le dallage de la salle, hors du dais");
		}
		// v1.0.145 : rien sur le rocher (BD-T2 p.44) : plus de dalles de cristal, couche de cristal gardée.
		Check(slabs == 0 && w->crystalLayer, "oracle v1.0.145 : rocher de cristal nu (couche de cristal du terrain, sans dalles)");
		// v1.0.145 : bloc arrondi (pas de couronne plate) : le dessus est plus haut au centre qu'à
		// mi-pente, sur un grand axe SE-NO plus long que l'axe SO-NE.
		{
			const double se = 3.141592653589793 / 4.0, so = 3.0 * 3.141592653589793 / 4.0;
			auto footAlong = [&](double ang) {
				double r = 60.0;
				while (r < 260.0 && w->HeightAt(o + Vec2{ std::cos(ang), std::sin(ang) } * r) - plain > 0.5) r += 1.0;
				return r;
			};
			// v1.0.146 : la salle de 200 m occupe le centre : dôme mesuré juste au-delà de sa paroi.
			const double hMid = w->HeightAt(o + Vec2{ std::cos(so + 3.14159), std::sin(so + 3.14159) } * 106.0) - plain;
			const double hSlope = w->HeightAt(o + Vec2{ std::cos(so + 3.14159), std::sin(so + 3.14159) } * 128.0) - plain;
			std::fprintf(stderr, "  oracle v1.0.145 : pied SE %.0f m, pied SO %.0f m, hauteur 106 m %.1f, 128 m %.1f\n",
				footAlong(se), footAlong(so + 0.15), hMid, hSlope);
			// (pied du SO mesuré à côté de l'escalier, dont la rampe prolonge le relief)
			Check(footAlong(se) > footAlong(so + 0.15) + 10.0 && hMid > hSlope + 8.0 && hMid > 60.0,
				"oracle v1.0.145 : bloc arrondi allonge (grand axe SE-NO, dome plus haut au centre)");
		}
		Check(colored4 >= 100 && colored5 >= 100 && pennants >= 20, "oracle v1.0.141 : tentes de couleur et mats a fanion");
		Check(roundGreen >= 50 && roundBlue >= 50, "ORA-50 : pavillons ronds vert uni et bleu uni dans le camp");
		Check(bigTentsSeen > 0 && bigTentsOk == bigTentsSeen, "ORA-52 : tentes de pelerins x1,5 et pavillons ronds x1,8");
		Check(campFires >= 20, "ORA-51 : petites places des ruelles (feu de camp)");
		int ponds = 0;
		for (const Lake& l : w->lakes) ponds += l.name.find(c->id + "_bassin_") == 0 ? 1 : 0;
		Check(ponds >= 3 && troughs >= 10, "oracle v1.0.141 : bassins des pelerins et abreuvoirs");
		// Passage conditionnel (shard) : porte E -> exemplaire de la salle des Échos (to_instance),
		// retour au palier. 09/12/2026 (décision du propriétaire) : la porte SO est OUVERTE et
		// franchie à pied — plus de passage ni de vortex pour elle.
		const PassageDef* eIn = nullptr;
		for (const PassageDef& p : w->passages)
			if (p.id == c->id + "_porte_e_entree") eIn = &p;
		Check(w->passages.size() == 1, "oracle 09/12/2026 : 1 passage (porte E vers l'exemplaire), aucun pour la porte SO");
		Check(eIn && eIn->requiredQuests.size() == 2 && eIn->minGroup == 0 && eIn->toInstance == "salle_echos"
			&& std::fabs(w->HeightAt(eIn->destination) - doorY) < 0.6,
			"oracle : porte E -> exemplaire de la salle des Echos (quetes seules, aucune taille de groupe, retour au palier)");
		// 09/12/2026 — un seul vortex (violet, entrée du raid) : dans le plan de la porte E, donc
		// plus près du rocher que le déclencheur, et couvert par lui (on y entre en marchant).
		{
			bool ok = eIn != nullptr && w->vortices.size() == 1;
			if (ok)
			{
				const VortexDef& v = w->vortices.front();
				const double gap = std::hypot(v.position.x - eIn->position.x, v.position.z - eIn->position.z);
				ok = v.kind == VortexDef::Kind::Raid && v.requiredQuests == eIn->requiredQuests
					&& dist(v.position) < dist(eIn->position) && gap > 1.0 && gap < eIn->radiusM;
			}
			Check(ok, "oracle 09/12/2026 : vortex violet du raid dans le plan de la porte E, couvert par le declencheur");
		}
		// 09/12/2026 — porte SO ouverte : le sol est de plain-pied (niveau des portes) du palier
		// au haut du couloir, sur l'axe de la porte ; aucun décor solide ne barre la baie.
		{
			const ScatterDef* gate = nullptr;
			for (const ScatterDef& s : w->scatter)
				if (s.mesh.find("Oracle_Gate_Grand_Open") != std::string::npos) gate = &s;
			bool level = gate != nullptr;
			if (gate != nullptr)
			{
				const double gd = dist(gate->position);
				const Vec2 n{ (gate->position.x - o.x) / gd, (gate->position.z - o.z) / gd };
				for (double a = -14.0; a <= 10.0 && level; a += 1.0)
					level = std::fabs(w->HeightAt(Vec2{ gate->position.x + n.x * a, gate->position.z + n.z * a }) - doorY) < 0.6;
			}
			Check(level, "oracle 09/12/2026 : porte SO ouverte, sol de plain-pied du palier au couloir");
		}
		// PNJ de quête, raid, ambiances.
		int npcs = 0, raid = 0;
		for (const InteractableDef& d : w->interactables)
			// v1.0.145 : le pied du bloc arrondi est plus proche au SO (≈ 136 m au lieu de 150) :
			// le veilleur, au pied de l'escalier, est à ≈ 189 m du centre (dehors : > 170 m).
			// Playtest ORA-49 (20/12/2026 soir) : la prêtresse n'est plus sur le dais (rayon 50 m)
			// mais au pied d'une colonne de la couronne (60 m), sur le dallage.
			npcs += (d.npcTargetId == "npc:oracle_veilleur" && dist({ d.x, d.z }) > 170.0 && d.groundOffsetM == 0.0)
				|| (d.npcTargetId == "npc:oracle_pretresse" && dist({ d.x, d.z }) > 52.0 && dist({ d.x, d.z }) < 59.0
					&& d.groundOffsetM == 0.0) ? 1 : 0;
		for (const SpawnerDef& s : w->spawners) raid += (s.archetypeId == 170u || s.archetypeId == 171u) ? 1 : 0;
		int dark = 0;
		for (const AmbianceZoneDef& z : w->ambianceZones) dark += (z.id.find(c->id + "_salle_") == 0 && z.darkness > 0.5) ? 1 : 0;
		Check(npcs == 2, "ORA-49 : veilleur dehors, pretresse au pied d'une colonne, hors du dais");
		// Playtest ORA-48 (20/12/2026 soir) : aucun PNJ d'ambiance du camp n'a de lieu de journée
		// dans le rocher (un marchand errait dans la salle de l'Oracle).
		bool agendaOutside = true;
		for (const SpawnerDef& s : w->spawners)
			if (s.id.rfind("amb_" + c->id + "_", 0) == 0)
				for (const auto& place : s.agendaPlaces)
					for (const Vec2& p : place.second) agendaOutside = agendaOutside && dist(p) > 150.0;
		Check(agendaOutside, "ORA-48 : aucun lieu de journee des PNJ du camp dans le rocher de l'Oracle");
		// Playtest ORA-53 (21/12/2026) : le shard relie deux lieux d'agenda en ligne droite ; aucun
		// de ces trajets ne doit passer à moins de 150 m du centre (le rocher et sa salle).
		bool chordsOutside = true;
		for (const SpawnerDef& s : w->spawners)
		{
			if (s.id.rfind("amb_" + c->id + "_", 0) != 0) continue;
			std::vector<Vec2> all;
			for (const auto& place : s.agendaPlaces) all.insert(all.end(), place.second.begin(), place.second.end());
			for (size_t i = 0; i < all.size(); ++i)
				for (size_t j = i + 1; j < all.size(); ++j)
				{
					const Vec2 a = all[i] - c->center, b = all[j] - c->center, ab = b - a;
					const double len2 = ab.x * ab.x + ab.z * ab.z;
					const double t = len2 > 1e-9 ? std::clamp(-(a.x * ab.x + a.z * ab.z) / len2, 0.0, 1.0) : 0.0;
					const double cx = a.x + ab.x * t, cz = a.z + ab.z * t;
					chordsOutside = chordsOutside && std::sqrt(cx * cx + cz * cz) > 150.0;
				}
		}
		// Playtest ORA-62 / ORA-64 / ORA-65 (25/12/2026) : pèlerins postés autour des feux ; tentes
		// jusqu'au pied du rocher ; socles de porte présents.
		{
			int pilgrims = 0, podiums = 0, nearTents = 0;
			bool still = true;
			for (const SpawnerDef& s : w->spawners)
				if (s.id.rfind("amb_" + c->id + "_pelerin_", 0) == 0)
				{
					++pilgrims;
					still = still && s.agendaPlaces.empty() && dist(s.position) > 150.0;
				}
			for (const ScatterDef& sd : w->scatter)
			{
				podiums += sd.mesh.find("/Oracle_Door_Podium") != std::string::npos ? 1 : 0;
				nearTents += sd.mesh.find("/Tent_") != std::string::npos && dist(sd.position) < 210.0 ? 1 : 0;
			}
			std::printf("  camp : %d pelerins postes, %d socles, %d tentes a moins de 210 m\n", pilgrims, podiums, nearTents);
			Check(pilgrims >= 40 && pilgrims <= 120 && still, "ORA-62 : pelerins postes entre les tentes, hors du rocher");
			Check(podiums >= 2 && nearTents >= 100, "ORA-64 / ORA-65 : socles aux portes, tentes serrees contre le rocher");
		}
		Check(chordsOutside, "ORA-53 : aucun trajet d'agenda des PNJ du camp ne traverse le rocher");
		Check(raid == 0, "oracle v1.0.146 : plus de raid dans le rocher (salle des Echos instanciee)");
		Check(dark == 1, "oracle v1.0.146 : salle sombre (zone d'ambiance)");

		// --- Lot 3 (08/12/2026) — champ des épreuves (OracleTrials.cpp) : terrain de quêtes sur
		//     la plaine, au-delà des tentes. Chaque cible des quêtes `epreuve_*` existe.
		{
			const bool warned = std::any_of(w->report.warnings.begin(), w->report.warnings.end(),
				[](const std::string& t) { return t.find("champ des epreuves") != std::string::npos; });
			Check(!warned, "champ des epreuves : un secteur libre a ete trouve");
			int spots = 0, objects = 0;
			bool placed = true, apart = true;
			std::set<std::string> ids;
			for (size_t i = 0; i < w->questSpots.size(); ++i)
			{
				const QuestSpotGenDef& q = w->questSpots[i];
				if (q.id.rfind("epreuve_", 0) != 0) continue;
				(q.object ? objects : spots) += 1;
				// Le camp est un lieu neutre : la fosse et l'autel, où l'on se bat, sont au-delà de 700 m.
				const bool fight = q.id == "epreuve_fosse" || q.id == "epreuve_autel";
				// Lot 3 bis : l'enclos gardé (infiltration) est plus loin encore sur le pré.
				const bool far = q.id == "epreuve_enclos";
				// Lot 4 : la lice du reliquaire (aire de l'opération) et ses deux cairns de livraison,
				// à droite de l'axe, hors du lieu neutre.
				const bool lice = q.id == "epreuve_reliquaire" || q.id.rfind("epreuve_cairn_aube", 0) == 0
					|| q.id.rfind("epreuve_cairn_crepuscule", 0) == 0;
				placed = placed && ids.insert((q.object ? "object:" : "spot:") + q.id).second
					&& std::fabs(w->HeightAt(q.position) - q.y) < 0.3 && !w->IsWater(q.position)
					&& (lice ? dist(q.position) > 715.0 && dist(q.position) < 1200.0
						: far ? dist(q.position) > 800.0 && dist(q.position) < 960.0
						: fight ? dist(q.position) > 715.0 && dist(q.position) < 800.0
						: dist(q.position) > 440.0 && dist(q.position) < 580.0);
				// Deux points ne se recouvrent pas (un joueur n'est jamais dans deux à la fois).
				for (size_t j = i + 1; j < w->questSpots.size(); ++j)
				{
					const QuestSpotGenDef& r = w->questSpots[j];
					if (q.object || r.object) continue;
					// L'aire de l'opération (210 m) englobe ses cairns : ce n'est pas un point où l'on agit.
					if (q.id == "epreuve_reliquaire" || r.id == "epreuve_reliquaire") continue;
					apart = apart && std::hypot(q.position.x - r.position.x, q.position.z - r.position.z) > q.radiusM + r.radiusM + 4.0;
				}
			}
			Check(spots == 10 && objects == 4 && placed, "champ des epreuves : 10 points et 4 objets de quete, hors des tentes ; fosse, autel, enclos et lice hors du lieu neutre");
			Check(apart, "champ des epreuves : les points de quete ne se recouvrent pas");
			const MechanismGenDef* lever = nullptr; const MechanismGenDef* chest = nullptr;
			for (const MechanismGenDef& m : w->mechanisms)
			{
				if (m.id == "epreuve_levier") lever = &m;
				if (m.id == "epreuve_coffre") chest = &m;
			}
			Check(lever && chest && lever->kind == "lever" && lever->opens == std::vector<std::string>{ "epreuve_coffre" }
				&& chest->kind == "chest" && chest->lootSource == 9010u && lever->resetSeconds == 60u && chest->resetSeconds == 60u,
				"champ des epreuves : le levier ouvre le coffre de la reserve, et les deux se referment seuls");
			if (lever) ids.insert("mechanism:" + lever->id);
			int master = 0, objectProps = 0;
			for (const InteractableDef& d : w->interactables)
			{
				master += (d.npcTargetId == "npc:oracle_maitre_epreuves" && d.npc && d.dialogueId == "oracle_maitre_epreuves"
					&& dist({ d.x, d.z }) > 440.0) ? 1 : 0;
				if (!d.npcTargetId.empty()) ids.insert(d.npcTargetId);
				objectProps += (!d.questObject.empty() && !d.npc && !d.message.empty() && !d.mesh.empty()
					&& std::filesystem::exists(std::filesystem::path(LCDLLN_CONTENT_DIR) / d.mesh)) ? 1 : 0;
			}
			Check(master == 1 && std::filesystem::exists(std::filesystem::path(LCDLLN_CONTENT_DIR) / "dialogues" / "oracle_maitre_epreuves.json"),
				"champ des epreuves : Maitre des epreuves pose, avec son dialogue");
			Check(objectProps == 4, "champ des epreuves : chaque objet de quete a son mesh et son texte");
			const QuestSpotGenDef* pit = nullptr;
			for (const QuestSpotGenDef& q : w->questSpots) if (!q.object && q.id == "epreuve_fosse") pit = &q;
			int scorpions = 0;
			for (const SpawnerDef& sp : w->spawners)
				if (pit && sp.id == "epreuve_scorpions" && std::hypot(sp.position.x - pit->position.x, sp.position.z - pit->position.z) < pit->radiusM)
					scorpions += sp.count;
			Check(scorpions == 4, "champ des epreuves : quatre scorpions dans la fosse");

			// Lot 3 bis (09/12/2026) — escorte : un trajet de 4 points au sec, hors du lieu neutre
			// (on s'y bat), une embuscade à mi-chemin ; ni l'avertissement « dans l'eau ».
			{
				const bool wet = std::any_of(w->report.warnings.begin(), w->report.warnings.end(),
					[](const std::string& t) { return t.find("epreuve_escorte") != std::string::npos || t.find("epreuve_ombre") != std::string::npos; });
				Check(!wet, "lot 3 bis : trajet de l'escorte et enclos garde au sec");
				const QuestEscortGenDef* escort = nullptr;
				for (const QuestEscortGenDef& e : w->questEscorts)
					if (e.id == "epreuve_pelerin") escort = &e;
				bool ok = escort != nullptr && escort->archetypeId == 178u && escort->wagonArchetypeId == 183u
					&& escort->points.size() == 4 && escort->ambushes.size() == 1 && escort->ambushes[0].atPoint == 2u
					&& escort->ambushes[0].archetypeId == 162u && escort->ambushes[0].count == 3u;
				double length = 0.0;
				if (ok)
				{
					ids.insert("escort:" + escort->id);
					for (size_t k = 0; k < escort->points.size(); ++k)
					{
						const QuestRoutePointGen& pt = escort->points[k];
						ok = ok && dist(pt.position) > 715.0 && !w->IsWater(pt.position) && std::fabs(w->HeightAt(pt.position) - pt.y) < 0.3;
						if (k > 0)
							length += std::hypot(pt.position.x - escort->points[k - 1].position.x, pt.position.z - escort->points[k - 1].position.z);
					}
				}
				Check(ok && length > 150.0 && length < 260.0,
					"lot 3 bis : escorte du pelerin (4 points hors du lieu neutre, 150 a 260 m, embuscade au point 2)");
			}
			// Lot 3 bis — infiltration : quatre gardes de la zone « epreuve_enclos » autour du
			// coffre (deux postés, deux en ronde), hors du lieu neutre ; aucun n'est posé sur le but.
			{
				const QuestSpotGenDef* goal = nullptr;
				for (const QuestSpotGenDef& q : w->questSpots)
					if (q.id == "epreuve_enclos") goal = &q;
				int guards = 0, posted = 0, patrols = 0;
				bool ok = goal != nullptr;
				for (const QuestGuardGenDef& gd : w->questGuards)
				{
					if (gd.zone != "epreuve_enclos") continue;
					++guards;
					(gd.points.size() == 1 ? posted : patrols) += 1;
					ok = ok && gd.archetypeId == 179u && std::fabs(gd.visionDeg - 120.0) < 1e-9 && std::fabs(gd.rangeM - 14.0) < 1e-9;
					for (const QuestRoutePointGen& pt : gd.points)
						ok = ok && goal != nullptr && dist(pt.position) > 715.0 && !w->IsWater(pt.position)
							&& std::hypot(pt.position.x - goal->position.x, pt.position.z - goal->position.z) > 9.0
							&& std::hypot(pt.position.x - goal->position.x, pt.position.z - goal->position.z) < 40.0;
				}
				Check(ok && guards == 4 && posted == 2 && patrols == 2,
					"lot 3 bis : enclos garde (4 gardes de la zone epreuve_enclos, 2 postes et 2 rondes, autour du coffre)");
			}

			// Lot 4 (10/12/2026) — lice du reliquaire (opération multifactions) : l'aire et les deux
			// zones de livraison sont des points de quête au sec, hors du lieu neutre ; les cairns
			// sont à 170 m du reliquaire, dans l'aire ; un repère par mission mène au reliquaire.
			{
				const QuestSpotGenDef* lice = nullptr;
				const QuestSpotGenDef* dawn = nullptr;
				const QuestSpotGenDef* dusk = nullptr;
				for (const QuestSpotGenDef& q : w->questSpots)
				{
					if (q.id == "epreuve_reliquaire") lice = &q;
					if (q.id == "epreuve_cairn_aube") dawn = &q;
					if (q.id == "epreuve_cairn_crepuscule") dusk = &q;
				}
				bool ok = lice != nullptr && dawn != nullptr && dusk != nullptr;
				if (ok)
				{
					ok = !lice->object && std::fabs(lice->radiusM - 210.0) < 1e-9 && dist(lice->position) > 715.0 && !w->IsWater(lice->position)
						&& std::fabs(w->HeightAt(lice->position) - lice->y) < 0.3;
					for (const QuestSpotGenDef* goal : { dawn, dusk })
					{
						const double d = std::hypot(goal->position.x - lice->position.x, goal->position.z - lice->position.z);
						ok = ok && !goal->object && std::fabs(goal->radiusM - 6.0) < 1e-9 && std::fabs(d - 170.0) < 0.5 && d < lice->radiusM
							&& dist(goal->position) > 715.0 && !w->IsWater(goal->position);
					}
					ok = ok && std::hypot(dawn->position.x - dusk->position.x, dawn->position.z - dusk->position.z) > 300.0;
				}
				int pois = 0;
				for (const auto& extra : w->questPoiExtras)
				{
					ids.insert(extra.first);
					if (extra.first.rfind("operation:epreuve_reliquaire:", 0) == 0 && lice != nullptr
						&& std::hypot(extra.second.x - lice->position.x, extra.second.z - lice->position.z) < 0.01)
						++pois;
				}
				Check(ok && pois == 3, "lot 4 : lice du reliquaire (aire de 210 m, deux cairns de livraison a 170 m, trois reperes de mission)");
			}

			// Chaque cible citée par une quête `epreuve_*` existe dans la cellule.
			std::ifstream defs(std::filesystem::path(LCDLLN_CONTENT_DIR) / "quests" / "quest_definitions.json", std::ios::binary);
			std::stringstream text; text << defs.rdbuf();
			const std::string json = text.str();
			int targets = 0, missing = 0;
			size_t block = json.find("\"id\": \"epreuve_");
			while (block != std::string::npos)
			{
				const size_t next = json.find("\"id\": \"", block + 8);
				const std::string quest = json.substr(block, next == std::string::npos ? std::string::npos : next - block);
				size_t at = 0;
				while ((at = quest.find("\"target\": \"", at)) != std::string::npos)
				{
					at += 11;
					const std::string target = quest.substr(at, quest.find('"', at) - at);
					++targets;
					if (!ids.count(target)) { ++missing; std::fprintf(stderr, "  cible de quete absente du monde : %s\n", target.c_str()); }
				}
				block = json.find("\"id\": \"epreuve_", block + 8);
			}
			Check(targets >= 17 && missing == 0, "champ des epreuves : chaque cible des quetes epreuve_* existe dans la cellule");
		}
	}

	/// v1.0.134 — routes soudées, plus de doublon (LORE_BD §16.60). Sur le réseau macro des
	/// Royaumes (routes du lore et du générateur gardées), aucune paire de tronçons ne court en
	/// parallèle : rééchantillonnés tous les 20 m, deux tronçons distincts ne restent pas à
	/// moins de 250 m l'un de l'autre (écart 0 compris : chaussée recouverte) sur 500 m ou plus,
	/// hors des villes (rayon + 300 m) et des abords des extrémités des deux tronçons (250 m :
	/// jonction ou fourche, où deux routes se touchent par construction). Contrôles associés :
	/// les routes signalées (Orhendal - Ysselhaim 000136 / 000249, Altenberg 000022 / 000084 /
	/// 000122, Via Magna 000120 / 000072 / 000064) sont présentes, une partie par alias.
	void TestRoutesSansDoublonV1134()
	{
		using namespace tools::world_gen;
		GlobalWorld g;
		std::string err;
		const bool ok = LoadWorldMaster(LCDLLN_CONTENT_DIR, "royaumes", g.master, err);
		if (!ok) std::fprintf(stderr, "  %s\n", err.c_str());
		Check(ok, "routes sans doublon v1.0.134 : master royaumes charge");
		if (!ok) return;
		BuildMacroTerrain(g);
		BuildMacroRivers(g);
		BuildMacroRoads(g);
		const double kGap = 250.0, kRun = 500.0, kStep = 20.0, kEnd = 250.0, kCity = 300.0, kCell = 250.0;
		// Points rééchantillonnés de chaque tronçon et grille spatiale (cases de 250 m).
		const size_t nr = g.roads.size();
		std::vector<std::vector<Vec2>> s(nr);
		for (size_t i = 0; i < nr; ++i) s[i] = ResamplePolyline(g.roads[i].points, kStep);
		auto key = [](double x, double z) { return (static_cast<int64_t>(std::floor(z / 250.0)) << 32) ^ static_cast<uint32_t>(static_cast<int>(std::floor(x / 250.0))); };
		std::map<int64_t, std::vector<std::pair<size_t, size_t>>> grid;
		for (size_t i = 0; i < nr; ++i)
			for (size_t k = 0; k < s[i].size(); ++k) grid[key(s[i][k].x, s[i][k].z)].push_back({ i, k });
		// Vrai si p est dans une ville (rayon + 300 m) ou à moins de 250 m d'une extrémité du tronçon i.
		auto excluded = [&](Vec2 p, size_t i) {
			for (const Vec2& e : { g.roads[i].points.front(), g.roads[i].points.back() })
				if (std::hypot(p.x - e.x, p.z - e.z) < kEnd) return true;
			for (const CityDef& c : g.cities)
				if (std::hypot(p.x - c.center.x, p.z - c.center.z) < c.radiusM + kCity) return true;
			return false;
		};
		std::set<std::pair<size_t, size_t>> pairs;
		size_t shown = 0;
		for (size_t i = 0; i < nr; ++i)
		{
			std::vector<double> cur(nr, 0.0);
			std::vector<char> hit(nr, 0);
			for (size_t k = 0; k < s[i].size(); ++k)
			{
				const Vec2 p = s[i][k];
				std::fill(hit.begin(), hit.end(), 0);
				if (!excluded(p, i))
				{
					const int cx = static_cast<int>(std::floor(p.x / kCell)), cz = static_cast<int>(std::floor(p.z / kCell));
					for (int dz = -1; dz <= 1; ++dz)
						for (int dx = -1; dx <= 1; ++dx)
						{
							const auto it = grid.find((static_cast<int64_t>(cz + dz) << 32) ^ static_cast<uint32_t>(cx + dx));
							if (it == grid.end()) continue;
							for (const auto& [j, q] : it->second)
							{
								if (j == i || hit[j]) continue;
								const Vec2 o = s[j][q];
								if (std::hypot(o.x - p.x, o.z - p.z) > kGap) continue;
								bool nearEnd = false;
								for (const Vec2& e : { g.roads[j].points.front(), g.roads[j].points.back() })
									nearEnd = nearEnd || std::hypot(p.x - e.x, p.z - e.z) < kEnd;
								if (!nearEnd) hit[j] = 1;
							}
						}
				}
				for (size_t j = 0; j < nr; ++j)
				{
					cur[j] = hit[j] ? cur[j] + kStep : 0.0;
					if (cur[j] >= kRun && !pairs.count({ std::min(i, j), std::max(i, j) }))
					{
						pairs.insert({ std::min(i, j), std::max(i, j) });
						if (shown++ < 12)
							std::fprintf(stderr, "  doublon : %s (%s > %s) || %s (%s > %s) vers (%.0f, %.0f)\n",
								g.roads[i].loreId.c_str(), g.roads[i].fromId.c_str(), g.roads[i].toId.c_str(),
								g.roads[j].loreId.c_str(), g.roads[j].fromId.c_str(), g.roads[j].toId.c_str(), p.x, p.z);
					}
				}
			}
		}
		std::fprintf(stderr, "  paires de troncons paralleles (0-250 m sur >= 500 m) : %zu\n", pairs.size());
		Check(pairs.empty(), "routes sans doublon v1.0.134 : aucune paire de routes paralleles (0-250 m sur 500 m ou plus) hors villes et jonctions");
		// Les routes signalées sont présentes (tronçon propre ou emprunté) ; Orhendal - Ysselhaim
		// n'a plus qu'une chaussée (000249 emprunte 000136).
		std::set<std::string> present;
		for (const Road& r : g.roads)
		{
			if (!r.loreId.empty()) present.insert(r.loreId);
			present.insert(r.alsoLoreIds.begin(), r.alsoLoreIds.end());
		}
		size_t all = 0;
		for (const LoreRoadDef& d : g.master.loreRoads) all += present.count(d.id) ? 1 : 0;
		bool shared249 = false;
		for (const Road& r : g.roads)
			for (const std::string& a : r.alsoLoreIds) shared249 = shared249 || (a == "000249" && r.loreId == "000136");
		Check(all == g.master.loreRoads.size() && shared249,
			"routes sans doublon v1.0.134 : toutes les routes du lore presentes ; Orhendal - Ysselhaim (000249) emprunte 000136");
	}

	/// Boîte à outils (06/12/2026, tools/world_gen/lib/Toolbox.h) : catalogue cohérent (ids
	/// uniques, meshes présents, pièces de bâtiment au catalogue de collision, chaque outil
	/// documenté), volées d'escalier justes pour tout dénivelé de 1 à 30 m, outils composés
	/// (entrée de quête ou de raid, sortie d'exemplaire) et bloqueurs invisibles.
	void TestBoiteAOutils()
	{
		namespace tb = tools::world_gen::toolbox;
		using tools::world_gen::Vec2;
		using tools::world_gen::VortexDef;
		const std::filesystem::path content = LCDLLN_CONTENT_DIR;

		// --- Catalogue ---
		const std::string doc = ReadText(content / ".." / ".." / "docs" / "world" / "BOITE_A_OUTILS.md");
		const std::string pieces = ReadText(content / "collision" / "building_pieces.json");
		std::set<std::string> ids;
		bool unique = true, meshes = true, documented = true, piecesOk = true, usage = true;
		for (const tb::ToolDef& t : tb::Catalog())
		{
			if (!ids.insert(t.id).second) { unique = false; std::fprintf(stderr, "  id en double : %s\n", t.id); }
			if (!std::filesystem::exists(content / "meshes" / "props" / (std::string(t.mesh) + ".gltf")))
			{ meshes = false; std::fprintf(stderr, "  mesh absent : %s (%s)\n", t.mesh, t.id); }
			if (doc.find("`" + std::string(t.id) + "`") == std::string::npos)
			{ documented = false; std::fprintf(stderr, "  outil non documente : %s\n", t.id); }
			if (t.flags & tb::kPiece)
			{
				std::string key = t.mesh;
				std::transform(key.begin(), key.end(), key.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
				if (pieces.find("\"" + key + "\"") == std::string::npos)
				{ piecesOk = false; std::fprintf(stderr, "  piece sans collision au catalogue : %s\n", t.mesh); }
			}
			if (std::strlen(t.usage) < 10) usage = false;
		}
		Check(!ids.empty() && unique, "boite a outils : identifiants du catalogue uniques");
		Check(meshes, "boite a outils : chaque outil a son mesh dans meshes/props");
		Check(documented, "boite a outils : chaque outil figure dans docs/world/BOITE_A_OUTILS.md");
		Check(piecesOk, "boite a outils : chaque piece de batiment a sa collision (building_pieces.json)");
		Check(usage, "boite a outils : chaque outil a sa regle d'usage");
		Check(tb::FindTool("chaise") != nullptr && tb::FindTool("inconnu") == nullptr, "boite a outils : recherche par identifiant");

		// --- Volées d'escalier : tout dénivelé de 1 à 30 m ---
		bool planOk = true;
		for (double rise = 1.0; rise <= 30.0; rise += 0.25)
		{
			tb::StairSpec sp;
			sp.footY = 12.0; sp.topY = 12.0 + rise; sp.widthM = 4.0; sp.ascent = { 3.0, 4.0 };
			const tb::StairFlight f = tb::PlanStairFlight(sp);
			const bool ok = f.ok && f.modules >= 1 && f.columns >= 1
				&& std::fabs(f.modules * 5 * f.riserM - rise) < 1e-9
				&& f.riserM > 0.12 && f.riserM < 0.26
				&& (rise < 3.0 || (f.scale > 0.83 && f.scale < 1.17))
				&& std::fabs(std::hypot(f.top.x, f.top.z) - f.runM) < 1e-9;
			if (!ok) { planOk = false; std::fprintf(stderr, "  volee fausse pour %.2f m (contremarche %.3f, echelle %.3f)\n", rise, f.riserM, f.scale); }
		}
		Check(planOk, "boite a outils : volees de 1 a 30 m, contremarche de 12 a 26 cm, arrivee exacte");
		{
			tb::StairSpec flat; flat.footY = 5.0; flat.topY = 5.2;
			tb::StairSpec down; down.footY = 5.0; down.topY = 3.0;
			Check(!tb::PlanStairFlight(flat).ok && !tb::PlanStairFlight(down).ok, "boite a outils : pas de volee pour un denivele trop faible ou negatif");
		}
		{
			tools::world_gen::World w;
			w.contentRoot = content.string();
			tb::StairSpec sp;
			sp.foot = { 100.0, 200.0 }; sp.footY = 0.0; sp.topY = 7.3; sp.ascent = { 1.0, 0.0 };
			sp.widthM = 5.4; sp.sideBlockers = true; sp.id = "essai";
			const tb::StairFlight f = tb::PlaceStairFlight(w, sp);
			Check(f.ok && w.scatter.size() == static_cast<size_t>(f.modules * f.columns) && f.columns == 3,
				"boite a outils : volee posee, modules x colonnes");
			bool flags = true;
			double topTread = -1.0e9;
			for (const tools::world_gen::ScatterDef& s : w.scatter)
			{
				if (s.flags != (tb::kSolid | tb::kPiece) || s.mesh != "meshes/props/Stairs_Exterior_Straight.gltf") flags = false;
				// Sol plat à 0 : yOffset = altitude du bas du module ; un module monte de 5 contremarches.
				topTread = std::max(topTread, s.yOffset + 5.0 * f.riserM);
			}
			Check(flags, "boite a outils : modules solides, pieces de batiment");
			Check(std::fabs(topTread - sp.topY) < 2e-3, "boite a outils : derniere marche a l'altitude du palier");
			Check(w.blockers.size() == static_cast<size_t>(2 * f.modules), "boite a outils : un garde-corps par module et par cote");
			bool rails = !w.blockers.empty();
			for (const tools::world_gen::BlockerDef& b : w.blockers)
				if (std::fabs(std::hypot(b.along.x, b.along.z) - 1.0) > 1e-9 || std::fabs(std::fabs(b.center.z - 200.0) - (f.widthM * 0.5 + 0.1)) > 1e-9
					|| b.heightM <= 1.1 || b.center.x < 100.0 || b.center.x > f.top.x)
					rails = false;
			Check(rails, "boite a outils : garde-corps le long de la volee, de chaque cote");
		}

		// --- Outils composés et bloqueurs ---
		{
			tools::world_gen::World w;
			w.contentRoot = content.string();
			tb::EntranceSpec e;
			e.id = "essai_entree"; e.name = "Essai"; e.door = { 10.0, 20.0 }; e.doorY = 3.0; e.outward = { 0.0, 1.0 };
			e.requiredQuests = { "q1", "q2" }; e.deniedMessage = "non"; e.toInstance = "salle_echos";
			e.arrival = { 10.0, 24.0 }; e.arrivalY = 3.0;
			tb::PlaceRaidEntrance(w, e);
			e.id = "essai_quete"; e.toInstance.clear(); e.requiredQuests = { "q1" };
			tb::PlaceQuestEntrance(w, e);
			tb::PlaceInstanceExit(w, "essai_sortie", "Sortie", { 50.0, 60.0 }, 1.0, { 1.0, 0.0 }, VortexDef::Kind::Raid);
			tb::PlaceInstanceArrival(w, "salle_echos", { 55.0, 60.0 }, 1.0, { 1.0, 0.0 });
			bool ok = w.passages.size() == 3 && w.vortices.size() == 3 && w.instanceEntries.size() == 1;
			if (ok)
			{
				ok = w.passages[0].toInstance == "salle_echos" && w.passages[0].requiredQuests == w.vortices[0].requiredQuests
					&& w.vortices[0].kind == VortexDef::Kind::Raid && w.vortices[1].kind == VortexDef::Kind::Quest
					&& w.passages[0].minGroup == 0 && w.passages[1].minGroup == 0
					&& w.passages[0].position.x == w.vortices[0].position.x && w.passages[0].radiusM == w.vortices[0].radiusM
					&& std::fabs(w.passages[0].destY - 3.05) < 1e-9
					&& w.passages[2].instanceExit && w.vortices[2].requiredQuests.empty() && w.vortices[2].kind == VortexDef::Kind::Raid;
			}
			Check(ok, "boite a outils : entree de quete, entree de raid et sortie d'exemplaire (passage + vortex accordes, jamais de taille de groupe)");

			tb::PlaceBlockerSegment(w, "essai_mur", { 0.0, 0.0 }, { 6.0, 8.0 }, 2.0, 3.0);
			tb::PlaceBlockerSegment(w, "essai_nul", { 1.0, 1.0 }, { 1.0, 1.0 }, 2.0, 3.0);
			const bool wall = w.blockers.size() == 1 && std::fabs(w.blockers[0].halfAlongM - 5.0) < 1e-9
				&& std::fabs(w.blockers[0].along.x - 0.6) < 1e-9 && std::fabs(w.blockers[0].along.z - 0.8) < 1e-9
				&& std::fabs(w.blockers[0].center.x - 3.0) < 1e-9 && std::fabs(w.blockers[0].halfThickM - 0.15) < 1e-9;
			Check(wall, "boite a outils : mur invisible entre deux points (segment nul ignore)");

			// Kits d'ambiance (10/12/2026) : plans purs, puis pose dans le repère d'une pièce.
			{
				bool plans = tb::GeoleCellKit(3.0, 4.0, tb::CellMood::Occupied).empty()
					&& tb::GeoleCellKit(4.0, 3.5, tb::CellMood::Chained).empty();
				const size_t expected[4] = { 3, 5, 4, 4 };
				for (int mood = 0; mood < 4; ++mood)
					for (double width : { 3.6, 4.0, 6.0 })
						for (double depth : { 3.6, 4.0, 5.5 })
						{
							const std::vector<tb::KitItem> cell = tb::GeoleCellKit(width, depth, static_cast<tb::CellMood>(mood));
							plans = plans && cell.size() == expected[mood];
							for (const tb::KitItem& it : cell)
								// Outil connu, dans la cellule, bande du fond (banc, anneaux) laissée libre.
								plans = plans && tb::FindTool(it.tool) != nullptr && it.u >= 1.3 && it.u <= depth - 0.5
									&& std::fabs(it.v) <= width * 0.5 - 0.25;
						}
				const std::vector<tb::KitItem> post = tb::QuestionPostKit();
				plans = plans && post.size() == 4;
				for (const tb::KitItem& it : post)
					plans = plans && tb::FindTool(it.tool) != nullptr && it.u >= 0.5 && it.u <= 3.5 && std::fabs(it.v) <= 3.0;
				Check(plans, "boite a outils : kit geole (cellule de 3,6 m au moins, fond libre, 4 occupations) et poste de question (7 x 4 m)");

				// Pose : repère tourné (salle vers +X, v positifs vers -Z), sur un plancher à 40 m.
				const size_t s0 = w.scatter.size();
				tb::KitFrame frame;
				frame.origin = { 200.0, 300.0 }; frame.into = { 2.0, 0.0 }; frame.right = { 0.0, -3.0 };
				frame.onFloor = true; frame.floorY = 40.0;
				const tb::KitItem two[] = { { "bat_flanc", 2.0, 1.0, 0.0, 1.0 }, { "outil_inconnu", 1.0, 0.0, 0.0, 1.0 },
					{ "seau_geole", 3.0, -1.5, 90.0, 0.5 } };
				const size_t placed = tb::PlaceKit(w, frame, two, "essai_kit");
				bool posed = placed == 2 && w.scatter.size() == s0 + 2;
				if (posed)
				{
					const auto& cot = w.scatter[s0];
					const auto& bucket = w.scatter[s0 + 1];
					posed = cot.mesh == "meshes/props/Prison_Cot_1.gltf" && bucket.mesh == "meshes/props/Bucket_Slop_1.gltf"
						&& std::fabs(cot.position.x - 202.0) < 1e-9 && std::fabs(cot.position.z - 299.0) < 1e-9
						&& std::fabs(bucket.position.x - 203.0) < 1e-9 && std::fabs(bucket.position.z - 301.5) < 1e-9
						&& std::fabs(cot.yOffset - (40.0 - w.HeightAt(cot.position))) < 1e-9
						&& std::fabs(cot.yawDeg - tb::YawFacing({ 1.0, 0.0 })) < 1e-9
						&& std::fabs(bucket.yawDeg - tb::YawFacing({ 0.0, -1.0 })) < 1e-9
						&& std::fabs(bucket.scale - 0.5) < 1e-9 && (cot.flags & tb::kPiece) != 0;
				}
				// Sur le terrain (onFloor faux) : même plan, aucun décalage vertical.
				frame.onFloor = false;
				const tb::KitItem one[] = { { "litiere_paille", 1.0, 0.0, 0.0, 0.7 } };
				posed = posed && tb::PlaceKit(w, frame, one) == 1 && std::fabs(w.scatter.back().yOffset) < 1e-12;
				Check(posed, "boite a outils : pose d'un kit (repere tourne, plancher ou terrain, outil inconnu ignore)");

				// Objets suspendus et muraux (10/12/2026).
				{
					const tb::MeshBoxYZ stal = tb::MeshLocalYZ(w, "Stalactite_1");
					const tb::MeshBoxYZ ring = tb::MeshLocalYZ(w, "Wall_Ring_1");
					const size_t h0 = w.scatter.size();
					const tools::world_gen::Vec2 hp{ 220.0, 320.0 };
					const size_t hung = tb::PlaceHanging(w, "stalactite", hp, 50.0, 30.0, 2.0);
					const tools::world_gen::Vec2 wallPoint{ 230.0, 330.0 };
					const size_t onWall = tb::PlaceOnWall(w, "anneau_mural", wallPoint, { 0.0, -4.0 }, 41.5);
					bool mounts = hung == h0 && onWall == h0 + 1
						&& tb::PlaceHanging(w, "outil_inconnu", hp, 50.0, 0.0) == std::numeric_limits<size_t>::max()
						&& tb::PlaceOnWall(w, "outil_inconnu", wallPoint, { 1.0, 0.0 }, 0.0) == std::numeric_limits<size_t>::max()
						&& w.scatter.size() == h0 + 2;
					if (mounts)
					{
						const auto& a = w.scatter[hung];
						const auto& b = w.scatter[onWall];
						const double stalH = (stal.maxY - stal.minY) * 2.0;
						const double halfDepth = (ring.maxZ - ring.minZ) * 0.5;
						mounts = stalH > 1.0 && halfDepth > 0.01
							// Suspendu : le bas est à (voûte - hauteur), le sommet touche la voûte.
							&& std::fabs(a.yOffset - (50.0 - stalH - w.HeightAt(hp))) < 1e-9 && std::fabs(a.scale - 2.0) < 1e-9
							// Mural : reculé d'une demi-profondeur vers la salle (ici vers -Z), face à la salle.
							&& std::fabs(b.position.x - 230.0) < 1e-9 && std::fabs(b.position.z - (330.0 - halfDepth)) < 1e-9
							&& std::fabs(b.yawDeg - tb::YawFacing({ 0.0, -1.0 })) < 1e-9
							&& std::fabs(b.yOffset - (41.5 - w.HeightAt(b.position))) < 1e-9;
					}
					Check(mounts, "boite a outils : objet suspendu (sommet a la voute) et objet mural (dos au mur)");
				}

				// Kits crypte, laboratoire, temple, grotte, caserne : plans purs.
				{
					auto known = [](const std::vector<tb::KitItem>& items) {
						for (const tb::KitItem& it : items)
							if (tb::FindTool(it.tool) == nullptr) return false;
						return !items.empty();
					};
					auto inside = [](const std::vector<tb::KitItem>& items, double halfWidth, double depth) {
						for (const tb::KitItem& it : items)
							if (it.u < 0.2 || it.u > depth || std::fabs(it.v) > halfWidth) return false;
						return true;
					};
					auto ceilingCount = [](const std::vector<tb::KitItem>& items) {
						size_t n = 0;
						for (const tb::KitItem& it : items) n += it.mount == tb::KitMount::Ceiling ? 1u : 0u;
						return n;
					};
					const std::vector<tb::KitItem> crypt = tb::CryptKit();
					bool kits = crypt.size() == 6 && known(crypt) && inside(crypt, 3.0, 3.5);
					const std::vector<tb::KitItem> lab = tb::LaboratoryKit(14.0, 12.0);
					kits = kits && tb::LaboratoryKit(11.0, 12.0).empty() && tb::LaboratoryKit(14.0, 9.0).empty()
						&& lab.size() == 9 && known(lab) && inside(lab, 7.0, 12.0);
					for (const tb::KitItem& it : lab) // centre de la pièce laissé libre (4 × 5 m)
						kits = kits && !(std::fabs(it.u - 6.0) < 2.0 && std::fabs(it.v) < 2.5);
					const std::vector<tb::KitItem> temple = tb::TempleKit(true);
					const std::vector<tb::KitItem> templeNoIdol = tb::TempleKit(false);
					kits = kits && temple.size() == 12 && templeNoIdol.size() == 11 && known(temple) && inside(temple, 4.5, 8.0)
						&& std::string(temple[0].tool) == "idole_pierre";
					for (const tb::KitItem& it : templeNoIdol) // la place de l'idole (1, 0) reste vide
						kits = kits && std::hypot(it.u - 1.0, it.v) > 1.5;
					for (int variant = -1; variant < 5; ++variant)
					{
						const std::vector<tb::KitItem> cave = tb::CaveKit(variant, 10.0);
						const std::vector<tb::KitItem> low = tb::CaveKit(variant, 0.0);
						kits = kits && known(cave) && inside(cave, 4.0, 4.0) && ceilingCount(cave) == 3 && ceilingCount(low) == 0
							&& cave.size() == low.size() + 3;
						for (const tb::KitItem& it : cave)
							kits = kits && (it.mount != tb::KitMount::Ceiling || std::fabs(it.heightM - 10.0) < 1e-12);
					}
					const std::vector<tb::KitItem> camp = tb::BarracksKit(false);
					const std::vector<tb::KitItem> dorm = tb::BarracksKit(true);
					kits = kits && camp.size() == 9 && dorm.size() == 13 && known(dorm) && inside(dorm, 5.0, 7.0);
					Check(kits, "boite a outils : kits crypte, laboratoire, temple, grotte et caserne (outils connus, emprises tenues)");

					// Pose d'un plan avec un objet mural et un objet suspendu, sur un plancher à 40 m.
					tb::KitFrame mixed;
					mixed.origin = { 400.0, 500.0 }; mixed.into = { 0.0, 1.0 }; mixed.right = { 1.0, 0.0 };
					mixed.onFloor = true; mixed.floorY = 40.0;
					const tb::KitItem mountsPlan[] = {
						{ "torchere_murale", 0.0, 2.0, 0.0, 1.0, tb::KitMount::Wall, 1.5 },
						{ "stalactite", 3.0, 0.0, 0.0, 1.0, tb::KitMount::Ceiling, 6.0 } };
					const size_t m0 = w.scatter.size();
					const size_t lights0 = w.pointLights.size();
					bool mixedOk = tb::PlaceKit(w, mixed, mountsPlan, "essai_montage") == 2 && w.scatter.size() == m0 + 2
						&& w.pointLights.size() == lights0 + 1; // la torchère porte sa lumière
					if (mixedOk)
					{
						const tb::MeshBoxYZ stal = tb::MeshLocalYZ(w, "Stalactite_1");
						const auto& torch = w.scatter[m0];
						const auto& hung = w.scatter[m0 + 1];
						mixedOk = std::fabs(torch.yOffset - (41.5 - w.HeightAt(torch.position))) < 1e-9
							&& std::fabs(torch.position.x - 402.0) < 1e-9 && torch.position.z > 500.0
							&& std::fabs(hung.yOffset - (46.0 - (stal.maxY - stal.minY) - w.HeightAt(hung.position))) < 1e-9;
					}
					Check(mixedOk, "boite a outils : kit avec objet mural (bas a la hauteur donnee) et suspendu (voute au-dessus du plancher)");
				}
			}

			// Objets à deux états (07/12/2026) : chaque outil pose le mécanisme du shard ET
			// l'interactible du client, de même identifiant.
			{
				const size_t m0 = w.mechanisms.size(), i0 = w.interactables.size();
				tb::MechanismSpec spec;
				spec.id = "essai_levier"; spec.name = "Levier d'essai"; spec.p = { 20.0, 20.0 }; spec.groundY = 1.0;
				spec.event = "essai:levier"; spec.notice = "clac";
				tb::PlaceLever(w, spec, { "essai_herse" });
				spec.id = "essai_herse"; spec.name = "Herse d'essai"; spec.p = { 24.0, 20.0 }; spec.event.clear();
				tb::PlaceGate(w, spec, 8.0);
				spec.id = "essai_herse_suite"; spec.p = { 30.0, 20.0 };
				tb::PlaceGate(w, spec, 4.0, { "essai_levier", "essai_levier_2" });
				spec.id = "essai_trappe"; spec.p = { 34.0, 20.0 };
				tb::PlaceTrapdoor(w, spec);
				spec.id = "essai_coffre"; spec.p = { 38.0, 20.0 };
				tb::PlaceLootChest(w, spec, 9001u);
				spec.id = "essai_zone"; spec.p = { 42.0, 20.0 }; spec.event = "enter:essai";
				tb::PlaceTriggerZone(w, spec, 6.0);
				bool mech = w.mechanisms.size() == m0 + 6 && w.interactables.size() == i0 + 5; // la zone n'a pas d'interactible
				if (mech)
				{
					const auto& lever = w.mechanisms[m0];
					const auto& gate = w.mechanisms[m0 + 1];
					const auto& riddle = w.mechanisms[m0 + 2];
					const auto& chest = w.mechanisms[m0 + 4];
					const auto& zone = w.mechanisms[m0 + 5];
					mech = lever.kind == "lever" && lever.opens.size() == 1 && lever.event == "essai:levier" && lever.notice == "clac"
						&& gate.kind == "gate" && gate.sequence.empty() && riddle.sequence.size() == 2
						&& w.mechanisms[m0 + 3].kind == "trapdoor" && chest.kind == "chest" && chest.lootSource == 9001u
						&& !chest.lootRoll // petit coffre par défaut : à chacun le sien
						&& zone.kind == "zone" && std::fabs(zone.radiusM - 6.0) < 1e-9 && zone.event == "enter:essai";
					const auto& leverI = w.interactables[i0];
					const auto& gateI = w.interactables[i0 + 1];
					const auto& riddleI = w.interactables[i0 + 2];
					const auto& trapI = w.interactables[i0 + 3];
					mech = mech && leverI.mechanism == "essai_levier" && leverI.mechanismUsable && !leverI.npc
						&& !leverI.mobileMesh.empty() && !leverI.mesh.empty() && leverI.travel > 0.0
						&& gateI.mechanism == "essai_herse" && gateI.mechanismUsable && gateI.mobileLift && gateI.mesh.empty()
						&& std::fabs(gateI.gateHalfWidthM - 4.0) < 1e-9 && std::fabs(gateI.scale - 2.0) < 1e-9
						&& !riddleI.mechanismUsable && std::fabs(riddleI.scale - 1.0) < 1e-9
						&& trapI.mechanismUsable && !trapI.baseSolid;
					for (size_t k = i0; k < i0 + 5; ++k)
						for (const std::string* path : { &w.interactables[k].mesh, &w.interactables[k].mobileMesh })
							if (!path->empty() && !std::filesystem::exists(content / *path))
							{ mech = false; std::fprintf(stderr, "  mesh d'objet a deux etats absent : %s\n", path->c_str()); }
					// Une herse commandée par un levier n'est plus proposée au joueur.
					tb::FinalizeMechanisms(w);
					mech = mech && !w.interactables[i0 + 1].mechanismUsable && w.interactables[i0].mechanismUsable
						&& w.interactables[i0 + 3].mechanismUsable;
				}
				Check(mech, "boite a outils : objets a deux etats (levier, herse, herse a suite, trappe, coffre, zone) : mecanisme du shard et interactible du client");
				{
					// Décision du propriétaire du 08/12/2026 : petit coffre (à chacun le sien) et
					// gros coffre (butin tiré : besoin / envie / passe), distingués par l'échelle.
					const size_t mBig = w.mechanisms.size(), iBig = w.interactables.size();
					tb::MechanismSpec bigSpec;
					bigSpec.id = "essai_gros_coffre"; bigSpec.name = "Gros coffre d'essai"; bigSpec.p = { 46.0, 20.0 };
					tb::PlaceLootChest(w, bigSpec, 9004u, tb::LootShare::Roll);
					const bool shares = w.mechanisms.size() == mBig + 1 && w.interactables.size() == iBig + 1
						&& w.mechanisms[mBig].lootRoll && w.mechanisms[mBig].lootSource == 9004u
						&& std::fabs(w.interactables[iBig].scale - 1.0) < 1e-9
						&& std::fabs(w.interactables[i0 + 4].scale - 0.7) < 1e-9
						&& tb::LootChestScale(tb::LootShare::Personal) < tb::LootChestScale(tb::LootShare::Roll);
					Check(shares, "boite a outils : petit coffre (echelle 0,7, butin personnel) et gros coffre (echelle 1, butin tire)");
				}
				tb::PassageSpec guarded;
				guarded.id = "essai_passage_garde"; guarded.from = { 34.0, 20.0 }; guarded.to = { 34.0, 40.0 };
				guarded.requiresMechanism = "essai_trappe";
				tb::PlacePassage(w, guarded);
				Check(w.passages.back().requiresMechanism == "essai_trappe",
					"boite a outils : un passage peut exiger un mecanisme ouvert");
			}

			// Quêtes (lot 3, 08/12/2026) : point (shard seul) et objet (shard + interactible du client).
			{
				const size_t q0 = w.questSpots.size(), i0 = w.interactables.size();
				tb::PlaceQuestSpot(w, "essai_point", "Point d'essai", { 60.0, 20.0 }, 1.5, 7.0);
				tb::PlaceQuestObject(w, "essai_objet", "Objet d'essai", "Vous examinez l'objet.", { 64.0, 20.0 }, 1.5, 90.0,
					"meshes/props/Bag.gltf", 2.0);
				tb::PlaceQuestObject(w, "essai_objet_nu", "", "Rien a voir.", { 68.0, 20.0 }, 1.5);
				bool quest = w.questSpots.size() == q0 + 3 && w.interactables.size() == i0 + 2;
				if (quest)
				{
					const auto& spot = w.questSpots[q0];
					const auto& object = w.questSpots[q0 + 1];
					const auto& bare = w.questSpots[q0 + 2];
					const auto& shown = w.interactables[i0];
					quest = !spot.object && spot.id == "essai_point" && spot.name == "Point d'essai" && std::fabs(spot.radiusM - 7.0) < 1e-9
						&& std::fabs(spot.y - 1.5) < 1e-9
						&& object.object && object.id == "essai_objet" && std::fabs(object.radiusM - 2.0) < 1e-9
						&& bare.object && bare.name == "essai_objet_nu" && std::fabs(bare.radiusM - 2.5) < 1e-9
						&& shown.questObject == "essai_objet" && !shown.npc && shown.label == "Objet d'essai"
						&& shown.message == "Vous examinez l'objet." && shown.mesh == "meshes/props/Bag.gltf"
						&& std::fabs(shown.radius - 2.0) < 1e-9 && std::fabs(shown.yawDeg - 90.0) < 1e-9
						&& w.interactables[i0 + 1].questObject == "essai_objet_nu" && w.interactables[i0 + 1].mesh.empty();
				}
				Check(quest, "boite a outils : point de quete (shard) et objet de quete (shard et interactible du client)");
			}

			// Escortes et infiltrations (lot 3 bis, 09/12/2026) : trajets et gardes (shard seul).
			{
				const size_t e0 = w.questEscorts.size(), g0 = w.questGuards.size(), w0 = w.report.warnings.size();
				tb::PlaceEscortRoute(w, "essai_escorte", "le marchand", 178u, { { 60.0, 40.0 }, { 80.0, 40.0 }, { 80.0, 60.0 } },
					{ tools::world_gen::QuestAmbushGen{ 1u, 162u, 2u }, tools::world_gen::QuestAmbushGen{ 0u, 162u, 2u },
					  tools::world_gen::QuestAmbushGen{ 7u, 162u, 2u } }, 2.0, 179u);
				tb::PlaceEscortRoute(w, "essai_trop_court", "x", 178u, { { 60.0, 40.0 } });   // refusée : 1 point
				tb::PlaceEscortRoute(w, "essai_sans_pnj", "x", 0u, { { 60.0, 40.0 }, { 61.0, 40.0 } }); // refusée : pas d'archétype
				tb::PlaceGuard(w, "essai_garde_poste", "essai_zone", 179u, { { 70.0, 50.0 } }, 90.0, 100.0, 12.0);
				tb::PlaceGuard(w, "essai_garde_ronde", "essai_zone", 179u, { { 70.0, 55.0 }, { 76.0, 55.0 } });
				tb::PlaceGuard(w, "essai_garde_sans_zone", "", 179u, { { 70.0, 50.0 } });      // refusé : pas de zone
				bool routes = w.questEscorts.size() == e0 + 1 && w.questGuards.size() == g0 + 2
					&& w.report.warnings.size() == w0 + 5; // 2 embuscades ignorées, 2 escortes et 1 garde refusés
				if (routes)
				{
					const tools::world_gen::QuestEscortGenDef& e = w.questEscorts[e0];
					const tools::world_gen::QuestGuardGenDef& posted = w.questGuards[g0];
					const tools::world_gen::QuestGuardGenDef& patrol = w.questGuards[g0 + 1];
					routes = e.id == "essai_escorte" && e.name == "le marchand" && e.archetypeId == 178u && e.wagonArchetypeId == 179u
						&& std::fabs(e.speedMps - 2.0) < 1e-9 && e.points.size() == 3
						&& std::fabs(e.points[2].y - w.HeightAt({ 80.0, 60.0 })) < 1e-9
						&& e.ambushes.size() == 1 && e.ambushes[0].atPoint == 1u && e.ambushes[0].count == 2u
						&& posted.zone == "essai_zone" && posted.points.size() == 1 && std::fabs(posted.yawDeg - 90.0) < 1e-9
						&& std::fabs(posted.visionDeg - 100.0) < 1e-9 && std::fabs(posted.rangeM - 12.0) < 1e-9
						&& patrol.points.size() == 2 && std::fabs(patrol.visionDeg - 120.0) < 1e-9 && std::fabs(patrol.rangeM - 14.0) < 1e-9
						&& std::fabs(patrol.speedMps - 1.4) < 1e-9;
				}
				Check(routes, "boite a outils : escorte (trajet, embuscades valides) et gardes (poste, ronde) ; entrees invalides refusees");
			}
			// Repère de quête (lot 4, 10/12/2026) : cible d'étape libre -> position ; une cible vide est ignorée.
			{
				const size_t p0 = w.questPoiExtras.size();
				tb::PlaceQuestPoi(w, "operation:essai:mission", { 64.0, 44.0 });
				tb::PlaceQuestPoi(w, "", { 1.0, 1.0 });
				Check(w.questPoiExtras.size() == p0 + 1 && w.questPoiExtras[p0].first == "operation:essai:mission"
					&& std::fabs(w.questPoiExtras[p0].second.x - 64.0) < 1e-9 && std::fabs(w.questPoiExtras[p0].second.z - 44.0) < 1e-9,
					"boite a outils : repere de quete (cible et position gardees, cible vide ignoree)");
			}

			// Sièges (07/12/2026) : une place par chaise, trois par banc, direction du lacet,
			// meuble renversé ignoré, objet sans assise ignoré.
			{
				tools::world_gen::World sw;
				sw.contentRoot = content.string();
				tb::Place(sw, "chaise", { 10.0, 20.0 }, 0.0);
				tb::Place(sw, "banc", { 30.0, 40.0 }, 90.0, 2.0);
				tb::Place(sw, "table", { 50.0, 60.0 }, 0.0);
				const size_t fallen = tb::Place(sw, "tabouret", { 70.0, 80.0 }, 0.0);
				sw.scatter[fallen].tiltDeg = 90.0;
				const size_t added = tb::AppendSeatsFromScatter(sw);
				bool seats = added == 4 && sw.interactables.size() == 4;
				if (seats)
				{
					const auto& chair = sw.interactables[0];
					// Lacet 0 : le joueur regarde +Z ; lacet 90° : +Z local → +X monde, +X local → -Z monde.
					seats = chair.seat && !chair.npc && chair.mesh.empty() && std::fabs(chair.x - 10.0) < 1e-9
						&& std::fabs(chair.seatDirX) < 1e-9 && std::fabs(chair.seatDirZ - 1.0) < 1e-9;
					for (int k = 0; k < 3 && seats; ++k)
					{
						const auto& b = sw.interactables[1 + k];
						seats = b.seat && std::fabs(b.x - 30.0) < 1e-9 && std::fabs(b.z - (40.0 - (k - 1) * 1.7)) < 1e-9
							&& std::fabs(b.seatDirX - 1.0) < 1e-9 && std::fabs(b.seatDirZ) < 1e-9;
					}
				}
				Check(seats, "boite a outils : sieges tires du decor (chaise 1, banc 3, table 0, meuble renverse 0)");
				Check(tb::SeatLayoutOf(*tb::FindTool("table")).count == 0 && tb::SeatLayoutOf(*tb::FindTool("trone_bois")).count == 1,
					"boite a outils : seuls les outils d'assise ont des places");
				// FIX.22 : hauteur de l'assise transmise au client (banc d'échelle 2 → 1,06 m),
				// chaque siège du catalogue a la sienne, aucun lit n'en a.
				{
					bool heights = sw.interactables.size() == 4 && std::fabs(sw.interactables[0].seatHeightM - 0.47) < 1e-9
						&& std::fabs(sw.interactables[1].seatHeightM - 1.06) < 1e-9;
					for (const char* id : { "chaise", "chaise_gothique", "fauteuil", "tabouret", "banc", "trone_bois" })
						heights = heights && tb::SeatLayoutOf(*tb::FindTool(id)).seatHeightM > 0.4
							&& tb::SeatLayoutOf(*tb::FindTool(id)).seatHeightM < 0.6;
					for (const char* id : { "lit", "lit_paillasse", "lit_baldaquin", "bat_flanc" })
						heights = heights && tb::SeatLayoutOf(*tb::FindTool(id)).seatHeightM == 0.0;
					Check(heights, "boite a outils : hauteur d'assise des sieges (FIX.22), aucune pour les lits");
				}

				// Lits (10/12/2026) : places de couchage, tête vers l'oreiller, hauteur du matelas.
				tools::world_gen::World bw;
				bw.contentRoot = content.string();
				tb::Place(bw, "lit", { 10.0, 20.0 }, 0.0);
				tb::Place(bw, "lit_paillasse", { 30.0, 40.0 }, 0.0);
				tb::Place(bw, "bat_flanc", { 50.0, 60.0 }, 90.0);
				bool beds = tb::AppendSeatsFromScatter(bw) == 4 && bw.interactables.size() == 4;
				if (beds)
				{
					const auto& left = bw.interactables[0];
					const auto& right = bw.interactables[1];
					const auto& pallet = bw.interactables[2];
					const auto& cot = bw.interactables[3];
					beds = left.seat && left.seatLie && right.seatLie && pallet.seatLie && cot.seatLie
						// Lit double, lacet 0 : deux places à ±0,45 m sur X, ancrage 0,3 m vers +Z (pied du lit).
						&& std::fabs(left.x - 9.55) < 1e-9 && std::fabs(right.x - 10.45) < 1e-9
						&& std::fabs(left.z - 20.3) < 1e-9 && std::fabs(left.seatDirZ - 1.0) < 1e-9
						&& std::fabs(left.seatYOffset - 0.58) < 1e-9 && left.label == "Lit"
						// Paillasse en long sur X : on regarde +X, ancrage 0,4 m vers +X.
						&& std::fabs(pallet.x - 30.4) < 1e-9 && std::fabs(pallet.z - 40.0) < 1e-9
						&& std::fabs(pallet.seatDirX - 1.0) < 1e-9 && std::fabs(pallet.seatDirZ) < 1e-9
						// Bat-flanc, lacet 90° : +Z local → +X monde.
						&& std::fabs(cot.x - 50.4) < 1e-9 && std::fabs(cot.z - 60.0) < 1e-9 && std::fabs(cot.seatDirX - 1.0) < 1e-9;
				}
				Check(beds, "boite a outils : lits (deux places pour le lit double, une pour la paillasse et le bat-flanc)");
			}

			const size_t before = w.scatter.size();
			const size_t lights = w.pointLights.size();
			const size_t idx = tb::Place(w, "brasero_colonne", { 5.0, 5.0 }, 0.0, 1.0, "essai_brasero");
			const size_t none = tb::Place(w, "inconnu", { 5.0, 5.0 }, 0.0);
			Check(idx == before && w.scatter.size() == before + 1 && none == std::numeric_limits<size_t>::max()
				&& w.pointLights.size() == lights + 1 && w.pointLights.back().autoNight && w.pointLights.back().y > 0.5,
				"boite a outils : pose d'un outil du catalogue avec sa lumiere, identifiant inconnu refuse");
		}
	}

int main()
{
	TestBoiteAOutils();
	TestScatterRoundTrip();
	TestPng();
	TestMaster();
	TestMasterEnfers();
	TestStartCorridors();
	TestGenerationAndInvariants();
	TestReconstruction();
	TestCityAppearance();
	TestMapFeatures();
	TestWaterShores();
	TestRiverIslandAndSharedPois();
	TestReliefs();
	TestVillesV1073();
	TestIleV1074();
	TestCorrectionsV1076();
	TestReliefIleV1077();
	TestCellulesV1078();
	TestLieuxV1081();
	TestLieuxV1082();
	TestLieuxV1085();
	TestLieuxV1086();
	TestLieuxV1087();
	TestCellulesLieuxV1088();
	TestLieuxV1089();
	TestCellulesLieuxV1091();
	TestCellulesLieuxV1104();
	TestRoutesLoreV1105();
	TestRoutesManquantesV1106();
	TestPlacementManuelV1095();
	TestGouffreV1107();
	TestCimetieresV1111();
	TestRoutesCoupeesV1119();
	TestRoutesLotsV1121();
	TestCellulesRestantesV1126();
	TestSeaLinesV1125();
	TestFalaiseV1120();
	TestIdentifiantsCimetieresV1114();
	TestAccelerationV1112();
	TestGenerationEnfers();
	TestEauV1129();
	TestReliefV1130();
	TestRoutesV1131();
	TestLieuxBatisV1132();
	TestRempartsV1133();
	TestRoutesSansDoublonV1134();
	TestRemplissageV1135();
	TestOracleV1136();
	TestInterieursV1146();
	TestLuneV1149();
	TestAcropoleLhynnV1140();
	TestVilleTourMagistryaV1143();
	TestMontNeufPicsNPK01();
	TestFeyhinLokcthatV1144();
	if (g_failures)
	{
		std::fprintf(stderr, "world_gen_tests : %d echec(s)\n", g_failures);
		return 1;
	}
	std::printf("world_gen_tests : tout est vert\n");
	return 0;
}
