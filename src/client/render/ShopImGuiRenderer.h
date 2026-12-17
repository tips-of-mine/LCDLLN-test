#pragma once
// Playtest ECO-01 (15/12/2026) — fenêtre de boutique des marchands.
//
// Avant : la boutique ouverte par un PNJ marchand n'existait que dans le texte de
// débogage du HUD (ShopUiPresenter), sans fenêtre, et les touches 1-9 achetaient à
// la place des techniques de la barre d'action. Cette fenêtre parchemin (même palette
// que le dialogue PNJ) liste les articles, leur prix et le stock, achète au clic et
// reprend un objet glissé depuis l'inventaire de la fenêtre Personnage pour le vendre.
//
// Le renderer ne parle pas au réseau : il renvoie une \ref ShopImGuiAction que
// l'Engine traduit en requêtes ShopBuy / ShopSell et en fermeture locale.

#include "src/client/ui_common/UIModel.h"

#include <cstdint>
#include <string>

namespace engine::crafting { class ProfessionCatalog; }
namespace engine::items { class ItemCatalog; }
namespace engine::client { class SkillIconCache; }

namespace engine::render
{
	/// Intention produite par un rendu de la fenêtre de boutique (une par frame au plus).
	struct ShopImGuiAction
	{
		/// Index de l'article à acheter dans \ref engine::client::UIShopPanel::offers, -1 sinon.
		int buyOfferIndex = -1;
		/// Objet glissé depuis l'inventaire et lâché sur la zone de vente (0 = aucun).
		uint32_t sellItemId = 0;
		/// Métier que le joueur demande à apprendre (jeton, ex. "alchemy") ; vide = aucun.
		std::string learnProfession;
		/// Fermeture demandée (bouton « × » ou « Fermer »).
		bool close = false;
	};

	/// Fenêtre ImGui « parchemin et cadre or » de la boutique d'un marchand.
	class ShopImGuiRenderer final
	{
	public:
		/// Branche le catalogue d'objets client (noms, descriptions) ; pointeur non possédé.
		void SetItemCatalog(const engine::items::ItemCatalog* catalog) { m_itemCatalog = catalog; }

		/// Branche le cache d'icônes ImGui (icônes des objets, playtest 16/12/2026) ;
		/// pointeur non possédé, nullptr = lignes sans icône.
		void SetIconCache(engine::client::SkillIconCache* icons) { m_icons = icons; }

		/// Métiers (17/12/2026) — catalogue des métiers : les leçons proposées dépendent de la
		/// boutique (vendor_ids de crafting/professions.json). Pointeur non possédé, optionnel.
		void SetProfessionCatalog(const engine::crafting::ProfessionCatalog* professions) { m_professions = professions; }

		/// Dessine la fenêtre si \p shop.isOpen et renvoie l'intention du joueur.
		/// \param shop        boutique courante (UIModel)
		/// \param walletGold  or du joueur (UIModel::wallet.gold), pour griser les articles trop chers
		/// \param crafting    métiers connus du joueur (UIModel::crafting), pour les leçons
		/// \param viewportW, viewportH taille de la vue en pixels (placement : centre gauche)
		/// À appeler entre ImGui::NewFrame() et ImGui::Render(), thread principal.
		ShopImGuiAction Render(const engine::client::UIShopPanel& shop, uint32_t walletGold,
			const engine::client::UICraftingState& crafting, uint32_t viewportW, uint32_t viewportH);

	private:
		const engine::items::ItemCatalog* m_itemCatalog = nullptr;
		engine::client::SkillIconCache* m_icons = nullptr;
		const engine::crafting::ProfessionCatalog* m_professions = nullptr;
	};
}
