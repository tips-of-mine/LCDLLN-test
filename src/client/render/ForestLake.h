#pragma once

// METEO.3 (02/01/2027) — lacs de forêt : les seuls sur lesquels la brume se lève.
//
// Décision du propriétaire : « seulement et seulement ceux qui sont en forêt et entourés
// d'arbres ». Le tour du lac est sondé en 24 points, quelques mètres au-delà de la rive : il faut
// un biome de forêt presque partout ET des arbres sur la plus grande partie du tour. Une rivière,
// la mer ou un lac de plaine bordé d'un seul bosquet ne comptent pas.
//
// Module PUR, testé en CI (forest_lake_tests).

#include "src/shared/world/water/WaterSurfaces.h"

#include <cmath>
#include <cstddef>
#include <vector>

namespace engine::render
{
	/// Point (x, z) dans le polygone du lac.
	inline bool InsideLake(const std::vector<engine::math::Vec3>& poly, float x, float z)
	{
		bool inside = false;
		for (size_t i = 0, j = poly.size() - 1; i < poly.size(); j = i++)
			if ((poly[i].z > z) != (poly[j].z > z)
				&& x < (poly[j].x - poly[i].x) * (z - poly[i].z) / (poly[j].z - poly[i].z) + poly[i].x)
				inside = !inside;
		return inside;
	}

	/// Distance de la rive depuis (cx, cz) dans 32 directions régulières (la première vers +x, puis
	/// vers +z) : contour du lac pour weather_fx.frag. 0 si le rayon ne coupe rien.
	inline void LakeShoreRadii(const std::vector<engine::math::Vec3>& poly, float cx, float cz, float (&out)[32])
	{
		for (int k = 0; k < 32; ++k)
		{
			const float a = static_cast<float>(k) * 6.2831853f / 32.0f;
			const float dx = std::cos(a), dz = std::sin(a);
			out[k] = 0.0f;
			for (size_t i = 0, j = poly.size() - 1; i < poly.size(); j = i++)
			{
				const float ex = poly[i].x - poly[j].x, ez = poly[i].z - poly[j].z;
				const float px = poly[j].x - cx, pz = poly[j].z - cz;
				const float det = ex * dz - ez * dx;
				if (std::fabs(det) < 1e-6f)
					continue;
				const float t = (ex * pz - ez * px) / det; // le long du rayon
				const float s = (dx * pz - dz * px) / det; // le long du segment
				if (t > out[k] && s >= 0.0f && s <= 1.0f)
					out[k] = t;
			}
		}
	}

	/// \param isForest bool(x, z) : biome de forêt en ce point.
	/// \param hasTree  bool(x, z) : au moins un arbre à une quinzaine de mètres de ce point.
	template <class ForestFn, class TreeFn>
	bool IsForestLake(const engine::world::water::LakeInstance& lake, ForestFn&& isForest, TreeFn&& hasTree)
	{
		constexpr int kProbes = 24;
		constexpr float kBeyondShoreM = 9.0f;
		const std::vector<engine::math::Vec3>& poly = lake.polygon;
		if (lake.isOcean || poly.size() < 3)
			return false;
		float perimeter = 0.0f;
		for (size_t i = 0; i < poly.size(); ++i)
		{
			const engine::math::Vec3& a = poly[i];
			const engine::math::Vec3& b = poly[(i + 1) % poly.size()];
			perimeter += std::hypot(b.x - a.x, b.z - a.z);
		}
		if (!(perimeter > 1.0f))
			return false;
		int forest = 0, trees = 0, probe = 0;
		float walked = 0.0f;
		for (size_t i = 0; i < poly.size() && probe < kProbes; ++i)
		{
			const engine::math::Vec3& a = poly[i];
			const engine::math::Vec3& b = poly[(i + 1) % poly.size()];
			const float len = std::hypot(b.x - a.x, b.z - a.z);
			while (probe < kProbes && len > 0.0f
				&& (static_cast<float>(probe) + 0.5f) * perimeter / static_cast<float>(kProbes) <= walked + len)
			{
				const float t = ((static_cast<float>(probe) + 0.5f) * perimeter / static_cast<float>(kProbes) - walked) / len;
				const float px = a.x + (b.x - a.x) * t, pz = a.z + (b.z - a.z) * t;
				float nx = (b.z - a.z) / len, nz = -(b.x - a.x) / len;
				if (InsideLake(poly, px + nx * 0.5f, pz + nz * 0.5f)) { nx = -nx; nz = -nz; }
				const float x = px + nx * kBeyondShoreM, z = pz + nz * kBeyondShoreM;
				forest += isForest(x, z) ? 1 : 0;
				trees += hasTree(x, z) ? 1 : 0;
				++probe;
			}
			walked += len;
		}
		return forest * 4 >= kProbes * 3 && trees * 3 >= kProbes * 2;
	}
}
