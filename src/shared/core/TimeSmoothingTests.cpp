// Playtest du 18/12/2026 — lissage du pas de temps (engine::core::Time::SetDeltaSmoothingFrames).
// Vérifie : un pas alternant 7,7 / 25,7 ms est lissé vers 16,7 ms ; le temps total reste exact ;
// un vrai à-coup passe tel quel ; sans lissage, le pas brut est rendu.

#include "src/shared/core/Time.h"

#include <cmath>
#include <iostream>

namespace
{
	int g_failures = 0;

	void Check(bool ok, const char* what)
	{
		if (!ok)
		{
			++g_failures;
			std::cerr << "[FAIL] " << what << "\n";
		}
	}
}

int main()
{
	{
		engine::core::Time t;
		t.AdvanceWithRawDelta(0.0077);
		Check(std::fabs(t.DeltaSeconds() - 0.0077) < 1e-9, "sans lissage : pas brut");
	}
	{
		engine::core::Time t;
		t.SetDeltaSmoothingFrames(4);
		double rawSum = 0.0, outSum = 0.0, maxDev = 0.0;
		for (int i = 0; i < 400; ++i)
		{
			const double raw = (i % 2 == 0) ? 0.0077 : 0.0257;
			t.AdvanceWithRawDelta(raw);
			rawSum += raw;
			outSum += t.DeltaSeconds();
			if (i > 8)
				maxDev = std::fmax(maxDev, std::fabs(t.DeltaSeconds() - 0.0167));
		}
		Check(maxDev < 0.0015, "pas alternant 7,7 / 25,7 ms lisse vers 16,7 ms");
		Check(std::fabs(rawSum - outSum) < 0.03, "temps total conserve (ecart borne)");
		// Vrai à-coup : 80 ms passent tels quels.
		t.AdvanceWithRawDelta(0.08);
		Check(std::fabs(t.DeltaSeconds() - 0.08) < 1e-9, "a-coup de 80 ms rendu tel quel");
	}
	{
		// 02/01/2027 (journal de jeu) : pas de 1 puis 31 ms, et 1, 1 puis 48 ms, écran à 60 i/s.
		const double patterns[2][3] = { { 0.001, 0.031, 0.0 }, { 0.001, 0.001, 0.048 } };
		for (int p = 0; p < 2; ++p)
		{
			engine::core::Time t;
			t.SetDeltaSmoothingFrames(12);
			const int period = p == 0 ? 2 : 3;
			double rawSum = 0.0, outSum = 0.0, maxDev = 0.0;
			for (int i = 0; i < 600; ++i)
			{
				const double raw = patterns[p][i % period];
				t.AdvanceWithRawDelta(raw);
				rawSum += raw;
				outSum += t.DeltaSeconds();
				if (i > 60)
					maxDev = std::fmax(maxDev, std::fabs(t.DeltaSeconds() - 0.0163));
			}
			Check(maxDev < 0.0025, "pas tres irreguliers lisses : plus de mouvement saccade");
			Check(std::fabs(rawSum - outSum) < 0.06, "pas irreguliers : temps total conserve");
		}
	}
	{
		engine::core::Time t;
		t.SetDeltaSmoothingFrames(1);
		t.AdvanceWithRawDelta(0.0257);
		Check(std::fabs(t.DeltaSeconds() - 0.0257) < 1e-9, "lissage 1 image = desactive");
	}
	if (g_failures == 0)
		std::cout << "[time_smoothing_tests] OK\n";
	return g_failures == 0 ? 0 : 1;
}
