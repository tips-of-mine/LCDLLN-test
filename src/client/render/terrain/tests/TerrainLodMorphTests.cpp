// RND-08 / FEY-18 (23/12/2026) — niveaux de détail du terrain sans fente ni saut
// (TerrainLodMorph.h, miroir CPU de terrain.vert).

#include "src/client/render/terrain/TerrainLodMorph.h"

#include <cmath>
#include <cstdio>

using namespace engine::render::terrain;

namespace
{
	int g_fail = 0;
	void Check(bool cond, const char* msg)
	{
		if (!cond) { std::printf("FAIL: %s\n", msg); ++g_fail; }
	}

	/// Relief accidenté déterministe (m) en indices fins globaux.
	float Relief(int x, int z)
	{
		return 30.0f * std::sin(x * 0.71f) * std::cos(z * 0.53f) + 12.0f * std::sin(x * 1.9f + z * 2.3f);
	}

	constexpr float kDist[kLodLevelCount] = { 50.0f, 200.0f, 500.0f, 1000.0f, 4000.0f };
	constexpr float kStepM = 4.8828125f;

	float LodOfPatch(int px, int pz, float camX, float camZ)
	{
		const float size = kLodPatchQuads * kStepM;
		return TerrainEffectiveLod(std::hypot((px + 0.5f) * size - camX, (pz + 0.5f) * size - camZ), kDist, kStepM);
	}

	/// Hauteur dessinée du patch (px, pz) à son sommet local (x, z).
	float Drawn(int px, int pz, int x, int z, float camX, float camZ)
	{
		auto h = [&](int lx, int lz) { return Relief(px * kLodPatchQuads + lx, pz * kLodPatchQuads + lz); };
		return TerrainMorphedHeight(h, x, z, LodOfPatch(px, pz, camX, camZ), LodOfPatch(px - 1, pz, camX, camZ),
			LodOfPatch(px + 1, pz, camX, camZ), LodOfPatch(px, pz - 1, camX, camZ), LodOfPatch(px, pz + 1, camX, camZ));
	}

	/// Hauteur de l'arête DESSINÉE (segments entre sommets du niveau du patch) au point fin k.
	/// \p vertical : bord x = \p fixed (k court sur z), sinon bord z = \p fixed.
	float DrawnEdge(int px, int pz, bool vertical, int fixed, int k, float camX, float camZ)
	{
		const int step = 1 << static_cast<int>(LodOfPatch(px, pz, camX, camZ));
		const int a = (k / step) * step, b = a + step > kLodPatchQuads ? a : a + step;
		auto at = [&](int q) { return vertical ? Drawn(px, pz, fixed, q, camX, camZ) : Drawn(px, pz, q, fixed, camX, camZ); };
		return a == b ? at(a) : at(a) + (at(b) - at(a)) * static_cast<float>(k - a) / static_cast<float>(step);
	}
}

int main()
{
	// E continu, croissant, borné ; valeurs entières hors des zones de fondu.
	float prev = 0.0f, maxJump = 0.0f;
	bool monotone = true;
	for (float d = 0.0f; d < 6000.0f; d += 0.25f)
	{
		const float e = TerrainEffectiveLod(d, kDist, kStepM);
		monotone = monotone && e >= prev;
		maxJump = std::fmax(maxJump, e - prev);
		prev = e;
	}
	Check(monotone && maxJump < 0.02f && prev == 4.0f, "niveau effectif continu, croissant, borne a 4");
	Check(TerrainEffectiveLod(10.0f, kDist, kStepM) == 0.0f, "niveau 0 pres de la camera");

	// Sommets de la grille du niveau : hauteur exacte.
	Check(TerrainGridHeight(Relief, 8, 12, 2) == Relief(8, 12), "sommet de la grille : hauteur exacte");
	Check(std::fabs(TerrainGridHeight(Relief, 4, 0, 3) - 0.5f * (Relief(0, 0) + Relief(8, 0))) < 1e-4f, "milieu d'arete : moyenne");

	// Aucune fente : les arêtes dessinées par deux patches voisins coïncident, quelle que soit la
	// position de la caméra (toutes les transitions de niveau sont dans l'emprise).
	float gap = 0.0f;
	int mixed = 0;
	for (const float camX : { 13.0f, 211.0f, -77.0f })
		for (int pz = -40; pz < 70; pz += 3)
			for (int px = -70; px < 70; ++px)
			{
				const float camZ = 0.37f * camX;
				mixed += static_cast<int>(LodOfPatch(px, pz, camX, camZ)) != static_cast<int>(LodOfPatch(px + 1, pz, camX, camZ)) ? 1 : 0;
				for (int k = 0; k <= kLodPatchQuads; ++k)
				{
					gap = std::fmax(gap, std::fabs(DrawnEdge(px, pz, true, kLodPatchQuads, k, camX, camZ) - DrawnEdge(px + 1, pz, true, 0, k, camX, camZ)));
					gap = std::fmax(gap, std::fabs(DrawnEdge(px, pz, false, kLodPatchQuads, k, camX, camZ) - DrawnEdge(px, pz + 1, false, 0, k, camX, camZ)));
				}
			}
	std::printf("  ecart max entre voisins : %.5f m (%d bords entre niveaux differents)\n", gap, mixed);
	Check(mixed > 50 && gap < 1e-3f, "aucune fente entre patches voisins");

	if (g_fail == 0) std::printf("terrain_lod_morph_tests: OK\n");
	return g_fail == 0 ? 0 : 1;
}
