// CMB-09 / CMB-10 — réaction d'un PNJ paisible frappé (règles pures).
#include "src/shardd/gameplay/creature/NpcReaction.h"

#include <cmath>
#include <cstdio>

namespace
{
	int g_failed = 0;
	void Check(bool ok, const char* what)
	{
		if (!ok) ++g_failed;
		std::printf("[%s] %s\n", ok ? "OK" : "FAIL", what);
	}
}

int main()
{
	using namespace engine::server::npc_reaction;
	Check(Respond(1u, 85u, 90u) == Response::Warn && Respond(2u, 70u, 90u) == Response::Warn, "deux premiers coups : il demande d'arreter");
	Check(Respond(3u, 60u, 90u) == Response::Flee, "au troisieme : il fuit");
	Check(Respond(1u, 20u, 90u) == Response::Flee, "gravement blesse d'un coup : il fuit tout de suite");
	Check(GuardDamage(1u, 100u, 0.07f) == 7u && GuardDamage(14u, 100u, 0.07f) == 14u && GuardDamage(1u, 1000u, 0.07f) == 70u
		&& GuardDamage(3u, 100u, -1.0f) == 3u, "garde : dangereux a tous les niveaux");
	Check(!GuardsStrike(4u) && GuardsStrike(5u), "gardes : menace d'abord, frappent au cinquieme coup");
	Check(RespondToTheft(1u) == TheftResponse::Grumble && RespondToTheft(2u) == TheftResponse::CallGuards
		&& RespondToTheft(3u) == TheftResponse::GuardsStrike && RespondToTheft(9u) == TheftResponse::GuardsStrike, "vol de poules : garde appelee des la deuxieme");
	{
		float x = 1.0f, z = 0.0f; // agresseur a l'ouest
		FleeTowards(x, z, 20.0f, 20.0f);
		const bool ahead = x > 0.5f && z > 0.3f && std::fabs(x * x + z * z - 1.0f) < 1e-3f;
		x = 1.0f; z = 0.0f;
		FleeTowards(x, z, -40.0f, 10.0f); // garde derriere l'agresseur
		Check(ahead && x >= 0.0f && z > 0.0f, "fuite vers le garde, jamais vers l'agresseur");
		x = 0.0f; z = 1.0f;
		FleeTowards(x, z, 1.0f, 1.0f);
		Check(x == 0.0f && z == 1.0f, "pres du garde : il s'eloigne simplement");
	}
	bool spoken = true;
	for (uint64_t seed = 0; seed < 9; ++seed)
		spoken = spoken && !WarnLine(1u, seed).empty() && WarnLine(1u, seed) != WarnLine(2u, seed)
			&& !FleeLine(seed).empty() && !GuardLine(seed).empty() && !GuardWarnLine(seed).empty()
			&& !TheftLine(TheftResponse::Grumble, seed).empty() && TheftLine(TheftResponse::CallGuards, seed) != TheftLine(TheftResponse::Grumble, seed)
			&& GuardTheftLine(true, seed) != GuardTheftLine(false, seed);
	Check(spoken, "chaque reaction a sa replique");
	std::printf(g_failed == 0 ? "[ALL OK] NpcReactionTests\n" : "[FAILED] %d\n", g_failed);
	return g_failed == 0 ? 0 : 1;
}
