#include "src/client/quest/QuestUi.h"

#include "src/shared/core/Log.h"
#include "src/shared/platform/FileSystem.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace engine::client
{
	void WorldToRadarUv(float px, float pz, float playerX, float playerZ, float radiusM,
		float& outU, float& outV, bool& outOffRadar)
	{
		if (radiusM <= 0.0f)
		{
			outU = 0.5f;
			outV = 0.5f;
			outOffRadar = true;
			return;
		}

		const float dx = px - playerX;
		const float dz = pz - playerZ;
		outU = 0.5f + dx / (2.0f * radiusM);
		outV = 0.5f + dz / (2.0f * radiusM);

		const float dist = std::sqrt(dx * dx + dz * dz);
		outOffRadar = dist > radiusM;

		if (outOffRadar)
		{
			// FIX.23 — le radar est un DISQUE : une cible hors rayon est posée sur le bord du
			// cercle, dans sa direction (l'ancien bornage au carré [0,1] la plaçait dans les
			// coins, hors du disque, pour une cible en diagonale).
			const float k = radiusM / dist;
			outU = 0.5f + (dx * k) / (2.0f * radiusM);
			outV = 0.5f + (dz * k) / (2.0f * radiusM);
		}
	}

	bool ShouldShowQuestInJournal(uint8_t status)
	{
		// Journal = uniquement les quêtes acceptées et en cours : Active (2) et
		// ReadyToTurnIn (3). Offered (1)/Locked (0)/Completed (4) exclus (cf. doc h).
		return status == 2u || status == 3u;
	}

	const char* QuestKindLabel(uint8_t kind)
	{
		switch (kind)
		{
		case 1: return "Quête principale";
		case 2: return "Quête de groupe";
		case 3: return "Quête de faction";
		case 4: return "Quête de donjon";
		case 5: return "Quête de raid";
		case 6: return "Quête périodique";
		case 7: return "Événement";
		default: return "";
		}
	}

	bool IsQuestOutsideGiverQueue(uint8_t kind)
	{
		return kind == 2u || kind >= 4u; // groupe ; donjon, raid, périodique, évènement
	}

	const char* QuestEligibilityReason(uint8_t eligibility)
	{
		switch (eligibility)
		{
		case 0: return "";
		case 1: return "réservée à une autre faction";
		case 2: return "réservée à une autre classe";
		case 3: return "niveau trop bas";
		case 4: return "niveau trop élevé";
		case 5: return "pas à cette phase de la lune"; // 12/12/2026 — conditions lunaires
		case 6: return "terminez d'abord la précédente"; // QST-20 : une quête à la fois par PNJ
		default: return "conditions non remplies";
		}
	}

	uint32_t QuestSecondsLeft(uint32_t remainingSeconds, uint64_t stampMs, uint64_t nowMs)
	{
		if (remainingSeconds == 0u)
			return 0u;
		const uint64_t elapsedS = nowMs > stampMs ? (nowMs - stampMs) / 1000ULL : 0ULL;
		return elapsedS >= remainingSeconds ? 0u : remainingSeconds - static_cast<uint32_t>(elapsedS);
	}

	std::string FormatQuestCountdown(uint32_t seconds)
	{
		const uint32_t s = seconds % 60u;
		return std::to_string(seconds / 60u) + (s < 10u ? ":0" : ":") + std::to_string(s);
	}

	bool IsQuestAbandonable(uint8_t status)
	{
		return status == 2u || status == 3u;
	}

	int ClampZoomIndex(int index)
	{
		if (index < 0)
			return 0;
		if (index >= kMinimapZoomLevelCount)
			return kMinimapZoomLevelCount - 1;
		return index;
	}

	int StepZoomIndex(int index, int wheelDelta)
	{
		// Molette vers le haut (wheelDelta > 0) = zoom IN = rayon plus petit =
		// index décroît (même convention que le zoom caméra).
		return ClampZoomIndex(index - wheelDelta);
	}

	float RadiusForZoomIndex(int index)
	{
		return kMinimapZoomLevelsM[ClampZoomIndex(index)];
	}

	RadarScreenRect ComputeRadarScreenRect(const engine::core::Config& cfg,
		float displayW, float displayH)
	{
		(void)displayH;
		RadarScreenRect rect{};
		rect.enabled = cfg.GetBool("client.quest.minimap.enabled", true);
		const float sizePx = static_cast<float>(cfg.GetInt("client.quest.minimap.size_px", 200));
		if (!rect.enabled || sizePx <= 0.0f)
		{
			rect.enabled = false;
			return rect;
		}
		// Ancrage IDENTIQUE à QuestImGuiRenderer::RenderMinimap : coin haut-droit,
		// sous le HUD météo + la boussole (marge 16 + dégagement haut 116 + 8 px).
		// Ces constantes DOIVENT rester synchronisées avec RenderMinimap (qui utilise
		// désormais ce même helper) sous peine de dérive géométrie rendu/hit-test.
		constexpr float kMargin = 16.0f;
		constexpr float kTopHudClearancePx = 116.0f;
		rect.size = sizePx;
		rect.x0 = displayW - sizePx - kMargin;
		rect.y0 = kMargin + kTopHudClearancePx + 8.0f;
		return rect;
	}

	InstanceTrackerAnchor ComputeInstanceTrackerAnchor(const RadarScreenRect& radar, float displayW,
		bool trackerVisible, float trackerW, float trackerH)
	{
		// Mêmes constantes que QuestImGuiRenderer::RenderTracker : marge droite 16 px, sous le
		// radar + 12 px ; radar désactivé : sous le bandeau météo (16 + 70 px).
		constexpr float kMargin = 16.0f;
		constexpr float kWeatherHudHeightPx = 70.0f;
		constexpr float kGapPx = 8.0f;
		constexpr float kDefaultWidthPx = 260.0f;
		InstanceTrackerAnchor a{};
		a.width = trackerW > 1.0f ? trackerW : kDefaultWidthPx;
		a.x = displayW - kMargin - a.width;
		const float radarBottom = radar.enabled ? (radar.y0 + radar.size) : (kMargin + kWeatherHudHeightPx);
		a.y = radarBottom + 12.0f + (trackerVisible ? trackerH + kGapPx : 0.0f);
		return a;
	}

	StealthGaugeView ComputeStealthGaugeView(uint8_t level, uint8_t state, uint8_t secondsToAlarm)
	{
		StealthGaugeView view{};
		const float fill = static_cast<float>(level > 100u ? 100u : level) / 100.0f;
		switch (state)
		{
		case 1: // Watched : un garde voit le joueur, la jauge monte
			view.visible = level > 0u;
			view.fill = fill;
			view.tone = 0;
			view.text = "Un garde vous regarde";
			break;
		case 2: // Spotted : repéré, le garde va donner l'alarme
			view.visible = true;
			view.fill = 1.0f;
			view.tone = 1;
			view.text = "Repéré ! Alarme dans " + std::to_string(secondsToAlarm) + " s";
			break;
		case 3: // General : alerte générale
			view.visible = true;
			view.fill = 1.0f;
			view.tone = 2;
			view.text = "Alarme donnée";
			break;
		default: // Hidden ou état inconnu
			break;
		}
		return view;
	}

	ScreenPoint RadarZoomTickPos(const RadarScreenRect& rect, int tickIndex)
	{
		const int k = ClampZoomIndex(tickIndex);
		const float cx = rect.x0 + rect.size * 0.5f;
		const float cy = rect.y0 + rect.size * 0.5f;
		const float rArc = rect.size * 0.5f + 6.0f; // juste à l'extérieur de la bordure
		constexpr float kDegToRad = 3.14159265f / 180.0f;
		// 150° (haut-gauche) -> 30° (haut-droite), 30° entre chaque repère. Repère
		// écran : y vers le bas, donc +sin(theta) monte (d'où le -sin sur y).
		const float theta = (150.0f - 30.0f * static_cast<float>(k)) * kDegToRad;
		ScreenPoint p;
		p.x = cx + rArc * std::cos(theta);
		p.y = cy - rArc * std::sin(theta);
		return p;
	}

	bool IsPointOverRadar(const RadarScreenRect& rect, float x, float y)
	{
		if (!rect.enabled || rect.size <= 0.0f)
			return false;
		const float r = rect.size * 0.5f;
		const float dx = x - (rect.x0 + r);
		const float dy = y - (rect.y0 + r);
		const float reach = r + 30.0f; // anneau de la glissière (R + 6) et libellé du cran
		return (dx * dx + dy * dy) <= reach * reach;
	}

	int RadarZoomTickFromPoint(const RadarScreenRect& rect, float x, float y)
	{
		if (!rect.enabled || rect.size <= 0.0f)
			return -1;
		const float r = rect.size * 0.5f;
		const float dx = x - (rect.x0 + r);
		const float dy = (rect.y0 + r) - y; // repère mathématique : y vers le haut
		const float dist = std::sqrt(dx * dx + dy * dy);
		if (dist < r - 10.0f || dist > r + 30.0f)
			return -1;
		constexpr float kRadToDeg = 180.0f / 3.14159265f;
		const float deg = std::atan2(dy, dx) * kRadToDeg;
		if (deg < 15.0f || deg > 165.0f)
			return -1;
		// Crans à 150° (0), 120°, 90°, 60°, 30° (4).
		const int k = static_cast<int>(std::lround((150.0f - deg) / 30.0f));
		return ClampZoomIndex(k);
	}

	namespace
	{
		/// Trim spaces and tabs from both ends of one text view.
		std::string_view Trim(std::string_view value)
		{
			size_t begin = 0;
			size_t end = value.size();
			while (begin < end && (value[begin] == ' ' || value[begin] == '\t' || value[begin] == '\r'))
			{
				++begin;
			}
			while (end > begin && (value[end - 1] == ' ' || value[end - 1] == '\t' || value[end - 1] == '\r'))
			{
				--end;
			}
			return value.substr(begin, end - begin);
		}

		/// Split one line into at most three `|` separated columns.
		std::array<std::string_view, 3> SplitColumns(std::string_view line, size_t& outCount)
		{
			std::array<std::string_view, 3> columns{};
			outCount = 0;
			size_t start = 0;
			while (start <= line.size() && outCount < columns.size())
			{
				const size_t separator = line.find('|', start);
				if (separator == std::string_view::npos)
				{
					columns[outCount++] = line.substr(start);
					break;
				}

				columns[outCount++] = line.substr(start, separator - start);
				start = separator + 1;
			}
			return columns;
		}
	}

	QuestUiPresenter::~QuestUiPresenter()
	{
		Shutdown();
	}

	bool QuestUiPresenter::Init(const engine::core::Config& config)
	{
		if (m_initialized)
		{
			LOG_WARN(Core, "[QuestUiPresenter] Init ignored: already initialized");
			return true;
		}

		m_relativeZoneMetadataPath = config.GetString("ui.minimap_zones_path", "ui/minimap_zones.txt");
		if (!LoadZoneMetadata(config))
		{
			LOG_ERROR(Core, "[QuestUiPresenter] Init FAILED: minimap metadata load failed ({})", m_relativeZoneMetadataPath);
			return false;
		}

		m_initialized = true;
		RebuildLayout();
		RebuildDebugText();
		LOG_INFO(Core, "[QuestUiPresenter] Init OK (zones={}, path={})", m_zoneMetadata.size(), m_relativeZoneMetadataPath);
		return true;
	}

	void QuestUiPresenter::Shutdown()
	{
		if (!m_initialized)
		{
			return;
		}

		m_initialized = false;
		m_state = {};
		m_lastModel = {};
		m_zoneMetadata.clear();
		m_selectedQuestId.clear();
		m_viewportWidth = 0;
		m_viewportHeight = 0;
		m_relativeZoneMetadataPath.clear();
		LOG_INFO(Core, "[QuestUiPresenter] Destroyed");
	}

	bool QuestUiPresenter::SetViewportSize(uint32_t width, uint32_t height)
	{
		if (!m_initialized)
		{
			LOG_ERROR(Core, "[QuestUiPresenter] SetViewportSize FAILED: presenter not initialized");
			return false;
		}

		if (width == 0 || height == 0)
		{
			LOG_WARN(Core, "[QuestUiPresenter] SetViewportSize FAILED: invalid viewport {}x{}", width, height);
			return false;
		}

		m_viewportWidth = width;
		m_viewportHeight = height;
		RebuildLayout();
		RebuildDebugText();
		LOG_INFO(Core, "[QuestUiPresenter] Viewport updated ({}x{})", width, height);
		return true;
	}

	bool QuestUiPresenter::ApplyModel(const UIModel& model, uint32_t changeMask)
	{
		if (!m_initialized)
		{
			LOG_ERROR(Core, "[QuestUiPresenter] ApplyModel FAILED: presenter not initialized");
			return false;
		}

		if (!m_state.layoutValid)
		{
			LOG_WARN(Core, "[QuestUiPresenter] ApplyModel using fallback layout: viewport not set");
			RebuildLayout();
		}

		m_lastModel = model;
		RebuildJournal(model);
		RebuildTracker(model);
		RebuildMinimap(model);
		RebuildDebugText();
		LOG_DEBUG(Core, "[QuestUiPresenter] Model applied (change_mask={}, quests={}, zone={})",
			changeMask,
			model.quests.size(),
			model.playerStats.zoneId);
		return true;
	}

	void QuestUiPresenter::UpdatePlayerWorldPosition(float worldX, float worldZ)
	{
		if (!m_initialized)
		{
			return;
		}
		// Seuil anti-rebuild (~5 cm) : joueur immobile -> pas de reconstruction du
		// radar chaque frame. Les POI de mobs restent par ailleurs rafraîchis par
		// ApplyModel (snapshots réseau), donc rien n'est figé à l'arrêt.
		constexpr float kMinDeltaM = 0.05f;
		if (m_hasLivePlayerPos)
		{
			const float dx = worldX - m_livePlayerX;
			const float dz = worldZ - m_livePlayerZ;
			if ((dx * dx + dz * dz) < (kMinDeltaM * kMinDeltaM))
			{
				return;
			}
		}
		m_livePlayerX = worldX;
		m_livePlayerZ = worldZ;
		m_hasLivePlayerPos = true;
		// Seul le radar dépend de la position ; le journal et le tracker n'en
		// dépendent pas. On reconstruit donc uniquement la minimap depuis le
		// dernier modèle réseau connu (mobs/quêtes courants).
		RebuildMinimap(m_lastModel);
	}

	bool QuestUiPresenter::SelectQuest(std::string_view questId)
	{
		if (!m_initialized)
		{
			LOG_ERROR(Core, "[QuestUiPresenter] SelectQuest FAILED: presenter not initialized");
			return false;
		}

		m_selectedQuestId = std::string(questId);
		RebuildJournal(m_lastModel);
		RebuildTracker(m_lastModel);
		RebuildMinimap(m_lastModel);
		RebuildDebugText();
		LOG_INFO(Core, "[QuestUiPresenter] Quest selected ({})", m_selectedQuestId);
		return true;
	}

	bool QuestUiPresenter::LoadZoneMetadata(const engine::core::Config& config)
	{
		const std::string text = engine::platform::FileSystem::ReadAllTextContent(config, m_relativeZoneMetadataPath);
		if (text.empty())
		{
			LOG_ERROR(Core, "[QuestUiPresenter] Zone metadata load FAILED: empty or missing file {}", m_relativeZoneMetadataPath);
			return false;
		}

		m_zoneMetadata.clear();
		size_t lineStart = 0;
		while (lineStart <= text.size())
		{
			const size_t lineEnd = text.find('\n', lineStart);
			const std::string_view rawLine = (lineEnd == std::string::npos)
				? std::string_view(text).substr(lineStart)
				: std::string_view(text).substr(lineStart, lineEnd - lineStart);
			const std::string_view line = Trim(rawLine);
			if (!line.empty() && !line.starts_with('#'))
			{
				MinimapZoneMetadata metadata{};
				if (ParseZoneMetadataLine(line, metadata))
				{
					m_zoneMetadata.push_back(std::move(metadata));
				}
				else
				{
					LOG_WARN(Core, "[QuestUiPresenter] Zone metadata line ignored: {}", std::string(line));
				}
			}

			if (lineEnd == std::string::npos)
			{
				break;
			}
			lineStart = lineEnd + 1;
		}

		if (m_zoneMetadata.empty())
		{
			LOG_ERROR(Core, "[QuestUiPresenter] Zone metadata load FAILED: no valid entries ({})", m_relativeZoneMetadataPath);
			return false;
		}

		LOG_INFO(Core, "[QuestUiPresenter] Zone metadata loaded (entries={}, path={})", m_zoneMetadata.size(), m_relativeZoneMetadataPath);
		return true;
	}

	bool QuestUiPresenter::ParseZoneMetadataLine(std::string_view line, MinimapZoneMetadata& outMetadata) const
	{
		size_t columnCount = 0;
		const std::array<std::string_view, 3> columns = SplitColumns(line, columnCount);
		if (columnCount != 3)
		{
			return false;
		}

		const std::string_view zoneIdView = Trim(columns[0]);
		if (zoneIdView.empty())
		{
			return false;
		}

		uint32_t zoneId = 0;
		for (const char character : zoneIdView)
		{
			if (character < '0' || character > '9')
			{
				return false;
			}
			zoneId = (zoneId * 10u) + static_cast<uint32_t>(character - '0');
		}

		const std::string_view sizeView = Trim(columns[2]);
		if (sizeView.empty())
		{
			return false;
		}

		float zoneSize = 0.0f;
		for (const char character : sizeView)
		{
			if (character < '0' || character > '9')
			{
				return false;
			}
			zoneSize = (zoneSize * 10.0f) + static_cast<float>(character - '0');
		}

		outMetadata.zoneId = zoneId;
		outMetadata.texturePath = std::string(Trim(columns[1]));
		outMetadata.zoneSizeMeters = zoneSize;
		return !outMetadata.texturePath.empty() && outMetadata.zoneSizeMeters > 0.0f;
	}

	void QuestUiPresenter::RebuildLayout()
	{
		const float viewportWidth = static_cast<float>(m_viewportWidth == 0 ? 1280u : m_viewportWidth);
		const float viewportHeight = static_cast<float>(m_viewportHeight == 0 ? 720u : m_viewportHeight);
		const float margin = std::max(20.0f, viewportWidth * 0.025f);

		const float journalWidth = std::clamp(viewportWidth * 0.28f, 280.0f, 420.0f);
		const float journalHeight = std::clamp(viewportHeight * 0.42f, 260.0f, 360.0f);
		m_state.journalPanelBounds = { margin, margin, journalWidth, journalHeight };

		const float trackerWidth = std::clamp(viewportWidth * 0.24f, 240.0f, 360.0f);
		const float trackerHeight = std::clamp(viewportHeight * 0.20f, 120.0f, 200.0f);
		m_state.trackerBounds = { viewportWidth - margin - trackerWidth, margin, trackerWidth, trackerHeight };

		const float minimapSize = std::clamp(viewportWidth * 0.18f, 180.0f, 260.0f);
		m_state.minimapBounds = { viewportWidth - margin - minimapSize, viewportHeight - margin - minimapSize, minimapSize, minimapSize };
		m_state.layoutValid = true;
	}

	void QuestUiPresenter::RebuildJournal(const UIModel& model)
	{
		m_state.journalEntries.clear();
		m_state.selectedQuestSteps.clear();
		m_state.selectedQuestId.clear();
		m_state.selectedQuestStatus = 0;

		// Si la sélection courante n'est plus une quête acceptée (rendue, abandonnée,
		// ou jamais acceptée), on la réassigne à la première quête acceptée dispo.
		bool selectionStillShown = false;
		for (const UIQuestEntry& quest : model.quests)
		{
			if (ShouldShowQuestInJournal(quest.status) && quest.questId == m_selectedQuestId)
			{
				selectionStillShown = true;
				break;
			}
		}
		if (!selectionStillShown)
		{
			m_selectedQuestId.clear();
			for (const UIQuestEntry& quest : model.quests)
			{
				if (ShouldShowQuestInJournal(quest.status))
				{
					m_selectedQuestId = quest.questId;
					break;
				}
			}
		}

		bool selectedQuestFound = false;
		for (const UIQuestEntry& quest : model.quests)
		{
			// Le journal ne liste QUE les quêtes acceptées (Active/ReadyToTurnIn) ;
			// les quêtes seulement proposées par un PNJ (Offered) ou verrouillées
			// n'y apparaissent pas — elles ne sont visibles que chez le PNJ.
			if (!ShouldShowQuestInJournal(quest.status))
			{
				continue;
			}
			QuestJournalEntryView entry{};
			entry.questId = quest.questId;
			entry.status = quest.status;
			entry.totalSteps = static_cast<uint32_t>(quest.steps.size());
			for (const UIQuestStep& step : quest.steps)
			{
				if (step.requiredCount > 0 && step.currentCount >= step.requiredCount)
				{
					++entry.completedSteps;
				}
			}
			entry.selected = (quest.questId == m_selectedQuestId);
			m_state.journalEntries.push_back(entry);

			if (!entry.selected)
			{
				continue;
			}

			selectedQuestFound = true;
			m_state.selectedQuestId = quest.questId;
			m_state.selectedQuestStatus = quest.status;
			for (const UIQuestStep& step : quest.steps)
			{
				QuestStepView view{};
				view.label = BuildQuestStepLabel(step);
				view.currentCount = step.currentCount;
				view.requiredCount = step.requiredCount;
				view.completed = (step.requiredCount > 0 && step.currentCount >= step.requiredCount);
				m_state.selectedQuestSteps.push_back(std::move(view));
			}
		}

		if (!selectedQuestFound)
		{
			m_selectedQuestId.clear();
		}
	}

	void QuestUiPresenter::RebuildTracker(const UIModel& model)
	{
		m_state.trackerSteps.clear();
		// Retour joueur 2026-07-08 : « je ne peux pas choisir ce qu'affiche le suivi ».
		// Le tracker (comme le radar) ne montre plus QUE la quête SÉLECTIONNÉE dans le
		// Journal (m_selectedQuestId, tenu à jour par RebuildJournal/SelectQuest). Cela
		// donne au joueur un contrôle direct : cliquer une autre quête re-cible le suivi.
		for (const UIQuestEntry& quest : model.quests)
		{
			if (quest.status != 2)
			{
				// 2 == QuestStatus::Active (status wire système B copié par
				// ApplyQuestDelta : Offered=1, Active=2, cf. QuestRuntime.h).
				// Correctif SP3 : l'ancien `!= 1` ne gardait que les Offered.
				continue;
			}
			if (quest.questId != m_selectedQuestId)
			{
				// Seule la quête suivie alimente le tracker (choix du joueur).
				continue;
			}

			for (const UIQuestStep& step : quest.steps)
			{
				QuestStepView view{};
				// Une seule quête suivie : plus besoin du préfixe « questId: » (redondant).
				view.label = BuildQuestStepLabel(step);
				view.currentCount = step.currentCount;
				view.requiredCount = step.requiredCount;
				view.completed = (step.requiredCount > 0 && step.currentCount >= step.requiredCount);
				m_state.trackerSteps.push_back(std::move(view));
			}
			break; // quête suivie trouvée et traitée.
		}
	}

	void QuestUiPresenter::RebuildMinimap(const UIModel& model)
	{
		m_state.minimapZoneId = model.playerStats.zoneId;
		m_state.questPois.clear();
		m_state.playerMarker = {};
		m_state.targetMarker = {};

		const MinimapZoneMetadata* zoneMetadata = FindZoneMetadata(model.playerStats.zoneId);
		m_state.minimapTexturePath = zoneMetadata ? zoneMetadata->texturePath : std::string();
		if (!zoneMetadata)
		{
			// Playtest du 18/12/2026 : 11 479 lignes identiques dans le journal d'une partie de
			// 30 min. Avertissement écrit une seule fois par zone (le cas est sans gravité).
			if (m_warnedMissingMinimapZones.insert(model.playerStats.zoneId).second)
				LOG_WARN(Core, "[QuestUiPresenter] Minimap zone missing metadata (zone_id={}, avertissement unique)", model.playerStats.zoneId);
			// Pas de texture de fond connue, mais le radar SP3 est centré sur
			// le joueur (indépendant de la texture de zone) : on continue.
		}

		// Centre du radar = position CLIENT-AUTORITAIRE du joueur si disponible
		// (poussée par Engine via UpdatePlayerWorldPosition). Le serveur exclut le
		// joueur local de son propre snapshot (AoI self-skip) -> playerStats.position
		// resterait figée au spawn et le radar ne suivrait jamais le joueur.
		const float playerX = m_hasLivePlayerPos ? m_livePlayerX : model.playerStats.positionX;
		const float playerZ = m_hasLivePlayerPos ? m_livePlayerZ : model.playerStats.positionZ;

		// SP3 — radar centré joueur : le joueur est toujours au centre exact.
		m_state.playerMarker.u = 0.5f;
		m_state.playerMarker.v = 0.5f;
		m_state.playerMarker.label = "Player";
		m_state.playerMarker.visible = true;

		// Playtest du 17/12/2026 (soir) : la mini-carte n'affichait que la quête suivie ; elle
		// montre aussi les entités vivantes proches (joueurs, créatures, PNJ), comme un radar.
		m_state.entityDots.clear();
		for (const UIRemoteEntity& entity : model.remoteEntities)
		{
			const bool isPlayer = entity.playerClientId != 0u;
			if (!isPlayer && entity.archetypeId == 0u)
				continue; // sacs de butin, nœuds de récolte
			if ((entity.stateFlags & 1u) != 0u)
				continue; // mort
			MinimapEntityDot dot{};
			bool offRadar = false;
			WorldToRadarUv(entity.positionX, entity.positionZ, playerX, playerZ, m_minimapRadiusM, dot.u, dot.v, offRadar);
			if (offRadar)
				continue;
			dot.kind = isPlayer ? 1u : 2u;
			m_state.entityDots.push_back(dot);
		}

		if (model.targetStats.hasTarget && model.targetStats.hasPosition)
		{
			float u = 0.0f;
			float v = 0.0f;
			bool offRadar = false;
			WorldToRadarUv(model.targetStats.positionX, model.targetStats.positionZ, playerX, playerZ,
				m_minimapRadiusM, u, v, offRadar);
			m_state.targetMarker.u = u;
			m_state.targetMarker.v = v;
			m_state.targetMarker.label = "Target";
			m_state.targetMarker.visible = true;
		}

		// SP3 — marqueurs de POI de quête : positions résolues via la table
		// de POI injectée (\ref m_poiTable), une par targetId d'étape active
		// et non terminée. FIX.23 (12/12/2026) : chaque point porte aussi sa distance et sa
		// direction ; la quête « à rendre » pointe le PNJ de rendu (vert) ; le point le plus
		// proche devient la cible de guidage (\ref QuestUiState::questGuide).
		auto addPoi = [&](float worldX, float worldZ, const std::string& label, uint8_t stepType, bool turnIn)
		{
			MinimapPoiView poi{};
			bool offRadar = false;
			WorldToRadarUv(worldX, worldZ, playerX, playerZ, m_minimapRadiusM, poi.u, poi.v, offRadar);
			const float dx = worldX - playerX;
			const float dz = worldZ - playerZ;
			const float dist = std::sqrt(dx * dx + dz * dz);
			poi.label = label;
			poi.visible = true;
			// SP3 Task 3 — miroir de QuestStepType, consommé par le renderer pour teinter le marqueur.
			poi.stepType = stepType;
			poi.turnIn = turnIn;
			poi.offRadar = offRadar;
			poi.distanceM = dist;
			if (dist > 1e-3f)
			{
				poi.dirU = dx / dist;
				poi.dirV = dz / dist;
			}
			if (!m_state.questGuide.visible || dist < m_state.questGuide.distanceM)
				m_state.questGuide = poi;
			m_state.questPois.push_back(std::move(poi));
		};
		m_state.questGuide = {};

		for (const UIQuestEntry& quest : model.quests)
		{
			// Statuts wire (QuestRuntime.h) : Locked=0, Offered=1, Active=2, ReadyToTurnIn=3,
			// Completed=4. Seule la quête SUIVIE (sélectionnée dans le journal) est pointée,
			// en cours (objectifs) ou à rendre (PNJ de rendu). Choix du joueur.
			if (quest.questId != m_selectedQuestId)
				continue;

			if (quest.status == 3)
			{
				// FIX.23 — quête à rendre : guider vers le PNJ de rendu.
				const std::string turnInId = m_questCatalog ? m_questCatalog->TurnInTarget(quest.questId) : std::string();
				const std::vector<QuestPoiPosition>* positions =
					(!turnInId.empty() && m_poiTable) ? m_poiTable->Positions(turnInId) : nullptr;
				if (positions)
					for (const QuestPoiPosition& pos : *positions)
						addPoi(pos.x, pos.z, "A rendre", 3 /*Talk*/, true);
				continue;
			}
			if (quest.status != 2)
				continue;

			const size_t poisBefore = m_state.questPois.size();
			bool stepsRemaining = false;
			for (const UIQuestStep& step : quest.steps)
			{
				if (step.currentCount >= step.requiredCount)
				{
					// Étape déjà terminée : rien à pointer sur le radar.
					continue;
				}
				stepsRemaining = true;

				// Etape « tuer mob:X » : pointer les mobs VIVANTS correspondants (bien plus
				// utile que des points de spawn statiques -- retour joueur 2026-07-04 :
				// « pas d'info radar pendant la quete »). Les mobs bougent/meurent, on lit
				// donc les entites repliquees en direct (model.remoteEntities). FIX.23 : sans
				// mob vivant à portée de réplication, repli sur les points d'apparition connus.
				if (step.stepType == 1 /*Kill*/ && step.targetId.rfind("mob:", 0) == 0)
				{
					uint32_t archetypeId = 0;
					bool parsed = step.targetId.size() > 4;
					for (size_t ci = 4; ci < step.targetId.size(); ++ci)
					{
						const char c = step.targetId[ci];
						if (c < '0' || c > '9') { parsed = false; break; }
						archetypeId = archetypeId * 10u + static_cast<uint32_t>(c - '0');
					}
					if (parsed)
					{
						const std::string mobLabel = BuildQuestStepLabel(step);
						bool anyAlive = false;
						for (const UIRemoteEntity& re : model.remoteEntities)
						{
							if (re.archetypeId != archetypeId) continue; // mauvaise creature
							if (re.playerClientId != 0u) continue;        // pas un joueur
							if ((re.stateFlags & 1u) != 0u) continue;     // pas un mob mort
							addPoi(re.positionX, re.positionZ, mobLabel, step.stepType, false);
							anyAlive = true;
						}
						if (anyAlive)
							continue; // etape traitee par les mobs vivants
					}
				}

				const std::vector<QuestPoiPosition>* positions =
					m_poiTable ? m_poiTable->Positions(step.targetId) : nullptr;
				if (!positions)
				{
					continue;
				}

				const std::string label = BuildQuestStepLabel(step);
				for (const QuestPoiPosition& pos : *positions)
					addPoi(pos.x, pos.z, label, step.stepType, false);
			}

			// FIX.24 (12/12/2026) — objectif restant mais introuvable sur cette carte (ex. le
			// Gardien des Échos, dans la salle instanciée) : guider vers l'ENTRÉE de la quête,
			// le vortex de sa porte (« entry:<quête> » de quest_poi.json, carte du monde).
			if (stepsRemaining && m_state.questPois.size() == poisBefore && m_poiTable)
			{
				if (const std::vector<QuestPoiPosition>* entries = m_poiTable->Positions("entry:" + quest.questId))
					for (const QuestPoiPosition& pos : *entries)
						addPoi(pos.x, pos.z, "Entree", 4 /*Enter*/, false);
			}
		}
	}

	const MinimapZoneMetadata* QuestUiPresenter::FindZoneMetadata(uint32_t zoneId) const
	{
		for (const MinimapZoneMetadata& metadata : m_zoneMetadata)
		{
			if (metadata.zoneId == zoneId)
			{
				return &metadata;
			}
		}

		return nullptr;
	}

	std::string QuestUiPresenter::BuildQuestStepLabel(const UIQuestStep& step) const
	{
		switch (step.stepType)
		{
		case 1:
			return "Kill " + step.targetId;
		case 2:
			return "Collect " + step.targetId;
		case 3:
			return "Talk " + step.targetId;
		case 4:
			return "Enter " + step.targetId;
		default:
			return "Step " + step.targetId;
		}
	}

	void QuestUiPresenter::RebuildDebugText()
	{
		m_state.debugText.clear();
		m_state.debugText += "[QuestUi]\n";
		m_state.debugText += "quests=";
		m_state.debugText += std::to_string(m_state.journalEntries.size());
		m_state.debugText += " selected=";
		m_state.debugText += m_state.selectedQuestId;
		m_state.debugText += "\n";
		m_state.debugText += "tracker=";
		m_state.debugText += std::to_string(m_state.trackerSteps.size());
		m_state.debugText += " zone=";
		m_state.debugText += std::to_string(m_state.minimapZoneId);
		m_state.debugText += " minimap=";
		m_state.debugText += m_state.minimapTexturePath;
		m_state.debugText += "\n";
		m_state.debugText += "player_uv=(";
		m_state.debugText += std::to_string(m_state.playerMarker.u);
		m_state.debugText += ", ";
		m_state.debugText += std::to_string(m_state.playerMarker.v);
		m_state.debugText += ")\n";
	}
}
