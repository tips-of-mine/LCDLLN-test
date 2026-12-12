// Playtest ORA-06 (12/12/2026) — rotation de la caméra orbitale au clavier.
//
// Vérifie OrbitalCameraController::ApplyKeyboardYaw : sens (droite = yaw croissant,
// comme une souris tirée à droite), proportionnalité au temps et à la vitesse,
// bornes de vitesse et de pas de temps, direction bornée à [-1, 1], aucune
// rotation sans touche, pitch inchangé, getters Forward/Right à jour.

#include "src/client/render/Camera.h"

#include <cmath>
#include <cstdio>

using engine::render::Camera;
using engine::render::OrbitalCameraController;

namespace
{
	int g_fail = 0;

	/// Enregistre un échec si \p cond est faux.
	void Check(bool cond, const char* msg)
	{
		if (!cond)
		{
			std::printf("FAIL: %s\n", msg);
			++g_fail;
		}
	}

	/// Égalité approchée (radians).
	bool Near(float a, float b, float eps = 1e-4f) { return std::fabs(a - b) <= eps; }

	constexpr float kDeg = 3.14159265f / 180.0f;
}

int main()
{
	// 1) Droite, 120 °/s pendant 0,05 s -> +6°.
	{
		OrbitalCameraController c;
		Camera cam;
		cam.yaw = 0.0f;
		cam.pitch = 0.2f;
		c.ApplyKeyboardYaw(1.0f, 0.05, 120.0f, cam);
		Check(Near(cam.yaw, 6.0f * kDeg), "droite : +6 deg en 0,05 s a 120 deg/s");
		Check(Near(cam.pitch, 0.2f), "pitch inchange");
		Check(Near(c.GetYawRad(), cam.yaw), "yaw memorise pour les getters");
		const auto f = c.GetForwardXZ();
		Check(Near(f.x, -std::sin(cam.yaw)) && Near(f.z, -std::cos(cam.yaw)), "forward XZ suit la rotation");
	}
	// 2) Gauche : sens oppose.
	{
		OrbitalCameraController c;
		Camera cam;
		cam.yaw = 1.0f;
		c.ApplyKeyboardYaw(-1.0f, 0.05, 120.0f, cam);
		Check(Near(cam.yaw, 1.0f - 6.0f * kDeg), "gauche : -6 deg");
	}
	// 3) Aucune touche, dt nul ou negatif : rien ne bouge.
	{
		OrbitalCameraController c;
		Camera cam;
		cam.yaw = 0.5f;
		c.ApplyKeyboardYaw(0.0f, 0.05, 120.0f, cam);
		c.ApplyKeyboardYaw(1.0f, 0.0, 120.0f, cam);
		c.ApplyKeyboardYaw(1.0f, -1.0, 120.0f, cam);
		Check(Near(cam.yaw, 0.5f), "pas de rotation sans touche ni temps");
	}
	// 4) Vitesse bornee (min 30, max 360) et NaN ramene au minimum.
	{
		OrbitalCameraController c;
		Camera cam;
		c.ApplyKeyboardYaw(1.0f, 0.1, 5000.0f, cam);
		Check(Near(cam.yaw, 36.0f * kDeg), "vitesse plafonnee a 360 deg/s");
		cam.yaw = 0.0f;
		c.ApplyKeyboardYaw(1.0f, 0.1, 1.0f, cam);
		Check(Near(cam.yaw, 3.0f * kDeg), "vitesse planchee a 30 deg/s");
		cam.yaw = 0.0f;
		c.ApplyKeyboardYaw(1.0f, 0.1, std::nanf(""), cam);
		Check(Near(cam.yaw, 3.0f * kDeg), "vitesse NaN -> minimum");
	}
	// 5) Pas de temps borne (frame longue) et direction bornee.
	{
		OrbitalCameraController c;
		Camera cam;
		c.ApplyKeyboardYaw(1.0f, 2.0, 120.0f, cam);
		Check(Near(cam.yaw, 12.0f * kDeg), "dt plafonne a 0,1 s");
		cam.yaw = 0.0f;
		c.ApplyKeyboardYaw(-4.0f, 0.05, 120.0f, cam);
		Check(Near(cam.yaw, -6.0f * kDeg), "direction bornee a -1");
	}

	if (g_fail == 0) std::printf("orbital_camera_keyboard_tests : OK\n");
	return g_fail == 0 ? 0 : 1;
}
