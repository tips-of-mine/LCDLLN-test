// Objets mobiles du monde (10/12/2026) — voir EntityPropCatalog.h.
#include "src/client/world/EntityPropCatalog.h"

#include "src/shared/core/Config.h"

#include <algorithm>
#include <cmath>
#include <format>

namespace engine::client
{
	bool IsValidEntityPropId(std::string_view id)
	{
		if (id.empty() || id.size() > 32u)
			return false;
		return std::all_of(id.begin(), id.end(), [](char c) {
			return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';
		});
	}

	std::string EntityPropGlbPath(std::string_view id)
	{
		return std::format("models/props/entities/{0}/{0}.glb", id);
	}

	std::string EntityPropSidecarPath(std::string_view id)
	{
		return std::format("models/props/entities/{0}/{0}.materials.json", id);
	}

	bool ParseEntityPropSidecar(std::string_view json, EntityPropInfo& out, std::string& outError)
	{
		engine::core::Config c;
		if (!c.LoadFromString(json))
		{
			outError = "objet mobile : JSON invalide";
			return false;
		}
		if (c.GetInt("schema_version", 0) != 1)
		{
			outError = "objet mobile : schema_version 1 attendu";
			return false;
		}
		EntityPropInfo info;
		const double centerY = c.GetDouble("bounds.center_y", info.boundCenterY);
		const double radius = c.GetDouble("bounds.radius", info.boundRadius);
		if (std::isfinite(centerY) && centerY >= -100.0 && centerY <= 100.0)
			info.boundCenterY = static_cast<float>(centerY);
		if (std::isfinite(radius) && radius > 0.0 && radius <= 200.0)
			info.boundRadius = static_cast<float>(radius);
		for (int i = 0; i < kMaxEntityPropMaterials; ++i)
		{
			const std::string b = std::format("materials[{}].", i);
			if (!c.Has(b + "name") && !c.Has(b + "base_color"))
				break;
			EntityPropMaterial m;
			m.name = c.GetString(b + "name", "");
			if (m.name.empty())
				continue;
			m.baseColor = c.GetString(b + "base_color", "");
			m.normal = c.GetString(b + "normal", "");
			m.orm = c.GetString(b + "orm", "");
			info.materials.push_back(std::move(m));
		}
		out = std::move(info);
		return true;
	}
}
