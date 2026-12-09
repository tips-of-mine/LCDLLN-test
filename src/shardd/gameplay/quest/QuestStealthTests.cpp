// quest_stealth_tests — règles de l'infiltration (lot 3 bis du 09/12/2026). Module pur.
// Pattern repo : int main() + vérifications + code retour.

#include "src/shardd/gameplay/quest/QuestStealth.h"

#include <cmath>
#include <cstdio>

using engine::server::InVisionCone;
using engine::server::StealthGauge;
using engine::server::StealthRange;
using engine::server::ZoneAlert;
using engine::server::ZoneAlertState;

namespace
{
	int g_fail = 0;
	void Check(bool ok, const char* what)
	{
		if (!ok) { std::printf("FAIL: %s\n", what); ++g_fail; }
	}
	const float kPi = 3.14159265358979f;
}

int main()
{
	// --- Cône de vision. Garde en (0, 0) qui regarde vers +Z (yaw 0), cône de 120°, 14 m.
	Check(InVisionCone(0, 0, 0.0f, 120.0f, 14.0f, 0, 10), "devant le garde : vu");
	Check(!InVisionCone(0, 0, 0.0f, 120.0f, 14.0f, 0, -10), "derriere le garde : pas vu");
	Check(!InVisionCone(0, 0, 0.0f, 120.0f, 14.0f, 0, 15), "au-dela de la portee : pas vu");
	// 59° et 61° du regard, à 10 m.
	Check(InVisionCone(0, 0, 0.0f, 120.0f, 14.0f, 10.0f * std::sin(59.0f * kPi / 180.0f), 10.0f * std::cos(59.0f * kPi / 180.0f)),
		"a 59 degres : dans le cone de 120");
	Check(!InVisionCone(0, 0, 0.0f, 120.0f, 14.0f, 10.0f * std::sin(61.0f * kPi / 180.0f), 10.0f * std::cos(61.0f * kPi / 180.0f)),
		"a 61 degres : hors du cone de 120");
	// Garde tourné vers +X (yaw π/2) : même convention que les créatures du shard.
	Check(InVisionCone(5, 5, kPi * 0.5f, 120.0f, 14.0f, 15, 5) && !InVisionCone(5, 5, kPi * 0.5f, 120.0f, 14.0f, -5, 5),
		"garde tourne vers +X");
	Check(InVisionCone(0, 0, 0.0f, 120.0f, 14.0f, 0.2f, -0.3f), "au contact : toujours vu");
	Check(InVisionCone(0, 0, 0.0f, 360.0f, 14.0f, 0, -10), "cone de 360 : cercle");
	// Accroupi : moitié de la portée.
	Check(std::fabs(StealthRange(14.0f, false) - 14.0f) < 1e-4f && std::fabs(StealthRange(14.0f, true) - 7.0f) < 1e-4f,
		"portee divisee par deux accroupi");
	Check(InVisionCone(0, 0, 0.0f, 120.0f, StealthRange(14.0f, false), 0, 10)
		&& !InVisionCone(0, 0, 0.0f, 120.0f, StealthRange(14.0f, true), 0, 10), "a 10 m : vu debout, pas vu accroupi");

	// --- Jauge : pleine au bout de 3 s vu, une seule notification ; retombe en 3 s.
	{
		StealthGauge g;
		Check(!g.Update(1500, true) && std::fabs(g.Level() - 0.5f) < 1e-3f, "jauge a moitie apres 1,5 s");
		Check(!g.Update(750, false) && std::fabs(g.Level() - 0.25f) < 1e-3f, "la jauge redescend hors de vue");
		Check(!g.Update(2000, true) && !g.Detected(), "pas encore repere");
		Check(g.Update(500, true) && g.Detected() && g.Level() >= 1.0f, "repere quand la jauge est pleine");
		Check(!g.Update(500, true) && !g.Update(5000, false) && g.Detected() && g.Level() >= 1.0f,
			"repere : une seule notification, la jauge reste pleine");
		g.Reset();
		Check(!g.Detected() && g.Level() == 0.0f, "remise a zero");
	}

	// --- Alerte : un garde repère, le joueur a 8 s pour le faire taire.
	{
		ZoneAlert a;
		Check(a.State() == ZoneAlertState::Calm && !a.Update(1000, true), "zone calme");
		Check(!a.OnDetected(7, 10000) && a.State() == ZoneAlertState::Raised && a.Raiser() == 7 && a.SecondsToAlarm(10000) == 8,
			"premier garde : alerte levee, pas encore generale");
		Check(!a.OnDetected(7, 11000) && a.State() == ZoneAlertState::Raised, "le meme garde ne declenche pas l'alerte generale");
		Check(!a.Update(17999, true) && a.SecondsToAlarm(17999) == 1, "avant 8 s : toujours pas d'alerte generale");
		Check(a.Update(18000, true) && a.State() == ZoneAlertState::General && a.SecondsToAlarm(18000) == 0,
			"garde encore vivant apres 8 s : alerte generale");
		Check(!a.Update(18000 + ZoneAlert::kGeneralMs - 1, true) && a.State() == ZoneAlertState::General, "l'alerte generale dure");
		Check(!a.Update(18000 + ZoneAlert::kGeneralMs, true) && a.State() == ZoneAlertState::Calm, "puis la zone se calme");
	}
	// Le garde abattu à temps : retour au calme, rien n'est perdu.
	{
		ZoneAlert a;
		(void)a.OnDetected(3, 5000);
		Check(!a.Update(9000, false) && a.State() == ZoneAlertState::Calm && a.Raiser() == 0, "garde abattu a temps : zone calme");
		Check(!a.Update(20000, true) && a.State() == ZoneAlertState::Calm, "pas d'alerte generale ensuite");
	}
	// Un second garde repère pendant le délai : alerte générale immédiate.
	{
		ZoneAlert a;
		(void)a.OnDetected(3, 5000);
		Check(a.OnDetected(4, 6000) && a.State() == ZoneAlertState::General, "second garde : alerte generale immediate");
		Check(!a.OnDetected(5, 7000), "deja generale : pas de nouvelle notification");
	}

	if (g_fail == 0) std::printf("quest_stealth_tests OK\n");
	return g_fail == 0 ? 0 : 1;
}
