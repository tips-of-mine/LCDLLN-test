#pragma once

// Playtest 17/12/2026 (« un PNJ passe au travers d'un tonneau ») — obstacles fixes du décor
// pour le déplacement des mobs du shard.
//
// Le shard n'a pas de navmesh : un PNJ marche en ligne droite vers sa cible. Le générateur
// de monde écrit, dans chaque spawners.json, les obstacles du décor proches des PNJ à routine
// ou à agenda (tonneaux, caisses, étals, tentes : cercles [x, z, rayon]). Après chaque pas,
// le mob est repoussé hors des cercles qu'il traverse : il glisse le long de l'obstacle au
// lieu de passer au travers.
//
// Header-only (inline), PUR : ni réseau ni ServerApp, testé par static_obstacle_map_tests.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace engine::server::movement
{
	/// Obstacle circulaire au sol (mètres globaux).
	struct StaticObstacle
	{
		uint32_t mapId = 0; ///< carte (engine::world::cells::MapIdOfZone), pas la cellule
		float x = 0.0f;
		float z = 0.0f;
		float radius = 0.0f;
	};

	/// Grille d'obstacles fixes par carte, cases de kCellMeters. L'appelant passe l'identifiant
	/// de CARTE (MapIdOfZone) : un PNJ dont le chemin traverse une limite de cellule voit les
	/// obstacles de la cellule voisine.
	class StaticObstacleMap
	{
	public:
		/// Taille des cases (m). Rayon d'obstacle + corps ≤ kCellMeters : les 9 cases autour
		/// de la position suffisent.
		static constexpr float kCellMeters = 8.0f;
		/// Rayon d'obstacle maximal accepté (m) ; au-delà, l'obstacle est ignoré.
		static constexpr float kMaxRadiusMeters = 4.0f;
		/// Glissement le long du bord à chaque résolution (m), ≈ un pas de marche.
		static constexpr float kSlideMeters = 0.3f;

		/// Vide la carte.
		void Clear() { m_obstacles.clear(); m_cells.clear(); }

		/// Ajoute un obstacle. Ignoré si le rayon est ≤ 0, > kMaxRadiusMeters ou non fini.
		/// \return true si l'obstacle est retenu.
		bool Add(uint32_t mapId, float x, float z, float radius)
		{
			if (!(radius > 0.0f) || radius > kMaxRadiusMeters || !std::isfinite(x) || !std::isfinite(z))
				return false;
			const uint32_t index = static_cast<uint32_t>(m_obstacles.size());
			m_obstacles.push_back(StaticObstacle{ mapId, x, z, radius });
			m_cells[Key(mapId, CellOf(x), CellOf(z))].push_back(index);
			return true;
		}

		/// Nombre d'obstacles retenus.
		size_t Count() const { return m_obstacles.size(); }

		/// Repousse la position (\p x, \p z) hors des obstacles de la carte \p mapId (rayon + \p bodyRadius) :
		/// sur le bord, décalée de kSlideMeters vers la cible le long du bord (le mob contourne). Un obstacle qui
		/// contient la CIBLE (\p targetX, \p targetZ, marge de 0,3 m) est ignoré : sinon un mob
		/// dont le point d'arrivée tombe sur un tonneau ne l'atteindrait jamais.
		/// Deux passes (deux obstacles voisins). Aucun effet de bord hors \p x / \p z.
		/// \return true si la position a été modifiée.
		bool Resolve(uint32_t mapId, float& x, float& z, float targetX, float targetZ, float bodyRadius) const
		{
			if (m_obstacles.empty())
				return false;
			bool moved = false;
			for (int pass = 0; pass < 2; ++pass)
			{
				bool movedThisPass = false;
				const int cx = CellOf(x), cz = CellOf(z);
				for (int dz = -1; dz <= 1; ++dz)
					for (int dx = -1; dx <= 1; ++dx)
					{
						const auto it = m_cells.find(Key(mapId, cx + dx, cz + dz));
						if (it == m_cells.end())
							continue;
						for (const uint32_t index : it->second)
						{
							const StaticObstacle& o = m_obstacles[index];
							const float minDist = o.radius + bodyRadius;
							const float tx = targetX - o.x, tz = targetZ - o.z;
							if (tx * tx + tz * tz < (minDist + 0.3f) * (minDist + 0.3f))
								continue; // la cible est sur l'obstacle
							float ex = x - o.x, ez = z - o.z;
							const float d2 = ex * ex + ez * ez;
							if (d2 >= minDist * minDist)
								continue;
							float d = std::sqrt(d2);
							if (d < 1e-4f)
							{
								// Pile au centre : on sort du côté opposé à la cible.
								ex = -tx; ez = -tz;
								d = std::sqrt(ex * ex + ez * ez);
								if (d < 1e-4f) { ex = 1.0f; ez = 0.0f; d = 1.0f; }
							}
							// Bord de l'obstacle, puis glissement tangent du côté de la cible : de face,
							// un simple recul radial ramènerait le mob au même point à chaque pas
							// (bloqué devant le tonneau) ; ici il contourne.
							const float nx = ex / d, nz = ez / d;
							float tgx = -nz, tgz = nx;
							if (tgx * (targetX - o.x - nx * minDist) + tgz * (targetZ - o.z - nz * minDist) < 0.0f)
							{
								tgx = -tgx;
								tgz = -tgz;
							}
							const float slide = std::min(kSlideMeters, 0.5f * minDist);
							float px = nx * minDist + tgx * slide;
							float pz = nz * minDist + tgz * slide;
							const float pl = std::sqrt(px * px + pz * pz);
							x = o.x + px / pl * minDist;
							z = o.z + pz / pl * minDist;
							movedThisPass = true;
						}
					}
				moved = moved || movedThisPass;
				if (!movedThisPass)
					break;
			}
			return moved;
		}

	private:
		static int CellOf(float v) { return static_cast<int>(std::floor(v / kCellMeters)); }
		static uint64_t Key(uint32_t mapId, int cx, int cz)
		{
			// Carte sur 32 bits + cases signées sur 16 bits (± 262 km avec des cases de 8 m,
			// au-delà des cartes du jeu).
			return (static_cast<uint64_t>(mapId) << 32)
				| ((static_cast<uint64_t>(static_cast<uint16_t>(cx))) << 16)
				| static_cast<uint64_t>(static_cast<uint16_t>(cz));
		}

		std::vector<StaticObstacle> m_obstacles;
		std::unordered_map<uint64_t, std::vector<uint32_t>> m_cells;
	};
}
