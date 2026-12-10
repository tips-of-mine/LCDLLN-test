// Cartes instanciées (quêtes et raids) — annuaire des instances d'un shard.
// Voir InstanceDirectory.h (règles du propriétaire du 02/12/2026).

#include "src/shardd/world/InstanceDirectory.h"

#include "src/shared/core/Config.h"
#include "src/shared/platform/FileSystem.h"

#include <algorithm>
#include <cmath>
#include <format>

namespace engine::server
{
	bool InstanceDirectory::AddTemplatesFromText(std::string_view json, std::string& outError, std::string& outWarning)
	{
		engine::core::Config c;
		if (!c.LoadFromString(json)) { outError = "instances: JSON invalide"; return false; }
		if (c.GetInt("schema_version", 0) != 1) { outError = "instances: schema_version 1 attendu"; return false; }
		std::vector<InstanceTemplate> added;
		for (int i = 0; i < 4096; ++i)
		{
			const std::string b = std::format("templates[{}].", i);
			if (!c.Has(b + "id") && !c.Has(b + "world")) break;
			InstanceTemplate t;
			t.id = c.GetString(b + "id", "");
			t.name = c.GetString(b + "name", t.id);
			t.world = c.GetString(b + "world", "");
			t.capacity = static_cast<uint32_t>(std::clamp<int64_t>(c.GetInt(b + "capacity", 5), 0, 200));
			t.entryX = c.GetDouble(b + "entry.x", 0.0);
			t.entryY = c.GetDouble(b + "entry.y", 0.0);
			t.entryZ = c.GetDouble(b + "entry.z", 0.0);
			t.entryYawDeg = static_cast<float>(c.GetDouble(b + "entry.yaw_deg", 0.0));
			t.hasEntry = c.Has(b + "entry.x") && c.Has(b + "entry.z") && std::isfinite(t.entryX) && std::isfinite(t.entryZ);
			t.successEvent = c.GetString(b + "success_event", "");
			// Boîte à outils (06/12/2026) — objectifs comptés (au plus 8) et exploit du modèle.
			for (int o = 0; o < 8; ++o)
			{
				const std::string ob = std::format("{}objectives[{}].", b, o);
				if (!c.Has(ob + "event")) break;
				InstanceObjective obj;
				obj.event = c.GetString(ob + "event", "");
				obj.count = static_cast<uint32_t>(std::clamp<int64_t>(c.GetInt(ob + "count", 1), 0, 9999));
				obj.label = c.GetString(ob + "label", obj.event);
				if (obj.event.empty() || obj.count == 0)
				{
					outWarning += std::format("instances: modèle '{}' : objectif {} ignoré (événement ou nombre manquant) ; ", t.id, o);
					continue;
				}
				t.objectives.push_back(std::move(obj));
			}
			t.objectivesRequired = c.GetBool(b + "objectives_required", false);
			t.exploitCode = c.GetString(b + "exploit.code", "");
			t.exploitTitle = c.GetString(b + "exploit.title", t.exploitCode);
			t.shared = c.GetBool(b + "shared", false); // lot 4 : exemplaire partagé
			// Lot 5 — difficultés déclarées (au plus 7, après « normal » toujours présent).
			for (int k = 0; k < 7; ++k)
			{
				const std::string db = std::format("{}difficulties[{}].", b, k);
				if (!c.Has(db + "id")) break;
				InstanceDifficulty d;
				d.id = c.GetString(db + "id", "");
				d.label = c.GetString(db + "label", d.id);
				auto mult = [&](const char* key, double lo, double hi) {
					const double v = c.GetDouble(db + key, 1.0);
					return static_cast<float>(std::isfinite(v) ? std::clamp(v, lo, hi) : 1.0);
				};
				d.healthMult = mult("health", 0.1, 50.0);
				d.damageMult = mult("damage", 0.1, 50.0);
				d.xpMult = mult("xp", 0.0, 50.0);
				d.timerMult = mult("timer", 0.1, 10.0);
				d.extraLootRolls = static_cast<uint32_t>(std::clamp<int64_t>(c.GetInt(db + "loot_rolls", 0), 0, 5));
				d.minLevel = static_cast<uint32_t>(std::clamp<int64_t>(c.GetInt(db + "min_level", 0), 0, 1000));
				d.exploitCode = c.GetString(db + "exploit.code", "");
				d.exploitTitle = c.GetString(db + "exploit.title", d.exploitCode);
				const bool duplicate = std::any_of(t.difficulties.begin(), t.difficulties.end(),
					[&](const InstanceDifficulty& o) { return o.id == d.id; });
				if (d.id.empty() || duplicate || d.id.find(kDifficultySeparator) != std::string::npos)
				{
					outWarning += std::format("instances: modèle '{}' : difficulté {} ignorée (identifiant vide, en double ou réservé) ; ", t.id, k);
					continue;
				}
				t.difficulties.push_back(std::move(d));
			}
			for (int f = 0; f < 64; ++f)
			{
				const std::string fb = std::format("{}fail[{}].", b, f);
				if (!c.Has(fb + "type")) break;
				const std::string type = c.GetString(fb + "type", "");
				InstanceFailTrigger trig;
				if (type == "timer")
				{
					trig.type = InstanceFailTrigger::Type::Timer;
					trig.seconds = static_cast<uint32_t>(std::clamp<int64_t>(c.GetInt(fb + "seconds", 0), 0, 86400));
					if (trig.seconds == 0) continue;
					trig.afterEvent = c.GetString(fb + "after_event", "");
				}
				else if (type == "rival_success")
				{
					trig.type = InstanceFailTrigger::Type::RivalSuccess;
					trig.rivalTemplate = c.GetString(fb + "template", "");
					if (trig.rivalTemplate.empty()) continue;
				}
				else if (type == "boss_event")
				{
					trig.type = InstanceFailTrigger::Type::BossEvent;
					trig.event = c.GetString(fb + "event", "");
					if (trig.event.empty()) continue;
				}
				else
				{
					outWarning += std::format("instances: modèle '{}' : condition d'échec '{}' inconnue ; ", t.id, type);
					continue;
				}
				t.failTriggers.push_back(std::move(trig));
			}
			if (t.id.empty() || t.world.empty() || t.capacity == 0 || !std::isfinite(t.entryX) || !std::isfinite(t.entryZ))
			{
				outWarning += std::format("instances: modèle {} ignoré (identifiant, carte ou capacité manquant) ; ", i);
				continue;
			}
			if (FindTemplate(t.id) != nullptr
				|| std::any_of(added.begin(), added.end(), [&](const InstanceTemplate& o) { return o.id == t.id; }))
			{
				outWarning += std::format("instances: modèle '{}' en double, ignoré ; ", t.id);
				continue;
			}
			added.push_back(std::move(t));
		}
		for (InstanceTemplate& t : added) m_templates.push_back(std::move(t));
		return true;
	}

	bool InstanceDirectory::AddEntriesFromText(std::string_view json, std::string& outError, std::string& outWarning)
	{
		engine::core::Config c;
		if (!c.LoadFromString(json)) { outError = "instance_entries: JSON invalide"; return false; }
		if (c.GetInt("schema_version", 0) != 1) { outError = "instance_entries: schema_version 1 attendu"; return false; }
		const std::string world = c.GetString("world", "");
		for (int i = 0; i < 4096; ++i)
		{
			const std::string b = std::format("entries[{}].", i);
			if (!c.Has(b + "template")) break;
			const std::string id = c.GetString(b + "template", "");
			const double x = c.GetDouble(b + "x", NAN), z = c.GetDouble(b + "z", NAN);
			auto it = std::find_if(m_templates.begin(), m_templates.end(),
				[&](const InstanceTemplate& t) { return t.id == id && t.world == world; });
			if (it == m_templates.end())
			{
				outWarning += std::format("instance_entries: arrivée '{}' sans modèle de la carte '{}' ; ", id, world);
				continue;
			}
			if (!std::isfinite(x) || !std::isfinite(z)) continue;
			it->entryX = x;
			it->entryY = c.GetDouble(b + "y", 0.0);
			it->entryZ = z;
			it->entryYawDeg = static_cast<float>(c.GetDouble(b + "yaw_deg", 0.0));
			it->hasEntry = true;
		}
		return true;
	}

	bool InstanceDirectory::LoadTemplates(const engine::core::Config& config, std::string& outError, std::string& outWarning)
	{
		m_templates.clear();
		outWarning.clear();
		const std::string rel = "world/instances/instance_templates.json";
		const std::string text = engine::platform::FileSystem::ReadAllTextContent(config, rel);
		if (text.empty())
		{
			outWarning = "instances: " + rel + " absent (aucune carte instanciée)";
			return true;
		}
		if (!AddTemplatesFromText(text, outError, outWarning))
		{
			m_templates.clear();
			outError += " (" + rel + ")";
			return false;
		}
		// Arrivées générées, une fois par carte de modèle.
		std::vector<std::string> worlds;
		for (const InstanceTemplate& t : m_templates)
			if (std::find(worlds.begin(), worlds.end(), t.world) == worlds.end()) worlds.push_back(t.world);
		for (const std::string& world : worlds)
		{
			const std::string entriesRel = "world/" + world + "/instance_entries.json";
			const std::string entries = engine::platform::FileSystem::ReadAllTextContent(config, entriesRel);
			if (entries.empty())
			{
				outWarning += "instances: " + entriesRel + " absent (lancer tools/world_gen --world " + world + ") ; ";
				continue;
			}
			if (!AddEntriesFromText(entries, outError, outWarning))
			{
				m_templates.clear();
				outError += " (" + entriesRel + ")";
				return false;
			}
		}
		for (const InstanceTemplate& t : m_templates)
			if (!t.hasEntry) outWarning += "instances: modèle '" + t.id + "' sans arrivée (inactif) ; ";
		return true;
	}

	const InstanceTemplate* InstanceDirectory::FindTemplate(std::string_view id) const
	{
		for (const InstanceTemplate& t : m_templates)
			if (t.id == id) return &t;
		return nullptr;
	}

	std::string InstanceDirectory::JoinDifficulty(std::string_view templateId, std::string_view difficultyId)
	{
		std::string out(templateId);
		if (!difficultyId.empty() && difficultyId != "normal")
		{
			out += kDifficultySeparator;
			out += difficultyId;
		}
		return out;
	}

	std::string_view InstanceDirectory::SplitDifficulty(std::string_view wireId, std::string_view& outDifficultyId)
	{
		const size_t at = wireId.find(kDifficultySeparator);
		if (at == std::string_view::npos)
		{
			outDifficultyId = {};
			return wireId;
		}
		outDifficultyId = wireId.substr(at + 1);
		return wireId.substr(0, at);
	}

	uint8_t InstanceDirectory::DifficultyIndex(const InstanceTemplate& tpl, std::string_view difficultyId)
	{
		for (size_t k = 0; k < tpl.difficulties.size() && k < 255u; ++k)
			if (tpl.difficulties[k].id == difficultyId) return static_cast<uint8_t>(k);
		return 0u;
	}

	const InstanceDifficulty& InstanceDirectory::DifficultyAt(const InstanceTemplate& tpl, uint8_t index)
	{
		static const InstanceDifficulty kNormal{};
		if (index < tpl.difficulties.size()) return tpl.difficulties[index];
		return tpl.difficulties.empty() ? kNormal : tpl.difficulties.front();
	}

	const InstanceDifficulty* InstanceDirectory::DifficultyOfInstance(uint32_t instanceId) const
	{
		const InstanceInfo* inst = Find(instanceId);
		const InstanceTemplate* tpl = inst != nullptr ? FindTemplate(inst->templateId) : nullptr;
		return tpl != nullptr ? &DifficultyAt(*tpl, inst->difficulty) : nullptr;
	}

	bool InstanceDirectory::HasLive(std::string_view templateId, uint64_t groupKey) const
	{
		for (const auto& [id, info] : m_live)
			if (info.templateId == templateId && info.groupKey == groupKey) return true;
		return false;
	}

	uint32_t InstanceDirectory::AllocateId()
	{
		for (uint32_t tries = 0; tries < kMaxInstanceId; ++tries)
		{
			const uint32_t id = m_nextId;
			m_nextId = (m_nextId >= kMaxInstanceId) ? 1u : m_nextId + 1u;
			if (!m_live.contains(id)) return id;
		}
		return 0u;
	}

	InstanceEnterResult InstanceDirectory::Enter(std::string_view templateId, uint64_t groupKey, uint64_t characterId,
		uint64_t nowMs, uint8_t difficulty)
	{
		InstanceEnterResult r;
		const InstanceTemplate* t = FindTemplate(templateId);
		if (t == nullptr || !t->hasEntry) { r.outcome = InstanceEnterOutcome::UnknownTemplate; return r; }
		// Lot 4 — modèle partagé : une seule clé pour tous les groupes et toutes les factions.
		if (t->shared) groupKey = kSharedKey;

		// Exemplaire vivant du groupe pour ce modèle (au plus un).
		InstanceInfo* inst = nullptr;
		for (auto& [id, info] : m_live)
			if (info.templateId == templateId && info.groupKey == groupKey) { inst = &info; break; }

		if (inst != nullptr)
		{
			if (inst->players.contains(characterId)) { r.outcome = InstanceEnterOutcome::Admitted; r.instanceId = inst->instanceId; return r; }
			if (inst->outcome != InstanceOutcome::Running) { r.outcome = InstanceEnterOutcome::Closing; return r; }
			if (inst->players.size() >= t->capacity) { r.outcome = InstanceEnterOutcome::Full; return r; }
		}
		else
		{
			const uint32_t id = AllocateId();
			if (id == 0u) { r.outcome = InstanceEnterOutcome::NoSlot; return r; }
			InstanceInfo fresh;
			fresh.instanceId = id;
			fresh.templateId = std::string(templateId);
			fresh.groupKey = groupKey;
			// Lot 5 — la difficulté est celle du joueur qui ouvre l'exemplaire.
			fresh.difficulty = difficulty < t->difficulties.size() ? difficulty : uint8_t{ 0 };
			fresh.startedAtMs = nowMs;
			fresh.objectiveProgress.assign(t->objectives.size(), 0u);
			// Minuteries : parties tout de suite, sauf celles qui attendent un événement.
			fresh.timerStartMs.assign(t->failTriggers.size(), 0u);
			for (size_t k = 0; k < t->failTriggers.size(); ++k)
				if (t->failTriggers[k].type == InstanceFailTrigger::Type::Timer && t->failTriggers[k].afterEvent.empty())
					fresh.timerStartMs[k] = std::max<uint64_t>(nowMs, 1u);
			inst = &m_live.emplace(id, std::move(fresh)).first->second;
			r.created = true;
		}

		// Un joueur n'est que dans un exemplaire à la fois.
		if (const uint32_t previous = InstanceOfPlayer(characterId); previous != 0u && previous != inst->instanceId)
			Leave(previous, characterId, nowMs);
		inst->players.insert(characterId);
		inst->emptySinceMs.reset();
		m_playerInstance[characterId] = inst->instanceId;
		r.outcome = InstanceEnterOutcome::Admitted;
		r.instanceId = inst->instanceId;
		return r;
	}

	void InstanceDirectory::Leave(uint32_t instanceId, uint64_t characterId, uint64_t nowMs)
	{
		auto it = m_live.find(instanceId);
		if (it == m_live.end()) return;
		if (it->second.players.erase(characterId) == 0u) return;
		if (auto p = m_playerInstance.find(characterId); p != m_playerInstance.end() && p->second == instanceId)
			m_playerInstance.erase(p);
		if (it->second.players.empty())
			it->second.emptySinceMs = nowMs;
	}

	void InstanceDirectory::Decide(InstanceInfo& inst, InstanceOutcome outcome, std::string reason, uint64_t nowMs)
	{
		if (inst.outcome != InstanceOutcome::Running) return;
		inst.outcome = outcome;
		inst.outcomeReason = reason;
		inst.closeAtMs = nowMs + kCloseDelayMs;
		const InstanceTemplate* t = FindTemplate(inst.templateId);
		const bool complete = outcome == InstanceOutcome::Succeeded && t != nullptr && ObjectivesComplete(*t, inst);
		m_pendingDecided.push_back({ inst.instanceId, outcome, std::move(reason), complete });
	}

	bool InstanceDirectory::ObjectivesComplete(const InstanceTemplate& tpl, const InstanceInfo& inst)
	{
		if (tpl.objectives.empty() || inst.objectiveProgress.size() < tpl.objectives.size()) return false;
		for (size_t k = 0; k < tpl.objectives.size(); ++k)
			if (inst.objectiveProgress[k] < tpl.objectives[k].count) return false;
		return true;
	}

	void InstanceDirectory::ReportEvent(uint32_t instanceId, std::string_view event, uint64_t nowMs)
	{
		auto it = m_live.find(instanceId);
		if (it == m_live.end() || it->second.outcome != InstanceOutcome::Running || event.empty()) return;
		const InstanceTemplate* t = FindTemplate(it->second.templateId);
		if (t == nullptr) return;
		InstanceInfo& inst = it->second;
		// Minuteries en attente de cet événement : elles partent maintenant (une seule fois).
		for (size_t k = 0; k < t->failTriggers.size() && k < inst.timerStartMs.size(); ++k)
			if (t->failTriggers[k].type == InstanceFailTrigger::Type::Timer && inst.timerStartMs[k] == 0u
				&& !t->failTriggers[k].afterEvent.empty() && t->failTriggers[k].afterEvent == event)
				inst.timerStartMs[k] = std::max<uint64_t>(nowMs, 1u);
		// Objectifs comptés : l'événement avance chaque objectif qui le compte.
		bool progressed = false;
		for (size_t k = 0; k < t->objectives.size() && k < inst.objectiveProgress.size(); ++k)
			if (t->objectives[k].event == event && inst.objectiveProgress[k] < t->objectives[k].count)
			{
				++inst.objectiveProgress[k];
				progressed = true;
			}
		if (progressed) m_pendingProgress.push_back(instanceId);
		const bool isSuccessEvent = !t->successEvent.empty() && t->successEvent == event;
		if (isSuccessEvent) inst.successEventSeen = true;
		if (t->objectivesRequired && !t->objectives.empty())
		{
			// Succès exigeant tous les objectifs, plus successEvent s'il existe (ordre libre).
			if (ObjectivesComplete(*t, inst) && (t->successEvent.empty() || inst.successEventSeen))
			{
				Decide(inst, InstanceOutcome::Succeeded, "success", nowMs);
				return;
			}
		}
		else if (isSuccessEvent)
		{
			Decide(inst, InstanceOutcome::Succeeded, "success", nowMs);
			return;
		}
		for (const InstanceFailTrigger& f : t->failTriggers)
			if (f.type == InstanceFailTrigger::Type::BossEvent && f.event == event)
			{
				Decide(it->second, InstanceOutcome::Failed, "boss:" + f.event, nowMs);
				return;
			}
	}

	InstanceTickResult InstanceDirectory::Tick(uint64_t nowMs)
	{
		InstanceTickResult out;
		// 1. Minuteries des exemplaires en cours.
		for (auto& [id, inst] : m_live)
		{
			if (inst.outcome != InstanceOutcome::Running) continue;
			const InstanceTemplate* t = FindTemplate(inst.templateId);
			if (t == nullptr) continue;
			for (size_t k = 0; k < t->failTriggers.size(); ++k)
			{
				const InstanceFailTrigger& f = t->failTriggers[k];
				if (f.type != InstanceFailTrigger::Type::Timer)
					continue;
				// Heure de départ : celle de l'exemplaire, ou celle de l'événement attendu (0 = pas partie).
				const uint64_t start = k < inst.timerStartMs.size() ? inst.timerStartMs[k] : inst.startedAtMs;
				if (start != 0u && nowMs >= start + static_cast<uint64_t>(
						std::llround(static_cast<double>(f.seconds) * 1000.0 * DifficultyAt(*t, inst.difficulty).timerMult)))
				{
					Decide(inst, InstanceOutcome::Failed, "timer", nowMs);
					break;
				}
			}
		}
		// 2. Succès rivaux : chaque succès fixé depuis le dernier Tick fait échouer les
		//    exemplaires en cours des modèles qui le désignent comme rival (contre-quête).
		std::vector<std::string> rivalWins;
		for (const InstanceTickResult::Decided& d : m_pendingDecided)
			if (d.outcome == InstanceOutcome::Succeeded)
				if (auto it = m_live.find(d.instanceId); it != m_live.end())
					rivalWins.push_back(it->second.templateId);
		for (const std::string& winner : rivalWins)
			for (auto& [id, inst] : m_live)
			{
				if (inst.outcome != InstanceOutcome::Running) continue;
				const InstanceTemplate* t = FindTemplate(inst.templateId);
				if (t == nullptr) continue;
				for (const InstanceFailTrigger& f : t->failTriggers)
					if (f.type == InstanceFailTrigger::Type::RivalSuccess && f.rivalTemplate == winner)
					{
						Decide(inst, InstanceOutcome::Failed, "rival:" + winner, nowMs);
						break;
					}
			}
		out.decided.swap(m_pendingDecided);
		out.progressed.swap(m_pendingProgress);

		// 3. Renvois 15 s après l'issue, puis destruction ; exemplaires vides depuis 10 min.
		std::vector<uint32_t> dead;
		for (auto& [id, inst] : m_live)
		{
			if (inst.outcome != InstanceOutcome::Running && nowMs >= inst.closeAtMs)
			{
				InstanceTickResult::Eject e;
				e.instanceId = id;
				e.templateId = inst.templateId;
				e.outcome = inst.outcome;
				e.players.assign(inst.players.begin(), inst.players.end());
				std::sort(e.players.begin(), e.players.end());
				out.ejects.push_back(std::move(e));
				dead.push_back(id);
			}
			else if (inst.players.empty() && inst.emptySinceMs && nowMs >= *inst.emptySinceMs + kEmptyLifetimeMs)
			{
				dead.push_back(id);
			}
		}
		std::sort(dead.begin(), dead.end());
		for (uint32_t id : dead)
		{
			auto it = m_live.find(id);
			for (uint64_t ch : it->second.players)
				if (auto p = m_playerInstance.find(ch); p != m_playerInstance.end() && p->second == id)
					m_playerInstance.erase(p);
			m_live.erase(it);
			out.destroyed.push_back(id);
		}
		std::sort(out.ejects.begin(), out.ejects.end(),
			[](const InstanceTickResult::Eject& a, const InstanceTickResult::Eject& b) { return a.instanceId < b.instanceId; });
		return out;
	}

	const InstanceInfo* InstanceDirectory::Find(uint32_t instanceId) const
	{
		auto it = m_live.find(instanceId);
		return it == m_live.end() ? nullptr : &it->second;
	}

	uint32_t InstanceDirectory::InstanceOfPlayer(uint64_t characterId) const
	{
		auto it = m_playerInstance.find(characterId);
		return it == m_playerInstance.end() ? 0u : it->second;
	}
}
