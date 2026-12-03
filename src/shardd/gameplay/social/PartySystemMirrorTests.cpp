// Lot 3.4 — miroir des groupes tenus par le master (PartySystem::SetMirrorParty).
#include "src/shardd/gameplay/social/PartySystem.h"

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

	engine::server::PartyMember Member(uint32_t clientId, const char* name)
	{
		engine::server::PartyMember m;
		m.clientId = clientId;
		m.entityId = clientId + 100u;
		m.displayName = name;
		return m;
	}
}

int main()
{
	using namespace engine::server;
	PartySystem ps;
	Check(ps.Init(), "init");

	// Groupe local historique (sans master) d'un joueur qui rejoint ensuite un groupe du master.
	const uint32_t local = ps.CreateParty(1, "Wismerhill", 101);
	Check(local != 0u, "groupe local cree");

	// Groupe 7 du master : deux joueurs ici, un distant (chef).
	ps.SetMirrorParty(7, 0x8000'0003u, LootMode::RoundRobin, { Member(1, "Wismerhill"), Member(2, "Pile-ou-Face") },
		{ Member(0x8000'0003u, "Fey") });
	const Party* p = ps.FindPartyById(7);
	Check(p != nullptr && p->members.size() == 2 && p->remoteMembers.size() == 1, "miroir : locaux et distant");
	Check(p != nullptr && p->leaderId == 0x8000'0003u && p->lootMode == LootMode::RoundRobin, "miroir : chef distant, butin");
	Check(ps.FindPartyById(local) == nullptr, "miroir : ancien groupe local vide supprime");
	Check(ps.FindPartyByMember(2) == p && !ps.IsPartyLeader(1), "miroir : appartenance, chef non local");

	// Un joueur part sur le shard d'instances : il passe en distant.
	ps.SetMirrorParty(7, 0x8000'0003u, LootMode::RoundRobin, { Member(1, "Wismerhill") },
		{ Member(0x8000'0003u, "Fey"), Member(0x8000'0002u, "Pile-ou-Face") });
	p = ps.FindPartyById(7);
	Check(p != nullptr && p->members.size() == 1 && ps.FindPartyByMember(2) == nullptr, "miroir : membre parti");

	// Plus personne ici : le groupe disparaît du shard.
	ps.SetMirrorParty(7, 0, LootMode::FreeForAll, {}, { Member(0x8000'0003u, "Fey") });
	Check(ps.FindPartyById(7) == nullptr && ps.FindPartyByMember(1) == nullptr, "miroir : groupe retire");

	// Les identifiants locaux ne croisent pas ceux du master.
	ps.SetMirrorParty(40, 5, LootMode::FreeForAll, { Member(5, "A"), Member(6, "B") }, {});
	const uint32_t next = ps.CreateParty(9, "C", 109);
	Check(next > 40u, "identifiants locaux apres ceux du master");

	if (g_fail == 0)
		std::printf("party_system_mirror_tests : OK\n");
	return g_fail == 0 ? 0 : 1;
}
