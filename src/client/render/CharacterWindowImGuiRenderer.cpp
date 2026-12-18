#include "src/client/render/CharacterWindowImGuiRenderer.h"

#include "src/client/inventory/InventoryUi.h"
#include "src/client/render/ClassSkillTreeImGuiRenderer.h"
#include "src/client/render/ExploitsImGuiRenderer.h" // SP2 anniversaires (2026-07-18)
#include "src/client/render/GrimoireImGuiRenderer.h"
#include "src/client/render/ProfessionsImGuiRenderer.h"
#include "src/client/render/SkillIconCache.h"
#include "src/client/render/race/RacePreviewViewport.h"
#include "src/client/skills/ClassSkillTreeUi.h"
#include "src/client/ui_common/CurrencyFormat.h"
#include "src/client/ui_common/UIModel.h"
#include "src/shared/anniversary/CakeItemToken.h" // SP3 anniversaires (2026-07-18)
#include "src/shared/items/ItemCatalog.h"

#if defined(_WIN32)
#	include "imgui.h"
#	include "src/client/render/ImGuiWindowFocus.h"
#	include "src/client/render/LnParchment.h"

#include <algorithm>
#include <cstdio>
#include <string>

namespace engine::render
{
	using engine::items::EquipmentSlot;
	using parch::Type;

	namespace
	{
		/// Taille souhaitée de la fenêtre (px) ; réduite si l'écran est plus petit.
		constexpr float kWantedW = 1300.0f;
		constexpr float kWantedH = 840.0f;
		/// En dessous, le contenu défile au lieu de se tasser.
		constexpr float kMinW = 980.0f;
		constexpr float kMinH = 620.0f;
		/// Épaisseur du cadre de cuir autour de la page.
		constexpr float kFrame = 14.0f;

		/// Rapport largeur / hauteur pour lequel l'aperçu 3D est projeté (256 x 384, cf.
		/// RacePreviewViewport::RenderOffscreen). L'afficher autrement déforme le personnage.
		constexpr float kPreviewAspect = 256.0f / 384.0f;

		// Chantier 2 SP-A — libellé français d'un slot d'équipement (l'enum ToString
		// renvoie des tokens anglais réservés au wire/JSON).
		const char* SlotLabelFr(EquipmentSlot slot)
		{
			switch (slot)
			{
			case EquipmentSlot::Head:     return "Tête";
			case EquipmentSlot::Chest:    return "Torse";
			case EquipmentSlot::Legs:     return "Jambes";
			case EquipmentSlot::Feet:     return "Pieds";
			case EquipmentSlot::Hands:    return "Mains";
			case EquipmentSlot::MainHand: return "Main droite";
			case EquipmentSlot::OffHand:  return "Main gauche";
			case EquipmentSlot::Amulet:   return "Amulette";
			case EquipmentSlot::Ring1:    return "Anneau 1";
			case EquipmentSlot::Ring2:    return "Anneau 2";
			case EquipmentSlot::Waist:    return "Taille";
			default:                      return "?";
			}
		}

		/// Infobulle à largeur bornée, dans la police de texte.
		void BeginParchTooltip()
		{
			ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14.0f, 10.0f));
			ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.0f);
			ImGui::PushStyleVar(ImGuiStyleVar_PopupBorderSize, 1.0f);
			ImGui::BeginTooltip();
			ImGui::PushTextWrapPos(340.0f);
		}
		void EndParchTooltip()
		{
			ImGui::PopTextWrapPos();
			ImGui::EndTooltip();
			ImGui::PopStyleVar(3);
		}
	}

	void CharacterWindowImGuiRenderer::Bind(const engine::client::InventoryUiPresenter* inv,
		engine::client::SkillIconCache* icons,
		engine::render::ProfessionsImGuiRenderer* professions,
		engine::render::GrimoireImGuiRenderer* grimoire,
		engine::render::ClassSkillTreeImGuiRenderer* classTree,
		const engine::client::ClassSkillTreeUiPresenter* treePresenter)
	{
		m_inv = inv;
		m_icons = icons;
		m_professions = professions;
		m_grimoire = grimoire;
		m_classTree = classTree;
		m_treePresenter = treePresenter;
	}

	uint32_t CharacterWindowImGuiRenderer::WornAt(const engine::client::UIModel& model, uint8_t slot)
	{
		for (const engine::server::EquipmentEntry& e : model.equipment)
			if (e.slot == slot)
				return e.itemId;
		return 0u;
	}

	bool CharacterWindowImGuiRenderer::DrawItemIcon(uint32_t itemId, float x, float y, float size) const
	{
		const engine::items::ItemDefinition* def = (m_itemCatalog != nullptr) ? m_itemCatalog->Find(itemId) : nullptr;
		if (def == nullptr || m_icons == nullptr || def->iconPath.empty())
			return false;
		const uint64_t tex = m_icons->GetOrLoad(def->iconPath);
		if (tex == 0)
			return false;
		ImGui::GetWindowDrawList()->AddImageRounded(static_cast<ImTextureID>(tex), ImVec2(x, y),
			ImVec2(x + size, y + size), ImVec2(0, 0), ImVec2(1, 1), IM_COL32_WHITE, 4.0f);
		return true;
	}

	void CharacterWindowImGuiRenderer::ItemTooltip(const engine::client::UIModel& model, uint32_t itemId, const char* action) const
	{
		const engine::items::ItemDefinition* def = (m_itemCatalog != nullptr) ? m_itemCatalog->Find(itemId) : nullptr;
		BeginParchTooltip();
		parch::Push(Type::Title);
		ImGui::TextUnformatted((def != nullptr && !def->name.empty()) ? def->name.c_str() : ("Objet n° " + std::to_string(itemId)).c_str());
		ImGui::PopFont();
		if (def != nullptr)
		{
			if (def->IsEquippable())
				ImGui::TextDisabled("%s", SlotLabelFr(def->slot));
			if (!def->description.empty())
				ImGui::TextUnformatted(def->description.c_str());
			for (const engine::client::StatDelta& d : engine::client::CompareBonus(def->bonus, {}))
				ImGui::Text("%s %s", d.label.c_str(), engine::client::FormatDelta(d).c_str());
			// Comparaison avec la pièce portée, sauf si c'est elle qu'on survole.
			const uint32_t wornId = def->IsEquippable() ? WornAt(model, static_cast<uint8_t>(def->slot)) : 0u;
			const engine::items::ItemDefinition* worn = (wornId != 0u && wornId != itemId) ? m_itemCatalog->Find(wornId) : nullptr;
			if (worn != nullptr)
			{
				ImGui::Separator();
				ImGui::TextDisabled("À la place de : %s", worn->name.c_str());
				for (const engine::client::StatDelta& d : engine::client::CompareBonus(def->bonus, worn->bonus))
				{
					ImGui::PushStyleColor(ImGuiCol_Text, d.value > 0.0f ? parch::Good() : parch::kSeal);
					ImGui::Text("%s %s", d.label.c_str(), engine::client::FormatDelta(d).c_str());
					ImGui::PopStyleColor();
				}
			}
		}
		if (action != nullptr && action[0] != '\0')
		{
			ImGui::Separator();
			ImGui::TextDisabled("%s", action);
		}
		EndParchTooltip();
	}

	void CharacterWindowImGuiRenderer::Render(const engine::client::UIModel& model)
	{
		if (!m_visible)
			return;

		const float vpW = (m_viewportW > 0) ? static_cast<float>(m_viewportW) : 1280.0f;
		const float vpH = (m_viewportH > 0) ? static_cast<float>(m_viewportH) : 720.0f;
		const float winW = std::min(kWantedW, vpW * 0.96f);
		const float winH = std::min(kWantedH, vpH * 0.94f);
		ImGui::SetNextWindowPos(ImVec2((vpW - winW) * 0.5f, (vpH - winH) * 0.45f), ImGuiCond_FirstUseEver);
		ImGui::SetNextWindowSize(ImVec2(winW, winH), ImGuiCond_FirstUseEver);
		ImGui::SetNextWindowSizeConstraints(ImVec2(std::min(kMinW, winW), std::min(kMinH, winH)), ImVec2(vpW, vpH));

		parch::PushStyle();
		parch::Push(Type::Body);
		// Identifiant « v2 » : la taille mémorisée de l'ancienne fenêtre (1120 x 740) n'est pas reprise.
		{ static int s_lastDrawnFrame = -10; engine::client::FocusWindowOnOpen(s_lastDrawnFrame); } // HUD-09
		if (ImGui::Begin("Personnage###ln_character_window_v2", &m_visible,
			ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse))
		{
			ImDrawList* dl = ImGui::GetWindowDrawList();
			const ImVec2 w0 = ImGui::GetWindowPos();
			const ImVec2 ws = ImGui::GetWindowSize();
			const ImVec2 w1(w0.x + ws.x, w0.y + ws.y);
			dl->AddRectFilled(w0, w1, parch::kLeather, 12.0f);
			dl->AddRect(w0, w1, parch::kLeatherEdge, 12.0f, 0, 3.0f);
			dl->AddRect(ImVec2(w0.x + 4, w0.y + 4), ImVec2(w1.x - 4, w1.y - 4), parch::Gold(), 10.0f, 0, 1.5f);

			constexpr float kHeaderH = 58.0f;
			constexpr float kTabsH = 60.0f;
			ImGui::SetCursorScreenPos(ImVec2(w0.x + kFrame, w0.y + 6.0f));
			RenderHeader(model, ws.x - 2.0f * kFrame, kHeaderH);

			// Page parchemin, dessinée AVANT les onglets : l'onglet actif recouvre son bord.
			const ImVec2 p0(w0.x + kFrame, w0.y + 6.0f + kHeaderH + kTabsH);
			const ImVec2 p1(w1.x - kFrame, w1.y - kFrame);
			dl->AddRectFilled(p0, p1, parch::Page(), 8.0f);
			dl->AddRect(p0, p1, parch::Gold(), 8.0f, 0, 2.0f);
			ImGui::SetCursorScreenPos(ImVec2(p0.x + 8.0f, p0.y - kTabsH));
			RenderTabs(p1.x - p0.x - 16.0f, kTabsH);

			constexpr float kPad = 20.0f;
			ImGui::SetCursorScreenPos(ImVec2(p0.x + kPad, p0.y + kPad - 4.0f));
			ImGui::BeginChild("##ln_character_page", ImVec2(p1.x - p0.x - 2.0f * kPad, p1.y - p0.y - 2.0f * kPad + 6.0f), false);
			switch (m_activeTab)
			{
			case Tab::Personnage:
				RenderEquipmentTab(model);
				break;
			case Tab::Metiers:
				if (m_professions)
					m_professions->RenderEmbedded(model);
				break;
			case Tab::Techniques:
				if (m_grimoire)
				{
					m_grimoire->SetEmbedded(true);
					m_grimoire->Render();
				}
				break;
			case Tab::Arbre:
				if (m_classTree)
				{
					m_classTree->SetEmbedded(true);
					m_classTree->Render();
				}
				break;
			case Tab::Exploits:
				if (m_exploits)
				{
					m_exploits->SetEmbedded(true);
					m_exploits->Render();
				}
				break;
			}
			ImGui::EndChild();

			// Maquette du 18/12/2026 : rappel des raccourcis dans le cadre de cuir, sous la page.
			{
				const char* hint = "F1 fermer \xC2\xB7 Ctrl+Tab onglet suivant";
				const ImVec2 hs = parch::Measure(Type::Small, hint);
				parch::Text(dl, Type::Small, ImVec2(p1.x - hs.x - 6.0f, p1.y + (kFrame - hs.y) * 0.5f - 1.0f),
					parch::kOnLeather, hint);
			}
			// Ctrl+Tab : onglet suivant (Maj+Ctrl+Tab : précédent), fenêtre au premier plan seulement.
			if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && ImGui::GetIO().KeyCtrl
				&& ImGui::IsKeyPressed(ImGuiKey_Tab, false))
			{
				const int count = (m_exploits != nullptr) ? 5 : 4;
				const int step = ImGui::GetIO().KeyShift ? count - 1 : 1;
				m_activeTab = static_cast<Tab>((static_cast<int>(m_activeTab) + step) % count);
			}
		}
		ImGui::End();
		ImGui::PopFont();
		parch::PopStyle();
	}

	void CharacterWindowImGuiRenderer::RenderHeader(const engine::client::UIModel& model, float width, float height)
	{
		ImDrawList* dl = ImGui::GetWindowDrawList();
		const ImVec2 p = ImGui::GetCursorScreenPos();
		const float midY = p.y + height * 0.5f;
		const engine::client::UIPlayerStats& ps = model.playerStats;

		// Atelier du 18/12/2026 (maquette F1 validée) : médaillon du niveau, nom du personnage
		// et ligne « Classe · Race · Faction » (avant : « Personnage » et « Guerrier, niveau 2 »).
		const float medR = std::min(22.0f, height * 0.42f);
		const ImVec2 medC(p.x + 8.0f + medR, midY);
		dl->AddCircleFilled(medC, medR, parch::kSealDark, 32);
		dl->AddCircle(medC, medR, parch::Gold(), 32, 2.0f);
		dl->AddCircle(medC, medR - 4.0f, IM_COL32(227, 194, 122, 110), 32, 1.0f);
		const std::string levelTxt = ps.level > 0u ? std::to_string(ps.level) : std::string("-");
		parch::TextCenter(dl, Type::Title, medC.x, medC.y - parch::Measure(Type::Title, levelTxt.c_str()).y * 0.5f,
			parch::kSealText, levelTxt.c_str(), true);

		const float textX = medC.x + medR + 14.0f;
		const std::string name = m_characterName.empty() ? std::string("Personnage") : m_characterName;
		std::string who = engine::client::ClassDisplayName(model.classId);
		for (const std::string* part : { &m_raceLabel, &m_factionLabel })
			if (!part->empty())
				who += (who.empty() ? "" : " \xC2\xB7 ") + *part;
		const ImVec2 nameSz = parch::Measure(Type::Title, name.c_str());
		const ImVec2 whoSz = parch::Measure(Type::Small, who.c_str());
		const float blockH = nameSz.y + 2.0f + whoSz.y;
		parch::Text(dl, Type::Title, ImVec2(textX, midY - blockH * 0.5f), parch::kGoldLight, name.c_str(), true);
		parch::Text(dl, Type::Small, ImVec2(textX, midY - blockH * 0.5f + nameSz.y + 2.0f), parch::kOnLeather, who.c_str());

		// Croix de fermeture.
		constexpr float kClose = 40.0f;
		const ImVec2 c0(p.x + width - kClose - 4.0f, midY - kClose * 0.5f);
		ImGui::SetCursorScreenPos(c0);
		if (ImGui::InvisibleButton("##fermer_personnage", ImVec2(kClose, kClose)))
			m_visible = false;
		const bool hovered = ImGui::IsItemHovered();
		dl->AddRectFilled(c0, ImVec2(c0.x + kClose, c0.y + kClose), hovered ? parch::kSeal : parch::kLeatherSoft, 6.0f);
		dl->AddRect(c0, ImVec2(c0.x + kClose, c0.y + kClose), parch::Gold(), 6.0f);
		parch::DrawIcon(dl, parch::Icon::Cross, ImVec2(c0.x + kClose * 0.5f, midY), 22.0f, parch::kGoldLight, 2.0f);

		// Barre d'expérience.
		if (ps.hasXp)
		{
			const bool cap = ps.xpForNextLevel == 0u;
			const float frac = cap ? 1.0f : static_cast<float>(ps.xpIntoLevel) / static_cast<float>(ps.xpForNextLevel);
			char txt[64];
			if (cap)
				std::snprintf(txt, sizeof(txt), "Niveau maximal");
			else
				std::snprintf(txt, sizeof(txt), "Expérience %u / %u", ps.xpIntoLevel, ps.xpForNextLevel);
			const float gaugeW = std::min(260.0f, width * 0.2f);
			const float gx = c0.x - 18.0f - gaugeW;
			parch::Gauge(dl, ImVec2(gx, midY - 5.0f), ImVec2(gaugeW, 10.0f), frac, parch::kGoldLight, IM_COL32(18, 11, 6, 255));
			parch::TextRight(dl, Type::Small, gx - 12.0f, midY - parch::Measure(Type::Small, txt).y * 0.5f, parch::kOnLeather, txt);
		}
	}

	void CharacterWindowImGuiRenderer::RenderTabs(float width, float height)
	{
		const ImVec2 p = ImGui::GetCursorScreenPos();
		const uint32_t pending = (m_treePresenter != nullptr)
			? engine::client::CountPendingSkillChoices(m_treePresenter->GetState()) : 0u;
		struct Def { Tab tab; parch::Icon icon; const char* label; const char* id; uint32_t badge; };
		const Def defs[] = {
			{ Tab::Personnage, parch::Icon::Shield, "Équipement", "##onglet_equipement", 0u },
			{ Tab::Metiers,    parch::Icon::Anvil,  "Métiers",    "##onglet_metiers",    0u },
			{ Tab::Techniques, parch::Icon::Book,   "Techniques", "##onglet_techniques", 0u },
			{ Tab::Arbre,      parch::Icon::Tree,   "Arbre",      "##onglet_arbre",      pending },
			{ Tab::Exploits,   parch::Icon::Medal,  "Exploits",   "##onglet_exploits",   0u },
		};
		const int count = (m_exploits != nullptr) ? 5 : 4; // SP2 — onglet absent sans renderer
		constexpr float kGap = 6.0f;
		const float tabW = (width - kGap * static_cast<float>(count - 1)) / static_cast<float>(count);
		Tab next = m_activeTab;
		for (int i = 0; i < count; ++i)
			if (parch::Tab(defs[i].id, defs[i].icon, defs[i].label, m_activeTab == defs[i].tab, defs[i].badge,
				ImVec2(p.x + static_cast<float>(i) * (tabW + kGap), p.y), ImVec2(tabW, height)))
				next = defs[i].tab;
		m_activeTab = next;
	}

	void CharacterWindowImGuiRenderer::RenderEquipmentTab(const engine::client::UIModel& model)
	{
		const ImVec2 avail = ImGui::GetContentRegionAvail();
		const float gap = 24.0f;
		const float leftW = std::clamp(avail.x * 0.36f, 330.0f, 470.0f);
		const float midW = std::clamp(avail.x * 0.19f, 190.0f, 260.0f);
		const float rightW = avail.x - leftW - midW - 2.0f * gap;
		const ImGuiWindowFlags noScroll = ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse;

		ImGui::BeginChild("##ln_char_left", ImVec2(leftW, 0.0f), false, noScroll);
		RenderPaperdoll(model, leftW, avail.y);
		ImGui::EndChild();
		ImGui::SameLine(0.0f, gap);
		ImGui::BeginChild("##ln_char_mid", ImVec2(midW, 0.0f), false);
		RenderAttributes(model, midW);
		ImGui::EndChild();
		ImGui::SameLine(0.0f, gap);
		ImGui::BeginChild("##ln_char_right", ImVec2(rightW, 0.0f), false, noScroll);
		RenderBag(model, rightW, avail.y);
		ImGui::EndChild();
	}

	void CharacterWindowImGuiRenderer::RenderPaperdoll(const engine::client::UIModel& model, float width, float height)
	{
		ImDrawList* dl = ImGui::GetWindowDrawList();
		uint32_t worn[engine::items::kEquipSlotCount + 1] = {};
		size_t wornCount = 0;
		for (const engine::server::EquipmentEntry& e : model.equipment)
			if (e.slot >= 1u && e.slot <= engine::items::kEquipSlotCount)
			{
				worn[e.slot] = e.itemId;
				if (e.itemId != 0u)
					++wornCount;
			}
		char note[48];
		std::snprintf(note, sizeof(note), "%zu pièce%s sur %zu", wornCount, wornCount > 1u ? "s" : "",
			static_cast<size_t>(engine::items::kEquipSlotCount));
		const float top0 = ImGui::GetCursorScreenPos().y;
		parch::Section("Équipement", note, width);
		const ImVec2 o = ImGui::GetCursorScreenPos();
		const float used = o.y - top0;

		// Six emplacements à gauche, cinq à droite, l'aperçu au centre ; ceinture dessous.
		constexpr float kGap = 9.0f;
		constexpr float kBeltH = 78.0f;
		const float cell = std::clamp((height - used - kBeltH - 5.0f * kGap) / 6.0f, 40.0f, 78.0f);
		const float bandH = 6.0f * cell + 5.0f * kGap;

		auto drawEquipCell = [&](EquipmentSlot es, float x0, float y0)
		{
			const size_t slot = static_cast<size_t>(es);
			const uint32_t itemId = worn[slot];
			const bool occ = itemId != 0u;
			const bool isWaist = es == EquipmentSlot::Waist;
			ImGui::SetCursorScreenPos(ImVec2(x0, y0));
			char cellId[24];
			std::snprintf(cellId, sizeof(cellId), "##eqcell%zu", slot);
			ImGui::InvisibleButton(cellId, ImVec2(cell, cell));
			const bool hovered = ImGui::IsItemHovered();
			// Emplacement visé par l'objet survolé dans le sac : mis en valeur.
			const engine::items::ItemDefinition* focus = (m_itemCatalog != nullptr && m_focusItemId != 0u)
				? m_itemCatalog->Find(m_focusItemId) : nullptr;
			const bool targeted = focus != nullptr && focus->IsEquippable() && focus->slot == es;
			// Retour joueur 2026-07-21 — la case Taille reste verte, comme la rangée Ceinture
			// et la barre du HUD : le lien entre l'objet et ses cases se voit.
			parch::Slot(dl, ImVec2(x0, y0), cell, occ, hovered || targeted, isWaist ? parch::Good() : 0u);
			if (!occ || !DrawItemIcon(itemId, x0 + 3.0f, y0 + 3.0f, cell - 6.0f))
			{
				const char* txt = SlotLabelFr(es);
				const ImVec2 ts = parch::Measure(Type::Small, txt, cell - 8.0f);
				const float tx = x0 + (cell - std::min(ts.x, cell - 8.0f)) * 0.5f;
				parch::Text(dl, Type::Small, ImVec2(tx, y0 + (cell - ts.y) * 0.5f), occ ? parch::kOnLeather : parch::InkSoft(), txt, false, cell - 8.0f);
			}
			if (hovered)
			{
				if (occ)
					ItemTooltip(model, itemId, isWaist ? "Clic : retirer. Ses cases de ceinture disparaissent." : "Clic : retirer");
				else
				{
					BeginParchTooltip();
					ImGui::TextUnformatted(SlotLabelFr(es));
					ImGui::TextDisabled("%s", isWaist ? "Glissez une ceinture ici : elle donne ses cases à la barre d'objets." : "Glissez un objet du sac ici.");
					EndParchTooltip();
				}
			}
			// Clic simple (relâché sur la cellule, hors glisser) => déséquiper.
			if (occ && hovered && ImGui::IsMouseReleased(ImGuiMouseButton_Left) && ImGui::GetDragDropPayload() == nullptr)
			{
				// Retour joueur 2026-07-21 — pré-vérification « sac plein » : s'il n'existe ni pile
				// du même objet ni case libre, on n'envoie RIEN et on affiche le motif (le serveur a
				// la même garde).
				bool bagHasRoom = m_inv == nullptr; // sans état de sac : laisser le serveur trancher.
				if (m_inv != nullptr)
					for (const engine::client::InventorySlotState& is : m_inv->GetState().slots)
						if (!is.occupied || is.itemId == itemId)
						{
							bagHasRoom = true;
							break;
						}
				if (bagHasRoom)
					m_pendingEquip = PendingEquipAction{ PendingEquipAction::Kind::Unequip, 0u, static_cast<uint8_t>(slot) };
				else
				{
					m_noticeText = isWaist ? "Sac plein : impossible de retirer la ceinture." : "Sac plein : impossible de retirer cet objet.";
					m_noticeUntil = ImGui::GetTime() + 4.0;
				}
			}
			// Glisser-déposer : le serveur reste autoritaire (choisit l'emplacement réel et
			// valide la possession), on émet seulement l'intention.
			if (ImGui::BeginDragDropTarget())
			{
				if (const ImGuiPayload* pl = ImGui::AcceptDragDropPayload("LN_EQUIP_ITEM"))
					if (pl->DataSize == static_cast<int>(sizeof(uint32_t)))
						m_pendingEquip = PendingEquipAction{ PendingEquipAction::Kind::Equip, *static_cast<const uint32_t*>(pl->Data), 0u };
				ImGui::EndDragDropTarget();
			}
		};

		// Retour de test 2026-07-21 — main gauche (bouclier) à gauche, main droite (arme) à droite.
		const EquipmentSlot leftColumn[6] = { EquipmentSlot::Head, EquipmentSlot::Chest, EquipmentSlot::Legs,
			EquipmentSlot::Feet, EquipmentSlot::OffHand, EquipmentSlot::Waist };
		const EquipmentSlot rightColumn[5] = { EquipmentSlot::MainHand, EquipmentSlot::Hands, EquipmentSlot::Amulet,
			EquipmentSlot::Ring1, EquipmentSlot::Ring2 };
		for (int i = 0; i < 6; ++i)
			drawEquipCell(leftColumn[i], o.x, o.y + static_cast<float>(i) * (cell + kGap));
		for (int i = 0; i < 5; ++i)
			drawEquipCell(rightColumn[i], o.x + width - cell, o.y + static_cast<float>(i) * (cell + kGap));

		// Niche de l'aperçu 3D : arche claire, personnage en pied, tournable à la souris.
		const ImVec2 n0(o.x + cell + 10.0f, o.y);
		const ImVec2 n1(o.x + width - cell - 10.0f, o.y + bandH);
		const float nicheW = std::max(60.0f, n1.x - n0.x);
		const float arch = std::min(nicheW * 0.5f, bandH * 0.3f);
		const uint64_t tex = (m_raceViewport != nullptr) ? m_raceViewport->GetImguiTextureId() : 0u;
		if (tex != 0u)
		{
			// Recadrage : l'image est projetée en 2:3 ; on n'en montre que la bande centrale qui
			// tient dans la niche, ou on réduit la hauteur si la niche est plus large.
			const float ratio = (nicheW / bandH) / kPreviewAspect;
			const float u = ratio < 1.0f ? ratio : 1.0f;
			const float v = ratio < 1.0f ? 1.0f : 1.0f / ratio;
			dl->AddImageRounded(static_cast<ImTextureID>(tex), n0, n1,
				ImVec2(0.5f - u * 0.5f, 0.5f - v * 0.5f), ImVec2(0.5f + u * 0.5f, 0.5f + v * 0.5f),
				IM_COL32_WHITE, arch, ImDrawFlags_RoundCornersTop);
			ImGui::SetCursorScreenPos(n0);
			ImGui::InvisibleButton("##apercu_3d", ImVec2(nicheW, bandH));
			m_raceViewport->SetAutoOrbit(false);
			if (ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Left))
				m_previewYaw += ImGui::GetIO().MouseDelta.x * 0.012f;
			if (ImGui::IsItemHovered() && !ImGui::IsItemActive())
			{
				BeginParchTooltip();
				ImGui::TextDisabled("Glissez pour tourner le personnage");
				EndParchTooltip();
			}
			m_raceViewport->SetOrbitYaw(m_previewYaw);
		}
		else
		{
			dl->AddRectFilled(n0, n1, parch::RowActive(), arch, ImDrawFlags_RoundCornersTop);
			parch::TextCenter(dl, Type::Small, (n0.x + n1.x) * 0.5f, (n0.y + n1.y) * 0.5f, parch::InkSoft(), "Aperçu indisponible");
		}
		dl->AddRect(n0, n1, parch::Gold(), arch, ImDrawFlags_RoundCornersTop, 2.0f);

		// Rangée Ceinture (retour joueur 2026-07-21) : cases de la barre d'objets, cibles de
		// glisser-déposer depuis le sac (LN_EQUIP_ITEM) et réorganisables (LN_BELT_MOVE, partagé
		// avec la barre du HUD). Ici on organise ; l'utilisation reste sur le HUD.
		const float beltY = o.y + bandH + 12.0f;
		const std::vector<std::string>& belt = model.playerStats.beltLayout;
		if (!m_noticeText.empty() && ImGui::GetTime() < m_noticeUntil)
		{
			parch::Text(dl, Type::Small, ImVec2(o.x, beltY + 4.0f), parch::kSeal, m_noticeText.c_str(), true, width);
			return;
		}
		parch::Text(dl, Type::Title, ImVec2(o.x, beltY + 4.0f), parch::Good(), "Ceinture", true);
		if (belt.empty())
		{
			parch::Text(dl, Type::Small, ImVec2(o.x, beltY + 30.0f), parch::InkSoft(), "Aucune ceinture portée : équipez-en une à la taille.");
			return;
		}
		const size_t n = belt.size();
		size_t freeCount = 0;
		for (const std::string& s : belt)
			if (s.empty())
				++freeCount;
		char cap[48];
		std::snprintf(cap, sizeof(cap), "%zu place%s libre%s sur %zu", freeCount, freeCount > 1u ? "s" : "", freeCount > 1u ? "s" : "", n);
		const float labelW = std::max(parch::Measure(Type::Small, cap).x, parch::Measure(Type::Title, "Ceinture").x) + 14.0f;
		parch::Text(dl, Type::Small, ImVec2(o.x, beltY + 30.0f), parch::InkSoft(), cap);
		// Jusqu'à 12 cases : deux rangées au-delà de 6, pour garder des icônes lisibles.
		const size_t perRow = n > 6u ? 6u : n;
		const size_t rows = (n + perRow - 1u) / perRow;
		constexpr float kBeltGap = 5.0f;
		const float bw = (width - labelW - kBeltGap * static_cast<float>(perRow - 1u)) / static_cast<float>(perRow);
		const float bh = (kBeltH - 14.0f - kBeltGap * static_cast<float>(rows - 1u)) / static_cast<float>(rows);
		const float bcell = std::clamp(std::min(bw, bh), 20.0f, 56.0f);
		const float bx = o.x + width - static_cast<float>(perRow) * bcell - static_cast<float>(perRow - 1u) * kBeltGap;
		std::vector<std::string> newBelt(belt.begin(), belt.end());
		bool beltEdited = false;
		for (size_t bi = 0; bi < n; ++bi)
		{
			const ImVec2 b0(bx + static_cast<float>(bi % perRow) * (bcell + kBeltGap), beltY + static_cast<float>(bi / perRow) * (bcell + kBeltGap));
			uint32_t beltItemId = 0u;
			const bool occ = engine::anniversary::ParseItemToken(belt[bi], beltItemId);
			const engine::items::ItemDefinition* bdef = (occ && m_itemCatalog != nullptr) ? m_itemCatalog->Find(beltItemId) : nullptr;
			ImGui::SetCursorScreenPos(b0);
			char beltId[32];
			std::snprintf(beltId, sizeof(beltId), "##fbelt%zu", bi);
			ImGui::InvisibleButton(beltId, ImVec2(bcell, bcell));
			const bool hovered = ImGui::IsItemHovered();
			parch::Slot(dl, b0, bcell, occ, hovered, parch::Good());
			uint32_t qty = 0u; // quantité restante en sac (somme des piles)
			if (occ)
			{
				if (m_inv != nullptr)
					for (const engine::client::InventorySlotState& is : m_inv->GetState().slots)
						if (is.occupied && is.itemId == beltItemId)
							qty += is.quantity;
				const bool icon = DrawItemIcon(beltItemId, b0.x + 2.0f, b0.y + 2.0f, bcell - 4.0f);
				if (!icon && bdef != nullptr)
					parch::Text(dl, Type::Small, ImVec2(b0.x + 4.0f, b0.y + 2.0f), parch::kOnLeather, parch::Fit(Type::Small, bdef->name, bcell - 8.0f).c_str());
				char q[12];
				std::snprintf(q, sizeof(q), "%u", qty);
				const ImVec2 qs = parch::Measure(Type::Small, q);
				dl->AddRectFilled(ImVec2(b0.x + bcell - qs.x - 8.0f, b0.y + bcell - qs.y), ImVec2(b0.x + bcell - 2.0f, b0.y + bcell - 2.0f), IM_COL32(26, 17, 10, 215), 3.0f);
				parch::Text(dl, Type::Small, ImVec2(b0.x + bcell - qs.x - 5.0f, b0.y + bcell - qs.y - 1.0f), qty > 0u ? parch::kSealText : IM_COL32(255, 140, 120, 255), q);
			}
			if (occ && ImGui::BeginDragDropSource(ImGuiDragDropFlags_None))
			{
				const int fromIndex = static_cast<int>(bi);
				ImGui::SetDragDropPayload("LN_BELT_MOVE", &fromIndex, sizeof(int));
				ImGui::TextUnformatted((bdef != nullptr && !bdef->name.empty()) ? bdef->name.c_str() : "Objet");
				ImGui::EndDragDropSource();
			}
			if (ImGui::BeginDragDropTarget())
			{
				if (const ImGuiPayload* mv = ImGui::AcceptDragDropPayload("LN_BELT_MOVE"))
					if (mv->DataSize == static_cast<int>(sizeof(int)))
					{
						const int from = *static_cast<const int*>(mv->Data);
						if (from >= 0 && from < static_cast<int>(newBelt.size()) && from != static_cast<int>(bi))
						{
							std::swap(newBelt[static_cast<size_t>(from)], newBelt[bi]);
							beltEdited = true;
						}
					}
				if (const ImGuiPayload* it = ImGui::AcceptDragDropPayload("LN_EQUIP_ITEM"))
					if (it->DataSize == static_cast<int>(sizeof(uint32_t)))
					{
						const std::string token = engine::anniversary::MakeItemToken(*static_cast<const uint32_t*>(it->Data));
						if (std::find(newBelt.begin(), newBelt.end(), token) == newBelt.end())
						{
							newBelt[bi] = token;
							beltEdited = true;
						}
					}
				ImGui::EndDragDropTarget();
			}
			if (occ && hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Right))
			{
				newBelt[bi].clear();
				beltEdited = true;
			}
			if (hovered)
			{
				if (occ)
					ItemTooltip(model, beltItemId, "Glisser : déplacer. Clic droit : retirer. Utilisation : Maj + 1 à 9.");
				else
				{
					BeginParchTooltip();
					ImGui::TextDisabled("Case libre : glissez un consommable du sac ici.");
					EndParchTooltip();
				}
			}
		}
		if (beltEdited)
		{
			m_pendingBeltLayout = std::move(newBelt);
			m_beltLayoutDirty = true;
		}
	}

	void CharacterWindowImGuiRenderer::RenderAttributes(const engine::client::UIModel& model, float width)
	{
		const engine::client::UIPlayerStats& ps = model.playerStats;
		parch::Section("Attributs", nullptr, width);
		ImDrawList* dl = ImGui::GetWindowDrawList();
		if (!ps.hasSheet)
		{
			ImGui::TextDisabled("En attente du serveur...");
			return;
		}
		const float lineH = parch::Measure(Type::Body, "Ag").y + 7.0f;
		auto group = [&](const char* title)
		{
			const ImVec2 p = ImGui::GetCursorScreenPos();
			parch::Text(dl, Type::Title, ImVec2(p.x, p.y + 6.0f), IM_COL32(122, 74, 18, 255), title, true);
			ImGui::Dummy(ImVec2(width, parch::Measure(Type::Title, title).y + 6.0f));
		};
		auto row = [&](const char* label, const std::string& value)
		{
			const ImVec2 p = ImGui::GetCursorScreenPos();
			parch::Text(dl, Type::Body, p, parch::Ink(), label);
			parch::TextRight(dl, Type::Body, p.x + width - 4.0f, p.y, parch::Ink(), value.c_str(), true);
			ImGui::Dummy(ImVec2(width, lineH - ImGui::GetStyle().ItemSpacing.y));
		};
		// Nombre à \p dec décimales, virgule française, suivi de l'unité.
		auto num = [](float v, int dec, const char* unit)
		{
			char buf[32];
			std::snprintf(buf, sizeof(buf), "%.*f", dec, static_cast<double>(v));
			std::string s(buf);
			std::replace(s.begin(), s.end(), '.', ',');
			return s + unit;
		};
		group("Vitalité");
		// PV : sheetMaxHealth (PlayerStats) ; maxHealth suit le snapshot et peut rester 0 hors combat.
		row("Points de vie", std::to_string(ps.sheetMaxHealth));
		row("Ressource", std::to_string(ps.secondaryResourceMax));
		row("Endurance", std::to_string(ps.staminaMax));
		group("Combat");
		row("Dégâts", std::to_string(ps.damage));
		row("Précision", num(ps.accuracy, 0, " %"));
		if (ps.range > 0.0f)
			row("Portée", num(ps.range, 1, " m"));
		row("Coup critique", num(ps.critRate, 1, " %"));
		row("Multiplicateur critique", "\xC3\x97" + num(ps.critMult, 2, "")); // maquette du 18/12/2026
		group("Déplacement");
		row("Marche", num(ps.speedWalk, 1, " m/s"));
		row("Course", num(ps.speedRun, 1, " m/s"));
		row("Sprint", num(ps.speedSprint, 1, " m/s"));
		group("Sens");
		row("Perception", num(ps.perception, 0, ""));
		row("Discrétion", num(ps.stealth, 0, ""));
		// Maquette du 18/12/2026 : rappel de la comparaison (fiche de l'objet survolé, sous le sac).
		group("Comparaison");
		{
			const ImVec2 p = ImGui::GetCursorScreenPos();
			const char* note = "Survolez un objet du sac : la fiche sous le sac indique ce que vous gagnez ou perdez en l'équipant.";
			parch::Text(dl, Type::Small, p, parch::InkSoft(), note, false, width - 4.0f);
			ImGui::Dummy(ImVec2(width, parch::Measure(Type::Small, note, width - 4.0f).y + 4.0f));
		}
	}

	void CharacterWindowImGuiRenderer::RenderBag(const engine::client::UIModel& model, float width, float height)
	{
		ImDrawList* dl = ImGui::GetWindowDrawList();
		const ImVec2 top = ImGui::GetCursorScreenPos();

		// Titre « Sac » + occupation à gauche, bourse à droite (base = bronze, CurrencyFormat.h).
		size_t occupied = 0, total = 0;
		if (m_inv != nullptr)
		{
			total = m_inv->GetState().slots.size();
			for (const engine::client::InventorySlotState& s : m_inv->GetState().slots)
				if (s.occupied && s.itemId != 0u)
					++occupied;
		}
		parch::Section("Sac", nullptr, width);
		const float titleH = parch::Measure(Type::Title, "Sac").y;
		char occ[48];
		std::snprintf(occ, sizeof(occ), "%zu case%s sur %zu", occupied, occupied > 1u ? "s" : "", total);
		parch::Text(dl, Type::Small, ImVec2(top.x + parch::Measure(Type::Title, "Sac").x + 12.0f, top.y + (titleH - parch::Measure(Type::Small, occ).y) * 0.5f + 1.0f), parch::InkSoft(), occ);
		{
			const engine::client::CoinBreakdown coins = engine::client::SplitCoins(model.wallet.gold);
			struct Coin { uint32_t amount; ImU32 fill; const char* name; };
			const Coin list[3] = {
				{ coins.bronze, IM_COL32(205, 127, 50, 255), "bronze" },
				{ coins.silver, IM_COL32(212, 215, 220, 255), "argent" },
				{ coins.gold,   IM_COL32(232, 185, 35, 255), "or" } };
			float x = top.x + width;
			const float cy = top.y + titleH * 0.5f;
			for (const Coin& c : list) // de droite à gauche
			{
				const std::string txt = std::to_string(c.amount);
				const ImVec2 ts = parch::Measure(Type::Body, txt.c_str());
				x -= ts.x;
				parch::Text(dl, Type::Body, ImVec2(x, cy - ts.y * 0.5f), parch::Ink(), txt.c_str(), true);
				x -= 12.0f;
				dl->AddCircleFilled(ImVec2(x, cy), 7.5f, c.fill);
				dl->AddCircle(ImVec2(x, cy), 7.5f, parch::Ink(), 0, 1.0f);
				x -= 20.0f;
			}
		}

		// Filtres.
		const float filtersX = ImGui::GetCursorScreenPos().x;
		for (int f = 0; f < static_cast<int>(engine::client::BagFilter::Count); ++f)
		{
			const auto filter = static_cast<engine::client::BagFilter>(f);
			const char* label = engine::client::BagFilterLabel(filter);
			const float w = parch::Measure(Type::Small, label).x + 22.0f;
			if (f > 0)
			{
				ImGui::SameLine(0.0f, 5.0f);
				if (ImGui::GetCursorScreenPos().x + w > filtersX + width + 1.0f)
					ImGui::NewLine();
			}
			if (parch::Chip(label, m_bagFilter == filter))
				m_bagFilter = filter;
		}

		if (m_inv == nullptr)
			return;
		const engine::client::InventoryPanelState& gi = m_inv->GetState();
		const int count = static_cast<int>(gi.slots.size());
		const int cols = (gi.columns > 0u) ? static_cast<int>(gi.columns) : 8;
		const int rows = std::max(1, (count + cols - 1) / cols);
		constexpr float kGap = 5.0f;
		constexpr float kSheetH = 74.0f; // fiche de l'objet survolé
		const ImVec2 origin(ImGui::GetCursorScreenPos().x, ImGui::GetCursorScreenPos().y + 4.0f);
		const float availH = height - (origin.y - top.y) - kSheetH - 12.0f;
		const float cell = std::max(26.0f, std::min((width - kGap * static_cast<float>(cols - 1)) / static_cast<float>(cols),
			(availH - kGap * static_cast<float>(rows - 1)) / static_cast<float>(rows)));

		bool focusStillOwned = false;
		for (int i = 0; i < count; ++i)
		{
			const engine::client::InventorySlotState& s = gi.slots[static_cast<size_t>(i)];
			const ImVec2 c0(origin.x + static_cast<float>(i % cols) * (cell + kGap), origin.y + static_cast<float>(i / cols) * (cell + kGap));
			const bool filled = s.occupied && s.itemId != 0u;
			if (!filled)
			{
				parch::Slot(dl, c0, cell, false, false);
				continue;
			}
			focusStillOwned |= s.itemId == m_focusItemId;
			// Playtest ECO-04 (16/12/2026) : le catalogue client fournit nom et icône ; les
			// métadonnées de l'inventaire ne servent que de repli.
			const engine::items::ItemDefinition* def = (m_itemCatalog != nullptr) ? m_itemCatalog->Find(s.itemId) : nullptr;
			const std::string label = (def != nullptr && !def->name.empty()) ? def->name : s.label;
			const bool passes = engine::client::MatchesBagFilter(m_bagFilter, def != nullptr ? def->type : engine::items::ItemType::Misc);

			ImGui::SetCursorScreenPos(c0);
			char invId[24];
			std::snprintf(invId, sizeof(invId), "##invcell%d", i);
			ImGui::InvisibleButton(invId, ImVec2(cell, cell));
			const bool hovered = ImGui::IsItemHovered();
			parch::Slot(dl, c0, cell, true, hovered);
			if (!DrawItemIcon(s.itemId, c0.x + 2.0f, c0.y + 2.0f, cell - 4.0f))
			{
				uint64_t tex = 0;
				if (m_icons != nullptr && !s.iconPath.empty())
					tex = m_icons->GetOrLoad(s.iconPath);
				if (tex != 0)
					dl->AddImage(static_cast<ImTextureID>(tex), ImVec2(c0.x + 2, c0.y + 2), ImVec2(c0.x + cell - 2, c0.y + cell - 2));
				else
					parch::Text(dl, Type::Small, ImVec2(c0.x + 4.0f, c0.y + 3.0f), parch::kOnLeather, parch::Fit(Type::Small, label, cell - 8.0f).c_str());
			}
			if (s.quantity > 1u)
			{
				char q[12];
				std::snprintf(q, sizeof(q), "%u", s.quantity);
				const ImVec2 qs = parch::Measure(Type::Small, q);
				dl->AddRectFilled(ImVec2(c0.x + cell - qs.x - 9.0f, c0.y + cell - qs.y), ImVec2(c0.x + cell - 2.0f, c0.y + cell - 2.0f), IM_COL32(26, 17, 10, 215), 3.0f);
				parch::Text(dl, Type::Small, ImVec2(c0.x + cell - qs.x - 5.5f, c0.y + cell - qs.y - 1.0f), parch::kSealText, q);
			}
			// Filtre : les objets écartés restent à leur place, voilés (aucun objet ne « disparaît »).
			if (!passes)
				dl->AddRectFilled(c0, ImVec2(c0.x + cell, c0.y + cell), IM_COL32(230, 211, 166, 205), 6.0f);

			// Playtest ECO-05 (16/12/2026) : TOUT objet se glisse (zone de vente de la boutique) ;
			// les cases d'équipement et de ceinture refusent côté serveur ce qui ne s'y place pas.
			if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_None))
			{
				ImGui::SetDragDropPayload("LN_EQUIP_ITEM", &s.itemId, sizeof(uint32_t));
				ImGui::TextUnformatted(label.empty() ? "Objet" : label.c_str());
				ImGui::EndDragDropSource();
			}
			const bool equippable = def != nullptr && def->IsEquippable();
			// Roadmap-3 (2026-07-19) — tout consommable se place dans la ceinture d'un clic.
			const bool consumable = def != nullptr && def->type == engine::items::ItemType::Consumable;
			if (hovered)
			{
				m_focusItemId = s.itemId;
				focusStillOwned = true;
				ItemTooltip(model, s.itemId, equippable ? "Clic ou glisser : équiper" : (consumable ? "Clic ou glisser : placer dans la ceinture" : ""));
			}
			// Clic simple (relâché sur l'objet, hors glisser). Le serveur choisit l'emplacement réel.
			if (hovered && ImGui::IsMouseReleased(ImGuiMouseButton_Left) && ImGui::GetDragDropPayload() == nullptr)
			{
				if (equippable)
					m_pendingEquip = PendingEquipAction{ PendingEquipAction::Kind::Equip, s.itemId, 0u };
				else if (consumable)
					m_pendingEquip = PendingEquipAction{ PendingEquipAction::Kind::SlotCake, s.itemId, 0u };
			}
		}
		if (!focusStillOwned)
			m_focusItemId = 0u; // objet équipé, vendu ou consommé : la fiche se vide

		// Fiche du dernier objet survolé : ce qu'on gagne ou perd à l'équiper.
		const ImVec2 f0(top.x, origin.y + static_cast<float>(rows) * (cell + kGap) + 6.0f);
		const ImVec2 f1(top.x + width, f0.y + kSheetH);
		const engine::items::ItemDefinition* focus = (m_itemCatalog != nullptr && m_focusItemId != 0u) ? m_itemCatalog->Find(m_focusItemId) : nullptr;
		if (focus == nullptr)
		{
			parch::Card(dl, f0, f1, false, false);
			const char* hint = "Survolez un objet du sac pour le comparer à ce que vous portez.";
			const float wrap = width - 32.0f;
			const ImVec2 hs = parch::Measure(Type::Small, hint, wrap);
			parch::Text(dl, Type::Small, ImVec2(f0.x + 16.0f, f0.y + (kSheetH - hs.y) * 0.5f), parch::InkSoft(), hint, false, wrap);
			return;
		}
		parch::Card(dl, f0, f1, true, false);
		(void)DrawItemIcon(m_focusItemId, f0.x + 10.0f, f0.y + 10.0f, kSheetH - 20.0f);
		const float tx = f0.x + kSheetH + 4.0f;
		const bool equippable = focus->IsEquippable();
		const float btnW = equippable ? parch::Measure(Type::Title, "Équiper").x + 32.0f : 0.0f;
		const float textW = f1.x - 12.0f - btnW - 12.0f - tx;
		std::string title = focus->name;
		if (equippable)
			title += std::string(", ") + SlotLabelFr(focus->slot);
		parch::Text(dl, Type::Body, ImVec2(tx, f0.y + 10.0f), parch::Ink(), parch::Fit(Type::Body, title, textW).c_str(), true);
		const float ly = f0.y + 38.0f;
		if (equippable)
		{
			const uint32_t wornId = WornAt(model, static_cast<uint8_t>(focus->slot));
			const engine::items::ItemDefinition* worn = wornId != 0u ? m_itemCatalog->Find(wornId) : nullptr;
			const std::vector<engine::client::StatDelta> deltas = engine::client::CompareBonus(focus->bonus, worn != nullptr ? worn->bonus : engine::items::StatBonus{});
			float dx = tx;
			if (deltas.empty())
				parch::Text(dl, Type::Small, ImVec2(tx, ly), parch::InkSoft(), "Équivalent à ce que vous portez.");
			for (const engine::client::StatDelta& d : deltas)
			{
				const std::string v = engine::client::FormatDelta(d);
				const float w = parch::Measure(Type::Small, d.label.c_str()).x + 5.0f + parch::Measure(Type::Small, v.c_str()).x;
				if (dx + w > tx + textW)
					break; // le détail complet est dans l'infobulle
				parch::Text(dl, Type::Small, ImVec2(dx, ly), parch::Ink(), d.label.c_str());
				parch::Text(dl, Type::Small, ImVec2(dx + w - parch::Measure(Type::Small, v.c_str()).x, ly), d.value > 0.0f ? parch::Good() : parch::kSeal, v.c_str(), true);
				dx += w + 14.0f;
			}
			ImGui::SetCursorScreenPos(ImVec2(f1.x - 12.0f - btnW, f0.y + (kSheetH - 42.0f) * 0.5f));
			if (parch::Button("Équiper", ImVec2(btnW, 42.0f), true))
				m_pendingEquip = PendingEquipAction{ PendingEquipAction::Kind::Equip, m_focusItemId, 0u };
		}
		else
		{
			// Maquette du 18/12/2026 : objet non équipable (butin, consommable) — description,
			// marchands qui le rachètent et prix de revente (po/pa/pb, prix le plus élevé).
			const auto offersIt = m_sellBack.find(m_focusItemId);
			if (offersIt == m_sellBack.end() || offersIt->second.empty())
			{
				parch::Text(dl, Type::Small, ImVec2(tx, ly), parch::InkSoft(), parch::Fit(Type::Small, focus->description, textW).c_str());
			}
			else
			{
				parch::Text(dl, Type::Small, ImVec2(tx, ly - 6.0f), parch::InkSoft(), parch::Fit(Type::Small, focus->description, textW).c_str());
				std::string where = "Se vend chez : ";
				uint32_t best = 0u;
				for (size_t k = 0; k < offersIt->second.size(); ++k)
				{
					where += (k ? ", " : "") + offersIt->second[k].vendorName;
					best = std::max(best, offersIt->second[k].price);
				}
				const std::string resale = "Revente : " + engine::client::FormatCoinsText(best);
				const float rw = parch::Measure(Type::Small, resale.c_str()).x;
				const float lineY = ly + parch::Measure(Type::Small, "Ag").y - 2.0f;
				parch::Text(dl, Type::Small, ImVec2(tx, lineY), parch::Ink(), parch::Fit(Type::Small, where, textW - rw - 16.0f).c_str());
				parch::TextRight(dl, Type::Small, tx + textW, lineY, parch::Ink(), resale.c_str(), true);
			}
		}
	}
}

#else // !_WIN32 — stub no-op.

namespace engine::render
{
	void CharacterWindowImGuiRenderer::Bind(const engine::client::InventoryUiPresenter*, engine::client::SkillIconCache*,
		engine::render::ProfessionsImGuiRenderer*, engine::render::GrimoireImGuiRenderer*,
		engine::render::ClassSkillTreeImGuiRenderer*, const engine::client::ClassSkillTreeUiPresenter*) {}
	void CharacterWindowImGuiRenderer::Render(const engine::client::UIModel&) {}
	void CharacterWindowImGuiRenderer::RenderHeader(const engine::client::UIModel&, float, float) {}
	void CharacterWindowImGuiRenderer::RenderTabs(float, float) {}
	void CharacterWindowImGuiRenderer::RenderEquipmentTab(const engine::client::UIModel&) {}
	void CharacterWindowImGuiRenderer::RenderPaperdoll(const engine::client::UIModel&, float, float) {}
	void CharacterWindowImGuiRenderer::RenderAttributes(const engine::client::UIModel&, float) {}
	void CharacterWindowImGuiRenderer::RenderBag(const engine::client::UIModel&, float, float) {}
	void CharacterWindowImGuiRenderer::ItemTooltip(const engine::client::UIModel&, uint32_t, const char*) const {}
	uint32_t CharacterWindowImGuiRenderer::WornAt(const engine::client::UIModel&, uint8_t) { return 0u; }
	bool CharacterWindowImGuiRenderer::DrawItemIcon(uint32_t, float, float, float) const { return false; }
}

#endif
