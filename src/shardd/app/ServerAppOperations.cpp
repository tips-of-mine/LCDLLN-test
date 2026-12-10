// ServerAppOperations.cpp — lot 4 (10/12/2026) : opérations multifactions sur le shard.
//
// Branche le moteur pur (src/shardd/gameplay/operation/OperationRuntime.h) sur le monde :
//   - chargement de operations/operations.json et résolution des points de quête (aire,
//     zones de livraison) ;
//   - inscription : un joueur vivant, hors exemplaire, dans l'aire, qui a la QUÊTE d'une
//     mission (étape `operation` ouverte), y participe ; le premier ouvre l'opération ;
//   - objet unique : une entité « objet mobile » posée là où il repose ; un joueur le
//     prend avec la touche E (cible de dialogue kOperationTalkPrefix + identifiant), il
//     tombe si le porteur meurt, sort de l'aire, se déconnecte, le pose (/poser) ou le
//     garde trop longtemps ;
//   - issue de chaque mission : étape de quête créditée (réussite) ou quête échouée
//     (mission manquée ; `retrySeconds` rouvre la quête plus tard) ;
//   - suivi : le décompte d'instance existant (InstanceProgress) est réemployé hors
//     exemplaire, sans aucun changement de protocole ni du client.
//
// Limite de ce lot : une opération se tient dans le monde persistant ; un exemplaire
// partagé entre factions (clé `shared` d'un modèle d'instance) existe côté moteur mais
// aucune opération ne s'y joue encore.
//
// Thread : tick du shard. Documentation : docs/world/OPERATIONS.md.

#include "src/shardd/app/ServerAppInternal.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <string>
#include <vector>

namespace engine::server
{
	using namespace engine::server::sa_detail;

	namespace
	{
		namespace cells = engine::world::cells;

		/// Période (ms) du tick des opérations.
		constexpr uint64_t kOperationTickPeriodMs = 500;
		/// Portée (m) à laquelle un joueur prend l'objet posé (marge de position comprise).
		constexpr float kOperationTakeReachM = 6.0f;
		/// Marge (m) au-delà de l'aire avant que le porteur ne lâche l'objet.
		constexpr float kOperationLeaveMarginM = 10.0f;
		/// Période (ms) de rafraîchissement du suivi (temps restant).
		constexpr uint64_t kOperationTrackerPeriodMs = 5000;
		/// Durée (ms) pendant laquelle le suivi reste affiché après la fin.
		constexpr uint64_t kOperationTrackerLingerMs = 12000;

		bool IsAlive(const ConnectedClient& client)
		{
			return client.stats.currentHealth > 0u && (client.stateFlags & kEntityStateDead) == 0u;
		}

		/// « le reliquaire » -> « Le reliquaire » (première lettre ASCII seulement).
		std::string Sentence(std::string name)
		{
			if (!name.empty() && name[0] >= 'a' && name[0] <= 'z')
				name[0] = static_cast<char>(name[0] - 'a' + 'A');
			return name;
		}

		std::string DisplayName(const ConnectedClient& client)
		{
			return client.characterName.empty() ? "P" + std::to_string(client.clientId) : client.characterName;
		}
	}

	bool ServerApp::InitOperations()
	{
		m_operationCatalog.Clear();
		m_operations.clear();
		const std::string rel = "operations/operations.json";
		const std::string text = engine::platform::FileSystem::ReadAllTextContent(m_config, rel);
		if (text.empty())
		{
			LOG_INFO(Net, "[ServerApp] Operations : {} absent (aucune operation)", rel);
			return true;
		}
		std::string error, warning;
		if (!m_operationCatalog.AddFromText(text, error, warning))
		{
			LOG_ERROR(Net, "[ServerApp] Operations : {} ({})", error, rel);
			return false;
		}
		// Positions : l'aire et les zones de livraison sont des points de quête GÉNÉRÉS. Une
		// opération dont un point manque (monde pas encore régénéré) est écartée, sans erreur.
		struct Resolved { cells::CellMap map; double x, y, z; float radius; };
		std::vector<Resolved> resolved;
		for (size_t i = 0; i < m_operationCatalog.Count();)
		{
			OperationDef& def = m_operationCatalog.MutableAt(i);
			const std::optional<cells::CellMap> map = cells::CellMapFromWorldId(def.world);
			const size_t area = map ? m_questSpots.IndexOf(*map, QuestSpotKind::Spot, def.areaSpot) : QuestSpots::kNone;
			bool ok = map.has_value() && area != QuestSpots::kNone && m_archetypeLibrary.Find(def.objectArchetypeId) != nullptr;
			for (OperationMissionDef& mission : def.missions)
			{
				if (!ok || mission.goal != OperationGoal::Deliver)
					continue;
				const size_t spot = m_questSpots.IndexOf(*map, QuestSpotKind::Spot, mission.deliverySpot);
				if (spot == QuestSpots::kNone)
				{
					ok = false;
					break;
				}
				const QuestSpotDef& s = m_questSpots.At(spot);
				mission.deliveryX = s.x;
				mission.deliveryZ = s.z;
				mission.deliveryRadiusM = s.radiusMeters;
			}
			if (!ok)
			{
				warning += "operations: opération '" + def.id + "' écartée (carte, point de quête ou archétype de l'objet introuvable) ; ";
				m_operationCatalog.Remove(i);
				continue;
			}
			const QuestSpotDef& a = m_questSpots.At(area);
			resolved.push_back({ *map, a.x, a.y, a.z, a.radiusMeters });
			++i;
		}
		// Le catalogue ne bouge plus : les tenues peuvent pointer sur ses définitions.
		m_operations.reserve(m_operationCatalog.Count());
		for (size_t i = 0; i < m_operationCatalog.Count(); ++i)
		{
			const Resolved& r = resolved[i];
			OperationLive live(OperationRun(&m_operationCatalog.At(i), r.x, r.y, r.z));
			live.map = r.map;
			live.areaX = r.x;
			live.areaZ = r.z;
			live.areaRadiusM = r.radius;
			m_operations.push_back(std::move(live));
		}
		// Quêtes de mission qui visent une opération ou une mission inconnue : signalées.
		for (const QuestDefinition& quest : m_questRuntime.Definitions())
			for (const QuestStepDefinition& step : quest.steps)
			{
				if (step.type != QuestStepType::Operation)
					continue;
				bool known = false;
				for (size_t i = 0; i < m_operationCatalog.Count() && !known; ++i)
					for (const OperationMissionDef& mission : m_operationCatalog.At(i).missions)
						known = known || step.targetId == OperationQuestTarget(m_operationCatalog.At(i).id, mission.id);
				if (!known)
					warning += "operations: quête '" + quest.questId + "' : mission '" + step.targetId + "' inconnue ; ";
			}
		LOG_INFO(Net, "[ServerApp] Operations : {} operation(s){}{}", m_operations.size(), warning.empty() ? "" : " — ", warning);
		return true;
	}

	void ServerApp::TickOperations(uint64_t nowMs)
	{
		if (m_operations.empty())
			return;
		if (m_lastOperationTickMs != 0u && nowMs < m_lastOperationTickMs + kOperationTickPeriodMs)
			return;
		m_lastOperationTickMs = nowMs;

		for (OperationLive& live : m_operations)
		{
			const OperationDef& def = live.run.Def();
			std::vector<OperationEvent> events;
			const float areaR2 = live.areaRadiusM * live.areaRadiusM;

			// 1. Inscription des joueurs de l'aire qui ont la quête d'une mission ; le premier
			//    ouvre l'opération si elle attend.
			for (ConnectedClient& client : m_clients)
			{
				if (client.persistenceCharacterKey == 0 || client.instanceId != 0u || !IsAlive(client)
					|| ClientCellMap(client) != live.map
					|| DistanceSquaredXZ(client.positionMetersX, client.positionMetersZ, static_cast<float>(live.areaX),
						static_cast<float>(live.areaZ)) > areaR2)
					continue;
				if (live.run.Phase() == OperationPhase::Cooldown || live.run.MissionOf(client.persistenceCharacterKey) != OperationCatalog::kNone)
					continue;
				for (size_t m = 0; m < def.missions.size(); ++m)
				{
					if (!m_questRuntime.HasOpenStep(client.questStates, QuestStepType::Operation, OperationQuestTarget(def.id, def.missions[m].id)))
						continue;
					// Mission déjà jouée dans cette tenue (réussie ou manquée avant son arrivée) : il
					// n'y prend pas part, sa quête reste ouverte pour la tenue suivante.
					if (live.run.Phase() == OperationPhase::Running && live.run.Outcome(m) != OperationMissionOutcome::Open)
						break;
					if (live.run.Phase() == OperationPhase::Idle)
						(void)live.run.Start(nowMs, events);
					if (live.run.Enroll(client.persistenceCharacterKey, m))
					{
						SendChatSystemNotice(client, "Opération « " + def.name + " » : vous y prenez part. " + def.missions[m].label
							+ ". Approchez de " + def.objectName + " et appuyez sur E pour le prendre ; /poser pour le lâcher.");
						live.trackerDirty = true;
					}
					break;
				}
			}

			// 2. Porteur : parti, tombé ou sorti de l'aire, il lâche l'objet ; sinon sa position
			//    est suivie (livraison dans la zone de sa mission).
			if (live.run.ObjectState() == OperationObjectState::Carried)
			{
				const uint64_t carrier = live.run.Carrier();
				ConnectedClient* c = FindConnectedClientByCharacterKey(carrier);
				double x = 0.0, y = 0.0, z = 0.0;
				live.run.ObjectPosition(x, y, z);
				const float leaveR = live.areaRadiusM + kOperationLeaveMarginM;
				const bool gone = c == nullptr || c->instanceId != 0u || !IsAlive(*c) || ClientCellMap(*c) != live.map
					|| DistanceSquaredXZ(c->positionMetersX, c->positionMetersZ, static_cast<float>(live.areaX),
						static_cast<float>(live.areaZ)) > leaveR * leaveR;
				if (gone)
				{
					// Tombé ou sorti de l'aire : l'objet reste où le porteur a été vu en dernier
					// (dans l'aire). Mort sur place : à ses pieds.
					if (c != nullptr && c->instanceId == 0u && ClientCellMap(*c) == live.map
						&& DistanceSquaredXZ(c->positionMetersX, c->positionMetersZ, static_cast<float>(live.areaX),
							static_cast<float>(live.areaZ)) <= leaveR * leaveR)
					{
						x = c->positionMetersX; y = c->positionMetersY; z = c->positionMetersZ;
					}
					live.run.Release(carrier, x, y, z, "left", nowMs, events);
				}
				else
				{
					live.run.CarrierAt(c->positionMetersX, c->positionMetersY, c->positionMetersZ, nowMs, events);
				}
			}

			// 3. Temps : garde cumulée, port trop long, retour de l'objet, fin, repos.
			live.run.Tick(nowMs, events);
			ApplyOperationEvents(live, events, nowMs);
			// L'objet posé a disparu sans que l'opération l'ait retiré (commande de MJ) : il est
			// reposé là où l'opération le sait.
			if ((live.run.ObjectState() == OperationObjectState::AtRest || live.run.ObjectState() == OperationObjectState::Dropped)
				&& (live.objectEntity == 0 || FindMobByEntityId(live.objectEntity) == nullptr))
			{
				OperationEvent placed;
				placed.kind = OperationEvent::Kind::ObjectPlaced;
				live.run.ObjectPosition(placed.x, placed.y, placed.z);
				live.objectEntity = 0;
				ApplyOperationEvents(live, { placed }, nowMs);
			}

			// 4. Suivi : aux inscrits présents dans l'aire, à chaque changement et toutes les 5 s.
			const bool showing = live.run.Phase() == OperationPhase::Running
				|| (live.run.Phase() == OperationPhase::Cooldown && nowMs < live.endedAtMs + kOperationTrackerLingerMs);
			const bool refresh = live.trackerDirty || nowMs >= live.lastTrackerMs + kOperationTrackerPeriodMs;
			for (ConnectedClient& client : m_clients)
			{
				const bool tracked = live.trackerClients.count(client.clientId) != 0u;
				const bool wanted = showing && client.instanceId == 0u && ClientCellMap(client) == live.map
					&& live.run.MissionOf(client.persistenceCharacterKey) != OperationCatalog::kNone
					&& DistanceSquaredXZ(client.positionMetersX, client.positionMetersZ, static_cast<float>(live.areaX),
						static_cast<float>(live.areaZ)) <= (live.areaRadiusM + kOperationLeaveMarginM) * (live.areaRadiusM + kOperationLeaveMarginM);
				if (wanted && (refresh || !tracked))
				{
					SendOperationTracker(client, live, nowMs);
					live.trackerClients.insert(client.clientId);
				}
				else if (!wanted && tracked)
				{
					// Hors exemplaire seulement : dans un exemplaire, le suivi est celui du donjon.
					if (client.instanceId == 0u)
						(void)SendDatagram(client.endpoint, EncodeInstanceProgress(InstanceProgressMessage{}));
					live.trackerClients.erase(client.clientId);
				}
			}
			if (refresh)
			{
				live.lastTrackerMs = nowMs;
				live.trackerDirty = false;
			}
			// Clients partis : plus rien à leur envoyer.
			for (auto it = live.trackerClients.begin(); it != live.trackerClients.end();)
				it = FindConnectedClient(*it) == nullptr ? live.trackerClients.erase(it) : std::next(it);
		}
	}

	void ServerApp::ApplyOperationEvents(OperationLive& live, const std::vector<OperationEvent>& events, uint64_t nowMs)
	{
		if (events.empty())
			return;
		const OperationDef& def = live.run.Def();
		live.trackerDirty = true;
		// Message à tous les inscrits connectés.
		auto notifyAll = [&](const std::string& text) {
			for (const auto& [characterKey, mission] : live.run.Participants())
				if (ConnectedClient* c = FindConnectedClientByCharacterKey(characterKey); c != nullptr)
					SendChatSystemNotice(*c, text);
		};
		auto removeObject = [&]() {
			if (live.objectEntity != 0)
			{
				(void)RemoveMobByGm(live.objectEntity);
				live.objectEntity = 0;
			}
		};
		auto nameOf = [&](uint64_t characterKey) {
			const ConnectedClient* c = FindConnectedClientByCharacterKey(characterKey);
			return c != nullptr ? DisplayName(*c) : std::string("Quelqu'un");
		};
		for (const OperationEvent& e : events)
		{
			switch (e.kind)
			{
			case OperationEvent::Kind::Started:
				LOG_INFO(Net, "[ServerApp] Operation ouverte (operation={})", def.id);
				break;
			case OperationEvent::Kind::ObjectPlaced:
			{
				removeObject();
				const uint32_t zoneId = cells::CellZoneId(cells::CellFromPosition(static_cast<float>(e.x), static_cast<float>(e.z)), live.map);
				live.objectEntity = SpawnGmMob(def.objectArchetypeId, zoneId, static_cast<float>(e.x), static_cast<float>(e.y),
					static_cast<float>(e.z));
				if (MobEntity* object = FindMobByEntityId(live.objectEntity); object != nullptr)
				{
					// Objet posé : immobile (créature scriptée sans ordre de marche), sans récompense.
					// Même pose que le PNJ d'une escorte (ServerAppQuestRoutes.cpp).
					object->questScripted = true;
					object->noRewards = true;
				}
				break;
			}
			case OperationEvent::Kind::ObjectTaken:
				removeObject();
				notifyAll(nameOf(e.characterId) + " porte " + def.objectName + ".");
				break;
			case OperationEvent::Kind::ObjectDropped:
				notifyAll(e.reason == "limit" ? Sentence(def.objectName) + " échappe à " + nameOf(e.characterId) + " : il est à terre."
					: (e.reason == "done" ? nameOf(e.characterId) + " repose " + def.objectName + " : sa mission est accomplie."
					: nameOf(e.characterId) + " a lâché " + def.objectName + " : il est à terre."));
				break;
			case OperationEvent::Kind::ObjectReturned:
				notifyAll(Sentence(def.objectName) + " est revenu à sa place.");
				break;
			case OperationEvent::Kind::MissionSucceeded:
			case OperationEvent::Kind::MissionFailed:
			{
				if (e.mission >= def.missions.size())
					break;
				const bool success = e.kind == OperationEvent::Kind::MissionSucceeded;
				const std::string target = OperationQuestTarget(def.id, def.missions[e.mission].id);
				const uint64_t epochMs = NowUnixEpochMsUtc();
				for (const auto& [characterKey, mission] : live.run.Participants())
				{
					if (mission != e.mission)
						continue;
					ConnectedClient* c = FindConnectedClientByCharacterKey(characterKey);
					if (c == nullptr)
						continue; // déconnecté : sa quête reste ouverte pour une prochaine tenue
					if (success)
					{
						SendChatSystemNotice(*c, "Mission accomplie : " + def.missions[e.mission].label + ".");
						ApplyQuestEventSolo(*c, QuestStepType::Operation, target, 1, "operation_success", true);
					}
					else
					{
						std::vector<QuestProgressDelta> deltas;
						if (!m_questRuntime.FailQuestsWithOpenStep(c->questStates, QuestStepType::Operation, target, epochMs, deltas))
							continue;
						SendChatSystemNotice(*c, "Mission manquée : " + def.missions[e.mission].label + ".");
						FinalizeQuestDeltas(*c, deltas, "operation_failed");
					}
				}
				LOG_INFO(Net, "[ServerApp] Operation {} : mission {} {}", def.id, def.missions[e.mission].id, success ? "reussie" : "manquee");
				break;
			}
			case OperationEvent::Kind::Ended:
				removeObject();
				live.endedAtMs = nowMs;
				notifyAll("Opération « " + def.name + " » : " + (e.reason == "delivered" ? Sentence(def.objectName) + " a été livré."
					: (e.reason == "timeout" ? "le temps est écoulé." : "toutes les missions sont jouées."))
					+ " Elle se tiendra de nouveau dans " + std::to_string((def.cooldownSeconds + 59u) / 60u) + " min.");
				LOG_INFO(Net, "[ServerApp] Operation close (operation={}, raison={}, participants={})", def.id, e.reason,
					live.run.Participants().size());
				break;
			case OperationEvent::Kind::Reopened:
				LOG_INFO(Net, "[ServerApp] Operation de nouveau disponible (operation={})", def.id);
				break;
			}
		}
	}

	void ServerApp::SendOperationTracker(ConnectedClient& client, const OperationLive& live, uint64_t nowMs)
	{
		const OperationDef& def = live.run.Def();
		const size_t mission = live.run.MissionOf(client.persistenceCharacterKey);
		if (mission == OperationCatalog::kNone)
			return;
		InstanceProgressMessage message{};
		message.active = true;
		const OperationMissionOutcome outcome = live.run.Outcome(mission);
		// Issue affichée : celle de SA mission (0 en cours, 1 réussie, 2 manquée).
		message.outcome = static_cast<uint8_t>(outcome == OperationMissionOutcome::Succeeded ? 1u
			: (outcome == OperationMissionOutcome::Failed ? 2u : 0u));
		message.title = "Opération : " + def.name;
		auto line = [&](std::string label, uint32_t current, uint32_t required) {
			InstanceObjectiveWire o{};
			o.label = std::move(label);
			o.required = static_cast<uint16_t>(std::min<uint32_t>(std::max<uint32_t>(required, 1u), 0xFFFFu));
			o.current = static_cast<uint16_t>(std::min<uint32_t>(current, o.required));
			message.objectives.push_back(std::move(o));
		};
		// 1. Sa mission.
		const OperationMissionDef& md = def.missions[mission];
		if (md.goal == OperationGoal::Hold)
			line(md.label + " (secondes)", live.run.HoldSeconds(mission), md.holdSeconds);
		else
			line(md.label, outcome == OperationMissionOutcome::Succeeded ? 1u : 0u, 1u);
		// 2. Où est l'objet.
		std::string where;
		switch (live.run.ObjectState())
		{
		case OperationObjectState::AtRest: where = Sentence(def.objectName) + " : à sa place"; break;
		case OperationObjectState::Dropped: where = Sentence(def.objectName) + " : à terre"; break;
		case OperationObjectState::Delivered: where = Sentence(def.objectName) + " : livré"; break;
		case OperationObjectState::Carried:
		{
			const ConnectedClient* c = FindConnectedClientByCharacterKey(live.run.Carrier());
			where = Sentence(def.objectName) + " : porté par " + (c != nullptr ? DisplayName(*c) : std::string("quelqu'un"));
			break;
		}
		default: where = Sentence(def.objectName) + " : retiré"; break;
		}
		const bool mine = live.run.ObjectState() == OperationObjectState::Carried
			&& live.run.MissionOf(live.run.Carrier()) == mission;
		line(std::move(where), mine ? 1u : 0u, 1u);
		// 3. Temps restant, en minutes entamées.
		if (live.run.Phase() == OperationPhase::Running)
			line("Minutes restantes", (live.run.SecondsLeft(nowMs) + 59u) / 60u, (def.durationSeconds + 59u) / 60u);
		(void)SendDatagram(client.endpoint, EncodeInstanceProgress(message));
	}

	void ServerApp::HandleOperationObjectUse(ConnectedClient& client, std::string_view operationId)
	{
		const uint64_t nowMs = NowMonotonicMs();
		// Sans identifiant : « /poser » — le joueur lâche l'objet qu'il porte, où qu'il soit.
		if (operationId.empty())
		{
			for (OperationLive& live : m_operations)
			{
				if (live.run.ObjectState() != OperationObjectState::Carried || live.run.Carrier() != client.persistenceCharacterKey)
					continue;
				std::vector<OperationEvent> events;
				live.run.Release(client.persistenceCharacterKey, client.positionMetersX, client.positionMetersY,
					client.positionMetersZ, "left", nowMs, events);
				ApplyOperationEvents(live, events, nowMs);
				return;
			}
			SendChatSystemNotice(client, "Vous ne portez rien.");
			return;
		}
		for (OperationLive& live : m_operations)
		{
			const OperationDef& def = live.run.Def();
			if (def.id != operationId)
				continue;
			if (client.instanceId != 0u || !IsAlive(client) || ClientCellMap(client) != live.map)
				return;
			double x = 0.0, y = 0.0, z = 0.0;
			live.run.ObjectPosition(x, y, z);
			const bool placed = live.run.ObjectState() == OperationObjectState::AtRest || live.run.ObjectState() == OperationObjectState::Dropped;
			if (placed && DistanceSquaredXZ(client.positionMetersX, client.positionMetersZ, static_cast<float>(x), static_cast<float>(z))
					> kOperationTakeReachM * kOperationTakeReachM)
			{
				SendChatSystemNotice(client, "Approchez-vous de " + def.objectName + ".");
				return;
			}
			std::vector<OperationEvent> events;
			const OperationTakeResult result = live.run.Take(client.persistenceCharacterKey, nowMs, events);
			switch (result)
			{
			case OperationTakeResult::Taken:
				SendChatSystemNotice(client, "Vous portez " + def.objectName + " : il vous échappera dans "
					+ std::to_string(def.carrySeconds) + " secondes. /poser pour le lâcher avant.");
				break;
			case OperationTakeResult::NotEnrolled:
				SendChatSystemNotice(client, Sentence(def.objectName) + " n'est pas pour vous : prenez d'abord une mission de cette opération.");
				break;
			case OperationTakeResult::MissionDone:
				SendChatSystemNotice(client, "Votre mission est jouée pour cette fois.");
				break;
			case OperationTakeResult::AlreadyCarried:
				SendChatSystemNotice(client, "Quelqu'un porte déjà " + def.objectName + ".");
				break;
			case OperationTakeResult::Locked:
				SendChatSystemNotice(client, "Vos mains tremblent encore : attendez un peu avant de reprendre " + def.objectName + ".");
				break;
			case OperationTakeResult::NotRunning:
			case OperationTakeResult::NotThere:
				SendChatSystemNotice(client, "Il n'y a rien à prendre pour l'instant.");
				break;
			}
			ApplyOperationEvents(live, events, nowMs);
			return;
		}
	}
}
