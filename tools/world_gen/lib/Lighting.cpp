// tools/world_gen — éclairage des localités et poteaux indicateurs nommés.
//
// Playtest du 20/12/2026 (constats de Hubert) :
//  - LUM-01 : « la nuit dans les hameaux, villages et villes il n'y a pas de lumière » ;
//  - PAN-01 : « pour les panneaux de direction, on ne peut rien lire dessus, et il faut pour
//    tous les panneaux de direction du monde un système de lumière la nuit » ;
//  - ORH-22 : chaudron de la place d'Orhendal sans feu.
// Décisions validées par Hubert (20/12/2026, 11:07) :
//  - torches murales sur les façades et braseros sur les places, allumés la nuit ;
//  - torches le long des chemins SEULEMENT près des hameaux, villages et villes (pas sur
//    toute la route : le reste se fera avec un éclairage porté par le personnage) ;
//  - poteaux : une lanterne en haut du poteau, allumée la nuit, et le nom de la destination
//    sur chaque flèche.
//
// Ce que pose cette étape (après BuildSettlements et PlaceSignposts) :
//  1. une torche murale (Wall_Torch_Bracket_1) à côté de la porte de chaque maison (une sur
//     deux dans les grandes villes et capitales, pour garder un ciel nocturne lisible) ;
//  2. quatre braseros sur perche (Brazier_Pole_1) autour de la place ;
//  3. le feu sous le chaudron des hameaux, villages et camps (allumé jour et nuit) ;
//  4. des torches sur perche (Torch_Pole_1) le long de chaque route qui part de la localité,
//     tous les 24 m, en quinconce, de la sortie jusqu'à 150 m au-delà du bord ;
//  5. une lanterne (Lantern_Globe_1) en haut de chaque poteau indicateur de la cellule, et les
//     noms des destinations de ses flèches (World::signposts → zone.json `world.signposts`) ;
//     playtest PAN-02 (20/12/2026 soir) : le poteau à trois planches fixes (Signpost_1) devient
//     un poteau nu (Signpost_Pole_1) avec une planche (Signpost_Arrow_1) par destination nommée.
// Playtest LUM-03 (20/12/2026 soir) : portées et intensités relevées (voir kTorchRadiusM…).
//
// Les flammes visibles sont dessinées par le client (lumières de type « fire_small »,
// « torch_flame », « lantern » : Engine::AppendFireDraws), les meshes n'en portent pas.
// Déterministe (aucun tirage aléatoire hors des graines de la ville).

#include "WorldGenContext.h"
#include "Random.h"
#include "Toolbox.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace tools::world_gen
{
	namespace
	{
		using toolbox::kCullMedium;
		using toolbox::kCullNear;
		using toolbox::kSolid;

		constexpr double kPi = 3.14159265358979323846;

		// Flamme orangée des torches et braseros (même teinte que la boîte à outils).
		constexpr double kFlameR = 1.0, kFlameG = 0.55, kFlameB = 0.18;
		// Hauteur de la flamme dessinée par le client à l'échelle 1 (bûcher, AppendFireDraws).
		constexpr double kClientFlameHeightM = 2.4;
		// Échelles de flamme par type (mêmes valeurs que FireScaleOfType côté client).
		constexpr double kFlameScaleSmallFire = 0.35; // « fire_small » : brasero, feu du chaudron
		constexpr double kFlameScaleTorch = 0.18;     // « torch_flame » : torche murale ou sur perche
		constexpr double kFlameScaleLantern = 0.08;   // « lantern » : lanterne de poteau

		// Portée et intensité des lumières (playtest LUM-03, 20/12/2026 soir : « le rayonnement
		// des torches n'est pas assez fort »). L'atténuation du shader (1 - (d/r)^4)² / (d² + 1)
		// fait tomber une torche à 8 m / 1,6 presque à rien au-delà de 3 m : portée et intensité
		// relevées pour qu'une torche de façade éclaire le pas de porte et la rue devant.
		constexpr double kTorchRadiusM = 15.0, kTorchIntensity = 7.0;      // façade et abords
		constexpr double kBrazierRadiusM = 20.0, kBrazierIntensity = 11.0; // braseros de place
		constexpr double kCauldronRadiusM = 13.0, kCauldronIntensity = 6.0; // feu du chaudron
		constexpr double kLanternRadiusM = 9.0, kLanternIntensity = 5.0;   // lanterne de poteau

		/// Hauteur (m, au-dessus du sol) du milieu de la planche de rang \p rank d'un poteau :
		/// 2,25 m pour la première puis 0,30 m plus bas à chaque rang (même règle que le client,
		/// Engine::RenderSignpostAndHealLabelsImGui, qui y ancre le nom de la destination).
		double SignpostBoardHeightM(size_t rank) { return 2.25 - 0.30 * static_cast<double>(rank); }

		/// Abords éclairés au-delà du bord de la localité (décision du 20/12/2026).
		constexpr double kRoadLightReachM = 150.0;
		/// Espacement des torches sur perche le long d'une route (m).
		constexpr double kRoadLightSpacingM = 24.0;

		Vec2 Unit(Vec2 v, Vec2 fallback)
		{
			const double l = std::hypot(v.x, v.z);
			return l > 1e-9 ? v * (1.0 / l) : fallback;
		}

		/// Altitude de la LUMIÈRE pour que la flamme dessinée par le client (pied à 40 % de
		/// sa hauteur sous la lumière) parte de \p flameBaseY.
		double LightYForFlame(double flameBaseY, double flameScale)
		{
			return flameBaseY + 0.4 * kClientFlameHeightM * flameScale;
		}

		bool IsBigTown(const CityDef& c) { return c.kind == "grande_ville" || c.kind == "capitale"; }
		bool IsTown(const CityDef& c)
		{
			return c.kind == "ville" || c.kind == "grande_ville" || c.kind == "capitale" || c.kind == "forteresse";
		}

		/// Localité éclairée : habitée et bâtie par le plan générique (les camps de l'Oracle, la
		/// salle des Échos et la ville-tour ont leur propre éclairage).
		bool IsLitSettlement(const CityDef& c)
		{
			if (c.state == "ruine") return false;
			if (c.layout == "oracle" || c.layout == "salle_echos") return false;
			if (c.layout == "ville_tour" && c.tower.enabled) return false;
			return c.procedural.empty() && c.kind != "camp";
		}

		/// Lieu procédural habité (hameau ou ferme générés) : torches à ses portes seulement
		/// (ni place ni chaudron).
		bool IsLitHamlet(const CityDef& c)
		{
			return c.state != "ruine" && (c.procedural == "hameau" || c.procedural == "ferme");
		}

		/// Camp procédural qui a un chaudron sur un feu (BuildSettlements) : son feu est allumé.
		bool HasCampCauldron(const CityDef& c)
		{
			return c.state != "ruine" && (c.procedural == "bucherons" || c.procedural == "mine" || c.procedural == "bandits");
		}

		// ---------------------------------------------------------------- 1. façades

		/// Torche murale à côté de la porte d'un bâtiment généré (façade connue). La potence de
		/// l'enseigne de service est du côté +side (PlaceServiceSigns) : la torche va de l'autre.
		void PlaceDoorTorch(World& w, const BuildingPlacementDef& b, const std::string& id)
		{
			Vec2 f{ b.doorPoint.x - b.position.x, b.doorPoint.z - b.position.z };
			if (std::hypot(f.x, f.z) < 1e-6 || b.halfD <= 0.0 || b.halfW <= 0.0) return; // importé : façade inconnue
			f = Unit(f, { 0.0, 1.0 });
			const Vec2 side{ -f.z, f.x };
			const double off = std::min(std::max(b.halfW * 0.45, 1.1), std::max(0.5, b.halfW - 0.3));
			const Vec2 wallPoint = b.position + f * b.halfD - side * off;
			if (w.IsWater(wallPoint)) return;
			const toolbox::MeshBoxYZ box = toolbox::MeshLocalYZ(w, "Wall_Torch_Bracket_1");
			const double halfDepth = (box.maxZ - box.minZ) * 0.5;
			const Vec2 p = wallPoint + f * halfDepth;
			const double baseY = w.HeightAt(wallPoint) + 1.45;
			toolbox::PlaceProp(w, "Wall_Torch_Bracket_1", p, toolbox::YawFacing(f), 1.0, 0, kCullNear, 0.0,
				baseY - w.HeightAt(p));
			const Vec2 flame = wallPoint + f * (halfDepth * 2.0);
			const double flameBase = baseY + (box.maxY - box.minY) * 0.92;
			toolbox::PlaceLight(w, id, flame, LightYForFlame(flameBase, kFlameScaleTorch), kTorchRadiusM, kTorchIntensity,
				kFlameR, kFlameG, kFlameB, "torch_flame", /*autoNight*/ true);
		}

		// ---------------------------------------------------------------- 2. place

		/// Brasero sur perche : flamme posée sur la corbeille (sommet du mesh).
		bool PlaceBrazier(World& w, Vec2 p, const std::string& id)
		{
			if (w.IsWater(p) || w.IsOccupied(p, 0.6) || !w.InPlayableBounds(p, 8.0)) return false;
			const toolbox::MeshBoxYZ box = toolbox::MeshLocalYZ(w, "Brazier_Pole_1");
			toolbox::PlaceProp(w, "Brazier_Pole_1", p, 0.0, 1.0, kSolid, kCullMedium, 0.35);
			w.Occupy(p, 0.8);
			const double top = w.HeightAt(p) + (box.maxY - box.minY);
			toolbox::PlaceLight(w, id, p, LightYForFlame(top - 0.15, kFlameScaleSmallFire), kBrazierRadiusM, kBrazierIntensity,
				kFlameR, kFlameG, kFlameB, "fire_small", /*autoNight*/ true);
			return true;
		}

		void LightPlaza(World& w, const CityDef& c, int& lights)
		{
			// Même rayon de place que BuildSettlements (Rp = R × 0,3, borné à 7–16 m). Le disque de
			// la place est réservé (occupé) : les braseros bordent la place, 1,8 m au-delà.
			const double Rp = Clamp(c.radiusM * 0.3, 7.0, 16.0);
			const double ring = Rp + 1.8;
			Rng rng(Hash(w.master.seed, HashString(c.id.c_str()), 7713));
			const double a0 = rng.Range(0.0, 2.0 * kPi);
			int placed = 0;
			// Quatre braseros, à 90° l'un de l'autre ; chacun glisse jusqu'à 40° de côté si sa
			// place est prise (étal, statue, départ de rue).
			for (int k = 0; k < 4; ++k)
				for (int t = 0; t < 11; ++t)
				{
					const double da = (t == 0 ? 0.0 : ((t % 2) ? 1.0 : -1.0) * ((t + 1) / 2) * 0.17);
					const double a = a0 + k * kPi * 0.5 + da;
					const Vec2 p = c.center + Vec2{ std::cos(a), std::sin(a) } * ring;
					if (PlaceBrazier(w, p, c.id + "_brasero_" + std::to_string(placed)))
					{
						++placed;
						++lights;
						break;
					}
				}
			// Chaudron des hameaux et villages (BuildSettlements) : feu dessous, jour et nuit.
			if (!IsTown(c))
			{
				const double g = w.HeightAt(c.center);
				toolbox::PlaceLight(w, c.id + "_feu_chaudron", c.center, LightYForFlame(g + 0.02, kFlameScaleSmallFire),
					kCauldronRadiusM, kCauldronIntensity, kFlameR, kFlameG, kFlameB, "fire_small", /*autoNight*/ false);
				++lights;
			}
		}

		// ---------------------------------------------------------------- 4. abords

		/// Torches sur perche le long des routes qui partent de la localité.
		void LightApproaches(World& w, const CityDef& c, int& lights)
		{
			const toolbox::MeshBoxYZ box = toolbox::MeshLocalYZ(w, "Torch_Pole_1");
			const double poleH = box.maxY - box.minY;
			int n = 0;
			for (const Road& r : w.roads)
			{
				if (r.path || r.points.size() < 3 || (r.fromId != c.id && r.toId != c.id)) continue;
				const bool fromHere = r.fromId == c.id;
				const size_t count = r.points.size();
				auto at = [&](size_t k) { return fromHere ? r.points[k] : r.points[count - 1 - k]; };
				double nextMark = c.radiusM + 14.0;
				double along = 0.0;
				int side = (static_cast<int>(HashString(r.loreId.c_str()) & 1u) == 0) ? 1 : -1;
				for (size_t k = 1; k < count; ++k)
				{
					const Vec2 a = at(k - 1), b = at(k);
					along += std::hypot(b.x - a.x, b.z - a.z);
					const double fromCenter = std::hypot(b.x - c.center.x, b.z - c.center.z);
					if (fromCenter > c.radiusM + kRoadLightReachM + 10.0) break;
					if (fromCenter < nextMark) continue;
					nextMark = fromCenter + kRoadLightSpacingM;
					const Vec2 dir = Unit(b - a, { 1.0, 0.0 });
					const Vec2 nrm{ -dir.z, dir.x };
					const Vec2 p = b + nrm * (side * (r.widthM * 0.5 + 1.6));
					side = -side;
					if (!w.InPlayableBounds(p, 8.0) || w.IsWater(p) || w.IsOccupied(p, 0.6)) continue;
					toolbox::PlaceProp(w, "Torch_Pole_1", p, toolbox::YawAlong(dir), 1.0, kSolid, kCullMedium, 0.16);
					w.Occupy(p, 0.5);
					const double flameBase = w.HeightAt(p) + poleH - 0.05;
					toolbox::PlaceLight(w, c.id + "_abords_" + std::to_string(n++), p, LightYForFlame(flameBase, kFlameScaleTorch),
						kTorchRadiusM, kTorchIntensity, kFlameR, kFlameG, kFlameB, "torch_flame", /*autoNight*/ true);
					++lights;
				}
				(void)along;
			}
		}

		// ---------------------------------------------------------------- 5. poteaux

		/// Index des extrémités des routes GLOBALES (cases de 50 m), construit une fois pour
		/// toute la génération : sert à franchir une jonction (extrémité sans ville ni lieu).
		struct EndpointIndex
		{
			std::unordered_map<int64_t, std::vector<std::pair<size_t, int>>> cells; // (route, 0 = début / 1 = fin)
			static int64_t Key(double x, double z)
			{
				const int64_t ix = static_cast<int64_t>(std::floor(x / 50.0));
				const int64_t iz = static_cast<int64_t>(std::floor(z / 50.0));
				return (ix << 32) ^ (iz & 0xffffffffll);
			}
		};

		/// Index des extrémités du réseau de \p g, partagé par les cellules générées en parallèle.
		/// Reconstruit si le réseau change (les tests génèrent plusieurs mondes dans le même
		/// processus) : clé = monde, adresse et taille du tableau des routes.
		std::shared_ptr<const EndpointIndex> GlobalEndpoints(const GlobalWorld& g)
		{
			static std::mutex mutex;
			static const GlobalWorld* keyWorld = nullptr;
			static const Road* keyData = nullptr;
			static size_t keySize = 0;
			static std::shared_ptr<const EndpointIndex> cached;
			std::lock_guard<std::mutex> lock(mutex);
			if (cached && keyWorld == &g && keyData == g.roads.data() && keySize == g.roads.size())
				return cached;
			auto index = std::make_shared<EndpointIndex>();
			for (size_t i = 0; i < g.roads.size(); ++i)
			{
				const Road& r = g.roads[i];
				if (r.points.size() < 2) continue;
				index->cells[EndpointIndex::Key(r.points.front().x, r.points.front().z)].push_back({ i, 0 });
				index->cells[EndpointIndex::Key(r.points.back().x, r.points.back().z)].push_back({ i, 1 });
			}
			keyWorld = &g; keyData = g.roads.data(); keySize = g.roads.size();
			cached = index;
			return cached;
		}

		/// Nom et centre d'une ville ou d'un lieu du master ; faux si inconnu ou secret.
		bool PlaceOf(const GlobalWorld& g, const std::string& id, std::string& name, Vec2& center)
		{
			if (id.empty()) return false;
			if (const CityDef* c = g.FindCity(id))
			{
				if (c->secret || c->name.empty()) return false;
				name = c->name; center = c->center;
				return true;
			}
			for (const PoiDef& p : g.pois)
				if (p.id == id)
				{
					if (p.secret || p.name.empty()) return false;
					name = p.name; center = p.center;
					return true;
				}
			return false;
		}

		/// Destination d'une route globale \p ri parcourue vers son extrémité \p end (0 début,
		/// 1 fin). Une jonction (extrémité sans identifiant) est franchie : la route qui en
		/// repart le plus droit et dont le bout est nommé donne la destination (deux sauts).
		bool DestinationOf(const GlobalWorld& g, size_t ri, int end, std::string& name, Vec2& center, int hops = 0)
		{
			const Road& r = g.roads[ri];
			const std::string& id = end == 0 ? r.fromId : r.toId;
			if (PlaceOf(g, id, name, center)) return true;
			if (!id.empty() || hops >= 2 || r.points.size() < 3) return false;
			const Vec2 p = end == 0 ? r.points.front() : r.points.back();
			const Vec2 q = end == 0 ? r.points[2] : r.points[r.points.size() - 3];
			const Vec2 arriving = Unit(p - q, { 1.0, 0.0 });
			const std::shared_ptr<const EndpointIndex> indexPtr = GlobalEndpoints(g);
			const EndpointIndex& index = *indexPtr;
			double bestDot = -2.0;
			std::string bestName;
			Vec2 bestCenter;
			for (int dx = -1; dx <= 1; ++dx)
				for (int dz = -1; dz <= 1; ++dz)
				{
					const auto it = index.cells.find(EndpointIndex::Key(p.x + dx * 50.0, p.z + dz * 50.0));
					if (it == index.cells.end()) continue;
					for (const auto& [oi, oe] : it->second)
					{
						if (oi == ri || oi >= g.roads.size()) continue;
						const Road& o = g.roads[oi];
						if (o.path || o.points.size() < 3) continue;
						const Vec2 op = oe == 0 ? o.points.front() : o.points.back();
						if (std::hypot(op.x - p.x, op.z - p.z) > 15.0) continue;
						const Vec2 oq = oe == 0 ? o.points[2] : o.points[o.points.size() - 3];
						const double d = arriving.x * (oq.x - op.x) + arriving.z * (oq.z - op.z);
						std::string n;
						Vec2 cc;
						if (!DestinationOf(g, oi, 1 - oe, n, cc, hops + 1)) continue;
						const double dot = d / std::max(1e-6, std::hypot(oq.x - op.x, oq.z - op.z));
						if (dot > bestDot) { bestDot = dot; bestName = n; bestCenter = cc; }
					}
				}
			if (bestName.empty()) return false;
			name = bestName; center = bestCenter;
			return true;
		}

		/// Route globale dont \p piece est un morceau découpé sur la cellule (mêmes extrémités
		/// nommées, même route du lore, et premier point du morceau sur son tracé).
		const Road* GlobalRoadOf(const GlobalWorld& g, const Road& piece, size_t& outIndex)
		{
			for (size_t i = 0; i < g.roads.size(); ++i)
			{
				const Road& r = g.roads[i];
				if (r.fromId != piece.fromId || r.toId != piece.toId || r.loreId != piece.loreId || r.path != piece.path) continue;
				if (r.points.size() < piece.points.size()) continue;
				for (const Vec2& q : r.points)
					if (std::fabs(q.x - piece.points.front().x) < 1e-6 && std::fabs(q.z - piece.points.front().z) < 1e-6)
					{
						outIndex = i;
						return &r;
					}
			}
			return nullptr;
		}

		/// Flèches nommées d'un poteau en \p s : pour chaque route (hors chemins locaux) qui
		/// passe à moins de 25 m, une flèche vers chacune de ses deux destinations.
		std::vector<SignpostArrow> ArrowsAt(const World& w, Vec2 s)
		{
			std::vector<SignpostArrow> arrows;
			for (const Road& piece : w.roads)
			{
				if (piece.path || piece.points.size() < 3) continue;
				size_t best = 0;
				double bestD = 1e18;
				for (size_t k = 0; k < piece.points.size(); ++k)
				{
					const double d = std::hypot(piece.points[k].x - s.x, piece.points[k].z - s.z);
					if (d < bestD) { bestD = d; best = k; }
				}
				if (bestD > 25.0) continue;
				size_t gi = 0;
				const Road* global = GlobalRoadOf(*w.g, piece, gi);
				for (int end = 0; end < 2; ++end)
				{
					std::string name;
					Vec2 center;
					const bool ok = global ? DestinationOf(*w.g, gi, end, name, center)
						: PlaceOf(*w.g, end == 0 ? piece.fromId : piece.toId, name, center);
					if (!ok) continue;
					const double dist = std::hypot(center.x - s.x, center.z - s.z);
					if (dist < 40.0) continue; // on y est : pas de flèche
					// Direction : vers un point de la route ≈ 30 m plus loin dans ce sens.
					const size_t span = 8;
					const size_t k2 = end == 1 ? std::min(piece.points.size() - 1, best + span) : (best >= span ? best - span : 0);
					Vec2 dir = piece.points[k2] - piece.points[best];
					if (std::hypot(dir.x, dir.z) < 1.0) dir = center - s;
					dir = Unit(dir, { 1.0, 0.0 });
					bool dup = false;
					for (const SignpostArrow& a : arrows) dup = dup || a.name == name;
					if (!dup) arrows.push_back(SignpostArrow{ name, dir, dist });
				}
			}
			// Quatre flèches au plus (le poteau en porte quatre) : les plus proches.
			std::sort(arrows.begin(), arrows.end(), [](const SignpostArrow& a, const SignpostArrow& b) {
				return a.distanceM < b.distanceM;
			});
			if (arrows.size() > 4) arrows.resize(4);
			return arrows;
		}

		void LightSignposts(World& w, int& lights)
		{
			// Playtest PAN-02 (20/12/2026 soir) : Signpost_1 portait trois planches fixes, dont
			// une ou deux restaient sans nom. Chaque poteau devient un poteau nu (Signpost_Pole_1)
			// portant UNE planche (Signpost_Arrow_1) par destination nommée, tournée vers elle et
			// étagée de haut en bas (rang 0 = la plus proche, en haut). Un poteau sans destination
			// nommée garde sa lanterne : il sert de lampadaire.
			const std::string mesh = "meshes/props/Signpost_1.gltf";
			const std::string poleMesh = "meshes/props/Signpost_Pole_1.gltf";
			const toolbox::MeshBoxYZ post = toolbox::MeshLocalYZ(w, "Signpost_Pole_1");
			const toolbox::MeshBoxYZ board = toolbox::MeshLocalYZ(w, "Signpost_Arrow_1");
			const toolbox::MeshBoxYZ lantern = toolbox::MeshLocalYZ(w, "Lantern_Globe_1");
			const double postH = post.maxY - post.minY;
			const double boardHalfH = (board.maxY - board.minY) * 0.5;
			const double lanternScale = 0.6;
			const double lanternH = (lantern.maxY - lantern.minY) * lanternScale;
			std::vector<size_t> posts;
			for (size_t i = 0; i < w.scatter.size(); ++i)
				if (w.scatter[i].mesh == mesh) posts.push_back(i);
			int n = 0;
			for (const size_t idx : posts)
			{
				w.scatter[idx].mesh = poleMesh; // PlaceProp ci-dessous peut réallouer w.scatter
				const Vec2 s = w.scatter[idx].position;
				const double ground = w.HeightAt(s);
				// Lanterne posée sur le sommet du poteau (le client pose le bas du mesh sur le
				// sol puis ajoute yOffset).
				toolbox::PlaceProp(w, "Lantern_Globe_1", s, 0.0, lanternScale, 0, kCullNear, 0.0, postH);
				const double glassMid = ground + postH + lanternH * 0.45;
				toolbox::PlaceLight(w, "poteau_lanterne_" + std::to_string(n++), s,
					LightYForFlame(glassMid - 0.1, kFlameScaleLantern), kLanternRadiusM, kLanternIntensity, 1.0, 0.68, 0.32, "lantern", /*autoNight*/ true);
				++lights;
				SignpostDef def;
				def.position = s;
				def.y = ground;
				def.arrows = ArrowsAt(w, s);
				for (size_t a = 0; a < def.arrows.size(); ++a)
					toolbox::PlaceProp(w, "Signpost_Arrow_1", s, toolbox::YawAlong(def.arrows[a].dir), 1.0, 0, kCullNear, 0.0,
						SignpostBoardHeightM(a) - boardHalfH);
				if (!def.arrows.empty()) w.signposts.push_back(std::move(def));
			}
		}
	}

	void LightSettlements(World& w)
	{
		int lights = 0;
		for (const CityDef& c : w.cities)
		{
			const bool full = IsLitSettlement(c);
			if (!full && !IsLitHamlet(c)) continue;
			// 1. Façades : bâtiments générés de la localité (une maison sur deux dans les
			//    grandes villes et les capitales).
			int doorTorches = 0;
			const bool big = IsBigTown(c);
			for (size_t i = 0; i < w.buildings.size(); ++i)
			{
				const BuildingPlacementDef& b = w.buildings[i];
				if (b.cityId != c.id || b.templateType == "ruine") continue;
				if (big && !b.isInn && (i % 2u) == 1u) continue;
				const size_t before = w.pointLights.size();
				PlaceDoorTorch(w, b, c.id + "_porte_" + std::to_string(doorTorches));
				if (w.pointLights.size() > before) { ++doorTorches; ++lights; }
			}
			if (!full) continue; // hameau ou ferme générés : portes seulement
			// 2 et 3. Place : braseros, feu du chaudron.
			LightPlaza(w, c, lights);
			// 4. Abords : torches sur perche le long des routes.
			LightApproaches(w, c, lights);
		}
		// Camps procéduraux (bûcherons, mine, bandits) : le feu sous leur chaudron.
		for (const CityDef& c : w.cities)
		{
			if (!HasCampCauldron(c)) continue;
			const double g = w.HeightAt(c.center);
			toolbox::PlaceLight(w, c.id + "_feu_chaudron", c.center, LightYForFlame(g + 0.02, kFlameScaleSmallFire),
				kCauldronRadiusM, kCauldronIntensity, kFlameR, kFlameG, kFlameB, "fire_small", /*autoNight*/ false);
			++lights;
		}
		// 5. Poteaux indicateurs (sortie des localités et carrefours).
		LightSignposts(w, lights);
		(void)lights;
	}
}
