#pragma once
// SP-D — Arbre de compétences par-classe — renderer ImGui.
// Lit ClassSkillTreeUiPresenter. Refonte du 17/12/2026 (maquettes validées) : un chemin de
// niveau en niveau, trois branches en lignes (Unitaire, Zone, Défense), une seule technique
// par niveau ; les trois possibilités du niveau choisi se comparent en pied.
// Aucun fetch/parse (presenter). Stub no-op hors Windows.

#include <cstdint>
#include <string>

namespace engine::client { class ClassSkillTreeUiPresenter; class SkillIconCache; }

namespace engine::render
{
	class ClassSkillTreeImGuiRenderer
	{
	public:
		ClassSkillTreeImGuiRenderer() = default;

		/// Enregistre le presenter dont l'état sera lu à chaque Render().
		void SetPresenter(engine::client::ClassSkillTreeUiPresenter* presenter) { m_presenter = presenter; }

		/// Enregistre le cache d'icônes (optionnel). Si non fourni ou icône absente,
		/// le palier affiche le nom texte seul.
		void SetIconCache(engine::client::SkillIconCache* cache) { m_iconCache = cache; }

		/// Mode embarqué : dessine dans l'onglet courant (fenêtre Personnage). Sans lui,
		/// Render() ne fait rien : la fenêtre autonome n'était plus ouverte.
		void SetEmbedded(bool e) { m_embedded = e; }

		/// À appeler entre ImGui::NewFrame() et ImGui::Render() si presenter valide.
		/// No-op si le mode embarqué est inactif ou le presenter non initialisé.
		void Render();

	private:
		engine::client::ClassSkillTreeUiPresenter* m_presenter = nullptr;
		engine::client::SkillIconCache* m_iconCache = nullptr;
		bool m_embedded = false;
		uint32_t m_page = 0;          ///< page affichée (12 niveaux par page).
		uint32_t m_selectedLevel = 0; ///< niveau détaillé en pied ; 0 = à choisir automatiquement.
		std::string m_confirmSkillId; ///< technique dont le choix attend une confirmation.
	};
}
