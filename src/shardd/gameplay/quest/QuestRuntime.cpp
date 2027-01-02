#include "src/shardd/gameplay/quest/QuestRuntime.h"

#include "src/shared/core/Log.h"
#include "src/shared/platform/FileSystem.h"

#include <algorithm>
#include <cmath>
#include <cctype>
#include <cstdlib>
#include <limits>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace engine::server
{
	namespace
	{
		enum class JsonType
		{
			Null,
			Bool,
			Number,
			String,
			Object,
			Array
		};

		struct JsonValue
		{
			JsonType type = JsonType::Null;
			bool boolValue = false;
			double numberValue = 0.0;
			std::string stringValue;
			std::unordered_map<std::string, JsonValue> objectValue;
			std::vector<JsonValue> arrayValue;
		};

		/// Minimal JSON parser kept local to the quest runtime to avoid adding new dependencies.
		class JsonParser final
		{
		public:
			explicit JsonParser(std::string_view input)
				: m_input(input)
			{
			}

			bool Parse(JsonValue& outRoot, std::string& outError)
			{
				SkipWhitespace();
				if (!ParseValue(outRoot, outError))
				{
					return false;
				}

				SkipWhitespace();
				if (m_pos != m_input.size())
				{
					outError = "unexpected trailing characters";
					return false;
				}

				return true;
			}

		private:
			void SkipWhitespace()
			{
				while (m_pos < m_input.size() && std::isspace(static_cast<unsigned char>(m_input[m_pos])) != 0)
				{
					++m_pos;
				}
			}

			bool Consume(char expected)
			{
				if (m_pos >= m_input.size() || m_input[m_pos] != expected)
				{
					return false;
				}

				++m_pos;
				return true;
			}

			bool StartsWith(std::string_view token) const
			{
				return m_input.substr(m_pos, token.size()) == token;
			}

			bool ParseValue(JsonValue& outValue, std::string& outError)
			{
				if (m_pos >= m_input.size())
				{
					outError = "unexpected end of input";
					return false;
				}

				switch (m_input[m_pos])
				{
				case '{':
					return ParseObject(outValue, outError);
				case '[':
					return ParseArray(outValue, outError);
				case '"':
					outValue = JsonValue{};
					outValue.type = JsonType::String;
					return ParseString(outValue.stringValue, outError);
				default:
					break;
				}

				if (StartsWith("true"))
				{
					m_pos += 4;
					outValue = JsonValue{};
					outValue.type = JsonType::Bool;
					outValue.boolValue = true;
					return true;
				}

				if (StartsWith("false"))
				{
					m_pos += 5;
					outValue = JsonValue{};
					outValue.type = JsonType::Bool;
					outValue.boolValue = false;
					return true;
				}

				if (StartsWith("null"))
				{
					m_pos += 4;
					outValue = JsonValue{};
					outValue.type = JsonType::Null;
					return true;
				}

				return ParseNumber(outValue, outError);
			}

			bool ParseObject(JsonValue& outValue, std::string& outError)
			{
				if (!Consume('{'))
				{
					outError = "expected '{'";
					return false;
				}

				outValue = JsonValue{};
				outValue.type = JsonType::Object;
				SkipWhitespace();
				if (Consume('}'))
				{
					return true;
				}

				while (true)
				{
					std::string key;
					if (!ParseString(key, outError))
					{
						return false;
					}

					SkipWhitespace();
					if (!Consume(':'))
					{
						outError = "expected ':' after object key";
						return false;
					}

					SkipWhitespace();
					JsonValue child;
					if (!ParseValue(child, outError))
					{
						return false;
					}

					outValue.objectValue.emplace(std::move(key), std::move(child));
					SkipWhitespace();
					if (Consume('}'))
					{
						return true;
					}

					if (!Consume(','))
					{
						outError = "expected ',' between object members";
						return false;
					}

					SkipWhitespace();
				}
			}

			bool ParseArray(JsonValue& outValue, std::string& outError)
			{
				if (!Consume('['))
				{
					outError = "expected '['";
					return false;
				}

				outValue = JsonValue{};
				outValue.type = JsonType::Array;
				SkipWhitespace();
				if (Consume(']'))
				{
					return true;
				}

				while (true)
				{
					JsonValue child;
					if (!ParseValue(child, outError))
					{
						return false;
					}

					outValue.arrayValue.emplace_back(std::move(child));
					SkipWhitespace();
					if (Consume(']'))
					{
						return true;
					}

					if (!Consume(','))
					{
						outError = "expected ',' between array entries";
						return false;
					}

					SkipWhitespace();
				}
			}

			bool ParseString(std::string& outValue, std::string& outError)
			{
				if (!Consume('"'))
				{
					outError = "expected string";
					return false;
				}

				outValue.clear();
				while (m_pos < m_input.size())
				{
					const char current = m_input[m_pos++];
					if (current == '"')
					{
						return true;
					}

					if (current != '\\')
					{
						outValue.push_back(current);
						continue;
					}

					if (m_pos >= m_input.size())
					{
						outError = "unterminated escape sequence";
						return false;
					}

					const char escaped = m_input[m_pos++];
					switch (escaped)
					{
					case '"': outValue.push_back('"'); break;
					case '\\': outValue.push_back('\\'); break;
					case '/': outValue.push_back('/'); break;
					case 'b': outValue.push_back('\b'); break;
					case 'f': outValue.push_back('\f'); break;
					case 'n': outValue.push_back('\n'); break;
					case 'r': outValue.push_back('\r'); break;
					case 't': outValue.push_back('\t'); break;
					default:
						outError = "unsupported escape sequence";
						return false;
					}
				}

				outError = "unterminated string";
				return false;
			}

			bool ParseNumber(JsonValue& outValue, std::string& outError)
			{
				const size_t start = m_pos;
				if (m_input[m_pos] == '-')
				{
					++m_pos;
				}

				bool hasDigit = false;
				while (m_pos < m_input.size() && std::isdigit(static_cast<unsigned char>(m_input[m_pos])) != 0)
				{
					hasDigit = true;
					++m_pos;
				}

				if (m_pos < m_input.size() && m_input[m_pos] == '.')
				{
					++m_pos;
					while (m_pos < m_input.size() && std::isdigit(static_cast<unsigned char>(m_input[m_pos])) != 0)
					{
						hasDigit = true;
						++m_pos;
					}
				}

				if (m_pos < m_input.size() && (m_input[m_pos] == 'e' || m_input[m_pos] == 'E'))
				{
					++m_pos;
					if (m_pos < m_input.size() && (m_input[m_pos] == '+' || m_input[m_pos] == '-'))
					{
						++m_pos;
					}

					while (m_pos < m_input.size() && std::isdigit(static_cast<unsigned char>(m_input[m_pos])) != 0)
					{
						hasDigit = true;
						++m_pos;
					}
				}

				if (!hasDigit)
				{
					outError = "expected number";
					return false;
				}

				const std::string token(m_input.substr(start, m_pos - start));
				char* endPtr = nullptr;
				const double parsedValue = std::strtod(token.c_str(), &endPtr);
				if (endPtr == nullptr || *endPtr != '\0')
				{
					outError = "invalid number";
					return false;
				}

				outValue = JsonValue{};
				outValue.type = JsonType::Number;
				outValue.numberValue = parsedValue;
				return true;
			}

			std::string_view m_input;
			size_t m_pos = 0;
		};

		/// Return one object member or `nullptr` when the key is absent.
		const JsonValue* FindObjectMember(const JsonValue& object, std::string_view key)
		{
			if (object.type != JsonType::Object)
			{
				return nullptr;
			}

			const auto it = object.objectValue.find(std::string(key));
			if (it == object.objectValue.end())
			{
				return nullptr;
			}

			return &it->second;
		}

		/// Convert one JSON number into a validated unsigned 32-bit integer.
		bool TryGetUint(const JsonValue& value, uint32_t& outValue)
		{
			if (value.type != JsonType::Number
				|| !std::isfinite(value.numberValue)
				|| value.numberValue < 0.0
				|| value.numberValue > static_cast<double>(std::numeric_limits<uint32_t>::max()))
			{
				return false;
			}

			const double truncated = std::floor(value.numberValue);
			if (std::abs(truncated - value.numberValue) > 0.000001)
			{
				return false;
			}

			outValue = static_cast<uint32_t>(truncated);
			return true;
		}

		/// Parse one JSON string into a quest step type token.
		bool TryParseQuestStepType(std::string_view text, QuestStepType& outType)
		{
			if (text == "kill")
			{
				outType = QuestStepType::Kill;
				return true;
			}
			if (text == "collect")
			{
				outType = QuestStepType::Collect;
				return true;
			}
			if (text == "talk")
			{
				outType = QuestStepType::Talk;
				return true;
			}
			if (text == "enter")
			{
				outType = QuestStepType::Enter;
				return true;
			}
			// Lot 3 — nouveaux objectifs.
			static constexpr struct { std::string_view name; QuestStepType type; } kLot3Types[] = {
				{ "interact", QuestStepType::Interact }, { "explore", QuestStepType::Explore },
				{ "deliver", QuestStepType::Deliver }, { "craft", QuestStepType::Craft },
				{ "investigate", QuestStepType::Investigate }, { "rescue", QuestStepType::Rescue },
				{ "survive", QuestStepType::Survive }, { "defend", QuestStepType::Defend },
				// Lot 3 bis.
				{ "escort", QuestStepType::Escort }, { "infiltrate", QuestStepType::Infiltrate },
				// Lot 4.
				{ "operation", QuestStepType::Operation },
			};
			for (const auto& entry : kLot3Types)
			{
				if (text == entry.name)
				{
					outType = entry.type;
					return true;
				}
			}

			return false;
		}

		/// Lot 3 — convertit la clé JSON `kind` en QuestKind. \return faux si le texte est inconnu.
		bool ParseQuestKind(std::string_view text, QuestKind& outKind)
		{
			static constexpr struct { std::string_view name; QuestKind kind; } kKinds[] = {
				{ "secondary", QuestKind::Secondary }, { "main", QuestKind::Main }, { "group", QuestKind::Group },
				{ "faction", QuestKind::Faction }, { "dungeon", QuestKind::Dungeon }, { "raid", QuestKind::Raid },
				{ "periodic", QuestKind::Periodic }, { "event", QuestKind::Event },
			};
			for (const auto& entry : kKinds)
			{
				if (text == entry.name)
				{
					outKind = entry.kind;
					return true;
				}
			}
			return false;
		}

		/// Lot 3 — lit un tableau JSON de chaînes non vides. \return faux si la forme est invalide.
		bool TryGetStringArray(const JsonValue& value, std::vector<std::string>& out)
		{
			if (value.type != JsonType::Array)
			{
				return false;
			}
			for (const JsonValue& item : value.arrayValue)
			{
				if (item.type != JsonType::String || item.stringValue.empty())
				{
					return false;
				}
				out.push_back(item.stringValue);
			}
			return true;
		}

		/// EXT-2 — Convertit un jeton JSON en QuestRepeatMode. Retourne false si le
		/// texte n'appartient pas à l'ensemble {none, repeatable, daily, weekly,
		/// cooldown} (le caller émet alors une erreur de chargement).
		bool ParseRepeatMode(std::string_view text, QuestRepeatMode& outMode)
		{
			if (text == "none")
			{
				outMode = QuestRepeatMode::None;
				return true;
			}
			if (text == "repeatable")
			{
				outMode = QuestRepeatMode::Repeatable;
				return true;
			}
			if (text == "daily")
			{
				outMode = QuestRepeatMode::Daily;
				return true;
			}
			if (text == "weekly")
			{
				outMode = QuestRepeatMode::Weekly;
				return true;
			}
			if (text == "cooldown")
			{
				outMode = QuestRepeatMode::Cooldown;
				return true;
			}

			return false;
		}

		/// Return true when every step on the quest reached its required count.
		bool AreAllStepsComplete(const QuestDefinition& definition, const QuestState& state)
		{
			if (definition.steps.size() != state.stepProgressCounts.size())
			{
				return false;
			}

			for (size_t index = 0; index < definition.steps.size(); ++index)
			{
				if (state.stepProgressCounts[index] < definition.steps[index].requiredCount)
				{
					return false;
				}
			}

			return true;
		}

		/// Find one quest state by id and return its index, or `npos` when missing.
		size_t FindQuestStateIndex(const std::vector<QuestState>& states, std::string_view questId)
		{
			for (size_t index = 0; index < states.size(); ++index)
			{
				if (states[index].questId == questId)
				{
					return index;
				}
			}

			return std::string::npos;
		}

		/// Append one delta, replacing the previous version when the same quest already changed earlier in the tick.
		void UpsertDelta(std::vector<QuestProgressDelta>& deltas, QuestProgressDelta delta)
		{
			for (QuestProgressDelta& existing : deltas)
			{
				if (existing.questId == delta.questId)
				{
					existing = std::move(delta);
					return;
				}
			}

			deltas.push_back(std::move(delta));
		}
	}

	const char* GetQuestStepTypeName(QuestStepType type)
	{
		switch (type)
		{
		case QuestStepType::Kill:
			return "kill";
		case QuestStepType::Collect:
			return "collect";
		case QuestStepType::Talk:
			return "talk";
		case QuestStepType::Enter:
			return "enter";
		case QuestStepType::Interact:
			return "interact";
		case QuestStepType::Explore:
			return "explore";
		case QuestStepType::Deliver:
			return "deliver";
		case QuestStepType::Craft:
			return "craft";
		case QuestStepType::Investigate:
			return "investigate";
		case QuestStepType::Rescue:
			return "rescue";
		case QuestStepType::Survive:
			return "survive";
		case QuestStepType::Defend:
			return "defend";
		case QuestStepType::Escort:
			return "escort";
		case QuestStepType::Infiltrate:
			return "infiltrate";
		case QuestStepType::Operation:
			return "operation";
		default:
			return "kill";
		}
	}

	bool QuestStepAcceptsEvent(QuestStepType stepType, QuestStepType eventType)
	{
		if (stepType == eventType)
		{
			return true;
		}
		// Enquête et sauvetage sont deux habillages de l'interaction.
		return eventType == QuestStepType::Interact
			&& (stepType == QuestStepType::Investigate || stepType == QuestStepType::Rescue);
	}

	const char* GetQuestKindName(QuestKind kind)
	{
		switch (kind)
		{
		case QuestKind::Secondary: return "secondary";
		case QuestKind::Main:      return "main";
		case QuestKind::Group:     return "group";
		case QuestKind::Faction:   return "faction";
		case QuestKind::Dungeon:   return "dungeon";
		case QuestKind::Raid:      return "raid";
		case QuestKind::Periodic:  return "periodic";
		case QuestKind::Event:     return "event";
		}
		return "secondary";
	}

	QuestEligibility CheckQuestEligibility(const QuestDefinition& def, const QuestPlayerProfile& profile)
	{
		auto Contains = [](const std::vector<std::string>& list, std::string_view value) {
			return std::find(list.begin(), list.end(), value) != list.end();
		};
		if (!def.factions.empty() && !Contains(def.factions, profile.factionId))
		{
			return QuestEligibility::WrongFaction;
		}
		if (!def.classes.empty() && !Contains(def.classes, profile.classId))
		{
			return QuestEligibility::WrongClass;
		}
		if (def.minLevel != 0 && profile.level < def.minLevel)
		{
			return QuestEligibility::LevelTooLow;
		}
		if (def.maxLevel != 0 && profile.level > def.maxLevel)
		{
			return QuestEligibility::LevelTooHigh;
		}
		// Conditions lunaires (12/12/2026) : phase courante du cycle des portes parmi celles admises.
		if (!def.lunarPhases.empty() && profile.lunarPhase <= 7u
			&& std::find(def.lunarPhases.begin(), def.lunarPhases.end(), profile.lunarPhase) == def.lunarPhases.end())
		{
			return QuestEligibility::WrongLunarPhase;
		}
		return QuestEligibility::Ok;
	}

	const char* GetQuestStatusName(QuestStatus status)
	{
		switch (status)
		{
		case QuestStatus::Locked:        return "locked";
		case QuestStatus::Offered:       return "offered";
		case QuestStatus::Active:        return "active";
		case QuestStatus::ReadyToTurnIn: return "ready_to_turn_in";
		case QuestStatus::Completed:     return "completed";
		case QuestStatus::Failed:        return "failed";
		}
		return "unknown";
	}

	uint64_t UtcDayIndex(uint64_t ms)
	{
		// Minuit UTC comme borne : 86 400 000 ms par jour.
		return ms / 86400000ULL;
	}

	uint64_t UtcWeekIndex(uint64_t ms)
	{
		// Le jour epoch 0 (1970-01-01) est un jeudi ; `+3` décale l'origine pour
		// aligner le début de semaine sur le lundi 00:00 UTC.
		return (ms / 86400000ULL + 3ULL) / 7ULL;
	}

	bool ShouldRepeatReset(QuestRepeatMode mode, uint32_t cooldownHours,
		uint64_t completedAtMs, uint64_t nowMs)
	{
		switch (mode)
		{
		case QuestRepeatMode::None:
			return false;
		case QuestRepeatMode::Repeatable:
			// Re-réalisable immédiatement, sans délai.
			return true;
		case QuestRepeatMode::Daily:
			return UtcDayIndex(nowMs) != UtcDayIndex(completedAtMs);
		case QuestRepeatMode::Weekly:
			return UtcWeekIndex(nowMs) != UtcWeekIndex(completedAtMs);
		case QuestRepeatMode::Cooldown:
			// Jamais complétée (0) → pas de reset. On garde nowMs >= completedAtMs
			// pour éviter un sous-débordement uint64 si l'horloge recule.
			return completedAtMs != 0ULL
				&& nowMs >= completedAtMs
				&& (nowMs - completedAtMs) >= static_cast<uint64_t>(cooldownHours) * 3600000ULL;
		}
		return false;
	}

	QuestRuntime::QuestRuntime(const engine::core::Config& config)
		: m_config(config)
		, m_questDefinitionsRelativePath(m_config.GetString("server.quest_definitions_path", "quests/quest_definitions.json"))
	{
		LOG_INFO(Net, "[QuestRuntime] Constructed");
	}

	QuestRuntime::~QuestRuntime()
	{
		Shutdown();
	}

	bool QuestRuntime::Init()
	{
		if (m_initialized)
		{
			LOG_WARN(Net, "[QuestRuntime] Init ignored: already initialized");
			return true;
		}

		if (!LoadDefinitions())
		{
			LOG_ERROR(Net, "[QuestRuntime] Init FAILED: definition load failed");
			return false;
		}

		m_initialized = true;
		LOG_INFO(Net, "[QuestRuntime] Init OK (path={}, quests={})", m_questDefinitionsRelativePath, m_definitions.size());
		return true;
	}

	void QuestRuntime::Shutdown()
	{
		if (!m_initialized && m_definitions.empty())
		{
			return;
		}

		const size_t definitionCount = m_definitions.size();
		m_definitions.clear();
		m_initialized = false;
		LOG_INFO(Net, "[QuestRuntime] Destroyed (quests={})", definitionCount);
	}

	bool QuestRuntime::SyncQuestStates(std::vector<QuestState>& states, std::vector<QuestProgressDelta>& outDeltas) const
	{
		outDeltas.clear();
		if (!m_initialized)
		{
			LOG_WARN(Net, "[QuestRuntime] SyncQuestStates FAILED: runtime not initialized");
			return false;
		}

		std::unordered_set<std::string> changedQuestIds;
		for (const QuestDefinition& definition : m_definitions)
		{
			const size_t stateIndex = FindQuestStateIndex(states, definition.questId);
			if (stateIndex == std::string::npos)
			{
				QuestState state{};
				state.questId = definition.questId;
				state.status = QuestStatus::Locked;
				state.stepProgressCounts.assign(definition.steps.size(), 0u);
				states.push_back(std::move(state));
				changedQuestIds.insert(definition.questId);
				LOG_INFO(Net, "[QuestRuntime] Quest state created (quest_id={})", definition.questId);
				continue;
			}

			QuestState& state = states[stateIndex];
			if (state.stepProgressCounts.size() != definition.steps.size())
			{
				const size_t previousStepCount = state.stepProgressCounts.size();
				state.stepProgressCounts.resize(definition.steps.size(), 0u);
				changedQuestIds.insert(definition.questId);
				LOG_WARN(Net,
					"[QuestRuntime] Quest state resized to match definition (quest_id={}, previous_steps={}, new_steps={})",
					definition.questId,
					previousStepCount,
					state.stepProgressCounts.size());
			}
		}

		for (const QuestDefinition& definition : m_definitions)
		{
			const size_t stateIndex = FindQuestStateIndex(states, definition.questId);
			if (stateIndex == std::string::npos)
			{
				continue;
			}

			QuestState& state = states[stateIndex];
			// Une quête déjà acceptée (Active) ou prête à rendre (ReadyToTurnIn) ne doit
			// jamais être rétrogradée par la sync de prérequis ; Completed est terminal.
			if (state.status == QuestStatus::Completed
				|| state.status == QuestStatus::Failed
				|| state.status == QuestStatus::Active
				|| state.status == QuestStatus::ReadyToTurnIn)
			{
				continue;
			}

			QuestStatus desiredStatus = QuestStatus::Locked;
			bool prerequisitesComplete = true;
			for (const std::string& prerequisiteQuestId : definition.prerequisiteQuestIds)
			{
				const size_t prerequisiteIndex = FindQuestStateIndex(states, prerequisiteQuestId);
				if (prerequisiteIndex == std::string::npos || states[prerequisiteIndex].status != QuestStatus::Completed)
				{
					prerequisitesComplete = false;
					break;
				}
			}

			// EXT-1 — une quête bloquée par exclusion mutuelle ne doit jamais être
			// proposée : elle reste Locked, donc absente du journal et de la
			// giver-list (dérivée des quêtes Offered).
			if (prerequisitesComplete && !IsBlockedByExclusion(states, definition))
			{
				// La quête est proposée au joueur (Offered) ; l'acceptation explicite
				// au PNJ giver (CanAccept) la fait ensuite passer à Active.
				desiredStatus = QuestStatus::Offered;
			}

			if (state.status != desiredStatus)
			{
				state.status = desiredStatus;
				changedQuestIds.insert(definition.questId);
				LOG_INFO(Net, "[QuestRuntime] Quest status updated (quest_id={}, status={})",
					definition.questId,
					GetQuestStatusName(state.status));
			}
		}

		for (const QuestDefinition& definition : m_definitions)
		{
			if (!changedQuestIds.contains(definition.questId))
			{
				continue;
			}

			const size_t stateIndex = FindQuestStateIndex(states, definition.questId);
			if (stateIndex == std::string::npos)
			{
				continue;
			}

			QuestProgressDelta delta{};
			delta.questId = definition.questId;
			delta.status = states[stateIndex].status;
			delta.stepProgressCounts = states[stateIndex].stepProgressCounts;
			outDeltas.push_back(std::move(delta));
		}

		if (!outDeltas.empty())
		{
			LOG_INFO(Net, "[QuestRuntime] Quest state sync OK (changed_quests={})", outDeltas.size());
		}
		return true;
	}

	bool QuestRuntime::ApplyEvent(
		std::vector<QuestState>& states,
		QuestStepType eventType,
		std::string_view targetId,
		uint32_t amount,
		std::vector<QuestProgressDelta>& outDeltas,
		bool onlyPartyShared) const
	{
		outDeltas.clear();
		if (!m_initialized)
		{
			LOG_WARN(Net, "[QuestRuntime] ApplyEvent FAILED: runtime not initialized");
			return false;
		}

		if (targetId.empty() || amount == 0)
		{
			LOG_WARN(Net, "[QuestRuntime] ApplyEvent ignored: invalid payload (type={}, target={}, amount={})",
				GetQuestStepTypeName(eventType),
				targetId,
				amount);
			return false;
		}

		std::vector<QuestProgressDelta> syncDeltas;
		(void)SyncQuestStates(states, syncDeltas);
		for (QuestProgressDelta& delta : syncDeltas)
		{
			UpsertDelta(outDeltas, std::move(delta));
		}

		for (const QuestDefinition& definition : m_definitions)
		{
			// EXT-3 — en mode fan-out groupe, ne créditer que les quêtes partagées.
			// On saute AVANT toute mutation d'état pour que les coéquipiers ne
			// progressent que sur les quêtes partyShared. Défaut (onlyPartyShared
			// == false) : aucune quête ignorée = comportement historique.
			if (onlyPartyShared && !definition.partyShared)
			{
				continue;
			}

			const size_t stateIndex = FindQuestStateIndex(states, definition.questId);
			if (stateIndex == std::string::npos)
			{
				continue;
			}

			QuestState& state = states[stateIndex];
			if (state.status != QuestStatus::Active)
			{
				continue;
			}

			bool questChanged = false;
			for (size_t stepIndex = 0; stepIndex < definition.steps.size(); ++stepIndex)
			{
				const QuestStepDefinition& step = definition.steps[stepIndex];
				// Une remise d'objet ne se crédite que par ApplyStepCredit (le sac est contrôlé
				// par l'appelant) : jamais par un événement.
				if (step.type == QuestStepType::Deliver
					|| !QuestStepAcceptsEvent(step.type, eventType) || step.targetId != targetId)
				{
					continue;
				}

				const uint32_t previousCount = state.stepProgressCounts[stepIndex];
				const uint32_t nextCount = std::min(step.requiredCount, previousCount + amount);
				if (nextCount == previousCount)
				{
					continue;
				}

				state.stepProgressCounts[stepIndex] = nextCount;
				questChanged = true;
				LOG_INFO(Net,
					"[QuestRuntime] Quest progress updated (quest_id={}, step={}, type={}, target={}, progress={}/{})",
					definition.questId,
					stepIndex,
					GetQuestStepTypeName(step.type),
					step.targetId,
					nextCount,
					step.requiredCount);
			}

			if (!questChanged)
			{
				continue;
			}

			EmitProgress(definition, state, outDeltas);
		}

		std::vector<QuestProgressDelta> unlockDeltas;
		(void)SyncQuestStates(states, unlockDeltas);
		for (QuestProgressDelta& delta : unlockDeltas)
		{
			UpsertDelta(outDeltas, std::move(delta));
		}

		if (!outDeltas.empty())
		{
			LOG_INFO(Net, "[QuestRuntime] ApplyEvent OK (type={}, target={}, deltas={})",
				GetQuestStepTypeName(eventType),
				targetId,
				outDeltas.size());
			return true;
		}

		LOG_DEBUG(Net, "[QuestRuntime] ApplyEvent produced no quest changes (type={}, target={})",
			GetQuestStepTypeName(eventType),
			targetId);
		return false;
	}

	void QuestRuntime::EmitProgress(const QuestDefinition& definition, QuestState& state,
		std::vector<QuestProgressDelta>& outDeltas) const
	{
		QuestProgressDelta delta{};
		delta.questId = definition.questId;
		delta.status = state.status;
		delta.stepProgressCounts = state.stepProgressCounts;
		if (AreAllStepsComplete(definition, state))
		{
			if (definition.autoComplete)
			{
				// EXT-2 — quête auto-complétée : elle passe directement Completed,
				// sans retour au PNJ. La récompense n'est PAS versée ici
				// (QuestRuntime n'a pas d'accès inventaire) : le caller ServerApp
				// détecte le delta Completed et appelle GrantQuestReward.
				state.status = QuestStatus::Completed;
				delta.status = QuestStatus::Completed;
				LOG_INFO(Net,
					"[QuestRuntime] Quest auto-completed (quest_id={})",
					definition.questId);
			}
			else
			{
				// La récompense n'est PAS versée ici : elle est différée au turn-in
				// explicite au PNJ (TakeRewardOnTurnIn), pour éviter un octroi silencieux
				// dès la dernière étape complétée.
				state.status = QuestStatus::ReadyToTurnIn;
				delta.status = QuestStatus::ReadyToTurnIn;
				LOG_INFO(Net,
					"[QuestRuntime] Quest ready to turn in (quest_id={})",
					definition.questId);
			}
		}

		UpsertDelta(outDeltas, std::move(delta));
	}

	void QuestRuntime::MarkAccepted(QuestState& state, const QuestDefinition& def, uint64_t nowMs) const
	{
		state.status = QuestStatus::Active;
		state.stepProgressCounts.assign(def.steps.size(), 0u);
		state.acceptedAtEpochMs = nowMs;
	}

	bool QuestRuntime::MarkCompleted(QuestState& state, uint64_t nowMs) const
	{
		state.status = QuestStatus::Completed;
		state.completedAtEpochMs = nowMs;
		const bool first = state.completionCount == 0;
		++state.completionCount;
		return first;
	}

	bool QuestRuntime::FailQuest(std::vector<QuestState>& states, std::string_view questId, uint64_t nowMs,
		std::vector<QuestProgressDelta>& outDeltas) const
	{
		const size_t index = FindQuestStateIndex(states, questId);
		if (index == std::string::npos)
		{
			return false;
		}
		QuestState& state = states[index];
		if (state.status != QuestStatus::Active && state.status != QuestStatus::ReadyToTurnIn)
		{
			return false;
		}
		state.status = QuestStatus::Failed;
		state.failedAtEpochMs = nowMs;
		++state.failCount;

		QuestProgressDelta delta{};
		delta.questId = state.questId;
		delta.status = state.status;
		delta.stepProgressCounts = state.stepProgressCounts;
		UpsertDelta(outDeltas, std::move(delta));
		LOG_INFO(Net, "[QuestRuntime] Quest failed (quest_id={}, fail_count={})", state.questId, state.failCount);
		return true;
	}

	bool QuestRuntime::AbandonQuest(std::vector<QuestState>& states, std::string_view questId,
		std::vector<QuestProgressDelta>& outDeltas) const
	{
		const size_t index = FindQuestStateIndex(states, questId);
		if (index == std::string::npos)
		{
			return false;
		}
		{
			QuestState& state = states[index];
			if (state.status != QuestStatus::Active && state.status != QuestStatus::ReadyToTurnIn)
			{
				return false;
			}
			// Locked : la synchronisation qui suit la repropose (prérequis déjà remplis).
			state.status = QuestStatus::Locked;
			std::fill(state.stepProgressCounts.begin(), state.stepProgressCounts.end(), 0u);
			state.acceptedAtEpochMs = 0;
			++state.abandonCount;
			LOG_INFO(Net, "[QuestRuntime] Quest abandoned (quest_id={}, abandon_count={})", state.questId, state.abandonCount);
		}

		std::vector<QuestProgressDelta> syncDeltas;
		(void)SyncQuestStates(states, syncDeltas);
		for (QuestProgressDelta& delta : syncDeltas)
		{
			UpsertDelta(outDeltas, std::move(delta));
		}
		// La synchronisation ne signale que les changements : garantir le delta de la quête
		// abandonnée même si elle est restée Locked (exclusion apparue entre-temps).
		const QuestState& state = states[FindQuestStateIndex(states, questId)];
		const bool reported = std::any_of(outDeltas.begin(), outDeltas.end(),
			[&](const QuestProgressDelta& d) { return d.questId == state.questId; });
		if (!reported)
		{
			QuestProgressDelta delta{};
			delta.questId = state.questId;
			delta.status = state.status;
			delta.stepProgressCounts = state.stepProgressCounts;
			outDeltas.push_back(std::move(delta));
		}
		return true;
	}

	uint32_t QuestRuntime::RemainingSeconds(const QuestDefinition& def, const QuestState& state, uint64_t nowMs) const
	{
		if (def.timeLimitSeconds == 0 || state.status != QuestStatus::Active)
		{
			return 0;
		}
		const uint64_t deadlineMs = state.acceptedAtEpochMs + static_cast<uint64_t>(def.timeLimitSeconds) * 1000ULL;
		if (nowMs >= deadlineMs)
		{
			return 0;
		}
		// Arrondi au-dessus : il reste « 1 s » tant que le délai n'est pas écoulé.
		return static_cast<uint32_t>((deadlineMs - nowMs + 999ULL) / 1000ULL);
	}

	bool QuestRuntime::ApplyTimeouts(std::vector<QuestState>& states, uint64_t nowMs,
		std::vector<QuestProgressDelta>& outDeltas) const
	{
		bool anyFailed = false;
		for (size_t index = 0; index < states.size(); ++index)
		{
			if (states[index].status != QuestStatus::Active)
			{
				continue;
			}
			const QuestDefinition* def = FindQuestDefinition(states[index].questId);
			if (def == nullptr || def->timeLimitSeconds == 0)
			{
				continue;
			}
			const uint64_t deadlineMs = states[index].acceptedAtEpochMs
				+ static_cast<uint64_t>(def->timeLimitSeconds) * 1000ULL;
			if (nowMs < deadlineMs)
			{
				continue;
			}
			const std::string questId = states[index].questId; // FailQuest ne déplace pas le vecteur ; copie par prudence
			anyFailed = FailQuest(states, questId, nowMs, outDeltas) || anyFailed;
		}
		return anyFailed;
	}

	bool QuestRuntime::ApplyDeath(std::vector<QuestState>& states, uint64_t nowMs,
		std::vector<QuestProgressDelta>& outDeltas) const
	{
		bool anyFailed = false;
		for (size_t index = 0; index < states.size(); ++index)
		{
			if (states[index].status != QuestStatus::Active)
			{
				continue;
			}
			const QuestDefinition* def = FindQuestDefinition(states[index].questId);
			if (def == nullptr || !def->failOnDeath)
			{
				continue;
			}
			const std::string questId = states[index].questId;
			anyFailed = FailQuest(states, questId, nowMs, outDeltas) || anyFailed;
		}
		return anyFailed;
	}

	std::vector<QuestDeliveryNeed> QuestRuntime::CollectDeliveries(const std::vector<QuestState>& states,
		std::string_view npcTargetId) const
	{
		std::vector<QuestDeliveryNeed> needs;
		for (const QuestState& state : states)
		{
			if (state.status != QuestStatus::Active)
			{
				continue;
			}
			const QuestDefinition* def = FindQuestDefinition(state.questId);
			if (def == nullptr || def->steps.size() != state.stepProgressCounts.size())
			{
				continue;
			}
			for (size_t stepIndex = 0; stepIndex < def->steps.size(); ++stepIndex)
			{
				const QuestStepDefinition& step = def->steps[stepIndex];
				if (step.type != QuestStepType::Deliver || step.targetId != npcTargetId
					|| state.stepProgressCounts[stepIndex] >= step.requiredCount)
				{
					continue;
				}
				needs.push_back(QuestDeliveryNeed{ state.questId, stepIndex, step.itemId,
					step.requiredCount - state.stepProgressCounts[stepIndex] });
			}
		}
		return needs;
	}

	bool QuestRuntime::ApplyStepCredit(std::vector<QuestState>& states, std::string_view questId, size_t stepIndex,
		uint32_t amount, std::vector<QuestProgressDelta>& outDeltas) const
	{
		const QuestDefinition* def = FindQuestDefinition(questId);
		const size_t index = FindQuestStateIndex(states, questId);
		if (def == nullptr || index == std::string::npos || amount == 0 || stepIndex >= def->steps.size())
		{
			return false;
		}
		{
			QuestState& state = states[index];
			if (state.status != QuestStatus::Active || state.stepProgressCounts.size() != def->steps.size())
			{
				return false;
			}
			const uint32_t previous = state.stepProgressCounts[stepIndex];
			const uint32_t next = std::min(def->steps[stepIndex].requiredCount, previous + amount);
			if (next == previous)
			{
				return false;
			}
			state.stepProgressCounts[stepIndex] = next;
			EmitProgress(*def, state, outDeltas);
		}
		// Une quête terminée peut en débloquer d'autres.
		std::vector<QuestProgressDelta> unlockDeltas;
		(void)SyncQuestStates(states, unlockDeltas);
		for (QuestProgressDelta& delta : unlockDeltas)
		{
			UpsertDelta(outDeltas, std::move(delta));
		}
		return true;
	}

	bool QuestRuntime::HasOpenInfiltration(const std::vector<QuestState>& states, std::string_view alertZone) const
	{
		for (const QuestState& state : states)
		{
			if (state.status != QuestStatus::Active)
			{
				continue;
			}
			const QuestDefinition* def = FindQuestDefinition(state.questId);
			if (def == nullptr || def->steps.size() != state.stepProgressCounts.size())
			{
				continue;
			}
			for (size_t stepIndex = 0; stepIndex < def->steps.size(); ++stepIndex)
			{
				const QuestStepDefinition& step = def->steps[stepIndex];
				if (step.type == QuestStepType::Infiltrate && step.alertZone == alertZone
					&& state.stepProgressCounts[stepIndex] < step.requiredCount)
				{
					return true;
				}
			}
		}
		return false;
	}

	bool QuestRuntime::FailInfiltrations(std::vector<QuestState>& states, std::string_view alertZone, uint64_t nowMs,
		std::vector<QuestProgressDelta>& outDeltas) const
	{
		// Identifiants d'abord : FailQuest modifie les états pendant le parcours.
		std::vector<std::string> toFail;
		for (const QuestState& state : states)
		{
			if (state.status != QuestStatus::Active)
			{
				continue;
			}
			const QuestDefinition* def = FindQuestDefinition(state.questId);
			if (def == nullptr || def->steps.size() != state.stepProgressCounts.size())
			{
				continue;
			}
			for (size_t stepIndex = 0; stepIndex < def->steps.size(); ++stepIndex)
			{
				const QuestStepDefinition& step = def->steps[stepIndex];
				if (step.type == QuestStepType::Infiltrate && step.alertZone == alertZone
					&& state.stepProgressCounts[stepIndex] < step.requiredCount)
				{
					toFail.push_back(state.questId);
					break;
				}
			}
		}
		bool any = false;
		for (const std::string& questId : toFail)
		{
			any = FailQuest(states, questId, nowMs, outDeltas) || any;
		}
		return any;
	}

	bool QuestRuntime::FailQuestsWithOpenStep(std::vector<QuestState>& states, QuestStepType stepType,
		std::string_view targetId, uint64_t nowMs, std::vector<QuestProgressDelta>& outDeltas) const
	{
		std::vector<std::string> toFail;
		for (const QuestState& state : states)
		{
			if (state.status != QuestStatus::Active)
			{
				continue;
			}
			const QuestDefinition* def = FindQuestDefinition(state.questId);
			if (def == nullptr || def->steps.size() != state.stepProgressCounts.size())
			{
				continue;
			}
			for (size_t stepIndex = 0; stepIndex < def->steps.size(); ++stepIndex)
			{
				const QuestStepDefinition& step = def->steps[stepIndex];
				if (step.type == stepType && step.targetId == targetId
					&& state.stepProgressCounts[stepIndex] < step.requiredCount)
				{
					toFail.push_back(state.questId);
					break;
				}
			}
		}
		bool any = false;
		for (const std::string& questId : toFail)
		{
			any = FailQuest(states, questId, nowMs, outDeltas) || any;
		}
		return any;
	}

	bool QuestRuntime::HasOpenStep(const std::vector<QuestState>& states, QuestStepType stepType,
		std::string_view targetId) const
	{
		for (const QuestState& state : states)
		{
			if (state.status != QuestStatus::Active)
			{
				continue;
			}
			const QuestDefinition* def = FindQuestDefinition(state.questId);
			if (def == nullptr || def->steps.size() != state.stepProgressCounts.size())
			{
				continue;
			}
			for (size_t stepIndex = 0; stepIndex < def->steps.size(); ++stepIndex)
			{
				const QuestStepDefinition& step = def->steps[stepIndex];
				if (step.type == stepType && step.targetId == targetId
					&& state.stepProgressCounts[stepIndex] < step.requiredCount)
				{
					return true;
				}
			}
		}
		return false;
	}

	bool QuestRuntime::TryConsumeHelpReward(QuestState& state, uint64_t nowMs) const
	{
		if (state.status != QuestStatus::Completed)
		{
			return false;
		}
		// +1 : le jour 0 (1970-01-01) reste distinct de « jamais » (0).
		const uint64_t today = UtcDayIndex(nowMs) + 1ULL;
		if (state.lastHelpRewardDay == today)
		{
			return false;
		}
		state.lastHelpRewardDay = today;
		++state.helpCount;
		return true;
	}

	const QuestDefinition* QuestRuntime::FindQuestDefinition(std::string_view questId) const
	{
		for (const QuestDefinition& definition : m_definitions)
		{
			if (definition.questId == questId)
			{
				return &definition;
			}
		}

		return nullptr;
	}

	bool QuestRuntime::ApplyRepeatResets(std::vector<QuestState>& states, uint64_t nowMs,
		std::vector<QuestProgressDelta>& outDeltas) const
	{
		bool anyChanged = false;
		for (QuestState& state : states)
		{
			// Seules les quêtes terminées (Completed) ou échouées (Failed, lot 3) sont
			// candidates au reset.
			if (state.status != QuestStatus::Completed && state.status != QuestStatus::Failed)
			{
				continue;
			}

			const QuestDefinition* def = FindQuestDefinition(state.questId);
			if (def == nullptr)
			{
				continue; // définition disparue : l'état reste tel quel
			}
			// Lot 3 bis — nouvelle tentative : une quête échouée à `retrySeconds` redevient
			// proposée ce délai écoulé, qu'elle soit périodique ou non.
			const bool retryDue = state.status == QuestStatus::Failed && def->retrySeconds > 0u
				&& nowMs >= state.failedAtEpochMs
				&& nowMs - state.failedAtEpochMs >= static_cast<uint64_t>(def->retrySeconds) * 1000ull;
			if (!retryDue)
			{
				if (def->repeatMode == QuestRepeatMode::None)
				{
					// Quête one-shot : reste Completed (ou échouée pour de bon).
					continue;
				}
				// Borne : la dernière fin de la quête, réussite ou échec.
				const uint64_t endedAtMs = state.status == QuestStatus::Failed
					? state.failedAtEpochMs : state.completedAtEpochMs;
				if (!ShouldRepeatReset(def->repeatMode, def->cooldownHours, endedAtMs, nowMs))
				{
					continue;
				}
			}

			// Reset : Completed → Locked, compteurs d'étapes remis à zéro. La passe
			// SyncQuestStates suivante repromeut le Locked à Offered (prérequis OK).
			state.status = QuestStatus::Locked;
			state.stepProgressCounts.assign(def->steps.size(), 0u);
			state.acceptedAtEpochMs = 0;

			QuestProgressDelta delta{};
			delta.questId = state.questId;
			delta.status = state.status;
			delta.stepProgressCounts = state.stepProgressCounts;
			outDeltas.push_back(std::move(delta));
			anyChanged = true;

			LOG_INFO(Net, "[QuestRuntime] Quête répétable réinitialisée (quest_id={}, mode={})",
				state.questId,
				static_cast<uint32_t>(def->repeatMode));
		}
		return anyChanged;
	}

	bool QuestRuntime::CanAccept(const QuestState& state, const QuestDefinition& def, std::string_view giverTargetId) const
	{
		return state.questId == def.questId
			&& state.status == QuestStatus::Offered
			&& giverTargetId == def.giverId;
	}

	bool QuestRuntime::CanTurnIn(const QuestState& state, const QuestDefinition& def, std::string_view npcTargetId) const
	{
		return state.questId == def.questId
			&& state.status == QuestStatus::ReadyToTurnIn
			&& npcTargetId == def.turnInId;
	}

	const QuestReward* QuestRuntime::TakeRewardOnTurnIn(const QuestDefinition& def) const
	{
		return &def.rewards;
	}

	bool QuestRuntime::IsQuestEngaged(const std::vector<QuestState>& states, const std::string& questId) const
	{
		const size_t stateIndex = FindQuestStateIndex(states, questId);
		if (stateIndex == std::string::npos)
		{
			return false;
		}

		const QuestStatus status = states[stateIndex].status;
		// « Engagée » = le joueur a accepté la quête (ou l'a déjà terminée).
		// Offered et Locked ne comptent pas : voir une quête proposée ne l'engage pas.
		return status == QuestStatus::Active
			|| status == QuestStatus::ReadyToTurnIn
			|| status == QuestStatus::Completed
			|| status == QuestStatus::Failed;
	}

	bool QuestRuntime::IsHeldByGiverQueue(const std::vector<QuestState>& states, const QuestDefinition& def,
		const QuestPlayerProfile& profile) const
	{
		const auto outsideQueue = [](QuestKind kind) {
			return kind == QuestKind::Group || kind == QuestKind::Dungeon || kind == QuestKind::Raid
				|| kind == QuestKind::Periodic || kind == QuestKind::Event;
		};
		if (outsideQueue(def.kind))
			return false;
		bool before = true; // quête placée avant `def` dans le fichier
		for (const QuestDefinition& other : m_definitions)
		{
			if (other.questId == def.questId)
			{
				before = false;
				continue;
			}
			if (other.giverId != def.giverId || outsideQueue(other.kind))
				continue;
			const size_t index = FindQuestStateIndex(states, other.questId);
			if (index == std::string::npos)
				continue;
			const QuestState& state = states[index];
			if (state.status == QuestStatus::Active || state.status == QuestStatus::ReadyToTurnIn)
				return true;
			if (before && state.status == QuestStatus::Offered && state.completionCount == 0u
				&& CheckQuestEligibility(other, profile) == QuestEligibility::Ok)
				return true;
		}
		return false;
	}

	bool QuestRuntime::IsBlockedByExclusion(const std::vector<QuestState>& states, const QuestDefinition& def) const
	{
		// (a) Sens direct : une quête que `def` exclut explicitement est engagée.
		for (const std::string& excludedQuestId : def.excludedQuestIds)
		{
			if (IsQuestEngaged(states, excludedQuestId))
			{
				return true;
			}
		}

		// (b) Sens symétrique : une AUTRE définition qui exclut `def` est engagée.
		// L'exclusion déclarée d'un seul côté bloque bien les deux quêtes.
		for (const QuestDefinition& other : m_definitions)
		{
			if (other.questId == def.questId)
			{
				continue;
			}

			for (const std::string& otherExcludedQuestId : other.excludedQuestIds)
			{
				if (otherExcludedQuestId == def.questId && IsQuestEngaged(states, other.questId))
				{
					return true;
				}
			}
		}

		return false;
	}

	bool QuestRuntime::LoadDefinitions()
	{
		m_definitions.clear();

		const std::string jsonText = engine::platform::FileSystem::ReadAllTextContent(m_config, m_questDefinitionsRelativePath);
		if (jsonText.empty())
		{
			LOG_ERROR(Net, "[QuestRuntime] Definition load FAILED: empty or missing file (path={})", m_questDefinitionsRelativePath);
			return false;
		}

		JsonValue root;
		std::string parseError;
		JsonParser parser(jsonText);
		if (!parser.Parse(root, parseError))
		{
			LOG_ERROR(Net, "[QuestRuntime] Definition load FAILED: parse error '{}' (path={})", parseError, m_questDefinitionsRelativePath);
			return false;
		}

		const JsonValue* questsValue = FindObjectMember(root, "quests");
		if (questsValue == nullptr || questsValue->type != JsonType::Array)
		{
			LOG_ERROR(Net, "[QuestRuntime] Definition load FAILED: root.quests must be an array");
			return false;
		}

		std::unordered_set<std::string> questIds;
		for (size_t questIndex = 0; questIndex < questsValue->arrayValue.size(); ++questIndex)
		{
			const JsonValue& questValue = questsValue->arrayValue[questIndex];
			if (questValue.type != JsonType::Object)
			{
				LOG_ERROR(Net, "[QuestRuntime] Definition load FAILED: quests[{}] must be an object", questIndex);
				m_definitions.clear();
				return false;
			}

			const JsonValue* idValue = FindObjectMember(questValue, "id");
			const JsonValue* stepsValue = FindObjectMember(questValue, "steps");
			if (idValue == nullptr || idValue->type != JsonType::String || idValue->stringValue.empty())
			{
				LOG_ERROR(Net, "[QuestRuntime] Definition load FAILED: quests[{}].id must be a non-empty string", questIndex);
				m_definitions.clear();
				return false;
			}
			if (stepsValue == nullptr || stepsValue->type != JsonType::Array || stepsValue->arrayValue.empty())
			{
				LOG_ERROR(Net, "[QuestRuntime] Definition load FAILED: quest '{}' must define at least one step", idValue->stringValue);
				m_definitions.clear();
				return false;
			}
			if (!questIds.emplace(idValue->stringValue).second)
			{
				LOG_ERROR(Net, "[QuestRuntime] Definition load FAILED: duplicate quest id '{}'", idValue->stringValue);
				m_definitions.clear();
				return false;
			}

			QuestDefinition definition{};
			definition.questId = idValue->stringValue;

			const JsonValue* giverValue  = FindObjectMember(questValue, "giver");
			const JsonValue* turnInValue = FindObjectMember(questValue, "turnIn");
			if (giverValue == nullptr || giverValue->type != JsonType::String || giverValue->stringValue.empty())
			{
				LOG_ERROR(Net, "[QuestRuntime] Definition load FAILED: quest '{}'.giver must be a non-empty string", definition.questId);
				m_definitions.clear();
				return false;
			}
			if (turnInValue == nullptr || turnInValue->type != JsonType::String || turnInValue->stringValue.empty())
			{
				LOG_ERROR(Net, "[QuestRuntime] Definition load FAILED: quest '{}'.turnIn must be a non-empty string", definition.questId);
				m_definitions.clear();
				return false;
			}
			definition.giverId  = giverValue->stringValue;
			definition.turnInId = turnInValue->stringValue;

			if (const JsonValue* prereqsValue = FindObjectMember(questValue, "prereqs");
				prereqsValue != nullptr)
			{
				if (prereqsValue->type != JsonType::Array)
				{
					LOG_ERROR(Net, "[QuestRuntime] Definition load FAILED: quest '{}'.prereqs must be an array", definition.questId);
					m_definitions.clear();
					return false;
				}

				for (size_t prereqIndex = 0; prereqIndex < prereqsValue->arrayValue.size(); ++prereqIndex)
				{
					const JsonValue& prereqValue = prereqsValue->arrayValue[prereqIndex];
					if (prereqValue.type != JsonType::String || prereqValue.stringValue.empty())
					{
						LOG_ERROR(Net, "[QuestRuntime] Definition load FAILED: quest '{}'.prereqs[{}] must be a non-empty string",
							definition.questId,
							prereqIndex);
						m_definitions.clear();
						return false;
					}

					definition.prerequisiteQuestIds.push_back(prereqValue.stringValue);
				}
			}

			// EXT-1 — champ optionnel "excludes" (miroir exact de "prereqs").
			// Absent = OK (rétro-compatible : aucune exclusion déclarée).
			if (const JsonValue* excludesValue = FindObjectMember(questValue, "excludes");
				excludesValue != nullptr)
			{
				if (excludesValue->type != JsonType::Array)
				{
					LOG_ERROR(Net, "[QuestRuntime] Definition load FAILED: quest '{}'.excludes must be an array", definition.questId);
					m_definitions.clear();
					return false;
				}

				for (size_t excludeIndex = 0; excludeIndex < excludesValue->arrayValue.size(); ++excludeIndex)
				{
					const JsonValue& excludeValue = excludesValue->arrayValue[excludeIndex];
					if (excludeValue.type != JsonType::String || excludeValue.stringValue.empty())
					{
						LOG_ERROR(Net, "[QuestRuntime] Definition load FAILED: quest '{}'.excludes[{}] must be a non-empty string",
							definition.questId,
							excludeIndex);
						m_definitions.clear();
						return false;
					}

					definition.excludedQuestIds.push_back(excludeValue.stringValue);
				}
			}

			for (size_t stepIndex = 0; stepIndex < stepsValue->arrayValue.size(); ++stepIndex)
			{
				const JsonValue& stepValue = stepsValue->arrayValue[stepIndex];
				if (stepValue.type != JsonType::Object)
				{
					LOG_ERROR(Net, "[QuestRuntime] Definition load FAILED: quest '{}'.steps[{}] must be an object",
						definition.questId,
						stepIndex);
					m_definitions.clear();
					return false;
				}

				const JsonValue* typeValue = FindObjectMember(stepValue, "type");
				const JsonValue* targetValue = FindObjectMember(stepValue, "target");
				const JsonValue* requiredCountValue = FindObjectMember(stepValue, "requiredCount");
				if (typeValue == nullptr || typeValue->type != JsonType::String)
				{
					LOG_ERROR(Net, "[QuestRuntime] Definition load FAILED: quest '{}'.steps[{}].type must be a string",
						definition.questId,
						stepIndex);
					m_definitions.clear();
					return false;
				}
				if (targetValue == nullptr || targetValue->type != JsonType::String || targetValue->stringValue.empty())
				{
					LOG_ERROR(Net, "[QuestRuntime] Definition load FAILED: quest '{}'.steps[{}].target must be a non-empty string",
						definition.questId,
						stepIndex);
					m_definitions.clear();
					return false;
				}

				QuestStepDefinition step{};
				if (!TryParseQuestStepType(typeValue->stringValue, step.type))
				{
					LOG_ERROR(Net, "[QuestRuntime] Definition load FAILED: quest '{}'.steps[{}].type '{}' is invalid",
						definition.questId,
						stepIndex,
						typeValue->stringValue);
					m_definitions.clear();
					return false;
				}

				step.targetId = targetValue->stringValue;
				step.requiredCount = 1;
				if (requiredCountValue != nullptr)
				{
					if (!TryGetUint(*requiredCountValue, step.requiredCount) || step.requiredCount == 0)
					{
						LOG_ERROR(Net, "[QuestRuntime] Definition load FAILED: quest '{}'.steps[{}].requiredCount must be a positive integer",
							definition.questId,
							stepIndex);
						m_definitions.clear();
						return false;
					}
				}

				// Lot 3 — champs propres aux nouveaux objectifs.
				auto FailStep = [&](const char* why) {
					LOG_ERROR(Net, "[QuestRuntime] Definition load FAILED: quest '{}'.steps[{}] {}",
						definition.questId, stepIndex, why);
					m_definitions.clear();
					return false;
				};
				if (const JsonValue* itemValue = FindObjectMember(stepValue, "item"); itemValue != nullptr)
				{
					if (!TryGetUint(*itemValue, step.itemId))
					{
						return FailStep("item must be a non-negative integer");
					}
				}
				if (step.type == QuestStepType::Deliver && step.itemId == 0)
				{
					return FailStep("deliver needs a positive 'item'");
				}
				// Lot 3 bis — zone gardée d'une infiltration.
				if (const JsonValue* zoneValue = FindObjectMember(stepValue, "alertZone"); zoneValue != nullptr)
				{
					if (zoneValue->type != JsonType::String)
					{
						return FailStep("alertZone must be a string");
					}
					step.alertZone = zoneValue->stringValue;
				}
				if (step.type == QuestStepType::Infiltrate && step.alertZone.empty())
				{
					return FailStep("infiltrate needs a non-empty 'alertZone'");
				}
				if (const JsonValue* intervalValue = FindObjectMember(stepValue, "waveIntervalSeconds"); intervalValue != nullptr)
				{
					if (!TryGetUint(*intervalValue, step.waveIntervalSeconds) || step.waveIntervalSeconds == 0)
					{
						return FailStep("waveIntervalSeconds must be a positive integer");
					}
				}
				if (const JsonValue* wavesValue = FindObjectMember(stepValue, "waves"); wavesValue != nullptr)
				{
					if (wavesValue->type != JsonType::Array)
					{
						return FailStep("waves must be an array");
					}
					for (const JsonValue& waveValue : wavesValue->arrayValue)
					{
						QuestDefenseWave wave{};
						const JsonValue* archetypeValue = waveValue.type == JsonType::Object ? FindObjectMember(waveValue, "archetype") : nullptr;
						const JsonValue* countValue = waveValue.type == JsonType::Object ? FindObjectMember(waveValue, "count") : nullptr;
						if (archetypeValue == nullptr || !TryGetUint(*archetypeValue, wave.archetypeId) || wave.archetypeId == 0
							|| (countValue != nullptr && (!TryGetUint(*countValue, wave.count) || wave.count == 0)))
						{
							return FailStep("waves[] needs a positive 'archetype' and, if present, a positive 'count'");
						}
						step.waves.push_back(wave);
					}
				}
				if (step.type == QuestStepType::Defend && step.waves.empty())
				{
					return FailStep("defend needs at least one wave");
				}
				if ((step.type == QuestStepType::Explore || step.type == QuestStepType::Survive
						|| step.type == QuestStepType::Defend)
					&& step.targetId.rfind("spot:", 0) != 0)
				{
					return FailStep("explore / survive / defend target must be 'spot:<id>'");
				}
				// Une défense est un tout : une seule réussite, quel que soit requiredCount.
				if (step.type == QuestStepType::Defend)
				{
					step.requiredCount = 1;
				}

				definition.steps.push_back(std::move(step));
			}

			if (const JsonValue* rewardsValue = FindObjectMember(questValue, "rewards");
				rewardsValue != nullptr)
			{
				if (rewardsValue->type != JsonType::Object)
				{
					LOG_ERROR(Net, "[QuestRuntime] Definition load FAILED: quest '{}'.rewards must be an object", definition.questId);
					m_definitions.clear();
					return false;
				}

				if (const JsonValue* xpValue = FindObjectMember(*rewardsValue, "xp"); xpValue != nullptr)
				{
					if (!TryGetUint(*xpValue, definition.rewards.experience))
					{
						LOG_ERROR(Net, "[QuestRuntime] Definition load FAILED: quest '{}'.rewards.xp must be a non-negative integer",
							definition.questId);
						m_definitions.clear();
						return false;
					}
				}

				if (const JsonValue* goldValue = FindObjectMember(*rewardsValue, "gold"); goldValue != nullptr)
				{
					if (!TryGetUint(*goldValue, definition.rewards.gold))
					{
						LOG_ERROR(Net, "[QuestRuntime] Definition load FAILED: quest '{}'.rewards.gold must be a non-negative integer",
							definition.questId);
						m_definitions.clear();
						return false;
					}
				}

				if (const JsonValue* itemsValue = FindObjectMember(*rewardsValue, "items"); itemsValue != nullptr)
				{
					if (itemsValue->type != JsonType::Array)
					{
						LOG_ERROR(Net, "[QuestRuntime] Definition load FAILED: quest '{}'.rewards.items must be an array",
							definition.questId);
						m_definitions.clear();
						return false;
					}

					for (size_t itemIndex = 0; itemIndex < itemsValue->arrayValue.size(); ++itemIndex)
					{
						const JsonValue& itemValue = itemsValue->arrayValue[itemIndex];
						if (itemValue.type != JsonType::Object)
						{
							LOG_ERROR(Net, "[QuestRuntime] Definition load FAILED: quest '{}'.rewards.items[{}] must be an object",
								definition.questId,
								itemIndex);
							m_definitions.clear();
							return false;
						}

						const JsonValue* itemIdValue = FindObjectMember(itemValue, "itemId");
						const JsonValue* quantityValue = FindObjectMember(itemValue, "quantity");
						ItemStack item{};
						if (itemIdValue == nullptr || quantityValue == nullptr
							|| !TryGetUint(*itemIdValue, item.itemId)
							|| !TryGetUint(*quantityValue, item.quantity)
							|| item.itemId == 0
							|| item.quantity == 0)
						{
							LOG_ERROR(Net, "[QuestRuntime] Definition load FAILED: quest '{}'.rewards.items[{}] must define positive itemId and quantity",
								definition.questId,
								itemIndex);
							m_definitions.clear();
							return false;
						}

						definition.rewards.items.push_back(item);
					}
				}
			}

			// EXT-2 — champs optionnels "repeat"/"cooldownHours"/"autoComplete"
			// (rétro-compatibles : absents → None/0/false, comme les définitions
			// existantes de quest_definitions.json).
			if (const JsonValue* repeatValue = FindObjectMember(questValue, "repeat");
				repeatValue != nullptr)
			{
				if (repeatValue->type != JsonType::String
					|| !ParseRepeatMode(repeatValue->stringValue, definition.repeatMode))
				{
					LOG_ERROR(Net, "[QuestRuntime] Definition load FAILED: quest '{}'.repeat must be one of none/repeatable/daily/weekly/cooldown",
						definition.questId);
					m_definitions.clear();
					return false;
				}
			}

			if (const JsonValue* cooldownValue = FindObjectMember(questValue, "cooldownHours");
				cooldownValue != nullptr)
			{
				if (!TryGetUint(*cooldownValue, definition.cooldownHours))
				{
					LOG_ERROR(Net, "[QuestRuntime] Definition load FAILED: quest '{}'.cooldownHours must be a non-negative integer",
						definition.questId);
					m_definitions.clear();
					return false;
				}
			}

			// En mode Cooldown, cooldownHours doit être strictement positif (sinon la
			// quête serait immédiatement re-réalisable, ce qui contredit l'intention).
			if (definition.repeatMode == QuestRepeatMode::Cooldown && definition.cooldownHours == 0)
			{
				LOG_ERROR(Net, "[QuestRuntime] Definition load FAILED: quest '{}'.cooldownHours must be > 0 when repeat is 'cooldown'",
					definition.questId);
				m_definitions.clear();
				return false;
			}

			if (const JsonValue* autoCompleteValue = FindObjectMember(questValue, "autoComplete");
				autoCompleteValue != nullptr)
			{
				if (autoCompleteValue->type != JsonType::Bool)
				{
					LOG_ERROR(Net, "[QuestRuntime] Definition load FAILED: quest '{}'.autoComplete must be a boolean",
						definition.questId);
					m_definitions.clear();
					return false;
				}
				definition.autoComplete = autoCompleteValue->boolValue;
			}

			// EXT-3 — flag optionnel partyShared (défaut false, absent = rétro-compat).
			if (const JsonValue* partySharedValue = FindObjectMember(questValue, "partyShared");
				partySharedValue != nullptr)
			{
				if (partySharedValue->type != JsonType::Bool)
				{
					LOG_ERROR(Net, "[QuestRuntime] Definition load FAILED: quest '{}'.partyShared must be a boolean",
						definition.questId);
					m_definitions.clear();
					return false;
				}
				definition.partyShared = partySharedValue->boolValue;
			}

			// Lot 3 — type, conditions d'accès, délai, échec à la mort. Tout est facultatif :
			// une définition sans ces clés garde le comportement d'avant.
			auto FailQuestKey = [&](const char* why) {
				LOG_ERROR(Net, "[QuestRuntime] Definition load FAILED: quest '{}' {}", definition.questId, why);
				m_definitions.clear();
				return false;
			};
			if (const JsonValue* kindValue = FindObjectMember(questValue, "kind"); kindValue != nullptr)
			{
				if (kindValue->type != JsonType::String || !ParseQuestKind(kindValue->stringValue, definition.kind))
				{
					return FailQuestKey("kind must be one of secondary|main|group|faction|dungeon|raid|periodic|event");
				}
			}
			if (const JsonValue* factionsValue = FindObjectMember(questValue, "factions"); factionsValue != nullptr)
			{
				if (!TryGetStringArray(*factionsValue, definition.factions))
				{
					return FailQuestKey("factions must be an array of non-empty strings");
				}
			}
			if (const JsonValue* classesValue = FindObjectMember(questValue, "classes"); classesValue != nullptr)
			{
				if (!TryGetStringArray(*classesValue, definition.classes))
				{
					return FailQuestKey("classes must be an array of non-empty strings");
				}
			}
			if (const JsonValue* minLevelValue = FindObjectMember(questValue, "minLevel"); minLevelValue != nullptr)
			{
				if (!TryGetUint(*minLevelValue, definition.minLevel))
				{
					return FailQuestKey("minLevel must be a non-negative integer");
				}
			}
			if (const JsonValue* maxLevelValue = FindObjectMember(questValue, "maxLevel"); maxLevelValue != nullptr)
			{
				if (!TryGetUint(*maxLevelValue, definition.maxLevel))
				{
					return FailQuestKey("maxLevel must be a non-negative integer");
				}
			}
			if (definition.maxLevel != 0 && definition.maxLevel < definition.minLevel)
			{
				return FailQuestKey("maxLevel must not be below minLevel");
			}
			// Conditions lunaires (12/12/2026) — clé `lunarPhases` : entiers 0..7, sans doublon.
			if (const JsonValue* lunarValue = FindObjectMember(questValue, "lunarPhases"); lunarValue != nullptr)
			{
				if (lunarValue->type != JsonType::Array)
				{
					return FailQuestKey("lunarPhases must be an array of integers 0..7");
				}
				for (const JsonValue& item : lunarValue->arrayValue)
				{
					uint32_t phase = 0;
					if (!TryGetUint(item, phase) || phase > 7u)
					{
						return FailQuestKey("lunarPhases must be an array of integers 0..7");
					}
					if (std::find(definition.lunarPhases.begin(), definition.lunarPhases.end(),
						static_cast<uint8_t>(phase)) != definition.lunarPhases.end())
					{
						return FailQuestKey("lunarPhases must not repeat a phase");
					}
					definition.lunarPhases.push_back(static_cast<uint8_t>(phase));
				}
			}
			if (const JsonValue* limitValue = FindObjectMember(questValue, "timeLimitSeconds"); limitValue != nullptr)
			{
				if (!TryGetUint(*limitValue, definition.timeLimitSeconds))
				{
					return FailQuestKey("timeLimitSeconds must be a non-negative integer");
				}
			}
			// Lot 3 bis — nouvelle tentative après un échec.
			if (const JsonValue* retryValue = FindObjectMember(questValue, "retrySeconds"); retryValue != nullptr)
			{
				if (!TryGetUint(*retryValue, definition.retrySeconds))
				{
					return FailQuestKey("retrySeconds must be a non-negative integer");
				}
			}
			if (const JsonValue* deathValue = FindObjectMember(questValue, "failOnDeath"); deathValue != nullptr)
			{
				if (deathValue->type != JsonType::Bool)
				{
					return FailQuestKey("failOnDeath must be a boolean");
				}
				definition.failOnDeath = deathValue->boolValue;
			}

			LOG_INFO(Net, "[QuestRuntime] Loaded quest definition (quest_id={}, prereqs={}, steps={}, reward_items={})",
				definition.questId,
				definition.prerequisiteQuestIds.size(),
				definition.steps.size(),
				definition.rewards.items.size());
			m_definitions.push_back(std::move(definition));
		}

		if (m_definitions.empty())
		{
			LOG_ERROR(Net, "[QuestRuntime] Definition load FAILED: no quests found (path={})", m_questDefinitionsRelativePath);
			return false;
		}

		for (const QuestDefinition& definition : m_definitions)
		{
			for (const std::string& prerequisiteQuestId : definition.prerequisiteQuestIds)
			{
				if (!questIds.contains(prerequisiteQuestId))
				{
					LOG_ERROR(Net, "[QuestRuntime] Definition load FAILED: quest '{}' references missing prerequisite '{}'",
						definition.questId,
						prerequisiteQuestId);
					m_definitions.clear();
					return false;
				}
			}
		}

		LOG_INFO(Net, "[QuestRuntime] Definition load OK (path={}, quests={})", m_questDefinitionsRelativePath, m_definitions.size());
		return true;
	}
}
