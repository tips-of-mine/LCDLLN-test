#pragma once

// Tissus au vent (playtest du camp de l'Oracle, ORA-01/02, 12/12/2026).
//
// Les étoffes des décors instanciés (matériaux MI_Decor_Cloth_*) flottent au vent dans
// gbuffer_geometry.vert. Le vent passe par les deux mots libres des push constants de la
// GeometryPass (aucun nouveau descripteur, aucun changement de format de mesh) :
//   - padding1 = bits du float (temps + 1) : 0 = lot immobile (tout autre lot que les
//     étoffes, et tous les autres chemins de dessin, qui laissent ce mot à 0) ;
//   - padding2 = direction (16 bits de poids faible, angle 0..2π) | force (16 bits de poids
//     fort, en millièmes, 0..65,535).
// Le poids de chaque sommet vient de COLOR_0 : poids = 1 − alpha. Les meshes sans COLOR_0
// (alpha 1 par défaut, StaticVertex) ne bougent jamais.
//
// Ce fichier est pur (aucune dépendance Vulkan) : il est testé par cloth_wind_tests et
// doit rester aligné sur le décodage de gbuffer_geometry.vert.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace engine::render
{
	/// Force maximale encodable (unités arbitraires du shader, 1 = brise ordinaire).
	inline constexpr float kClothWindStrengthMax = 65.535f;

	/// Encode le temps de l'animation (s, >= 0) pour padding1 : bits de (t + 1). Le
	/// décalage de 1 garantit un mot non nul (0 est réservé à « lot immobile »).
	/// Un temps négatif ou non fini est ramené à 0.
	inline uint32_t PackClothWindTime(float timeSec)
	{
		const float t = (std::isfinite(timeSec) && timeSec > 0.0f) ? timeSec : 0.0f;
		const float v = t + 1.0f;
		uint32_t bits = 0;
		std::memcpy(&bits, &v, sizeof(bits));
		return bits;
	}

	/// Décode padding1 (miroir du shader) : temps en s, ou -1 si le mot vaut 0.
	inline float UnpackClothWindTime(uint32_t bits)
	{
		if (bits == 0u) return -1.0f;
		float v = 0.0f;
		std::memcpy(&v, &bits, sizeof(v));
		return v - 1.0f;
	}

	/// Encode la direction du vent (plan XZ, non forcément normalisée) et sa force pour
	/// padding2. Direction nulle -> angle 0 (+X). Force bornée à [0, kClothWindStrengthMax].
	inline uint32_t PackClothWindVector(float dirX, float dirZ, float strength)
	{
		constexpr float kTwoPi = 6.28318530718f;
		float ang = (dirX == 0.0f && dirZ == 0.0f) ? 0.0f : std::atan2(dirZ, dirX);
		if (ang < 0.0f) ang += kTwoPi;
		const uint32_t a = static_cast<uint32_t>(std::lround(ang / kTwoPi * 65535.0f)) & 0xFFFFu;
		const float s = std::isfinite(strength) ? std::clamp(strength, 0.0f, kClothWindStrengthMax) : 0.0f;
		const uint32_t f = static_cast<uint32_t>(std::lround(s * 1000.0f)) & 0xFFFFu;
		return a | (f << 16);
	}

	/// Décode padding2 (miroir du shader) : direction unitaire XZ et force.
	inline void UnpackClothWindVector(uint32_t packed, float& dirX, float& dirZ, float& strength)
	{
		constexpr float kTwoPi = 6.28318530718f;
		const float ang = static_cast<float>(packed & 0xFFFFu) / 65535.0f * kTwoPi;
		dirX = std::cos(ang);
		dirZ = std::sin(ang);
		strength = static_cast<float>(packed >> 16) / 1000.0f;
	}

	/// METEO.1 — force du vent sur les étoffes et les feuillages selon la vitesse du vent (m/s) :
	/// \p base pour une brise de 4 m/s, presque rien par temps calme, ×3 au plus en tempête.
	inline float ClothWindStrengthForSpeed(float base, float speedMps)
	{
		const float v = std::isfinite(speedMps) ? speedMps : 4.0f;
		return std::clamp(base * std::clamp(v / 4.0f, 0.3f, 3.0f), 0.0f, kClothWindStrengthMax);
	}

	/// METEO.1 — vitesse d'écoulement de l'horloge du vent (1 = brise). Les battements accélèrent
	/// quand le vent forcit : l'accélération est intégrée ici dans le temps et non multipliée
	/// dans le shader, sinon un changement de vent après une heure de jeu ferait défiler des
	/// centaines de battements d'un coup.
	inline float ClothWindClockRate(float strength)
	{
		return 0.8f + 0.2f * std::clamp(std::isfinite(strength) ? strength : 1.0f, 0.0f, 3.0f);
	}

	/// METEO.1 — marque l'horloge \p timeBits comme celle d'un feuillage (bit de signe) : le
	/// shader plie alors la plante selon sa hauteur au lieu de lire le poids d'étoffe.
	inline uint32_t PackFoliageWindTime(uint32_t timeBits) { return timeBits | 0x80000000u; }
}
