// Playtest 17/12/2026 — tests des obstacles fixes du décor (déplacement des PNJ du shard).
// Pas de framework : code de retour 0 si tout passe.

#include "src/shardd/Movement/StaticObstacleMap.h"

#include <algorithm>
#include <cmath>
#include <iostream>

namespace
{
	int s_failCount = 0;

	void Check(bool cond, const char* msg)
	{
		if (!cond)
		{
			++s_failCount;
			std::cerr << "[FAIL] " << msg << std::endl;
		}
	}

	float Dist(float ax, float az, float bx, float bz) { return std::sqrt((ax - bx) * (ax - bx) + (az - bz) * (az - bz)); }
}

int main()
{
	using engine::server::movement::StaticObstacleMap;
	StaticObstacleMap map;
	constexpr uint32_t kMap = 999999u;

	// Rayons refusés.
	Check(!map.Add(kMap, 0.0f, 0.0f, 0.0f), "rayon nul refuse");
	Check(!map.Add(kMap, 0.0f, 0.0f, 5.0f), "rayon > 4 m refuse");
	Check(map.Count() == 0u, "aucun obstacle retenu");

	// Tonneau (0,4 m) en (-10000, -5000) : coordonnées globales négatives.
	Check(map.Add(kMap, -10000.0f, -5000.0f, 0.4f), "tonneau retenu");

	// Un pas qui entre dans le tonneau est repoussé sur son bord (0,4 + 0,35 = 0,75 m).
	float x = -10000.2f, z = -5000.0f;
	Check(map.Resolve(kMap, x, z, -9990.0f, -5000.0f, 0.35f), "pas dans le tonneau : repousse");
	Check(std::fabs(Dist(x, z, -10000.0f, -5000.0f) - 0.75f) < 1e-3f, "repousse sur le bord");
	Check(x < -10000.0f, "repousse du cote d'ou il vient");

	// Hors du tonneau : aucun changement.
	x = -10002.0f; z = -5000.0f;
	Check(!map.Resolve(kMap, x, z, -9990.0f, -5000.0f, 0.35f), "loin : rien");
	Check(x == -10002.0f && z == -5000.0f, "position inchangee");

	// Autre carte : obstacle ignoré.
	x = -10000.1f; z = -5000.0f;
	Check(!map.Resolve(kMap + 1u, x, z, -9990.0f, -5000.0f, 0.35f), "autre carte : rien");

	// Cible sur le tonneau : obstacle ignoré (sinon arrivée impossible).
	x = -10000.3f; z = -5000.0f;
	Check(!map.Resolve(kMap, x, z, -10000.0f, -5000.0f, 0.35f), "cible sur l'obstacle : ignore");

	// Pile au centre : sortie du côté opposé à la cible.
	x = -10000.0f; z = -5000.0f;
	Check(map.Resolve(kMap, x, z, -9990.0f, -5000.0f, 0.35f), "centre : repousse");
	Check(x < -10000.0f, "centre : oppose a la cible");

	// Deux tonneaux voisins : la position finale n'est dans aucun des deux.
	Check(map.Add(kMap, -10000.0f, -5000.9f, 0.4f), "second tonneau");
	x = -10000.1f; z = -5000.45f;
	(void)map.Resolve(kMap, x, z, -9990.0f, -5000.45f, 0.35f);
	Check(Dist(x, z, -10000.0f, -5000.0f) >= 0.749f || Dist(x, z, -10000.0f, -5000.9f) >= 0.749f, "hors d'au moins un tonneau");

	// Limite de case (8 m) : obstacle juste de l'autre côté trouvé.
	StaticObstacleMap edge;
	(void)edge.Add(kMap, 8.1f, 0.0f, 1.0f);
	x = 7.9f; z = 0.0f;
	Check(edge.Resolve(kMap, x, z, 0.0f, 0.0f, 0.35f), "obstacle de la case voisine");

	// De face : un PNJ qui marche droit sur un tonneau le contourne et arrive (pas de 0,28 m).
	{
		StaticObstacleMap m;
		(void)m.Add(kMap, 0.0f, 0.0f, 0.4f);
		float px = -5.0f, pz = 0.0f;
		const float tx = 5.0f, tz = 0.0f;
		bool inside = false;
		int steps = 0;
		for (; steps < 200 && Dist(px, pz, tx, tz) > 0.3f; ++steps)
		{
			const float d = Dist(px, pz, tx, tz);
			const float step = std::min(0.28f, d);
			px += (tx - px) / d * step;
			pz += (tz - pz) / d * step;
			(void)m.Resolve(kMap, px, pz, tx, tz, 0.35f);
			if (Dist(px, pz, 0.0f, 0.0f) < 0.749f) inside = true;
		}
		Check(!inside, "de face : jamais dans le tonneau");
		Check(steps < 200, "de face : arrive (pas bloque devant)");
	}

	if (s_failCount == 0)
		std::cout << "[static_obstacle_map_tests] OK" << std::endl;
	return s_failCount == 0 ? 0 : 1;
}
