// ProfessionsImGuiRenderer — implémentation. Voir le header.

#include "src/client/render/ProfessionsImGuiRenderer.h"
#include "src/client/ui_common/NumberFormat.h"

#include "src/client/render/SkillIconCache.h"
#include "src/client/ui_common/UIModel.h"
#include "src/shared/crafting/ProfessionCatalog.h"
#include "src/shared/items/ItemCatalog.h"

#if defined(_WIN32)
#	include "imgui.h"
#	include "src/client/render/ImGuiWindowFocus.h"
#	include "src/client/render/LnParchment.h"

#include <algorithm>
#include <cstdio>
#include <vector>

namespace engine::render
{
	using parch::Type;

	namespace
	{
		/// Teinte et pictogramme d'un métier, tant que son emblème peint n'est pas chargé.
		struct Look { parch::Icon icon; ImU32 fill; };
		Look LookOf(const std::string& key)
		{
			if (key == "alchemy") return { parch::Icon::Flask, IM_COL32(37, 64, 42, 255) };
			if (key == "leatherworking") return { parch::Icon::Hide, IM_COL32(75, 56, 34, 255) };
			return { parch::Icon::Anvil, IM_COL32(74, 36, 24, 255) };
		}

		constexpr uint32_t kMaxSkill = 300u; ///< miroir de kMaxProfessionSkillLevel (ServerProtocol.h)

		const char* QualityLabel(uint8_t tier)
		{
			switch (tier)
			{
			case 1u: return "peu commune";
			case 2u: return "rare";
			case 3u: return "épique";
			default: return "normale";
			}
		}
	}

	uint32_t ProfessionsImGuiRenderer::SkillOf(const engine::client::UIModel& model, const std::string& key)
	{
		for (const engine::client::UIProfessionEntry& e : model.crafting.professions)
			if (e.professionKey == key)
				return std::max(1u, e.skillLevel);
		return 0u;
	}

	uint32_t ProfessionsImGuiRenderer::OwnedCount(const engine::client::UIModel& model, uint32_t itemId)
	{
		uint32_t n = 0u;
		for (const engine::server::ItemStack& s : model.inventory)
			if (s.itemId == itemId)
				n += s.quantity;
		return n;
	}

	std::string ProfessionsImGuiRenderer::ItemName(uint32_t itemId) const
	{
		const engine::items::ItemDefinition* def = (m_items != nullptr) ? m_items->Find(itemId) : nullptr;
		return (def != nullptr && !def->name.empty()) ? def->name : ("Objet n° " + std::to_string(itemId));
	}

	void ProfessionsImGuiRenderer::DrawItem(uint32_t itemId, float x, float y, float size) const
	{
		ImDrawList* dl = ImGui::GetWindowDrawList();
		parch::Slot(dl, ImVec2(x, y), size, true, false);
		const engine::items::ItemDefinition* def = (m_items != nullptr) ? m_items->Find(itemId) : nullptr;
		const uint64_t tex = (def != nullptr && m_icons != nullptr && !def->iconPath.empty()) ? m_icons->GetOrLoad(def->iconPath) : 0u;
		if (tex != 0u)
			dl->AddImageRounded(static_cast<ImTextureID>(tex), ImVec2(x + 2, y + 2), ImVec2(x + size - 2, y + size - 2),
				ImVec2(0, 0), ImVec2(1, 1), IM_COL32_WHITE, 4.0f);
		else
			parch::TextCenter(dl, Type::Small, x + size * 0.5f, y + size * 0.5f - 9.0f, parch::kOnLeather, ItemName(itemId).substr(0, 1).c_str());
	}

	void ProfessionsImGuiRenderer::RenderEmbedded(const engine::client::UIModel& model)
	{
		if (m_professions == nullptr || m_professions->Professions().empty())
		{
			ImGui::TextDisabled("Les données des métiers sont absentes de cette installation.");
			return;
		}
		// Métier affiché par défaut : le premier appris, sinon le premier du catalogue.
		if (m_professions->Find(m_selectedProfession) == nullptr)
		{
			m_selectedProfession = m_professions->Professions().front().key;
			for (const engine::client::UIProfessionEntry& e : model.crafting.professions)
				if (m_professions->Find(e.professionKey) != nullptr)
				{
					m_selectedProfession = e.professionKey;
					break;
				}
		}
		const ImVec2 avail = ImGui::GetContentRegionAvail();
		constexpr float kGap = 26.0f;
		const float leftW = std::clamp(avail.x * 0.47f, 340.0f, 620.0f);
		ImGui::BeginChild("##ln_prof_list", ImVec2(leftW, 0.0f), false);
		RenderProfessionList(model, leftW, avail.y);
		ImGui::EndChild();
		ImGui::SameLine(0.0f, kGap);
		const float rightW = avail.x - leftW - kGap;
		ImGui::BeginChild("##ln_prof_recipes", ImVec2(rightW, 0.0f), false, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
		RenderRecipes(model, rightW, avail.y);
		ImGui::EndChild();
	}

	void ProfessionsImGuiRenderer::RenderProfessionList(const engine::client::UIModel& model, float width, float height)
	{
		ImDrawList* dl = ImGui::GetWindowDrawList();
		const float top = ImGui::GetCursorScreenPos().y;
		const size_t known = model.crafting.professions.size();
		char note[64];
		std::snprintf(note, sizeof(note), known == 0u ? "Aucun métier appris" : (known == 1u ? "1 place libre sur 2" : "Vos deux places sont prises"));
		parch::Section("Vos métiers", note, width);

		const auto& list = m_professions->Professions();
		constexpr float kFootH = 46.0f;
		const float room = height - (ImGui::GetCursorScreenPos().y - top) - kFootH - 14.0f;
		const float cardH = std::clamp(room / static_cast<float>(list.size()) - 12.0f, 104.0f, 150.0f);
		for (const engine::crafting::ProfessionInfo& p : list)
		{
			const uint32_t skill = SkillOf(model, p.key);
			const bool selected = p.key == m_selectedProfession;
			const ImVec2 c0 = ImGui::GetCursorScreenPos();
			ImGui::PushID(p.key.c_str());
			if (ImGui::InvisibleButton("##metier", ImVec2(width, cardH)))
			{
				m_selectedProfession = p.key;
				m_selectedRecipe.clear();
			}
			const bool hovered = ImGui::IsItemHovered();
			ImGui::PopID();
			const ImVec2 c1(c0.x + width, c0.y + cardH);
			parch::Card(dl, c0, c1, selected, hovered);

			// Emblème peint, sinon pictogramme sur disque de couleur.
			const float r = std::min(46.0f, cardH * 0.34f);
			const ImVec2 ec(c0.x + 18.0f + r, (c0.y + c1.y) * 0.5f);
			const uint64_t tex = (m_icons != nullptr && !p.icon.empty()) ? m_icons->GetOrLoad(p.icon) : 0u;
			if (tex != 0u)
				dl->AddImageRounded(static_cast<ImTextureID>(tex), ImVec2(ec.x - r, ec.y - r), ImVec2(ec.x + r, ec.y + r), ImVec2(0, 0), ImVec2(1, 1),
					skill > 0u ? IM_COL32_WHITE : IM_COL32(255, 255, 255, 130), r);
			else
			{
				const Look look = LookOf(p.key);
				dl->AddCircleFilled(ec, r, skill > 0u ? look.fill : IM_COL32(120, 106, 82, 255), 40);
				parch::DrawIcon(dl, look.icon, ec, r * 1.15f, parch::kGoldLight, 2.2f);
			}
			dl->AddCircle(ec, r, parch::Gold(), 40, 3.0f);

			const float tx = ec.x + r + 18.0f;
			const float tw = c1.x - 18.0f - tx;
			const float blockH = 84.0f;
			float y = c0.y + (cardH - blockH) * 0.5f;
			parch::Text(dl, Type::Title, ImVec2(tx, y), parch::Ink(), p.name.c_str(), true);
			char lvl[48];
			if (skill > 0u)
				std::snprintf(lvl, sizeof(lvl), "%s, %u sur %u", engine::crafting::ProfessionRankLabel(skill), skill, kMaxSkill);
			else
				std::snprintf(lvl, sizeof(lvl), "Non appris");
			parch::TextRight(dl, Type::Small, c1.x - 18.0f, y + 2.0f, parch::Ink(), lvl);
			y += 32.0f;
			parch::Gauge(dl, ImVec2(tx, y), ImVec2(tw, 14.0f), static_cast<float>(skill) / static_cast<float>(kMaxSkill),
				IM_COL32(138, 90, 28, 255), IM_COL32(211, 189, 139, 255));
			for (const uint32_t step : { 75u, 150u, 225u }) // paliers de rang
			{
				const float sx = tx + tw * static_cast<float>(step) / static_cast<float>(kMaxSkill);
				dl->AddLine(ImVec2(sx, y - 2.0f), ImVec2(sx, y + 16.0f), parch::Ink(), 2.0f);
			}
			y += 26.0f;
			const std::string sub = skill > 0u ? p.description
				: (p.description + (known >= 2u ? " Vos deux places sont prises." : " À apprendre auprès d'un maître."));
			parch::Text(dl, Type::Small, ImVec2(tx, y), parch::InkSoft(), sub.c_str(), false, tw);
			ImGui::Dummy(ImVec2(width, 6.0f));
		}

		// Rangs, en pied de colonne.
		const ImVec2 f0(ImGui::GetCursorScreenPos().x, std::max(ImGui::GetCursorScreenPos().y, top + height - kFootH));
		dl->AddRectFilled(f0, ImVec2(f0.x + width, f0.y + kFootH), parch::kLeather, 7.0f);
		dl->AddRect(f0, ImVec2(f0.x + width, f0.y + kFootH), parch::Gold(), 7.0f);
		const char* ranks[] = { "Apprenti 1", "Compagnon 75", "Expert 150", "Artisan 225", "Maître 300" };
		const float step = width / 5.0f;
		for (int i = 0; i < 5; ++i)
			parch::TextCenter(dl, Type::Small, f0.x + step * (static_cast<float>(i) + 0.5f), f0.y + 13.0f, parch::kOnLeather,
				parch::Fit(Type::Small, ranks[i], step - 6.0f).c_str());
		ImGui::SetCursorScreenPos(f0);
		ImGui::Dummy(ImVec2(width, kFootH));
	}

	void ProfessionsImGuiRenderer::RenderRecipes(const engine::client::UIModel& model, float width, float height)
	{
		ImDrawList* dl = ImGui::GetWindowDrawList();
		const float top = ImGui::GetCursorScreenPos().y;
		const engine::crafting::ProfessionInfo* prof = m_professions->Find(m_selectedProfession);
		const uint32_t skill = SkillOf(model, m_selectedProfession);
		const std::vector<const engine::crafting::RecipeInfo*> recipes = m_professions->RecipesOf(m_selectedProfession);
		size_t open = 0;
		for (const engine::crafting::RecipeInfo* r : recipes)
			if (skill >= r->skillRequired)
				++open;
		char note[64];
		std::snprintf(note, sizeof(note), "%zu recette%s ouverte%s sur %zu", open, open > 1u ? "s" : "", open > 1u ? "s" : "", recipes.size());
		parch::Section(prof != nullptr ? ("Recettes : " + prof->name).c_str() : "Recettes", note, width);
		if (recipes.empty())
		{
			ImGui::TextDisabled("Aucune recette pour ce métier.");
			return;
		}
		const engine::crafting::RecipeInfo* sel = recipes.front();
		for (const engine::crafting::RecipeInfo* r : recipes)
			if (r->id == m_selectedRecipe)
				sel = r;

		// Liste défilante au-dessus, fiche de fabrication fixe en bas.
		constexpr float kSheetH = 218.0f;
		const float listH = std::max(120.0f, height - (ImGui::GetCursorScreenPos().y - top) - kSheetH - 12.0f);
		ImGui::BeginChild("##ln_recipe_rows", ImVec2(width, listH), false);
		const float rowW = ImGui::GetContentRegionAvail().x - 2.0f;
		ImDrawList* ldl = ImGui::GetWindowDrawList();
		for (const engine::crafting::RecipeInfo* r : recipes)
		{
			constexpr float kRowH = 62.0f;
			const ImVec2 c0 = ImGui::GetCursorScreenPos();
			ImGui::PushID(r->id.c_str());
			if (ImGui::InvisibleButton("##recette", ImVec2(rowW, kRowH)))
			{
				m_selectedRecipe = r->id;
				sel = r;
			}
			const bool hovered = ImGui::IsItemHovered();
			ImGui::PopID();
			parch::Card(ldl, c0, ImVec2(c0.x + rowW, c0.y + kRowH), sel == r, hovered);
			DrawItem(r->outputItemId, c0.x + 8.0f, c0.y + 7.0f, kRowH - 14.0f);
			// État : niveau requis, ingrédients manquants ou réalisable.
			const bool levelOk = skill >= r->skillRequired;
			bool haveAll = true;
			for (const engine::crafting::RecipeIngredientInfo& ing : r->ingredients)
				haveAll &= OwnedCount(model, ing.itemId) >= ing.quantity;
			char state[48];
			if (!levelOk)
				std::snprintf(state, sizeof(state), "Niveau %u requis", r->skillRequired);
			else
				std::snprintf(state, sizeof(state), "%s", haveAll ? "Réalisable" : "Ingrédients manquants");
			const float stateW = parch::Measure(Type::Small, state).x;
			parch::TextRight(ldl, Type::Small, c0.x + rowW - 14.0f, c0.y + 20.0f,
				!levelOk ? parch::kSeal : (haveAll ? parch::Good() : parch::InkSoft()), state, true);
			const std::string name = r->name.empty() ? ItemName(r->outputItemId) : r->name;
			const float nx = c0.x + kRowH + 8.0f;
			parch::Text(ldl, Type::Body, ImVec2(nx, c0.y + 8.0f), levelOk ? parch::Ink() : parch::InkSoft(),
				parch::Fit(Type::Body, name, rowW - kRowH - 34.0f - stateW).c_str(), true);
			char sub[48];
			std::snprintf(sub, sizeof(sub), "Niveau %u", r->skillRequired);
			parch::Text(ldl, Type::Small, ImVec2(nx, c0.y + 33.0f), parch::InkSoft(), sub);
		}
		ImGui::EndChild();

		// Fiche de la recette choisie.
		const ImVec2 s0(ImGui::GetCursorScreenPos().x, ImGui::GetCursorScreenPos().y + 6.0f);
		const ImVec2 s1(s0.x + width, s0.y + kSheetH - 4.0f);
		dl->AddRectFilled(s0, s1, parch::Row(), 8.0f);
		dl->AddRect(s0, s1, parch::Gold(), 8.0f, 0, 2.0f);
		DrawItem(sel->outputItemId, s0.x + 18.0f, s0.y + 16.0f, 66.0f);
		std::string title = sel->name.empty() ? ItemName(sel->outputItemId) : sel->name;
		if (sel->outputQuantity > 1u)
			title += " x" + std::to_string(sel->outputQuantity);
		parch::Text(dl, Type::Title, ImVec2(s0.x + 98.0f, s0.y + 18.0f), parch::Ink(), parch::Fit(Type::Title, title, width - 116.0f).c_str(), true);
		const engine::items::ItemDefinition* out = (m_items != nullptr) ? m_items->Find(sel->outputItemId) : nullptr;
		if (out != nullptr)
			parch::Text(dl, Type::Small, ImVec2(s0.x + 98.0f, s0.y + 46.0f), parch::InkSoft(), out->description.c_str(), false, width - 116.0f);

		// Ingrédients : icône, nom, possédé / nécessaire.
		bool haveAll = true;
		const float iy = s0.y + 96.0f;
		const float colW = (width - 36.0f) / static_cast<float>(std::max<size_t>(sel->ingredients.size(), 2u));
		for (size_t i = 0; i < sel->ingredients.size(); ++i)
		{
			const engine::crafting::RecipeIngredientInfo& ing = sel->ingredients[i];
			const uint32_t have = OwnedCount(model, ing.itemId);
			const bool ok = have >= ing.quantity;
			haveAll &= ok;
			const float ix = s0.x + 18.0f + static_cast<float>(i) * colW;
			DrawItem(ing.itemId, ix, iy, 44.0f);
			parch::Text(dl, Type::Small, ImVec2(ix + 52.0f, iy + 2.0f), parch::Ink(), parch::Fit(Type::Small, ItemName(ing.itemId), colW - 58.0f).c_str());
			char q[32];
			std::snprintf(q, sizeof(q), "%u / %u", have, ing.quantity);
			parch::Text(dl, Type::Small, ImVec2(ix + 52.0f, iy + 23.0f), ok ? parch::Good() : parch::kSeal, q, true);
		}

		// Pied : fabrication en cours, ou raison d'impossibilité, ou bouton.
		const engine::client::UICraftingState& craft = model.crafting;
		const float by = s1.y - 54.0f;
		if (craft.isCrafting)
		{
			// Le shard n'envoie que le début et la fin : l'avancement est estimé localement
			// avec la durée de la recette (affichage seulement, la fin fait foi).
			if (!m_craftShown)
			{
				m_craftShown = true;
				m_craftStartedAt = ImGui::GetTime();
			}
			float duration = 3.0f;
			for (const engine::crafting::RecipeInfo& r : m_professions->Recipes())
				if (r.id == craft.craftingRecipeId && r.craftTimeSec > 0.0f)
					duration = r.craftTimeSec;
			const float ratio = static_cast<float>(ImGui::GetTime() - m_craftStartedAt) / duration;
			const float cancelW = 120.0f;
			parch::Text(dl, Type::Small, ImVec2(s0.x + 18.0f, by - 2.0f), parch::Ink(), "Fabrication en cours");
			parch::Gauge(dl, ImVec2(s0.x + 18.0f, by + 22.0f), ImVec2(width - 54.0f - cancelW, 14.0f), ratio, parch::Good(), IM_COL32(211, 189, 139, 255));
			ImGui::SetCursorScreenPos(ImVec2(s1.x - 18.0f - cancelW, by));
			if (parch::Button("Annuler##fabrication", ImVec2(cancelW, 42.0f), false))
				m_action = Action{ Action::Kind::Cancel, {} };
			return;
		}
		if (m_craftShown)
		{
			m_craftShown = false;
			char q[96];
			std::snprintf(q, sizeof(q), "Fabrication terminée, qualité %s%s", QualityLabel(craft.lastQualityTier),
				craft.lastSkillGained != 0u ? ". Métier : +1 niveau." : ".");
			m_resultText = q;
			m_resultUntil = ImGui::GetTime() + 6.0;
		}
		const bool levelOk = skill >= sel->skillRequired;
		std::string hint;
		if (ImGui::GetTime() < m_resultUntil)
			hint = m_resultText;
		else if (skill == 0u)
			hint = "Parlez à un maître de ce métier pour l'apprendre.";
		else if (!levelOk)
			hint = "Niveau " + std::to_string(sel->skillRequired) + " requis, vous êtes au niveau " + std::to_string(skill) + ".";
		else if (!haveAll)
			hint = "Il vous manque des ingrédients.";
		else
		{
			char t[64];
			std::snprintf(t, sizeof(t), "%s s de travail.", engine::client::FormatDecimalFr(sel->craftTimeSec, 1).c_str());
			hint = t;
			const size_t dot = hint.find('.'); // virgule décimale
			if (dot != std::string::npos)
				hint[dot] = ',';
		}
		constexpr float kBtnW = 150.0f;
		const float hintW = width - 54.0f - kBtnW;
		const ImVec2 hs = parch::Measure(Type::Small, hint.c_str(), hintW);
		parch::Text(dl, Type::Small, ImVec2(s0.x + 18.0f, by + (42.0f - hs.y) * 0.5f), parch::InkSoft(), hint.c_str(), false, hintW);
		ImGui::SetCursorScreenPos(ImVec2(s1.x - 18.0f - kBtnW, by));
		if (parch::Button("Fabriquer", ImVec2(kBtnW, 42.0f), true, levelOk && haveAll))
			m_action = Action{ Action::Kind::Craft, sel->id };
	}

	void ProfessionsImGuiRenderer::RenderWindow(const engine::client::UIModel& model, bool& open)
	{
		if (!open)
			return;
		const float vpW = (m_viewportW > 0) ? static_cast<float>(m_viewportW) : 1280.0f;
		const float vpH = (m_viewportH > 0) ? static_cast<float>(m_viewportH) : 720.0f;
		const float winW = std::min(1080.0f, vpW * 0.94f);
		const float winH = std::min(700.0f, vpH * 0.9f);
		ImGui::SetNextWindowPos(ImVec2((vpW - winW) * 0.5f, (vpH - winH) * 0.4f), ImGuiCond_FirstUseEver);
		ImGui::SetNextWindowSize(ImVec2(winW, winH), ImGuiCond_FirstUseEver);
		ImGui::SetNextWindowSizeConstraints(ImVec2(std::min(820.0f, winW), std::min(520.0f, winH)), ImVec2(vpW, vpH));
		parch::PushStyle();
		parch::Push(Type::Body);
		{ static int s_lastDrawnFrame = -10; engine::client::FocusWindowOnOpen(s_lastDrawnFrame); } // HUD-09
		if (ImGui::Begin("Atelier###ln_atelier", &open, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse
			| ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse))
		{
			ImDrawList* dl = ImGui::GetWindowDrawList();
			const ImVec2 w0 = ImGui::GetWindowPos();
			const ImVec2 ws = ImGui::GetWindowSize();
			const ImVec2 w1(w0.x + ws.x, w0.y + ws.y);
			constexpr float kFrame = 14.0f, kHeaderH = 58.0f;
			dl->AddRectFilled(w0, w1, parch::kLeather, 12.0f);
			dl->AddRect(w0, w1, parch::kLeatherEdge, 12.0f, 0, 3.0f);
			dl->AddRect(ImVec2(w0.x + 4, w0.y + 4), ImVec2(w1.x - 4, w1.y - 4), parch::Gold(), 10.0f, 0, 1.5f);
			const float midY = w0.y + 6.0f + kHeaderH * 0.5f;
			parch::DrawIcon(dl, parch::Icon::Anvil, ImVec2(w0.x + kFrame + 22.0f, midY), 30.0f, parch::kGoldLight, 2.0f);
			parch::Text(dl, Type::TitleLarge, ImVec2(w0.x + kFrame + 48.0f, midY - parch::Measure(Type::TitleLarge, "A").y * 0.5f), parch::kGoldLight, "Atelier", true);
			const ImVec2 c0(w1.x - kFrame - 44.0f, midY - 20.0f);
			ImGui::SetCursorScreenPos(c0);
			if (ImGui::InvisibleButton("##fermer_atelier", ImVec2(40.0f, 40.0f)))
				open = false;
			dl->AddRectFilled(c0, ImVec2(c0.x + 40, c0.y + 40), ImGui::IsItemHovered() ? parch::kSeal : parch::kLeatherSoft, 6.0f);
			dl->AddRect(c0, ImVec2(c0.x + 40, c0.y + 40), parch::Gold(), 6.0f);
			parch::DrawIcon(dl, parch::Icon::Cross, ImVec2(c0.x + 20, midY), 22.0f, parch::kGoldLight, 2.0f);
			const ImVec2 p0(w0.x + kFrame, w0.y + 6.0f + kHeaderH);
			const ImVec2 p1(w1.x - kFrame, w1.y - kFrame);
			dl->AddRectFilled(p0, p1, parch::Page(), 8.0f);
			dl->AddRect(p0, p1, parch::Gold(), 8.0f, 0, 2.0f);
			ImGui::SetCursorScreenPos(ImVec2(p0.x + 20.0f, p0.y + 16.0f));
			ImGui::BeginChild("##ln_atelier_page", ImVec2(p1.x - p0.x - 40.0f, p1.y - p0.y - 34.0f), false);
			RenderEmbedded(model);
			ImGui::EndChild();
		}
		ImGui::End();
		ImGui::PopFont();
		parch::PopStyle();
	}
}

#else // !_WIN32 — stub (le client graphique n'est construit que sous Windows).

namespace engine::render
{
	void ProfessionsImGuiRenderer::RenderEmbedded(const engine::client::UIModel&) {}
	void ProfessionsImGuiRenderer::RenderWindow(const engine::client::UIModel&, bool&) {}
	void ProfessionsImGuiRenderer::RenderProfessionList(const engine::client::UIModel&, float, float) {}
	void ProfessionsImGuiRenderer::RenderRecipes(const engine::client::UIModel&, float, float) {}
	uint32_t ProfessionsImGuiRenderer::SkillOf(const engine::client::UIModel&, const std::string&) { return 0u; }
	uint32_t ProfessionsImGuiRenderer::OwnedCount(const engine::client::UIModel&, uint32_t) { return 0u; }
	std::string ProfessionsImGuiRenderer::ItemName(uint32_t) const { return {}; }
	void ProfessionsImGuiRenderer::DrawItem(uint32_t, float, float, float) const {}
}

#endif
