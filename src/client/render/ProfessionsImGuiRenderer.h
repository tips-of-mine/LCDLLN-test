#pragma once
// ProfessionsImGuiRenderer — métiers et recettes (17/12/2026).
//
// Un seul contenu, deux emplacements :
//   - RenderEmbedded : onglet « Métiers » de la fenêtre Personnage ;
//   - RenderWindow   : fenêtre « Atelier » dédiée (F3 ou K), qui remplace l'ancien panneau
//     « Artisanat » (clés anglaises et identifiants de recettes bruts).
//
// Données : métiers connus et fabrication en cours = UIModel::crafting (répliqué par le
// shard) ; noms, recettes et ingrédients = ProfessionCatalog (fichiers du client).
// Le renderer ne parle pas au réseau : Engine draine les demandes (ConsumeAction).

#include <cstdint>
#include <string>

namespace engine::client { class SkillIconCache; struct UIModel; }
namespace engine::crafting { class ProfessionCatalog; struct RecipeInfo; }
namespace engine::items { class ItemCatalog; }

namespace engine::render
{
	class ProfessionsImGuiRenderer
	{
	public:
		/// Pointeurs non possédés, valables toute la durée de vie du renderer.
		void Bind(const engine::crafting::ProfessionCatalog* professions,
			const engine::items::ItemCatalog* items, engine::client::SkillIconCache* icons)
		{
			m_professions = professions;
			m_items = items;
			m_icons = icons;
		}
		void SetViewportSize(uint32_t w, uint32_t h) { m_viewportW = w; m_viewportH = h; }

		/// Demande du joueur à envoyer au shard.
		struct Action
		{
			enum class Kind { None, Craft, Cancel } kind = Kind::None;
			std::string recipeId; ///< pour Craft.
		};
		/// Récupère et efface la demande en attente. \return false si aucune.
		bool ConsumeAction(Action& out)
		{
			if (m_action.kind == Action::Kind::None) return false;
			out = std::move(m_action);
			m_action = Action{};
			return true;
		}

		/// Dessine le contenu dans la zone ImGui courante (style parchemin déjà empilé).
		void RenderEmbedded(const engine::client::UIModel& model);
		/// Dessine la fenêtre « Atelier ». \param open mis à faux par la croix.
		void RenderWindow(const engine::client::UIModel& model, bool& open);

	private:
		/// Colonne gauche : une carte par métier, rangs en pied.
		void RenderProfessionList(const engine::client::UIModel& model, float width, float height);
		/// Colonne droite : recettes du métier choisi et fiche de fabrication.
		void RenderRecipes(const engine::client::UIModel& model, float width, float height);
		/// Niveau du joueur dans un métier (0 = non appris).
		static uint32_t SkillOf(const engine::client::UIModel& model, const std::string& key);
		/// Quantité d'un objet dans le sac.
		static uint32_t OwnedCount(const engine::client::UIModel& model, uint32_t itemId);
		/// Nom affiché d'un objet.
		std::string ItemName(uint32_t itemId) const;
		/// Dessine l'icône d'un objet dans une case.
		void DrawItem(uint32_t itemId, float x, float y, float size) const;

		const engine::crafting::ProfessionCatalog* m_professions = nullptr;
		const engine::items::ItemCatalog* m_items = nullptr;
		engine::client::SkillIconCache* m_icons = nullptr;
		Action m_action{};
		std::string m_selectedProfession; ///< métier affiché ; vide = premier connu.
		std::string m_selectedRecipe;     ///< recette affichée ; vide = première.
		bool m_craftShown = false;        ///< une fabrication est affichée (pour repérer sa fin).
		double m_craftStartedAt = 0.0;    ///< début de la jauge (ImGui::GetTime()).
		std::string m_resultText;         ///< bilan de la dernière fabrication.
		double m_resultUntil = 0.0;       ///< fin d'affichage du bilan.
		uint32_t m_viewportW = 0;
		uint32_t m_viewportH = 0;
	};
}
