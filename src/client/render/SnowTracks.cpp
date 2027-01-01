// METEO.2 — voir SnowTracks.h.
#include "src/client/render/SnowTracks.h"

#include <algorithm>
#include <cmath>

namespace engine::render
{
	void SnowTracks::Tick(float dt)
	{
		if (!(dt > 0.0f))
			return;
		for (Print& p : m_prints)
			p.age += dt;
		// Rangées par âge : les périmées sont au début.
		const auto alive = std::find_if(m_prints.begin(), m_prints.end(), [](const Print& p) { return p.age < kLifeSeconds; });
		m_prints.erase(m_prints.begin(), alive);
		for (auto it = m_walkers.begin(); it != m_walkers.end();)
		{
			it->second.idle += dt;
			it = it->second.idle > 2.0f ? m_walkers.erase(it) : std::next(it);
		}
	}

	void SnowTracks::Walk(uint64_t walkerId, float x, float y, float z, bool onSnow, float strideM, float footLengthM)
	{
		if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z) || !(strideM > 0.05f))
			return;
		const auto [it, added] = m_walkers.try_emplace(walkerId);
		Walker& w = it->second;
		w.idle = 0.0f;
		const float dx = x - w.x, dz = z - w.z;
		const float d = std::hypot(dx, dz);
		if (added || d > 4.0f) // nouveau, ou déplacement brusque (téléportation, correction)
		{
			w.x = x;
			w.z = z;
			return;
		}
		if (d < strideM)
			return;
		w.x = x;
		w.z = z;
		w.left = !w.left;
		if (!onSnow)
			return;
		Print p;
		p.dirX = dx / d;
		p.dirZ = dz / d;
		p.halfLength = 0.5f * footLengthM;
		p.halfWidth = 0.20f * footLengthM;
		// Pied décalé du côté de la jambe d'appui.
		const float side = (w.left ? 0.36f : -0.36f) * footLengthM;
		p.x = x - p.dirZ * side;
		p.z = z + p.dirX * side;
		p.y = y;
		if (m_prints.size() >= kMaxPrints)
			m_prints.erase(m_prints.begin());
		m_prints.push_back(p);
	}

	void SnowTracks::Translate(float dx, float dz)
	{
		for (Print& p : m_prints)
		{
			p.x += dx;
			p.z += dz;
		}
		for (auto& [id, w] : m_walkers)
		{
			w.x += dx;
			w.z += dz;
		}
	}

	void SnowTracks::Clear()
	{
		m_prints.clear();
		m_walkers.clear();
	}

	void SnowTracks::Build(float originX, float originZ, std::vector<SnowPrintGpu>& outPrints, CellTable& outCells) const
	{
		outPrints.clear();
		outCells.fill(0u);
		constexpr int n = WeatherShelter::kSize;
		for (size_t i = m_prints.size(); i-- > 0;) // la plus récente d'abord
		{
			const Print& p = m_prints[i];
			// Bourrelet compris (lighting.frag : 1,35 fois la taille du pied).
			const float reach = 1.4f * p.halfLength;
			const int i0 = static_cast<int>(std::floor((p.x - reach - originX) / WeatherShelter::kCellM));
			const int i1 = static_cast<int>(std::floor((p.x + reach - originX) / WeatherShelter::kCellM));
			const int j0 = static_cast<int>(std::floor((p.z - reach - originZ) / WeatherShelter::kCellM));
			const int j1 = static_cast<int>(std::floor((p.z + reach - originZ) / WeatherShelter::kCellM));
			if (i1 < 0 || j1 < 0 || i0 >= n || j0 >= n)
				continue;
			SnowPrintGpu g{};
			g.positionStrength[0] = p.x;
			g.positionStrength[1] = p.y;
			g.positionStrength[2] = p.z;
			g.positionStrength[3] = std::clamp((kLifeSeconds - p.age) / kFadeSeconds, 0.0f, 1.0f);
			g.axisSize[0] = p.dirX;
			g.axisSize[1] = p.dirZ;
			g.axisSize[2] = p.halfLength;
			g.axisSize[3] = p.halfWidth;
			outPrints.push_back(g);
			const uint16_t number = static_cast<uint16_t>(outPrints.size());
			for (int j = std::max(j0, 0); j <= std::min(j1, n - 1); ++j)
				for (int c = std::max(i0, 0); c <= std::min(i1, n - 1); ++c)
				{
					uint16_t* slots = &outCells[static_cast<size_t>(j * n + c) * kPrintsPerCell];
					for (size_t s = 0; s < kPrintsPerCell; ++s)
						if (slots[s] == 0u)
						{
							slots[s] = number;
							break;
						}
				}
		}
	}
}
