// fall_tracker_tests — v1.0.148 : dégâts de chute (l'eau amortit) et défi du plongeoir de
// Magistrya (LORE_BD §16.74). Pattern repo : int main() + vérifications + code retour.

#include "src/shardd/world/FallTracker.h"
#include "src/shared/network/ReplicationTypes.h"

#include <cstdio>
#include <string>

namespace
{
	int g_fail = 0;
	void Check(bool ok, const char* what)
	{
		if (!ok) { std::printf("FAIL: %s\n", what); ++g_fail; }
	}

	using engine::server::AvatarAnimState;
	using engine::server::FallOutcome;
	using engine::server::FallResult;
	using engine::server::FallState;
	using engine::server::UpdateFall;

	constexpr uint8_t A(AvatarAnimState s) { return static_cast<uint8_t>(s); }

	/// Jeu de défis : aiguille en (0, 0), sommet à 685 m, lac à 83,4 m, socle de 150 m, lac de
	/// 320 m, bout du plongeoir en (-37.5, 0), départ admis à 12 m.
	const char* kJson = R"({
		"schema_version": 1, "world": "royaumes",
		"challenges": [
			{ "id": "saut_magistrya", "city": "magistrya", "exploit_code": "exploit_six_cents_metres_de_foi",
			  "exploit_title": "Six Cents Mètres de Foi", "center_x": 0, "center_z": 0, "summit_y": 685,
			  "water_y": 83.4, "socle_radius_m": 150, "lake_radius_m": 320, "board_tip_x": -37.5,
			  "board_tip_z": 0, "start_radius_m": 12 },
			{ "id": "incomplet", "exploit_code": "", "center_x": 0, "center_z": 0, "summit_y": 1, "water_y": 0,
			  "socle_radius_m": 1, "lake_radius_m": 2, "board_tip_x": 0, "board_tip_z": 0, "start_radius_m": 1 }
		]
	})";

	/// Simule une chute de (x0, y0) vers (x1, y1) : saut, n échantillons en l'air, puis \p end.
	FallResult Fall(FallState& st, float x0, float y0, float x1, float y1, AvatarAnimState end, uint16_t epochEnd = 0)
	{
		(void)UpdateFall(st, true, A(AvatarAnimState::Run), x0, y0, 0.0f, 0);
		(void)UpdateFall(st, true, A(AvatarAnimState::Jump), x0, y0 + 0.6f, 0.0f, 0);
		for (int k = 1; k <= 10; ++k)
		{
			const float t = static_cast<float>(k) / 10.0f;
			(void)UpdateFall(st, true, A(AvatarAnimState::Fall), x0 + (x1 - x0) * t, y0 + (y1 - y0) * t, 0.0f, 0);
		}
		return UpdateFall(st, true, A(end), x1, y1, 0.0f, epochEnd);
	}
}

int main()
{
	using namespace engine::server;

	// --- Dégâts : rien sous 10 m, 6 % de la vie par mètre au-delà, borné à la vie.
	Check(FallDamage(9.9f, 1000) == 0u && FallDamage(10.0f, 1000) == 0u, "pas de degat sous 10 m");
	Check(FallDamage(15.0f, 1000) == 300u, "15 m : 30 % de la vie");
	Check(FallDamage(27.0f, 1000) == 1000u && FallDamage(600.0f, 1000) == 1000u, "27 m et plus : mortel");
	Check(FallDamage(10.01f, 1000) >= 1u && FallDamage(50.0f, 0) == 0u, "au moins 1 point au-dela, rien sans vie");

	// --- Suivi : chute de 20 m sur la terre, de 600 m dans l'eau.
	{
		FallState st;
		const FallResult r = Fall(st, 0.0f, 100.0f, 5.0f, 80.0f, AvatarAnimState::Land);
		Check(r.outcome == FallOutcome::LandedGround && r.heightMeters > 20.5f && r.heightMeters < 20.7f,
			"chute de 20 m (+ saut) sur la terre");
		Check(!st.airborne, "suivi termine a l'arrivee");
	}
	{
		FallState st;
		const FallResult r = Fall(st, -37.0f, 685.0f, -200.0f, 83.0f, AvatarAnimState::SwimIdle);
		Check(r.outcome == FallOutcome::LandedWater && r.heightMeters > 600.0f, "chute de 600 m dans l'eau");
		Check(r.peakY > 685.5f && r.peakX < -36.9f, "depart retenu au point le plus haut");
	}
	{
		// Téléport pendant la chute (époque changée) : pas de chute.
		FallState st;
		const FallResult r = Fall(st, 0.0f, 300.0f, 0.0f, 100.0f, AvatarAnimState::Land, 3);
		Check(r.outcome == FallOutcome::None, "teleporte pendant la chute : rien");
	}
	{
		// Mort / bateau / vol de MJ en plein vol : suivi remis à zéro, aucune issue ensuite.
		FallState st;
		(void)UpdateFall(st, true, A(AvatarAnimState::Fall), 0.0f, 300.0f, 0.0f, 0);
		(void)UpdateFall(st, false, A(AvatarAnimState::Fall), 0.0f, 200.0f, 0.0f, 0);
		const FallResult r = UpdateFall(st, true, A(AvatarAnimState::Land), 0.0f, 100.0f, 0.0f, 0);
		Check(r.outcome == FallOutcome::None, "suivi inactif : aucune chute");
	}
	{
		// Marche (aucun état en l'air) : jamais de chute, même en descendant un escalier.
		FallState st;
		FallResult r{};
		for (int k = 0; k < 50; ++k)
		{
			const FallResult q = UpdateFall(st, true, A(AvatarAnimState::Walk), 0.0f, 300.0f - k * 0.5f, 0.0f, 0);
			if (q.outcome != FallOutcome::None) r = q;
		}
		Check(r.outcome == FallOutcome::None, "descente d'escalier : pas de chute");
	}

	// --- Défis de saut.
	JumpChallenges jc;
	std::string err;
	Check(jc.AddFromText(kJson, err) && jc.Count() == 1u, "defis : JSON lu, defi incomplet ignore");
	Check(!jc.AddFromText("{ \"schema_version\": 2 }", err) && jc.Count() == 1u, "defis : schema inconnu refuse");
	if (jc.Count() == 1u)
	{
		const std::string code = jc.All().front().exploitCode;
		Check(code == "exploit_six_cents_metres_de_foi", "defis : code de l'exploit");
		{
			FallState st;
			const FallResult r = Fall(st, -37.0f, 685.0f, -200.0f, 83.0f, AvatarAnimState::SwimForward);
			Check(jc.Match(r, -200.0f, 0.0f) != nullptr, "plongeoir -> lac : exploit");
		}
		{
			FallState st;
			const FallResult r = Fall(st, -37.0f, 685.0f, -140.0f, 85.0f, AvatarAnimState::Land);
			Check(jc.Match(r, -140.0f, 0.0f) == nullptr, "plongeoir -> socle (terre) : pas d'exploit");
		}
		{
			FallState st;
			const FallResult r = Fall(st, 20.0f, 685.0f, 200.0f, 83.0f, AvatarAnimState::SwimIdle);
			Check(jc.Match(r, 200.0f, 0.0f) == nullptr, "depart hors du plongeoir : pas d'exploit");
		}
		{
			FallState st;
			const FallResult r = Fall(st, -37.0f, 400.0f, -200.0f, 83.0f, AvatarAnimState::SwimIdle);
			Check(jc.Match(r, -200.0f, 0.0f) == nullptr, "depart sous le sommet : pas d'exploit");
		}
		{
			FallState st;
			const FallResult r = Fall(st, -37.0f, 685.0f, -400.0f, 60.0f, AvatarAnimState::SwimIdle);
			Check(jc.Match(r, -400.0f, 0.0f) == nullptr, "arrivee hors du lac : pas d'exploit");
		}
	}

	if (g_fail == 0) std::printf("fall_tracker_tests : OK\n");
	return g_fail == 0 ? 0 : 1;
}
