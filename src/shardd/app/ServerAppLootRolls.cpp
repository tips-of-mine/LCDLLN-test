// Butin des GROS coffres en groupe (décision du propriétaire du 08/12/2026) : application par
// le shard de la règle de src/shardd/loot/LootRolls.h.
//
//   - quête jouée seul (un seul joueur vivant dans l'exemplaire) : pas de question, le
//     butin du coffre va au joueur ;
//   - petit coffre (MechanismDef::lootRoll faux) : à chaque joueur vivant présent son propre
//     butin, tiré pour lui dans la table du coffre ;
//   - gros coffre (lootRoll vrai) à plusieurs : la table est tirée UNE fois ; chaque objet
//     est proposé à tous (LootRollOffer 112). Chacun répond « J'ai besoin », « J'ai envie » ou
//     « Je passe » par un TalkRequest « lootroll:<tirage>:<choix> ». Besoin d'abord, puis
//     envie ; entre plusieurs, le shard tire 1 à 100 et le PLUS PETIT nombre gagne. Sans
//     réponse à l'échéance (LootRolls::kDefaultDurationSec), ou parti : le joueur passe ;
//   - le résultat est envoyé à tous les participants (LootRollResult 113) et annoncé dans
//     la discussion ; le gagnant est crédité comme pour tout butin (CreditLootItems).
//
// Thread : tick du shard.

#include "src/shardd/app/ServerAppInternal.h"

#include <random>

namespace engine::server
{
	using namespace engine::server::sa_detail;

	namespace
	{
		const char* LootRollChoiceLabel(LootRollChoice choice)
		{
			switch (choice)
			{
			case LootRollChoice::Need: return "besoin";
			case LootRollChoice::Greed: return "envie";
			default: return "passe";
			}
		}
	}

	std::string ServerApp::LootItemName(uint32_t itemId) const
	{
		if (const engine::items::ItemDefinition* def = m_itemCatalog.Find(itemId); def != nullptr && !def->name.empty())
			return def->name;
		return "objet " + std::to_string(itemId);
	}

	void ServerApp::DistributeInstanceChestLoot(uint32_t instanceId, const MechanismDef& def)
	{
		std::vector<ConnectedClient*> present;
		for (ConnectedClient& c : m_clients)
			if (c.instanceId == instanceId && c.stats.currentHealth > 0u && (c.stateFlags & kEntityStateDead) == 0u)
				present.push_back(&c);
		if (present.empty())
			return;

		// Joueur seul, ou petit coffre : à chacun le sien, sans question.
		if (!def.lootRoll || present.size() < 2u)
		{
			for (ConnectedClient* c : present)
				CreditLootItems(*c, RollLootSource(def.lootSource), "chest");
			return;
		}

		// Gros coffre à plusieurs : un tirage par objet, proposé à tous les présents.
		std::vector<uint32_t> eligible;
		eligible.reserve(present.size());
		for (const ConnectedClient* c : present)
			eligible.push_back(c->clientId);
		const uint64_t nowMs = NowMonotonicMs();
		const std::vector<ItemStack> items = RollLootSource(def.lootSource);
		for (const ItemStack& item : items)
		{
			const uint64_t rollId = m_lootRolls.Open(instanceId, item, eligible, nowMs);
			if (rollId == 0u)
			{
				LOG_WARN(Net, "[ServerApp] Tirage de butin refuse (coffre={}, item_id={}, en_cours={})",
					def.id, item.itemId, m_lootRolls.PendingCount());
				continue;
			}
			LootRollOfferMessage offer{};
			offer.rollId = rollId;
			offer.itemId = item.itemId;
			offer.quantity = item.quantity;
			offer.durationSec = static_cast<uint16_t>(LootRolls::kDefaultDurationSec);
			offer.itemName = LootItemName(item.itemId);
			const std::vector<std::byte> packet = EncodeLootRollOffer(offer);
			for (ConnectedClient* c : present)
				if (!SendDatagram(c->endpoint, packet))
					LOG_WARN(Net, "[ServerApp] LootRollOffer send failed (client_id={}, roll_id={})", c->clientId, rollId);
			LOG_INFO(Net, "[ServerApp] Tirage de butin ouvert (roll_id={}, coffre={}, item_id={}, quantite={}, joueurs={})",
				rollId, def.id, item.itemId, item.quantity, eligible.size());
		}
	}

	void ServerApp::HandleLootRollChoice(ConnectedClient& client, std::string_view afterPrefix)
	{
		uint64_t rollId = 0;
		uint8_t choice = 0;
		if (!ParseLootRollTalkTarget(afterPrefix, rollId, choice))
		{
			LOG_WARN(Net, "[ServerApp] Reponse de tirage mal formee (client_id={})", client.clientId);
			return;
		}
		const LootRollChoiceResult result = m_lootRolls.Choose(rollId, client.clientId, choice);
		if (result != LootRollChoiceResult::Accepted)
		{
			LOG_INFO(Net, "[ServerApp] Reponse de tirage refusee (client_id={}, roll_id={}, motif={})",
				client.clientId, rollId, static_cast<int>(result));
			return;
		}
		LOG_INFO(Net, "[ServerApp] Reponse de tirage (client_id={}, roll_id={}, choix={})",
			client.clientId, rollId, LootRollChoiceLabel(static_cast<LootRollChoice>(choice)));
	}

	void ServerApp::TickLootRolls(uint64_t nowMs)
	{
		if (m_lootRolls.PendingCount() == 0u)
			return;

		// Un joueur déconnecté ou sorti de l'exemplaire passe : l'objet ne part pas à un absent.
		m_lootRolls.ForfeitAbsent([this](uint32_t clientId, uint32_t instanceId)
		{
			for (const ConnectedClient& c : m_clients)
				if (c.clientId == clientId)
					return c.instanceId == instanceId;
			return false;
		});

		std::uniform_int_distribution<uint32_t> drawDist(1u, 100u);
		const std::vector<LootRollOutcome> outcomes = m_lootRolls.Resolve(nowMs,
			[this, &drawDist]() { return drawDist(m_combatRng); });
		for (const LootRollOutcome& outcome : outcomes)
		{
			ConnectedClient* winner = nullptr;
			if (outcome.winnerClientId != 0u)
				for (ConnectedClient& c : m_clients)
					if (c.clientId == outcome.winnerClientId && c.instanceId == outcome.instanceId)
						winner = &c;

			LootRollResultMessage result{};
			result.rollId = outcome.rollId;
			result.itemId = outcome.item.itemId;
			result.quantity = outcome.item.quantity;
			result.itemName = LootItemName(outcome.item.itemId);
			if (winner != nullptr)
			{
				result.winnerChoice = static_cast<uint8_t>(outcome.winnerChoice);
				result.winnerDraw = outcome.winnerDraw;
				result.winnerName = winner->characterName;
				CreditLootItems(*winner, { outcome.item }, "chest_roll");
			}

			const std::string notice = winner != nullptr
				? winner->characterName + " remporte " + result.itemName + " x" + std::to_string(outcome.item.quantity)
					+ " (" + LootRollChoiceLabel(outcome.winnerChoice) + ", tirage " + std::to_string(outcome.winnerDraw) + ")."
				: "Personne n'a voulu de " + result.itemName + " x" + std::to_string(outcome.item.quantity) + ".";
			const std::vector<std::byte> packet = EncodeLootRollResult(result);
			for (const uint32_t participant : outcome.participants)
				for (ConnectedClient& c : m_clients)
				{
					if (c.clientId != participant)
						continue;
					if (!SendDatagram(c.endpoint, packet))
						LOG_WARN(Net, "[ServerApp] LootRollResult send failed (client_id={}, roll_id={})", c.clientId, outcome.rollId);
					SendChatSystemNotice(c, notice);
				}
			LOG_INFO(Net, "[ServerApp] Tirage de butin resolu (roll_id={}, item_id={}, gagnant_client_id={}, choix={}, tirage={})",
				outcome.rollId, outcome.item.itemId, winner != nullptr ? winner->clientId : 0u,
				LootRollChoiceLabel(outcome.winnerChoice), static_cast<unsigned>(outcome.winnerDraw));
		}
	}
}
