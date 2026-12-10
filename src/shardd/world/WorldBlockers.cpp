#include "src/shardd/world/WorldBlockers.h"

#include "src/shared/platform/FileSystem.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <optional>

namespace engine::server
{
	namespace cells = engine::world::cells;

	bool WorldBlockers::AddFromText(std::string_view json, std::string& outError)
	{
		engine::core::Config c;
		if (!c.LoadFromString(json)) { outError = "blockers: JSON invalide"; return false; }
		if (c.GetInt("schema_version", 0) != 1) { outError = "blockers: schema_version 1 attendu"; return false; }
		const std::string world = c.GetString("world", "");
		const std::optional<cells::CellMap> map = cells::CellMapFromWorldId(world);
		if (!map) { outError = "blockers: monde inconnu '" + world + "'"; return false; }

		const int64_t count = std::clamp<int64_t>(c.GetInt("blocker_count", 0), 0, kMaxPerFile);
		for (int64_t i = 0; i < count; ++i)
		{
			const std::string b = std::format("blockers[{}].", i);
			if (!c.Has(b + "x")) break;
			WorldBlocker k;
			k.id = c.GetString(b + "id", "");
			k.map = *map;
			k.x = c.GetDouble(b + "x", NAN);
			k.z = c.GetDouble(b + "z", NAN);
			const double ax = c.GetDouble(b + "axis_x", 1.0);
			const double az = c.GetDouble(b + "axis_z", 0.0);
			k.halfAlong = c.GetDouble(b + "half_along", 0.0);
			k.halfThick = c.GetDouble(b + "half_thick", 0.0);
			k.baseY = c.GetDouble(b + "y", 0.0);
			k.height = c.GetDouble(b + "height", 0.0);
			const double len = std::sqrt(ax * ax + az * az);
			if (!std::isfinite(k.x) || !std::isfinite(k.z) || !std::isfinite(len) || len < 1.0e-6
				|| !(k.halfAlong > 0.0) || !(k.halfThick > 0.0) || !std::isfinite(k.baseY)
				|| !(k.height >= kMinEnforcedHeightM))
				continue;
			k.axisX = ax / len;
			k.axisZ = az / len;
			m_blockers.push_back(std::move(k));
		}
		return true;
	}

	bool WorldBlockers::LoadForCellWorld(const engine::core::Config& config, std::string& outError, std::string& outWarning)
	{
		Clear();
		outWarning.clear();
		for (int i = 0; i < cells::kCellMapCount; ++i)
		{
			const std::string rel = "world/" + std::string(cells::WorldIdOf(static_cast<cells::CellMap>(i))) + "/blockers.json";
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

	size_t WorldBlockers::FirstCrossed(cells::CellMap map, double fromX, double fromZ,
		double toX, double toZ, double y) const
	{
		if (!std::isfinite(fromX) || !std::isfinite(fromZ) || !std::isfinite(toX) || !std::isfinite(toZ))
			return kNone;
		const double moveX = toX - fromX, moveZ = toZ - fromZ;
		const double moveLen = std::sqrt(moveX * moveX + moveZ * moveZ);
		if (moveLen < 1.0e-9)
			return kNone;
		for (size_t i = 0; i < m_blockers.size(); ++i)
		{
			const WorldBlocker& k = m_blockers[i];
			if (k.map != map)
				continue;
			// Hauteur : les pieds sous le haut du mur, la tête au-dessus de son bas.
			if (y >= k.baseY + k.height || y + kBodyHeightM <= k.baseY)
				continue;
			// Rejet rapide : départ trop loin du mur pour l'atteindre.
			const double dx = fromX - k.x, dz = fromZ - k.z;
			const double reach = k.halfAlong + k.halfThick + moveLen;
			if (dx * dx + dz * dz > reach * reach)
				continue;
			// Repère du mur : u le long de l'axe, v en travers.
			const double u0 = dx * k.axisX + dz * k.axisZ;
			const double v0 = -dx * k.axisZ + dz * k.axisX;
			if (std::fabs(u0) <= k.halfAlong && std::fabs(v0) <= k.halfThick)
				continue; // départ dans le mur : on laisse sortir
			const double du = moveX * k.axisX + moveZ * k.axisZ;
			const double dv = -moveX * k.axisZ + moveZ * k.axisX;
			// Segment contre rectangle (méthode des tranches), t dans [0, 1].
			double tMin = 0.0, tMax = 1.0;
			bool hit = true;
			const double starts[2] = { u0, v0 };
			const double dirs[2] = { du, dv };
			const double halves[2] = { k.halfAlong, k.halfThick };
			for (int a = 0; a < 2 && hit; ++a)
			{
				if (std::fabs(dirs[a]) < 1.0e-12)
				{
					if (std::fabs(starts[a]) > halves[a]) hit = false;
					continue;
				}
				double t1 = (-halves[a] - starts[a]) / dirs[a];
				double t2 = (halves[a] - starts[a]) / dirs[a];
				if (t1 > t2) std::swap(t1, t2);
				tMin = (std::max)(tMin, t1);
				tMax = (std::min)(tMax, t2);
				if (tMin > tMax) hit = false;
			}
			if (hit)
				return i;
		}
		return kNone;
	}
}
