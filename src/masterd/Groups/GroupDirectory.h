#pragma once
// Lot 3.4 — annuaire des groupes tenu par le master (décision du 03/12/2026 :
// groupes visibles d'un shard à l'autre). Autorité des groupes : les shards en
// tiennent un miroir (PartySystem) reconstruit à partir de l'état poussé ici.
//
// Clé : personnage (characters.id). Un personnage appartient à un groupe au plus ;
// un membre déconnecté reste dans son groupe (hors ligne, shardId 0) jusqu'à ce
// qu'il le quitte ou en soit exclu. Un groupe réduit à un seul membre est dissous.
//
// Pur (aucun réseau, aucune base), mono-thread (thread réseau du master) : chaque
// opération rend la liste des groupes et des personnages touchés, que l'appelant
// pousse aux shards concernés.

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace engine::server::groups
{
	/// Membre d'un groupe vu par le master.
	struct DirectoryMember
	{
		uint64_t characterId = 0;
		uint64_t accountId = 0;
		std::string name;
		uint32_t shardId = 0; ///< shard où il joue (0 = hors ligne)
		uint32_t currentHealth = 0, maxHealth = 0, currentMana = 0, maxMana = 0;
	};

	/// Groupe vu par le master.
	struct DirectoryGroup
	{
		uint32_t id = 0;
		uint64_t leaderCharacterId = 0;
		uint8_t lootMode = 0; ///< engine::network::WireLootMode
		std::vector<DirectoryMember> members;
	};

	/// Résultat d'une opération : groupes à repousser, personnages qui n'ont plus de
	/// groupe (retrait à pousser à leur shard), message pour l'auteur.
	struct DirectoryChange
	{
		bool ok = false;
		std::vector<uint32_t> touchedGroups;
		std::vector<uint64_t> removedCharacters;
		std::string message; ///< avis pour l'auteur (refus ou confirmation), vide sinon
	};

	class GroupDirectory
	{
	public:
		/// Taille maximale d'un groupe (alignée sur PartySystem::kMaxPartyMembers).
		static constexpr size_t kMaxMembers = 5;
		/// Durée de validité d'une invitation (ms).
		static constexpr uint64_t kInviteTtlMs = 60'000u;

		/// Fiche d'un personnage connu (nom affiché, compte, shard). Appelée à chaque
		/// entrée en jeu et à chaque commande : met aussi à jour le membre de son groupe.
		/// \return groupe touché (0 si le personnage n'est dans aucun groupe).
		uint32_t SetPresence(uint64_t characterId, uint64_t accountId, std::string_view name, uint32_t shardId)
		{
			Known& k = m_known[characterId];
			k.accountId = accountId;
			if (!name.empty())
				k.name = std::string(name);
			k.shardId = shardId;
			DirectoryGroup* g = GroupOf(characterId);
			if (g == nullptr)
				return 0;
			DirectoryMember* m = MemberOf(*g, characterId);
			m->shardId = shardId;
			m->accountId = accountId;
			if (!name.empty())
				m->name = std::string(name);
			return g->id;
		}

		/// Personnage hors ligne (session fermée) : il reste dans son groupe.
		/// \return groupe touché (0 si aucun).
		uint32_t SetOffline(uint64_t characterId)
		{
			if (auto it = m_known.find(characterId); it != m_known.end())
				it->second.shardId = 0;
			// Ses invitations en cours tombent.
			m_invites.erase(characterId);
			DirectoryGroup* g = GroupOf(characterId);
			if (g == nullptr)
				return 0;
			MemberOf(*g, characterId)->shardId = 0;
			return g->id;
		}

		/// Personnage connu par son nom (insensible à la casse ASCII), nullopt sinon.
		std::optional<uint64_t> FindByName(std::string_view name) const
		{
			for (const auto& [id, k] : m_known)
				if (EqualsNoCase(k.name, name))
					return id;
			return std::nullopt;
		}

		/// Shard où joue \p characterId (0 = hors ligne ou inconnu).
		uint32_t ShardOf(uint64_t characterId) const
		{
			const auto it = m_known.find(characterId);
			return it != m_known.end() ? it->second.shardId : 0u;
		}

		/// \p inviter invite \p invitee (par nom). Refus : cible inconnue ou hors ligne, soi-même,
		/// déjà groupée, invitation déjà en attente, groupe complet, inviteur non chef.
		DirectoryChange Invite(uint64_t inviter, std::string_view inviteeName, uint64_t nowMs, uint64_t& outInvitee)
		{
			DirectoryChange r;
			outInvitee = 0;
			const std::optional<uint64_t> invitee = FindByName(inviteeName);
			if (!invitee || ShardOf(*invitee) == 0u)
				return Refuse(r, "Joueur introuvable ou hors ligne.");
			if (*invitee == inviter)
				return Refuse(r, "Vous ne pouvez pas vous inviter vous-même.");
			if (GroupOf(*invitee) != nullptr)
				return Refuse(r, "Ce joueur fait déjà partie d'un groupe.");
			if (const auto it = m_invites.find(*invitee); it != m_invites.end() && nowMs <= it->second.expiresAtMs)
				return Refuse(r, "Ce joueur a déjà une invitation en attente.");
			if (const DirectoryGroup* g = GroupOf(inviter); g != nullptr)
			{
				if (g->leaderCharacterId != inviter)
					return Refuse(r, "Seul le chef du groupe peut inviter.");
				if (g->members.size() >= kMaxMembers)
					return Refuse(r, "Le groupe est complet.");
			}
			m_invites[*invitee] = Invitation{ inviter, nowMs + kInviteTtlMs };
			outInvitee = *invitee;
			r.ok = true;
			return r;
		}

		/// \p invitee accepte son invitation : entre dans le groupe de l'inviteur (créé au besoin).
		DirectoryChange Accept(uint64_t invitee, uint64_t nowMs)
		{
			DirectoryChange r;
			const auto it = m_invites.find(invitee);
			if (it == m_invites.end() || nowMs > it->second.expiresAtMs)
			{
				if (it != m_invites.end())
					m_invites.erase(it);
				return Refuse(r, "Aucune invitation en attente.");
			}
			const uint64_t inviter = it->second.inviter;
			m_invites.erase(it);
			if (GroupOf(invitee) != nullptr)
				return Refuse(r, "Vous faites déjà partie d'un groupe.");
			DirectoryGroup* g = GroupOf(inviter);
			if (g == nullptr)
			{
				const uint32_t id = m_nextId++;
				g = &m_groups[id];
				g->id = id;
				g->leaderCharacterId = inviter;
				g->members.push_back(MakeMember(inviter));
				m_byCharacter[inviter] = id;
			}
			if (g->members.size() >= kMaxMembers)
				return Refuse(r, "Le groupe est complet.");
			g->members.push_back(MakeMember(invitee));
			m_byCharacter[invitee] = g->id;
			r.ok = true;
			r.touchedGroups.push_back(g->id);
			return r;
		}

		/// \p invitee refuse son invitation. \return inviteur (0 si aucune invitation).
		uint64_t Decline(uint64_t invitee)
		{
			const auto it = m_invites.find(invitee);
			if (it == m_invites.end())
				return 0;
			const uint64_t inviter = it->second.inviter;
			m_invites.erase(it);
			return inviter;
		}

		/// \p characterId quitte son groupe (chef : le suivant prend la main ; dernier membre : dissous).
		DirectoryChange Leave(uint64_t characterId)
		{
			DirectoryChange r;
			DirectoryGroup* g = GroupOf(characterId);
			if (g == nullptr)
				return Refuse(r, "Vous ne faites partie d'aucun groupe.");
			RemoveMember(*g, characterId, r);
			r.ok = true;
			return r;
		}

		/// Le chef \p leader exclut \p targetName.
		DirectoryChange Kick(uint64_t leader, std::string_view targetName)
		{
			DirectoryChange r;
			DirectoryGroup* g = GroupOf(leader);
			if (g == nullptr || g->leaderCharacterId != leader)
				return Refuse(r, "Seul le chef du groupe peut exclure.");
			const auto target = std::find_if(g->members.begin(), g->members.end(),
				[&](const DirectoryMember& m) { return EqualsNoCase(m.name, targetName); });
			if (target == g->members.end() || target->characterId == leader)
				return Refuse(r, "Ce joueur n'est pas dans votre groupe.");
			RemoveMember(*g, target->characterId, r);
			r.ok = true;
			return r;
		}

		/// Le chef \p leader change le mode de butin.
		DirectoryChange SetLootMode(uint64_t leader, uint8_t lootMode)
		{
			DirectoryChange r;
			DirectoryGroup* g = GroupOf(leader);
			if (g == nullptr || g->leaderCharacterId != leader)
				return Refuse(r, "Seul le chef du groupe peut changer le mode de butin.");
			g->lootMode = lootMode;
			r.ok = true;
			r.touchedGroups.push_back(g->id);
			return r;
		}

		/// Vie et mana relayées par un shard. \return groupe touché (0 si sans groupe ou inchangé).
		uint32_t UpdateStats(uint64_t characterId, uint32_t hp, uint32_t maxHp, uint32_t mana, uint32_t maxMana)
		{
			DirectoryGroup* g = GroupOf(characterId);
			if (g == nullptr)
				return 0;
			DirectoryMember* m = MemberOf(*g, characterId);
			if (m->currentHealth == hp && m->maxHealth == maxHp && m->currentMana == mana && m->maxMana == maxMana)
				return 0;
			m->currentHealth = hp;
			m->maxHealth = maxHp;
			m->currentMana = mana;
			m->maxMana = maxMana;
			return g->id;
		}

		const DirectoryGroup* FindGroup(uint32_t groupId) const
		{
			const auto it = m_groups.find(groupId);
			return it != m_groups.end() ? &it->second : nullptr;
		}

		const DirectoryGroup* GroupOfCharacter(uint64_t characterId) const
		{
			const auto it = m_byCharacter.find(characterId);
			return it != m_byCharacter.end() ? FindGroup(it->second) : nullptr;
		}

		size_t GroupCount() const { return m_groups.size(); }

		/// Nom connu de \p characterId (vide si inconnu).
		std::string NameOf(uint64_t characterId) const
		{
			const auto it = m_known.find(characterId);
			return it != m_known.end() ? it->second.name : std::string{};
		}

	private:
		struct Known
		{
			uint64_t accountId = 0;
			std::string name;
			uint32_t shardId = 0;
		};
		struct Invitation
		{
			uint64_t inviter = 0;
			uint64_t expiresAtMs = 0;
		};

		static bool EqualsNoCase(std::string_view a, std::string_view b)
		{
			if (a.size() != b.size())
				return false;
			for (size_t i = 0; i < a.size(); ++i)
			{
				char x = a[i], y = b[i];
				if (x >= 'A' && x <= 'Z') x = static_cast<char>(x - 'A' + 'a');
				if (y >= 'A' && y <= 'Z') y = static_cast<char>(y - 'A' + 'a');
				if (x != y)
					return false;
			}
			return true;
		}

		static DirectoryChange& Refuse(DirectoryChange& r, const char* message)
		{
			r.ok = false;
			r.message = message;
			return r;
		}

		DirectoryGroup* GroupOf(uint64_t characterId)
		{
			const auto it = m_byCharacter.find(characterId);
			if (it == m_byCharacter.end())
				return nullptr;
			const auto g = m_groups.find(it->second);
			return g != m_groups.end() ? &g->second : nullptr;
		}

		static DirectoryMember* MemberOf(DirectoryGroup& g, uint64_t characterId)
		{
			for (DirectoryMember& m : g.members)
				if (m.characterId == characterId)
					return &m;
			return nullptr;
		}

		DirectoryMember MakeMember(uint64_t characterId) const
		{
			DirectoryMember m;
			m.characterId = characterId;
			if (const auto it = m_known.find(characterId); it != m_known.end())
			{
				m.accountId = it->second.accountId;
				m.name = it->second.name;
				m.shardId = it->second.shardId;
			}
			return m;
		}

		void RemoveMember(DirectoryGroup& g, uint64_t characterId, DirectoryChange& r)
		{
			g.members.erase(std::remove_if(g.members.begin(), g.members.end(),
				[characterId](const DirectoryMember& m) { return m.characterId == characterId; }), g.members.end());
			m_byCharacter.erase(characterId);
			r.removedCharacters.push_back(characterId);
			if (g.members.size() <= 1u)
			{
				// Groupe dissous : le dernier membre n'a plus de groupe.
				for (const DirectoryMember& m : g.members)
				{
					m_byCharacter.erase(m.characterId);
					r.removedCharacters.push_back(m.characterId);
				}
				m_groups.erase(g.id);
				return;
			}
			if (g.leaderCharacterId == characterId)
			{
				// Le premier membre en ligne prend la main (sinon le premier tout court).
				const auto online = std::find_if(g.members.begin(), g.members.end(),
					[](const DirectoryMember& m) { return m.shardId != 0u; });
				g.leaderCharacterId = (online != g.members.end() ? *online : g.members.front()).characterId;
			}
			r.touchedGroups.push_back(g.id);
		}

		uint32_t m_nextId = 1;
		std::unordered_map<uint32_t, DirectoryGroup> m_groups;
		std::unordered_map<uint64_t, uint32_t> m_byCharacter;
		std::unordered_map<uint64_t, Known> m_known;
		std::unordered_map<uint64_t, Invitation> m_invites;
	};
}
