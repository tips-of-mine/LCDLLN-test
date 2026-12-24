#pragma once

// Playtest RND-08 / FEY-18 (23/12/2026) — niveau de détail EFFECTIF des patches de terrain.
//
// Avant, chaque patch avait son niveau et son fondu (geomorphing) propres, appliqués aussi à ses
// bords : deux patches voisins donnaient deux hauteurs au même sommet du bord (fentes bleutées dans
// le relief), et le fondu tirait chaque sommet vers la hauteur du sommet parent le plus proche au
// lieu du point de la grille parente à son aplomb (facettes en losange).
//
// Désormais le niveau effectif E = niveau + fondu est une fonction pure de la distance
// caméra → centre du patch. Un patch connaît donc celui de ses quatre voisins sans les consulter
// (même au bord d'une cellule du monde, dont le voisin appartient à un autre TerrainRenderer).
// Sur un bord partagé, les deux patches prennent max(E, E du voisin) ; la hauteur est
// mix(H(⌊E⌋), H(⌊E⌋+1), fract(E)), où H(L) est la surface TRIANGULÉE de la grille de pas 2^L.
// Les coins d'un patch appartiennent à toutes les grilles : aucune fente possible.
//
// Module PUR (sans Vulkan), testé en CI (terrain_lod_morph_tests). TerrainGridHeight et
// TerrainMorphedHeight sont le miroir CPU de terrain.vert : modifier les deux ensemble.

#include <algorithm>
#include <cmath>

namespace engine::render::terrain
{
	/// Quads par côté de patch et niveaux de détail (contrôlés contre TerrainMesh.h dans TerrainRenderer.cpp).
	inline constexpr int kLodPatchQuads = 16;
	inline constexpr int kLodLevelCount = 5;

	/// Niveau effectif E ∈ [0 ; kLodLevelCount − 1] d'un patch : partie entière = niveau dessiné,
	/// fraction = fondu vers le niveau suivant (derniers 20 % de la plage). Continu et croissant.
	/// \param distM     distance horizontale caméra → centre du patch (m).
	/// \param distances seuils des niveaux (m, pour un pas de 1 m), kLodLevelCount valeurs.
	/// \param lodScale  facteur des seuils (pas réel de la heightmap, ≥ 1).
	inline float TerrainEffectiveLod(float distM, const float* distances, float lodScale)
	{
		int lod = 0;
		while (lod < kLodLevelCount - 1 && distM >= distances[lod] * lodScale) ++lod;
		if (lod >= kLodLevelCount - 1) return static_cast<float>(kLodLevelCount - 1);
		const float low = lod > 0 ? distances[lod - 1] * lodScale : 0.0f;
		const float high = distances[lod] * lodScale;
		const float start = low + (high - low) * 0.8f;
		return static_cast<float>(lod) + std::clamp((distM - start) / std::max(high - start, 1e-3f), 0.0f, 1.0f);
	}

	/// Hauteur au sommet fin (x, z) ∈ [0 ; 16]² de la surface triangulée de la grille de pas
	/// 2^level (triangles bl,tl,tr et bl,tr,br de TerrainMesh.cpp).
	/// \param height  callable float(int x, int z) : hauteur du sommet fin (x, z).
	template <typename HeightFn>
	float TerrainGridHeight(const HeightFn& height, int x, int z, int level)
	{
		const int step = 1 << level;
		const int bx = std::min((x / step) * step, kLodPatchQuads - step);
		const int bz = std::min((z / step) * step, kLodPatchQuads - step);
		const float fx = static_cast<float>(x - bx) / static_cast<float>(step);
		const float fz = static_cast<float>(z - bz) / static_cast<float>(step);
		const float bl = height(bx, bz), tr = height(bx + step, bz + step);
		if (fz >= fx)
		{
			const float tl = height(bx, bz + step);
			return bl + fz * (tl - bl) + fx * (tr - tl);
		}
		const float br = height(bx + step, bz);
		return bl + fx * (br - bl) + fz * (tr - br);
	}

	/// Hauteur dessinée au sommet fin (x, z) d'un patch de niveau effectif \p self, dont les voisins
	/// ont les niveaux effectifs \p west (x = 0), \p east (x = 16), \p south (z = 0), \p north (z = 16).
	template <typename HeightFn>
	float TerrainMorphedHeight(const HeightFn& height, int x, int z, float self, float west, float east, float south, float north)
	{
		float e = self;
		if (x == 0) e = std::max(e, west);
		if (x == kLodPatchQuads) e = std::max(e, east);
		if (z == 0) e = std::max(e, south);
		if (z == kLodPatchQuads) e = std::max(e, north);
		const int level = std::min(static_cast<int>(e), kLodLevelCount - 1);
		const float t = e - static_cast<float>(level);
		const float h = TerrainGridHeight(height, x, z, level);
		return t > 0.0f ? h + t * (TerrainGridHeight(height, x, z, level + 1) - h) : h;
	}
}
