#include "src/client/render/GrimoireImGuiRenderer.h"
#include "src/client/grimoire/GrimoireUi.h"
#include "src/client/gameplay/ActionBarLayout.h" // engine::client::FindSpellInKit
#include "src/client/gameplay/ClassSkillCatalog.h"
#include "src/client/render/SkillIconCache.h"
#include "src/shared/anniversary/CakeItemToken.h"

#if defined(_WIN32)
#	include "imgui.h"
#	include "src/client/render/LnParchment.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <string>

namespace engine::render
{
	using parch::Type;

	namespace
	{
		// Payload drag&drop : on transporte le spellId (chaîne courte, < 64).
		constexpr const char* kSpellPayloadId = "LN_GRIMOIRE_SPELL";

		/// Portée d'une technique en clair, d'après sa cible.
		const char* TargetLabel(const engine::client::SpellDisplay& s, const engine::client::ClassSkillDisplay* cs)
		{
			if (cs != nullptr && cs->branch == "aoe") return "Zone";
			if (cs != nullptr && cs->branch == "def") return "Défense";
			if (s.needsEnemyTarget) return "Cible unique";
			return s.targetsAlly ? "Allié" : "Sur vous";
		}
	}

	void GrimoireImGuiRenderer::DrawSpellIcon(const engine::client::SpellDisplay& spell, float x, float y, float size) const
	{
		ImDrawList* dl = ImGui::GetWindowDrawList();
		const uint64_t tex = (m_iconCache != nullptr && !spell.iconPath.empty()) ? m_iconCache->GetOrLoad(spell.iconPath) : 0u;
		if (tex != 0u)
		{
			dl->AddImageRounded(static_cast<ImTextureID>(tex), ImVec2(x, y), ImVec2(x + size, y + size),
				ImVec2(0, 0), ImVec2(1, 1), IM_COL32_WHITE, 6.0f);
			return;
		}
		// Techniques de départ : pas d'icône livrée, pictogramme et initiales.
		dl->AddRectFilled(ImVec2(x, y), ImVec2(x + size, y + size), IM_COL32(29, 29, 36, 255), 6.0f);
		dl->AddRect(ImVec2(x + 1, y + 1), ImVec2(x + size - 1, y + size - 1), parch::Gold(), 6.0f, 0, 2.0f);
		std::string initials;
		bool start = true;
		for (const char c : spell.name)
		{
			if (start && std::isalpha(static_cast<unsigned char>(c)) && initials.size() < 2u)
				initials.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(c))));
			start = c == ' ';
		}
		const ImVec2 ts = parch::Measure(Type::TitleLarge, initials.c_str());
		parch::Text(dl, size >= 56.0f ? Type::TitleLarge : Type::Title,
			ImVec2(x + (size - (size >= 56.0f ? ts.x : parch::Measure(Type::Title, initials.c_str()).x)) * 0.5f,
				y + (size - (size >= 56.0f ? ts.y : parch::Measure(Type::Title, initials.c_str()).y)) * 0.5f),
			parch::kGoldLight, initials.c_str(), true);
	}

	void GrimoireImGuiRenderer::Render()
	{
		if (m_presenter == nullptr || !m_embedded || !m_presenter->IsInitialized())
			return;
		const engine::client::GrimoireState& state = m_presenter->GetState();
		ImDrawList* dl = ImGui::GetWindowDrawList();
		const ImVec2 origin = ImGui::GetCursorScreenPos();
		const ImVec2 avail = ImGui::GetContentRegionAvail();

		// Barre d'action en pied : 10 cases toujours visibles.
		constexpr float kSlotGap = 10.0f;
		const float slot = std::clamp((avail.x - 40.0f - 9.0f * kSlotGap) / 10.0f, 44.0f, 84.0f);
		const float barH = slot + 74.0f;
		const float topH = avail.y - barH - 14.0f;

		auto findSkill = [&](const std::string& id) -> const engine::client::ClassSkillDisplay*
		{
			const std::vector<engine::client::ClassSkillDisplay>* skills =
				(m_classSkills != nullptr && !m_classId.empty()) ? m_classSkills->GetClassSkills(m_classId) : nullptr;
			if (skills != nullptr)
				for (const engine::client::ClassSkillDisplay& s : *skills)
					if (s.skillId == id)
						return &s;
			return nullptr;
		};

		const float sheetW = std::clamp(avail.x * 0.28f, 240.0f, 340.0f);
		const float listW = avail.x - sheetW - 24.0f;

		// --- Colonne gauche : recherche et cartes (source du glisser).
		ImGui::BeginChild("##ln_grimoire_left", ImVec2(listW, topH), false, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
		char note[48];
		std::snprintf(note, sizeof(note), "%zu apprise%s", state.spells.size(), state.spells.size() > 1u ? "s" : "");
		parch::Section("Techniques connues", note, listW);
		ImGui::SetNextItemWidth(listW);
		ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(12.0f, 7.0f));
		if (ImGui::InputTextWithHint("##ln_grimoire_search", "Rechercher une technique", m_searchBuf, sizeof(m_searchBuf)))
			m_presenter->SetSearchFilter(m_searchBuf);
		ImGui::PopStyleVar();

		ImGui::BeginChild("##ln_grimoire_list", ImVec2(0, 0), false);
		ImDrawList* ldl = ImGui::GetWindowDrawList();
		const float innerW = ImGui::GetContentRegionAvail().x;
		const int cols = innerW >= 560.0f ? 2 : 1;
		const float cardW = (innerW - 10.0f * static_cast<float>(cols - 1)) / static_cast<float>(cols);
		constexpr float kCardH = 84.0f;
		const ImVec2 l0 = ImGui::GetCursorScreenPos();
		int shown = 0;
		for (const engine::client::SpellDisplay& spell : state.spells)
		{
			if (!state.searchFilter.empty())
			{
				std::string lname = spell.name;
				std::transform(lname.begin(), lname.end(), lname.begin(),
					[](unsigned char c) { return static_cast<char>(std::tolower(c)); });
				if (lname.find(state.searchFilter) == std::string::npos)
					continue;
			}
			const ImVec2 c0(l0.x + static_cast<float>(shown % cols) * (cardW + 10.0f), l0.y + static_cast<float>(shown / cols) * (kCardH + 10.0f));
			++shown;
			ImGui::SetCursorScreenPos(c0);
			ImGui::PushID(spell.spellId.c_str());
			if (ImGui::InvisibleButton("##technique", ImVec2(cardW, kCardH)))
				m_selectedSpell = spell.spellId;
			const bool hovered = ImGui::IsItemHovered();
			if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_None))
			{
				m_selectedSpell = spell.spellId;
				ImGui::SetDragDropPayload(kSpellPayloadId, spell.spellId.c_str(), spell.spellId.size() + 1);
				ImGui::TextUnformatted(spell.name.c_str());
				ImGui::EndDragDropSource();
			}
			ImGui::PopID();
			const engine::client::ClassSkillDisplay* cs = findSkill(spell.spellId);
			parch::Card(ldl, c0, ImVec2(c0.x + cardW, c0.y + kCardH), m_selectedSpell == spell.spellId, hovered);
			DrawSpellIcon(spell, c0.x + 9.0f, c0.y + 9.0f, kCardH - 18.0f);
			const float tx = c0.x + kCardH + 4.0f;
			const float tw = cardW - kCardH - 14.0f;
			parch::Text(ldl, Type::Body, ImVec2(tx, c0.y + 8.0f), parch::Ink(), parch::Fit(Type::Body, spell.name, tw).c_str(), true);
			parch::Text(ldl, Type::Small, ImVec2(tx, c0.y + 33.0f), parch::InkSoft(), TargetLabel(spell, cs));
			char cost[64];
			std::snprintf(cost, sizeof(cost), "Coût %u %%, recharge %u s", spell.resourceCostPercent, spell.cooldownMs / 1000u);
			parch::Text(ldl, Type::Small, ImVec2(tx, c0.y + 54.0f), parch::Ink(), parch::Fit(Type::Small, cost, tw).c_str());
		}
		if (shown == 0)
			ImGui::TextDisabled("%s", state.spells.empty() ? "Aucune technique connue." : "Aucune technique ne correspond.");
		else
		{
			// Réserve la hauteur des cartes posées à la main, pour le défilement.
			ImGui::SetCursorScreenPos(l0);
			ImGui::Dummy(ImVec2(innerW, static_cast<float>((shown + cols - 1) / cols) * (kCardH + 10.0f)));
		}
		ImGui::EndChild();
		ImGui::EndChild();

		// --- Colonne droite : fiche de la technique choisie.
		const ImVec2 s0(origin.x + listW + 24.0f, origin.y);
		const ImVec2 s1(s0.x + sheetW, s0.y + topH);
		dl->AddRectFilled(s0, s1, parch::Row(), 8.0f);
		dl->AddRect(s0, s1, parch::Gold(), 8.0f, 0, 2.0f);
		const engine::client::SpellDisplay* sel = engine::client::FindSpellInKit(state.spells, m_selectedSpell);
		if (sel == nullptr && !state.spells.empty())
			sel = &state.spells.front();
		if (sel != nullptr)
		{
			const engine::client::ClassSkillDisplay* cs = findSkill(sel->spellId);
			const float icon = std::clamp(topH * 0.28f, 64.0f, 128.0f);
			DrawSpellIcon(*sel, (s0.x + s1.x - icon) * 0.5f, s0.y + 18.0f, icon);
			float y = s0.y + 18.0f + icon + 12.0f;
			const float tw = sheetW - 36.0f;
			const ImVec2 ns = parch::Measure(Type::Title, sel->name.c_str(), tw);
			parch::Text(dl, Type::Title, ImVec2(s0.x + 18.0f + std::max(0.0f, (tw - ns.x) * 0.5f), y), parch::Ink(), sel->name.c_str(), true, tw);
			y += ns.y + 10.0f;
			std::string desc = cs != nullptr ? cs->description : std::string("Technique de départ de votre classe.");
			const size_t sep = desc.find(" : "); // « Nom : effet » — le nom est déjà affiché
			if (cs != nullptr && sep != std::string::npos)
			{
				desc = desc.substr(sep + 3u);
				if (!desc.empty() && desc[0] >= 'a' && desc[0] <= 'z')
					desc[0] = static_cast<char>(desc[0] - 'a' + 'A');
			}
			const ImVec2 ds = parch::Measure(Type::Small, desc.c_str(), tw);
			parch::Text(dl, Type::Small, ImVec2(s0.x + 18.0f, y), parch::InkSoft(), desc.c_str(), false, tw);
			y += ds.y + 12.0f;
			dl->AddLine(ImVec2(s0.x + 18.0f, y), ImVec2(s1.x - 18.0f, y), parch::Gold());
			y += 10.0f;
			auto row = [&](const char* label, const std::string& value)
			{
				if (y + 24.0f > s1.y - 8.0f)
					return;
				parch::Text(dl, Type::Body, ImVec2(s0.x + 18.0f, y), parch::Ink(), label);
				parch::TextRight(dl, Type::Body, s1.x - 18.0f, y, parch::Ink(), value.c_str(), true);
				y += 27.0f;
			};
			auto metres = [](float v)
			{
				char b[24];
				std::snprintf(b, sizeof(b), "%.0f m", static_cast<double>(v));
				return std::string(b);
			};
			row("Coût", std::to_string(sel->resourceCostPercent) + " %");
			row("Recharge", std::to_string(sel->cooldownMs / 1000u) + " s");
			if (cs != nullptr && cs->rangeMeters > 0.0f)
				row("Portée", metres(cs->rangeMeters));
			if (cs != nullptr && cs->areaRadiusMeters > 0.0f)
				row("Rayon", metres(cs->areaRadiusMeters));
			if (cs != nullptr)
				row("Niveau", std::to_string(cs->level));
		}

		// --- Pied : barre d'action (cibles du dépôt).
		const ImVec2 b0(origin.x, origin.y + avail.y - barH);
		const ImVec2 b1(origin.x + avail.x, origin.y + avail.y);
		dl->AddRectFilled(b0, b1, parch::kLeather, 8.0f);
		dl->AddRect(b0, b1, parch::Gold(), 8.0f);
		parch::Text(dl, Type::Title, ImVec2(b0.x + 20.0f, b0.y + 9.0f), parch::kGoldLight, "Barre d'action", true);
		parch::TextRight(dl, Type::Small, b1.x - 20.0f, b0.y + 11.0f, parch::kOnLeather, "Glissez une technique sur une case.");
		const float step = (avail.x - 40.0f - slot) / 9.0f;
		for (uint32_t i = 0; i < state.slots.size(); ++i)
		{
			const ImVec2 c0(b0.x + 20.0f + static_cast<float>(i) * step, b0.y + 37.0f);
			// Copie : AssignSlot réécrit state.slots pendant la boucle.
			const std::string sid = state.slots[i];
			const engine::client::SpellDisplay* spell = sid.empty() ? nullptr : engine::client::FindSpellInKit(state.spells, sid);
			uint32_t cakeId = 0u;
			const bool cake = spell == nullptr && engine::anniversary::ParseItemToken(sid, cakeId);
			ImGui::SetCursorScreenPos(c0);
			ImGui::PushID(static_cast<int>(i));
			ImGui::InvisibleButton("##case", ImVec2(slot, slot));
			const bool hovered = ImGui::IsItemHovered();
			const ImVec2 c1(c0.x + slot, c0.y + slot);
			dl->AddRectFilled(c0, c1, spell != nullptr || cake ? IM_COL32(29, 29, 36, 255) : IM_COL32(51, 36, 26, 255), 7.0f);
			if (spell != nullptr)
				DrawSpellIcon(*spell, c0.x + 2.0f, c0.y + 2.0f, slot - 4.0f);
			else if (cake)
				parch::TextCenter(dl, Type::Small, c0.x + slot * 0.5f, c0.y + slot * 0.5f - 9.0f, parch::kOnLeather, "Objet");
			dl->AddRect(c0, c1, hovered ? parch::kGoldLight : (spell != nullptr || cake ? parch::Gold() : IM_COL32(156, 131, 80, 170)), 7.0f, 0, hovered ? 3.0f : 1.5f);
			if (spell != nullptr && ImGui::BeginDragDropSource(ImGuiDragDropFlags_None))
			{
				ImGui::SetDragDropPayload(kSpellPayloadId, sid.c_str(), sid.size() + 1);
				ImGui::TextUnformatted(spell->name.c_str());
				ImGui::EndDragDropSource();
			}
			if (ImGui::BeginDragDropTarget())
			{
				if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload(kSpellPayloadId))
					m_presenter->AssignSlot(i, std::string(static_cast<const char*>(payload->Data)));
				ImGui::EndDragDropTarget();
			}
			// Vider la case : croix dans le coin (visible au survol) ou clic droit.
			if (hovered && !sid.empty())
			{
				const ImVec2 x(c1.x - 11.0f, c0.y + 11.0f);
				const ImVec2 m = ImGui::GetIO().MousePos;
				const bool onCross = m.x >= x.x - 11.0f && m.y <= x.y + 11.0f;
				dl->AddCircleFilled(x, 10.0f, onCross ? parch::kSeal : parch::kSealDark, 20);
				dl->AddCircle(x, 10.0f, parch::kGoldLight, 20);
				parch::DrawIcon(dl, parch::Icon::Cross, x, 13.0f, parch::kSealText, 1.8f);
				if (ImGui::IsMouseClicked(ImGuiMouseButton_Right) || (onCross && ImGui::IsMouseReleased(ImGuiMouseButton_Left)
					&& ImGui::GetDragDropPayload() == nullptr))
					m_presenter->AssignSlot(i, std::string());
			}
			if (hovered && spell != nullptr && ImGui::GetDragDropPayload() == nullptr)
			{
				ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12.0f, 8.0f));
				ImGui::SetTooltip("%s", spell->name.c_str());
				ImGui::PopStyleVar();
			}
			ImGui::PopID();
			char key[4];
			std::snprintf(key, sizeof(key), "%u", (i + 1u) % 10u);
			parch::TextCenter(dl, Type::Small, c0.x + slot * 0.5f, c1.y + 5.0f, parch::kOnLeather, key, true);
		}
		ImGui::SetCursorScreenPos(b0);
		ImGui::Dummy(ImVec2(avail.x, barH));
	}
}

#else  // !_WIN32 — stub no-op (pas d'ImGui hors client Windows).

namespace engine::render
{
	void GrimoireImGuiRenderer::Render() {}
	void GrimoireImGuiRenderer::DrawSpellIcon(const engine::client::SpellDisplay&, float, float, float) const {}
}

#endif
