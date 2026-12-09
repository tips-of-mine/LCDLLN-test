// Boîte à outils (07/12/2026) — objets à deux états : levier, herse, trappe, coffre, zone.
// Voir Mechanisms.h.

#include "src/shardd/world/Mechanisms.h"

#include "src/shared/core/Config.h"
#include "src/shared/platform/FileSystem.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <optional>

namespace engine::server
{
	namespace cells = engine::world::cells;

	namespace
	{
		std::optional<MechanismKind> KindFromName(std::string_view name)
		{
			if (name == "lever") return MechanismKind::Lever;
			if (name == "gate") return MechanismKind::Gate;
			if (name == "trapdoor") return MechanismKind::Trapdoor;
			if (name == "chest") return MechanismKind::Chest;
			if (name == "zone") return MechanismKind::Zone;
			return std::nullopt;
		}

		/// Lit une liste de chaînes `<base><key>[i]` (16 au plus), sans les entrées vides.
		std::vector<std::string> ReadList(const engine::core::Config& c, const std::string& base, const char* key)
		{
			std::vector<std::string> out;
			for (int64_t q = 0; q < 16; ++q)
			{
				const std::string k = std::format("{}{}[{}]", base, key, q);
				if (!c.Has(k)) break;
				std::string v = c.GetString(k, "");
				if (!v.empty()) out.push_back(std::move(v));
			}
			return out;
		}
	}

	const char* Mechanisms::KindName(MechanismKind kind)
	{
		switch (kind)
		{
		case MechanismKind::Lever: return "lever";
		case MechanismKind::Gate: return "gate";
		case MechanismKind::Trapdoor: return "trapdoor";
		case MechanismKind::Chest: return "chest";
		case MechanismKind::Zone: return "zone";
		}
		return "lever";
	}

	bool Mechanisms::AddFromText(std::string_view json, std::string& outError)
	{
		engine::core::Config c;
		if (!c.LoadFromString(json)) { outError = "mechanisms: JSON invalide"; return false; }
		if (c.GetInt("schema_version", 0) != 1) { outError = "mechanisms: schema_version 1 attendu"; return false; }
		const std::string world = c.GetString("world", "");
		const std::optional<cells::CellMap> map = cells::CellMapFromWorldId(world);
		if (!map) { outError = "mechanisms: monde inconnu '" + world + "'"; return false; }

		std::vector<MechanismDef> added;
		const int64_t count = std::clamp<int64_t>(c.GetInt("mechanism_count", 64), 0, kMaxPerFile);
		for (int64_t i = 0; i < count; ++i)
		{
			const std::string b = std::format("mechanisms[{}].", i);
			if (!c.Has(b + "id")) break;
			MechanismDef m;
			m.id = c.GetString(b + "id", "");
			m.name = c.GetString(b + "name", m.id);
			m.map = *map;
			const std::optional<MechanismKind> kind = KindFromName(c.GetString(b + "kind", ""));
			m.x = c.GetDouble(b + "x", NAN);
			m.y = c.GetDouble(b + "y", 0.0);
			m.z = c.GetDouble(b + "z", NAN);
			m.radiusMeters = static_cast<float>(std::clamp(c.GetDouble(b + "radius_m", 2.5), 0.5, 200.0));
			m.opens = ReadList(c, b, "opens");
			m.sequence = ReadList(c, b, "sequence");
			m.lootSource = static_cast<uint32_t>(std::clamp<int64_t>(c.GetInt(b + "loot_source", 0), 0, 0x7FFFFFFF));
			m.lootRoll = c.GetString(b + "loot_share", "") == "roll";
			m.event = c.GetString(b + "event", "");
			m.resetSeconds = static_cast<uint32_t>(std::clamp<int64_t>(c.GetInt(b + "reset_seconds", 0), 0, 7 * 24 * 3600));
			m.notice = c.GetString(b + "notice", "");
			if (m.id.empty() || !kind || !std::isfinite(m.x) || !std::isfinite(m.z))
				continue;
			m.kind = *kind;
			added.push_back(std::move(m));
		}
		for (MechanismDef& m : added)
		{
			auto it = std::find_if(m_defs.begin(), m_defs.end(),
				[&](const MechanismDef& o) { return o.map == m.map && o.id == m.id; });
			if (it != m_defs.end()) *it = std::move(m);
			else m_defs.push_back(std::move(m));
		}
		return true;
	}

	bool Mechanisms::LoadForCellWorld(const engine::core::Config& config, std::string& outError, std::string& outWarning)
	{
		Clear();
		outWarning.clear();
		for (int i = 0; i < cells::kCellMapCount; ++i)
		{
			const std::string rel = "world/" + std::string(cells::WorldIdOf(static_cast<cells::CellMap>(i))) + "/mechanisms.json";
			const std::string text = engine::platform::FileSystem::ReadAllTextContent(config, rel);
			if (text.empty())
			{
				outWarning += (outWarning.empty() ? "" : " ; ") + rel + " absent";
				continue;
			}
			std::string err;
			if (!AddFromText(text, err))
			{
				Clear();
				outError = err + " (" + rel + ")";
				return false;
			}
		}
		return true;
	}

	size_t Mechanisms::IndexOf(cells::CellMap map, std::string_view id) const
	{
		for (size_t i = 0; i < m_defs.size(); ++i)
			if (m_defs[i].map == map && m_defs[i].id == id)
				return i;
		return kNone;
	}

	bool Mechanisms::IsDirectlyUsable(size_t index) const
	{
		if (index >= m_defs.size())
			return false;
		const MechanismDef& m = m_defs[index];
		if (m.kind == MechanismKind::Lever || m.kind == MechanismKind::Chest)
			return true;
		if (m.kind == MechanismKind::Zone || !m.sequence.empty())
			return false;
		// Herse ou trappe : libre seulement si aucun levier de sa carte ne la commande.
		for (const MechanismDef& o : m_defs)
			if (o.map == m.map && std::find(o.opens.begin(), o.opens.end(), m.id) != o.opens.end())
				return false;
		return true;
	}

	bool MechanismStates::IsOpen(size_t index) const
	{
		return std::any_of(m_open.begin(), m_open.end(), [index](const OpenEntry& e) { return e.index == index; });
	}

	std::vector<size_t> MechanismStates::OpenIndices() const
	{
		std::vector<size_t> out;
		out.reserve(m_open.size());
		for (const OpenEntry& e : m_open)
			out.push_back(e.index);
		std::sort(out.begin(), out.end());
		return out;
	}

	size_t& MechanismStates::ProgressOf(size_t gate)
	{
		for (Progress& p : m_progress)
			if (p.gate == gate)
				return p.done;
		m_progress.push_back({ gate, 0 });
		return m_progress.back().done;
	}

	bool MechanismStates::Open(const Mechanisms& defs, size_t index, uint64_t nowMs, MechanismChange& change)
	{
		if (index >= defs.Count() || IsOpen(index))
			return false;
		m_open.push_back({ index, nowMs });
		change.changed.push_back(index);
		change.opened.push_back(index);
		const MechanismDef& m = defs.At(index);
		if (!m.event.empty())
			change.events.push_back(m.event);
		return true;
	}

	void MechanismStates::Close(size_t index, MechanismChange& change)
	{
		const auto it = std::find_if(m_open.begin(), m_open.end(), [index](const OpenEntry& e) { return e.index == index; });
		if (it == m_open.end())
			return;
		m_open.erase(it);
		change.changed.push_back(index);
	}

	MechanismChange MechanismStates::Use(const Mechanisms& defs, size_t index, uint64_t nowMs)
	{
		MechanismChange change;
		if (index >= defs.Count())
			return change;
		if (!defs.IsDirectlyUsable(index))
		{
			change.outcome = MechanismUseOutcome::NotUsable;
			return change;
		}
		if (IsOpen(index))
		{
			change.outcome = MechanismUseOutcome::AlreadyOpen;
			return change;
		}
		const MechanismDef& used = defs.At(index);

		// Suites (énigmes) qui attendent ce levier : hors de son tour, la suite entière se
		// referme et le levier ne s'ouvre pas.
		if (used.kind == MechanismKind::Lever)
		{
			for (size_t g = 0; g < defs.Count(); ++g)
			{
				const MechanismDef& gate = defs.At(g);
				if (gate.map != used.map || gate.sequence.empty() || IsOpen(g))
					continue;
				const auto pos = std::find(gate.sequence.begin(), gate.sequence.end(), used.id);
				if (pos == gate.sequence.end())
					continue;
				size_t& done = ProgressOf(g);
				if (static_cast<size_t>(pos - gate.sequence.begin()) != done)
				{
					done = 0;
					for (const std::string& leverId : gate.sequence)
						if (const size_t l = defs.IndexOf(gate.map, leverId); l != Mechanisms::kNone)
							Close(l, change);
					change.outcome = MechanismUseOutcome::SequenceReset;
					return change;
				}
			}
		}

		(void)Open(defs, index, nowMs, change);
		for (const std::string& targetId : used.opens)
			if (const size_t t = defs.IndexOf(used.map, targetId); t != Mechanisms::kNone)
				(void)Open(defs, t, nowMs, change);
		if (used.kind == MechanismKind::Lever)
		{
			for (size_t g = 0; g < defs.Count(); ++g)
			{
				const MechanismDef& gate = defs.At(g);
				if (gate.map != used.map || gate.sequence.empty() || IsOpen(g))
					continue;
				if (std::find(gate.sequence.begin(), gate.sequence.end(), used.id) == gate.sequence.end())
					continue;
				size_t& done = ProgressOf(g);
				++done;
				if (done >= gate.sequence.size())
					(void)Open(defs, g, nowMs, change);
			}
		}
		change.outcome = MechanismUseOutcome::Opened;
		return change;
	}

	MechanismChange MechanismStates::EnterZones(const Mechanisms& defs, cells::CellMap map, double x, double z, uint64_t nowMs)
	{
		MechanismChange change;
		if (!std::isfinite(x) || !std::isfinite(z))
			return change;
		for (size_t i = 0; i < defs.Count(); ++i)
		{
			const MechanismDef& m = defs.At(i);
			if (m.kind != MechanismKind::Zone || m.map != map)
				continue;
			const double dx = x - m.x, dz = z - m.z;
			const double r = static_cast<double>(m.radiusMeters);
			if (dx * dx + dz * dz <= r * r && Open(defs, i, nowMs, change))
				change.outcome = MechanismUseOutcome::Opened;
		}
		return change;
	}

	MechanismChange MechanismStates::Tick(const Mechanisms& defs, uint64_t nowMs)
	{
		MechanismChange change;
		std::vector<size_t> expired;
		for (const OpenEntry& e : m_open)
		{
			if (e.index >= defs.Count())
				continue;
			const uint32_t reset = defs.At(e.index).resetSeconds;
			if (reset != 0u && nowMs >= e.sinceMs + static_cast<uint64_t>(reset) * 1000u)
				expired.push_back(e.index);
		}
		for (const size_t index : expired)
		{
			Close(index, change);
			// Une herse refermée repart de zéro dans sa suite.
			for (Progress& p : m_progress)
				if (p.gate == index)
					p.done = 0;
		}
		return change;
	}
}
