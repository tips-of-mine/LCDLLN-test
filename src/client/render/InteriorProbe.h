#pragma once

// METEO.1 — sonde de lumière locale des salles closes (salle de l'Oracle, salle des Échos).
//
// L'éclairage ambiant du jeu vient du ciel (sonde IBL capturée sur le ciel) : juste dehors, faux
// dans une salle fermée. Cette sonde donne à la salle SA lumière ambiante, calculée à partir
// des lumières qui s'y trouvent réellement (torches, cristaux) : pour chacune des six
// directions, la teinte et la force de la lumière renvoyée par les murs de ce côté. Elle sert à
// la lumière diffuse et aux reflets (lighting.frag, uShadow.roomProbe).
//
// Ce n'est pas une photo de la salle (cubemap) : six couleurs suffisent pour une lumière
// ambiante douce, ne coûtent rien au GPU et suivent les torches en direct. Le niveau moyen reste
// celui validé en jeu (ORA-57) ; la sonde y ajoute la teinte et la direction.
//
// Module pur : testé par tests/InteriorProbeTests.cpp.

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace engine::render
{
	/// Lumière d'une salle vue par la sonde.
	struct InteriorProbeLight
	{
		float position[3];
		float color[3];
		float intensity;
	};

	/// Six couleurs : +X, −X, +Y, −Y, +Z, −Z (rgb linéaire, w libre) — std140.
	struct InteriorProbe
	{
		float axis[6][4];
	};

	/// Lueur propre d'une salle close (cristaux), avant les torches : valeur validée ORA-57.
	inline constexpr float kRoomGlow[3] = { 0.055f, 0.070f, 0.100f };

	/// Calcule la sonde au point (\p x, \p y, \p z). Sans lumière : lueur d'avant, plus sombre
	/// vers le bas. \param radiusM rayon de la salle (m) : portée de la lumière renvoyée.
	inline InteriorProbe ComputeInteriorProbe(const InteriorProbeLight* lights, size_t count,
		float x, float y, float z, float radiusM)
	{
		constexpr float kDirs[6][3] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 } };
		InteriorProbe out{};
		float sum[6][3]{};
		float total = 0.0f; // luminance cumulée, toutes directions
		const float r2 = std::max(radiusM * radiusM * 0.25f, 1.0f);
		for (size_t i = 0; i < count; ++i)
		{
			const InteriorProbeLight& l = lights[i];
			const float d[3] = { l.position[0] - x, l.position[1] - y, l.position[2] - z };
			const float len = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
			const float power = std::max(l.intensity, 0.0f) / (1.0f + len * len / r2);
			if (!(power > 0.0f) || !std::isfinite(power))
				continue;
			for (int a = 0; a < 6; ++a)
			{
				// Lobe large : une torche éclaire surtout son côté, un peu tout le reste.
				const float c = len > 1e-3f ? (d[0] * kDirs[a][0] + d[1] * kDirs[a][1] + d[2] * kDirs[a][2]) / len : 0.0f;
				const float w = power * (0.35f + 0.65f * std::max(0.0f, 0.5f + 0.5f * c));
				for (int k = 0; k < 3; ++k)
					sum[a][k] += std::max(l.color[k], 0.0f) * w;
				total += w * (0.2126f * l.color[0] + 0.7152f * l.color[1] + 0.0722f * l.color[2]);
			}
		}
		const float glowLum = 0.2126f * kRoomGlow[0] + 0.7152f * kRoomGlow[1] + 0.0722f * kRoomGlow[2];
		// Torches : la moitié du niveau moyen, l'autre moitié reste la lueur froide des cristaux.
		const float torch = total > 1e-4f ? 0.5f : 0.0f;
		const float gain = total > 1e-4f ? glowLum * 6.0f / total : 0.0f;
		for (int a = 0; a < 6; ++a)
		{
			const float up = 0.65f + 0.35f * (kDirs[a][1] * 0.5f + 0.5f);
			for (int k = 0; k < 3; ++k)
				out.axis[a][k] = kRoomGlow[k] * up * (1.0f - torch) + sum[a][k] * gain * torch;
			out.axis[a][3] = 0.0f;
		}
		return out;
	}
}
