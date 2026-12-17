#pragma once
// Grimoire / Carnet de techniques — renderer ImGui. Lit GrimoireUiPresenter,
// propage le drag&drop d'assignation des slots. Aucun fetch/parse (presenter).

//
// Refonte du 17/12/2026 (maquettes validées) : cartes illustrées, fiche de la technique,
// barre d'action de 10 cases toujours visibles. Dessiné uniquement dans l'onglet
// « Techniques » de la fenêtre Personnage (la fenêtre autonome n'était plus ouverte).

#include <cstdint>
#include <string>

namespace engine::client { class ClassSkillCatalog; class GrimoireUiPresenter; class SkillIconCache; struct SpellDisplay; }

namespace engine::render
{
	class GrimoireImGuiRenderer
	{
	public:
		GrimoireImGuiRenderer() = default;

		void SetPresenter(engine::client::GrimoireUiPresenter* presenter) { m_presenter = presenter; }
		/// Cache d'icônes (optionnel) : dessine l'icône du sort si iconPath non vide
		/// et fichier présent ; sinon libellé texte.
		void SetIconCache(engine::client::SkillIconCache* cache) { m_iconCache = cache; }
		/// Catalogue des techniques de classe (optionnel) : description, portée, niveau.
		void SetClassSkillCatalog(const engine::client::ClassSkillCatalog* catalog) { m_classSkills = catalog; }
		/// Classe du joueur, pour retrouver ses techniques dans le catalogue.
		void SetClassId(const std::string& classId) { m_classId = classId; }
		/// Mode embarqué : Render() dessine son contenu dans l'onglet courant. Sans lui,
		/// Render() ne fait rien.
		void SetEmbedded(bool e) { m_embedded = e; }

		/// À appeler entre ImGui::NewFrame() et ImGui::Render() si presenter valide.
		void Render();

	private:
		/// Icône d'une technique, ou ses initiales si elle n'en a pas (techniques de départ).
		void DrawSpellIcon(const engine::client::SpellDisplay& spell, float x, float y, float size) const;

		engine::client::GrimoireUiPresenter* m_presenter = nullptr;
		engine::client::SkillIconCache* m_iconCache = nullptr;
		const engine::client::ClassSkillCatalog* m_classSkills = nullptr;
		std::string m_classId;
		std::string m_selectedSpell;   ///< technique affichée dans la fiche ; vide = première.
		char m_searchBuf[64] = {};     ///< saisie de recherche (UTF-8).
		bool m_embedded = false;
	};
}
