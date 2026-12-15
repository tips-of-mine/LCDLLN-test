// CMANGOS.17 (Phase 3.17 step 3+4 Loot) - Implementation LootRollUiPresenter.

#include "src/client/loot/LootRollUi.h"

#include "src/shared/core/Log.h"
#include "src/shared/network/ProtocolV1Constants.h"

#include <chrono>

namespace engine::client
{
	namespace
	{
		/// Retourne le steady_clock now en ms depuis le boot pour l'horodatage
		/// local des toasts (5s d'affichage) et du countdown des rolls
		/// pending.
		uint64_t SteadyMs()
		{
			const auto v = std::chrono::duration_cast<std::chrono::milliseconds>(
				std::chrono::steady_clock::now().time_since_epoch()).count();
			return static_cast<uint64_t>(v);
		}
	}

	// -------------------------------------------------------------------------
	// LootChoiceName - static helper.
	// -------------------------------------------------------------------------

	const char* LootChoiceName(uint8_t choice)
	{
		switch (choice)
		{
		case 0u: return "Je passe";
		case 1u: return "J'ai envie";
		case 2u: return "J'ai besoin";
		default: return "?";
		}
	}

	// -------------------------------------------------------------------------
	// Presenter lifecycle
	// -------------------------------------------------------------------------

	LootRollUiPresenter::~LootRollUiPresenter()
	{
		Shutdown();
	}

	bool LootRollUiPresenter::Init()
	{
		if (m_initialized)
		{
			LOG_WARN(Core, "[LootRollUiPresenter] Init ignored: already initialized");
			return true;
		}
		m_initialized = true;
		m_state = {};
		LOG_INFO(Core, "[LootRollUiPresenter] Init OK");
		return true;
	}

	void LootRollUiPresenter::Shutdown()
	{
		if (!m_initialized)
			return;
		m_initialized = false;
		m_state = {};
		LOG_INFO(Core, "[LootRollUiPresenter] Destroyed");
	}

	// -------------------------------------------------------------------------
	// Outgoing requests
	// -------------------------------------------------------------------------

	bool LootRollUiPresenter::HasUnansweredRoll() const
	{
		for (const auto& p : m_state.pendingRolls)
			if (!p.myChoice.has_value())
				return true;
		return false;
	}

	void LootRollUiPresenter::PruneExpired(uint64_t graceMs)
	{
		const uint64_t now = SteadyMs();
		for (auto it = m_state.pendingRolls.begin(); it != m_state.pendingRolls.end();)
		{
			if (now > it->expiresAtMs + graceMs)
				it = m_state.pendingRolls.erase(it);
			else
				++it;
		}
	}

	void LootRollUiPresenter::Choose(uint64_t rollId, uint8_t choice)
	{
		// Tirage tenu par le shard (gros coffres, 08/12/2026) : envoi direct du choix.
		if (m_sendChoice)
		{
			if (!m_sendChoice(rollId, choice))
			{
				m_state.lastErrorText = "Envoi du choix impossible.";
				LOG_WARN(Net, "[LootRollUiPresenter] Choose: shard send failed rollId={}", rollId);
				return;
			}
			m_state.lastErrorText.clear();
			for (auto& p : m_state.pendingRolls)
			{
				if (p.rollId == rollId)
				{
					p.myChoice = choice;
					break;
				}
			}
			LOG_INFO(Net, "[LootRollUiPresenter] Choice sent to shard rollId={} choice={}",
				rollId, static_cast<unsigned>(choice));
			return;
		}
		if (!m_send)
		{
			LOG_WARN(Net, "[LootRollUiPresenter] Choose: no send callback");
			return;
		}
		const auto payload = engine::network::BuildLootRollChoiceRequestPayload(rollId, choice);
		if (!m_send(engine::network::kOpcodeLootRollChoiceRequest, payload))
		{
			m_state.lastErrorText = "Échec de l'envoi (choix de butin).";
			LOG_WARN(Net, "[LootRollUiPresenter] Choose: send failed rollId={}", rollId);
			return;
		}

		// Marque myChoice dans le pending pour griser les boutons.
		for (auto& p : m_state.pendingRolls)
		{
			if (p.rollId == rollId)
			{
				p.myChoice = choice;
				break;
			}
		}
		LOG_DEBUG(Net, "[LootRollUiPresenter] Choice queued rollId={} choice={}",
			rollId, static_cast<unsigned>(choice));
	}

	void LootRollUiPresenter::SimulateRoll()
	{
		if (!m_send)
		{
			LOG_WARN(Net, "[LootRollUiPresenter] SimulateRoll: no send callback");
			return;
		}
		const auto payload = engine::network::BuildLootSimulateRollRequestPayload();
		if (!m_send(engine::network::kOpcodeLootSimulateRollRequest, payload))
		{
			m_state.lastErrorText = "Échec de l'envoi (tirage simulé).";
			LOG_WARN(Net, "[LootRollUiPresenter] SimulateRoll: send failed");
			return;
		}
		LOG_DEBUG(Net, "[LootRollUiPresenter] SimulateRoll queued");
	}

	// -------------------------------------------------------------------------
	// Incoming responses / push
	// -------------------------------------------------------------------------

	void LootRollUiPresenter::OnChoiceResponse(const engine::network::LootRollChoiceResponsePayload& resp)
	{
		using engine::network::LootResponseStatus;
		if (resp.status != 0u)
		{
			const auto err = static_cast<LootResponseStatus>(resp.status);
			switch (err)
			{
			case LootResponseStatus::Unauthorized:
				m_state.lastErrorText = "Session invalide. Reconnectez-vous.";
				break;
			case LootResponseStatus::InvalidChoice:
				m_state.lastErrorText = "Choix invalide.";
				break;
			case LootResponseStatus::RollNotFound:
				m_state.lastErrorText = "Tirage inconnu (déjà terminé ?).";
				break;
			case LootResponseStatus::RollEnded:
				m_state.lastErrorText = "Tirage déjà terminé.";
				break;
			default:
				m_state.lastErrorText = "Erreur de butin inconnue.";
				break;
			}
			LOG_WARN(Net, "[LootRollUiPresenter] OnChoiceResponse error={}",
				static_cast<unsigned>(resp.status));
			return;
		}

		m_state.lastErrorText.clear();
		LOG_DEBUG(Net, "[LootRollUiPresenter] OnChoiceResponse OK");
	}

	void LootRollUiPresenter::OnSimulateRollResponse(const engine::network::LootSimulateRollResponsePayload& resp)
	{
		using engine::network::LootResponseStatus;
		if (resp.status != 0u)
		{
			const auto err = static_cast<LootResponseStatus>(resp.status);
			if (err == LootResponseStatus::Unauthorized)
				m_state.lastErrorText = "Session invalide. Reconnectez-vous.";
			else
				m_state.lastErrorText = "Erreur de butin inconnue.";
			LOG_WARN(Net, "[LootRollUiPresenter] OnSimulateRollResponse error={}",
				static_cast<unsigned>(resp.status));
			return;
		}

		m_state.lastErrorText.clear();
		m_state.lastInfoText = "Tirage simulé.";
		LOG_INFO(Net, "[LootRollUiPresenter] OnSimulateRollResponse OK rollId={}", resp.rollId);
	}

	void LootRollUiPresenter::OnRollNotification(const engine::network::LootRollNotificationPayload& note)
	{
		// Si une PendingRoll avec le meme rollId existe deja, on l'ignore
		// (cas pathologique : double push).
		for (const auto& p : m_state.pendingRolls)
		{
			if (p.rollId == note.rollId)
			{
				LOG_WARN(Net, "[LootRollUiPresenter] OnRollNotification: duplicate rollId={} ignored",
					note.rollId);
				return;
			}
		}

		PendingRoll p;
		p.rollId         = note.rollId;
		p.itemTemplateId = note.itemTemplateId;
		p.itemName       = note.itemName;
		p.count          = note.count;
		p.expiresAtMs    = SteadyMs() + static_cast<uint64_t>(note.durationSec) * 1000ull;
		// myChoice reste std::nullopt jusqu'au click.
		m_state.pendingRolls.push_back(std::move(p));

		LOG_INFO(Net, "[LootRollUiPresenter] OnRollNotification rollId={} item='{}' count={} duration={}s",
			note.rollId, note.itemName, note.count, note.durationSec);
	}

	void LootRollUiPresenter::OnRollResultNotification(const engine::network::LootRollResultNotificationPayload& note)
	{
		// Retire la pending roll du cache (par rollId).
		for (auto it = m_state.pendingRolls.begin(); it != m_state.pendingRolls.end(); ++it)
		{
			if (it->rollId == note.rollId)
			{
				m_state.pendingRolls.erase(it);
				break;
			}
		}

		// Met a jour lastResult* pour le toast.
		m_state.lastResultTimeMs       = SteadyMs();
		m_state.lastResultRollId       = note.rollId;
		m_state.lastResultWinnerName   = note.winnerName;
		m_state.lastResultWinnerChoice = note.winnerChoice;
		m_state.lastResultWinnerRoll   = note.winnerRoll;
		m_state.lastResultItemName     = note.itemName;
		m_state.lastResultCount        = note.count;

		LOG_INFO(Net, "[LootRollUiPresenter] OnRollResultNotification rollId={} winner='{}' choice={} roll={}",
			note.rollId, note.winnerName, static_cast<unsigned>(note.winnerChoice),
			static_cast<unsigned>(note.winnerRoll));
	}
}
