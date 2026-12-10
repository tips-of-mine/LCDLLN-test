#include "src/shardd/world/QuestRoutes.h"

#include "src/shared/platform/FileSystem.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <optional>

namespace engine::server
{
	namespace cells = engine::world::cells;

	namespace
	{
		/// Lit `<base>points[k]` (point_count au plus kMaxPoints). \return false si un point
		/// a une coordonnée invalide.
		bool ReadPoints(const engine::core::Config& c, const std::string& base, std::vector<QuestRoutePoint>& out)
		{
			const int64_t n = std::clamp<int64_t>(c.GetInt(base + "point_count", 0), 0, QuestRoutes::kMaxPoints);
			for (int64_t k = 0; k < n; ++k)
			{
				const std::string p = std::format("{}points[{}].", base, k);
				if (!c.Has(p + "x")) break;
				QuestRoutePoint pt;
				pt.x = c.GetDouble(p + "x", NAN);
				pt.y = c.GetDouble(p + "y", 0.0);
				pt.z = c.GetDouble(p + "z", NAN);
				if (!std::isfinite(pt.x) || !std::isfinite(pt.y) || !std::isfinite(pt.z))
					return false;
				out.push_back(pt);
			}
			return true;
		}
	}

	bool QuestRoutes::AddFromText(std::string_view json, std::string& outError)
	{
		engine::core::Config c;
		if (!c.LoadFromString(json)) { outError = "quest_routes: JSON invalide"; return false; }
		if (c.GetInt("schema_version", 0) != 1) { outError = "quest_routes: schema_version 1 attendu"; return false; }
		const std::string world = c.GetString("world", "");
		const std::optional<cells::CellMap> map = cells::CellMapFromWorldId(world);
		if (!map) { outError = "quest_routes: monde inconnu '" + world + "'"; return false; }

		const int64_t escortCount = std::clamp<int64_t>(c.GetInt("escort_count", 0), 0, kMaxPerFile);
		for (int64_t i = 0; i < escortCount; ++i)
		{
			const std::string b = std::format("escorts[{}].", i);
			if (!c.Has(b + "id")) break;
			QuestEscortDef e;
			e.id = c.GetString(b + "id", "");
			e.name = c.GetString(b + "name", e.id);
			e.map = *map;
			e.archetypeId = static_cast<uint32_t>(std::max<int64_t>(0, c.GetInt(b + "archetype", 0)));
			e.wagonArchetypeId = static_cast<uint32_t>(std::max<int64_t>(0, c.GetInt(b + "wagon_archetype", 0)));
			e.speedMetersPerSecond = static_cast<float>(std::clamp(c.GetDouble(b + "speed_mps", 1.8), 0.3, 8.0));
			if (!ReadPoints(c, b, e.points) || e.id.empty() || e.archetypeId == 0u || e.points.size() < 2u)
				continue;
			const int64_t ambushCount = std::clamp<int64_t>(c.GetInt(b + "ambush_count", 0), 0, kMaxAmbushes);
			for (int64_t k = 0; k < ambushCount; ++k)
			{
				const std::string a = std::format("{}ambushes[{}].", b, k);
				if (!c.Has(a + "archetype")) break;
				QuestAmbushDef amb;
				amb.atPoint = static_cast<uint32_t>(std::max<int64_t>(0, c.GetInt(a + "at_point", 0)));
				amb.archetypeId = static_cast<uint32_t>(std::max<int64_t>(0, c.GetInt(a + "archetype", 0)));
				amb.count = static_cast<uint32_t>(std::clamp<int64_t>(c.GetInt(a + "count", 1), 1, kMaxAmbushCount));
				// Une embuscade au départ (point 0) ou hors trajet ne se déclencherait jamais.
				if (amb.archetypeId == 0u || amb.atPoint == 0u || amb.atPoint >= e.points.size())
					continue;
				e.ambushes.push_back(amb);
			}
			auto it = std::find_if(m_escorts.begin(), m_escorts.end(),
				[&](const QuestEscortDef& o) { return o.map == e.map && o.id == e.id; });
			if (it != m_escorts.end()) *it = std::move(e);
			else m_escorts.push_back(std::move(e));
		}

		const int64_t guardCount = std::clamp<int64_t>(c.GetInt("guard_count", 0), 0, kMaxPerFile);
		for (int64_t i = 0; i < guardCount; ++i)
		{
			const std::string b = std::format("guards[{}].", i);
			if (!c.Has(b + "id")) break;
			QuestGuardDef g;
			g.id = c.GetString(b + "id", "");
			g.zone = c.GetString(b + "zone", "");
			g.map = *map;
			g.archetypeId = static_cast<uint32_t>(std::max<int64_t>(0, c.GetInt(b + "archetype", 0)));
			g.visionDegrees = static_cast<float>(std::clamp(c.GetDouble(b + "vision_deg", 120.0), 10.0, 360.0));
			g.rangeMeters = static_cast<float>(std::clamp(c.GetDouble(b + "range_m", 14.0), 2.0, 60.0));
			g.yawDegrees = static_cast<float>(c.GetDouble(b + "yaw_deg", 0.0));
			g.speedMetersPerSecond = static_cast<float>(std::clamp(c.GetDouble(b + "speed_mps", 1.4), 0.3, 8.0));
			if (!ReadPoints(c, b, g.points) || g.id.empty() || g.zone.empty() || g.archetypeId == 0u || g.points.empty()
				|| !std::isfinite(g.yawDegrees))
				continue;
			auto it = std::find_if(m_guards.begin(), m_guards.end(),
				[&](const QuestGuardDef& o) { return o.map == g.map && o.id == g.id; });
			if (it != m_guards.end()) *it = std::move(g);
			else m_guards.push_back(std::move(g));
		}
		return true;
	}

	bool QuestRoutes::LoadForCellWorld(const engine::core::Config& config, std::string& outError, std::string& outWarning)
	{
		Clear();
		outWarning.clear();
		for (int i = 0; i < cells::kCellMapCount; ++i)
		{
			const std::string rel = "world/" + std::string(cells::WorldIdOf(static_cast<cells::CellMap>(i))) + "/quest_routes.json";
			const std::string text = engine::platform::FileSystem::ReadAllTextContent(config, rel);
			if (text.empty())
			{
				outWarning += (outWarning.empty() ? "" : " ; ") + rel + " absent";
				continue;
			}
			std::string err;
			if (!AddFromText(text, err))
			{
				Clear();
				outError = err + " (" + rel + ")";
				return false;
			}
		}
		return true;
	}

	size_t QuestRoutes::EscortIndexOf(std::string_view id) const
	{
		for (size_t i = 0; i < m_escorts.size(); ++i)
			if (m_escorts[i].id == id)
				return i;
		return kNone;
	}

	bool QuestRoutes::HasZone(std::string_view zone) const
	{
		return std::any_of(m_guards.begin(), m_guards.end(), [&](const QuestGuardDef& g) { return g.zone == zone; });
	}
}
