#include "src/shardd/world/QuestSpots.h"

#include "src/shared/platform/FileSystem.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <optional>

namespace engine::server
{
	namespace cells = engine::world::cells;

	bool QuestSpots::AddFromText(std::string_view json, std::string& outError)
	{
		engine::core::Config c;
		if (!c.LoadFromString(json)) { outError = "quest_spots: JSON invalide"; return false; }
		if (c.GetInt("schema_version", 0) != 1) { outError = "quest_spots: schema_version 1 attendu"; return false; }
		const std::string world = c.GetString("world", "");
		const std::optional<cells::CellMap> map = cells::CellMapFromWorldId(world);
		if (!map) { outError = "quest_spots: monde inconnu '" + world + "'"; return false; }

		const int64_t count = std::clamp<int64_t>(c.GetInt("spot_count", 64), 0, kMaxPerFile);
		for (int64_t i = 0; i < count; ++i)
		{
			const std::string b = std::format("spots[{}].", i);
			if (!c.Has(b + "id")) break;
			QuestSpotDef s;
			s.id = c.GetString(b + "id", "");
			s.name = c.GetString(b + "name", s.id);
			s.map = *map;
			const std::string kind = c.GetString(b + "kind", "spot");
			s.x = c.GetDouble(b + "x", NAN);
			s.y = c.GetDouble(b + "y", 0.0);
			s.z = c.GetDouble(b + "z", NAN);
			s.radiusMeters = static_cast<float>(std::clamp(c.GetDouble(b + "radius_m", 3.0), 0.5, 500.0));
			if (s.id.empty() || (kind != "spot" && kind != "object") || !std::isfinite(s.x) || !std::isfinite(s.z))
				continue;
			s.kind = kind == "object" ? QuestSpotKind::Object : QuestSpotKind::Spot;
			auto it = std::find_if(m_defs.begin(), m_defs.end(),
				[&](const QuestSpotDef& o) { return o.map == s.map && o.kind == s.kind && o.id == s.id; });
			if (it != m_defs.end()) *it = std::move(s);
			else m_defs.push_back(std::move(s));
		}
		return true;
	}

	bool QuestSpots::LoadForCellWorld(const engine::core::Config& config, std::string& outError, std::string& outWarning)
	{
		Clear();
		outWarning.clear();
		for (int i = 0; i < cells::kCellMapCount; ++i)
		{
			const std::string rel = "world/" + std::string(cells::WorldIdOf(static_cast<cells::CellMap>(i))) + "/quest_spots.json";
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

	size_t QuestSpots::IndexOf(cells::CellMap map, QuestSpotKind kind, std::string_view id) const
	{
		for (size_t i = 0; i < m_defs.size(); ++i)
			if (m_defs[i].map == map && m_defs[i].kind == kind && m_defs[i].id == id)
				return i;
		return kNone;
	}

	bool QuestSpots::Contains(size_t index, double x, double z, double marginM) const
	{
		if (index >= m_defs.size())
			return false;
		const QuestSpotDef& s = m_defs[index];
		const double reach = static_cast<double>(s.radiusMeters) + marginM;
		const double dx = x - s.x, dz = z - s.z;
		return dx * dx + dz * dz <= reach * reach;
	}
}
