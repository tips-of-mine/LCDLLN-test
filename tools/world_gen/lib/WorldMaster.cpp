// tools/world_gen — chargement et validation du master du monde.
//
// Politique STRICTE : toute incohérence (cellule invalide, id dupliqué,
// rangée de grille de mauvaise longueur, ville dans l'eau…) fait échouer la
// génération avec un message explicite. Mieux vaut un CI rouge qu'un monde
// silencieusement faux.

#include "WorldGenContext.h"

#include <zone_builder/JsonDocument.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <set>
#include <sstream>

namespace tools::world_gen
{
	namespace
	{
		using tools::zone_builder::FindObjectMember;
		using tools::zone_builder::JsonType;
		using tools::zone_builder::JsonValue;

		std::string GetStr(const JsonValue& o, const char* key, const std::string& def = {})
		{
			const JsonValue* v = FindObjectMember(o, key);
			return (v && v->type == JsonType::String) ? v->stringValue : def;
		}
		double GetNum(const JsonValue& o, const char* key, double def)
		{
			const JsonValue* v = FindObjectMember(o, key);
			return (v && v->type == JsonType::Number) ? v->numberValue : def;
		}
		bool GetBool(const JsonValue& o, const char* key, bool def)
		{
			const JsonValue* v = FindObjectMember(o, key);
			return (v && v->type == JsonType::Bool) ? v->boolValue : def;
		}
		std::vector<std::string> GetStrArray(const JsonValue& o, const char* key)
		{
			std::vector<std::string> out;
			const JsonValue* v = FindObjectMember(o, key);
			if (v && v->type == JsonType::Array)
				for (const JsonValue& e : v->arrayValue)
					if (e.type == JsonType::String) out.push_back(e.stringValue);
			return out;
		}

		/// Écart maximal (m, par axe) d'une position manuelle depuis le centre de la
		/// case (v1.0.95) : comme les POI décalés (v1.0.72), le plateau aplani reste à
		/// distance du bord (le plus grand, celui d'une capitale, fait ~300 m de rayon).
		constexpr double kMaxPositionM = 4300.0;

		/// Lit la position posée à la main (v1.0.95) d'une ville ou d'un POI : clé
		/// `position` = `{ "x_m": <est>, "z_m": <sud> }`, en mètres depuis le centre
		/// de la case. Absente ou null : \p has = false (comportement historique).
		/// \param what  libellé de l'entrée pour le message d'erreur (« ville 'id' »).
		/// \return false + \p err si la clé est mal formée ou hors de la case.
		bool ReadManualPosition(const JsonValue& o, const std::string& what, bool& has, double& x, double& z, std::string& err)
		{
			has = false; x = 0.0; z = 0.0;
			const JsonValue* v = FindObjectMember(o, "position");
			if (!v || v->type == JsonType::Null) return true;
			const JsonValue* jx = v->type == JsonType::Object ? FindObjectMember(*v, "x_m") : nullptr;
			const JsonValue* jz = v->type == JsonType::Object ? FindObjectMember(*v, "z_m") : nullptr;
			if (!jx || !jz || jx->type != JsonType::Number || jz->type != JsonType::Number)
			{
				err = "master: position invalide pour " + what + " (attendu { \"x_m\": nombre, \"z_m\": nombre })"; return false;
			}
			x = jx->numberValue; z = jz->numberValue;
			if (!std::isfinite(x) || !std::isfinite(z) || std::fabs(x) > kMaxPositionM || std::fabs(z) > kMaxPositionM)
			{
				err = "master: position hors de la case pour " + what + " (|x_m|, |z_m| <= 4300 m depuis le centre)"; return false;
			}
			has = true;
			return true;
		}
	}

	/// Décode "N003_W009" → (n=3, e=-9). Renvoie false si le format est invalide.
	bool ParseCellId(const std::string& id, int& n, int& e)
	{
		if (id.size() != 9 || id[4] != '_') return false;
		const char ns = id[0], ew = id[5];
		if ((ns != 'N' && ns != 'S') || (ew != 'E' && ew != 'W')) return false;
		for (int i : { 1, 2, 3, 6, 7, 8 })
			if (id[static_cast<size_t>(i)] < '0' || id[static_cast<size_t>(i)] > '9') return false;
		n = std::stoi(id.substr(1, 3)) * (ns == 'N' ? 1 : -1);
		e = std::stoi(id.substr(6, 3)) * (ew == 'E' ? 1 : -1);
		return true;
	}

	bool LoadWorldMaster(const std::string& contentRoot, const std::string& worldId,
		WorldMaster& out, std::string& err)
	{
		const std::string path = contentRoot + "/world/" + worldId + "/world_master.json";
		std::ifstream f(path, std::ios::binary);
		if (!f.good()) { err = "master introuvable : " + path; return false; }
		std::stringstream ss; ss << f.rdbuf();
		JsonValue root;
		std::string perr;
		if (!tools::zone_builder::ParseJsonDocument(ss.str(), root, perr))
		{
			err = "master JSON invalide (" + path + ") : " + perr; return false;
		}
		if (GetNum(root, "schema_version", 0) != 1.0) { err = "master: schema_version 1 attendu"; return false; }
		out = WorldMaster{};
		out.worldId = GetStr(root, "world_id");
		out.displayName = GetStr(root, "display_name", out.worldId);
		out.seed = static_cast<uint64_t>(GetNum(root, "seed", 1.0));
		if (out.worldId != worldId) { err = "master: world_id '" + out.worldId + "' != '" + worldId + "'"; return false; }
		out.cellMap = engine::world::cells::CellMapFromWorldId(out.worldId).value_or(engine::world::cells::CellMap::Royaumes);

		// --- échelle ---
		const JsonValue* sc = FindObjectMember(root, "scale");
		if (!sc || sc->type != JsonType::Object) { err = "master: section 'scale' manquante"; return false; }
		WorldScale& s = out.scale;
		s.cellSizeM = GetNum(*sc, "cell_size_m", 10000.0);
		s.gridCols = static_cast<int>(GetNum(*sc, "grid_cols", 40.0));
		s.westE = static_cast<int>(GetNum(*sc, "west_e", -19.0));
		s.northN = static_cast<int>(GetNum(*sc, "north_n", 18.0));
		s.heightScaleM = GetNum(*sc, "height_scale_m", 1200.0);
		s.seaLevelM = GetNum(*sc, "sea_level_m", 40.0);
		s.heightmapRes = static_cast<int>(GetNum(*sc, "heightmap_resolution", 2049.0));
		// La cellule du lore EST la cellule moteur de 10 km (WorldCells.h) : pas
		// d'autre échelle possible sans casser client et serveur.
		if (s.cellSizeM != engine::world::cells::kCellSizeMeters)
		{
			err = "master: scale.cell_size_m doit valoir 10000 (1 case du lore = 1 cellule de 10 km)"; return false;
		}
		if (s.gridCols < 4 || s.gridCols > 128)
		{
			err = "master: grid_cols hors bornes (4..128)"; return false;
		}
		if (s.heightmapRes != 1025 && s.heightmapRes != 2049 && s.heightmapRes != 4097)
		{
			err = "master: heightmap_resolution doit valoir 1025, 2049 ou 4097"; return false;
		}
		if (s.heightScaleM <= s.seaLevelM + 20.0) { err = "master: height_scale_m trop faible"; return false; }

		// --- grille ---
		const JsonValue* gr = FindObjectMember(root, "grid");
		if (!gr) { err = "master: section 'grid' manquante"; return false; }
		out.gridRows = GetStrArray(*gr, "rows");
		if (out.gridRows.empty()) { err = "master: grid.rows vide"; return false; }
		const JsonValue* lg = FindObjectMember(*gr, "legend");
		std::set<char> known;
		if (lg && lg->type == JsonType::Object)
		{
			for (const auto& kv : lg->objectValue)
			{
				if (kv.first.size() == 1 && kv.second.type == JsonType::String)
				{
					out.legend.emplace_back(kv.first[0], kv.second.stringValue);
					known.insert(kv.first[0]);
				}
			}
			std::sort(out.legend.begin(), out.legend.end());
		}
		for (size_t r = 0; r < out.gridRows.size(); ++r)
		{
			if (static_cast<int>(out.gridRows[r].size()) != s.gridCols)
			{
				err = "master: grid.rows[" + std::to_string(r) + "] doit faire " + std::to_string(s.gridCols) + " caracteres";
				return false;
			}
			for (char c : out.gridRows[r])
				if (!known.count(c)) { err = std::string("master: code de terrain inconnu '") + c + "'"; return false; }
		}

		// --- régions ---
		if (const JsonValue* rg = FindObjectMember(root, "regions"); rg && rg->type == JsonType::Array)
		{
			for (const JsonValue& r : rg->arrayValue)
			{
				RegionDef d;
				d.id = GetStr(r, "id"); d.name = GetStr(r, "name", d.id);
				d.eMin = static_cast<int>(GetNum(r, "e_min", 0)); d.eMax = static_cast<int>(GetNum(r, "e_max", 0));
				d.nMin = static_cast<int>(GetNum(r, "n_min", 0)); d.nMax = static_cast<int>(GetNum(r, "n_max", 0));
				if (d.id.empty() || d.eMin > d.eMax || d.nMin > d.nMax) { err = "master: region invalide '" + d.id + "'"; return false; }
				// v1.0.118 — niveaux de référence par faction de jeu : { "lumiere": [10, 30], … }.
				if (const JsonValue* lv = FindObjectMember(r, "levels"))
				{
					if (lv->type != JsonType::Object) { err = "master: region '" + d.id + "' : levels doit etre un objet"; return false; }
					for (const auto& kv : lv->objectValue)
					{
						const JsonValue& b = kv.second;
						if (kv.first.empty() || b.type != JsonType::Array || b.arrayValue.size() != 2
							|| b.arrayValue[0].type != JsonType::Number || b.arrayValue[1].type != JsonType::Number)
						{
							err = "master: region '" + d.id + "' : levels." + kv.first + " doit etre [min, max]";
							return false;
						}
						RegionLevelBand band;
						band.faction = kv.first;
						band.minLevel = static_cast<int>(b.arrayValue[0].numberValue);
						band.maxLevel = static_cast<int>(b.arrayValue[1].numberValue);
						if (band.minLevel < 1 || band.minLevel > band.maxLevel || band.maxLevel > 70)
						{
							err = "master: region '" + d.id + "' : levels." + kv.first + " hors de 1..70 ou min > max";
							return false;
						}
						d.levels.push_back(std::move(band));
					}
					std::sort(d.levels.begin(), d.levels.end(),
						[](const RegionLevelBand& a, const RegionLevelBand& b) { return a.faction < b.faction; });
				}
				out.regions.push_back(std::move(d));
			}
		}

		// --- villes ---
		std::set<std::string> ids;
		static const std::set<std::string> kKinds = { "capitale", "grande_ville", "ville", "forteresse", "village", "hameau", "camp" };
		static const std::set<std::string> kRaces = { "humains", "elfes", "orcs", "nains", "demons", "neutre" };
		static const std::set<std::string> kStates = { "intact", "ruine", "reconstruction", "camp" };
		const JsonValue* cs = FindObjectMember(root, "cities");
		if (!cs || cs->type != JsonType::Array || cs->arrayValue.empty()) { err = "master: 'cities' vide"; return false; }
		for (const JsonValue& c : cs->arrayValue)
		{
			CityDef d;
			d.id = GetStr(c, "id"); d.name = GetStr(c, "name", d.id); d.cell = GetStr(c, "cell");
			d.kind = GetStr(c, "kind"); d.race = GetStr(c, "race"); d.state = GetStr(c, "state", "intact");
			d.faction = GetStr(c, "faction", "neutre"); d.startFor = GetStrArray(c, "start_for");
			d.services = GetStrArray(c, "services");
			d.source = GetStr(c, "source"); d.description = GetStr(c, "description", d.name);
			if (d.id.empty() || !ids.insert(d.id).second) { err = "master: id de ville vide ou duplique '" + d.id + "'"; return false; }
			if (!ParseCellId(d.cell, d.n, d.e)) { err = "master: cellule invalide pour '" + d.id + "'"; return false; }
			if (!kKinds.count(d.kind)) { err = "master: kind inconnu pour '" + d.id + "' : " + d.kind; return false; }
			if (!kRaces.count(d.race)) { err = "master: race inconnue pour '" + d.id + "' : " + d.race; return false; }
			if (!kStates.count(d.state)) { err = "master: state inconnu pour '" + d.id + "' : " + d.state; return false; }
			if (!ReadManualPosition(c, "ville '" + d.id + "'", d.hasPosition, d.positionXM, d.positionZM, err)) return false;
			// Ville secrète (v1.0.107) : hors carte publique, sans route ; une ville de
			// départ ne peut pas l'être (les nouveaux personnages doivent la voir).
			d.secret = GetBool(c, "secret", false);
			if (d.secret && !d.startFor.empty()) { err = "master: la ville de depart '" + d.id + "' ne peut pas etre secrete"; return false; }
			// Mise en page dédiée (v1.0.136) : vide (générique) ou « oracle ».
			d.layout = GetStr(c, "layout");
			// v1.0.143 : « ville_tour » (Magistrya ; relief `pic` exigé, contrôlé après les reliefs).
			// v1.0.146 : « salle_echos » (salle du raid de l'Oracle, carte instanciée « interieurs »).
			if (!d.layout.empty() && d.layout != "oracle" && d.layout != "ville_tour" && d.layout != "salle_echos")
			{
				err = "master: layout inconnu pour '" + d.id + "' : " + d.layout;
				return false;
			}
			// Apparence propre (v1.0.142) : objet optionnel, valeurs fermées (une faute de
			// frappe dans le lore doit casser la génération, pas passer inaperçue).
			if (const JsonValue* ap = FindObjectMember(c, "apparence"))
			{
				if (ap->type != JsonType::Object) { err = "master: apparence de '" + d.id + "' n'est pas un objet"; return false; }
				d.apparence.enceinte = GetStr(*ap, "enceinte");
				d.apparence.donjon = GetStr(*ap, "donjon");
				d.apparence.bati = GetStr(*ap, "bati");
				d.apparence.vestigesSiege = GetBool(*ap, "vestiges_siege", false);
				if (!d.apparence.enceinte.empty() && d.apparence.enceinte != "rempart_bois")
				{ err = "master: apparence.enceinte inconnue pour '" + d.id + "' : " + d.apparence.enceinte; return false; }
				if (!d.apparence.donjon.empty() && d.apparence.donjon != "tour_fleche")
				{ err = "master: apparence.donjon inconnu pour '" + d.id + "' : " + d.apparence.donjon; return false; }
				if (!d.apparence.bati.empty() && d.apparence.bati != "planches" && d.apparence.bati != "ardoise")
				{ err = "master: apparence.bati inconnu pour '" + d.id + "' : " + d.apparence.bati; return false; }
			}
			out.cities.push_back(std::move(d));
		}
		// Une seule ville de départ par faction (v1.0.61 : start_for porte des
		// identifiants de faction de jeu, game/data/races/factions.json). Identifiant
		// non vide, [a-z0-9_] (clé de start_locations.json et de characters.faction_str).
		std::set<std::string> startFactions;
		for (const CityDef& c : out.cities)
			for (const std::string& f : c.startFor)
			{
				const bool valid = !f.empty() && std::all_of(f.begin(), f.end(), [](char ch) {
					return (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch == '_'; });
				if (!valid) { err = "master: faction de depart invalide pour '" + c.id + "' : '" + f + "'"; return false; }
				if (!startFactions.insert(f).second) { err = "master: plusieurs villes de depart pour la faction '" + f + "'"; return false; }
			}

		// --- POI ---
		if (const JsonValue* ps = FindObjectMember(root, "pois"); ps && ps->type == JsonType::Array)
		{
			for (const JsonValue& p : ps->arrayValue)
			{
				PoiDef d;
				d.id = GetStr(p, "id"); d.name = GetStr(p, "name", d.id); d.cell = GetStr(p, "cell");
				d.kind = GetStr(p, "kind", "monolithe"); d.description = GetStr(p, "description");
				d.link = GetStr(p, "link");
				d.state = GetStr(p, "state"); d.scale = std::clamp(GetNum(p, "scale", 1.0), 0.5, 2.0); // v1.0.132
				// Décalage depuis le centre de la case (v1.0.72) : le lieu et son
				// aplanissement (100 m) restent à plus de 700 m des bords de la case.
				d.offsetX = GetNum(p, "offset_x_m", 0.0); d.offsetZ = GetNum(p, "offset_z_m", 0.0);
				if (std::fabs(d.offsetX) > 4300.0 || std::fabs(d.offsetZ) > 4300.0)
				{
					err = "master: offset hors de la case pour POI '" + d.id + "' (|offset| <= 4300 m)"; return false;
				}
				if (d.id.empty() || !ids.insert(d.id).second) { err = "master: id de POI vide ou duplique '" + d.id + "'"; return false; }
				if (!ParseCellId(d.cell, d.n, d.e)) { err = "master: cellule invalide pour POI '" + d.id + "'"; return false; }
				if (!ReadManualPosition(p, "POI '" + d.id + "'", d.hasPosition, d.positionXM, d.positionZM, err)) return false;
				// Lien de portail « <monde>:<id> » : monde connu, différent du monde courant.
				if (!d.link.empty())
				{
					const size_t colon = d.link.find(':');
					const std::string linkWorld = colon == std::string::npos ? std::string() : d.link.substr(0, colon);
					// v1.0.149 : une tour peut porter un portail (arche de la Tour Carrée vers la Lune).
					if ((d.kind != "portail" && d.kind != "tour") || colon == std::string::npos || colon + 1 >= d.link.size()
						|| !engine::world::cells::CellMapFromWorldId(linkWorld) || linkWorld == out.worldId)
					{
						err = "master: link invalide pour POI '" + d.id + "' (attendu : portail ou tour, \"<autre monde>:<id>\")"; return false;
					}
				}
				// v1.0.149 — rayon et conditions d'un portail relié (docs/world/PORTAILS.md).
				d.portalRadiusM = std::clamp(GetNum(p, "portal_radius_m", 6.0), 1.0, 12.0);
				d.freeFactions = GetStrArray(p, "free_factions");
				d.requiredQuests = GetStrArray(p, "requires_quests");
				d.deniedMessage = GetStr(p, "denied_message");
				if (d.link.empty() && (!d.freeFactions.empty() || !d.requiredQuests.empty()))
				{
					err = "master: conditions de portail sans link pour POI '" + d.id + "'"; return false;
				}
				// Lieu secret (v1.0.110) : caché de places.json ; un portail relié ne peut
				// pas l'être (le shard et le client doivent connaître ses deux extrémités).
				d.secret = GetBool(p, "secret", false);
				if (d.secret && !d.link.empty()) { err = "master: le portail '" + d.id + "' ne peut pas etre secret"; return false; }
				out.pois.push_back(std::move(d));
			}
		}

		// --- PNJ statiques déclarés à la main ---
		if (const JsonValue* is = FindObjectMember(root, "interactables"); is && is->type == JsonType::Array)
		{
			for (const JsonValue& i : is->arrayValue)
			{
				InteractableDef d;
				d.cityId = GetStr(i, "city");
				d.x = GetNum(i, "x", 0.0); d.z = GetNum(i, "z", 0.0);
				d.radius = GetNum(i, "radius", 1.5); d.npc = GetBool(i, "npc", true);
				d.label = GetStr(i, "label"); d.role = GetStr(i, "role"); d.message = GetStr(i, "message");
				d.mesh = GetStr(i, "mesh"); d.scale = GetNum(i, "scale", 1.0);
				d.rotXDeg = GetNum(i, "rot_x_deg", 0.0); d.yawDeg = GetNum(i, "yaw_deg", 0.0);
				d.dialogueId = GetStr(i, "dialogue_id"); d.npcTargetId = GetStr(i, "npc_target_id");
				d.dialogueLines = GetStrArray(i, "dialogue");
				if (d.label.empty()) { err = "master: interactable sans label"; return false; }
				if (!d.cityId.empty() && !ids.count(d.cityId)) { err = "master: interactable ancre sur ville inconnue '" + d.cityId + "'"; return false; }
				out.interactables.push_back(std::move(d));
			}
		}

		// --- lacs manuels ---
		if (const JsonValue* el = FindObjectMember(root, "extra_lakes"); el && el->type == JsonType::Array)
		{
			for (const JsonValue& l : el->arrayValue)
			{
				ExtraLakeDef d;
				d.id = GetStr(l, "id"); d.cityId = GetStr(l, "city");
				d.x = GetNum(l, "x", 0.0); d.z = GetNum(l, "z", 0.0);
				d.radiusM = GetNum(l, "radius_m", 20.0);
				if (d.id.empty() || d.radiusM < 4.0 || d.radiusM > 600.0) { err = "master: extra_lakes invalide '" + d.id + "'"; return false; }
				if (!d.cityId.empty() && !ids.count(d.cityId)) { err = "master: extra_lakes ancre sur ville inconnue '" + d.cityId + "'"; return false; }
				out.extraLakes.push_back(std::move(d));
			}
		}

		// --- cours d'eau tracés à la main ---
		if (const JsonValue* rc = FindObjectMember(root, "river_courses"); rc && rc->type == JsonType::Array)
		{
			std::set<std::string> courseIds;
			for (const JsonValue& v : rc->arrayValue)
			{
				RiverCourseDef d;
				d.id = GetStr(v, "id"); d.name = GetStr(v, "name", d.id);
				d.cells = GetStrArray(v, "cells");
				d.widthM = GetNum(v, "width_m", 32.0);
				d.islandCity = GetStr(v, "island_city");
				d.toSea = GetBool(v, "to_sea", true); // v1.0.129
				d.loreId = GetStr(v, "lore_id");
				if (d.id.empty() || !courseIds.insert(d.id).second || d.cells.size() < 2 || d.widthM < 6.0 || d.widthM > 200.0)
				{
					err = "master: river_courses invalide '" + d.id + "'"; return false;
				}
				for (const std::string& cell : d.cells)
				{
					int n = 0, e = 0;
					if (!ParseCellId(cell, n, e)) { err = "master: river_courses '" + d.id + "' : cellule invalide " + cell; return false; }
					const int r = s.northN - n, c = e - s.westE;
					if (r < 0 || c < 0 || r >= static_cast<int>(out.gridRows.size()) || c >= s.gridCols) { err = "master: river_courses '" + d.id + "' : " + cell + " hors grille"; return false; }
					const char code = out.gridRows[static_cast<size_t>(r)][static_cast<size_t>(c)];
					// Toutes les cases ont un code « rivière » ou « lac » (v1.0.129 : un cours peut
					// relier deux lacs), sauf la dernière qui peut être l'embouchure (côte, plage ou
					// mer) et la première, source, qui peut être n'importe quelle terre (cascade en
					// montagne, v1.0.129).
					const bool last = &cell == &d.cells.back(), first = &cell == &d.cells.front();
					const bool mouth = last && (code == ',' || code == '_' || code == '-' || code == ' ');
					const bool water = code == 'r' || code == 'R' || code == '&' || code == 'L' || code == 'l' || code == 'p';
					const bool source = first && code != ' ' && code != '-' && code != ',' && code != '_';
					if (!water && !mouth && !source) { err = "master: river_courses '" + d.id + "' : " + cell + " sans code riviere dans la grille"; return false; }
					if (!d.cellNE.empty() && (std::abs(n - d.cellNE.back().first) > 1 || std::abs(e - d.cellNE.back().second) > 1 || (n == d.cellNE.back().first && e == d.cellNE.back().second)))
					{
						err = "master: river_courses '" + d.id + "' : " + cell + " non voisine de la case precedente"; return false;
					}
					d.cellNE.push_back({ n, e });
				}
				// v1.0.144 — élargissements locaux du lit (Feyhin Lokcthat, BD-T2 p.7) : point (m depuis
				// le centre d'une case du cours), largeur 1 à 6 fois celle du cours, sur 40 à 600 m.
				if (const JsonValue* wl = FindObjectMember(v, "widenings"); wl && wl->type == JsonType::Array)
					for (const JsonValue& q : wl->arrayValue)
					{
						RiverCourseDef::Widening wd;
						const std::string cell = GetStr(q, "cell");
						int n = 0, e = 0;
						const bool inCourse = ParseCellId(cell, n, e) && std::find(d.cells.begin(), d.cells.end(), cell) != d.cells.end();
						const double x = GetNum(q, "x_m", 0.0), z = GetNum(q, "z_m", 0.0);
						wd.widthM = GetNum(q, "width_m", 0.0);
						wd.lengthM = GetNum(q, "length_m", 0.0);
						wd.valleyM = GetNum(q, "valley_m", 0.0);
						wd.floorY = GetNum(q, "floor_y_m", 0.0);
						wd.islet = GetBool(q, "islet", false); // playtest FEY-08 : îlot rocheux en aval du pont
						if (!inCourse || std::fabs(x) > 4500.0 || std::fabs(z) > 4500.0 || wd.widthM < d.widthM || wd.widthM > 6.0 * d.widthM
							|| wd.lengthM < 40.0 || wd.lengthM > 600.0 || wd.valleyM < 0.0 || wd.valleyM > 600.0
							|| (wd.valleyM > 0.0 && wd.floorY < out.scale.seaLevelM + 1.0))
						{
							err = "master: river_courses '" + d.id + "' : elargissement invalide (case du cours, position dans la case, largeur 1 a 6 fois le cours, longueur 40 a 600 m, plaine 0 a 600 m au-dessus de la mer)"; return false;
						}
						const engine::world::cells::CellPoint ctr = engine::world::cells::CellCenter({ n, e });
						wd.center = { ctr.x + x, ctr.z + z };
						d.widenings.push_back(wd);
					}
				if (!d.islandCity.empty())
				{
					const auto it = std::find_if(out.cities.begin(), out.cities.end(), [&](const CityDef& c) { return c.id == d.islandCity; });
					if (it == out.cities.end() || std::find(d.cells.begin(), d.cells.end(), it->cell) == d.cells.end())
					{
						err = "master: river_courses '" + d.id + "' : island_city inconnue ou hors du cours '" + d.islandCity + "'"; return false;
					}
				}
				out.riverCourses.push_back(std::move(d));
			}
		}

		// --- reliefs locaux (v1.0.72) : colline sous une ville perchée, crevasse en cul-de-sac ;
		//     massif sans ville (v1.0.77) ancré sur une case ---
		if (const JsonValue* rl = FindObjectMember(root, "reliefs"); rl && rl->type == JsonType::Array)
		{
			std::set<std::string> reliefIds, anchored;
			for (const JsonValue& v : rl->arrayValue)
			{
				ReliefDef d;
				d.id = GetStr(v, "id"); d.type = GetStr(v, "type"); d.cityId = GetStr(v, "city");
				d.heightM = GetNum(v, "height_m", 0.0);
				d.topRadiusM = GetNum(v, "top_radius_m", 0.0);
				d.footRadiusM = GetNum(v, "foot_radius_m", 0.0);
				d.halfWidthM = GetNum(v, "half_width_m", 0.0);
				d.wallM = GetNum(v, "wall_m", 0.0);
				d.backM = GetNum(v, "back_m", 0.0);
				d.openToward = GetStr(v, "open_toward");
				d.mine = GetStr(v, "mine");
				d.depthM = GetNum(v, "depth_m", 0.0);
				d.floorRadiusM = GetNum(v, "floor_radius_m", 0.0);
				d.galleryHalfWidthM = GetNum(v, "gallery_half_width_m", 0.0);
				d.galleryWallM = GetNum(v, "gallery_wall_m", 0.0);
				// Massif (v1.0.77) : ancré sur une case (`cell`), sans ville ; jusqu'à
				// 600 m de haut et 7 km de rayon (il déborde sur les cases voisines :
				// MacroHeight est une fonction de la position, le raccord reste exact).
				if (d.type == "massif")
				{
					d.cell = GetStr(v, "cell");
					d.offsetXM = GetNum(v, "offset_x_m", 0.0);
					d.offsetZM = GetNum(v, "offset_z_m", 0.0);
					if (d.id.empty() || !reliefIds.insert(d.id).second || !d.cityId.empty() || !ParseCellId(d.cell, d.n, d.e))
					{
						err = "master: relief invalide '" + d.id + "' (id unique, massif : case valide, pas de ville)"; return false;
					}
					const engine::world::cells::CellPoint c0 = engine::world::cells::CellCenter({ d.n, d.e });
					d.center = { c0.x + d.offsetXM, c0.z + d.offsetZM };
					d.noiseSeed = HashString(d.id.c_str());
					d.phase = static_cast<double>(d.noiseSeed % 6283ull) / 1000.0;
					if (!(d.heightM > 0.0 && d.heightM <= 600.0 && d.footRadiusM >= 1500.0 && d.footRadiusM <= 7000.0
						&& std::fabs(d.offsetXM) <= 4000.0 && std::fabs(d.offsetZM) <= 4000.0))
					{
						err = "master: relief '" + d.id + "' : dimensions invalides"; return false;
					}
					out.reliefs.push_back(std::move(d));
					continue;
				}
				// Playtest NPK-01 (21/12/2026, décision du propriétaire) — Mont des Neuf Pics (BD) :
				// île hérissée de neuf pics noirs au milieu d'un lac, monolithe au centre, pont à
				// arches depuis la rive ; ancré sur une case (`cell`, offset_x_m / offset_z_m), sans
				// ville. topRadiusM = rayon de l'île (`island_radius_m`), footRadiusM = rayon du lac
				// (`lake_radius_m`), heightM = sommet du plus haut pic, dir = direction du pont
				// (`bridge_deg`, atan2(z, x) en degrés). Sculpté dans sa cellule (Landmarks.cpp
				// BuildNeufPics) : aucune élévation macro.
				if (d.type == "neuf_pics")
				{
					d.cell = GetStr(v, "cell");
					d.offsetXM = GetNum(v, "offset_x_m", 0.0);
					d.offsetZM = GetNum(v, "offset_z_m", 0.0);
					d.topRadiusM = GetNum(v, "island_radius_m", 0.0);
					d.footRadiusM = GetNum(v, "lake_radius_m", 0.0);
					const double bd = GetNum(v, "bridge_deg", 0.0) * 3.14159265358979323846 / 180.0;
					d.dir = { std::cos(bd), std::sin(bd) };
					if (d.id.empty() || !reliefIds.insert(d.id).second || !d.cityId.empty() || !ParseCellId(d.cell, d.n, d.e))
					{
						err = "master: relief invalide '" + d.id + "' (id unique, neuf_pics : case valide, pas de ville)"; return false;
					}
					const engine::world::cells::CellPoint c0 = engine::world::cells::CellCenter({ d.n, d.e });
					d.center = { c0.x + d.offsetXM, c0.z + d.offsetZM };
					d.noiseSeed = HashString(d.id.c_str());
					if (!(d.heightM >= 50.0 && d.heightM <= 200.0 && d.topRadiusM >= 80.0 && d.topRadiusM <= 300.0
						&& d.footRadiusM >= d.topRadiusM + 120.0 && d.footRadiusM <= 600.0
						&& std::fabs(d.offsetXM) + d.footRadiusM + 200.0 <= 5000.0 && std::fabs(d.offsetZM) + d.footRadiusM + 200.0 <= 5000.0))
					{
						err = "master: relief '" + d.id + "' : neuf_pics invalide (hauteur 50-200 m, ile 80-300 m, lac >= ile + 120 m et <= 600 m, dans la case)"; return false;
					}
					out.reliefs.push_back(std::move(d));
					continue;
				}
				// Falaise (v1.0.120) : côte en falaise de craie sur une liste de cases, sans
				// ville ; grilles de distance à la mer calculées à la première demande.
				if (d.type == "falaise")
				{
					d.beachM = GetNum(v, "beach_m", 30.0);
					d.fadeM = GetNum(v, "fade_m", 1500.0);
					bool cellsOk = true;
					std::set<std::string> seen;
					for (const std::string& c : GetStrArray(v, "cells"))
					{
						int cn = 0, ce = 0;
						cellsOk = cellsOk && ParseCellId(c, cn, ce) && seen.insert(c).second;
						d.cells.emplace_back(cn, ce);
					}
					if (d.id.empty() || !reliefIds.insert(d.id).second || !d.cityId.empty() || d.cells.empty() || !cellsOk)
					{
						err = "master: relief invalide '" + d.id + "' (id unique, falaise : cases valides et distinctes, pas de ville)"; return false;
					}
					if (!(d.heightM >= 20.0 && d.heightM <= 200.0 && d.beachM >= 0.0 && d.beachM <= 200.0
						&& d.wallM >= 8.0 && d.wallM <= 100.0 && d.fadeM >= 300.0 && d.fadeM <= 4000.0))
					{
						err = "master: relief '" + d.id + "' : dimensions de falaise invalides"; return false;
					}
					// Le rivage réel (côte déformée par le bruit) tombe souvent dans la case
					// côtière voisine (code ',' ou '_') : elle porte la falaise elle aussi.
					{
						std::set<std::pair<int, int>> have(d.cells.begin(), d.cells.end());
						const size_t listed = d.cells.size();
						for (size_t k = 0; k < listed; ++k)
							for (int dn = -1; dn <= 1; ++dn)
								for (int de = -1; de <= 1; ++de)
								{
									const std::pair<int, int> nb{ d.cells[k].first + dn, d.cells[k].second + de };
									const char code = LoreCode(out, nb.first, nb.second);
									if ((code == ',' || code == '_') && have.insert(nb).second) d.cells.push_back(nb);
								}
					}
					d.n = d.cells.front().first; d.e = d.cells.front().second;
					const engine::world::cells::CellPoint c0 = engine::world::cells::CellCenter({ d.n, d.e });
					d.center = { c0.x, c0.z };
					d.noiseSeed = HashString(d.id.c_str());
					d.falaise = std::make_shared<FalaiseCache>();
					out.reliefs.push_back(std::move(d));
					continue;
				}
				const auto city = std::find_if(out.cities.begin(), out.cities.end(), [&](const CityDef& c) { return c.id == d.cityId; });
				if (d.id.empty() || !reliefIds.insert(d.id).second || city == out.cities.end() || !anchored.insert(d.cityId).second)
				{
					err = "master: relief invalide '" + d.id + "' (id unique, ville connue, un relief par ville)"; return false;
				}
				// Le relief est dessiné au centre de la case de sa ville : une ville perchée
				// ou au fond d'une crevasse ne peut pas être déplacée à la main (v1.0.95).
				// Gouffre (v1.0.107) : il SUIT la ville (position manuelle admise).
				// Acropole (v1.0.140) et pic (v1.0.143) aussi : le relief suit la ville.
				if (city->hasPosition && d.type != "gouffre" && d.type != "acropole" && d.type != "pic")
				{
					err = "master: ville '" + d.cityId + "' ancree sur le relief '" + d.id + "' : position manuelle interdite"; return false;
				}
				d.n = city->n; d.e = city->e;
				const engine::world::cells::CellPoint ctr = engine::world::cells::CellCenter({ d.n, d.e });
				d.center = { ctr.x, ctr.z };
				// Acropole (v1.0.140, ville en gradins : Lhynn) : butte en terrasses autour d'un
				// sommet décalé de offset_x_m / offset_z_m depuis la ville (position manuelle
				// admise : le relief SUIT la ville), escalier monumental du sommet à la
				// grand-place. Forme recopiée dans la ville (CityDef::acropole).
				if (d.type == "acropole")
				{
					AcropoleShape& a = d.acropole;
					d.offsetXM = GetNum(v, "offset_x_m", 0.0);
					d.offsetZM = GetNum(v, "offset_z_m", 0.0);
					const Vec2 cityC{ ctr.x + (city->hasPosition ? city->positionXM : 0.0), ctr.z + (city->hasPosition ? city->positionZM : 0.0) };
					const double off = std::hypot(d.offsetXM, d.offsetZM);
					a.enabled = true;
					a.summit = { cityC.x + d.offsetXM, cityC.z + d.offsetZM };
					a.heightM = d.heightM;
					a.topRadiusM = d.topRadiusM;
					a.terraceM = GetNum(v, "terrace_m", 0.0);
					a.bankM = GetNum(v, "bank_m", 0.0);
					a.terraces = static_cast<int>(GetNum(v, "terraces", 0.0));
					a.stairHalfWidthM = GetNum(v, "stair_half_width_m", 0.0);
					a.stairBottomM = GetNum(v, "stair_bottom_m", 0.0);
					a.backFactor = GetNum(v, "back_factor", 1.0);
					a.cityRadiusM = GetNum(v, "city_radius_m", 0.0); // v1.0.144 (0 = rayon du genre)
					a.backTown = GetBool(v, "back_town", false);     // v1.0.144 : ville basse au pied du revers
					a.streetStairs = GetStr(v, "stair_style") == "rue"; // v1.0.144 : escalier de rue (Feyhin)
					a.riverClearanceM = GetNum(v, "river_clearance_m", 0.0); // FEY-09 : boucle de la rivière gardée
					if (off > 1e-6) a.stairDir = { -d.offsetXM / off, -d.offsetZM / off };
					d.center = a.summit;
					// Playtest FEY-12 (22/12/2026) : ville en plateau (clé `plateau`) : plateau plat de la
					// ville entière (rayon de ville + 6 m, centre de la ville), bord en pente de bank_m ;
					// height_m = surélévation du plateau ; sommet = repère des monuments seulement.
					a.plateau = GetBool(v, "plateau", false);
					a.plateauCenter = cityC;
					if (a.plateau)
					{
						const bool plateauOk = a.heightM >= 0.0 && a.heightM <= 60.0 && a.bankM >= 30.0 && a.bankM <= 120.0
							&& a.cityRadiusM >= 60.0 && a.cityRadiusM <= 340.0 && a.topRadiusM >= 20.0 && a.topRadiusM <= 120.0
							&& off >= 1.0 && off + a.topRadiusM <= a.PlateauRadiusM() && a.backFactor == 1.0 && !a.backTown
							&& (a.riverClearanceM == 0.0 || (a.riverClearanceM >= a.FootRadiusM() && a.riverClearanceM <= 2000.0))
							&& std::fabs(cityC.x - ctr.x) + a.FootRadiusM() <= 4700.0 && std::fabs(cityC.z - ctr.z) + a.FootRadiusM() <= 4700.0;
						if (!plateauOk)
						{
							err = "master: relief '" + d.id + "' : plateau invalide (surelevation 0 a 60 m, bord 30 a 120 m, rayon de ville 60 a 340 m, sommet des monuments sur le plateau, revers 1, sans ville basse, plateau dans la case)"; return false;
						}
						d.footRadiusM = a.FootRadiusM();
						city->acropole = a;
						out.reliefs.push_back(std::move(d));
						continue;
					}
					// Talus praticables (pente ≤ 40° : bank ≥ 1,19 × hauteur d'un gradin), sommet dans
					// la ville, escalier qui part du bord de la plateforme et atteint le niveau de la
					// grand-place avant son pied ; toute la butte dans la case.
					const double stepH = a.terraces > 0 ? a.heightM / a.terraces : 0.0;
					const bool shapeOk = a.heightM >= 20.0 && a.heightM <= 200.0 && a.terraces >= 2 && a.terraces <= 8
						&& a.topRadiusM >= 20.0 && a.topRadiusM <= 120.0 && a.terraceM >= 15.0 && a.terraceM <= 80.0
						&& a.bankM >= 1.19 * stepH && a.bankM <= 80.0 && a.backFactor >= 1.0 && a.backFactor <= 3.0 && a.stairHalfWidthM >= 3.0 && a.stairHalfWidthM <= 10.0
						&& (a.cityRadiusM == 0.0 || (a.cityRadiusM >= 60.0 && a.cityRadiusM <= 340.0))
						&& (a.riverClearanceM == 0.0 || (a.riverClearanceM >= a.FootRadiusM() && a.riverClearanceM <= 2000.0))
						&& off >= a.topRadiusM + 10.0 && off <= 400.0
						&& a.stairBottomM >= a.topRadiusM + 5.0 && a.stairBottomM <= off
						&& a.heightM - 0.6 * (a.stairBottomM - a.topRadiusM) <= AcropoleTerrace(a, a.stairBottomM) + 1e-6
						&& std::fabs(a.summit.x - ctr.x) + a.FootRadiusM() <= 4700.0 && std::fabs(a.summit.z - ctr.z) + a.FootRadiusM() <= 4700.0;
					if (!shapeOk)
					{
						err = "master: relief '" + d.id + "' : acropole invalide (hauteur, gradins, talus <= 40 deg, revers 1 a 3, sommet, escalier jusqu'a la grand-place, butte dans la case, rayon de ville 60 a 340 m)"; return false;
					}
					d.footRadiusM = a.FootRadiusM();
					city->acropole = a;
					out.reliefs.push_back(std::move(d));
					continue;
				}
				// Pic (v1.0.143, ville-tour : Magistrya, BD-T2 p.19-27 : aiguille de
				// bâtiments empilés et cages d'escalier, TowerShape). Le pic suit la ville (position
				// manuelle admise) ; il n'entre pas dans le relief macro : il est sculpté dans la
				// heightmap de sa cellule par BuildTowerCity. La ville doit avoir la mise en page
				// « ville_tour ».
				if (d.type == "pic")
				{
					TowerShape& t = d.tower;
					t.enabled = true;
					t.center = { ctr.x + (city->hasPosition ? city->positionXM : 0.0), ctr.z + (city->hasPosition ? city->positionZM : 0.0) };
					t.heightM = d.heightM;
					t.topRadiusM = d.topRadiusM;
					t.baseRadiusM = GetNum(v, "base_radius_m", 0.0);
					t.tierTargetM = GetNum(v, "tier_m", 0.0);
					t.shaftM = GetNum(v, "shaft_m", 0.0);
					t.shaftsLow = static_cast<int>(GetNum(v, "shafts_low", 0.0));
					t.shaftsHigh = static_cast<int>(GetNum(v, "shafts_high", 0.0));
					t.splitM = GetNum(v, "split_m", 0.0);
					t.socleM = GetNum(v, "socle_m", 0.0);
					t.lakeRadiusM = GetNum(v, "lake_radius_m", 0.0);
					t.entryRad = GetNum(v, "entry_deg", 0.0) * 3.14159265358979323846 / 180.0;
					d.center = t.center;
					// Formes admises : aiguille (rayon du sommet au moins 24 m pour le palais, base
					// plus large), niveaux de 8 à 16 m, cages de 3,8 à 6 m (deux volées côte à côte),
					// cages hautes diviseur des basses, assez de façade entre deux cages au sommet,
					// coupure entre les deux, lac plus large que le socle (ponton d'au moins 100 m au-delà du
					// débarcadère, MAG-06),
					// tout dans la case.
					const double pi = 3.14159265358979323846;
					const bool countsOk = t.shaftsLow >= 4 && t.shaftsLow <= 48 && t.shaftsHigh >= 2
						&& t.shaftsHigh <= t.shaftsLow && t.shaftsLow % t.shaftsHigh == 0;
					const bool shapeOk = countsOk && t.heightM >= 100.0 && t.heightM <= 900.0
						&& t.topRadiusM >= 24.0 && t.topRadiusM <= 80.0
						&& t.baseRadiusM >= t.topRadiusM + 20.0 && t.baseRadiusM <= 400.0
						&& t.tierTargetM >= 8.0 && t.tierTargetM <= 16.0
						&& t.shaftM >= 3.8 && t.shaftM <= 6.0
						&& 2.0 * pi * t.topRadiusM / t.shaftsHigh >= t.shaftM + 6.0
						&& t.splitM > t.tierTargetM && t.splitM < t.heightM - t.tierTargetM
						&& t.socleM >= 4.0 && t.socleM <= 80.0
						&& t.lakeRadiusM >= t.SocleR() + kTowerLandingDeckM + 100.0 && t.lakeRadiusM <= 2000.0
						&& std::fabs(t.center.x - ctr.x) + t.lakeRadiusM * 1.1 + kTowerRoadReachM <= 4700.0
						&& std::fabs(t.center.z - ctr.z) + t.lakeRadiusM * 1.1 + kTowerRoadReachM <= 4700.0;
					if (!shapeOk)
					{
						err = "master: relief '" + d.id + "' : pic invalide (hauteur, rayons, niveaux, cages basses/hautes, coupure, socle, lac, tout dans la case)"; return false;
					}
					d.footRadiusM = t.SocleR();
					city->tower = t;
					out.reliefs.push_back(std::move(d));
					continue;
				}
				if (d.type == "gouffre")
				{
					// Fosse creusée sous la ville ; la galerie est relue en positions globales.
					if (city->hasPosition) d.center = { ctr.x + city->positionXM, ctr.z + city->positionZM };
					d.noiseSeed = HashString(d.id.c_str());
					d.phase = static_cast<double>(d.noiseSeed % 6283ull) / 1000.0;
					const JsonValue* gal = FindObjectMember(v, "gallery");
					bool galOk = gal && gal->type == JsonType::Array && gal->arrayValue.size() >= 2 && gal->arrayValue.size() <= 32;
					if (galOk)
						for (const JsonValue& q : gal->arrayValue)
						{
							const JsonValue* qx = FindObjectMember(q, "x_m");
							const JsonValue* qz = FindObjectMember(q, "z_m");
							if (!qx || !qz || qx->type != JsonType::Number || qz->type != JsonType::Number) { galOk = false; break; }
							d.gallery.push_back({ d.center.x + qx->numberValue, d.center.z + qz->numberValue });
						}
					double reach = d.floorRadiusM * 1.13 + d.wallM;
					double total = 0.0;
					if (galOk)
					{
						d.galleryAlong.push_back(0.0);
						for (size_t k = 1; k < d.gallery.size(); ++k)
						{
							const double seg = std::hypot(d.gallery[k].x - d.gallery[k - 1].x, d.gallery[k].z - d.gallery[k - 1].z);
							galOk = galOk && seg >= 20.0;
							total += seg;
							d.galleryAlong.push_back(total);
						}
						for (const Vec2& q : d.gallery)
							reach = std::max(reach, std::hypot(q.x - d.center.x, q.z - d.center.z) + d.galleryHalfWidthM + d.galleryWallM);
						// Le fond de la galerie part du fond plat du gouffre.
						galOk = galOk && std::hypot(d.gallery.front().x - d.center.x, d.gallery.front().z - d.center.z) < d.floorRadiusM * 0.85;
					}
					d.footRadiusM = reach + 5.0; // boîte englobante (m) autour du centre
					const bool inCell = std::fabs(d.center.x - ctr.x) + d.footRadiusM <= 4700.0 && std::fabs(d.center.z - ctr.z) + d.footRadiusM <= 4700.0;
					if (!(galOk && inCell && d.depthM >= 40.0 && d.depthM <= 200.0 && d.floorRadiusM >= 150.0 && d.floorRadiusM <= 600.0
						&& d.wallM >= 15.0 && d.wallM <= 150.0 && d.galleryHalfWidthM >= 3.0 && d.galleryHalfWidthM <= 12.0
						&& d.galleryWallM >= 3.0 && d.galleryWallM <= 30.0))
					{
						err = "master: relief '" + d.id + "' : gouffre invalide (dimensions, galerie d'au moins 2 points partant du fond, tout dans la case)"; return false;
					}
					out.reliefs.push_back(std::move(d));
					continue;
				}
				// Tout le relief (pied, parois) reste dans la case : raccord inutile.
				bool shapeOk = d.heightM > 0.0 && d.heightM <= 400.0;
				if (d.type == "colline")
					shapeOk = shapeOk && d.topRadiusM > 0.0 && d.footRadiusM > d.topRadiusM + 100.0 && d.footRadiusM <= 4000.0;
				else if (d.type == "crevasse")
				{
					int on = 0, oe = 0;
					shapeOk = shapeOk && d.halfWidthM >= 60.0 && d.wallM >= 10.0 && d.backM >= 0.0
						&& d.footRadiusM > d.backM + d.halfWidthM + d.wallM
						&& d.footRadiusM * 1.16 + std::max(d.wallM, 0.4 * d.footRadiusM) <= 4000.0
						&& ParseCellId(d.openToward, on, oe) && (on != d.n || oe != d.e);
					if (shapeOk)
					{
						const engine::world::cells::CellPoint o = engine::world::cells::CellCenter({ on, oe });
						const double l = std::hypot(o.x - ctr.x, o.z - ctr.z);
						d.dir = { (o.x - ctr.x) / l, (o.z - ctr.z) / l };
					}
				}
				else
					shapeOk = false;
				if (!shapeOk) { err = "master: relief '" + d.id + "' : type ou dimensions invalides"; return false; }
				out.reliefs.push_back(std::move(d));
			}
			// Gouffres (v1.0.107) : altitude ABSOLUE du fond et de l'entrée, relevées sur
			// le relief SANS les gouffres (fonction pure du master : même valeur pour
			// toutes les cellules, raccord exact). Fond = point le plus bas du pourtour
			// (64 directions, à floor_radius_m × 1,13 + wall_m + 100 m) − depth_m : les
			// parois ont au moins depth_m partout.
			// v1.0.130 — abords calmes (voir WorldMaster::calmZones), avant tout relevé d'altitude.
			for (const ReliefDef& r : out.reliefs)
				if (r.type == "gouffre" || r.type == "crevasse" || r.type == "colline")
					out.calmZones.push_back({ r.center, std::max({ r.footRadiusM, r.floorRadiusM * 3.0, 1500.0 }) });
			// v1.0.143 : lac de la ville-tour et ses rives (pas de source de ruisseau).
			for (const ReliefDef& r : out.reliefs)
				if (r.type == "pic") out.calmZones.push_back({ r.center, r.tower.lakeRadiusM * 1.1 + kTowerRoadReachM });
			// NPK-01 : le lac des Neuf Pics et ses rives restent intacts (ni petit lieu ni source).
			for (const ReliefDef& r : out.reliefs)
				if (r.type == "neuf_pics") out.calmZones.push_back({ r.center, r.footRadiusM * 1.2 + 150.0 });
			// v1.0.143 : mise en page « ville_tour » <=> relief `pic` ancré sur la ville.
			for (const CityDef& c : out.cities)
				if ((c.layout == "ville_tour") != c.tower.enabled)
				{
					err = "master: ville '" + c.id + "' : la mise en page ville_tour exige un relief pic (et inversement)"; return false;
				}
			for (const ReliefDef& r : out.reliefs)
				if (r.type == "gouffre")
				{
					out.roadBlocks.push_back({ r.center, r.footRadiusM + 125.0 });
					if (!r.gallery.empty()) out.roadBlocks.push_back({ r.gallery.back(), 550.0 });
				}
			WorldMaster plain;
			bool plainReady = false;
			for (ReliefDef& d : out.reliefs)
			{
				if (d.type != "gouffre") continue;
				if (!plainReady)
				{
					plain.worldId = out.worldId; plain.cellMap = out.cellMap; plain.seed = out.seed;
					plain.scale = out.scale; plain.gridRows = out.gridRows; plain.legend = out.legend; plain.calmZones = out.calmZones; plain.roadBlocks = out.roadBlocks;
					for (const ReliefDef& r : out.reliefs)
						if (r.type != "gouffre") plain.reliefs.push_back(r);
					plainReady = true;
				}
				const double rim = d.floorRadiusM * 1.13 + d.wallM + 100.0;
				double lowest = 1e18;
				for (int k = 0; k < 64; ++k)
				{
					const double a = k * 6.283185307179586 / 64.0;
					lowest = std::min(lowest, MacroHeight(plain, d.center.x + std::cos(a) * rim, d.center.z + std::sin(a) * rim));
				}
				d.floorY = lowest - d.depthM;
				d.entranceY = MacroHeight(plain, d.gallery.back().x, d.gallery.back().z);
				// Sortie du fond : premier point (pas de 2 m) de la galerie au-delà du fond
				// lobé et de ses parois ; avant, le sol de la galerie reste au niveau du fond
				// (pas de marche à l'embouchure).
				d.galleryExitM = d.galleryAlong.back();
				for (double a = 0.0; a <= d.galleryAlong.back(); a += 2.0)
				{
					size_t k = 0;
					while (k + 2 < d.gallery.size() && d.galleryAlong[k + 1] < a) ++k;
					const double seg = d.galleryAlong[k + 1] - d.galleryAlong[k];
					const Vec2 p = d.gallery[k] + (d.gallery[k + 1] - d.gallery[k]) * ((a - d.galleryAlong[k]) / seg);
					const double dx = p.x - d.center.x, dz = p.z - d.center.z;
					if (std::hypot(dx, dz) > GouffreFloorRadiusAt(d, std::atan2(dz, dx)) + d.wallM) { d.galleryExitM = a; break; }
				}
				// Galerie praticable : elle monte (au moins 10 m) avec une pente moyenne
				// d'escalier taillé (≤ 30 %) ; le fond reste au-dessus de la mer.
				const double rise = d.entranceY - d.floorY, run = d.galleryAlong.back() - d.galleryExitM;
				if (rise < 10.0 || run < 50.0 || rise > 0.30 * run || d.floorY < out.scale.seaLevelM + 10.0)
				{
					err = "master: relief '" + d.id + "' : galerie du gouffre trop raide ou fond trop bas (denivele " + std::to_string(rise) + " m sur "
						+ std::to_string(run) + " m)"; return false;
				}
			}
		}

		// --- lignes maritimes (v1.0.124, tools/lore/sync_sea_lines.py) ---
		if (const JsonValue* sl = FindObjectMember(root, "sea_lines"); sl && sl->type == JsonType::Array)
		{
			std::set<std::string> lineIds;
			for (const JsonValue& v : sl->arrayValue)
			{
				SeaLineDef d;
				d.id = GetStr(v, "id"); d.name = GetStr(v, "name", d.id);
				d.loop = GetBool(v, "loop", false);
				d.priceGoldPerLeg = static_cast<int>(GetNum(v, "price_gold_per_leg", 10.0));
				d.boats = static_cast<int>(GetNum(v, "boats", 2.0));             // v1.0.125
				d.stopSeconds = static_cast<int>(GetNum(v, "stop_seconds", 30.0)); // v1.0.125
				if (const JsonValue* st = FindObjectMember(v, "stops"); st && st->type == JsonType::Array)
					for (const JsonValue& s2 : st->arrayValue)
					{
						SeaLineStopDef stop;
						stop.cityId = GetStr(s2, "city"); stop.cell = GetStr(s2, "cell");
						if (!ParseCellId(stop.cell, stop.n, stop.e) || !ids.count(stop.cityId))
						{
							err = "master: sea_lines '" + d.id + "' : escale invalide (" + stop.cityId + ", " + stop.cell + ")"; return false;
						}
						d.stops.push_back(std::move(stop));
					}
				if (d.id.empty() || !lineIds.insert(d.id).second || d.stops.size() < 2 || d.priceGoldPerLeg < 0
					|| d.boats < 1 || d.boats > 4 || d.stopSeconds < 10 || d.stopSeconds > 300)
				{
					err = "master: sea_lines invalide '" + d.id + "' (id unique, 2 escales au moins, prix >= 0, boats 1..4, stop_seconds 10..300)"; return false;
				}
				out.seaLines.push_back(std::move(d));
			}
		}

		// --- routes du lore (v1.0.105, tools/lore/sync_routes.py) ---
		if (const JsonValue* lr = FindObjectMember(root, "lore_roads"); lr && lr->type == JsonType::Array)
		{
			std::set<std::string> roadIds;
			for (const JsonValue& v : lr->arrayValue)
			{
				LoreRoadDef d;
				d.id = GetStr(v, "id"); d.type = GetStr(v, "type");
				d.fromId = GetStr(v, "from"); d.toId = GetStr(v, "to");
				d.waypoints = GetStrArray(v, "waypoints");
				if (d.id.empty() || !roadIds.insert(d.id).second || d.waypoints.size() < 2
					|| (d.type != "road" && d.type != "imperial_road" && d.type != "path"))
				{
					err = "master: lore_roads invalide '" + d.id + "' (id unique, type road|imperial_road|path, 2 cases au moins)"; return false;
				}
				// Extrémité : ville ou POI connus (vide = jonction ou case seule). Un lieu
				// secret (v1.0.110) n'est jamais extrémité : la route le révélerait sur la
				// carte (map_features.bin).
				for (const std::string* end : { &d.fromId, &d.toId })
				{
					if (!end->empty() && !ids.count(*end))
					{
						err = "master: lore_roads '" + d.id + "' : extremite inconnue '" + *end + "'"; return false;
					}
					bool secretEnd = false;
					for (const PoiDef& poi : out.pois) secretEnd = secretEnd || (poi.secret && poi.id == *end);
					for (const CityDef& c : out.cities) secretEnd = secretEnd || (c.secret && c.id == *end);
					if (secretEnd)
					{
						err = "master: lore_roads '" + d.id + "' : extremite secrete '" + *end + "'"; return false;
					}
				}
				for (const std::string& cell : d.waypoints)
				{
					int n = 0, e = 0;
					if (!ParseCellId(cell, n, e)) { err = "master: lore_roads '" + d.id + "' : cellule invalide " + cell; return false; }
					const int r = s.northN - n, c = e - s.westE;
					if (r < 0 || c < 0 || r >= static_cast<int>(out.gridRows.size()) || c >= s.gridCols)
					{
						err = "master: lore_roads '" + d.id + "' : " + cell + " hors grille"; return false;
					}
					d.cellNE.push_back({ n, e });
				}
				out.loreRoads.push_back(std::move(d));
			}
		}

		// --- imports ---
		if (const JsonValue* im = FindObjectMember(root, "imports"); im && im->type == JsonType::Object)
		{
			out.importZoneConfig = GetStr(*im, "zone_config");
			out.importScenery = GetStr(*im, "scenery");
			out.importBuildings = GetStr(*im, "buildings");
			out.importRespawn = GetStr(*im, "respawn_points");
			out.importSpawners = GetStr(*im, "spawners");
			out.importQuestPoi = GetStr(*im, "quest_poi");
			out.importAnchorCity = GetStr(*im, "anchor_city");
			if (!out.importAnchorCity.empty() && !ids.count(out.importAnchorCity))
			{
				err = "master: imports.anchor_city inconnue '" + out.importAnchorCity + "'"; return false;
			}
		}
		if (const JsonValue* zo = FindObjectMember(root, "zone_overrides"); zo && zo->type == JsonType::Object)
			out.zoneOverrides = *zo;
		else
			out.zoneOverrides.type = JsonType::Object;
		// --- cellules générées par défaut ---
		out.generatedCells = GetStrArray(root, "generated_cells");
		out.connectStartCities = GetBool(root, "connect_start_cities", false);
		out.passes = std::make_shared<PassField>(); // v1.0.130 : cols des routes du lore (calcul paresseux)
		out.corridorMarginM = std::clamp(GetNum(root, "corridor_margin_m", 300.0), 0.0, 4000.0);
		// --- cimetières (v1.0.111) : nombre fixe, cellules sans cimetière remplies ---
		if (const JsonValue* gv = FindObjectMember(root, "graveyards"); gv && gv->type == JsonType::Object)
		{
			const double target = GetNum(*gv, "target", 0.0);
			if (target < 0.0 || target > 100000.0 || target != std::floor(target)) { err = "master: graveyards.target invalide"; return false; }
			out.graveyardTarget = static_cast<int>(target);
			out.graveyardFillEmptyCells = GetBool(*gv, "fill_empty_cells", false);
			for (const std::string& id : GetStrArray(*gv, "without_graveyard"))
				if (id.empty() || !out.graveyardExcluded.insert(id).second)
				{
					err = "master: graveyards.without_graveyard vide ou duplique '" + id + "'"; return false;
				}
			// v1.0.121 : cellules « villages seulement » (pas de cimetière isolé ni de hameau).
			for (const std::string& id : GetStrArray(*gv, "village_only_cells"))
			{
				int n = 0, e = 0;
				if (!ParseCellId(id, n, e) || !out.graveyardVillageOnlyCells.insert({ n, e }).second)
				{
					err = "master: graveyards.village_only_cells invalide ou duplique '" + id + "'"; return false;
				}
			}
		}
		{
			std::set<std::string> seen;
			for (const std::string& c : out.generatedCells)
			{
				int n = 0, e = 0;
				if (!ParseCellId(c, n, e)) { err = "master: generated_cells invalide '" + c + "'"; return false; }
				if (!seen.insert(c).second) { err = "master: generated_cells duplique '" + c + "'"; return false; }
			}
		}
		// Chaque ville de départ doit être dans une cellule générée (sinon un
		// nouveau personnage apparaîtrait dans le vide).
		for (const CityDef& c : out.cities)
			if (!c.startFor.empty() && std::find(out.generatedCells.begin(), out.generatedCells.end(), c.cell) == out.generatedCells.end())
			{
				err = "master: la ville de depart '" + c.id + "' (" + c.cell + ") n'est pas dans generated_cells"; return false;
			}
		return true;
	}
}
