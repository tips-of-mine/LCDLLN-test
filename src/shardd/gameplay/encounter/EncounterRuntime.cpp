// Moteur de rencontre : boss à phases et groupes liés. Voir EncounterRuntime.h.

#include "src/shardd/gameplay/encounter/EncounterRuntime.h"

#include "src/shared/core/Config.h"
#include "src/shared/platform/FileSystem.h"

#include <algorithm>
#include <format>

namespace engine::server
{
	namespace
	{
		uint32_t ClampU32(int64_t v, int64_t lo, int64_t hi) { return static_cast<uint32_t>(std::clamp<int64_t>(v, lo, hi)); }
	}

	bool EncounterLibrary::AddFromText(std::string_view json, std::string& outError, std::string& outWarning)
	{
		engine::core::Config c;
		if (!c.LoadFromString(json)) { outError = "encounters: JSON invalide"; return false; }
		if (c.GetInt("schema_version", 0) != 1) { outError = "encounters: schema_version 1 attendu"; return false; }

		std::vector<EncounterDef> added;
		for (int i = 0; i < 256; ++i)
		{
			const std::string b = std::format("encounters[{}].", i);
			if (!c.Has(b + "id")) break;
			EncounterDef d;
			d.id = c.GetString(b + "id", "");
			d.bossArchetypeId = ClampU32(c.GetInt(b + "boss_archetype", 0), 0, 0x7FFFFFFF);
			d.linkedArchetypeId = ClampU32(c.GetInt(b + "linked_archetype", 0), 0, 0x7FFFFFFF);
			d.windowSeconds = ClampU32(c.GetInt(b + "window_seconds", 8), 3, 120);
			d.reviveNotice = c.GetString(b + "revive_notice", "");
			d.doneNotice = c.GetString(b + "done_notice", "");
			for (int p = 0; p < 8; ++p)
			{
				const std::string pb = std::format("{}phases[{}].", b, p);
				if (!c.Has(pb + "id")) break;
				EncounterPhase ph;
				ph.id = c.GetString(pb + "id", "");
				ph.atHealthPct = ClampU32(c.GetInt(pb + "at_health_pct", 100), 1, 100);
				ph.notice = c.GetString(pb + "notice", "");
				ph.summon.archetypeId = ClampU32(c.GetInt(pb + "summon.archetype", 0), 0, 0x7FFFFFFF);
				ph.summon.count = ph.summon.archetypeId != 0u ? ClampU32(c.GetInt(pb + "summon.count", 1), 1, 16) : 0u;
				ph.summon.radiusMeters = static_cast<float>(std::clamp(c.GetDouble(pb + "summon.radius_m", 8.0), 1.0, 60.0));
				ph.shieldUntilSummonsDead = c.GetBool(pb + "shield_until_summons_dead", false) && ph.summon.count != 0u;
				ph.reinforce.archetypeId = ClampU32(c.GetInt(pb + "reinforce.archetype", 0), 0, 0x7FFFFFFF);
				ph.reinforce.count = ClampU32(c.GetInt(pb + "reinforce.count", 1), 1, 8);
				ph.reinforce.everySeconds = ClampU32(c.GetInt(pb + "reinforce.every_seconds", 20), 5, 600);
				ph.reinforce.maxAlive = ClampU32(c.GetInt(pb + "reinforce.max_alive", 4), 1, 32);
				ph.reinforce.radiusMeters = static_cast<float>(std::clamp(c.GetDouble(pb + "reinforce.radius_m", 8.0), 1.0, 60.0));
				const int64_t castSeconds = c.GetInt(pb + "cast.seconds", 0);
				ph.cast.seconds = castSeconds > 0 ? ClampU32(castSeconds, 3, 600) : 0u;
				ph.cast.failEvent = c.GetString(pb + "cast.fail_event", "");
				ph.cast.completedNotice = c.GetString(pb + "cast.completed_notice", "");
				ph.cast.interruptedNotice = c.GetString(pb + "cast.interrupted_notice", "");
				if (!ph.id.empty())
					d.phases.push_back(std::move(ph));
			}
			// Phases dans l'ordre où la vie du boss les traverse (ordre du fichier gardé à égalité).
			std::stable_sort(d.phases.begin(), d.phases.end(),
				[](const EncounterPhase& a, const EncounterPhase& b) { return a.atHealthPct > b.atHealthPct; });
			if (d.id.empty() || (d.bossArchetypeId == 0u && d.linkedArchetypeId == 0u))
			{
				outWarning += std::format("encounters: rencontre {} ignorée (identifiant, boss ou groupe lié manquant) ; ", i);
				continue;
			}
			if (std::any_of(m_defs.begin(), m_defs.end(), [&](const EncounterDef& o) { return o.id == d.id; })
				|| std::any_of(added.begin(), added.end(), [&](const EncounterDef& o) { return o.id == d.id; }))
			{
				outWarning += std::format("encounters: rencontre '{}' en double (ignorée) ; ", d.id);
				continue;
			}
			added.push_back(std::move(d));
		}
		for (EncounterDef& d : added)
			m_defs.push_back(std::move(d));
		return true;
	}

	bool EncounterLibrary::LoadFromContent(const engine::core::Config& config, std::string& outError, std::string& outWarning)
	{
		Clear();
		outWarning.clear();
		const std::string rel = "encounters/encounters.json";
		const std::string text = engine::platform::FileSystem::ReadAllTextContent(config, rel);
		if (text.empty())
		{
			outWarning = rel + " absent";
			return true;
		}
		if (!AddFromText(text, outError, outWarning))
		{
			Clear();
			outError += " (" + rel + ")";
			return false;
		}
		return true;
	}

	const EncounterDef* EncounterLibrary::FindByBoss(uint32_t archetypeId) const
	{
		if (archetypeId == 0u) return nullptr;
		for (const EncounterDef& d : m_defs)
			if (d.bossArchetypeId == archetypeId)
				return &d;
		return nullptr;
	}

	const EncounterDef* EncounterLibrary::FindByLinked(uint32_t archetypeId) const
	{
		if (archetypeId == 0u) return nullptr;
		for (const EncounterDef& d : m_defs)
			if (d.linkedArchetypeId == archetypeId)
				return &d;
		return nullptr;
	}

	bool BossEncounterState::Casting(uint64_t nowMs, uint64_t& outRemainingMs) const
	{
		outRemainingMs = m_casting && m_castEndMs > nowMs ? m_castEndMs - nowMs : 0u;
		return m_casting;
	}

	void BossEncounterState::EndPhase(BossEncounterActions& actions)
	{
		if (m_shielded)
		{
			m_shielded = false;
			actions.shieldChanged = true;
			actions.shielded = false;
		}
		m_casting = false;
		m_active = kNoPhase;
		m_awaitSpawn = false;
	}

	BossEncounterActions BossEncounterState::Update(const EncounterDef& def, const BossEncounterInput& in)
	{
		BossEncounterActions actions;
		if (m_done)
			return actions;
		if (!in.bossAlive)
		{
			// Boss mort : plus de bouclier ni d'incantation, rencontre terminée.
			EndPhase(actions);
			m_done = true;
			if (!def.doneNotice.empty())
				actions.notices.push_back(def.doneNotice);
			actions.events.push_back("encounter:" + def.id + ":done");
			return actions;
		}

		// 1. Phase en cours.
		if (m_active != kNoPhase && m_active < def.phases.size())
		{
			const EncounterPhase& ph = def.phases[m_active];
			if (m_awaitSpawn)
			{
				// Les renforts invoqués au tick précédent viennent d'être posés : ils seront
				// comptés à partir du prochain Update.
				m_awaitSpawn = false;
				return actions;
			}
			const bool summonsDead = in.phaseSummonsAlive == 0u;
			if (m_casting)
			{
				if (ph.summon.count != 0u && summonsDead)
				{
					m_casting = false;
					if (!ph.cast.interruptedNotice.empty())
						actions.notices.push_back(ph.cast.interruptedNotice);
				}
				else if (in.nowMs >= m_castEndMs)
				{
					m_casting = false;
					if (!ph.cast.completedNotice.empty())
						actions.notices.push_back(ph.cast.completedNotice);
					if (!ph.cast.failEvent.empty())
						actions.events.push_back(ph.cast.failEvent);
				}
			}
			if (m_shielded && summonsDead)
			{
				m_shielded = false;
				actions.shieldChanged = true;
				actions.shielded = false;
			}
			// Vagues périodiques : seulement tant que les renforts de la phase vivent.
			if (ph.reinforce.archetypeId != 0u && !summonsDead && in.nowMs >= m_nextReinforceMs)
			{
				m_nextReinforceMs = in.nowMs + static_cast<uint64_t>(ph.reinforce.everySeconds) * 1000u;
				if (in.reinforcementsAlive < ph.reinforce.maxAlive)
					actions.summons.push_back({ ph.reinforce.archetypeId,
						std::min(ph.reinforce.count, ph.reinforce.maxAlive - in.reinforcementsAlive), ph.reinforce.radiusMeters, false });
			}
			// La phase dure tant qu'un bouclier, une incantation ou des renforts à abattre l'occupent.
			const bool busy = m_casting || m_shielded || (ph.reinforce.archetypeId != 0u && !summonsDead);
			if (busy)
				return actions;
			m_active = kNoPhase;
		}

		// 2. Phase suivante, si la vie du boss a passé son seuil.
		if (m_next < def.phases.size())
		{
			const EncounterPhase& ph = def.phases[m_next];
			const uint64_t maxHealth = std::max<uint32_t>(in.maxHealth, 1u);
			if (static_cast<uint64_t>(in.health) * 100u <= static_cast<uint64_t>(ph.atHealthPct) * maxHealth)
			{
				m_active = m_next++;
				m_awaitSpawn = ph.summon.count != 0u;
				if (!ph.notice.empty())
					actions.notices.push_back(ph.notice);
				actions.events.push_back("encounter:" + def.id + ":" + ph.id);
				if (ph.summon.count != 0u)
					actions.summons.push_back({ ph.summon.archetypeId, ph.summon.count, ph.summon.radiusMeters, true });
				if (ph.shieldUntilSummonsDead)
				{
					m_shielded = true;
					actions.shieldChanged = true;
					actions.shielded = true;
				}
				if (ph.cast.seconds != 0u)
				{
					m_casting = true;
					m_castEndMs = in.nowMs + static_cast<uint64_t>(ph.cast.seconds) * 1000u;
				}
				m_nextReinforceMs = in.nowMs + static_cast<uint64_t>(ph.reinforce.everySeconds) * 1000u;
			}
		}
		return actions;
	}

	LinkedGroupAction LinkedGroupState::Update(const EncounterDef& def, uint32_t alive, uint32_t total, uint64_t nowMs)
	{
		if (m_done || total == 0u)
			return LinkedGroupAction::None;
		if (alive == 0u)
		{
			m_done = true;
			m_windowStartMs = 0;
			return LinkedGroupAction::Done;
		}
		if (alive >= total)
		{
			m_windowStartMs = 0;
			return LinkedGroupAction::None;
		}
		if (m_windowStartMs == 0u)
		{
			m_windowStartMs = std::max<uint64_t>(nowMs, 1u);
			return LinkedGroupAction::None;
		}
		if (nowMs >= m_windowStartMs + static_cast<uint64_t>(def.windowSeconds) * 1000u)
		{
			m_windowStartMs = 0;
			return LinkedGroupAction::Revive;
		}
		return LinkedGroupAction::None;
	}
}
