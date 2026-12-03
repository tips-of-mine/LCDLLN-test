// Lot 3.4 — tests de l'annuaire des groupes du master.
#include "src/masterd/Groups/GroupDirectory.h"

#include <cstdio>

namespace
{
	int g_fail = 0;
	void Check(bool c, const char* what)
	{
		if (!c)
		{
			std::printf("[FAIL] %s\n", what);
			++g_fail;
		}
	}
}

int main()
{
	using engine::server::groups::GroupDirectory;
	GroupDirectory d;
	d.SetPresence(1, 10, "Wismerhill", 1);
	d.SetPresence(2, 20, "Pile-ou-Face", 1);
	d.SetPresence(3, 30, "Fey", 1001);
	d.SetPresence(4, 40, "Absent", 0);

	uint64_t invitee = 0;
	Check(!d.Invite(1, "absent", 0, invitee).ok, "invitation : hors ligne refusee");
	Check(!d.Invite(1, "wismerhill", 0, invitee).ok, "invitation : soi-meme refusee");
	Check(d.Invite(1, "pile-ou-face", 0, invitee).ok && invitee == 2, "invitation par nom (casse ignoree)");
	Check(!d.Invite(1, "Pile-ou-Face", 0, invitee).ok, "invitation deja en attente");
	auto acc = d.Accept(2, 1000);
	Check(acc.ok && acc.touchedGroups.size() == 1, "acceptation : groupe cree");
	const auto* g = d.GroupOfCharacter(1);
	Check(g && g->leaderCharacterId == 1 && g->members.size() == 2, "groupe : chef et deux membres");

	// Invitation d'un joueur d'un autre shard (shard d'instances).
	Check(d.Invite(1, "Fey", 1000, invitee).ok && invitee == 3, "invitation entre shards");
	Check(!d.Accept(3, 1000 + GroupDirectory::kInviteTtlMs + 2000).ok, "invitation expiree");
	Check(d.Invite(1, "Fey", 5000, invitee).ok, "nouvelle invitation apres expiration");
	Check(!d.Invite(2, "Absent", 5000, invitee).ok, "non-chef ne peut pas inviter");
	Check(d.Accept(3, 5001).ok && d.GroupOfCharacter(3) && d.GroupOfCharacter(3)->members.size() == 3, "trois membres");

	// Hors ligne : reste dans le groupe ; stats relayées.
	Check(d.SetOffline(3) == g->id && d.GroupOfCharacter(3) != nullptr, "hors ligne : reste membre");
	Check(d.UpdateStats(2, 50, 100, 0, 0) == g->id && d.UpdateStats(2, 50, 100, 0, 0) == 0u, "stats : changement seul signale");

	// Chef qui quitte : un membre en ligne prend la main.
	auto lv = d.Leave(1);
	g = d.GroupOfCharacter(2);
	Check(lv.ok && g && g->leaderCharacterId == 2, "chef parti : membre en ligne promu");
	Check(!d.Kick(3, "Pile-ou-Face").ok, "exclusion par non-chef refusee");
	auto kick = d.Kick(2, "fey");
	Check(kick.ok && d.GroupCount() == 0u && d.GroupOfCharacter(2) == nullptr && kick.removedCharacters.size() == 2,
		"exclusion : groupe d'un seul membre dissous");
	Check(!d.SetLootMode(2, 1).ok, "mode de butin sans groupe refuse");

	if (g_fail == 0)
		std::printf("group_directory_tests : OK\n");
	return g_fail == 0 ? 0 : 1;
}
