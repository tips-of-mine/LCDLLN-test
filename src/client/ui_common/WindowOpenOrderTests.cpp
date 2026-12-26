// HUD-21 et TXT-12 (25/12/2026) — Échap ferme la dernière fenêtre ouverte (WindowOpenOrder.h) ;
// article de l'invite « parler à » (TalkPrompt.h).

#include "src/client/ui_common/TalkPrompt.h"
#include "src/client/ui_common/WindowOpenOrder.h"

#include <cstdio>

int main()
{
	int fail = 0;
	auto check = [&fail](bool cond, const char* msg) { if (!cond) { std::printf("FAIL: %s\n", msg); ++fail; } };
	engine::client::WindowOpenOrder<3> order;
	check(order.Top() == -1, "aucune fenetre");
	order.Update({ true, false, false });
	order.Update({ true, false, true });
	check(order.Top() == 2, "la derniere ouverte est devant");
	order.Update({ true, true, true });
	check(order.Top() == 1, "une troisieme passe devant");
	order.Update({ true, false, true });
	check(order.Top() == 2, "fermee : on retrouve la precedente");
	order.Update({ false, false, true });
	order.Update({ true, false, true });
	check(order.Top() == 0, "rouverte : elle repasse devant");
	order.Update({ false, false, false });
	check(order.Top() == -1, "toutes fermees");

	// TXT-12 — article de l'invite « parler à ».
	using engine::client::TalkPrompt;
	check(TalkPrompt("Armurier") == "E : parler à l'armurier", "elision");
	check(TalkPrompt("Garde du guet") == "E : parler au garde du guet", "masculin");
	check(TalkPrompt("Prêtresse") == "E : parler à la prêtresse", "feminin");
	check(TalkPrompt("Vaelthârn") == "E : parler à Vaelthârn", "nom propre garde tel quel");
	if (fail == 0) std::printf("window_open_order_tests: OK\n");
	return fail == 0 ? 0 : 1;
}
