// v1.0.146 — cartes instanciées (quêtes et raids) : application par le shard des règles de
// src/shardd/world/InstanceDirectory.h (décisions du propriétaire du 02/12/2026).
//
//   - une porte `to_instance` (world/<monde>/passages.json) envoie le joueur dans
//     l'exemplaire de SON groupe (joueur seul : le sien) ; le point d'arrivée de la porte
//     devient son point de retour ;
//   - l'exemplaire est une zone serveur à part (InstanceDirectory::ZoneIdOf) : grille
//     d'intérêt propre, donc deux groupes ne se voient jamais ; le client, lui, charge la
//     carte du modèle (ZoneChange = cellule du modèle sur la carte des Intérieurs) ;
//   - les mobs de l'exemplaire sont recopiés des spawners du modèle, sans réapparition ;
//     leur mort est signalée à l'annuaire (« kill:<archétype> » : succès de la salle des
//     Échos quand le Gardien 170 tombe) ;
//   - issue fixée : annonce, renvoi devant la porte 15 s plus tard ; exemplaire vide :
//     détruit au bout de 10 min ; déconnexion : retour dans l'exemplaire à la reconnexion
//     s'il vit encore, sinon devant la porte (la sauvegarde porte toujours la porte).

#include "src/shardd/app/ServerAppInternal.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <string>

namespace engine::server
{
	using namespace engine::server::sa_detail;

	namespace
	{
		/// Portée (m) entre un spawner de la carte des modèles et l'arrivée de son modèle.
		constexpr double kInstanceSpawnerReachM = 600.0;
		/// Délai (ms) avant de retirer le corps d'un mob d'exemplaire.
		constexpr uint64_t kInstanceCorpseMs = 30'000u;
		/// Délai (ms) d'un transfert entre shards sans suite (nouvel essai, porte réarmée).
		constexpr uint64_t kInstanceTransferTimeoutMs = 20'000u;

		std::string OutcomeLabel(InstanceOutcome outcome)
		{
			return outcome == InstanceOutcome::Succeeded ? "reussite" : (outcome == InstanceOutcome::Failed ? "echec" : "en cours");
		}
	}

	bool ServerApp::InitInstances()
	{
		// v1.0.146 (I6 b) — `server.role` = "instances" : shard dédié aux exemplaires.
		m_instancesRole = m_config.GetString("server.role", "world") == "instances";
		if (m_instancesRole)
			LOG_INFO(Net, "[ServerApp] Role : shard d'instances (exemplaires recus par transfert)");
		std::string error;
		std::string warning;
		if (!m_instances.LoadTemplates(m_config, error, warning))
		{
			LOG_ERROR(Net, "[ServerApp] Cartes instanciees : {}", error);
			return false;
		}
		size_t usable = 0;
		for (size_t i = 0; i < m_instances.TemplateCount(); ++i)
		{
			const InstanceTemplate& t = m_instances.TemplateAt(i);
			const std::optional<engine::world::cells::CellMap> map = engine::world::cells::CellMapFromWorldId(t.world);
			if (!t.hasEntry || !map
				|| !IsInsideGeneratedWorld(static_cast<float>(t.entryX), static_cast<float>(t.entryZ), *map))
			{
				LOG_WARN(Net, "[ServerApp] Modele d'instance '{}' (carte '{}') : arrivee absente ou hors des cellules generees (inactif)",
					t.id, t.world);
				continue;
			}
			++usable;
		}
		LOG_INFO(Net, "[ServerApp] Cartes instanciees : {} modele(s), {} utilisable(s){}{}", m_instances.TemplateCount(), usable,
			warning.empty() ? "" : " — ", warning);
		return true;
	}

	bool ServerApp::TakeInstanceTemplateSpawner(const SpawnerDefinition& definition)
	{
		namespace cells = engine::world::cells;
		const std::optional<cells::CellMap> map = cells::CellMapOfZoneId(definition.zoneId);
		if (!map || *map != cells::CellMap::Interieurs)
			return false;
		// Modèle de la même carte dont l'arrivée est la plus proche.
		const InstanceTemplate* best = nullptr;
		double bestDist = kInstanceSpawnerReachM;
		for (size_t i = 0; i < m_instances.TemplateCount(); ++i)
		{
			const InstanceTemplate& t = m_instances.TemplateAt(i);
			if (!t.hasEntry || cells::CellMapFromWorldId(t.world) != map)
				continue;
			const double d = std::hypot(definition.positionMetersX - t.entryX, definition.positionMetersZ - t.entryZ);
			if (d <= bestDist)
			{
				bestDist = d;
				best = &t;
			}
		}
		if (best == nullptr)
		{
			LOG_WARN(Net, "[ServerApp] Spawner '{}' de la carte des Interieurs sans modele d'instance proche (ignore)",
				definition.spawnerId);
			return true; // jamais posé dans la carte des modèles
		}
		m_instanceSpawners.push_back({ best->id, definition });
		return true;
	}

	void ServerApp::EnterInstanceThroughPassage(ConnectedClient& client, const DoorPassage& passage)
	{
		const InstanceTemplate* tpl = m_instances.FindTemplate(passage.toInstance);
		if (tpl == nullptr || !tpl->hasEntry || client.persistenceCharacterKey == 0)
		{
			LOG_WARN(Net, "[ServerApp] Passage '{}' : modele d'instance '{}' inconnu ou inactif (client_id={})",
				passage.id, passage.toInstance, client.clientId);
			SendChatSystemNotice(client, "Le passage est scellé pour l'instant.");
			return;
		}
		// Clé d'exemplaire : le groupe (un membre qui rejoint plus tard rejoint l'exemplaire),
		// sinon le personnage seul (décision I1 a). Les groupes sont propres à chaque shard :
		// leur clé porte le shard (le shard d'instances reçoit des groupes de plusieurs mondes).
		uint32_t groupSize = 1u;
		const uint64_t groupKey = InstanceGroupOf(client, groupSize);
		// Lot 5 (10/12/2026) — difficulté choisie par le joueur (/difficulte). Elle ne sert
		// qu'à l'ouverture : si son groupe a déjà un exemplaire, il le rejoint tel quel.
		uint8_t difficulty = InstanceDirectory::DifficultyIndex(*tpl, client.instanceDifficulty);
		if (!client.instanceDifficulty.empty() && client.instanceDifficulty != "normal" && difficulty == 0u)
			SendChatSystemNotice(client, "Ce lieu n'a pas cette difficulté : il s'ouvrira en difficulté normale.");
		// Niveau requis par la difficulté : il ne vaut que pour OUVRIR un exemplaire. Trop bas,
		// le joueur n'est pas refusé (l'accès ne dépend ni du nombre de joueurs ni du niveau des
		// compagnons) : sa demande retombe en normale, et il rejoint tel quel l'exemplaire que
		// son groupe aurait déjà ouvert.
		if (const InstanceDifficulty& wanted = InstanceDirectory::DifficultyAt(*tpl, difficulty);
			difficulty != 0u && wanted.minLevel != 0u && client.level < wanted.minLevel)
		{
			SendChatSystemNotice(client, "La difficulté " + wanted.label + " demande le niveau " + std::to_string(wanted.minLevel)
				+ " pour ouvrir ce lieu : si votre groupe ne l'a pas déjà ouvert, il s'ouvrira en difficulté normale.");
			difficulty = 0u;
		}
		const uint64_t shardPrefix = static_cast<uint64_t>(m_masterShardId.load(std::memory_order_relaxed)) << 32;
		const uint64_t nowMs = NowMonotonicMs();

		// v1.0.146 (I6 b) — shard du monde relié au master : l'exemplaire est demandé au
		// shard d'instances. Le joueur reste devant la porte jusqu'à son transfert ; sans
		// shard d'instances, le master renvoie la demande et l'exemplaire est joué ici.
		if (shardPrefix != 0u && !m_instancesRole && client.accountId != 0u)
		{
			if (client.instanceTransferSentMs != 0u && nowMs - client.instanceTransferSentMs < kInstanceTransferTimeoutMs)
				return; // demande déjà en cours
			engine::network::InstanceTransferPayload req;
			req.direction = engine::network::InstanceTransferDirection::ToInstance;
			req.accountId = client.accountId;
			req.characterId = client.persistenceCharacterKey;
			req.templateId = InstanceDirectory::JoinDifficulty(tpl->id, InstanceDirectory::DifficultyAt(*tpl, difficulty).id);
			req.groupKey = groupKey;
			req.returnMap = static_cast<uint8_t>(passage.map);
			req.returnX = static_cast<float>(passage.toX);
			req.returnY = static_cast<float>(passage.toY);
			req.returnZ = static_cast<float>(passage.toZ);
			{
				std::lock_guard lock(m_masterInboxMutex);
				m_instanceTransferOutbox.push_back(req);
			}
			client.instanceTransferSentMs = nowMs;
			// Groupe : son départ le retirera du groupe local ; on garde la clé et le compte.
			if (groupSize > 1u)
			{
				TransferredParty& tp = m_transferredParties[groupKey];
				if (const Party* party = m_partySystem.FindPartyByMember(client.clientId); party != nullptr)
					for (const PartyMember& m : party->members)
						if (const ConnectedClient* mc = FindConnectedClient(m.clientId); mc != nullptr && mc->persistenceCharacterKey != 0)
							tp.members.insert(mc->persistenceCharacterKey);
				tp.members.insert(client.persistenceCharacterKey);
				tp.transferred.insert(client.persistenceCharacterKey);
				tp.touchedMs = nowMs;
			}
			SaveConnectedClient(client, "instance_transfer"); // le joueur est devant la porte
			LOG_INFO(Net, "[ServerApp] Exemplaire demande au shard d'instances (client_id={}, modele={})", client.clientId, tpl->id);
			SendChatSystemNotice(client, "Le passage s'ouvre…");
			return;
		}
		(void)EnterInstanceLocal(client, *tpl, groupKey, passage.map, static_cast<float>(passage.toX),
			static_cast<float>(passage.toY), static_cast<float>(passage.toZ), 0u, difficulty);
	}

	const InstanceTemplate* ServerApp::ResolveInstanceWireId(std::string_view wireId, uint8_t& outDifficulty) const
	{
		std::string_view difficultyId;
		const std::string_view templateId = InstanceDirectory::SplitDifficulty(wireId, difficultyId);
		const InstanceTemplate* tpl = m_instances.FindTemplate(templateId);
		outDifficulty = tpl != nullptr ? InstanceDirectory::DifficultyIndex(*tpl, difficultyId) : uint8_t{ 0 };
		return tpl;
	}

	void ServerApp::ApplyInstanceDifficultyToMob(MobEntity& mob) const
	{
		const uint32_t instanceId = InstanceDirectory::InstanceIdOfZone(mob.zoneId);
		const InstanceDifficulty* d = instanceId != 0u ? m_instances.DifficultyOfInstance(instanceId) : nullptr;
		if (d == nullptr || d->id == "normal" || mob.ambient || !mob.attackable)
			return;
		auto scale = [](uint32_t value, float mult) {
			const double scaled = std::llround(static_cast<double>(value) * static_cast<double>(mult));
			return static_cast<uint32_t>(std::clamp(scaled, value != 0u ? 1.0 : 0.0, 4'000'000'000.0));
		};
		mob.stats.maxHealth = scale(mob.stats.maxHealth, d->healthMult);
		mob.stats.currentHealth = mob.stats.maxHealth;
		mob.combat.damagePerHit = scale(mob.combat.damagePerHit, d->damageMult);
		// xpReward 0 = barème par défaut (kBaseXpPerMobKill) : laissé tel quel.
		mob.xpReward = scale(mob.xpReward, d->xpMult);
	}

	void ServerApp::HandleDifficultyChoice(ConnectedClient& client, std::string_view argument)
	{
		// Mot libre, sans casse ni accents (« Héroïque », « heroique », « heroic »).
		std::string word;
		for (size_t i = 0; i < argument.size() && word.size() < 24u; ++i)
		{
			const unsigned char c = static_cast<unsigned char>(argument[i]);
			if (c == 0xC3u && i + 1 < argument.size())
			{
				const unsigned char n = static_cast<unsigned char>(argument[++i]);
				if (n == 0xA9u || n == 0xA8u || n == 0xAAu || n == 0x89u) word += 'e'; // é è ê É
				else if (n == 0xAFu || n == 0xAEu) word += 'i';                            // ï î
				continue;
			}
			if (c == ' ' || c == '\t')
				continue;
			word += static_cast<char>(std::tolower(c));
		}
		auto labelOf = [](std::string_view id) {
			return id == "heroic" ? "héroïque" : (id == "mythic" ? "mythique" : "normale");
		};
		const std::string current = client.instanceDifficulty.empty() ? std::string("normal") : client.instanceDifficulty;
		if (word.empty())
		{
			SendChatSystemNotice(client, std::string("Difficulté des donjons : ") + labelOf(current)
				+ ". Pour la changer : /difficulte normale, /difficulte héroïque ou /difficulte mythique.");
			return;
		}
		std::string id;
		if (word == "normal" || word == "normale" || word == "n") id = "normal";
		else if (word == "heroique" || word == "heroic" || word == "h") id = "heroic";
		else if (word == "mythique" || word == "mythic" || word == "m") id = "mythic";
		else
		{
			SendChatSystemNotice(client, "Difficulté inconnue. Choix : normale, héroïque, mythique.");
			return;
		}
		client.instanceDifficulty = id;
		LOG_INFO(Net, "[ServerApp] Difficulte des donjons choisie (client_id={}, difficulte={})", client.clientId, id);
		std::string notice = std::string("Difficulté des donjons : ") + labelOf(id)
			+ ". Elle vaut pour les lieux que vous ouvrirez ; un lieu déjà ouvert par votre groupe garde la sienne.";
		if (client.instanceId != 0)
			notice += " Sortez et laissez ce lieu se refermer pour la changer ici.";
		SendChatSystemNotice(client, notice);
	}

	uint64_t ServerApp::InstanceGroupOf(const ConnectedClient& client, uint32_t& outGroupSize)
	{
		const uint64_t nowMs = NowMonotonicMs();
		constexpr uint64_t kTransferredPartyTtlMs = 15u * 60u * 1000u;
		for (auto it = m_transferredParties.begin(); it != m_transferredParties.end();)
			it = nowMs - it->second.touchedMs > kTransferredPartyTtlMs ? m_transferredParties.erase(it) : std::next(it);

		// Lot 3.4 — groupe tenu par le master : identifiant global, taille complète (membres
		// partis vers le shard d'instances ou hors ligne compris).
		if (MasterGroupsActive())
		{
			const auto gi = m_masterGroupOfCharacter.find(client.persistenceCharacterKey);
			const auto st = gi != m_masterGroupOfCharacter.end() ? m_masterGroups.find(gi->second) : m_masterGroups.end();
			if (st != m_masterGroups.end())
			{
				outGroupSize = static_cast<uint32_t>(std::max<size_t>(1u, st->second.members.size()));
				return InstanceDirectory::KeyForParty(st->first);
			}
			outGroupSize = 1u;
			return InstanceDirectory::KeyForSolo(client.persistenceCharacterKey);
		}

		const Party* party = m_partySystem.FindPartyByMember(client.clientId);
		const uint64_t shardPrefix = static_cast<uint64_t>(m_masterShardId.load(std::memory_order_relaxed)) << 32;
		uint64_t key = party != nullptr ? InstanceDirectory::KeyForParty(shardPrefix | party->partyId) : 0u;
		const TransferredParty* tp = nullptr;
		if (key != 0u)
		{
			const auto it = m_transferredParties.find(key);
			tp = it != m_transferredParties.end() ? &it->second : nullptr;
		}
		else
		{
			// Groupe local dissous par les départs : la clé d'avant suit le dernier membre.
			for (const auto& [k, t] : m_transferredParties)
				if (t.members.count(client.persistenceCharacterKey) != 0u)
				{
					key = k;
					tp = &t;
					break;
				}
		}
		uint32_t size = party != nullptr ? static_cast<uint32_t>(party->members.size()) : 1u;
		if (tp != nullptr)
		{
			// Membres partis qui ne sont plus connectés ici (ceux encore là sont déjà comptés).
			for (const uint64_t ch : tp->transferred)
			{
				if (ch == client.persistenceCharacterKey)
					continue; // déjà compté (lui-même)
				const auto c = std::find_if(m_clients.begin(), m_clients.end(),
					[ch](const ConnectedClient& x) { return x.persistenceCharacterKey == ch; });
				const bool inParty = c != m_clients.end() && party != nullptr
					&& std::any_of(party->members.begin(), party->members.end(),
						[&](const PartyMember& m) { return m.clientId == c->clientId; });
				if (!inParty)
					++size;
			}
		}
		outGroupSize = size;
		return key != 0u ? key : InstanceDirectory::KeyForSolo(client.persistenceCharacterKey);
	}

	bool ServerApp::EnterInstanceLocal(ConnectedClient& client, const InstanceTemplate& tpl, uint64_t groupKey,
		engine::world::cells::CellMap returnMap, float rx, float ry, float rz, uint32_t sourceShardId, uint8_t difficulty)
	{
		const std::optional<engine::world::cells::CellMap> tplMap = engine::world::cells::CellMapFromWorldId(tpl.world);
		if (!tpl.hasEntry || !tplMap
			|| !IsInsideGeneratedWorld(static_cast<float>(tpl.entryX), static_cast<float>(tpl.entryZ), *tplMap))
		{
			LOG_WARN(Net, "[ServerApp] Modele '{}' : carte '{}' non generee (entree refusee)", tpl.id, tpl.world);
			SendChatSystemNotice(client, "Le passage est scellé pour l'instant.");
			return false;
		}
		const uint64_t nowMs = NowMonotonicMs();
		const InstanceEnterResult r = m_instances.Enter(tpl.id, groupKey, client.persistenceCharacterKey, nowMs, difficulty);
		if (r.outcome != InstanceEnterOutcome::Admitted)
		{
			const char* notice = r.outcome == InstanceEnterOutcome::Full
				? (tpl.shared ? "Ce lieu est déjà au complet." : "Votre groupe est déjà au complet de l'autre côté.")
				: (r.outcome == InstanceEnterOutcome::Closing ? "L'épreuve de votre groupe s'achève : attendez son retour."
				: "Le passage est scellé pour l'instant.");
			LOG_INFO(Net, "[ServerApp] Entree d'instance refusee (client_id={}, modele={}, issue={})", client.clientId, tpl.id,
				static_cast<int>(r.outcome));
			SendChatSystemNotice(client, notice);
			return false;
		}
		if (r.created)
			SpawnInstanceMobs(r.instanceId, tpl.id);
		if (!PlaceClientInInstance(client, r.instanceId, tpl, static_cast<float>(tpl.entryX), static_cast<float>(tpl.entryY),
				static_cast<float>(tpl.entryZ), "instance_enter"))
		{
			m_instances.Leave(r.instanceId, client.persistenceCharacterKey, nowMs);
			SendChatSystemNotice(client, "Le passage est scellé pour l'instant.");
			return false;
		}
		// Point de retour : l'arrivée de la porte, sur la carte de la porte (shard d'origine
		// quand \p sourceShardId != 0).
		client.instanceReturnMap = returnMap;
		client.instanceReturnX = rx;
		client.instanceReturnY = ry;
		client.instanceReturnZ = rz;
		client.instanceSourceShardId = sourceShardId;
		client.instanceReturnPending = false;
		client.instanceTransferSentMs = 0;
		SaveConnectedClient(client, "instance_enter"); // sauvegarde = devant la porte
		// Lot 5 — la difficulté réelle de l'exemplaire (celle de son ouverture) est annoncée.
		const InstanceDifficulty* live = m_instances.DifficultyOfInstance(r.instanceId);
		const bool hard = live != nullptr && live->id != "normal";
		if (r.created)
			SendChatSystemNotice(client, "Vous entrez dans " + tpl.name + (hard ? " (difficulté " + live->label + ")." : "."));
		else if (hard)
			SendChatSystemNotice(client, "Votre groupe joue ce lieu en difficulté " + live->label + ".");
		return true;
	}

	bool ServerApp::PlaceClientInInstance(ConnectedClient& client, uint32_t instanceId, const InstanceTemplate& tpl,
		float x, float y, float z, const char* reason)
	{
		namespace cells = engine::world::cells;
		const std::optional<cells::CellMap> map = cells::CellMapFromWorldId(tpl.world);
		if (!map || !std::isfinite(x) || !std::isfinite(z) || !IsInsideGeneratedWorld(x, z, *map))
			return false;
		const uint32_t zoneId = InstanceDirectory::ZoneIdOf(instanceId);
		if (client.hasCell)
		{
			if (CellGrid* oldGrid = GetOrCreateZoneGrid(client.zoneId); oldGrid != nullptr)
				(void)oldGrid->RemoveEntity(client.entityId);
		}
		const uint32_t previousZoneId = client.zoneId;
		client.zoneId = zoneId;
		client.instanceId = instanceId;
		client.instanceMap = *map;
		client.instanceTemplateZoneId = cells::CellZoneId(cells::CellFromPosition(x, z), *map);
		m_shardPresence.UpdateZone(client.accountId != 0 ? client.accountId
			: static_cast<uint64_t>(client.persistenceCharacterKey), client.zoneId);
		client.positionMetersX = x;
		client.positionMetersY = std::isfinite(y) ? y : client.positionMetersY;
		client.positionMetersZ = z;
		client.velocityMetersPerSecondX = 0.0f;
		client.velocityMetersPerSecondY = 0.0f;
		client.velocityMetersPerSecondZ = 0.0f;
		client.hasCell = false;
		client.currentCell = {};
		client.interestCells.clear();
		client.interestEntityIds.clear();
		client.replicatedEntityIds.clear();
		// Réapparition de repli (aucun cimetière dans un exemplaire) : l'arrivée du modèle.
		client.spawnPositionMetersX = static_cast<float>(tpl.entryX);
		client.spawnPositionMetersY = static_cast<float>(tpl.entryY);
		client.spawnPositionMetersZ = static_cast<float>(tpl.entryZ);
		PortalNetwork::Disarm(client.portalTravel);
		DoorPassages::Disarm(client.doorPassageTravel);
		LOG_INFO(Net, "[ServerApp] Exemplaire rejoint (client_id={}, raison={}, modele={}, exemplaire={}, zone {} -> {}, pos=({:.1f}, {:.1f}, {:.1f}))",
			client.clientId, reason, tpl.id, instanceId, previousZoneId, zoneId, x, client.positionMetersY, z);
		SendMapZoneChange(client); // zone du modèle côté client (SendZoneChange)
		m_antiCheat.Reset(client.persistenceCharacterKey);
		SendForcePosition(client, kForcePositionReasonTeleport);
		client.movement.trustNextHeight = true;
		UpdateClientInterest(client);
		ApplyQuestEvent(client, QuestStepType::Enter, "instance:" + tpl.id, 1, "instance_enter");
		SendInstanceProgress(client); // décompte des objectifs (boîte à outils)
		return true;
	}

	void ServerApp::SendInstanceProgress(ConnectedClient& client)
	{
		const InstanceInfo* inst = client.instanceId != 0 ? m_instances.Find(client.instanceId) : nullptr;
		const InstanceTemplate* tpl = inst != nullptr ? m_instances.FindTemplate(inst->templateId) : nullptr;
		if (tpl == nullptr || tpl->objectives.empty())
			return;
		InstanceProgressMessage message{};
		message.active = true;
		message.outcome = static_cast<uint8_t>(inst->outcome);
		message.title = tpl->name;
		// Lot 5 — la difficulté suit le nom du lieu dans le suivi (aucun champ nouveau).
		if (const InstanceDifficulty& d = InstanceDirectory::DifficultyAt(*tpl, inst->difficulty); d.id != "normal")
			message.title += " (" + d.label + ")";
		for (size_t k = 0; k < tpl->objectives.size() && k < kMaxInstanceObjectivesWire; ++k)
		{
			InstanceObjectiveWire o{};
			o.label = tpl->objectives[k].label;
			o.required = static_cast<uint16_t>(std::min<uint32_t>(tpl->objectives[k].count, 0xFFFFu));
			const uint32_t current = k < inst->objectiveProgress.size() ? inst->objectiveProgress[k] : 0u;
			o.current = static_cast<uint16_t>(std::min<uint32_t>(current, o.required));
			message.objectives.push_back(std::move(o));
		}
		(void)SendDatagram(client.endpoint, EncodeInstanceProgress(message));
	}

	void ServerApp::ReturnFromInstance(ConnectedClient& client, const char* reason)
	{
		if (client.instanceId == 0)
			return;
		// v1.0.146 (I6 b) — joueur venu d'un autre shard : le master le renvoie au shard
		// d'origine. Il quitte l'exemplaire tout de suite mais reste sur place (géométrie du
		// modèle, sauvegarde devant la porte) jusqu'à son transfert.
		if (client.instanceSourceShardId != 0u && m_masterShardId.load(std::memory_order_relaxed) != 0u)
		{
			DetachFromInstance(client);
			client.instanceReturnPending = true;
			QueueInstanceReturn(client);
			LOG_INFO(Net, "[ServerApp] Retour vers le shard {} demande (client_id={}, raison={})", client.instanceSourceShardId,
				client.clientId, reason);
			SendChatSystemNotice(client, "Le passage vous ramène devant la porte…");
			return;
		}
		const engine::world::cells::CellMap map = client.instanceReturnMap;
		const float x = client.instanceReturnX, y = client.instanceReturnY, z = client.instanceReturnZ;
		if (!TransferToMap(client, map, x, y, z, reason))
		{
			// Porte hors des cellules générées (données incohérentes) : départ de la faction.
			LOG_WARN(Net, "[ServerApp] Retour d'exemplaire impossible (client_id={}, raison={}) : depart par defaut",
				client.clientId, reason);
			if (const engine::world::StartLocation* start = m_worldStarts.Resolve(client.raceId); start != nullptr)
				(void)TransferToMap(client, start->map, static_cast<float>(start->x), static_cast<float>(start->y),
					static_cast<float>(start->z), reason);
		}
	}

	void ServerApp::DetachFromInstance(ConnectedClient& client)
	{
		if (client.instanceId == 0)
			return;
		m_instances.Leave(client.instanceId, client.persistenceCharacterKey, NowMonotonicMs());
		// Le joueur quitte l'exemplaire : le client masque le suivi des objectifs.
		(void)SendDatagram(client.endpoint, EncodeInstanceProgress(InstanceProgressMessage{}));
		client.instanceId = 0;
		client.instanceTemplateZoneId = 0;
	}

	void ServerApp::QueueInstanceReturn(ConnectedClient& client)
	{
		engine::network::InstanceTransferPayload req;
		req.direction = engine::network::InstanceTransferDirection::Return;
		req.accountId = client.accountId;
		req.characterId = client.persistenceCharacterKey;
		req.targetShardId = client.instanceSourceShardId;
		req.returnMap = static_cast<uint8_t>(client.instanceReturnMap);
		req.returnX = client.instanceReturnX;
		req.returnY = client.instanceReturnY;
		req.returnZ = client.instanceReturnZ;
		{
			std::lock_guard lock(m_masterInboxMutex);
			m_instanceTransferOutbox.push_back(req);
		}
		client.instanceTransferSentMs = NowMonotonicMs();
	}

	void ServerApp::EnqueueInstanceArrival(const engine::network::InstanceTransferPayload& arrival)
	{
		std::lock_guard lock(m_masterInboxMutex);
		if (m_pendingInstanceArrivals.size() < 1024u)
			m_pendingInstanceArrivals.push_back(arrival);
	}

	std::vector<engine::network::InstanceTransferPayload> ServerApp::TakeInstanceTransfers()
	{
		std::lock_guard lock(m_masterInboxMutex);
		std::vector<engine::network::InstanceTransferPayload> out;
		out.swap(m_instanceTransferOutbox);
		return out;
	}

	void ServerApp::ProcessInstanceArrivals()
	{
		std::vector<engine::network::InstanceTransferPayload> arrivals;
		{
			std::lock_guard lock(m_masterInboxMutex);
			arrivals.swap(m_pendingInstanceArrivals);
		}
		const uint64_t nowMs = NowMonotonicMs();
		for (const engine::network::InstanceTransferPayload& a : arrivals)
		{
			ConnectedClient* client = nullptr;
			for (ConnectedClient& c : m_clients)
				if (c.persistenceCharacterKey == a.characterId)
					client = &c;
			const bool bounced = a.targetShardId == a.sourceShardId;
			if (bounced)
			{
				// Le master n'a pas pu transférer : on garde le joueur ici.
				if (client == nullptr)
					continue;
				if (a.direction == engine::network::InstanceTransferDirection::ToInstance)
				{
					if (client->instanceTransferSentMs == 0u)
						continue;
					client->instanceTransferSentMs = 0;
					uint8_t difficulty = 0;
					if (const InstanceTemplate* tpl = ResolveInstanceWireId(a.templateId, difficulty); tpl != nullptr)
						(void)EnterInstanceLocal(*client, *tpl, a.groupKey,
							static_cast<engine::world::cells::CellMap>(a.returnMap), a.returnX, a.returnY, a.returnZ, 0u, difficulty);
				}
				else if (client->instanceReturnPending)
				{
					// Shard d'origine indisponible : nouvel essai plus tard (TickInstances).
					SendChatSystemNotice(*client, "Le passage est instable : retour devant la porte dans un instant…");
				}
				continue;
			}
			if (a.direction == engine::network::InstanceTransferDirection::Return)
				continue; // retour : le shard d'origine relit la position sauvegardée (porte)
			m_instanceArrivals[a.characterId] = PendingInstanceArrival{ a, nowMs + kInstanceTransferTimeoutMs * 3u };
			LOG_INFO(Net, "[ServerApp] Arrivee d'exemplaire attendue (character_key={}, modele={}, shard d'origine={})",
				a.characterId, a.templateId, a.sourceShardId);
			if (client != nullptr && client->instanceId == 0)
				(void)MaybeApplyInstanceArrival(*client);
		}
		for (auto it = m_instanceArrivals.begin(); it != m_instanceArrivals.end();)
			it = nowMs > it->second.expiresAtMs ? m_instanceArrivals.erase(it) : std::next(it);
	}

	bool ServerApp::MaybeApplyInstanceArrival(ConnectedClient& client)
	{
		const auto it = m_instanceArrivals.find(client.persistenceCharacterKey);
		if (it == m_instanceArrivals.end())
			return false;
		const engine::network::InstanceTransferPayload a = it->second.payload;
		m_instanceArrivals.erase(it);
		uint8_t difficulty = 0;
		const InstanceTemplate* tpl = ResolveInstanceWireId(a.templateId, difficulty);
		const auto returnMap = static_cast<engine::world::cells::CellMap>(a.returnMap);
		// Retour à la reconnexion (I3 a) sans exemplaire vivant : jamais de nouvel
		// exemplaire, le joueur repart devant la porte.
		const bool rejoinOnly = a.direction == engine::network::InstanceTransferDirection::Rejoin;
		if (rejoinOnly || tpl == nullptr || !EnterInstanceLocal(client, *tpl, a.groupKey, returnMap, a.returnX, a.returnY, a.returnZ, a.sourceShardId, difficulty))
		{
			// Modèle absent, exemplaire refusé ou mort : retour au shard d'origine. Le joueur
			// attend devant la porte (position chargée), sur la carte de la porte.
			client.instanceMap = returnMap;
			client.instanceSourceShardId = a.sourceShardId;
			client.instanceReturnMap = returnMap;
			client.instanceReturnX = a.returnX;
			client.instanceReturnY = a.returnY;
			client.instanceReturnZ = a.returnZ;
			client.instanceReturnPending = true;
			QueueInstanceReturn(client);
		}
		return true;
	}

	void ServerApp::OnInstanceClientDisconnect(ConnectedClient& client)
	{
		if (client.instanceId == 0)
			return;
		if (const InstanceInfo* inst = m_instances.Find(client.instanceId);
			inst != nullptr && inst->outcome == InstanceOutcome::Running && client.persistenceCharacterKey != 0)
		{
			InstanceRejoin& rj = m_instanceRejoin[client.persistenceCharacterKey];
			rj.instanceId = inst->instanceId;
			rj.groupKey = inst->groupKey;
			rj.templateId = inst->templateId;
			rj.x = client.positionMetersX;
			rj.y = client.positionMetersY;
			rj.z = client.positionMetersZ;
			rj.returnMap = client.instanceReturnMap;
			rj.returnX = client.instanceReturnX;
			rj.returnY = client.instanceReturnY;
			rj.returnZ = client.instanceReturnZ;
			rj.sourceShardId = client.instanceSourceShardId;
		}
		DetachFromInstance(client);
	}

	void ServerApp::MaybeRejoinInstanceAtLogin(ConnectedClient& client)
	{
		// v1.0.146 (I6 b) — arrivée par transfert : un retour possible dans l'exemplaire
		// quitté par déconnexion prime (même exemplaire), sinon entrée normale.
		if (m_instanceArrivals.count(client.persistenceCharacterKey) != 0u)
		{
			const auto rj = m_instanceRejoin.find(client.persistenceCharacterKey);
			if (rj == m_instanceRejoin.end() || m_instances.Find(rj->second.instanceId) == nullptr)
			{
				(void)MaybeApplyInstanceArrival(client);
				return;
			}
			const uint32_t source = m_instanceArrivals[client.persistenceCharacterKey].payload.sourceShardId;
			m_instanceArrivals.erase(client.persistenceCharacterKey);
			client.instanceSourceShardId = source;
		}
		const auto it = m_instanceRejoin.find(client.persistenceCharacterKey);
		if (it == m_instanceRejoin.end())
			return;
		const InstanceRejoin rj = it->second;
		m_instanceRejoin.erase(it);
		const InstanceInfo* inst = m_instances.Find(rj.instanceId);
		const InstanceTemplate* tpl = m_instances.FindTemplate(rj.templateId);
		// Exemplaire mort (10 min sans joueur) ou terminé : le joueur reste devant la porte.
		if (inst == nullptr || tpl == nullptr || inst->outcome != InstanceOutcome::Running || inst->groupKey != rj.groupKey)
			return;
		const InstanceEnterResult r = m_instances.Enter(rj.templateId, rj.groupKey, client.persistenceCharacterKey, NowMonotonicMs());
		if (r.outcome != InstanceEnterOutcome::Admitted || r.instanceId != rj.instanceId)
		{
			if (r.outcome == InstanceEnterOutcome::Admitted)
				m_instances.Leave(r.instanceId, client.persistenceCharacterKey, NowMonotonicMs());
			return;
		}
		if (!PlaceClientInInstance(client, r.instanceId, *tpl, rj.x, rj.y, rj.z, "instance_rejoin"))
		{
			m_instances.Leave(r.instanceId, client.persistenceCharacterKey, NowMonotonicMs());
			return;
		}
		client.instanceReturnMap = rj.returnMap;
		client.instanceReturnX = rj.returnX;
		client.instanceReturnY = rj.returnY;
		client.instanceReturnZ = rj.returnZ;
		client.instanceSourceShardId = rj.sourceShardId;
	}

	void ServerApp::SpawnInstanceMobs(uint32_t instanceId, const std::string& templateId)
	{
		const uint32_t zoneId = InstanceDirectory::ZoneIdOf(instanceId);
		std::vector<InstanceMob>& mobs = m_instanceMobs[instanceId];
		for (const InstanceTemplateSpawner& s : m_instanceSpawners)
		{
			if (s.templateId != templateId)
				continue;
			const SpawnerDefinition& d = s.definition;
			for (uint32_t k = 0; k < d.count; ++k)
			{
				const EntityId id = SpawnGmMob(d.archetypeId, zoneId, d.positionMetersX, d.positionMetersY, d.positionMetersZ);
				if (id == 0)
					continue;
				// Mob d'exemplaire : pas un mob de MJ (récompenses normales, laisse du spawner).
				m_gmMobIds.erase(std::remove(m_gmMobIds.begin(), m_gmMobIds.end(), id), m_gmMobIds.end());
				if (MobEntity* mob = FindMobByEntityId(id); mob != nullptr)
				{
					mob->gmSpawned = false;
					mob->leashDistanceMeters = d.leashDistanceMeters;
				}
				mobs.push_back({ id, d.archetypeId, false, 0 });
			}
		}
		LOG_INFO(Net, "[ServerApp] Exemplaire {} ({}) : {} mob(s) poses", instanceId, templateId, mobs.size());
		SetupInstanceEncounters(instanceId); // boss à phases, groupes liés (07/12/2026)
	}

	void ServerApp::DestroyInstanceContent(uint32_t instanceId)
	{
		if (const auto it = m_instanceMobs.find(instanceId); it != m_instanceMobs.end())
		{
			for (const InstanceMob& m : it->second)
			{
				PurgeThreatForEntity(m.entityId);
				if (const MobEntity* mob = FindMobByEntityId(m.entityId); mob != nullptr)
				{
					if (CellGrid* grid = GetOrCreateZoneGrid(mob->zoneId); grid != nullptr)
						(void)grid->RemoveEntity(m.entityId);
				}
				const EntityId id = m.entityId;
				m_mobs.erase(std::remove_if(m_mobs.begin(), m_mobs.end(), [id](const MobEntity& e) { return e.entityId == id; }),
					m_mobs.end());
			}
			m_instanceMobs.erase(it);
		}
		// Grille gardée tant qu'un joueur attend son retour vers un autre shard (il y est encore).
		const uint32_t zoneId = InstanceDirectory::ZoneIdOf(instanceId);
		const bool occupied = std::any_of(m_clients.begin(), m_clients.end(),
			[zoneId](const ConnectedClient& c) { return c.zoneId == zoneId; });
		if (!occupied)
			m_zoneGrids.erase(zoneId);
		for (auto it = m_instanceRejoin.begin(); it != m_instanceRejoin.end();)
			it = it->second.instanceId == instanceId ? m_instanceRejoin.erase(it) : std::next(it);
		DestroyInstanceEncounters(instanceId); // rencontres et états des mécanismes de l'exemplaire
		DestroyInstanceQuestDefenses(instanceId); // lot 3 — défenses de quête de l'exemplaire
	}

	void ServerApp::TickInstances()
	{
		ProcessGroupInbox(); // Lot 3.4 — groupes tenus par le master
		ProcessInstanceArrivals();
		const uint64_t nowMs = NowMonotonicMs();
		// Transferts sans suite (client parti ailleurs, master muet) : nouvel essai du retour,
		// ou porte de nouveau franchissable.
		for (ConnectedClient& c : m_clients)
		{
			if (c.instanceTransferSentMs == 0u || nowMs - c.instanceTransferSentMs < kInstanceTransferTimeoutMs)
				continue;
			if (c.instanceReturnPending)
				QueueInstanceReturn(c);
			else
				c.instanceTransferSentMs = 0;
		}
		// Boîte à outils (07/12/2026) — objets à deux états (monde et exemplaires).
		TickMechanisms(nowMs);
		// Butin des gros coffres (08/12/2026) — tirages besoin / envie / passe.
		TickLootRolls(nowMs);
		if (m_instances.LiveCount() == 0u && m_instanceMobs.empty())
			return;
		// Rencontres : avant le relevé des morts (les renforts posés ici sont suivis dès ce tick).
		TickEncounters(nowMs);
		// Morts des mobs d'exemplaire (tous chemins : coup, sort, DoT orphelin).
		for (auto& [instanceId, mobs] : m_instanceMobs)
		{
			for (size_t i = 0; i < mobs.size();)
			{
				InstanceMob& m = mobs[i];
				MobEntity* mob = FindMobByEntityId(m.entityId);
				if (mob == nullptr)
				{
					mobs.erase(mobs.begin() + static_cast<std::ptrdiff_t>(i));
					continue;
				}
				if ((mob->stateFlags & kEntityStateDead) != 0u && !m.reported)
				{
					m.reported = true;
					m.deadSinceMs = nowMs;
					m_instances.ReportEvent(instanceId, "kill:" + std::to_string(m.archetypeId), nowMs);
				}
				if (m.reported && nowMs - m.deadSinceMs >= kInstanceCorpseMs)
				{
					const EntityId id = m.entityId;
					PurgeThreatForEntity(id);
					if (CellGrid* grid = GetOrCreateZoneGrid(mob->zoneId); grid != nullptr)
						(void)grid->RemoveEntity(id);
					m_mobs.erase(std::remove_if(m_mobs.begin(), m_mobs.end(), [id](const MobEntity& e) { return e.entityId == id; }),
						m_mobs.end());
					mobs.erase(mobs.begin() + static_cast<std::ptrdiff_t>(i));
					continue;
				}
				++i;
			}
		}

		const InstanceTickResult result = m_instances.Tick(nowMs);
		auto clientOf = [this](uint64_t characterKey) -> ConnectedClient* {
			for (ConnectedClient& c : m_clients)
				if (c.persistenceCharacterKey == characterKey)
					return &c;
			return nullptr;
		};
		// Boîte à outils — un objectif a avancé : décompte renvoyé aux joueurs présents.
		for (const uint32_t instanceId : result.progressed)
		{
			const InstanceInfo* inst = m_instances.Find(instanceId);
			if (inst == nullptr)
				continue;
			for (const uint64_t key : inst->players)
				if (ConnectedClient* c = clientOf(key); c != nullptr && c->instanceId == instanceId)
					SendInstanceProgress(*c);
		}
		for (const InstanceTickResult::Decided& d : result.decided)
		{
			const InstanceInfo* inst = m_instances.Find(d.instanceId);
			LOG_INFO(Net, "[ServerApp] Exemplaire {} : {} ({})", d.instanceId, OutcomeLabel(d.outcome), d.reason);
			if (inst == nullptr)
				continue;
			const std::string notice = d.outcome == InstanceOutcome::Succeeded
				? "Épreuve réussie ! Retour devant la porte dans 15 secondes."
				: "Épreuve manquée… Retour devant la porte dans 15 secondes.";
			// Défi réussi (tous les objectifs atteints) : exploit du modèle aux joueurs présents.
			const InstanceTemplate* tpl = m_instances.FindTemplate(inst->templateId);
			const bool grant = d.objectivesComplete && tpl != nullptr && !tpl->exploitCode.empty();
			// Lot 5 — exploit propre à la difficulté jouée (réussite simple, objectifs ou non).
			const InstanceDifficulty* diff = tpl != nullptr ? &InstanceDirectory::DifficultyAt(*tpl, inst->difficulty) : nullptr;
			const bool grantDifficulty = d.outcome == InstanceOutcome::Succeeded && diff != nullptr && !diff->exploitCode.empty();
			for (const uint64_t key : inst->players)
				if (ConnectedClient* c = clientOf(key); c != nullptr)
				{
					SendChatSystemNotice(*c, notice);
					SendInstanceProgress(*c); // issue affichée dans le suivi
					if (grant)
						GrantChallengeExploit(*c, tpl->exploitCode, tpl->exploitTitle);
					if (grantDifficulty)
						GrantChallengeExploit(*c, diff->exploitCode, diff->exploitTitle);
				}
			// Exemplaire terminé : plus de retour possible à la reconnexion.
			for (auto it = m_instanceRejoin.begin(); it != m_instanceRejoin.end();)
				it = it->second.instanceId == d.instanceId ? m_instanceRejoin.erase(it) : std::next(it);
		}
		for (const InstanceTickResult::Eject& e : result.ejects)
		{
			for (const uint64_t key : e.players)
			{
				ConnectedClient* c = clientOf(key);
				if (c == nullptr || c->instanceId != e.instanceId)
					continue;
				ReturnFromInstance(*c, "instance_close");
			}
		}
		for (const uint32_t id : result.destroyed)
		{
			LOG_INFO(Net, "[ServerApp] Exemplaire {} detruit", id);
			DestroyInstanceContent(id);
		}
	}
}
