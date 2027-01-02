#pragma once

// METEO.2 (01/01/2027) — empreintes de pas dans la neige et paramètres « météo au sol » lus par
// lighting.frag (binding 13) : manteau de neige, flaques, ciel couvert, abri et empreintes.
//
// Empreintes VISUELLES, propres à ce client : chaque personnage qui marche près de la caméra en
// laisse une par pas ; elles s'effacent en moins de 30 s. Elles sont rangées par case d'un mètre
// (même grille que WeatherShelter) : un pixel ne teste que les quatre plus récentes de sa case.
//
// Module pur (aucune dépendance Vulkan) : testé par tests/SnowTracksTests.cpp.

#include "src/client/render/WeatherShelter.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace engine::render
{
	/// Une empreinte (std430, 32 octets : identique dans lighting.frag).
	struct SnowPrintGpu
	{
		float positionStrength[4]; ///< xyz (repère de rendu, m), w = netteté [0, 1]
		float axisSize[4];         ///< xy = direction du pied (x, z unitaire), zw = demi-longueur et demi-largeur (m)
	};
	static_assert(sizeof(SnowPrintGpu) == 32, "SnowPrintGpu : 32 octets (lighting.frag)");

	/// En-tête du tampon (std430, 128 octets), suivi des hauteurs, des cases puis des empreintes.
	struct WeatherGroundHeader
	{
		float snow[4] = { 0.0f, 0.0f, 100000.0f, 60.0f }; ///< manteau partout, manteau en altitude, limite de neige (m), demi-bande (m)
		float ground[4] = { 0.0f, 0.0f, 0.0f, 0.0f };     ///< sol mouillé, 1 = neige ou pluie au sol à calculer, décalage XZ du motif (m)
		float sky[4] = { 0.0f, 0.0f, 0.0f, 0.0f };        ///< rgb du ciel couvert, part [0, 1]
		float grid[4] = { 0.0f, 0.0f, 1.0f, 0.0f };       ///< coin XZ de la grille, côté d'une case (m), cases par côté (0 = aucune)
		float extra[4] = { 0.0f, 0.0f, 0.0f, 0.0f };      ///< x = 1 s'il y a des empreintes
		float mist[4] = { 0.0f, 0.0f, 0.0f, 0.0f };       ///< brume au sol [0, 1], altitude de référence (m), nappes [0, 1], irrégularité du brouillard [0, 1]
		float mistDrift[4] = { 0.0f, 0.0f, 0.0f, 0.0f };  ///< xy = dérive cumulée des nappes (m)
		float mistColor[4] = { 0.0f, 0.0f, 0.0f, 0.0f };  ///< rgb
	};
	static_assert(sizeof(WeatherGroundHeader) == 128, "WeatherGroundHeader : 128 octets (lighting.frag)");

	class SnowTracks final
	{
	public:
		static constexpr size_t kMaxPrints = 512;     ///< au-delà, les plus anciennes disparaissent
		static constexpr size_t kPrintsPerCell = 4;
		static constexpr float kLifeSeconds = 25.0f;  ///< moins de 30 s (choix du propriétaire, 01/01/2027)
		static constexpr float kFadeSeconds = 10.0f;  ///< effacement progressif, compris dans la durée
		static constexpr size_t kCells = static_cast<size_t>(WeatherShelter::kSize) * WeatherShelter::kSize;
		/// Numéros d'empreinte (1 = la première, 0 = aucune), quatre par case, la plus récente d'abord.
		using CellTable = std::array<uint16_t, kCells * kPrintsPerCell>;

		/// Vieillit les empreintes et oublie les marcheurs qui ne sont plus suivis.
		void Tick(float deltaSeconds);

		/// Suit un marcheur posé au sol en (\p x, \p y, \p z) (pieds). Une empreinte tous les
		/// \p strideM mètres, pied gauche puis pied droit. \param onSnow faux : suivi sans trace.
		/// \param footLengthM longueur du pied (0,28 pour un humain).
		void Walk(uint64_t walkerId, float x, float y, float z, bool onSnow, float strideM = 0.72f, float footLengthM = 0.28f);

		/// Origine flottante du monde : décale tout de (\p dx, \p dz).
		void Translate(float dx, float dz);
		void Clear();

		size_t Count() const { return m_prints.size(); }

		/// Écrit les empreintes et le rangement par case de la grille de coin (\p originX, \p originZ).
		void Build(float originX, float originZ, std::vector<SnowPrintGpu>& outPrints, CellTable& outCells) const;

	private:
		struct Print
		{
			float x = 0.0f, y = 0.0f, z = 0.0f;
			float dirX = 0.0f, dirZ = 1.0f;
			float halfLength = 0.14f, halfWidth = 0.055f;
			float age = 0.0f;
		};
		struct Walker
		{
			float x = 0.0f, z = 0.0f;  ///< dernier appui
			float idle = 0.0f;         ///< depuis le dernier appel à Walk (s)
			bool left = false;
		};
		std::vector<Print> m_prints;   ///< de la plus ancienne à la plus récente
		std::unordered_map<uint64_t, Walker> m_walkers;
	};
}
