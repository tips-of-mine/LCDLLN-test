#include "src/shardd/loot/LootRolls.h"

#include <algorithm>

namespace engine::server
{
	namespace
	{
		/// Nombre de re-tirages en cas d'égalité avant de trancher par l'ordre d'arrivée.
		constexpr int kMaxTieBreaks = 16;

		uint32_t ClampDraw(uint32_t value)
		{
			return std::clamp<uint32_t>(value, 1u, 100u);
		}
	}

	uint64_t LootRolls::Open(uint32_t instanceId, const ItemStack& item, const std::vector<uint32_t>& eligible,
		uint64_t nowMs, uint32_t durationSec)
	{
		if (item.itemId == 0u || item.quantity == 0u || m_sessions.size() >= kMaxSessions)
			return 0u;
		LootRollSession session{};
		for (const uint32_t clientId : eligible)
		{
			if (clientId == 0u)
				continue;
			const bool known = std::any_of(session.bids.begin(), session.bids.end(),
				[clientId](const LootRollBid& b) { return b.clientId == clientId; });
			if (!known)
				session.bids.push_back(LootRollBid{ clientId, false, LootRollChoice::Pass });
		}
		if (session.bids.empty())
			return 0u;
		session.rollId = m_nextRollId++;
		session.instanceId = instanceId;
		session.item = item;
		session.deadlineMs = nowMs + static_cast<uint64_t>(durationSec) * 1000u;
		m_sessions.push_back(std::move(session));
		return m_sessions.back().rollId;
	}

	LootRollChoiceResult LootRolls::Choose(uint64_t rollId, uint32_t clientId, uint8_t choice)
	{
		if (choice > static_cast<uint8_t>(LootRollChoice::Need))
			return LootRollChoiceResult::InvalidChoice;
		for (LootRollSession& session : m_sessions)
		{
			if (session.rollId != rollId)
				continue;
			for (LootRollBid& bid : session.bids)
			{
				if (bid.clientId != clientId)
					continue;
				if (bid.answered)
					return LootRollChoiceResult::AlreadyAnswered;
				bid.answered = true;
				bid.choice = static_cast<LootRollChoice>(choice);
				return LootRollChoiceResult::Accepted;
			}
			return LootRollChoiceResult::NotEligible;
		}
		return LootRollChoiceResult::UnknownRoll;
	}

	void LootRolls::Forfeit(uint32_t clientId)
	{
		for (LootRollSession& session : m_sessions)
			for (LootRollBid& bid : session.bids)
				if (bid.clientId == clientId)
				{
					// Un choix déjà donné est retiré lui aussi : l'objet ne doit pas partir
					// à un joueur qui n'est plus là pour le recevoir.
					bid.answered = true;
					bid.choice = LootRollChoice::Pass;
				}
	}

	void LootRolls::ForfeitAbsent(const std::function<bool(uint32_t clientId, uint32_t instanceId)>& present)
	{
		if (!present)
			return;
		for (LootRollSession& session : m_sessions)
			for (LootRollBid& bid : session.bids)
				if (!present(bid.clientId, session.instanceId))
				{
					bid.answered = true;
					bid.choice = LootRollChoice::Pass;
				}
	}

	LootRollOutcome LootRolls::Decide(const LootRollSession& session, const DrawFn& draw)
	{
		LootRollOutcome outcome{};
		outcome.rollId = session.rollId;
		outcome.instanceId = session.instanceId;
		outcome.item = session.item;
		outcome.participants.reserve(session.bids.size());
		for (const LootRollBid& bid : session.bids)
			outcome.participants.push_back(bid.clientId);

		// Besoin d'abord ; à défaut, envie ; à défaut, personne.
		for (const LootRollChoice wanted : { LootRollChoice::Need, LootRollChoice::Greed })
		{
			std::vector<uint32_t> candidates;
			for (const LootRollBid& bid : session.bids)
				if (bid.answered && bid.choice == wanted)
					candidates.push_back(bid.clientId);
			if (candidates.empty())
				continue;

			// Le plus petit nombre l'emporte ; les ex æquo du plus petit retirent entre eux.
			uint32_t best = 0u;
			for (int round = 0; round < kMaxTieBreaks && candidates.size() > 1u; ++round)
			{
				std::vector<uint32_t> draws(candidates.size());
				for (uint32_t& d : draws)
					d = ClampDraw(draw ? draw() : 1u);
				best = *std::min_element(draws.begin(), draws.end());
				std::vector<uint32_t> lowest;
				for (size_t i = 0; i < candidates.size(); ++i)
					if (draws[i] == best)
						lowest.push_back(candidates[i]);
				candidates = std::move(lowest);
			}
			if (best == 0u) // un seul candidat : il tire quand même, pour l'affichage
				best = ClampDraw(draw ? draw() : 1u);
			outcome.winnerClientId = candidates.front();
			outcome.winnerChoice = wanted;
			outcome.winnerDraw = static_cast<uint8_t>(best);
			return outcome;
		}
		return outcome;
	}

	std::vector<LootRollOutcome> LootRolls::Resolve(uint64_t nowMs, const DrawFn& draw)
	{
		std::vector<LootRollOutcome> outcomes;
		for (size_t i = 0; i < m_sessions.size();)
		{
			const LootRollSession& session = m_sessions[i];
			const bool everyoneAnswered = std::all_of(session.bids.begin(), session.bids.end(),
				[](const LootRollBid& b) { return b.answered; });
			if (!everyoneAnswered && nowMs < session.deadlineMs)
			{
				++i;
				continue;
			}
			outcomes.push_back(Decide(session, draw));
			m_sessions.erase(m_sessions.begin() + static_cast<std::ptrdiff_t>(i));
		}
		return outcomes;
	}

	const LootRollSession* LootRolls::Find(uint64_t rollId) const
	{
		for (const LootRollSession& session : m_sessions)
			if (session.rollId == rollId)
				return &session;
		return nullptr;
	}
}
