#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <unordered_set>

namespace engine::client
{
	class DialoguePresenter;
	class UIModelBinding;
	class QuestTextCatalog;
}

namespace engine::render
{
	/// Rendu ImGui de la cellule de dialogue PNJ (fenêtre centrale parchemin,
	/// disposition B). Lit l'état du presenter pour afficher les lignes et les
	/// choix ; émet la sélection de choix et la fermeture via le presenter.
	///
	/// Contrainte : doit être appelé en main thread, pendant la passe ImGui
	/// (après NewFrame, avant Render/EndFrame). Windows uniquement (#if _WIN32
	/// dans le .cpp).
	class DialogueImGuiRenderer final
	{
	public:
		/// PR-B — Callback émis quand le joueur clique un bouton Accepter/Rendre
		/// injecté DANS la conversation (depuis UIModel.giverList). Même contrat
		/// que \ref QuestImGuiRenderer::GiverActionCallback : \p questId = id texte
		/// (clé catalogue), \p role = 0 (accepter) / 1 (rendre). Câblé par Engine
		/// vers SendQuestAcceptRequest / SendQuestTurnInRequest.
		using GiverActionCallback = std::function<void(const std::string& questId, uint8_t role)>;

		/// PR-B — Bind les sources de l'acceptation/rendu de quête intégrés au
		/// dialogue (non possédés) : \p uiModelBinding fournit UIModel.giverList
		/// (instantané status-aware du dernier Talk), \p textCatalog résout les
		/// titres. Si non bindé, aucun bouton de quête n'est injecté (comportement
		/// legacy : dialogue de bavardage seul).
		void BindQuestGiver(const engine::client::UIModelBinding* uiModelBinding,
			const engine::client::QuestTextCatalog* textCatalog)
		{
			m_uiModelBinding = uiModelBinding;
			m_textCatalog = textCatalog;
		}

		/// PR-B — Câble le callback Accepter/Rendre (cf. \ref GiverActionCallback).
		void SetGiverActionCallback(GiverActionCallback callback) { m_giverAction = std::move(callback); }

		/// Dessine la fenêtre de dialogue si le presenter est actif.
		/// \param presenter source de vérité (lecture) + cible des actions joueur
		///        (SelectChoice, Close). Doit rester valide pour toute la durée de l'appel.
		/// \param viewportWidth largeur de la surface de rendu en pixels, pour centrer
		///        la fenêtre.
		/// \param viewportHeight hauteur de la surface de rendu en pixels, pour centrer
		///        la fenêtre.
		/// Effet de bord ImGui : soumet des commandes ImGui (Begin/End, BeginChild/EndChild,
		/// Button, TextUnformatted, SetScrollY…). No-op si le presenter n'est pas actif.
		void Render(engine::client::DialoguePresenter& presenter,
		            float viewportWidth, float viewportHeight);

		/// FIX.22 — touche Échap reçue par Engine pendant un dialogue. Sur la page de
		/// détail d'une quête, revient à la conversation et renvoie true (Échap consommé) ;
		/// sinon renvoie false et Engine ferme le dialogue (« Au revoir »).
		bool HandleEscape()
		{
			if (m_page == Page::Conversation)
				return false;
			m_page = Page::Conversation;
			return true;
		}

	private:
		/// FIX.22 — page affichée dans la fenêtre : conversation (texte + liste numérotée
		/// des quêtes et réponses) ou détail d'une quête avant de l'accepter ou de la rendre.
		enum class Page : uint8_t { Conversation, QuestOffer, QuestTurnIn };

		/// Remet la fenêtre à l'état d'ouverture (nouveau PNJ ou dialogue rouvert).
		void ResetSession();

		Page        m_page = Page::Conversation;
		std::string m_pageQuestId;     ///< quête de la page de détail
		static constexpr double kBannerSeconds = 8.0; ///< durée du bandeau de confirmation (HUD-23)
		double      m_bannerSince = 0.0; ///< instant ImGui de la dernière confirmation (s)
		std::string m_bannerText;      ///< confirmation « Quête acceptée / rendue » (vide = aucune)
		std::string m_sessionNpc;      ///< PNJ de la session courante (détecte un changement)
		std::string m_prevNodeId;      ///< nœud quitté au dernier choix (repère « Revenir »)
		bool        m_wasActive = false;
		std::unordered_set<std::string> m_askedChoices; ///< « nœud#index » déjà choisis (grisés)

		const engine::client::UIModelBinding*   m_uiModelBinding = nullptr;
		const engine::client::QuestTextCatalog* m_textCatalog = nullptr;
		GiverActionCallback                     m_giverAction;
	};

} // namespace engine::render
