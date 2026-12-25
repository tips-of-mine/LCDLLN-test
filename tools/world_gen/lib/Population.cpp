// tools/world_gen — population du monde et import du contenu existant.
//
// PNJ d'ambiance (serveur-autoritaires, cf. routines dans spawners.json) :
//   - villageois : tournées sur le graphe de rues, porte → rues → porte,
//     rentrent chez eux la nuit (schedule "day") ;
//   - gardes : rondes autour de la place et sur la rue circulaire (toujours),
//     sentinelles aux portes, veilleur de nuit ;
//   - marchands : postés devant leur étal (jour), aubergiste devant l'auberge ;
//   - voyageurs et patrouilles : aller-retour sur les routes entre villes.
// Créatures : familles par biome, niveau croissant avec la distance aux villes
// de départ (progression), groupes de quête autour des villes de départ.

#include "WorldGenContext.h"
#include "Random.h"
#include "Toolbox.h"

#include "src/shared/world/instances/Buildings.h"

#include <algorithm>
#include <limits>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <map>
#include <sstream>
#include <vector>

namespace tools::world_gen
{
	namespace
	{
		using tools::zone_builder::FindObjectMember;
		using tools::zone_builder::JsonType;
		using tools::zone_builder::JsonValue;

		/// Rôles d'ambiance → archetypeId (cf. game/data/creatures/archetypes.json, plage 200-259).
		struct RaceNpcIds { uint32_t villagerM, villagerF, guard, merchant, innkeeper; };
		/// v1.0.149 — rôles d'une ville selon sa faction d'abord (Lune Noire : serviteurs,
		/// garde lunaire hostile aux non-membres, marchands), sinon selon sa race.
		RaceNpcIds NpcIdsFor(const std::string& race);
		RaceNpcIds NpcIdsForCity(const CityDef& c)
		{
			if (c.faction == "lune_noire") return { 260, 260, 261, 262, 262 };
			return NpcIdsFor(c.race);
		}
		RaceNpcIds NpcIdsFor(const std::string& race)
		{
			if (race == "elfes")  return { 210, 211, 212, 213, 211 };
			if (race == "orcs")   return { 220, 220, 221, 222, 222 };
			if (race == "nains")  return { 230, 230, 231, 232, 232 };
			if (race == "demons") return { 240, 240, 241, 242, 242 };
			if (race == "neutre") return { 250, 250, 251, 203, 204 };
			return { 200, 201, 202, 203, 204 };
		}
		/// TRV-03 (playtest 13/12/2026) — archétype du PNJ d'un service (game/data/creatures/
		/// archetypes.json, plage 270-276, 274 libre pour les palefreniers : métiers des villes humaines et neutres). Les autres
		/// peuples gardent leur marchand pour les échoppes (pas de modèle propre par métier).
		/// \return 0 si le service n'a pas de PNJ posté (auberge : aubergiste à part ; écurie :
		///         palefreniers des enclos, plus tard ; port, banque… : hors de ce lot).
		uint32_t ServiceNpcArchetype(const std::string& svc, const RaceNpcIds& ids)
		{
			const bool human = ids.villagerM == 200u || ids.villagerM == 250u;
			if (svc == "forgeron") return human ? 270u : ids.merchant;
			if (svc == "armures")  return human ? 271u : ids.merchant;
			if (svc == "armes")    return human ? 272u : ids.merchant;
			if (svc == "potions")  return human ? 273u : ids.merchant;
			if (svc == "temple")   return human ? 276u : 0u;
			if (svc == "cimetiere") return human ? 275u : ids.villagerM;
			return 0u;
		}
		constexpr uint32_t kTraveller = 205;
		constexpr size_t kOraclePilgrimsMax = 120; ///< borne des pèlerins postés du camp de l'Oracle (ORA-62)
		constexpr uint32_t kImperialPatrol = 206;

		int VillagersFor(const CityDef& c)
		{
			if (c.procedural == "ferme") return 2;
			if (c.procedural == "bucherons" || c.procedural == "mine") return 4;
			if (c.kind == "capitale") return 30;
			if (c.kind == "grande_ville") return 22;
			if (c.kind == "ville") return 16;
			if (c.kind == "forteresse") return 10;
			if (c.kind == "village") return 10;
			if (c.layout == "oracle") return 20; // v1.0.136 : foule des pèlerins de l'Oracle
			if (c.layout == "salle_echos") return 0; // v1.0.146 : salle de raid instanciée, sans habitants
			if (c.kind == "camp") return 6;
			return 5;
		}
		int GuardsFor(const CityDef& c)
		{
			if (c.procedural == "ferme" || c.procedural == "bucherons") return 0;
			if (c.procedural == "mine") return 1;
			if (c.kind == "capitale") return 10;
			if (c.kind == "grande_ville" || c.kind == "forteresse") return 6;
			if (c.kind == "ville") return 4;
			if (c.kind == "village" || c.kind == "camp") return 2;
			return 1;
		}

		/// Tournée aléatoire (marche sans demi-tour immédiat) sur le graphe de rues.
		/// \param ys (optionnel, v1.0.143) reçoit l'altitude réelle de chaque point (nœud
		///        d'un graphe 3D ; NaN pour un nœud sans altitude).
		std::vector<Vec2> RandomTour(const SettlementLayout& L, int start, int steps, Rng& rng, std::vector<double>* ys = nullptr)
		{
			std::vector<Vec2> out;
			if (L.nodes.empty()) return out;
			int cur = std::clamp(start, 0, static_cast<int>(L.nodes.size()) - 1);
			int prev = -1;
			out.push_back(L.nodes[static_cast<size_t>(cur)].p);
			if (ys) ys->push_back(L.nodes[static_cast<size_t>(cur)].y);
			for (int s = 0; s < steps; ++s)
			{
				const auto& links = L.nodes[static_cast<size_t>(cur)].links;
				if (links.empty()) break;
				std::vector<int> options;
				for (int l : links) if (l != prev) options.push_back(l);
				if (options.empty()) options = links;
				const int nxt = options[rng.Below(static_cast<uint32_t>(options.size()))];
				prev = cur; cur = nxt;
				out.push_back(L.nodes[static_cast<size_t>(cur)].p);
				if (ys) ys->push_back(L.nodes[static_cast<size_t>(cur)].y);
			}
			return out;
		}

		/// v1.0.143 — vrai si le graphe de la ville est en 3D (au moins un nœud porte une
		/// altitude réelle : ville-tour).
		bool LayoutIs3D(const SettlementLayout& L)
		{
			for (const StreetNode& n : L.nodes)
				if (n.HasY()) return true;
			return false;
		}

		int NearestNode(const SettlementLayout& L, Vec2 p)
		{
			int best = 0; double bd = 1e18;
			for (size_t i = 0; i < L.nodes.size(); ++i)
			{
				const double d = std::hypot(L.nodes[i].p.x - p.x, L.nodes[i].p.z - p.z);
				if (d < bd) { bd = d; best = static_cast<int>(i); }
			}
			return best;
		}

		/// Famille de créatures selon le biome et la distance à la ville de départ
		/// la plus proche (≈ niveau de zone). Renvoie 0 si le biome est vide.
		/// \param enfers carte des Enfers (v1.0.71 : zone de départ de niveau 1 à 10) :
		///        faune infernale de la tranche débutant quel que soit le biome
		///        (diablotins, chiens des cendres, ogres au plus loin), jamais
		///        d'élémentaire de braise (niveau 12).
		uint32_t CreatureFor(char code, double distToStart, Rng& rng, bool enfers, bool lune = false)
		{
			// Paliers de progression (échelle 10 km) : ≈ niveaux 1-3 / 4-7 / 8+.
			const bool isNear = distToStart < 1500.0;
			const bool mid = distToStart < 4500.0;
			// v1.0.149 — Lune (zone de départ de la Lune Noire, niveaux 1 à 10) : vers des
			// cratères partout ; la ver-mère n'est qu'au nid des vers (Lune.cpp).
			if (lune)
			{
				if (code == 'H') return 0u;                      // plateaux de bord (murs)
				if (code == 'D' && isNear) return rng.Chance(0.5) ? 181u : 0u; // mers de poussière : rares
				return 181u;
			}
			if (enfers)
			{
				if (code != 'V' && code != 'M') return 0u;
				if (isNear) return 150u;                         // diablotins errants (2)
				if (mid) return rng.Chance(0.5) ? 150u : 151u;   // + chiens des cendres (3)
				return rng.Chance(0.6) ? 151u : 161u;            // ogres (10) au plus loin
			}
			switch (code)
			{
			case 'T': case 'R': case 'L': case 't':
				if (isNear) return rng.Chance(0.5) ? 107u : (rng.Chance(0.5) ? 102u : 105u);
				if (mid) return rng.Chance(0.5) ? 101u : 105u;
				return rng.Chance(0.6) ? 160u : 101u;           // ours bruns, loups
			case '.': case 'r': case 'p': case 'o':
				if (isNear) return rng.Chance(0.6) ? 102u : 100u;
				if (mid) return rng.Chance(0.5) ? 100u : 107u;
				return rng.Chance(0.6) ? 162u : 104u;           // gobelins pillards, sangliers alpha
			case '%': case '&':
				return mid ? 105u : 163u;                        // spectres du marais
			case '~': case ':': case 'l':
				return mid ? 101u : 165u;                        // scorpions géants
			case '^': case 'M':
				return mid ? 101u : 161u;                        // ogres des collines
			case 'V':
				return 164u;                                     // élémentaires de braise
			default:
				return 0u;
			}
		}

		uint8_t CullClassForMesh(const std::string& mesh)
		{
			auto has = [&](const char* s) { return mesh.find(s) != std::string::npos; };
			if (has("Tree") || has("Pine")) return 0;
			if (has("Rock") || has("Bush") || has("Fern") || has("Plant_1_Big") || has("Barrel") || has("Crate")) return 1;
			return 2;
		}
	}

	// ------------------------------------------------------------------ pontons

	void BuildSeaPontons(World& w)
	{
		const double sea = w.master.scale.seaLevelM;
		for (const SeaLineDef& line : w.master.seaLines)
			for (size_t k = 0; k < line.stops.size(); ++k)
			{
				const SeaLineStopDef& stop = line.stops[k];
				if (stop.n != w.cell.n || stop.e != w.cell.e) continue;
				// Cible : la ville desservie (même cellule ou voisine), sinon le centre de la cellule.
				const double x0 = w.terrainOriginX, z0 = w.terrainOriginZ, x1 = x0 + w.terrainSizeM, z1 = z0 + w.terrainSizeM;
				Vec2 target{ (x0 + x1) * 0.5, (z0 + z1) * 0.5 };
				if (const CityDef* c = w.FindCity(stop.cityId)) target = c->center;
				double best = 1e30, bestYaw = 0.0;
				Vec2 bestP{}, bestDock{}, bestOpen{};
				// Eau sur tout le segment [a, b] (tous les 10 m) : relief de la cellule dedans,
				// relief grossier au-dehors.
				const auto waterLine = [&](Vec2 a, Vec2 b) {
					const double len = std::hypot(b.x - a.x, b.z - a.z);
					const int n = std::max(1, static_cast<int>(std::ceil(len / 10.0)));
					for (int s = 0; s <= n; ++s)
					{
						const double t = static_cast<double>(s) / n;
						const Vec2 q{ a.x + (b.x - a.x) * t, a.z + (b.z - a.z) * t };
						const bool inside = q.x >= x0 && q.x <= x1 && q.z >= z0 && q.z <= z1;
						const double h = inside ? w.HeightAt(q) : SampleBilinear(w.g->coarse, q.x, q.z);
						if (h >= sea - 1.0) return false;
					}
					return true;
				};
				for (double z = z0 + 80.0; z < z1 - 80.0; z += 16.0)
					for (double x = x0 + 80.0; x < x1 - 80.0; x += 16.0)
					{
						const Vec2 p{ x, z };
						const double d = std::hypot(p.x - target.x, p.z - target.z);
						if (d >= best) continue;
						const double h = w.HeightAt(p);
						if (h < sea + 0.8 || h > sea + 12.0 || w.IsWater(p) || w.SlopeDegAt(p) > 18.0 || w.IsOccupied(p, 3.0)) continue;
						// Mer franche (sous le niveau de la mer, pas une rivière) dans une direction.
						for (int a = 0; a < 16; ++a)
						{
							const double ang = a * (3.14159265358979323846 / 8.0);
							const Vec2 dir{ std::cos(ang), std::sin(ang) };
							bool seaOk = true;
							for (double r : { 20.0, 45.0, 70.0 })
								seaOk = seaOk && w.HeightAt({ p.x + dir.x * r, p.z + dir.z * r }) < sea - 0.8;
							if (!seaOk) continue;
							// v1.0.125 — le quai (30 m au large) doit rejoindre la pleine mer en
							// ligne droite : un bateau y accoste (jamais une mare ni une lagune).
							const Vec2 dock{ p.x + dir.x * 30.0, p.z + dir.z * 30.0 };
							Vec2 open{};
							if (!NearestOpenSea(*w.g, dock, 1500.0, open) || !waterLine(dock, open)) continue;
							best = d; bestP = p; bestDock = dock; bestOpen = open;
							bestYaw = std::atan2(dir.x, dir.z) * 180.0 / 3.14159265358979323846;
							break;
						}
					}
				if (best >= 1e29)
				{
					w.Warn("ligne maritime " + line.id + " : aucun ponton possible pour " + stop.cityId);
					continue;
				}
				World::SeaPonton sp;
				sp.lineId = line.id; sp.stopIndex = k;
				sp.position = bestP; sp.y = w.HeightAt(bestP); sp.yawDeg = bestYaw;
				sp.dock = bestDock; sp.openSea = bestOpen;
				w.seaPontons.push_back(sp);
				// Le capitaine se tient à 3 m du bord (côté terre), face à la mer.
				const double yr = bestYaw * 3.14159265358979323846 / 180.0;
				InteractableDef cap;
				cap.x = bestP.x - std::sin(yr) * 3.0;
				cap.z = bestP.z - std::cos(yr) * 3.0;
				cap.radius = 2.0;
				cap.npc = true;
				cap.label = "Capitaine du port";
				cap.role = line.name;
				cap.message = "Capitaine : Le bateau accoste au bout du ponton.";
				cap.mesh = "models/characters/humains/Male_Ranger/Male_Ranger.glb";
				cap.scale = 95.0; cap.rotXDeg = -90.0; cap.yawDeg = bestYaw;
				cap.dialogueId = "capitaine_port_" + line.id + "_" + std::to_string(k);
				cap.npcTargetId = "npc:capitaine_port_" + line.id + "_" + std::to_string(k);
				w.Occupy({ cap.x, cap.z }, 2.0);
				w.Occupy(bestP, 2.0);
				w.interactables.push_back(std::move(cap));
			}
	}

	// ------------------------------------------------------------------ imports

	bool ImportLegacyContent(World& w, std::string& err)
	{
		const std::string& root = w.contentRoot;
		// Interactibles déclarés dans le master, ancrés sur une ville DE la cellule.
		for (InteractableDef d : w.master.interactables)
		{
			if (d.cityId.empty()) continue;
			const CityDef* c = nullptr;
			for (const CityDef& cc : w.cities) if (cc.id == d.cityId) c = &cc;
			if (!c) continue;
			d.x += c->center.x; d.z += c->center.z;
			d.cityId.clear();
			w.interactables.push_back(std::move(d));
		}

		auto readText = [&](const std::string& rel, std::string& out) {
			std::ifstream f(root + "/" + rel, std::ios::binary);
			if (!f.good()) return false;
			std::stringstream ss; ss << f.rdbuf(); out = ss.str();
			return true;
		};
		// Réglages client world.* (brouillard, DOF, impostors…) de la zone importée :
		// recopiés dans le zone.json de CHAQUE cellule (pas seulement celle du hameau).
		JsonValue importedZone;
		bool hasImportedZone = false;
		if (!w.master.importZoneConfig.empty())
		{
			std::string txt;
			if (!readText(w.master.importZoneConfig, txt)) { err = "import zone_config introuvable : " + w.master.importZoneConfig; return false; }
			std::string perr;
			if (!tools::zone_builder::ParseJsonDocument(txt, importedZone, perr)) { err = "import zone_config JSON : " + perr; return false; }
			hasImportedZone = true;
			if (const JsonValue* world = FindObjectMember(importedZone, "world"); world && world->type == JsonType::Object)
			{
				w.importedWorldConfig = *world;
				// Interactibles, spawn et eau-test sont regénérés par cellule.
				for (const char* k : { "interactables", "_comment_interactables", "default_spawn", "test_water", "_comment_test_water" })
					w.importedWorldConfig.objectValue.erase(k);
			}
		}

		// Contenu historique (ex-zone feyhin) : seulement dans la cellule de la
		// ville d'ancrage, translaté sur son centre (l'ancienne origine (0,0)).
		const CityDef* anchor = nullptr;
		for (const CityDef& c : w.cities) if (c.id == w.master.importAnchorCity) anchor = &c;
		if (!anchor)
		{
			for (const InteractableDef& d : w.interactables) w.Occupy({ d.x, d.z }, std::max(1.2, d.radius));
			w.report.interactables = w.interactables.size();
			return true;
		}
		const Vec2 off = anchor->center;
		// --- zone.json : interactibles historiques.
		if (hasImportedZone)
		{
			const JsonValue& zroot = importedZone;
			const JsonValue* world = FindObjectMember(zroot, "world");
			if (world && world->type == JsonType::Object)
			{
				if (const JsonValue* it = FindObjectMember(*world, "interactables"); it && it->type == JsonType::Object)
				{
					const JsonValue* cnt = FindObjectMember(*it, "count");
					const int n = cnt ? static_cast<int>(cnt->numberValue) : 0;
					for (int k = 0; k < n; ++k)
					{
						const JsonValue* e = FindObjectMember(*it, std::to_string(k));
						if (!e || e->type != JsonType::Object) continue;
						auto str = [&](const char* key) { const JsonValue* v = FindObjectMember(*e, key); return (v && v->type == JsonType::String) ? v->stringValue : std::string(); };
						auto num = [&](const char* key, double d) { const JsonValue* v = FindObjectMember(*e, key); return (v && v->type == JsonType::Number) ? v->numberValue : d; };
						InteractableDef d;
						d.x = num("x", 0.0) + off.x; d.z = num("z", 0.0) + off.z; d.radius = num("radius", 1.5);
						const JsonValue* npc = FindObjectMember(*e, "npc");
						d.npc = npc && npc->type == JsonType::Bool && npc->boolValue;
						d.label = str("label"); d.role = str("role"); d.message = str("message"); d.mesh = str("mesh");
						d.scale = num("scale", 1.0); d.rotXDeg = num("rot_x_deg", 0.0); d.yawDeg = num("yaw_deg", 0.0);
						d.dialogueId = str("dialogue_id"); d.npcTargetId = str("npc_target_id");
						if (const JsonValue* dl = FindObjectMember(*e, "dialogue"); dl && dl->type == JsonType::Object)
						{
							const JsonValue* dc = FindObjectMember(*dl, "count");
							for (int q = 0; dc && q < static_cast<int>(dc->numberValue); ++q)
								if (const JsonValue* line = FindObjectMember(*dl, std::to_string(q)); line && line->type == JsonType::String)
									d.dialogueLines.push_back(line->stringValue);
						}
						w.interactables.push_back(std::move(d));
					}
				}
			}
		}
		// --- scenery.json : props historiques → scatter.
		if (!w.master.importScenery.empty())
		{
			std::string txt;
			if (!readText(w.master.importScenery, txt)) { err = "import scenery introuvable : " + w.master.importScenery; return false; }
			JsonValue sroot; std::string perr;
			if (!tools::zone_builder::ParseJsonDocument(txt, sroot, perr)) { err = "import scenery JSON : " + perr; return false; }
			const JsonValue* world = FindObjectMember(sroot, "world");
			const JsonValue* sc = world ? FindObjectMember(*world, "scenery") : nullptr;
			const JsonValue* cnt = sc ? FindObjectMember(*sc, "count") : nullptr;
			const int n = cnt ? static_cast<int>(cnt->numberValue) : 0;
			for (int k = 0; k < n; ++k)
			{
				const JsonValue* e = FindObjectMember(*sc, std::to_string(k));
				if (!e || e->type != JsonType::Object) continue; // indices vacants (auberge migrée)
				auto num = [&](const char* key, double d) { const JsonValue* v = FindObjectMember(*e, key); return (v && v->type == JsonType::Number) ? v->numberValue : d; };
				const JsonValue* mesh = FindObjectMember(*e, "mesh");
				if (!mesh || mesh->type != JsonType::String) continue;
				ScatterDef s;
				s.mesh = mesh->stringValue;
				s.position = { num("x", 0.0) + off.x, num("z", 0.0) + off.z };
				s.yawDeg = num("yaw_deg", 0.0);
				s.scale = num("scale", 1.0);
				s.collisionRadius = num("collision_radius", 0.0);
				const JsonValue* solid = FindObjectMember(*e, "solid");
				if (solid && solid->type == JsonType::Bool && solid->boolValue) s.flags |= 1u;
				s.cullClass = CullClassForMesh(s.mesh);
				if (s.cullClass == 0) s.flags |= 4u;
				w.Occupy(s.position, s.cullClass == 0 ? 1.6 : 0.6);
				w.scatter.push_back(std::move(s));
			}
		}
		// --- buildings.bin (LCBD) : recopié dans la liste des placements.
		if (!w.master.importBuildings.empty())
		{
			std::ifstream f(root + "/" + w.master.importBuildings, std::ios::binary);
			if (!f.good()) { err = "import buildings introuvable : " + w.master.importBuildings; return false; }
			std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
			std::vector<engine::world::instances::BuildingPlacement> placements;
			std::string berr;
			if (!engine::world::instances::LoadBuildingsBin(bytes, placements, berr)) { err = "import buildings : " + berr; return false; }
			for (const auto& p : placements)
			{
				BuildingPlacementDef b;
				b.templateType = p.templateType; b.variantId = p.variantId; b.displayName = p.displayName;
				b.position = { p.worldPosition.x + off.x, p.worldPosition.z + off.z };
				b.y = p.worldPosition.y; b.yawDeg = p.worldYawDeg; b.footprintRadius = 7.0;
				b.cityId = anchor->id;
				b.doorPoint = b.position;
				b.isInn = p.templateType == "tavern";
				w.Occupy(b.position, b.footprintRadius);
				w.buildings.push_back(std::move(b));
			}
		}
		// --- respawn_points.txt : zone id de la cellule, positions translatées,
		//     altitude recalée sur le terrain généré.
		if (!w.master.importRespawn.empty())
		{
			std::ifstream f(root + "/" + w.master.importRespawn);
			if (!f.good()) { err = "import respawn introuvable : " + w.master.importRespawn; return false; }
			std::string line;
			int importedGraves = 0;
			while (std::getline(f, line))
			{
				if (line.empty() || line[0] == '#') continue;
				std::istringstream ls(line);
				std::string zid, type, rest;
				double x = 0, y = 0, z = 0;
				if (!(ls >> zid >> type >> x >> y >> z)) continue;
				std::getline(ls, rest);
				// v1.0.114 : identifiant stable du cimetière importé (jeton final gy=).
				if (type == "graveyard")
					rest = GraveyardLineTail(rest, ImportedGraveyardId(w, importedGraves++));
				const Vec2 p{ x + off.x, z + off.z };
				char buf[160];
				std::snprintf(buf, sizeof buf, "%u %s %.3f %.3f %.3f", w.zoneId, type.c_str(), p.x, w.HeightAt(p) + 1.0, p.z);
				w.importedRespawnLines.push_back(buf + rest);
			}
		}
		// --- spawners.json historique : créatures du hameau (quêtes de l'ancien Marn
		//     et du capitaine Rendal), ids préfixés pour éviter tout doublon.
		if (!w.master.importSpawners.empty())
		{
			std::string txt;
			if (!readText(w.master.importSpawners, txt)) { err = "import spawners introuvable : " + w.master.importSpawners; return false; }
			JsonValue sroot; std::string perr;
			if (!tools::zone_builder::ParseJsonDocument(txt, sroot, perr)) { err = "import spawners JSON : " + perr; return false; }
			const JsonValue* arr = FindObjectMember(sroot, "spawners");
			if (arr && arr->type == JsonType::Array)
				for (const JsonValue& e : arr->arrayValue)
				{
					auto num = [&](const char* key, double d) { const JsonValue* v = FindObjectMember(e, key); return (v && v->type == JsonType::Number) ? v->numberValue : d; };
					const JsonValue* id = FindObjectMember(e, "id");
					const JsonValue* pos = FindObjectMember(e, "position");
					if (!id || id->type != JsonType::String || !pos || pos->type != JsonType::Array || pos->arrayValue.size() < 3) continue;
					SpawnerDef s;
					s.id = "import_" + id->stringValue;
					s.archetypeId = static_cast<uint32_t>(num("archetypeId", 0));
					// Playtest ANI-02 (16/12/2026) : aucun animal ni monstre dans les villes,
					// villages et hameaux. Les positions historiques (12 à 56 m du centre) sont
					// repoussées dans la même direction jusqu'à 40 m au-delà du rayon de la ville
					// d'ancrage (même côté : les quêtes « loups de l'ouest »… restent justes).
					Vec2 local{ pos->arrayValue[0].numberValue, pos->arrayValue[2].numberValue };
					{
						const double minDist = anchor->radiusM + 40.0;
						const double d = std::hypot(local.x, local.z);
						if (d < minDist)
							local = (d > 1e-3) ? local * (minDist / d) : Vec2{ minDist, 0.0 };
					}
					s.position = { local.x + off.x, local.z + off.z };
					s.count = static_cast<uint32_t>(num("count", 1));
					s.respawnSec = static_cast<uint32_t>(num("respawnSec", 60));
					s.leashM = num("leashDistanceMeters", 24.0);
					s.y = w.HeightAt(s.position) + 0.05;
					w.spawners.push_back(std::move(s));
					++w.report.creatures;
				}
		}
		for (const InteractableDef& d : w.interactables) w.Occupy({ d.x, d.z }, std::max(1.2, d.radius));
		w.report.interactables = w.interactables.size();
		return true;
	}

	// --------------------------------------------------------------- population

	void BuildPopulation(World& w)
	{
		const uint64_t seed = w.master.seed;
		std::map<std::string, const SettlementLayout*> layoutOf;
		for (const SettlementLayout& L : w.layouts) layoutOf[L.cityId] = &L;

		auto addSpawner = [&](SpawnerDef s) {
			// v1.0.143 : un PNJ à altitude réelle (graphe 3D) garde l'altitude de son point de départ.
			if (!s.realHeight) s.y = w.HeightAt(s.position) + 0.05;
			w.spawners.push_back(std::move(s));
		};

		// ---- PNJ d'ambiance par agglomération.
		for (const CityDef& c : w.cities)
		{
			const SettlementLayout* L = layoutOf[c.id];
			if (!L || L->nodes.size() < 3) continue;
			const RaceNpcIds ids = NpcIdsForCity(c);
			const bool ruin = c.state == "ruine";
			Rng cr(Hash(seed, HashString(c.id.c_str()), 77));
			// Portes des maisons de la ville (départ / retour des tournées).
			std::vector<Vec2> doors;
			std::vector<double> doorY;   // v1.0.143 : altitude réelle (NaN : heightmap)
			std::vector<int> doorNode;   // v1.0.143 : nœud de départ (-1 : le plus proche en XZ)
			constexpr double kNoY = std::numeric_limits<double>::quiet_NaN();
			for (const BuildingPlacementDef& b : w.buildings)
				if (b.cityId == c.id && !b.isInn) { doors.push_back(b.doorPoint); doorY.push_back(kNoY); doorNode.push_back(-1); }
			// v1.0.136 : entrées des tentes (Camp de l'Oracle, sans bâtiment) ; v1.0.143 : portes
			// des logis sur les paliers de la ville-tour (altitude et nœud du palier).
			for (size_t k = 0; k < L->homeDoors.size(); ++k)
			{
				doors.push_back(L->homeDoors[k]);
				doorY.push_back(k < L->homeDoorY.size() ? L->homeDoorY[k] : kNoY);
				doorNode.push_back(k < L->homeDoorNode.size() ? L->homeDoorNode[k] : -1);
			}
			if (doors.empty()) { doors.push_back(L->nodes[0].p); doorY.push_back(L->nodes[0].y); doorNode.push_back(0); }
			const bool graph3D = LayoutIs3D(*L);

			if (ruin)
			{
				// Ruines : repaire de pillards (combat, IA historique).
				for (int g = 0; g < 2; ++g)
				{
					SpawnerDef s;
					s.id = "amb_" + c.id + "_pillards_" + std::to_string(g);
					s.archetypeId = 103;
					s.position = L->nodes[static_cast<size_t>(cr.Below(static_cast<uint32_t>(L->nodes.size())))].p;
					s.count = 3; s.respawnSec = 150; s.leashM = 26.0;
					addSpawner(s);
					++w.report.creatures;
				}
				continue;
			}

			// Repaire de bandits : groupes de pillards (combat), pas de vie civile.
			if (c.procedural == "bandits")
			{
				for (int g = 0; g < 3; ++g)
				{
					SpawnerDef s;
					s.id = "amb_" + c.id + "_bandits_" + std::to_string(g);
					s.archetypeId = 103;
					s.position = L->nodes[static_cast<size_t>(cr.Below(static_cast<uint32_t>(L->nodes.size())))].p;
					s.count = 3; s.respawnSec = 180; s.leashM = 30.0;
					addSpawner(s);
					++w.report.creatures;
				}
				continue;
			}

			// ETAPE4.4 (chantier 2.7) — lieux de la journée des PNJ : auberge, place, étals.
			// Tirages sur un générateur À PART (cr reste inchangé : même ville, mêmes
			// tournées qu'avant). Le shard suit l'agenda ; un shard plus ancien, qui ignore
			// `agenda`, garde la routine.
			Rng ar(Hash(seed, HashString(c.id.c_str()), 4404));
			std::vector<Vec2> squarePts;
			for (int r : L->plazaRing) squarePts.push_back(L->nodes[static_cast<size_t>(r)].p);
			// Playtest ORA-48 (20/12/2026 soir) : sans boucle de place, le « soir sur la place »
			// envoyait les marchands du camp de l'Oracle au CENTRE du lieu, c'est-à-dire dans la
			// salle de l'Oracle (centre du rocher). Repli : le parvis du lieu (départ joueur) puis
			// les nœuds de son graphe de rues, jamais le centre d'un lieu à plan propre.
			if (squarePts.empty())
			{
				if (std::hypot(L->startSpot.x - c.center.x, L->startSpot.z - c.center.z) > 1.0)
					squarePts.push_back(L->startSpot);
				else if (c.layout == "oracle" || c.layout == "salle_echos")
					squarePts.push_back(L->nodes[0].p);
				else
					squarePts.push_back(c.center);
			}
			const bool hasInn = std::hypot(L->innDoor.x - c.center.x, L->innDoor.z - c.center.z) > 1.0;
			// TRV-04 (playtest 13/12/2026) — les villageois qui vont « à l'auberge » se répartissent
			// autour de la porte (4 points à 3,5 m) au lieu de s'entasser tous sur le seuil, qui
			// est aussi le point de réapparition « auberge la plus proche ».
			std::vector<Vec2> tavernPts;
			if (hasInn)
				for (int q = 0; q < 4; ++q)
					tavernPts.push_back(L->innDoor + Vec2{ std::cos(q * 1.5707963 + 0.4) * 3.5, std::sin(q * 1.5707963 + 0.4) * 3.5 });
			else
				tavernPts.push_back(squarePts.front());
			const std::vector<Vec2> marketPts = L->stallFronts.empty() ? squarePts : L->stallFronts;
			auto commonPlaces = [&](SpawnerDef& s, Vec2 home) {
				s.agendaPlaces["home"] = { home };
				s.agendaPlaces["tavern"] = tavernPts;
				s.agendaPlaces["square"] = squarePts;
				s.agendaPlaces["market"] = marketPts;
			};

			const int villagers = VillagersFor(c);
			for (int k = 0; k < villagers; ++k)
			{
				const size_t di = cr.Below(static_cast<uint32_t>(doors.size()));
				const Vec2 door = doors[di];
				std::vector<Vec2> tour{ door };
				std::vector<double> tourY{ doorY[di] };
				const int startNode = doorNode[di] >= 0 ? doorNode[di] : NearestNode(*L, door);
				const std::vector<Vec2> walk = RandomTour(*L, startNode, 5 + static_cast<int>(cr.Below(6)), cr, &tourY);
				tour.insert(tour.end(), walk.begin(), walk.end());
				tour.push_back(door);
				tourY.push_back(doorY[di]);
				SpawnerDef s;
				s.id = "amb_" + c.id + "_villageois_" + std::to_string(k);
				s.archetypeId = (k % 2) ? ids.villagerF : ids.villagerM;
				s.position = door;
				s.count = 1; s.respawnSec = 30; s.leashM = 200.0;
				s.routineKind = "tour"; s.path = tour;
				s.pauseMinSec = 3.0; s.pauseMaxSec = 14.0; s.pauseChance = 0.4;
				s.schedule = (k % 5 == 4) ? "always" : "day";
				// v1.0.143 — graphe 3D (ville-tour) : altitude réelle de chaque point ; pas
				// d'agenda (ses trajets directs entre deux lieux traverseraient les étages).
				if (graph3D)
				{
					s.realHeight = true;
					s.pathY.clear();
					for (size_t q = 0; q < tour.size(); ++q)
						s.pathY.push_back(std::isnan(tourY[q]) ? w.HeightAt(tour[q]) + 0.05 : tourY[q]);
					s.y = s.pathY.front();
				}
				// ETAPE4.4 — villageois de jour : une journée de métier (fermier, artisan,
				// flâneur) ; les noctambules (« always ») gardent leur tournée.
				if (s.schedule == "day" && !graph3D)
				{
					static const char* kTrades[] = { "fermier", "artisan", "flaneur" };
					s.agendaProfession = kTrades[k % 3];
					commonPlaces(s, door);
					// Lieu de travail : un nœud de la ville (champ, atelier, chantier).
					s.agendaPlaces["work"] = { L->nodes[static_cast<size_t>(ar.Below(static_cast<uint32_t>(L->nodes.size())))].p };
				}
				addSpawner(s);
				++w.report.ambientNpcs;
			}
			// Gardes : ronde sur la place, sentinelles aux portes, veilleur de nuit.
			const int guards = GuardsFor(c);
			for (int k = 0; k < guards; ++k)
			{
				SpawnerDef s;
				s.archetypeId = ids.guard;
				s.count = 1; s.respawnSec = 45; s.leashM = 200.0;
				if (k < static_cast<int>(L->gatePoints.size()) && k < 3 && c.kind != "hameau")
				{
					// Sentinelle : à l'intérieur de la porte, regard vers l'extérieur.
					const Vec2 g = L->gatePoints[static_cast<size_t>(k)];
					const Vec2 dir{ g.x - c.center.x, g.z - c.center.z };
					const double dl = std::hypot(dir.x, dir.z);
					s.id = "amb_" + c.id + "_sentinelle_" + std::to_string(k);
					s.position = c.center + dir * ((dl - 6.0) / std::max(1.0, dl)) + Vec2{ -dir.z / std::max(1.0, dl), dir.x / std::max(1.0, dl) } * 2.6;
					s.routineKind = "post"; s.wanderRadiusM = 1.5;
					s.pauseMinSec = 6.0; s.pauseMaxSec = 20.0;
					s.schedule = "always";
					s.hasFacePoint = true;
					s.facePoint = g + dir * (8.0 / std::max(1.0, dl));
				}
				else if (graph3D && k >= 2)
				{
					// MAG-12 : la place d'une ville-tour (5 m de rayon) ne tient que deux rondes ; les
					// autres gardes veillent devant un logis, sur un palier, à son altitude réelle.
					const size_t di = (static_cast<size_t>(k) * doors.size()) / static_cast<size_t>(guards);
					s.id = "amb_" + c.id + "_palier_" + std::to_string(k);
					s.position = doors[di];
					s.routineKind = "post"; s.wanderRadiusM = 0.4;
					s.pauseMinSec = 6.0; s.pauseMaxSec = 20.0;
					s.schedule = "always";
					s.realHeight = true;
					s.y = std::isnan(doorY[di]) ? w.HeightAt(doors[di]) + 0.05 : doorY[di];
					s.path = { doors[di] };
					s.pathY = { s.y };
				}
				else
				{
					s.id = "amb_" + c.id + "_ronde_" + std::to_string(k);
					std::vector<Vec2> loop;
					for (int r : L->plazaRing) loop.push_back(L->nodes[static_cast<size_t>(r)].p);
					// Rondes alternées : place, puis grande boucle par une rue.
					// (v1.0.143 : pas de grande boucle sur un graphe 3D — la ronde reste sur la place.)
					if (k % 2 == 1 && L->nodes.size() > 12 && !graph3D)
					{
						const std::vector<Vec2> ext = RandomTour(*L, L->plazaRing[0], 10, cr);
						loop.insert(loop.end(), ext.begin(), ext.end());
					}
					if (k % 2 == 1) std::reverse(loop.begin(), loop.end());
					// Playtest MAG-12 / LUN-06 (25/12/2026) : toutes les rondes partaient du même point de la
					// place (six gardes en tas au débarcadère de Magistrya, sept à l'arrivée sur la Lune) ;
					// les départs sont répartis le long de la boucle.
					std::rotate(loop.begin(), loop.begin() + static_cast<std::ptrdiff_t>(static_cast<size_t>(k) * loop.size() / static_cast<size_t>(guards)), loop.end());
					s.position = loop.front();
					s.routineKind = "patrol"; s.path = loop;
					s.pauseMinSec = 2.0; s.pauseMaxSec = 6.0; s.pauseChance = 0.15;
					s.schedule = (k == guards - 1 && guards > 1) ? "night" : "always";
				}
				addSpawner(s);
				++w.report.ambientNpcs;
			}
			// Playtest ORA-62 (25/12/2026, « camp désert à hauteur d'homme ») — pèlerins autour des feux
			// des petites places de l'océan de tentes, de jour comme de nuit. Postés (pas d'agenda :
			// aucun trajet en ligne droite à travers les tentes ou le rocher, ORA-53).
			if (c.layout == "oracle")
			{
				size_t pilgrim = 0;
				for (const Vec2& home : L->homeDoors)
				{
					if (pilgrim >= kOraclePilgrimsMax) break;
					for (int q = 0; q < 2; ++q, ++pilgrim)
					{
						SpawnerDef s;
						s.id = "amb_" + c.id + "_pelerin_" + std::to_string(pilgrim);
						s.archetypeId = pilgrim % 9 == 8 ? ids.merchant : pilgrim % 3 == 2 ? kTraveller : ids.villagerM;
						const double a = cr.Range(0.0, 6.28318530717958647692);
						s.position = home + Vec2{ std::cos(a), std::sin(a) } * (q == 0 ? 0.4 : 1.1);
						s.count = 1; s.respawnSec = 30; s.leashM = 40.0;
						s.routineKind = "post"; s.wanderRadiusM = 1.0;
						s.pauseMinSec = 8.0; s.pauseMaxSec = 30.0;
						s.schedule = "always";
						addSpawner(s);
						++w.report.ambientNpcs;
					}
				}
			}
			// Marchands (jour) devant les étals, aubergiste devant l'auberge.
			for (size_t k = 0; k < L->stallFronts.size(); ++k)
			{
				SpawnerDef s;
				s.id = "amb_" + c.id + "_marchand_" + std::to_string(k);
				s.archetypeId = ids.merchant;
				s.position = L->stallFronts[k];
				s.count = 1; s.respawnSec = 30; s.leashM = 200.0;
				s.routineKind = "post"; s.wanderRadiusM = 1.2;
				s.pauseMinSec = 5.0; s.pauseMaxSec = 16.0; s.schedule = "day";
				s.hasFacePoint = true;
				s.facePoint = c.center; // tourné vers la place (les clients)
				// v1.0.148 — échoppe d'un palier de la ville-tour : altitude réelle du palier,
				// regard vers le palier (pas vers l'axe de l'aiguille).
				if (k < L->stallFacePoints.size()) s.facePoint = L->stallFacePoints[k];
				if (k < L->stallFrontY.size() && !std::isnan(L->stallFrontY[k]))
				{
					// Poste à un seul point (le shard lit l'altitude réelle sur le chemin).
					s.realHeight = true;
					s.y = L->stallFrontY[k];
					s.path = { L->stallFronts[k] };
					s.pathY = { s.y };
					s.wanderRadiusM = 0.4; // palier de 1,8 m : il reste devant sa porte
				}
				// ETAPE4.4 — journée de marchand : son étal, l'auberge à midi, la place le soir.
				// (v1.0.143 : pas d'agenda sur un graphe 3D — son domicile serait un palier de la
				// ville-tour, rejoint en ligne droite à travers les étages.)
				if (!graph3D)
				{
					s.agendaProfession = "marchand";
					commonPlaces(s, doors[ar.Below(static_cast<uint32_t>(doors.size()))]);
					s.agendaPlaces["market"] = { L->stallFronts[k] };
				}
				addSpawner(s);
				++w.report.ambientNpcs;
			}
			if (std::hypot(L->innDoor.x - c.center.x, L->innDoor.z - c.center.z) > 1.0)
			{
				SpawnerDef s;
				s.id = "amb_" + c.id + "_aubergiste";
				s.archetypeId = ids.innkeeper;
				// TRV-04 — derrière son comptoir, dans l'auberge (plus devant la porte).
				s.position = L->hasInnInterior ? L->innInterior : L->innDoor;
				s.count = 1; s.respawnSec = 30; s.leashM = 200.0;
				s.routineKind = "post"; s.wanderRadiusM = 2.0;
				s.pauseMinSec = 4.0; s.pauseMaxSec = 12.0; s.schedule = "always";
				// v1.0.148 — auberge d'un palier de la ville-tour (au milieu de l'aiguille) :
				// altitude réelle, pas d'errance hors du palier, pas d'agenda (ses lieux de la
				// journée seraient rejoints en ligne droite à travers les étages).
				if (!std::isnan(L->innDoorY))
				{
					s.realHeight = true;
					s.y = L->innDoorY;
					s.path = { L->innDoor };
					s.pathY = { s.y };
					s.wanderRadiusM = 0.4;
				}
				// ETAPE4.4 — l'aubergiste dort à l'auberge et y travaille.
				if (!graph3D)
				{
					s.agendaProfession = "aubergiste";
					commonPlaces(s, L->innDoor);
					// TRV-04 — elle dort et travaille dans l'auberge, pas sur le seuil.
					if (L->hasInnInterior)
					{
						s.agendaPlaces["home"] = { L->innInterior };
						s.agendaPlaces["tavern"] = { L->innInterior };
					}
				}
				addSpawner(s);
				++w.report.ambientNpcs;
			}
			// TRV-03 (playtest 13/12/2026) — un PNJ par service devant son bâtiment (enseigne
			// posée par PlaceServiceSigns), un fossoyeur au cimetière. Avant, un hameau comme
			// Orhendal n'avait qu'un garde et un villageois : ni forgeron, ni armurier, ni
			// apothicaire alors que ses enseignes existaient. Villes-tours exclues (graphe 3D).
			if (!graph3D)
			{
				if (const auto fit = w.serviceFronts.find(c.id); fit != w.serviceFronts.end())
				{
					// Identifiants uniques même si un service a plusieurs bâtiments (_2, _3…) ;
					// le cimetière a son fossoyeur à part (ci-dessous).
					std::map<std::string, int> seen;
					for (const ServiceFront& f : fit->second)
					{
						if (f.service == "cimetiere") continue;
						const uint32_t arch = ServiceNpcArchetype(f.service, ids);
						if (arch == 0u) continue;
						const int n = ++seen[f.service];
						SpawnerDef s;
						s.id = "amb_" + c.id + "_service_" + f.service + (n > 1 ? "_" + std::to_string(n) : std::string());
						s.archetypeId = arch;
						s.position = f.position;
						s.count = 1; s.respawnSec = 30; s.leashM = 200.0;
						s.routineKind = "post"; s.wanderRadiusM = 1.0;
						s.pauseMinSec = 5.0; s.pauseMaxSec = 15.0; s.schedule = "always";
						s.hasFacePoint = true;
						s.facePoint = f.facePoint;
						addSpawner(s);
						++w.report.ambientNpcs;
					}
				}
				const bool hasCemetery = std::find(c.services.begin(), c.services.end(), "cimetiere") != c.services.end();
				if (hasCemetery && L->hasGraveyard)
				{
					SpawnerDef s;
					s.id = "amb_" + c.id + "_service_cimetiere";
					s.archetypeId = ServiceNpcArchetype("cimetiere", ids);
					s.position = L->graveyard + Vec2{ 3.0, 2.0 };
					s.count = 1; s.respawnSec = 30; s.leashM = 200.0;
					s.routineKind = "post"; s.wanderRadiusM = 3.0;
					s.pauseMinSec = 6.0; s.pauseMaxSec = 18.0; s.schedule = "always";
					s.hasFacePoint = true;
					s.facePoint = L->graveyard;
					addSpawner(s);
					++w.report.ambientNpcs;
				}
			}
		}

		// Playtest ORA-53 (21/12/2026, un colon traverse les murs et les colonnes de la salle de
		// l'Oracle) : le shard mène un PNJ d'un lieu de son agenda à l'autre EN LIGNE DROITE ;
		// autour du rocher de l'Oracle, deux lieux de part et d'autre (un nœud du graphe tiré au
		// hasard pour le travail, l'auberge du camp…) donnaient un trajet à travers le rocher et
		// la salle. Pour un lieu à plan « oracle », chaque lieu d'agenda garde seulement les points
		// à moins de 40° de son domicile vu du centre : la corde reste à plus de R·cos 20° ≈ 0,94 R du centre
		// (≈ 200 m pour R = 215 m, chemin de ronde), hors du rocher. Sans point dans ce secteur, le
		// lieu devient le domicile (le PNJ reste dans son quartier du camp).
		for (const CityDef& c : w.cities)
		{
			if (c.layout != "oracle") continue;
			const std::string prefix = "amb_" + c.id + "_";
			constexpr double kMaxArcRad = 40.0 * 3.14159265358979 / 180.0;
			auto angleOf = [&](Vec2 p) { return std::atan2(p.z - c.center.z, p.x - c.center.x); };
			for (SpawnerDef& s : w.spawners)
			{
				if (s.id.rfind(prefix, 0) != 0 || s.agendaPlaces.empty()) continue;
				const auto homeIt = s.agendaPlaces.find("home");
				const Vec2 home = (homeIt != s.agendaPlaces.end() && !homeIt->second.empty()) ? homeIt->second.front() : s.position;
				const double aHome = angleOf(home);
				for (auto& [name, pts] : s.agendaPlaces)
				{
					std::vector<Vec2> kept;
					for (const Vec2& q : pts)
					{
						double d = std::fabs(angleOf(q) - aHome);
						if (d > 3.14159265358979) d = 2.0 * 3.14159265358979 - d;
						if (d <= kMaxArcRad) kept.push_back(q);
					}
					if (kept.empty()) kept.push_back(home);
					pts = std::move(kept);
				}
			}
		}

		// ---- Voyageurs et patrouilles sur les routes.
		int roadIdx = 0;
		for (const Road& r : w.roads)
		{
			if (r.path) { ++roadIdx; continue; } // chemins locaux : pas de voyageurs
			std::vector<Vec2> path;
			for (size_t k = 0; k < r.points.size(); k += 25)
				if (w.InPlayableBounds(r.points[k], 10.0)) path.push_back(r.points[k]);
			if (path.size() < 4) { ++roadIdx; continue; }
			const int n = r.major ? 2 : 1;
			for (int k = 0; k < n; ++k)
			{
				SpawnerDef s;
				s.id = "amb_route_" + r.fromId + "_" + r.toId + "_" + std::to_string(roadIdx) + "_" + std::to_string(k);
				s.archetypeId = (r.major && k == 1) ? kImperialPatrol : kTraveller;
				std::vector<Vec2> p = path;
				if (k == 1) std::reverse(p.begin(), p.end());
				s.position = p.front();
				s.count = 1; s.respawnSec = 120; s.leashM = 4000.0;
				s.routineKind = "patrol"; s.path = p; s.pingPong = true;
				s.pauseMinSec = 4.0; s.pauseMaxSec = 10.0; s.pauseChance = 0.05;
				s.schedule = s.archetypeId == kImperialPatrol ? "always" : "day";
				addSpawner(s);
				++w.report.ambientNpcs;
			}
			++roadIdx;
		}

		// ---- Créatures par biome (treillis GLOBAL jitterisé de 380 m). Aucune aux
		//      Intérieurs (v1.0.146) : seuls les spawners posés par les salles.
		const double cell = 380.0;
		const int gi0 = static_cast<int>(std::floor(w.terrainOriginX / cell)) - 1;
		const int gj0 = static_cast<int>(std::floor(w.terrainOriginZ / cell)) - 1;
		const int nC = IsInteriorMap(w.master) ? 0 : static_cast<int>(w.terrainSizeM / cell) + 3;
		for (int jj = 0; jj < nC; ++jj)
			for (int ii = 0; ii < nC; ++ii)
			{
				const int i = gi0 + ii, j = gj0 + jj;
				const uint64_t h = Hash(seed, 5150, static_cast<uint64_t>(static_cast<int64_t>(i)), static_cast<uint64_t>(static_cast<int64_t>(j)));
				const Vec2 p{ (i + 0.2 + 0.6 * ToUnit(h)) * cell, (j + 0.2 + 0.6 * ToUnit(Mix64(h))) * cell };
				if (!w.OwnsPoint(p) || !w.InPlayableBounds(p, 40.0) || w.IsWater(p) || w.SlopeDegAt(p) > 28.0) continue;
				bool nearCity = false;
				for (const CityDef& c : w.cities)
					if (std::hypot(p.x - c.center.x, p.z - c.center.z) < c.radiusM + 120.0) nearCity = true;
				if (nearCity) continue;
				// Gouffre (v1.0.107) : refuge du peuple oublié, ni faune ni monstres dans
				// la fosse ni dans sa galerie (le canyon autour garde les siens).
				if (InAnyGouffre(w.master, p, 20.0)) continue;
				const int ri = w.roadDist.IndexX(p.x), rj = w.roadDist.IndexZ(p.z);
				if (w.roadDist.InBounds(ri, rj) && w.roadDist.At(ri, rj) < 25.0f) continue;
				double dStart = 1e18;
				for (const Vec2& sc : w.g->startCenters) dStart = std::min(dStart, std::hypot(p.x - sc.x, p.z - sc.z));
				Rng lr(h);
				if (lr.Chance(0.3)) continue; // respirations : pas un monstre à chaque case
				const char code = w.biome.At(w.biome.IndexX(p.x), w.biome.IndexZ(p.z));
				const uint32_t arch = CreatureFor(code, dStart, lr, w.master.cellMap == engine::world::cells::CellMap::Enfers,
					IsLunarMap(w.master));
				if (arch == 0) continue;
				SpawnerDef s;
				s.id = "faune_" + std::to_string(i) + "_" + std::to_string(j);
				s.archetypeId = arch;
				s.position = p;
				s.count = 2 + lr.Below(3);
				s.respawnSec = 90 + lr.Below(90);
				s.leashM = 28.0;
				addSpawner(s);
				++w.report.creatures;
			}

		// ---- Créatures des quêtes d'accueil autour des villes de départ (hors humains,
		//      dont le hameau importé a déjà ses spawners historiques). v1.0.61 : les
		//      départs sont par faction ; la faune suit la RACE de la ville de départ
		//      (hameau dzorak : orcs, hameau nain : nains…), une fois par ville.
		struct StartFauna { const char* race; uint32_t a, b; };
		const StartFauna fauna[] = { { "elfes", 120, 121 }, { "orcs", 130, 131 }, { "nains", 140, 141 }, { "demons", 150, 151 } };
		const StartFauna luneFauna{ "", 181, 181 }; // v1.0.149 : vers des cratères (quête « lune_vers »)
		for (const CityDef& c : w.cities)
			if (!c.startFor.empty())
				for (const StartFauna& f0 : fauna)
				{
					// v1.0.149 : la ville de départ de la Lune Noire a ses vers (une fois).
					const bool lune = c.faction == "lune_noire";
					if (lune && &f0 != &fauna[0]) continue;
					const StartFauna& f = lune ? luneFauna : f0;
					if (!lune && c.race != f.race) continue;
					Rng qr(Hash(seed, HashString(c.id.c_str()), 31337));
					int made = 0;
					for (int attempt = 0; attempt < 80 && made < 6; ++attempt)
					{
						const double a = qr.Range(0.0, 6.283185307179586);
						const double d = c.radiusM + qr.Range(120.0, 420.0);
						const Vec2 p = c.center + Vec2{ std::cos(a), std::sin(a) } * d;
						if (!w.InPlayableBounds(p, 60.0) || w.IsWater(p) || w.SlopeDegAt(p) > 26.0 || w.IsOccupied(p, 3.0)) continue;
						const int ri = w.roadDist.IndexX(p.x), rj = w.roadDist.IndexZ(p.z);
						if (w.roadDist.InBounds(ri, rj) && w.roadDist.At(ri, rj) < 10.0f) continue;
						SpawnerDef s;
						s.id = "quete_" + c.id + "_" + std::to_string(made);
						s.archetypeId = (made < 4) ? f.a : f.b;
						s.position = p;
						s.count = (made < 4) ? 3u : 2u;
						s.respawnSec = 60; s.leashM = 24.0;
						addSpawner(s);
						++made;
						++w.report.creatures;
					}
				}

		// ---- Playtest QST-06 (18/12/2026, décision du propriétaire Q5) : les loups gris de la
		//      quête « Les loups de l'ouest » (mob:101) n'existaient qu'autour du hameau importé
		//      (hameau_marn, à 28 km d'Orhendal). Chaque ville de départ humaine autre que le
		//      hameau importé reçoit ses loups À L'OUEST, entre 300 et 600 m du centre. Ids
		//      « quete_ » : repris par quest_poi.json (guidage de la mini-carte vers le plus proche).
		for (const CityDef& c : w.cities)
		{
			if (c.startFor.empty() || c.race != "humains" || c.id == w.master.importAnchorCity
				|| c.faction == "lune_noire")
				continue;
			Rng qr(Hash(seed, HashString(c.id.c_str()), 4242));
			int made = 0;
			for (int attempt = 0; attempt < 120 && made < 4; ++attempt)
			{
				// Ouest = -X ; ±30° autour de l'ouest.
				const double a = 3.141592653589793 + qr.Range(-0.52, 0.52);
				const double d = qr.Range(300.0, 600.0);
				const Vec2 p = c.center + Vec2{ std::cos(a), std::sin(a) } * d;
				if (!w.InPlayableBounds(p, 60.0) || w.IsWater(p) || w.SlopeDegAt(p) > 26.0 || w.IsOccupied(p, 3.0)) continue;
				const int ri = w.roadDist.IndexX(p.x), rj = w.roadDist.IndexZ(p.z);
				if (w.roadDist.InBounds(ri, rj) && w.roadDist.At(ri, rj) < 10.0f) continue;
				SpawnerDef s;
				s.id = "quete_" + c.id + "_loups_" + std::to_string(made);
				s.archetypeId = 101; // Loup gris (quête wolf_cull : 6 à abattre)
				s.position = p;
				s.count = 3u;
				s.respawnSec = 60; s.leashM = 24.0;
				addSpawner(s);
				++made;
				++w.report.creatures;
			}
		}

		// ---- Playtest QST-10 / QST-09 (19/12/2026, décision du propriétaire) : la quête
		//      « Sangliers en surnombre » (mob:100 ×10) ne trouvait autour d'Orhendal qu'un
		//      groupe de faune de 2 à 4 sangliers, et la mini-carte guidait vers les sangliers
		//      du hameau importé (28 km) faute de spawner « quete_ » proche. Chaque ville de
		//      départ humaine autre que le hameau importé reçoit, dans UNE même zone à l'est
		//      (250 à 450 m du centre, ±30°, à l'opposé des loups), 2 ou 3 groupes de 8 à 12
		//      sangliers (tirage déterministe par ville), réapparition 60 s. Les groupes sont
		//      à 25-45 m du centre de la zone, sans se chevaucher.
		for (const CityDef& c : w.cities)
		{
			if (c.startFor.empty() || c.race != "humains" || c.id == w.master.importAnchorCity
				|| c.faction == "lune_noire")
				continue;
			Rng br(Hash(seed, HashString(c.id.c_str()), 5151));
			const int groups = 2 + static_cast<int>(br.Below(2)); // 2 ou 3 groupes
			int made = 0;
			for (int zoneTry = 0; zoneTry < 40 && made == 0; ++zoneTry)
			{
				// Est = +X ; ±30° autour de l'est.
				const double a = br.Range(-0.52, 0.52);
				const double d = br.Range(250.0, 450.0);
				const Vec2 zone = c.center + Vec2{ std::cos(a), std::sin(a) } * d;
				if (!w.InPlayableBounds(zone, 80.0) || w.IsWater(zone) || w.SlopeDegAt(zone) > 22.0) continue;
				std::vector<Vec2> placed;
				for (int attempt = 0; attempt < 60 && static_cast<int>(placed.size()) < groups; ++attempt)
				{
					const double ga = br.Range(0.0, 6.283185307179586);
					const double gd = br.Range(25.0, 45.0);
					const Vec2 p = zone + Vec2{ std::cos(ga), std::sin(ga) } * gd;
					if (!w.InPlayableBounds(p, 60.0) || w.IsWater(p) || w.SlopeDegAt(p) > 26.0 || w.IsOccupied(p, 3.0)) continue;
					const int ri = w.roadDist.IndexX(p.x), rj = w.roadDist.IndexZ(p.z);
					if (w.roadDist.InBounds(ri, rj) && w.roadDist.At(ri, rj) < 10.0f) continue;
					bool tooClose = false;
					for (const Vec2& q : placed)
						if (std::hypot(q.x - p.x, q.z - p.z) < 30.0) { tooClose = true; break; }
					if (tooClose) continue;
					placed.push_back(p);
				}
				if (static_cast<int>(placed.size()) < 2) continue; // zone trop encombrée : autre zone
				for (const Vec2& p : placed)
				{
					SpawnerDef s;
					s.id = "quete_" + c.id + "_sangliers_" + std::to_string(made);
					s.archetypeId = 100; // Sanglier des collines (quête kill_10_boars : 10 à abattre)
					s.position = p;
					s.count = 8u + br.Below(5); // 8 à 12 sangliers par groupe
					s.respawnSec = 60; s.leashM = 24.0;
					addSpawner(s);
					// Playtest MOB-03 (25/12/2026, demande du propriétaire : « inclure un mini chef dans ce
					// type de groupe ») : un vieux mâle par harde, plus gros et plus résistant ; il compte
					// aussi parmi les sangliers à abattre (behavior.countsAs) et a sa propre quête.
					SpawnerDef chief = s;
					chief.id = "quete_" + c.id + "_vieux_male_" + std::to_string(made);
					chief.archetypeId = 108;
					chief.count = 1u;
					chief.respawnSec = 120; chief.leashM = 18.0;
					addSpawner(chief);
					++made;
					++w.report.creatures;
				}
			}
		}

		// ---- Playtest QST-16 (25/12/2026, « plus aucune quête au niveau 1 après les deux de
		//      Marn ») : lieux des quêtes de niveau 1 d'Orhendal (quest_definitions.json, préfixe
		//      orhendal_). Parcours en boucle autour du hameau : sacs perdus (ruelles), traces du
		//      vieux mâle (lisière est), ronde du guet (trois points de vue), campement froid des
		//      bandits (sud).
		for (const CityDef& c : w.cities)
		{
			if (c.id != "hameau_dawnmere" || !w.OwnsPoint(c.center)) continue;
			namespace tb = toolbox;
			// Sol libre le plus proche du point visé (angle en degrés : 0 = est, 90 = sud), hors
			// eau, pente, chaussée et décor ; spirale de 3 m en 3 m jusqu'à 45 m.
			auto freeSpot = [&](double angleDeg, double dist, double clear) {
				const double a = angleDeg * 3.14159265358979 / 180.0;
				const Vec2 want = c.center + Vec2{ std::cos(a), std::sin(a) } * dist;
				for (double r = 0.0; r <= 45.0; r += 3.0)
					for (int k = 0; k < (r > 0.0 ? 12 : 1); ++k)
					{
						const double b = k * 2.0 * 3.14159265358979 / 12.0;
						const Vec2 p = want + Vec2{ std::cos(b), std::sin(b) } * r;
						if (!w.InPlayableBounds(p, 30.0) || w.IsWater(p) || w.SlopeDegAt(p) > 20.0 || w.IsOccupied(p, clear)) continue;
						const int ri = w.roadDist.IndexX(p.x), rj = w.roadDist.IndexZ(p.z);
						if (w.roadDist.InBounds(ri, rj) && w.roadDist.At(ri, rj) < 1.5f) continue;
						return p;
					}
				w.Warn("Orhendal : pas de sol libre pour un lieu de quete a " + std::to_string(static_cast<int>(dist)) + " m");
				return want;
			};
			auto object = [&](const char* id, const char* label, const char* message, Vec2 p, double yaw, const char* mesh) {
				tb::PlaceQuestObject(w, id, label, message, p, w.HeightAt(p), yaw, mesh);
			};
			// Des sacs sur le chemin (ambiance) : trois sacs tombés dans les ruelles.
			object("orhendal_sac_a", "Sac de farine", "Un sac marqué au nom de Marn. La couture a tenu, la farine est sauve.",
				freeSpot(200.0, 24.0, 1.2), 20.0, "meshes/props/Bag.gltf");
			object("orhendal_sac_b", "Sac de sel", "Du sel gris de la côte. Il vaut plus cher qu'il n'en a l'air.",
				freeSpot(320.0, 34.0, 1.2), 140.0, "meshes/props/Bag.gltf");
			object("orhendal_sac_c", "Sac de semences", "Des grains triés à la main : la récolte de l'an prochain.",
				freeSpot(95.0, 40.0, 1.2), 260.0, "meshes/props/Bag.gltf");
			// Traces à la lisière (secondaire) : la piste du vieux mâle, vers les hardes de l'est.
			object("orhendal_trace_a", "Tronc lacéré", "L'écorce est arrachée à hauteur de poitrine. Aucun sanglier ordinaire n'est aussi grand.",
				freeSpot(12.0, 110.0, 2.0), 35.0, "meshes/props/Log_Fallen_1.gltf");
			const Vec2 fence = freeSpot(-14.0, 155.0, 2.5);
			object("orhendal_trace_b", "Clôture défoncée", "Les planches sont brisées vers l'intérieur : il a chargé sans ralentir. On peut passer par la brèche.",
				fence, 70.0, "meshes/props/Prop_WoodenFence_Single.gltf");
			for (int sg = -1; sg <= 1; sg += 2)
				for (int q = 1; q <= 3; ++q)
				{
					const Vec2 fp = fence + Vec2{ 0.0, sg * (1.4 + 2.06 * q) };
					if (!w.IsWater(fp) && !w.IsOccupied(fp, 0.8)) tb::PlaceProp(w, "Prop_WoodenFence_Single", fp, 90.0, 1.0, tb::kSolid, tb::kCullMedium, 0.0);
				}
			object("orhendal_trace_c", "Os piétinés", "Un chien de berger, piétiné. Les empreintes, larges comme la main, vont vers l'est.",
				freeSpot(3.0, 205.0, 2.0), 110.0, "meshes/props/Bones_Scatter_1.gltf");
			// La ronde d'Ysmar (principale) : trois postes de guet, cairn et bannière.
			struct Post { const char* id; const char* name; double angle, dist; const char* mesh; };
			const Post posts[] = {
				{ "orhendal_guet_nord", "Poste de guet du nord", 270.0, 135.0, "Grave_Cairn_1" },
				{ "orhendal_guet_ouest", "Poste de guet de l'ouest", 185.0, 160.0, "Grave_Cairn_2" },
				{ "orhendal_guet_sud", "Poste de guet du sud", 100.0, 145.0, "Grave_Cairn_3" },
			};
			for (const Post& g : posts)
			{
				const Vec2 p = freeSpot(g.angle, g.dist, 3.0);
				tb::PlaceProp(w, g.mesh, p, g.angle, 1.4, tb::kSolid, tb::kCullMedium, 1.0);
				tb::PlaceProp(w, "Banner_Standing_1", p + Vec2{ 1.6, 0.0 }, 90.0, 1.0, tb::kSolid, tb::kCullMedium, 0.15);
				w.Occupy(p, 2.5);
				tb::PlaceQuestSpot(w, g.id, g.name, p, w.HeightAt(p), 6.0);
			}
			// Fumée froide (principale) : campement abandonné des bandits, au sud.
			{
				const Vec2 p = freeSpot(118.0, 260.0, 6.0);
				tb::PlaceProp(w, "Tent_Awning_1", p + Vec2{ -3.4, -1.0 }, 60.0, 1.0, tb::kSolid, tb::kCullMedium, 1.4);
				tb::PlaceProp(w, "Log_Fallen_2", p + Vec2{ 1.2, 2.6 }, 15.0, 0.8, tb::kSolid, tb::kCullMedium, 0.6);
				object("orhendal_camp_feu", "Foyer éteint", "Les cendres sont froides, mais le bois est coupé d'hier. Ils étaient cinq ou six.",
					p, 0.0, "meshes/props/Bonfire_Stack_1.gltf");
				object("orhendal_camp_besace", "Besace oubliée", "Une carte grossière d'Orhendal. Quelqu'un a marqué chaque porte d'une croix.",
					p + Vec2{ 3.0, -2.2 }, 200.0, "meshes/props/Bag.gltf");
				w.Occupy(p, 5.0);
			}
		}

		// ---- Playtest ORH-23 (20/12/2026, « je vois un poulailler, mais sans poule ») : chaque
		//      poulailler (Coop_1, basse-cour des hameaux et villages) a ses 3 à 5 poules, qui
		//      picorent autour (laisse de 7 m). Animaux domestiques : seule exception à la règle
		//      ANI-02 (pas d'animaux dans les localités) ; ni attaquables ni hostiles (archétype 277).
		{
			int coops = 0;
			const std::string coopMesh = "meshes/props/Coop_1.gltf";
			std::vector<Vec2> coopPositions;
			for (const ScatterDef& sd : w.scatter)
				if (sd.mesh == coopMesh) coopPositions.push_back(sd.position);
			for (const Vec2& cp : coopPositions)
			{
				Rng cr(Hash(seed, static_cast<uint64_t>(std::llround(cp.x * 10.0)), static_cast<uint64_t>(std::llround(cp.z * 10.0)), 2771));
				const double a = cr.Range(0.0, 6.283185307179586);
				SpawnerDef s;
				s.id = "poules_" + w.cellName + "_" + std::to_string(coops++);
				s.archetypeId = 277u;
				s.position = cp + Vec2{ std::cos(a), std::sin(a) } * 2.6; // devant le poulailler (rayon 1,05 m)
				if (w.IsWater(s.position)) continue;
				s.count = 3u + cr.Below(3);
				s.respawnSec = 120u;
				s.leashM = 7.0;
				addSpawner(std::move(s));
				++w.report.creatures;
			}
		}

		// ---- Respawns : importés + cimetière et auberge de chaque agglomération.
		for (const SettlementLayout& L : w.layouts)
		{
			const CityDef* c = w.FindCity(L.cityId);
			if (!c || c->id == w.master.importAnchorCity) continue; // le hameau importé a les siens
			if (!c->procedural.empty() && c->procedural != "hameau") continue; // fermes, camps, ruines : pas de respawn
			if (L.hasGraveyard) // v1.0.111 : hameau de graveyards.without_graveyard : auberge seule
			{
				RespawnDef g; g.type = "graveyard"; g.position = L.graveyard; g.y = w.HeightAt(L.graveyard) + 1.0; g.faction = "-";
				g.graveyardId = c->id; // v1.0.114 : id stable = id de la ville ou du hameau
				w.respawns.push_back(g);
			}
			if (c->state != "ruine" && c->kind != "camp")
			{
				// v1.0.148 : auberge d'un palier (ville-tour) : altitude réelle du palier.
				RespawnDef inn; inn.type = "inn"; inn.position = L.innDoor;
				inn.y = (std::isnan(L.innDoorY) ? w.HeightAt(L.innDoor) : L.innDoorY) + 1.0; inn.faction = "-";
				w.respawns.push_back(inn);
			}
		}
		// v1.0.111 : cimetière isolé (cellule sans agglomération à cimetière).
		if (w.hasIsolatedGraveyard)
		{
			RespawnDef g; g.type = "graveyard"; g.position = w.isolatedGraveyard; g.y = w.HeightAt(w.isolatedGraveyard) + 1.0; g.faction = "-";
			g.graveyardId = "isole_" + w.cellName; // v1.0.114 : un seul cimetière isolé par cellule
			w.respawns.push_back(g);
		}
		w.report.respawnPoints = w.respawns.size() + w.importedRespawnLines.size();

		// ---- Points de départ par faction (v1.0.61) ; la race de la ville sert de
		//      repli par race (Output.cpp, start_locations.json).
		for (const SettlementLayout& L : w.layouts)
		{
			const CityDef* c = w.FindCity(L.cityId);
			if (!c) continue;
			for (const std::string& faction : c->startFor)
			{
				StartLocationDef s;
				s.faction = faction; s.race = c->race; s.cityId = c->id;
				// Ville d'ancrage importée : on garde le point d'entrée historique
				// (ancienne origine (0,0) de feyhin = centre de la ville).
				s.position = (c->id == w.master.importAnchorCity) ? c->center : L.startSpot;
				s.yawDeg = (c->id == w.master.importAnchorCity) ? 0.0 : L.startYawDeg;
				s.y = w.HeightAt(s.position) + 1.0;
				w.starts.push_back(s);
			}
		}
		w.report.spawners = w.spawners.size();
	}

	std::string ImportedGraveyardId(const World& w, int index)
	{
		// v1.0.114 — le hameau d'ancrage n'a pas de cimetière généré (BuildPopulation
		// le saute) : son id est libre pour le cimetière importé.
		const std::string base = w.master.importAnchorCity.empty()
			? "import_" + w.cellName : w.master.importAnchorCity;
		if (w.master.importAnchorCity.empty())
			return base + "_" + std::to_string(index + 1);
		return index == 0 ? base : base + "_" + std::to_string(index + 1);
	}

	std::string GraveyardLineTail(const std::string& rest, const std::string& graveyardId)
	{
		std::istringstream ts(rest);
		std::vector<std::string> tokens;
		for (std::string t; ts >> t;)
			if (t.rfind("gy=", 0) != 0) tokens.push_back(t); // ancien identifiant : remplacé
		if (tokens.empty()) tokens.push_back("-"); // faction neutre explicite (ancien parseur)
		std::string out;
		for (const std::string& t : tokens) out += " " + t;
		return out + " gy=" + graveyardId;
	}
}
