#pragma once

#include <cstdint>
#include <functional>
#include <string>

namespace engine::client
{
	class QuestUiPresenter;
	class QuestTextCatalog;
	class UIModelBinding;
}
namespace engine::core { class Config; }

namespace engine::render
{
	/// SP2 Task 5 — Rendu ImGui in-game des quêtes : journal (liste + détail),
	/// tracker HUD compact et panneau donneur (offer/turn-in du PNJ ciblé).
	/// Windows uniquement (contexte ImGui porté par ImGuiOverlay, cf.
	/// \ref ChatImGuiRenderer). Affichage seul : toute la logique de sélection
	/// de quête reste dans \ref engine::client::QuestUiPresenter ; ce renderer
	/// ne fait que lire \c QuestUiPresenter::GetState() et \c UIModelBinding::GetModel()
	/// et émettre les commandes ImGui.
	///
	/// Position : panneaux ancrés selon \c QuestUiState.journalPanelBounds /
	/// \c trackerBounds (calculés par le presenter). Le panneau donneur est
	/// une fenêtre centrale, visible uniquement quand \c UIModel.giverList
	/// contient des entrées (réponse QuestGiverList reçue après un Talk PNJ).
	class QuestImGuiRenderer final
	{
	public:
		/// Callback émis quand le joueur clique Accepter/Terminer dans le
		/// panneau donneur, ou Abandonner dans le journal (lot 3). \p questId = id texte de la
		/// quête (clé catalogue, PAS l'id numérique interne) ; \p role = 0 (offer -> accept),
		/// 1 (turnin -> complete), miroir de \ref engine::client::UIQuestGiverEntry::role, ou
		/// engine::client::kQuestActionAbandon (2).
		/// Câblé par Engine vers \c GameplayUdpClient::SendQuestAcceptRequest /
		/// \c SendQuestTurnInRequest (le renderer n'a pas accès au client UDP).
		using GiverActionCallback = std::function<void(const std::string& questId, uint8_t role)>;

		/// Bind les pointeurs (non possédés). À appeler une fois après init ImGui.
		/// \p presenter fournit journal/tracker (\c QuestUiState). \p textCatalog
		/// résout titres/descriptions/libellés d'étape (jamais synthétisés ici).
		/// \p uiModelBinding fournit \c UIModel.giverList pour le panneau donneur.
		void BindQuestUi(engine::client::QuestUiPresenter* presenter,
			const engine::client::QuestTextCatalog* textCatalog,
			const engine::client::UIModelBinding* uiModelBinding,
			const engine::core::Config* cfg);

		/// Câble le callback d'action du panneau donneur (Accepter/Terminer).
		void SetGiverActionCallback(GiverActionCallback callback) { m_giverAction = std::move(callback); }

		/// PR-B — Supprime le panneau donneur séparé quand un dialogue PNJ est actif :
		/// dans ce cas l'acceptation/rendu se fait DANS la conversation
		/// (DialogueImGuiRenderer injecte les boutons). Le panneau reste le fallback
		/// pour un donneur sans arbre de dialogue. Positionné par Engine chaque frame.
		void SetGiverPanelSuppressed(bool suppressed) { m_giverPanelSuppressed = suppressed; }

		/// Renseigne le cran de zoom courant du radar (0..4). Engine le possède
		/// (molette/clic + persistance) ; le renderer ne fait que dessiner l'arc et
		/// le repère surligné. Borné par \ref engine::client::ClampZoomIndex au rendu.
		void SetMinimapZoomIndex(int index) { m_minimapZoomIndex = index; }
		/// Playtest du 18/12/2026 — direction du regard (avant de la caméra projeté sur XZ, repère
		/// de rendu, non normalisé) : la flèche du joueur au centre du radar tourne avec elle.
		void SetMinimapHeading(float forwardX, float forwardZ) { m_minimapHeadingX = forwardX; m_minimapHeadingZ = forwardZ; }

		/// FIX.23 — le suivi des quêtes a-t-il été dessiné à la dernière frame, et à quelle
		/// hauteur (pixels) : sa hauteur suit maintenant son contenu (jusqu'à 3 quêtes), le
		/// décompte d'instance se place dessous (\ref engine::client::ComputeInstanceTrackerAnchor).
		bool TrackerShown() const { return m_trackerShown; }

		/// FIX.24 (12/12/2026) — journal de quêtes affiché ou masqué (croix de la fenêtre,
		/// touche F2, menu « Panneaux »). Le suivi et le radar restent affichés.
		bool IsJournalVisible() const { return m_journalVisible; }
		void SetJournalVisible(bool visible) { m_journalVisible = visible; }
		void ToggleJournal() { m_journalVisible = !m_journalVisible; }
		float TrackerHeight() const { return m_trackerHeight; }

		/// Émet les commandes ImGui pour la frame courante. Suppose que
		/// \c m_worldEditorImGui->NewFrame a déjà été appelé.
		/// No-op si le presenter n'est pas bindé.
		///
		/// \p inWorldShard : si false (post-auth mais pas encore in-world), les
		/// panneaux ne sont pas dessinés (pas de quêtes hors monde).
		/// \p showMapCluster : si false, le tracker HUD et le radar minimap sont
		/// masqués (bascule joueur « boussole/radar/suivi », cf. Engine touche
		/// controls.keybind.hud_toggle). Le journal et le panneau donneur restent
		/// toujours affichés (interactifs, pas concernés par la bascule HUD).
		void Render(float viewportW, float viewportH, bool inWorldShard = true, bool showMapCluster = true);

	private:
		/// Dessine le panneau journal (liste Active/ReadyToTurnIn + détail).
		void RenderJournal();

		/// Dessine l'encart tracker HUD compact (étapes actives).
		void RenderTracker();

		/// Dessine le panneau donneur (boutons Accepter/Terminer), si
		/// \c UIModel.giverList contient des entrées.
		void RenderGiverPanel();

		/// SP3 Task 3 — Dessine le radar minimap schématique (fond + croix
		/// centrale + marqueurs POI teintés par \c MinimapPoiView::stepType +
		/// marqueur joueur), via \c ImGui::GetForegroundDrawList(). Overlay
		/// non interactif. No-op si \c client.quest.minimap.enabled=false
		/// (config) ou si \c QuestUiState.layoutValid est faux.
		void RenderMinimap();

		engine::client::QuestUiPresenter*        m_presenter = nullptr;
		const engine::client::QuestTextCatalog*  m_textCatalog = nullptr;
		const engine::client::UIModelBinding*    m_uiModelBinding = nullptr;
		const engine::core::Config*              m_cfg = nullptr;
		GiverActionCallback m_giverAction;
		bool m_giverPanelSuppressed = false;
		/// Lot 3 (08/12/2026) — quête dont le bouton Abandonner attend sa confirmation (second
		/// clic) ; vide = aucune. Remis à vide quand la sélection du journal change.
		std::string m_abandonConfirmQuestId;
		int m_minimapZoomIndex = 2; ///< Cran de zoom radar (défaut 600 m), poussé par Engine.
		float m_minimapHeadingX = 0.0f;  ///< Avant caméra X (SetMinimapHeading) ; 0,0 = flèche vers le haut.
		float m_minimapHeadingZ = -1.0f; ///< Avant caméra Z (le haut du radar est −Z).
		bool m_trackerShown = false;   ///< FIX.23 : suivi dessiné à la dernière frame
		bool m_journalVisible = false; ///< journal affiché (F2, croix, menu) ; masqué à l'entrée en jeu (17/12/2026)
		float m_trackerHeight = 0.0f;  ///< FIX.23 : hauteur dessinée du suivi (px)
	};
}
