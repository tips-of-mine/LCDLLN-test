// METEO.1 — voir WeatherShelter.h.
#include "src/client/render/WeatherShelter.h"

#include <algorithm>
#include <cmath>
#include <string>

namespace engine::render
{
	void WeatherShelter::Reset(float x, float z, const std::function<float(float, float)>& ground)
	{
		Begin(x, z);
		(void)FillRows(0, kSize, ground);
	}

	void WeatherShelter::Begin(float x, float z)
	{
		const float half = 0.5f * static_cast<float>(kSize) * kCellM;
		m_originX = std::floor((x - half) / kCellM) * kCellM;
		m_originZ = std::floor((z - half) / kCellM) * kCellM;
		m_heights.fill(kNoGround);
	}

	int WeatherShelter::FillRows(int firstRow, int count, const std::function<float(float, float)>& ground)
	{
		const int end = std::min(kSize, firstRow + std::max(count, 0));
		for (int j = std::max(firstRow, 0); j < end; ++j)
			for (int i = 0; i < kSize; ++i)
			{
				const float h = ground ? ground(m_originX + (static_cast<float>(i) + 0.5f) * kCellM,
					m_originZ + (static_cast<float>(j) + 0.5f) * kCellM) : kNoGround;
				m_heights[static_cast<size_t>(j * kSize + i)] = std::isfinite(h) ? h : kNoGround;
			}
		return end;
	}

	void WeatherShelter::AddCover(const engine::math::Mat4& model, const engine::math::Vec3& lo, const engine::math::Vec3& hi)
	{
		const float* m = model.m;
		// Rectangle orienté : centre et demi-axes des côtés X et Z de la boîte, en monde.
		const float cx = 0.5f * (lo.x + hi.x), cz = 0.5f * (lo.z + hi.z);
		const float hx = 0.5f * (hi.x - lo.x), hz = 0.5f * (hi.z - lo.z);
		const float cy = lo.y + (hi.y - lo.y) / 3.0f;
		const float wx = m[0] * cx + m[4] * cy + m[8] * cz + m[12];
		const float wy = m[1] * cx + m[5] * cy + m[9] * cz + m[13];
		const float wz = m[2] * cx + m[6] * cy + m[10] * cz + m[14];
		const float ax = m[0] * hx, az = m[2] * hx;
		const float bx = m[8] * hz, bz = m[10] * hz;
		const float det = ax * bz - az * bx;
		if (!std::isfinite(det) || std::fabs(det) < 1e-5f || !std::isfinite(wy))
			return; // pièce verticale ou dégénérée : aucune empreinte
		const float ex = std::fabs(ax) + std::fabs(bx), ez = std::fabs(az) + std::fabs(bz);
		const int i0 = std::max(0, static_cast<int>(std::floor((wx - ex - m_originX) / kCellM)));
		const int i1 = std::min(kSize - 1, static_cast<int>(std::floor((wx + ex - m_originX) / kCellM)));
		const int j0 = std::max(0, static_cast<int>(std::floor((wz - ez - m_originZ) / kCellM)));
		const int j1 = std::min(kSize - 1, static_cast<int>(std::floor((wz + ez - m_originZ) / kCellM)));
		for (int j = j0; j <= j1; ++j)
			for (int i = i0; i <= i1; ++i)
			{
				const float dx = m_originX + (static_cast<float>(i) + 0.5f) * kCellM - wx;
				const float dz = m_originZ + (static_cast<float>(j) + 0.5f) * kCellM - wz;
				const float u = (dx * bz - dz * bx) / det;
				const float v = (ax * dz - az * dx) / det;
				if (std::fabs(u) <= 1.0f && std::fabs(v) <= 1.0f)
				{
					float& h = m_heights[static_cast<size_t>(j * kSize + i)];
					h = std::max(h, wy);
				}
			}
	}

	void WeatherShelter::AddRoom(float x, float z, float radiusM, float topY)
	{
		for (int j = 0; j < kSize; ++j)
			for (int i = 0; i < kSize; ++i)
			{
				const float dx = m_originX + (static_cast<float>(i) + 0.5f) * kCellM - x;
				const float dz = m_originZ + (static_cast<float>(j) + 0.5f) * kCellM - z;
				if (dx * dx + dz * dz <= radiusM * radiusM)
				{
					float& h = m_heights[static_cast<size_t>(j * kSize + i)];
					h = std::max(h, topY);
				}
			}
	}

	float WeatherShelter::SurfaceAt(float x, float z) const
	{
		const int i = static_cast<int>(std::floor((x - m_originX) / kCellM));
		const int j = static_cast<int>(std::floor((z - m_originZ) / kCellM));
		if (i < 0 || j < 0 || i >= kSize || j >= kSize)
			return kNoGround;
		return m_heights[static_cast<size_t>(j * kSize + i)];
	}

	bool WeatherShelter::IsCoverMesh(std::string_view meshPath)
	{
		std::string name(meshPath);
		if (const auto slash = name.find_last_of("/\\"); slash != std::string::npos)
			name = name.substr(slash + 1);
		for (char& c : name)
			if (c >= 'A' && c <= 'Z')
				c = static_cast<char>(c - 'A' + 'a');
		// Pièces qui portent le nom d'un toit sans couvrir : charpentes, pignons, avant-toits
		// de fenêtre, trappes et râteliers.
		for (const char* no : { "support", "roof_front", "window_roof", "trapdoor", "rack", "lever" })
			if (name.find(no) != std::string::npos)
				return false;
		if (name.find("roof") != std::string::npos || name.find("vault") != std::string::npos
			|| name.find("awning") != std::string::npos)
			return true;
		return name.rfind("tent_", 0) == 0 || name.rfind("stall_tent", 0) == 0 || name.rfind("floor_wood", 0) == 0;
	}
}
