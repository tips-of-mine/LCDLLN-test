// Lot 3 bis du 09/12/2026 — ESCORTES ET INFILTRATIONS : ce que le shard fait vivre dans le
// monde pour les objectifs « escorter » et « s'infiltrer ». Règles pures dans
// src/shardd/gameplay/quest/QuestEscort.h (déroulement d'une escorte),
// src/shardd/gameplay/quest/QuestStealth.h (cône de vision, jauge, alerte) et
// src/shardd/world/QuestRoutes.h (trajets et gardes). Voir docs/world/QUETES.md §13.
//
//   Escorte (décisions du propriétaire du 09/12/2026 : Q1 a, Q2 a, Q3 a, Q8 b)
//     - le PNJ apparaît quand un participant est près du départ ; il suit SEUL son trajet et
//       s'arrête dès qu'aucun participant n'est à moins de 25 m ;
//     - à certains points, une embuscade surgit : ses créatures frappent le PNJ, qui peut
//       mourir ; les joueurs le protègent en les abattant ;
//     - un chariot (s'il y en a un) suit le PNJ, son conducteur à pied ;
//     - arrivé au bout, les participants proches sont crédités ; PNJ mort ou abandonné
//       90 s : l'escorte est perdue (la quête se retente après son délai `retrySeconds`).
//
//   Infiltration (Q4 a, Q5 a, Q6 a, C2)
//     - les gardes d'une zone n'existent que tant qu'un joueur s'y infiltre ;
//     - un garde voit dans un cône devant lui ; accroupi, on n'est vu qu'à mi-portée ;
//     - vu 3 s, le joueur est repéré : le garde l'attaque, le joueur peut se défendre ;
//     - le garde encore vivant 8 s plus tard, ou un second garde qui repère quelqu'un :
//       alerte générale, les infiltrations de la zone échouent.
//
// Limite de ce lot : escortes et gardes ne vivent que dans le monde persistant (pas dans
// un exemplaire de carte instanciée).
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
		namespace cells = engine::world::cells;

		/// Période (ms) du tick des escortes et des gardes.
		constexpr uint64_t kRouteTickPeriodMs = 200;
		/// Rayon (m) autour du départ dans lequel un participant ouvre l'escorte.
		constexpr float kEscortStartRadiusM = QuestEscortRun::kFollowRadiusM;
		/// Rayon (m) autour du PNJ dans lequel un participant est crédité à l'arrivée, et
		/// dans lequel l'échec de l'escorte lui est imputé.
		constexpr float kEscortCreditRadiusM = 40.0f;
		/// Distance (m) à laquelle le chariot suit son conducteur.
		constexpr float kWagonFollowM = 4.5f;
		/// Rayon (m) d'apparition d'une embuscade autour du PNJ.
		constexpr float kAmbushRadiusM = 11.0f;
		/// Laisse (m) des créatures d'une embuscade.
		constexpr float kAmbushLeashM = 60.0f;
		/// Distance (m) aux gardes d'une zone sous laquelle un joueur en infiltration les fait
		/// apparaître.
		constexpr float kGuardWakeRadiusM = 250.0f;
		/// Durée (ms) sans joueur en infiltration au bout de laquelle les gardes sont retirés.
		constexpr uint64_t kGuardSleepMs = 60000;
		/// Délai (ms) de retour d'un garde abattu, zone redevenue calme.
		constexpr uint64_t kGuardRespawnMs = 45000;
		/// Durée (ms) pendant laquelle la jauge reste sur « alarme donnée » après un échec.
		constexpr uint64_t kGeneralShownMs = 4000;
		/// Distance (m) à laquelle un point de ronde est tenu pour atteint.
		constexpr float kPatrolArriveM = 0.8f;

		bool IsAlive(const ConnectedClient& client)
		{
			return client.stats.currentHealth > 0u && (client.stateFlags & kEntityStateDead) == 0u;
		}

		bool IsAlive(const MobEntity* mob)
		{
			return mob != nullptr && !mob->pendingDespawn && mob->stats.currentHealth > 0u
				&& (mob->stateFlags & kEntityStateDead) == 0u;
		}

		/// Vrai si l'état d'animation rapporté par le client est une posture accroupie.
		bool IsCrouched(const ConnectedClient& client)
		{
			return client.animationState == static_cast<uint8_t>(AvatarAnimState::CrouchIdle)
				|| client.animationState == static_cast<uint8_t>(AvatarAnimState::CrouchWalk);
		}

		/// Nom d'escorte en tête de phrase : « le pèlerin » -> « Le pèlerin » (première lettre
		/// ASCII seulement ; un nom qui commence par une lettre accentuée est laissé tel quel).
		std::string Sentence(std::string name)
		{
			if (!name.empty() && name[0] >= 'a' && name[0] <= 'z')
				name[0] = static_cast<char>(name[0] - 'a' + 'A');
			return name;
		}

		/// Zone (cellule) d'un point de la carte \p map : là où une créature apparaît.
		uint32_t ZoneIdAt(cells::CellMap map, double x, double z)
		{
			return cells::CellZoneId(cells::CellFromPosition(static_cast<float>(x), static_cast<float>(z)), map);
		}
	}

	bool ServerApp::InitQuestRoutes()
	{
		std::string error;
		std::string warning;
		if (!m_questRoutes.LoadForCellWorld(m_config, error, warning))
		{
			LOG_ERROR(Net, "[ServerApp] Trajets de quete : {}", error);
			return false;
		}
		LOG_INFO(Net, "[ServerApp] Trajets de quete : {} escorte(s), {} garde(s){}{}", m_questRoutes.Escorts().size(),
			m_questRoutes.Guards().size(), warning.empty() ? "" : " — ", warning);

		// Un garde par entrée, une zone par (zone, carte).
		m_questGuards.clear();
		m_questGuardZones.clear();
		for (size_t i = 0; i < m_questRoutes.Guards().size(); ++i)
		{
			const QuestGuardDef& def = m_questRoutes.Guards()[i];
			QuestGuardRunState guard;
			guard.guardIndex = i;
			m_questGuards.push_back(std::move(guard));
			const bool known = std::any_of(m_questGuardZones.begin(), m_questGuardZones.end(),
				[&](const QuestGuardZoneState& z) { return z.zone == def.zone && z.map == def.map; });
			if (!known)
			{
				QuestGuardZoneState zone;
				zone.zone = def.zone;
				zone.map = def.map;
				m_questGuardZones.push_back(std::move(zone));
			}
			if (m_archetypeLibrary.Find(def.archetypeId) == nullptr)
				LOG_WARN(Net, "[ServerApp] Garde '{}' : archetype {} inconnu (il n'apparaitra pas)", def.id, def.archetypeId);
		}
		for (const QuestEscortDef& def : m_questRoutes.Escorts())
		{
			if (m_archetypeLibrary.Find(def.archetypeId) == nullptr)
				LOG_WARN(Net, "[ServerApp] Escorte '{}' : archetype {} inconnu (elle ne partira pas)", def.id, def.archetypeId);
		}

		// Une étape qui vise une escorte ou une zone gardée inconnue ne pourrait jamais être
		// remplie (ou jamais échouer) : signalée.
		for (const QuestDefinition& def : m_questRuntime.Definitions())
		{
			for (const QuestStepDefinition& step : def.steps)
			{
				if (step.type == QuestStepType::Escort)
				{
					const bool prefixed = step.targetId.rfind("escort:", 0) == 0;
					if (!prefixed || m_questRoutes.EscortIndexOf(std::string_view(step.targetId).substr(7)) == QuestRoutes::kNone)
						LOG_WARN(Net, "[ServerApp] Quete '{}' : escorte '{}' absente de quest_routes.json (etape impossible)",
							def.questId, step.targetId);
				}
				else if (step.type == QuestStepType::Infiltrate && !m_questRoutes.HasZone(step.alertZone))
				{
					LOG_WARN(Net, "[ServerApp] Quete '{}' : zone gardee '{}' absente de quest_routes.json (aucun garde)",
						def.questId, step.alertZone);
				}
			}
		}
		return true;
	}

	void ServerApp::TickQuestRoutes(uint64_t nowMs)
	{
		if (m_questRoutes.Escorts().empty() && m_questRoutes.Guards().empty())
			return;
		if (m_lastQuestRouteTickMs != 0u && nowMs < m_lastQuestRouteTickMs + kRouteTickPeriodMs)
			return;
		// Premier tick : un pas nominal ; un long arrêt du shard ne remplit pas les jauges d'un coup.
		const uint32_t dtMs = m_lastQuestRouteTickMs == 0u ? static_cast<uint32_t>(kRouteTickPeriodMs)
			: static_cast<uint32_t>(std::min<uint64_t>(nowMs - m_lastQuestRouteTickMs, 1000u));
		m_lastQuestRouteTickMs = nowMs;
		TickQuestEscorts(nowMs);
		TickQuestGuards(nowMs, dtMs);
	}

	void ServerApp::StepQuestScriptedMob(MobEntity& mob)
	{
		if (!mob.questMoving)
		{
			mob.velocityMetersPerSecondX = 0.0f;
			mob.velocityMetersPerSecondZ = 0.0f;
			return;
		}
		const float beforeX = mob.questMoveX - mob.positionMetersX;
		const float beforeZ = mob.questMoveZ - mob.positionMetersZ;
		const float before = std::sqrt(beforeX * beforeX + beforeZ * beforeZ);
		(void)MoveMobTowards(mob, mob.questMoveX, mob.questMoveZ);
		// Altitude : interpolée le long du tronçon jusqu'à celle du point visé (le shard ne
		// connaît pas le relief ; les points du trajet portent l'altitude du terrain).
		if (before > 0.01f)
		{
			const float afterX = mob.questMoveX - mob.positionMetersX;
			const float afterZ = mob.questMoveZ - mob.positionMetersZ;
			const float ratio = std::clamp(std::sqrt(afterX * afterX + afterZ * afterZ) / before, 0.0f, 1.0f);
			mob.positionMetersY = mob.questMoveY + (mob.positionMetersY - mob.questMoveY) * ratio;
		}
		// Le poste suit la marche : un garde qui revient de combat regagne l'endroit où il
		// en était, et la laisse d'une créature escortée n'a pas d'objet.
		mob.homePositionMetersX = mob.positionMetersX;
		mob.homePositionMetersZ = mob.positionMetersZ;
	}

	bool ServerApp::UpdateQuestPredator(MobEntity& mob)
	{
		MobEntity* prey = FindMobByEntityId(mob.questPreyEntityId);
		if (!IsAlive(prey))
		{
			mob.questPreyEntityId = 0;
			return false;
		}
		const float dx = prey->positionMetersX - mob.positionMetersX;
		const float dz = prey->positionMetersZ - mob.positionMetersZ;
		const float dist = std::sqrt(dx * dx + dz * dz);
		if (dist > mob.combat.attackRangeMeters)
		{
			// Même distance d'arrêt que contre un joueur : jamais « dans » la cible.
			const float stopDistance = std::max(1.0f, mob.combat.attackRangeMeters * 0.8f);
			const float ratio = (dist - stopDistance) / dist;
			(void)MoveMobTowards(mob, mob.positionMetersX + dx * ratio, mob.positionMetersZ + dz * ratio);
			return true;
		}
		mob.velocityMetersPerSecondX = 0.0f;
		mob.velocityMetersPerSecondZ = 0.0f;
		if (dist > 0.05f)
			mob.yawRadians = std::atan2(dx, dz);
		if (m_currentTick < mob.combat.nextAttackTick)
			return true;
		mob.combat.nextAttackTick = m_currentTick + mob.combat.cooldownTicks;
		const combat::AttackRollResult roll = combat::ResolveAttackRoll(mob.combat.damagePerHit, mob.combat.accuracy,
			mob.combat.critRate, mob.combat.critMult, NextCombatRoll01(), NextCombatRoll01());
		if (roll.miss)
			return true;
		const uint32_t applied = std::min(roll.damage, prey->stats.currentHealth);
		prey->stats.currentHealth -= applied;
		if (prey->stats.currentHealth == 0u)
		{
			// Mort d'une créature tuée par une créature : ni butin ni expérience pour personne.
			prey->stateFlags |= kEntityStateDead;
			prey->pendingDespawn = true;
			prey->questMoving = false;
			prey->velocityMetersPerSecondX = 0.0f;
			prey->velocityMetersPerSecondZ = 0.0f;
			mob.questPreyEntityId = 0;
			LOG_INFO(Net, "[ServerApp] PNJ escorte abattu (entity_id={}, par mob_entity_id={})", prey->entityId, mob.entityId);
		}
		return true;
	}

	void ServerApp::TickQuestEscorts(uint64_t nowMs)
	{
		const std::vector<QuestEscortDef>& routes = m_questRoutes.Escorts();

		// 1. Ouvrir une escorte quand un participant vivant est près de son départ.
		for (size_t r = 0; r < routes.size(); ++r)
		{
			const QuestEscortDef& route = routes[r];
			const bool running = std::any_of(m_questEscorts.begin(), m_questEscorts.end(),
				[r](const QuestEscortRunState& e) { return e.routeIndex == r; });
			if (running)
				continue;
			const std::string target = "escort:" + route.id;
			const QuestRoutePoint& start = route.points.front();
			bool wanted = false;
			for (const ConnectedClient& client : m_clients)
			{
				if (client.instanceId != 0u || !IsAlive(client) || ClientCellMap(client) != route.map
					|| !m_questRuntime.HasOpenStep(client.questStates, QuestStepType::Escort, target))
					continue;
				if (DistanceSquaredXZ(client.positionMetersX, client.positionMetersZ, static_cast<float>(start.x),
					static_cast<float>(start.z)) <= kEscortStartRadiusM * kEscortStartRadiusM)
				{
					wanted = true;
					break;
				}
			}
			if (!wanted)
				continue;

			const uint32_t zoneId = ZoneIdAt(route.map, start.x, start.z);
			QuestEscortRunState state;
			state.routeIndex = r;
			state.npc = SpawnGmMob(route.archetypeId, zoneId, static_cast<float>(start.x), static_cast<float>(start.y),
				static_cast<float>(start.z));
			if (state.npc == 0)
				continue; // archétype inconnu : déjà signalé au chargement
			// Direction du premier tronçon : le PNJ part tourné vers sa route, le chariot derrière lui.
			const QuestRoutePoint& next = route.points[1];
			const double segX = next.x - start.x, segZ = next.z - start.z;
			const double segLen = std::max(0.001, std::hypot(segX, segZ));
			if (MobEntity* npc = FindMobByEntityId(state.npc); npc != nullptr)
			{
				npc->questScripted = true;
				npc->noRewards = true;
				npc->moveSpeedMetersPerSecond = route.speedMetersPerSecond;
				npc->yawRadians = static_cast<float>(std::atan2(segX, segZ));
			}
			if (route.wagonArchetypeId != 0u)
			{
				state.wagon = SpawnGmMob(route.wagonArchetypeId, zoneId,
					static_cast<float>(start.x - segX / segLen * kWagonFollowM), static_cast<float>(start.y),
					static_cast<float>(start.z - segZ / segLen * kWagonFollowM));
				if (MobEntity* wagon = FindMobByEntityId(state.wagon); wagon != nullptr)
				{
					wagon->questScripted = true;
					wagon->noRewards = true;
					wagon->moveSpeedMetersPerSecond = route.speedMetersPerSecond * 1.25f; // il rattrape son conducteur
					wagon->yawRadians = static_cast<float>(std::atan2(segX, segZ));
				}
			}
			m_questEscorts.push_back(std::move(state));
			LOG_INFO(Net, "[ServerApp] Escorte ouverte (escorte={}, pnj_entity_id={})", route.id, m_questEscorts.back().npc);
		}

		// 2. Faire avancer chaque escorte.
		for (QuestEscortRunState& escort : m_questEscorts)
		{
			const QuestEscortDef& route = routes[escort.routeIndex];
			const std::string target = "escort:" + route.id;
			MobEntity* npc = FindMobByEntityId(escort.npc);
			const bool npcAlive = IsAlive(npc);
			// Dernière position connue : celle du PNJ, sinon son départ (PNJ déjà retiré).
			const float npcX = npc != nullptr ? npc->positionMetersX : static_cast<float>(route.points.front().x);
			const float npcZ = npc != nullptr ? npc->positionMetersZ : static_cast<float>(route.points.front().z);

			QuestEscortInput input;
			input.nowMs = nowMs;
			input.npcX = npcX;
			input.npcZ = npcZ;
			input.npcAlive = npcAlive;
			for (const ConnectedClient& client : m_clients)
			{
				if (client.instanceId != 0u || ClientCellMap(client) != route.map
					|| !m_questRuntime.HasOpenStep(client.questStates, QuestStepType::Escort, target))
					continue;
				const float distSq = DistanceSquaredXZ(client.positionMetersX, client.positionMetersZ, npcX, npcZ);
				if (distSq > QuestEscortRun::kFollowRadiusM * QuestEscortRun::kFollowRadiusM)
					continue;
				if (std::find(escort.participants.begin(), escort.participants.end(), client.clientId) == escort.participants.end())
					escort.participants.push_back(client.clientId);
				if (IsAlive(client))
					++input.participantsNear;
			}
			std::erase_if(escort.attackers, [this](EntityId id) { return !IsAlive(FindMobByEntityId(id)); });

			// La plaque d'un PNJ d'ambiance ne montre pas ses points de vie : les participants
			// sont prévenus quand il tombe à la moitié, puis au quart.
			if (npcAlive && npc->stats.maxHealth > 0u)
			{
				const uint8_t threshold = npc->stats.currentHealth * 4u <= npc->stats.maxHealth ? uint8_t{ 2 }
					: (npc->stats.currentHealth * 2u <= npc->stats.maxHealth ? uint8_t{ 1 } : uint8_t{ 0 });
				if (threshold > escort.healthNotice)
				{
					escort.healthNotice = threshold;
					for (ConnectedClient& client : m_clients)
						if (std::find(escort.participants.begin(), escort.participants.end(), client.clientId) != escort.participants.end())
							SendChatSystemNotice(client, threshold == 2u ? Sentence(route.name) + " est presque à terre !"
								: Sentence(route.name) + " est blessé : il a perdu la moitié de ses forces.");
				}
			}

			// Trajet en tableaux plats pour le module pur.
			std::vector<float> xs(route.points.size()), zs(route.points.size());
			for (size_t k = 0; k < route.points.size(); ++k)
			{
				xs[k] = static_cast<float>(route.points[k].x);
				zs[k] = static_cast<float>(route.points[k].z);
			}
			const QuestEscortStepResult result = escort.run.Update(xs.data(), zs.data(), xs.size(), input);

			// Embuscades du point qui vient d'être atteint.
			if (result.pointReached && npc != nullptr)
			{
				for (const QuestAmbushDef& ambush : route.ambushes)
				{
					if (ambush.atPoint != result.reachedPoint)
						continue;
					for (uint32_t k = 0; k < ambush.count; ++k)
					{
						const double angle = (static_cast<double>(k) / ambush.count) * 2.0 * std::numbers::pi + 0.6;
						const float x = npcX + static_cast<float>(std::cos(angle)) * kAmbushRadiusM;
						const float z = npcZ + static_cast<float>(std::sin(angle)) * kAmbushRadiusM;
						const EntityId id = SpawnGmMob(ambush.archetypeId, npc->zoneId, x, npc->positionMetersY, z);
						if (id == 0)
							continue;
						if (MobEntity* mob = FindMobByEntityId(id); mob != nullptr)
						{
							mob->questPreyEntityId = escort.npc;
							mob->leashDistanceMeters = kAmbushLeashM;
						}
						escort.attackers.push_back(id);
					}
					for (ConnectedClient& client : m_clients)
						if (std::find(escort.participants.begin(), escort.participants.end(), client.clientId) != escort.participants.end())
							SendChatSystemNotice(client, "Embuscade ! Protégez " + route.name + ".");
					LOG_INFO(Net, "[ServerApp] Embuscade d'escorte (escorte={}, point={}, creatures={})", route.id,
						result.reachedPoint, ambush.count);
				}
			}

			switch (result.order)
			{
			case QuestEscortOrder::MoveTo:
				if (npc != nullptr)
				{
					npc->questMoving = true;
					npc->questMoveX = result.targetX;
					npc->questMoveZ = result.targetZ;
					npc->questMoveY = static_cast<float>(route.points[escort.run.NextPoint()].y);
				}
				break;
			case QuestEscortOrder::Hold:
				if (npc != nullptr)
					npc->questMoving = false;
				break;
			case QuestEscortOrder::Arrived:
				for (ConnectedClient& client : m_clients)
				{
					// Crédité : tout participant encore près du PNJ, vivant ou tombé.
					if (client.instanceId != 0u
						|| std::find(escort.participants.begin(), escort.participants.end(), client.clientId) == escort.participants.end()
						|| DistanceSquaredXZ(client.positionMetersX, client.positionMetersZ, npcX, npcZ)
							> kEscortCreditRadiusM * kEscortCreditRadiusM)
						continue;
					SendChatSystemNotice(client, Sentence(route.name) + " est arrivé à bon port.");
					ApplyQuestEventSolo(client, QuestStepType::Escort, target, 1, "quest_escort", true);
				}
				LOG_INFO(Net, "[ServerApp] Escorte arrivee (escorte={})", route.id);
				break;
			case QuestEscortOrder::Failed:
			{
				const uint64_t epochMs = NowUnixEpochMsUtc();
				for (ConnectedClient& client : m_clients)
				{
					if (std::find(escort.participants.begin(), escort.participants.end(), client.clientId) == escort.participants.end())
						continue;
					std::vector<QuestProgressDelta> deltas;
					if (!m_questRuntime.FailQuestsWithOpenStep(client.questStates, QuestStepType::Escort, target, epochMs, deltas))
						continue;
					SendChatSystemNotice(client, npcAlive ? Sentence(route.name) + " a été abandonné : la quête a échoué."
						: Sentence(route.name) + " est tombé : la quête a échoué.");
					FinalizeQuestDeltas(client, deltas, "quest_escort_failed");
				}
				LOG_INFO(Net, "[ServerApp] Escorte perdue (escorte={}, pnj_vivant={})", route.id, npcAlive);
				break;
			}
			case QuestEscortOrder::None:
				break;
			}

			// Chariot : il rejoint un point derrière son conducteur, dans l'axe de sa marche.
			if (MobEntity* wagon = FindMobByEntityId(escort.wagon); wagon != nullptr && npc != nullptr)
			{
				const float behindX = npc->positionMetersX - std::sin(npc->yawRadians) * kWagonFollowM;
				const float behindZ = npc->positionMetersZ - std::cos(npc->yawRadians) * kWagonFollowM;
				const bool far = DistanceSquaredXZ(wagon->positionMetersX, wagon->positionMetersZ, behindX, behindZ) > 0.36f;
				wagon->questMoving = npcAlive && far;
				wagon->questMoveX = behindX;
				wagon->questMoveZ = behindZ;
				wagon->questMoveY = npc->positionMetersY;
			}

			// Fin de l'escorte : PNJ, chariot et créatures d'embuscade quittent le monde.
			if (escort.run.Finished())
			{
				if (escort.npc != 0)
					(void)RemoveMobByGm(escort.npc);
				if (escort.wagon != 0)
					(void)RemoveMobByGm(escort.wagon);
				for (const EntityId id : escort.attackers)
					(void)RemoveMobByGm(id);
				escort.attackers.clear();
			}
		}
		std::erase_if(m_questEscorts, [](const QuestEscortRunState& e) { return e.run.Finished(); });
	}

	void ServerApp::SendStealthAlert(ConnectedClient& client, uint8_t level, StealthAlertState state, uint8_t seconds)
	{
		if (client.stealthSentLevel == level && client.stealthSentState == static_cast<uint8_t>(state)
			&& client.stealthSentSeconds == seconds)
			return;
		client.stealthSentLevel = level;
		client.stealthSentState = static_cast<uint8_t>(state);
		client.stealthSentSeconds = seconds;
		StealthAlertMessage message{};
		message.level = level;
		message.state = state;
		message.secondsToAlarm = seconds;
		(void)SendDatagram(client.endpoint, EncodeStealthAlert(message));
	}

	void ServerApp::TickQuestGuards(uint64_t nowMs, uint32_t dtMs)
	{
		const std::vector<QuestGuardDef>& defs = m_questRoutes.Guards();
		// Jauge la plus haute de chaque client, toutes zones confondues (clé : clientId).
		std::unordered_map<uint32_t, StealthAlertMessage> shown;

		for (QuestGuardZoneState& zone : m_questGuardZones)
		{
			// 1. Qui s'infiltre dans cette zone, assez près pour que ses gardes existent ?
			std::vector<ConnectedClient*> infiltrators;
			for (ConnectedClient& client : m_clients)
			{
				if (client.instanceId != 0u || ClientCellMap(client) != zone.map
					|| !m_questRuntime.HasOpenInfiltration(client.questStates, zone.zone))
					continue;
				bool near = false;
				for (const QuestGuardRunState& guard : m_questGuards)
				{
					const QuestGuardDef& def = defs[guard.guardIndex];
					if (def.zone != zone.zone || def.map != zone.map)
						continue;
					near = near || DistanceSquaredXZ(client.positionMetersX, client.positionMetersZ,
						static_cast<float>(def.points.front().x), static_cast<float>(def.points.front().z))
						<= kGuardWakeRadiusM * kGuardWakeRadiusM;
				}
				if (near)
					infiltrators.push_back(&client);
			}

			// 2. Zone vide : après un délai, les gardes quittent le monde et l'alerte retombe.
			if (infiltrators.empty())
			{
				if (!zone.spawned)
					continue;
				if (zone.emptySinceMs == 0u)
					zone.emptySinceMs = nowMs;
				if (nowMs - zone.emptySinceMs < kGuardSleepMs)
					continue;
				for (QuestGuardRunState& guard : m_questGuards)
				{
					const QuestGuardDef& def = defs[guard.guardIndex];
					if (def.zone != zone.zone || def.map != zone.map)
						continue;
					if (guard.entity != 0)
						(void)RemoveMobByGm(guard.entity);
					const size_t keptIndex = guard.guardIndex;
					guard = QuestGuardRunState{};
					guard.guardIndex = keptIndex;
				}
				zone.spawned = false;
				zone.emptySinceMs = 0;
				zone.alert = ZoneAlert{};
				LOG_INFO(Net, "[ServerApp] Zone gardee '{}' : gardes retires (plus d'infiltration)", zone.zone);
				continue;
			}
			zone.emptySinceMs = 0;
			if (!zone.spawned)
			{
				zone.spawned = true;
				LOG_INFO(Net, "[ServerApp] Zone gardee '{}' : gardes en place", zone.zone);
			}

			// 3. Gardes : apparition, retour après la mort, ronde, vision.
			bool secondDetection = false;
			for (QuestGuardRunState& guard : m_questGuards)
			{
				const QuestGuardDef& def = defs[guard.guardIndex];
				if (def.zone != zone.zone || def.map != zone.map)
					continue;
				MobEntity* mob = guard.entity != 0 ? FindMobByEntityId(guard.entity) : nullptr;
				if (guard.entity != 0 && !IsAlive(mob))
				{
					// Abattu : il reviendra, zone calme, après un délai.
					guard.entity = 0;
					guard.deadSinceMs = nowMs;
					guard.gauges.clear();
					mob = nullptr;
				}
				if (guard.entity == 0)
				{
					const bool mayAppear = guard.deadSinceMs == 0u
						|| (zone.alert.State() == ZoneAlertState::Calm && nowMs - guard.deadSinceMs >= kGuardRespawnMs);
					if (!mayAppear)
						continue;
					const QuestRoutePoint& post = def.points.front();
					guard.entity = SpawnGmMob(def.archetypeId, ZoneIdAt(def.map, post.x, post.z), static_cast<float>(post.x),
						static_cast<float>(post.y), static_cast<float>(post.z));
					if (guard.entity == 0)
						continue; // archétype inconnu : déjà signalé au chargement
					guard.deadSinceMs = 0;
					guard.nextPoint = def.points.size() > 1u ? 1u : 0u;
					guard.forward = true;
					mob = FindMobByEntityId(guard.entity);
					if (mob != nullptr)
					{
						mob->questGuard = true;
						mob->moveSpeedMetersPerSecond = def.speedMetersPerSecond;
						mob->yawRadians = def.yawDegrees * std::numbers::pi_v<float> / 180.0f;
					}
				}
				if (mob == nullptr)
					continue;

				const bool fighting = !mob->threatTable.empty() || mob->aggroTargetEntityId != 0
					|| mob->aiState == MobAiState::Aggro || mob->aiState == MobAiState::Return;
				if (!fighting)
				{
					if (def.points.size() > 1u)
					{
						// Ronde en aller-retour.
						const QuestRoutePoint& to = def.points[guard.nextPoint];
						if (DistanceSquaredXZ(mob->positionMetersX, mob->positionMetersZ, static_cast<float>(to.x),
							static_cast<float>(to.z)) <= kPatrolArriveM * kPatrolArriveM)
						{
							if (guard.forward && guard.nextPoint + 1u >= def.points.size())
								guard.forward = false;
							else if (!guard.forward && guard.nextPoint == 0u)
								guard.forward = true;
							guard.nextPoint = guard.forward ? guard.nextPoint + 1u : guard.nextPoint - 1u;
						}
						const QuestRoutePoint& go = def.points[guard.nextPoint];
						mob->questMoving = true;
						mob->questMoveX = static_cast<float>(go.x);
						mob->questMoveZ = static_cast<float>(go.z);
						mob->questMoveY = static_cast<float>(go.y);
					}
					else
					{
						// Garde posté : il regagne son poste puis reprend son regard.
						const QuestRoutePoint& post = def.points.front();
						const bool away = DistanceSquaredXZ(mob->positionMetersX, mob->positionMetersZ, static_cast<float>(post.x),
							static_cast<float>(post.z)) > kPatrolArriveM * kPatrolArriveM;
						mob->questMoving = away;
						mob->questMoveX = static_cast<float>(post.x);
						mob->questMoveZ = static_cast<float>(post.z);
						mob->questMoveY = static_cast<float>(post.y);
						if (!away)
							mob->yawRadians = def.yawDegrees * std::numbers::pi_v<float> / 180.0f;
					}
				}

				// Vision : la jauge de chaque joueur en infiltration monte dans le cône.
				for (ConnectedClient* client : infiltrators)
				{
					StealthGauge& gauge = guard.gauges[client->clientId];
					const bool seen = IsAlive(*client) && !client->gm.invisible
						&& InVisionCone(mob->positionMetersX, mob->positionMetersZ, mob->yawRadians, def.visionDegrees,
							StealthRange(def.rangeMeters, IsCrouched(*client)), client->positionMetersX, client->positionMetersZ);
					if (gauge.Update(dtMs, seen))
					{
						// Repéré : le garde attaque (menace minimale, comme un PNJ hostile à vue).
						mob->threatTable.push_back(ThreatEntry{ client->entityId, 1u });
						SendChatSystemNotice(*client, "Un garde vous a repéré ! Faites-le taire avant qu'il ne donne l'alarme.");
						secondDetection = zone.alert.OnDetected(guard.entity, nowMs) || secondDetection;
						LOG_INFO(Net, "[ServerApp] Infiltration : joueur repere (zone={}, garde={}, client_id={})", zone.zone, def.id,
							client->clientId);
					}
					StealthAlertMessage& best = shown[client->clientId];
					const uint8_t level = static_cast<uint8_t>(std::lround(gauge.Level() * 100.0f));
					if (level > best.level)
						best.level = level;
				}
				// Joueurs qui ne s'infiltrent plus : leurs jauges n'ont plus d'objet.
				std::erase_if(guard.gauges, [&](const auto& entry) {
					return std::none_of(infiltrators.begin(), infiltrators.end(),
						[&](const ConnectedClient* c) { return c->clientId == entry.first; });
				});
			}

			// 4. Alerte de la zone.
			const ZoneAlertState before = zone.alert.State();
			const uint64_t raiser = zone.alert.Raiser();
			const bool raiserAlive = raiser != 0u && IsAlive(FindMobByEntityId(static_cast<EntityId>(raiser)));
			const bool timedOut = zone.alert.Update(nowMs, raiserAlive);
			const ZoneAlertState after = zone.alert.State();
			if (timedOut || secondDetection)
			{
				const uint64_t epochMs = NowUnixEpochMsUtc();
				for (ConnectedClient* client : infiltrators)
				{
					std::vector<QuestProgressDelta> deltas;
					if (!m_questRuntime.FailInfiltrations(client->questStates, zone.zone, epochMs, deltas))
						continue;
					SendChatSystemNotice(*client, "L'alarme est donnée : l'infiltration a échoué.");
					FinalizeQuestDeltas(*client, deltas, "quest_infiltration_failed");
					// Dernière image de la jauge : alerte générale, laissée quelques secondes à
					// l'écran (aucun autre état n'est envoyé d'ici là).
					SendStealthAlert(*client, 100, StealthAlertState::General, 0);
					client->stealthGeneralUntilMs = nowMs + kGeneralShownMs;
					shown.erase(client->clientId);
				}
				LOG_INFO(Net, "[ServerApp] Infiltration : alerte generale (zone={})", zone.zone);
			}
			else if (before == ZoneAlertState::Raised && after == ZoneAlertState::Calm)
			{
				for (ConnectedClient* client : infiltrators)
					SendChatSystemNotice(*client, "Le garde est tombé avant d'avoir donné l'alarme.");
			}
			// Retour au calme : toutes les jauges de la zone repartent de zéro.
			if (before != ZoneAlertState::Calm && after == ZoneAlertState::Calm)
			{
				for (QuestGuardRunState& guard : m_questGuards)
				{
					const QuestGuardDef& def = defs[guard.guardIndex];
					if (def.zone == zone.zone && def.map == zone.map)
						guard.gauges.clear();
				}
			}

			// État affiché à chaque joueur encore en infiltration dans la zone.
			for (ConnectedClient* client : infiltrators)
			{
				auto it = shown.find(client->clientId);
				if (it == shown.end())
					continue; // quête échouée à l'instant : déjà informé
				StealthAlertMessage& msg = it->second;
				if (after == ZoneAlertState::Raised)
				{
					msg.state = StealthAlertState::Spotted;
					msg.level = 100;
					msg.secondsToAlarm = static_cast<uint8_t>(std::min<uint32_t>(zone.alert.SecondsToAlarm(nowMs), 255u));
				}
				else if (msg.state != StealthAlertState::Spotted)
				{
					msg.state = msg.level > 0u ? StealthAlertState::Watched : StealthAlertState::Hidden;
				}
			}
		}

		// 5. Envoi : la jauge de chaque joueur en infiltration ; zéro à ceux qui ne le sont plus.
		for (ConnectedClient& client : m_clients)
		{
			if (nowMs < client.stealthGeneralUntilMs)
				continue; // « alarme donnée » reste affichée
			const auto it = shown.find(client.clientId);
			if (it != shown.end())
				SendStealthAlert(client, it->second.level, it->second.state, it->second.secondsToAlarm);
			else
				SendStealthAlert(client, 0, StealthAlertState::Hidden, 0);
		}
	}
}
