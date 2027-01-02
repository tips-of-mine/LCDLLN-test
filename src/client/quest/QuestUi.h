#pragma once

#include "src/client/quest/QuestPoiTable.h"
#include "src/client/quest/QuestTextCatalog.h"
#include "src/client/ui_common/UIModel.h"
#include "src/shared/core/Config.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

namespace engine::client
{
	/// Convertit une position monde (plan XZ) en coordonnées UV normalisées du
	/// radar minimap, centré sur le joueur (SP3). `outU`/`outV` = 0.5 au centre
	/// (position du joueur), croissant vers +x/+z, échelle `radiusM` mètres du
	/// centre au bord du radar. `outOffRadar` = vrai si le POI est hors du
	/// disque de rayon `radiusM` (auquel cas `outU`/`outV` sont clampés dans
	/// [0,1], donc ramenés sur le bord du cadre carré). Garde `radiusM <= 0` :
	/// pas de division par zéro, sort au centre avec `outOffRadar=true`.
	/// Fonction pure (aucun état, aucune dépendance ImGui) — exposée en dehors
	/// de tout namespace anonyme pour être testable directement.
	void WorldToRadarUv(float px, float pz, float playerX, float playerZ, float radiusM,
		float& outU, float& outV, bool& outOffRadar);

	/// Vrai si une quête de statut \p status doit apparaître dans le JOURNAL du
	/// joueur : uniquement les quêtes acceptées et en cours — `Active` (2) et
	/// `ReadyToTurnIn` (3). Les quêtes seulement proposées par un PNJ (`Offered` = 1)
	/// ou verrouillées (`Locked` = 0), et les quêtes déjà rendues (`Completed` = 4),
	/// n'y figurent PAS : le joueur doit d'abord accepter la quête chez le PNJ (le
	/// journal reflète ce qu'on a accepté, pas ce qui est simplement disponible).
	/// \p status = statut wire système B copié par `UIModelBinding::ApplyQuestDelta`
	/// (cf. `QuestStatus` dans `QuestRuntime.h`). Fonction pure, testable directement.
	bool ShouldShowQuestInJournal(uint8_t status);

	// --- Lot 3 du 08/12/2026 (moteur de quêtes) : aides pures du journal et du PNJ ---

	/// Rôle passé au callback d'action de quête pour ABANDONNER (0 = accepter, 1 = rendre).
	inline constexpr uint8_t kQuestActionAbandon = 2;

	/// Libellé du type de quête \p kind (miroir de engine::server::QuestKind). Chaîne vide
	/// pour une quête secondaire (type par défaut : rien à afficher) ou une valeur inconnue.
	const char* QuestKindLabel(uint8_t kind);

	/// Raison affichée quand le personnage ne peut pas accepter une quête (\p eligibility,
	/// miroir de engine::server::QuestEligibility). Chaîne vide si elle est acceptable (0).
	const char* QuestEligibilityReason(uint8_t eligibility);

	/// QST-20 — quête hors de la file « une à la fois » de son PNJ (groupe, donjon, raid,
	/// périodique, évènement) : miroir de QuestRuntime::IsHeldByGiverQueue côté shard.
	bool IsQuestOutsideGiverQueue(uint8_t kind);

	/// Secondes restantes d'une quête à délai : \p remainingSeconds reçues à l'instant
	/// \p stampMs (horloge monotone locale, ms), vues à \p nowMs. 0 si le délai est écoulé ou
	/// si la quête n'a pas de délai.
	uint32_t QuestSecondsLeft(uint32_t remainingSeconds, uint64_t stampMs, uint64_t nowMs);

	/// « m:ss » pour un décompte (ex. 87 -> « 1:27 »).
	std::string FormatQuestCountdown(uint32_t seconds);

	/// Vrai si une quête de statut \p status peut être abandonnée : en cours (2) ou prête à
	/// rendre (3). Le shard revérifie.
	bool IsQuestAbandonable(uint8_t status);

	// --- Contrôle de zoom du radar minimap (cf. spec 2026-07-08) ---

	/// Nombre de crans de zoom du radar.
	inline constexpr int kMinimapZoomLevelCount = 5;
	/// Rayons affichés par cran (mètres, centre joueur -> bord). Index 0 = le plus
	/// zoomé (200 m), index 4 = le plus large (1000 m).
	inline constexpr float kMinimapZoomLevelsM[kMinimapZoomLevelCount] =
		{ 200.0f, 400.0f, 600.0f, 800.0f, 1000.0f };
	/// Cran par défaut (600 m).
	inline constexpr int kMinimapZoomDefaultIndex = 2;

	/// Borne un index de cran dans [0, kMinimapZoomLevelCount-1]. Pure/testable.
	int ClampZoomIndex(int index);

	/// Applique une rotation de molette à un index de cran. \p wheelDelta > 0
	/// (molette vers le haut) = zoom IN (rayon plus petit, index décroît), comme
	/// le zoom caméra. Retourne l'index borné. Pure/testable.
	int StepZoomIndex(int index, int wheelDelta);

	/// Rayon affiché (mètres) pour un index de cran (borné). Pure/testable.
	float RadiusForZoomIndex(int index);

	/// Géométrie écran du radar minimap (coin haut-gauche + taille du cadre carré,
	/// pixels). \c enabled reflète `client.quest.minimap.enabled`. Partagée entre
	/// le rendu (arc/repères/POI) et le hit-test souris (Engine) pour éviter toute
	/// dérive de géométrie.
	struct RadarScreenRect
	{
		bool  enabled = false;
		float x0 = 0.0f;
		float y0 = 0.0f;
		float size = 0.0f;
	};

	/// Calcule la géométrie écran du radar depuis la config et le viewport.
	/// Ancrage : coin haut-droit, sous le bandeau météo (cf. RenderMinimap). Pure
	/// (aucune dépendance ImGui), testable. \c enabled = false (et size = 0) si le
	/// radar est désactivé ou `size_px <= 0`.
	RadarScreenRect ComputeRadarScreenRect(const engine::core::Config& cfg,
		float displayW, float displayH);

	/// 09/12/2026 — emplacement du décompte d'une carte instanciée (donjon, raid) : colonne
	/// de droite, sous le suivi de quêtes (lui-même sous le radar), même largeur que lui.
	/// Décision du propriétaire : ces informations ne doivent plus occuper le centre de la vue.
	struct InstanceTrackerAnchor
	{
		float x = 0.0f;      ///< bord gauche (pixels)
		float y = 0.0f;      ///< bord haut (pixels)
		float width = 0.0f;  ///< largeur (pixels)
	};

	/// Calcule l'emplacement du décompte d'instance. Pure (aucune dépendance ImGui), testable.
	/// \param radar          rectangle du radar (ComputeRadarScreenRect)
	/// \param displayW       largeur de l'affichage (pixels)
	/// \param trackerVisible le suivi de quêtes est affiché (une quête suivie a des étapes)
	/// \param trackerW       largeur du suivi (pixels ; QuestUiState::trackerBounds.width)
	/// \param trackerH       hauteur du suivi (pixels ; QuestUiState::trackerBounds.height)
	InstanceTrackerAnchor ComputeInstanceTrackerAnchor(const RadarScreenRect& radar, float displayW,
		bool trackerVisible, float trackerW, float trackerH);

	/// Lot 3 bis (09/12/2026) — ce que la jauge d'alerte d'une infiltration affiche.
	struct StealthGaugeView
	{
		bool visible = false;   ///< faux : rien à dessiner (aucun garde ne voit le joueur)
		float fill = 0.0f;      ///< remplissage de la barre, 0 à 1
		int tone = 0;           ///< 0 = vu (jaune), 1 = repéré (orange), 2 = alerte générale (rouge)
		std::string text;       ///< libellé au-dessus de la barre
	};

	/// Traduit un StealthAlert (niveau 0-100, état 0-3 de StealthAlertState, secondes avant
	/// l'alarme) en affichage. Pure, testable. Un état inconnu est traité comme « caché ».
	StealthGaugeView ComputeStealthGaugeView(uint8_t level, uint8_t state, uint8_t secondsToAlarm);

	/// Point écran (pixels).
	struct ScreenPoint
	{
		float x = 0.0f;
		float y = 0.0f;
	};

	/// Position écran du repère de zoom d'index \p tickIndex (0..4) sur l'arc de la
	/// moitié haute du radar. Les 5 repères s'étalent de 150° (haut-gauche, index 0
	/// = 200 m) à 30° (haut-droite, index 4 = 1000 m), juste à l'extérieur de la
	/// bordure du radar. Partagée entre le rendu (dessin des repères) et le hit-test
	/// du clic (Engine). Pure/testable. \p rect doit être `enabled`.
	ScreenPoint RadarZoomTickPos(const RadarScreenRect& rect, int tickIndex);

	/// Playtest du 18/12/2026 (« le zoom de la mini-carte ne fonctionne plus ») — vrai si le
	/// point écran (pixels) est sur le radar : disque + anneau de la glissière de zoom et son
	/// libellé (marge de 30 px au-delà du bord). Sert à réserver la souris au radar (molette,
	/// clic) : un clic sur la mini-carte ne doit ni frapper ni cibler. Pure/testable.
	bool IsPointOverRadar(const RadarScreenRect& rect, float x, float y);

	/// Cran de zoom désigné par un clic sur la glissière en arc : le clic est accepté dans la
	/// bande de l'arc (de 10 px à l'intérieur du bord à 30 px à l'extérieur), sur la moitié
	/// haute (15° à 165°), et choisit le cran dont l'angle est le plus proche — plus besoin de
	/// viser une encoche à 12 px près. Rend -1 hors de la bande. Pure/testable.
	int RadarZoomTickFromPoint(const RadarScreenRect& rect, float x, float y);

	/// Pixel-space rectangle used by the quest UI presenter layout.
	struct QuestUiRect
	{
		float x = 0.0f;
		float y = 0.0f;
		float width = 0.0f;
		float height = 0.0f;
	};

	/// One quest list entry ready for a journal panel.
	struct QuestJournalEntryView
	{
		std::string questId;
		uint8_t status = 0;
		uint32_t completedSteps = 0;
		uint32_t totalSteps = 0;
		bool selected = false;
	};

	/// One quest step line ready for detail and tracker panels.
	struct QuestStepView
	{
		std::string label;
		uint32_t currentCount = 0;
		uint32_t requiredCount = 0;
		bool completed = false;
	};

	/// One minimap POI marker in normalized UV coordinates.
	struct MinimapPoiView
	{
		float u = 0.0f;
		float v = 0.0f;
		std::string label;
		bool visible = false;
		/// SP3 Task 3 — miroir de `engine::server::QuestStepType` (Kill=1,
		/// Collect=2, Talk=3, Enter=4). Sert uniquement a teinter le marqueur
		/// cote renderer (QuestImGuiRenderer::RenderMinimap) ; 0 = inconnu/non
		/// renseigne (couleur de repli grise).
		uint8_t stepType = 0;
		/// FIX.23 (12/12/2026) — PNJ à qui rendre la quête (quête « à rendre ») : marqueur vert.
		bool turnIn = false;
		/// FIX.23 — cible au-delà du rayon du radar : (u, v) est alors posé sur le BORD du
		/// cercle, dans sa direction.
		bool offRadar = false;
		/// FIX.23 — distance horizontale joueur → cible (m).
		float distanceM = 0.0f;
		/// FIX.23 — direction unitaire joueur → cible dans le repère du radar
		/// (dirU vers +u, dirV vers +v) ; (0, 0) si la cible est sous le joueur.
		float dirU = 0.0f;
		float dirV = 0.0f;
	};

	/// Zone metadata loaded from content for minimap rendering.
	/// Playtest du 17/12/2026 (soir, « mini-carte vide en ville ») — point d'une entité vivante
	/// proche (dans le rayon du radar) : autre joueur ou créature / PNJ.
	struct MinimapEntityDot
	{
		float u = 0.0f;
		float v = 0.0f;
		/// 1 = autre joueur ; 2 = créature ou PNJ.
		uint8_t kind = 0;
	};

	struct MinimapZoneMetadata
	{
		uint32_t zoneId = 0;
		std::string texturePath;
		float zoneSizeMeters = 0.0f;
	};

	/// Fully resolved quest journal + tracker + minimap state.
	struct QuestUiState
	{
		QuestUiRect journalPanelBounds{};
		QuestUiRect trackerBounds{};
		QuestUiRect minimapBounds{};
		std::vector<QuestJournalEntryView> journalEntries;
		std::string selectedQuestId;
		uint8_t selectedQuestStatus = 0;
		std::vector<QuestStepView> selectedQuestSteps;
		std::vector<QuestStepView> trackerSteps;
		std::string minimapTexturePath;
		uint32_t minimapZoneId = 0;
		MinimapPoiView playerMarker{};
		MinimapPoiView targetMarker{};
		std::vector<MinimapPoiView> questPois;
		/// Playtest du 17/12/2026 (soir) — entités vivantes dans le rayon du radar.
		std::vector<MinimapEntityDot> entityDots;
		/// FIX.23 — cible de guidage : le point le plus proche de la quête suivie (objectif
		/// en cours, ou PNJ à qui la rendre). `visible = false` sans quête suivie ni point connu.
		MinimapPoiView questGuide{};
		std::string debugText;
		bool layoutValid = false;
	};

	/// Builds quest journal, quest tracker and minimap widget state from the UI model.
	class QuestUiPresenter final
	{
	public:
		/// Construct an uninitialized quest presenter.
		QuestUiPresenter() = default;

		/// Release quest presenter resources.
		~QuestUiPresenter();

		/// Initialize the presenter and load minimap zone metadata from content.
		bool Init(const engine::core::Config& config);

		/// Shutdown the presenter and release cached state.
		void Shutdown();

		/// Update viewport-dependent layout for journal, tracker and minimap widgets.
		bool SetViewportSize(uint32_t width, uint32_t height);

		/// Apply one UI model snapshot and rebuild quest journal, tracker and minimap state.
		bool ApplyModel(const UIModel& model, uint32_t changeMask);

		/// Select one quest to display in the journal detail panel.
		bool SelectQuest(std::string_view questId);

		/// Return the immutable resolved quest UI state.
		const QuestUiState& GetState() const { return m_state; }

		/// SP3 — Injecte la table de POI minimap (positions par targetId de
		/// quête). Référence non possédée : \p table doit survivre au
		/// presenter (typiquement un singleton chargé au boot). `nullptr`
		/// desactive les marqueurs de POI de quête sur la minimap.
		void SetPoiTable(const QuestPoiTable* table) { m_poiTable = table; }

		/// FIX.23 — Injecte le catalogue des quêtes, pour connaître le PNJ à qui rendre une
		/// quête (\ref QuestTextCatalog::TurnInTarget) et le pointer sur le radar. Référence
		/// non possédée ; `nullptr` = pas de guidage vers le PNJ de rendu.
		void SetQuestCatalog(const QuestTextCatalog* catalog) { m_questCatalog = catalog; }

		/// SP3 Task 3 — Redéfinit le rayon du radar minimap (mètres, centre
		/// joueur -> bord). Câblé depuis `client.quest.minimap.radius_m` au
		/// boot (Engine). Ignoré si \p radiusM <= 0 (garde de \ref WorldToRadarUv).
		void SetMinimapRadius(float radiusM) { m_minimapRadiusM = radiusM; }

		/// Renseigne la position monde CLIENT-AUTORITAIRE du joueur local (mètres,
		/// XZ) et rafraîchit le radar. Le joueur local est client-autoritaire : le
		/// serveur ne le renvoie PAS dans son propre snapshot (AoI exclut self, cf.
		/// ServerApp::BuildRelevantEntityIds) donc \c UIModel.playerStats.position
		/// reste figée au spawn -> le radar ne suivait jamais le joueur. Engine
		/// appelle ceci chaque frame in-world avec \c CharacterController::GetPosition.
		/// Ne reconstruit le radar que si le déplacement dépasse un petit seuil
		/// (évite un rebuild par frame à l'arrêt). No-op si non initialisé.
		void UpdatePlayerWorldPosition(float worldX, float worldZ);

	private:
		/// Zones déjà signalées sans métadonnées de mini-carte (avertissement unique, 18/12/2026).
		std::unordered_set<uint32_t> m_warnedMissingMinimapZones;

		/// Load minimap zone metadata from the configured content-relative file.
		bool LoadZoneMetadata(const engine::core::Config& config);

		/// Parse one metadata line using the `zone|texture|size` format.
		bool ParseZoneMetadataLine(std::string_view line, MinimapZoneMetadata& outMetadata) const;

		/// Recompute widget rectangles after a viewport change.
		void RebuildLayout();

		/// Rebuild the journal list and keep the selected quest valid.
		void RebuildJournal(const UIModel& model);

		/// Rebuild the tracker HUD from active quests.
		void RebuildTracker(const UIModel& model);

		/// SP3 — Reconstruit le radar minimap centré sur le joueur (0.5,0.5).
		/// Pour chaque étape de quête `Active` non terminée, résout ses
		/// positions via \ref m_poiTable (targetId) et les projette en UV
		/// radar avec \ref WorldToRadarUv (rayon \ref m_minimapRadiusM).
		void RebuildMinimap(const UIModel& model);

		/// Return metadata for one zone id, or null when missing.
		const MinimapZoneMetadata* FindZoneMetadata(uint32_t zoneId) const;

		/// Build a human-readable label for one quest step.
		std::string BuildQuestStepLabel(const UIQuestStep& step) const;

		/// Rebuild the textual dump of the resolved quest UI state.
		void RebuildDebugText();

		QuestUiState m_state{};
		UIModel m_lastModel{};
		std::vector<MinimapZoneMetadata> m_zoneMetadata;
		std::string m_selectedQuestId;
		uint32_t m_viewportWidth = 0;
		uint32_t m_viewportHeight = 0;
		std::string m_relativeZoneMetadataPath;
		bool m_initialized = false;

		/// SP3 — table de POI minimap (positions par targetId), injectée via
		/// \ref SetPoiTable. Non possédée ; `nullptr` = pas de marqueurs de POI.
		const QuestPoiTable* m_poiTable = nullptr;
		const QuestTextCatalog* m_questCatalog = nullptr; ///< FIX.23 (non possédé)
		/// SP3 — rayon du radar minimap en mètres (centre joueur -> bord du
		/// cadre). Valeur par défaut ; le câblage config (client.minimap.*)
		/// est repoussé à la Task 3 du plan SP3.
		float m_minimapRadiusM = 60.0f;

		/// Position monde client-autoritaire du joueur (XZ, mètres), poussée par
		/// \ref UpdatePlayerWorldPosition. Utilisée comme centre du radar à la place
		/// de \c UIModel.playerStats.position (figée au spawn pour le joueur local).
		/// \c m_hasLivePlayerPos faux tant qu'aucune position n'a été poussée.
		float m_livePlayerX = 0.0f;
		float m_livePlayerZ = 0.0f;
		bool  m_hasLivePlayerPos = false;
	};
}
