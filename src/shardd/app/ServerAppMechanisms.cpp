// Boîte à outils (07/12/2026) — OBJETS À DEUX ÉTATS et MOTEUR DE RENCONTRE : application par
// le shard des règles de src/shardd/world/Mechanisms.h et de
// src/shardd/gameplay/encounter/EncounterRuntime.h.
//
//   Objets à deux états (levier, herse, trappe, coffre, zone) :
//   - le client demande d'actionner un objet par un TalkRequest « mechanism:<identifiant> » ;
//     le shard vérifie que le joueur est vivant, sur la bonne carte et à portée ;
//   - l'état est tenu par portée : un jeu d'états par exemplaire de carte instanciée (clé =
//     identifiant d'exemplaire), un pour le monde persistant (clé 0) ;
//   - chaque changement est diffusé aux joueurs de la même portée et de la même carte
//     (MechanismState 111) ; un joueur qui arrive reçoit l'état complet ;
//   - une ouverture peut signaler un événement à l'exemplaire (objectif compté, départ de
//     minuterie), afficher un message, et, pour un coffre, donner le butin de sa table
//     (gros coffre en groupe : tirage besoin / envie / passe, ServerAppLootRolls.cpp) ;
//   - un passage `requires_mechanism` ne se franchit que mécanisme ouvert (MechanismAllows).
//
//   Rencontres (boss à phases, groupes liés) des mobs d'un exemplaire :
//   - préparées à la pose des mobs (SetupInstanceEncounters), avancées à chaque tick
//     (TickEncounters) : renforts invoqués, bouclier (mob non attaquable), annonces,
//     événements signalés à l'exemplaire, morts relevés d'un groupe lié.
//
// Thread : tick du shard.

#include "src/shardd/app/ServerAppInternal.h"

#include <numbers>

namespace engine::server
{
	using namespace engine::server::sa_detail;

	namespace
	{
		/// Marge (m) ajoutée à la portée d'un mécanisme (position du joueur vue du shard).
		constexpr double kMechanismReachMarginM = 1.5;
		/// Monde persistant : portée (m) du message d'ouverture d'un mécanisme.
		constexpr double kMechanismNoticeRangeM = 80.0;
		/// Laisse (m) des renforts invoqués par une rencontre.
		constexpr float kEncounterSummonLeashM = 60.0f;

		/// Clé de portée d'un joueur pour l'envoi de l'état complet : exemplaire et carte.
		uint64_t MechanismScopeKey(uint32_t instanceId, engine::world::cells::CellMap map)
		{
			return (static_cast<uint64_t>(instanceId) << 8) + static_cast<uint64_t>(map) + 1u;
		}
	}

	bool ServerApp::InitWorldBlockers()
	{
		std::string error;
		std::string warning;
		if (!m_worldBlockers.LoadForCellWorld(m_config, error, warning))
		{
			LOG_ERROR(Net, "[ServerApp] Murs invisibles : {}", error);
			return false;
		}
		LOG_INFO(Net, "[ServerApp] Murs invisibles : {} verifie(s) par le shard{}{}", m_worldBlockers.Count(),
			warning.empty() ? "" : " — ", warning);
		return true;
	}

	bool ServerApp::InitMechanisms()
	{
		std::string error;
		std::string warning;
		if (!m_mechanisms.LoadForCellWorld(m_config, error, warning))
		{
			LOG_ERROR(Net, "[ServerApp] Objets a deux etats : {}", error);
			return false;
		}
		LOG_INFO(Net, "[ServerApp] Objets a deux etats : {} charge(s){}{}", m_mechanisms.Count(),
			warning.empty() ? "" : " — ", warning);
		// Un passage qui exige un mécanisme inconnu resterait fermé pour toujours : signalé.
		for (const DoorPassage& p : m_doorPassages.All())
			if (!p.requiresMechanism.empty() && m_mechanisms.IndexOf(p.map, p.requiresMechanism) == Mechanisms::kNone)
				LOG_WARN(Net, "[ServerApp] Passage '{}' : mecanisme '{}' inconnu (passage ferme)", p.id, p.requiresMechanism);
		std::string encounterWarning;
		if (!m_encounters.LoadFromContent(m_config, error, encounterWarning))
		{
			LOG_ERROR(Net, "[ServerApp] Rencontres : {}", error);
			return false;
		}
		LOG_INFO(Net, "[ServerApp] Rencontres : {} chargee(s){}{}", m_encounters.Count(),
			encounterWarning.empty() ? "" : " — ", encounterWarning);
		return true;
	}

	bool ServerApp::MechanismAllows(const ConnectedClient& client, const DoorPassage& passage) const
	{
		if (passage.requiresMechanism.empty())
			return true;
		const size_t index = m_mechanisms.IndexOf(passage.map, passage.requiresMechanism);
		if (index == Mechanisms::kNone)
			return false;
		const auto it = m_mechanismStates.find(client.instanceId);
		return it != m_mechanismStates.end() && it->second.IsOpen(index);
	}

	void ServerApp::SendMechanismSnapshot(ConnectedClient& client)
	{
		const engine::world::cells::CellMap map = ClientCellMap(client);
		MechanismStateMessage message{};
		message.full = true;
		if (const auto it = m_mechanismStates.find(client.instanceId); it != m_mechanismStates.end())
			for (const size_t index : it->second.OpenIndices())
				if (index < m_mechanisms.Count() && m_mechanisms.At(index).map == map
					&& m_mechanisms.At(index).kind != MechanismKind::Zone)
					message.states.push_back({ m_mechanisms.At(index).id, true });
		(void)SendDatagram(client.endpoint, EncodeMechanismState(message));
	}

	void ServerApp::ApplyMechanismChange(uint32_t instanceId, engine::world::cells::CellMap map,
		const MechanismChange& change, ConnectedClient* actor)
	{
		if (change.changed.empty() && change.events.empty())
			return;
		const auto statesIt = m_mechanismStates.find(instanceId);
		// 1. Diffusion des états changés (les zones sont invisibles : jamais envoyées).
		MechanismStateMessage message{};
		for (const size_t index : change.changed)
			if (index < m_mechanisms.Count() && m_mechanisms.At(index).kind != MechanismKind::Zone)
				message.states.push_back({ m_mechanisms.At(index).id,
					statesIt != m_mechanismStates.end() && statesIt->second.IsOpen(index) });
		const std::vector<std::byte> packet = message.states.empty() ? std::vector<std::byte>{} : EncodeMechanismState(message);
		for (ConnectedClient& c : m_clients)
		{
			if (c.instanceId != instanceId || ClientCellMap(c) != map)
				continue;
			if (!packet.empty())
				(void)SendDatagram(c.endpoint, packet);
			// 2. Messages d'ouverture : à tout l'exemplaire ; dans le monde persistant, aux seuls
			//    joueurs à moins de kMechanismNoticeRangeM du mécanisme.
			for (const size_t index : change.opened)
			{
				if (index >= m_mechanisms.Count() || m_mechanisms.At(index).notice.empty())
					continue;
				const MechanismDef& opened = m_mechanisms.At(index);
				if (instanceId == 0u && std::hypot(static_cast<double>(c.positionMetersX) - opened.x,
						static_cast<double>(c.positionMetersZ) - opened.z) > kMechanismNoticeRangeM)
					continue;
				SendChatSystemNotice(c, opened.notice);
			}
		}
		// 3. Événements : objectifs comptés et minuteries de l'exemplaire.
		if (instanceId != 0u)
			for (const std::string& event : change.events)
				m_instances.ReportEvent(instanceId, event, NowMonotonicMs());
		// 4. Coffres : butin de la table. Dans le monde : à celui qui ouvre. Dans un
		//    exemplaire : à chacun le sien (petit coffre, ou joueur seul), ou tirage besoin /
		//    envie / passe entre les joueurs présents (gros coffre, ServerAppLootRolls.cpp).
		for (const size_t index : change.opened)
		{
			if (index >= m_mechanisms.Count())
				continue;
			const MechanismDef& def = m_mechanisms.At(index);
			if (def.kind != MechanismKind::Chest || def.lootSource == 0u)
				continue;
			if (instanceId == 0u)
			{
				if (actor != nullptr)
					CreditLootItems(*actor, RollLootSource(def.lootSource), "chest");
				continue;
			}
			DistributeInstanceChestLoot(instanceId, def);
			// Lot 5 (10/12/2026) — difficulté : tirages de butin en plus sur le même coffre
			// (mêmes règles de partage : chacun le sien, ou besoin / envie / passe).
			if (const InstanceDifficulty* d = m_instances.DifficultyOfInstance(instanceId); d != nullptr)
				for (uint32_t extra = 0; extra < d->extraLootRolls; ++extra)
					DistributeInstanceChestLoot(instanceId, def);
		}
		LOG_INFO(Net, "[ServerApp] Objets a deux etats : {} changement(s), {} evenement(s) (exemplaire={})",
			change.changed.size(), change.events.size(), instanceId);
	}

	void ServerApp::HandleMechanismUse(ConnectedClient& client, std::string_view mechanismId)
	{
		const engine::world::cells::CellMap map = ClientCellMap(client);
		const size_t index = m_mechanisms.IndexOf(map, mechanismId);
		if (index == Mechanisms::kNone)
		{
			LOG_WARN(Net, "[ServerApp] Mecanisme '{}' inconnu sur cette carte (client_id={})", mechanismId, client.clientId);
			return;
		}
		if (client.stats.currentHealth == 0u || (client.stateFlags & kEntityStateDead) != 0u)
			return;
		const MechanismDef& def = m_mechanisms.At(index);
		const double reach = static_cast<double>(def.radiusMeters) + kMechanismReachMarginM;
		if (std::hypot(static_cast<double>(client.positionMetersX) - def.x, static_cast<double>(client.positionMetersZ) - def.z) > reach)
		{
			LOG_INFO(Net, "[ServerApp] Mecanisme '{}' hors de portee (client_id={})", def.id, client.clientId);
			return;
		}
		const MechanismChange change = m_mechanismStates[client.instanceId].Use(m_mechanisms, index, NowMonotonicMs());
		switch (change.outcome)
		{
		case MechanismUseOutcome::NotUsable:
			SendChatSystemNotice(client, "Rien ne bouge : ce mécanisme se commande d'ailleurs.");
			return;
		case MechanismUseOutcome::SequenceReset:
			SendChatSystemNotice(client, "Un déclic sec : tous les leviers reviennent à leur place.");
			break;
		case MechanismUseOutcome::Opened:
			LOG_INFO(Net, "[ServerApp] Mecanisme '{}' actionne (client_id={}, exemplaire={})", def.id, client.clientId, client.instanceId);
			// Lot 3 (08/12/2026) — objectif de quête « interagir » : `mechanism:<id>`.
			ApplyQuestEvent(client, QuestStepType::Interact, std::string(kMechanismTalkPrefix) + def.id, 1, "mechanism");
			break;
		default:
			return; // déjà ouvert, indice invalide
		}
		ApplyMechanismChange(client.instanceId, map, change, &client);
	}

	void ServerApp::TickMechanisms(uint64_t nowMs)
	{
		if (m_mechanisms.Count() == 0u)
			return;
		// Monde persistant : mécanismes refermés après leur délai (par carte, pour la diffusion).
		if (const auto world = m_mechanismStates.find(0u); world != m_mechanismStates.end())
		{
			const MechanismChange closed = world->second.Tick(m_mechanisms, nowMs);
			for (int m = 0; m < engine::world::cells::kCellMapCount && !closed.changed.empty(); ++m)
			{
				const auto map = static_cast<engine::world::cells::CellMap>(m);
				MechanismChange perMap;
				for (const size_t index : closed.changed)
					if (index < m_mechanisms.Count() && m_mechanisms.At(index).map == map)
						perMap.changed.push_back(index);
				ApplyMechanismChange(0u, map, perMap, nullptr);
			}
		}
		for (ConnectedClient& c : m_clients)
		{
			if (c.persistenceCharacterKey == 0u || (!engine::world::cells::IsCellZoneId(c.zoneId) && c.instanceId == 0u))
				continue;
			const engine::world::cells::CellMap map = ClientCellMap(c);
			// Arrivée sur une carte ou dans un exemplaire : état complet (une fois par portée).
			const uint64_t scope = MechanismScopeKey(c.instanceId, map);
			if (c.mechanismScopeSent != scope)
			{
				c.mechanismScopeSent = scope;
				SendMechanismSnapshot(c);
			}
			// Zones de déclenchement : joueur vivant dans le rayon.
			if (c.stats.currentHealth == 0u || (c.stateFlags & kEntityStateDead) != 0u)
				continue;
			const MechanismChange entered = m_mechanismStates[c.instanceId].EnterZones(m_mechanisms, map,
				c.positionMetersX, c.positionMetersZ, nowMs);
			if (!entered.changed.empty())
				ApplyMechanismChange(c.instanceId, map, entered, &c);
		}
	}

	void ServerApp::NoticeInstance(uint32_t instanceId, std::string_view text)
	{
		if (text.empty())
			return;
		for (ConnectedClient& c : m_clients)
			if (c.instanceId == instanceId)
				SendChatSystemNotice(c, text);
	}

	void ServerApp::SetupInstanceEncounters(uint32_t instanceId)
	{
		if (m_encounters.Count() == 0u)
			return;
		const auto it = m_instanceMobs.find(instanceId);
		if (it == m_instanceMobs.end())
			return;
		for (const InstanceMob& m : it->second)
		{
			if (const EncounterDef* def = m_encounters.FindByBoss(m.archetypeId); def != nullptr)
			{
				BossEncounterRun run;
				run.instanceId = instanceId;
				run.bossEntityId = m.entityId;
				run.def = def;
				m_bossEncounters.push_back(std::move(run));
			}
			if (const EncounterDef* def = m_encounters.FindByLinked(m.archetypeId); def != nullptr)
			{
				// Un groupe lié par archétype et par exemplaire.
				auto group = std::find_if(m_linkedGroups.begin(), m_linkedGroups.end(),
					[&](const LinkedGroupRun& g) { return g.instanceId == instanceId && g.def == def; });
				if (group == m_linkedGroups.end())
				{
					LinkedGroupRun fresh;
					fresh.instanceId = instanceId;
					fresh.def = def;
					m_linkedGroups.push_back(std::move(fresh));
					group = std::prev(m_linkedGroups.end());
				}
				if (const MobEntity* mob = FindMobByEntityId(m.entityId); mob != nullptr)
					group->members.push_back({ m.entityId, mob->homePositionMetersX, mob->homePositionMetersY, mob->homePositionMetersZ });
			}
		}
	}

	void ServerApp::DestroyInstanceEncounters(uint32_t instanceId)
	{
		std::erase_if(m_bossEncounters, [instanceId](const BossEncounterRun& r) { return r.instanceId == instanceId; });
		std::erase_if(m_linkedGroups, [instanceId](const LinkedGroupRun& g) { return g.instanceId == instanceId; });
		m_mechanismStates.erase(instanceId);
	}

	EntityId ServerApp::SpawnEncounterMob(uint32_t instanceId, uint32_t archetypeId, float x, float y, float z)
	{
		const EntityId id = SpawnGmMob(archetypeId, InstanceDirectory::ZoneIdOf(instanceId), x, y, z);
		if (id == 0)
			return 0;
		// Mob d'exemplaire, pas un mob de MJ : récompenses normales, mort signalée, corps retiré.
		m_gmMobIds.erase(std::remove(m_gmMobIds.begin(), m_gmMobIds.end(), id), m_gmMobIds.end());
		if (MobEntity* mob = FindMobByEntityId(id); mob != nullptr)
		{
			mob->gmSpawned = false;
			mob->leashDistanceMeters = kEncounterSummonLeashM;
		}
		m_instanceMobs[instanceId].push_back({ id, archetypeId, false, 0 });
		return id;
	}

	void ServerApp::TickEncounters(uint64_t nowMs)
	{
		auto aliveCount = [this](std::vector<EntityId>& ids) {
			// Les morts quittent la liste (leur entité est retirée 30 s après la mort).
			std::erase_if(ids, [this](EntityId id) {
				const MobEntity* mob = FindMobByEntityId(id);
				return mob == nullptr || (mob->stateFlags & kEntityStateDead) != 0u;
			});
			return static_cast<uint32_t>(ids.size());
		};
		for (BossEncounterRun& run : m_bossEncounters)
		{
			if (run.def == nullptr || run.state.Done())
				continue;
			MobEntity* boss = FindMobByEntityId(run.bossEntityId);
			BossEncounterInput input;
			input.nowMs = nowMs;
			input.bossAlive = boss != nullptr && (boss->stateFlags & kEntityStateDead) == 0u && boss->stats.currentHealth > 0u;
			input.health = boss != nullptr ? boss->stats.currentHealth : 0u;
			input.maxHealth = boss != nullptr ? std::max<uint32_t>(boss->stats.maxHealth, 1u) : 1u;
			input.phaseSummonsAlive = aliveCount(run.phaseSummons);
			input.reinforcementsAlive = aliveCount(run.reinforcements);
			const size_t phaseBefore = run.state.ActivePhase();
			const BossEncounterActions actions = run.state.Update(*run.def, input);
			// Nouvelle phase : ses renforts remplacent ceux de la précédente dans le décompte.
			if (run.state.ActivePhase() != phaseBefore && run.state.ActivePhase() != BossEncounterState::kNoPhase)
				run.phaseSummons.clear();
			if (actions.shieldChanged && boss != nullptr)
				boss->attackable = !actions.shielded;
			for (const EncounterSummonOrder& order : actions.summons)
			{
				if (boss == nullptr)
					break;
				// Répartis sur un cercle autour du boss ; l'angle de départ tourne d'une vague à l'autre.
				const double base = static_cast<double>(run.summonWave++) * 0.7;
				for (uint32_t k = 0; k < order.count; ++k)
				{
					const double a = base + 2.0 * std::numbers::pi * static_cast<double>(k) / static_cast<double>(order.count);
					const EntityId id = SpawnEncounterMob(run.instanceId, order.archetypeId,
						boss->positionMetersX + order.radiusMeters * static_cast<float>(std::cos(a)), boss->positionMetersY,
						boss->positionMetersZ + order.radiusMeters * static_cast<float>(std::sin(a)));
					if (id == 0)
						continue;
					(order.countsForPhase ? run.phaseSummons : run.reinforcements).push_back(id);
					// Une vague périodique n'a pas de fin : ni butin ni expérience.
					if (!order.countsForPhase)
						if (MobEntity* summoned = FindMobByEntityId(id); summoned != nullptr)
							summoned->noRewards = true;
				}
			}
			for (const std::string& notice : actions.notices)
				NoticeInstance(run.instanceId, notice);
			for (const std::string& event : actions.events)
				m_instances.ReportEvent(run.instanceId, event, nowMs);
		}
		for (LinkedGroupRun& group : m_linkedGroups)
		{
			if (group.def == nullptr || group.state.Done() || group.members.empty())
				continue;
			uint32_t alive = 0;
			for (const LinkedGroupRun::Member& m : group.members)
				if (const MobEntity* mob = FindMobByEntityId(m.entityId); mob != nullptr && (mob->stateFlags & kEntityStateDead) == 0u)
					++alive;
			const LinkedGroupAction action = group.state.Update(*group.def, alive, static_cast<uint32_t>(group.members.size()), nowMs);
			if (action == LinkedGroupAction::Done)
			{
				NoticeInstance(group.instanceId, group.def->doneNotice);
				m_instances.ReportEvent(group.instanceId, "encounter:" + group.def->id + ":done", nowMs);
			}
			else if (action == LinkedGroupAction::Revive)
			{
				// Les morts se relèvent à leur place d'origine (nouvelles entités : les corps
				// restent jusqu'à leur retrait normal).
				for (LinkedGroupRun::Member& m : group.members)
				{
					const MobEntity* mob = FindMobByEntityId(m.entityId);
					if (mob != nullptr && (mob->stateFlags & kEntityStateDead) == 0u)
						continue;
					if (const EntityId id = SpawnEncounterMob(group.instanceId, group.def->linkedArchetypeId, m.homeX, m.homeY, m.homeZ); id != 0)
					{
						m.entityId = id;
						// Un membre relevé ne rapporte plus rien (sinon le groupe lié serait une source de gains).
						if (MobEntity* revived = FindMobByEntityId(id); revived != nullptr)
							revived->noRewards = true;
					}
				}
				NoticeInstance(group.instanceId, group.def->reviveNotice);
			}
		}
	}

	std::vector<ItemStack> ServerApp::RollLootSource(uint32_t sourceId)
	{
		std::vector<ItemStack> items;
		for (const LootTableEntry& entry : m_lootTableEntries)
		{
			ItemStack rolled{};
			if (entry.sourceArchetypeId == sourceId && RollLootEntry(entry, rolled))
				items.push_back(rolled);
		}
		return items;
	}

	void ServerApp::CreditLootItems(ConnectedClient& looter, const std::vector<ItemStack>& items, const char* reason)
	{
		if (items.empty())
			return;
		for (const ItemStack& item : items)
		{
			AddItemToInventory(looter, item);
			ApplyQuestEvent(looter, QuestStepType::Collect,
				std::string("item:") + std::to_string(item.itemId), item.quantity, reason);
		}
		SaveConnectedClient(looter, reason);
		(void)SendInventoryDelta(looter, items);

		LootNotifyMessage lootNotify{};
		lootNotify.clientId = looter.clientId;
		lootNotify.items = items;
		if (!SendDatagram(looter.endpoint, EncodeLootNotify(lootNotify)))
		{
			LOG_WARN(Net, "[ServerApp] LootNotify send failed (client_id={})", looter.clientId);
		}
	}
}
