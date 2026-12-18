#pragma once
// Fenêtre Personnage unifiée à onglets (Chantier 1), refondue le 17/12/2026 d'après les
// maquettes validées (cadre de cuir, page parchemin, grands onglets illustrés).
//
// Cinq onglets : Équipement (perso 3D, pièces portées, attributs, sac), Métiers,
// Techniques, Arbre, Exploits. L'onglet Équipement est dessiné ici ; les autres sont
// délégués à leur renderer en mode embarqué. Rendu au même point de frame que les
// panneaux existants (bloc single-pass) -> pas de doublon.

#include "src/client/ui_common/CharacterWindowLogic.h"

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace engine::client { class InventoryUiPresenter; class SkillIconCache; class ClassSkillTreeUiPresenter; struct UIModel; }
namespace engine::render { class ProfessionsImGuiRenderer; class GrimoireImGuiRenderer; class ClassSkillTreeImGuiRenderer; class ExploitsImGuiRenderer; }
namespace engine::render::race { class RacePreviewViewport; }
namespace engine::items { class ItemCatalog; }

namespace engine::render
{
	class CharacterWindowImGuiRenderer
	{
	public:
		enum class Tab { Personnage = 0, Metiers, Techniques, Arbre, Exploits };

		/// Câble les dépendances (pointeurs non possédés). Les renderers de panneaux sont
		/// pilotés en mode embarqué par cette fenêtre ; \p treePresenter fournit le nombre de
		/// choix de technique en attente (pastille de l'onglet Arbre).
		void Bind(const engine::client::InventoryUiPresenter* inv,
			engine::client::SkillIconCache* icons,
			engine::render::ProfessionsImGuiRenderer* professions,
			engine::render::GrimoireImGuiRenderer* grimoire,
			engine::render::ClassSkillTreeImGuiRenderer* classTree,
			const engine::client::ClassSkillTreeUiPresenter* treePresenter);

		/// Chantier 2 SP-A — catalogue d'objets client (résolution itemId → nom/slot/
		/// bonus pour le panneau équipement et les tooltips enrichis). Nul -> noms bruts.
		void SetItemCatalog(const engine::items::ItemCatalog* catalog) { m_itemCatalog = catalog; }
		/// Maquette F1 du 18/12/2026 : où un objet se revend et à quel prix (bronze). Une entrée
		/// par marchand qui l'achète (rachat « buys » de config/vendors.json, sinon 25 % de son prix).
		struct SellBackOffer
		{
			std::string vendorName;
			uint32_t price = 0;
		};
		void SetSellBackOffers(std::unordered_map<uint32_t, std::vector<SellBackOffer>> offers)
		{
			m_sellBack = std::move(offers);
		}
		/// Atelier du 18/12/2026 (maquette F1 validée) : identité affichée dans l'en-tête —
		/// nom du personnage et ligne « Classe · Race · Faction » (libellés déjà traduits).
		void SetIdentity(std::string characterName, std::string raceLabel, std::string factionLabel)
		{
			m_characterName = std::move(characterName);
			m_raceLabel = std::move(raceLabel);
			m_factionLabel = std::move(factionLabel);
		}

		/// Chantier 2 SP-A — action d'équipement demandée par l'utilisateur au clic,
		/// drainée par Engine après Render() pour l'envoyer au serveur (le renderer
		/// n'a pas accès au socket).
		struct PendingEquipAction
		{
			/// SlotCake (SP3 anniversaires 2026-07-18) : placer le gâteau
			/// cliqué dans la barre d'action (Engine → GrimoireUi::AssignSlot).
			enum class Kind { None, Equip, Unequip, SlotCake } kind = Kind::None;
			uint32_t itemId = 0; ///< pour Equip/SlotCake (objet du sac cliqué)
			uint8_t slot = 0;    ///< pour Unequip (slot cliqué, 1..11)
		};
		/// Récupère et efface l'action en attente. Retourne false si aucune.
		bool ConsumeEquipAction(PendingEquipAction& out)
		{
			if (m_pendingEquip.kind == PendingEquipAction::Kind::None) return false;
			out = m_pendingEquip;
			m_pendingEquip = PendingEquipAction{};
			return true;
		}

		/// Emplacement ceinture dans la fiche (retour joueur 2026-07-21) — nouveau
		/// layout complet demandé par drag & drop / clic droit dans la rangée
		/// « Ceinture » de l'onglet Équipement, drainé par Engine après Render()
		/// (envoi kind 99 SetBeltLayout ; le serveur revalide et renvoie le
		/// layout autoritaire kind 100). Retourne false si aucun changement.
		bool ConsumeBeltLayout(std::vector<std::string>& out)
		{
			if (!m_beltLayoutDirty) return false;
			out = std::move(m_pendingBeltLayout);
			m_pendingBeltLayout.clear();
			m_beltLayoutDirty = false;
			return true;
		}

		/// SP2 anniversaires (2026-07-18) — renderer de l'onglet Exploits
		/// (non possédé). Nul -> onglet absent (rétro-compatible).
		void SetExploitsRenderer(engine::render::ExploitsImGuiRenderer* r) { m_exploits = r; }

		/// Viewport 3D du perso (optionnel ; Task 4). Nul -> placeholder dessiné.
		void SetRaceViewport(engine::render::race::RacePreviewViewport* vp) { m_raceViewport = vp; }
		void SetViewportSize(uint32_t w, uint32_t h) { m_viewportW = w; m_viewportH = h; }
		void SetVisible(bool v) { m_visible = v; }
		void ToggleVisible() { m_visible = !m_visible; }
		bool IsVisible() const { return m_visible; }
		void SetActiveTab(Tab t) { m_activeTab = t; }
		Tab ActiveTab() const { return m_activeTab; }
		/// Ouvre la fenêtre sur l'onglet demandé. Utilisé par la touche I, les commandes
		/// /skills, /grimoire, /arbre et le menu « Panneaux ».
		void OpenAtTab(Tab t) { m_visible = true; m_activeTab = t; }
		/// Remet l'aperçu 3D face à la caméra (appelé à l'ouverture F1).
		void ResetPreviewOrientation() { m_previewYaw = 0.0f; }

		/// À appeler entre ImGui::NewFrame() et ImGui::Render(), dans le bloc des
		/// panneaux (single-pass). No-op si non visible.
		void Render(const engine::client::UIModel& model);

	private:
		/// En-tête de cuir : titre, classe et niveau, barre d'expérience, croix.
		void RenderHeader(const engine::client::UIModel& model, float width, float height);
		/// Rangée des grands onglets ; change m_activeTab au clic.
		void RenderTabs(float width, float height);
		void RenderEquipmentTab(const engine::client::UIModel& model);
		/// Colonne gauche : pièces portées, aperçu 3D, ceinture.
		void RenderPaperdoll(const engine::client::UIModel& model, float width, float height);
		/// Colonne centrale : attributs reçus du serveur.
		void RenderAttributes(const engine::client::UIModel& model, float width);
		/// Colonne droite : bourse, filtres, grille du sac, fiche de l'objet survolé.
		void RenderBag(const engine::client::UIModel& model, float width, float height);
		/// Infobulle d'un objet (nom, emplacement, bonus, comparaison avec la pièce portée).
		void ItemTooltip(const engine::client::UIModel& model, uint32_t itemId, const char* action) const;
		/// Objet porté à l'emplacement \p slot (0 = aucun).
		static uint32_t WornAt(const engine::client::UIModel& model, uint8_t slot);
		/// Dessine l'icône d'un objet dans un carré ; \return false si elle n'est pas disponible.
		bool DrawItemIcon(uint32_t itemId, float x, float y, float size) const;

		const engine::client::InventoryUiPresenter* m_inv = nullptr;
		const engine::items::ItemCatalog* m_itemCatalog = nullptr; ///< Chantier 2 SP-A
		PendingEquipAction m_pendingEquip{};                       ///< Chantier 2 SP-A
		std::vector<std::string> m_pendingBeltLayout;              ///< Rangée Ceinture (2026-07-21)
		bool m_beltLayoutDirty = false;                            ///< Vrai si layout modifié ce frame
		/// Retour joueur 2026-07-21 — message d'information temporaire affiché
		/// dans la fiche (ex. « Sac plein : impossible de retirer la ceinture »).
		std::string m_noticeText;
		double m_noticeUntil = 0.0; ///< Fin d'affichage (ImGui::GetTime()).
		engine::client::SkillIconCache* m_icons = nullptr;
		engine::render::ProfessionsImGuiRenderer* m_professions = nullptr;
		engine::render::GrimoireImGuiRenderer* m_grimoire = nullptr;
		engine::render::ClassSkillTreeImGuiRenderer* m_classTree = nullptr;
		const engine::client::ClassSkillTreeUiPresenter* m_treePresenter = nullptr;
		engine::render::ExploitsImGuiRenderer* m_exploits = nullptr; ///< SP2 anniversaires
		engine::render::race::RacePreviewViewport* m_raceViewport = nullptr;
		uint32_t m_viewportW = 0;
		uint32_t m_viewportH = 0;
		bool m_visible = false;
		std::unordered_map<uint32_t, std::vector<SellBackOffer>> m_sellBack; ///< fiche d'objet (maquette 18/12)
		std::string m_characterName; ///< en-tête F1 (maquette du 18/12/2026)
		std::string m_raceLabel;
		std::string m_factionLabel;
		Tab m_activeTab = Tab::Personnage;
		float m_previewYaw = 0.0f;            ///< Angle orbit du perso 3D (drag souris).
		engine::client::BagFilter m_bagFilter = engine::client::BagFilter::All;
		uint32_t m_focusItemId = 0;           ///< Dernier objet du sac survolé (fiche du bas).
	};
}
