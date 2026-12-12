// Lot 3 du 08/12/2026 — MOTEUR DE QUÊTES : ce que le shard observe du monde pour les nouveaux
// objectifs, et les règles de participation. Règles pures dans
// src/shardd/gameplay/quest/QuestRuntime.h (types, conditions, échec, abandon, historique),
// src/shardd/gameplay/quest/QuestDefense.h (déroulement d'une défense) et
// src/shardd/world/QuestSpots.h (points et objets de quête). Voir docs/world/QUETES.md.
//
//   Objectif      | Source de l'événement
//   --------------|--------------------------------------------------------------------------
//   interagir     | objet à deux états ouvert (ServerAppMechanisms.cpp) ou objet de quête
//   enquêter      | examiné (HandleQuestObjectUse, TalkRequest « object:<id> »)
//   sauver        |
//   explorer      | TickQuests : joueur vivant dans le disque d'un point
//   survivre      | TickQuests : une seconde créditée par seconde passée vivant dans le point
//   défendre      | TickQuestDefenses : vagues abattues (QuestDefenseRun)
//   remettre      | DeliverQuestItems : objets retirés du sac en parlant au PNJ
//   fabriquer     | ServerAppCrafting.cpp : fabrication terminée (`recipe:<id>`)
//
//   Échecs : délai dépassé (ApplyTimeouts), mort avec une quête « failOnDeath » (ApplyDeath),
//   défense perdue. Décision du propriétaire du 08/12/2026 : l'échec d'une quête unique est
//   définitif ; une quête périodique revient à sa remise à zéro.
//
// Thread : tick du shard.

#include "src/shardd/app/ServerAppInternal.h"

#include <cmath>
#include <numbers>

namespace engine::server
{
	using namespace engine::server::sa_detail;

	namespace
	{
		/// Période (ms) du tick des quêtes. Les secondes de survie sont créditées à ce rythme :
		/// garder 1000.
		constexpr uint64_t kQuestTickPeriodMs = 1000;
		/// Rayon (m) d'apparition des créatures d'une vague autour du centre du point.
		constexpr double kDefenseSpawnRadiusM = 5.0;
		/// Laisse (m) des créatures d'une vague : elles ne quittent pas la défense.
		constexpr float kDefenseMobLeashM = 45.0f;

		bool IsAlive(const ConnectedClient& client)
		{
			return client.stats.currentHealth > 0u && (client.stateFlags & kEntityStateDead) == 0u;
		}
	}

	QuestPlayerProfile ServerApp::QuestProfileOf(const ConnectedClient& client) const
	{
		// Conditions lunaires (12/12/2026) : phase courante du cycle des portes.
		return QuestPlayerProfile{ client.factionId, client.classId, client.level, CurrentLunarCyclePhase() };
	}

	bool ServerApp::InitQuestSpots()
	{
		std::string error;
		std::string warning;
		if (!m_questSpots.LoadForCellWorld(m_config, error, warning))
		{
			LOG_ERROR(Net, "[ServerApp] Points de quete : {}", error);
			return false;
		}
		LOG_INFO(Net, "[ServerApp] Points de quete : {} charge(s){}{}", m_questSpots.Count(),
			warning.empty() ? "" : " — ", warning);
		// Une étape qui vise un point ou un objet inconnu ne pourrait jamais être remplie : signalée.
		for (const QuestDefinition& def : m_questRuntime.Definitions())
		{
			for (const QuestStepDefinition& step : def.steps)
			{
				const bool spot = step.targetId.rfind("spot:", 0) == 0;
				const bool object = step.targetId.rfind(kQuestObjectTalkPrefix, 0) == 0;
				if (!spot && !object)
					continue;
				const std::string_view id = std::string_view(step.targetId).substr(spot ? 5u : kQuestObjectTalkPrefix.size());
				bool found = false;
				for (int m = 0; m < engine::world::cells::kCellMapCount && !found; ++m)
					found = m_questSpots.IndexOf(static_cast<engine::world::cells::CellMap>(m),
						spot ? QuestSpotKind::Spot : QuestSpotKind::Object, id) != QuestSpots::kNone;
				if (!found)
					LOG_WARN(Net, "[ServerApp] Quete '{}' : cible '{}' absente de quest_spots.json (etape impossible)",
						def.questId, step.targetId);
			}
		}
		return true;
	}

	void ServerApp::ApplyQuestEventSolo(ConnectedClient& client, QuestStepType eventType, std::string_view targetId,
		uint32_t amount, std::string_view reason, bool save)
	{
		std::vector<QuestProgressDelta> deltas;
		if (!m_questRuntime.ApplyEvent(client.questStates, eventType, targetId, amount, deltas))
			return;
		// Un simple progrès (seconde de survie) n'est pas persisté à chaque tick : il le sera
		// au prochain enregistrement. Un changement de statut l'est toujours.
		const bool statusChanged = std::any_of(deltas.begin(), deltas.end(),
			[](const QuestProgressDelta& d) { return d.status != QuestStatus::Active; });
		if (save || statusChanged)
		{
			FinalizeQuestDeltas(client, deltas, reason);
			return;
		}
		for (const QuestProgressDelta& delta : deltas)
			(void)SendQuestDelta(client, delta);
	}

	void ServerApp::HandleQuestObjectUse(ConnectedClient& client, std::string_view objectId)
	{
		const size_t index = m_questSpots.IndexOf(ClientCellMap(client), QuestSpotKind::Object, objectId);
		if (index == QuestSpots::kNone)
		{
			LOG_WARN(Net, "[ServerApp] Objet de quete '{}' inconnu sur cette carte (client_id={})", objectId, client.clientId);
			return;
		}
		if (!IsAlive(client))
			return;
		if (!m_questSpots.Contains(index, client.positionMetersX, client.positionMetersZ, QuestSpots::kObjectReachMarginM))
		{
			LOG_INFO(Net, "[ServerApp] Objet de quete '{}' hors de portee (client_id={})", objectId, client.clientId);
			return;
		}
		// Partage de groupe comme pour une créature tuée : ApplyQuestEvent.
		ApplyQuestEvent(client, QuestStepType::Interact, std::string(kQuestObjectTalkPrefix) + std::string(objectId), 1, "quest_object");
	}

	void ServerApp::DeliverQuestItems(ConnectedClient& client, std::string_view npcTargetId)
	{
		const std::vector<QuestDeliveryNeed> needs = m_questRuntime.CollectDeliveries(client.questStates, npcTargetId);
		if (needs.empty())
			return;
		std::vector<QuestProgressDelta> deltas;
		bool inventoryChanged = false;
		for (const QuestDeliveryNeed& need : needs)
		{
			uint32_t given = 0;
			for (ItemStack& stack : client.inventory)
			{
				if (stack.itemId != need.itemId || given >= need.missingCount)
					continue;
				const uint32_t take = std::min(stack.quantity, need.missingCount - given);
				stack.quantity -= take;
				given += take;
			}
			if (given == 0)
				continue;
			inventoryChanged = true;
			std::vector<QuestProgressDelta> stepDeltas;
			(void)m_questRuntime.ApplyStepCredit(client.questStates, need.questId, need.stepIndex, given, stepDeltas);
			for (QuestProgressDelta& delta : stepDeltas)
				deltas.push_back(std::move(delta));
			LOG_INFO(Net, "[ServerApp] Remise de quete (client_id={}, quest_id={}, item_id={}, quantite={})",
				client.clientId, need.questId, need.itemId, given);
		}
		if (!inventoryChanged)
			return;
		std::erase_if(client.inventory, [](const ItemStack& stack) { return stack.quantity == 0u; });
		(void)SendInventoryDelta(client, std::span<const ItemStack>(client.inventory.data(), client.inventory.size()));
		FinalizeQuestDeltas(client, deltas, "quest_deliver");
	}

	void ServerApp::HandleAbandonQuest(const Endpoint& endpoint, const QuestAbandonRequestMessage& msg)
	{
		ConnectedClient* client = FindClient(endpoint);
		if (client == nullptr || client->clientId != msg.clientId)
		{
			LOG_WARN(Net, "[ServerApp] AbandonQuest ignore (endpoint={})", UdpTransport::EndpointToString(endpoint));
			return;
		}
		std::vector<QuestProgressDelta> deltas;
		if (!m_questRuntime.AbandonQuest(client->questStates, msg.questId, deltas))
		{
			LOG_INFO(Net, "[ServerApp] AbandonQuest refuse : quete non en cours (client_id={}, quest_id={})",
				client->clientId, msg.questId);
			return;
		}
		LOG_INFO(Net, "[ServerApp] Quete abandonnee (client_id={}, quest_id={})", client->clientId, msg.questId);
		FinalizeQuestDeltas(*client, deltas, "quest_abandon");
	}

	void ServerApp::GrantQuestHelpRewards(ConnectedClient& actor, const QuestDefinition& def)
	{
		Party* party = m_partySystem.FindPartyByMember(actor.clientId);
		if (party == nullptr || def.rewards.experience == 0u)
			return;
		const uint32_t percent = static_cast<uint32_t>(std::clamp<int64_t>(
			m_config.GetInt("server.quest.help_reward_percent", 25), 0, 100));
		const uint32_t helpXp = def.rewards.experience * percent / 100u;
		if (helpXp == 0u)
			return;
		const double radiusM = m_config.GetDouble("server.quest.party_share_radius_m", 30.0);
		const float radiusSq = static_cast<float>(radiusM * radiusM);
		const uint64_t nowMs = NowUnixEpochMsUtc();
		for (const PartyMember& member : party->members)
		{
			if (member.clientId == actor.clientId)
				continue;
			ConnectedClient* mate = FindConnectedClient(member.clientId);
			if (mate == nullptr || !engine::world::cells::SameMap(mate->zoneId, actor.zoneId) || mate->instanceId != actor.instanceId
				|| DistanceSquaredXZ(actor.positionMetersX, actor.positionMetersZ, mate->positionMetersX, mate->positionMetersZ) > radiusSq)
				continue;
			const size_t index = FindClientQuestStateIndex(*mate, def.questId);
			// Seul celui qui a DÉJÀ terminé la quête est un aide ; les autres ont leur propre quête.
			if (index == kInvalidQuestIndex || !m_questRuntime.TryConsumeHelpReward(mate->questStates[index], nowMs))
				continue;
			ApplyLevelUpsAfterXp(*mate, helpXp);
			SendChatSystemNotice(*mate, "Vous avez aidé votre groupe sur une quête déjà accomplie : "
				+ std::to_string(helpXp) + " points d'expérience (une fois par jour et par quête).");
			SaveConnectedClient(*mate, "quest_help");
			LOG_INFO(Net, "[ServerApp] Aide de quete recompensee (client_id={}, quest_id={}, xp={})",
				mate->clientId, def.questId, helpXp);
		}
	}

	void ServerApp::TickQuests(uint64_t nowMs)
	{
		if (nowMs < m_nextQuestTickMs)
			return;
		m_nextQuestTickMs = nowMs + kQuestTickPeriodMs;
		const uint64_t epochMs = NowUnixEpochMsUtc();

		for (ConnectedClient& client : m_clients)
		{
			// 1. Délais dépassés.
			std::vector<QuestProgressDelta> deltas;
			if (m_questRuntime.ApplyTimeouts(client.questStates, epochMs, deltas))
			{
				SendChatSystemNotice(client, "Le délai est écoulé : la quête a échoué.");
				FinalizeQuestDeltas(client, deltas, "quest_timeout");
			}

			// 2. Mort : une fois par mort.
			const bool alive = IsAlive(client);
			if (alive)
			{
				client.questDeathSeen = false;
			}
			else if (!client.questDeathSeen)
			{
				client.questDeathSeen = true;
				deltas.clear();
				if (m_questRuntime.ApplyDeath(client.questStates, epochMs, deltas))
				{
					SendChatSystemNotice(client, "Vous êtes tombé : la quête a échoué.");
					FinalizeQuestDeltas(client, deltas, "quest_death");
				}
			}
			if (!alive || m_questSpots.Count() == 0u)
				continue;

			// 3. Points atteints et secondes de survie.
			const engine::world::cells::CellMap map = ClientCellMap(client);
			for (size_t i = 0; i < m_questSpots.Count(); ++i)
			{
				const QuestSpotDef& spot = m_questSpots.At(i);
				if (spot.kind != QuestSpotKind::Spot || spot.map != map
					|| !m_questSpots.Contains(i, client.positionMetersX, client.positionMetersZ))
					continue;
				const std::string target = "spot:" + spot.id;
				if (m_questRuntime.HasOpenStep(client.questStates, QuestStepType::Explore, target))
					ApplyQuestEventSolo(client, QuestStepType::Explore, target, 1, "quest_explore", true);
				if (m_questRuntime.HasOpenStep(client.questStates, QuestStepType::Survive, target))
					ApplyQuestEventSolo(client, QuestStepType::Survive, target, 1, "quest_survive", false);
			}
		}

		TickQuestDefenses(nowMs);
	}

	void ServerApp::TickQuestDefenses(uint64_t nowMs)
	{
		// Étape « defend » d'un point : la première trouvée dans les définitions (un point à
		// défendre n'appartient qu'à une quête ; deux quêtes sur le même point partageraient
		// les vagues de la première).
		auto FindDefendStep = [this](std::string_view target) -> const QuestStepDefinition* {
			for (const QuestDefinition& def : m_questRuntime.Definitions())
				for (const QuestStepDefinition& step : def.steps)
					if (step.type == QuestStepType::Defend && step.targetId == target)
						return &step;
			return nullptr;
		};

		// 1. Ouvrir une défense quand un participant vivant est dans un point à défendre.
		for (ConnectedClient& client : m_clients)
		{
			if (!IsAlive(client))
				continue;
			const engine::world::cells::CellMap map = ClientCellMap(client);
			for (size_t i = 0; i < m_questSpots.Count(); ++i)
			{
				const QuestSpotDef& spot = m_questSpots.At(i);
				if (spot.kind != QuestSpotKind::Spot || spot.map != map
					|| !m_questSpots.Contains(i, client.positionMetersX, client.positionMetersZ))
					continue;
				const std::string target = "spot:" + spot.id;
				if (!m_questRuntime.HasOpenStep(client.questStates, QuestStepType::Defend, target))
					continue;
				const bool running = std::any_of(m_questDefenses.begin(), m_questDefenses.end(),
					[&](const QuestDefenseRunState& d) { return d.spotIndex == i && d.instanceId == client.instanceId; });
				if (running)
					continue;
				const QuestStepDefinition* step = FindDefendStep(target);
				if (step == nullptr)
					continue;
				QuestDefenseRunState state;
				state.spotIndex = i;
				state.instanceId = client.instanceId;
				state.zoneId = client.zoneId;
				state.step = step;
				m_questDefenses.push_back(std::move(state));
				LOG_INFO(Net, "[ServerApp] Defense de quete ouverte (point={}, exemplaire={})", spot.id, client.instanceId);
			}
		}

		// 2. Faire avancer chaque défense.
		for (QuestDefenseRunState& defense : m_questDefenses)
		{
			const QuestSpotDef& spot = m_questSpots.At(defense.spotIndex);
			const std::string target = "spot:" + spot.id;
			QuestDefenseInput input;
			input.nowMs = nowMs;
			for (ConnectedClient& client : m_clients)
			{
				if (client.instanceId != defense.instanceId || ClientCellMap(client) != spot.map
					|| !m_questSpots.Contains(defense.spotIndex, client.positionMetersX, client.positionMetersZ)
					|| !m_questRuntime.HasOpenStep(client.questStates, QuestStepType::Defend, target))
					continue;
				if (std::find(defense.participants.begin(), defense.participants.end(), client.clientId) == defense.participants.end())
					defense.participants.push_back(client.clientId);
				if (IsAlive(client))
					++input.livingParticipants;
			}
			std::erase_if(defense.mobs, [this](EntityId id) {
				const MobEntity* mob = FindMobByEntityId(id);
				return mob == nullptr || (mob->stateFlags & kEntityStateDead) != 0u;
			});
			input.aliveMobs = static_cast<uint32_t>(defense.mobs.size());

			const QuestDefenseStepResult result = defense.run.Update(defense.step->waves.size(),
				defense.step->waveIntervalSeconds, input);
			switch (result.order)
			{
			case QuestDefenseOrder::SpawnWave:
			{
				const QuestDefenseWave& wave = defense.step->waves[result.waveIndex];
				for (uint32_t k = 0; k < wave.count; ++k)
				{
					// Cercle autour du centre, décalé d'une vague à l'autre.
					const double angle = (static_cast<double>(k) / wave.count + 0.17 * static_cast<double>(result.waveIndex))
						* 2.0 * std::numbers::pi;
					const float x = static_cast<float>(spot.x + std::cos(angle) * kDefenseSpawnRadiusM);
					const float z = static_cast<float>(spot.z + std::sin(angle) * kDefenseSpawnRadiusM);
					// Monde persistant : mob « de MJ » (hors spawner, retiré à sa mort). Exemplaire :
					// mob d'exemplaire (suivi et retiré avec lui).
					const EntityId id = defense.instanceId != 0u
						? SpawnEncounterMob(defense.instanceId, wave.archetypeId, x, static_cast<float>(spot.y), z)
						: SpawnGmMob(wave.archetypeId, defense.zoneId, x, static_cast<float>(spot.y), z);
					if (id == 0)
						continue;
					if (MobEntity* mob = FindMobByEntityId(id); mob != nullptr)
						mob->leashDistanceMeters = kDefenseMobLeashM;
					defense.mobs.push_back(id);
				}
				for (ConnectedClient& client : m_clients)
					if (std::find(defense.participants.begin(), defense.participants.end(), client.clientId) != defense.participants.end())
						SendChatSystemNotice(client, "Vague " + std::to_string(result.waveIndex + 1) + " sur "
							+ std::to_string(defense.step->waves.size()) + " : tenez la position.");
				break;
			}
			case QuestDefenseOrder::Succeeded:
				for (ConnectedClient& client : m_clients)
				{
					// Crédité : tout participant encore dans le point, vivant ou tombé.
					if (client.instanceId != defense.instanceId
						|| std::find(defense.participants.begin(), defense.participants.end(), client.clientId) == defense.participants.end()
						|| !m_questSpots.Contains(defense.spotIndex, client.positionMetersX, client.positionMetersZ))
						continue;
					SendChatSystemNotice(client, "La position a tenu.");
					ApplyQuestEventSolo(client, QuestStepType::Defend, target, 1, "quest_defend", true);
				}
				LOG_INFO(Net, "[ServerApp] Defense de quete tenue (point={}, exemplaire={})", spot.id, defense.instanceId);
				break;
			case QuestDefenseOrder::Failed:
			{
				const uint64_t epochMs = NowUnixEpochMsUtc();
				for (ConnectedClient& client : m_clients)
				{
					if (std::find(defense.participants.begin(), defense.participants.end(), client.clientId) == defense.participants.end())
						continue;
					std::vector<QuestProgressDelta> deltas;
					for (const QuestDefinition& def : m_questRuntime.Definitions())
					{
						const bool defends = std::any_of(def.steps.begin(), def.steps.end(), [&](const QuestStepDefinition& s) {
							return s.type == QuestStepType::Defend && s.targetId == target; });
						if (defends)
							(void)m_questRuntime.FailQuest(client.questStates, def.questId, epochMs, deltas);
					}
					if (deltas.empty())
						continue;
					SendChatSystemNotice(client, "La position est tombée : la quête a échoué.");
					FinalizeQuestDeltas(client, deltas, "quest_defend_failed");
				}
				for (const EntityId id : defense.mobs)
					(void)RemoveMobByGm(id);
				defense.mobs.clear();
				LOG_INFO(Net, "[ServerApp] Defense de quete perdue (point={}, exemplaire={})", spot.id, defense.instanceId);
				break;
			}
			case QuestDefenseOrder::None:
				break;
			}
		}
		std::erase_if(m_questDefenses, [](const QuestDefenseRunState& d) { return d.run.Finished(); });
	}

	void ServerApp::DestroyInstanceQuestDefenses(uint32_t instanceId)
	{
		std::erase_if(m_questDefenses, [instanceId](const QuestDefenseRunState& d) { return d.instanceId == instanceId; });
	}
}
