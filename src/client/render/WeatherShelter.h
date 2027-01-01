#pragma once

// METEO.1 — abri de la pluie et de la neige : carte des hauteurs où elles s'arrêtent.
//
// Grille carrée de 64 × 64 cases d'un mètre autour de la caméra. Chaque case garde la hauteur
// de la surface la plus haute : le sol, ou le toit, la toile ou l'étage au-dessus. Le shader
// (weather_fx.vert) efface toute goutte sous cette hauteur : il ne pleut donc ni dans une
// maison, ni sous une tente, ni sous un auvent, et les éclaboussures se posent dessus.
//
// Module pur (aucune dépendance Vulkan) : testé par tests/WeatherShelterTests.cpp.

#include "src/shared/math/Math.h"

#include <array>
#include <cstdint>
#include <functional>
#include <string_view>

namespace engine::render
{
	class WeatherShelter final
	{
	public:
		static constexpr int kSize = 64;          ///< cases par côté (weather_fx.vert : même valeur)
		static constexpr float kCellM = 1.0f;     ///< côté d'une case (m)
		static constexpr float kNoGround = -1.0e6f; ///< hauteur inconnue : rien n'arrête la pluie

		/// Recentre la grille sur (\p x, \p z) et la remplit avec le sol. \param ground hauteur du
		/// sol (m) au point donné, repère de rendu.
		void Reset(float x, float z, const std::function<float(float, float)>& ground);

		/// Même calcul, étalé sur plusieurs images (METEO.2) : Begin recentre la grille sans la
		/// remplir, puis FillRows remplit \p count rangées à partir de \p firstRow.
		/// \return la rangée suivante à remplir ; kSize quand le sol est complet.
		void Begin(float x, float z);
		int FillRows(int firstRow, int count, const std::function<float(float, float)>& ground);

		/// Origine flottante du monde : la grille suit le décor de (\p dx, \p dz).
		void Translate(float dx, float dz) { m_originX += dx; m_originZ += dz; }

		/// Ajoute une pièce couvrante : boîte locale [\p lo, \p hi] placée par \p model. Seule son
		/// empreinte au sol compte. La hauteur retenue est au tiers bas de la pièce : au-dessus,
		/// la pente du toit cache elle-même la pluie (test de profondeur).
		void AddCover(const engine::math::Mat4& model, const engine::math::Vec3& lo, const engine::math::Vec3& hi);

		/// Ajoute un volume clos cylindrique (salle creusée dans le rocher) : \p topY = voûte.
		void AddRoom(float x, float z, float radiusM, float topY);

		/// Hauteur de la surface en (\p x, \p z) ; kNoGround hors de la grille.
		float SurfaceAt(float x, float z) const;

		/// Vrai si le point est sous une surface (à plus de 30 cm dessous).
		bool IsSheltered(float x, float y, float z) const { return y < SurfaceAt(x, z) - 0.3f; }

		float OriginX() const { return m_originX; } ///< coin (−X, −Z) de la grille
		float OriginZ() const { return m_originZ; }
		const std::array<float, kSize * kSize>& Heights() const { return m_heights; }

		/// Vrai si \p meshPath est une pièce qui abrite (toit, voûte, tente, auvent, étage).
		static bool IsCoverMesh(std::string_view meshPath);

	private:
		std::array<float, kSize * kSize> m_heights{};
		float m_originX = 0.0f;
		float m_originZ = 0.0f;
	};
}
