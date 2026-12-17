#include "src/client/render/ClassSkillTreeImGuiRenderer.h"
#include "src/client/render/SkillIconCache.h"
#include "src/client/skills/ClassSkillTreeUi.h"
#include "src/client/ui_common/CharacterWindowLogic.h"

#if defined(_WIN32)
#	include "imgui.h"
#	include "src/client/render/LnParchment.h"

#include <algorithm>
#include <cstdio>
#include <string>

namespace engine::render
{
	using engine::client::SkillCellStatus;
	using engine::client::SkillTreeCell;
	using parch::Type;

	namespace
	{
		constexpr uint32_t kPerPage = engine::client::kSkillTreeLevelsPerPage;

		struct BranchLook { const char* name; const char* sub; };
		constexpr BranchLook kBranches[3] = {
			{ "Unitaire", "Une cible" }, { "Zone", "Plusieurs cibles" }, { "Défense", "Protection" } };

		/// Effet d'une technique sans le rappel de son nom (« Nom : effet. » → « Effet. »).
		std::string EffectText(const std::string& description)
		{
			const size_t sep = description.find(" : ");
			std::string out = sep == std::string::npos ? description : description.substr(sep + 3u);
			if (!out.empty() && out[0] >= 'a' && out[0] <= 'z')
				out[0] = static_cast<char>(out[0] - 'a' + 'A');
			return out;
		}
	}

	void ClassSkillTreeImGuiRenderer::Render()
	{
		if (m_presenter == nullptr || !m_embedded || !m_presenter->IsInitialized())
			return;
		const engine::client::ClassSkillTreeState& state = m_presenter->GetState();
		if (state.branches.size() < 3u || state.branches[0].tiers.empty())
		{
			ImGui::TextDisabled("%s", state.classId.empty() ? "En attente de votre classe..." : "Aucune technique pour cette classe.");
			return;
		}
		// Technique de la branche b au niveau donné (les paliers sont triés ; un niveau = un palier).
		auto cellAt = [&](size_t b, uint32_t level) -> const SkillTreeCell*
		{
			for (const SkillTreeCell& c : state.branches[b].tiers)
				if (c.skill.level == level)
					return &c;
			return nullptr;
		};
		auto iconOf = [&](const SkillTreeCell& c) -> uint64_t
		{
			return (m_iconCache != nullptr && !c.skill.iconFile.empty() && !state.classId.empty())
				? m_iconCache->GetOrLoad("icons/skills/" + state.classId + "/" + c.skill.iconFile) : 0u;
		};
		uint32_t maxLevel = 1u;
		for (const auto& b : state.branches)
			if (!b.tiers.empty())
				maxLevel = std::max(maxLevel, b.tiers.back().skill.level);
		const uint32_t pending = engine::client::CountPendingSkillChoices(state);
		if (m_selectedLevel == 0u || m_selectedLevel > maxLevel)
		{
			// Ouverture : le premier choix en attente, sinon le niveau du joueur.
			const uint32_t first = engine::client::FirstPendingSkillLevel(state);
			m_selectedLevel = first != 0u ? first : std::clamp(state.playerLevel, 1u, maxLevel);
			m_page = engine::client::SkillTreePageOf(m_selectedLevel);
		}

		ImDrawList* dl = ImGui::GetWindowDrawList();
		const ImVec2 avail = ImGui::GetContentRegionAvail();
		const ImVec2 origin = ImGui::GetCursorScreenPos();
		char note[96];
		if (pending == 0u)
			std::snprintf(note, sizeof(note), "Un choix par niveau, parmi trois techniques");
		else
			std::snprintf(note, sizeof(note), "%u choix en attente", pending);
		parch::Section(("La voie : " + engine::client::ClassDisplayName(state.classId)).c_str(), note, avail.x);

		// --- Pages de 12 niveaux.
		const uint32_t pages = engine::client::SkillTreePageOf(maxLevel) + 1u;
		const float chipW = (avail.x - 8.0f * static_cast<float>(pages - 1u)) / static_cast<float>(pages);
		for (uint32_t p = 0; p < pages; ++p)
		{
			char label[40];
			std::snprintf(label, sizeof(label), "Niveaux %u à %u", p * kPerPage + 1u, std::min((p + 1u) * kPerPage, maxLevel));
			if (p > 0)
				ImGui::SameLine(0.0f, 8.0f);
			if (parch::Chip(label, m_page == p, chipW))
				m_page = p;
		}

		// --- Chemin : niveaux en colonnes, branches en lignes.
		const float sheetH = std::clamp(avail.y * 0.36f, 190.0f, 236.0f);
		const ImVec2 map0(origin.x, ImGui::GetCursorScreenPos().y + 6.0f);
		const float mapH = origin.y + avail.y - sheetH - 14.0f - map0.y;
		constexpr float kLabelW = 128.0f;
		constexpr float kLegendH = 26.0f;
		const uint32_t l0 = m_page * kPerPage + 1u;
		const uint32_t l1 = std::min((m_page + 1u) * kPerPage, maxLevel);
		const float stepX = (avail.x - kLabelW) / static_cast<float>(kPerPage);
		const float stepY = (mapH - kLegendH) / 3.0f;
		const float big = std::clamp(std::min(stepX - 10.0f, stepY - 10.0f), 34.0f, 76.0f);
		auto center = [&](size_t b, uint32_t level)
		{
			return ImVec2(map0.x + kLabelW + (static_cast<float>(level - l0) + 0.5f) * stepX, map0.y + (static_cast<float>(b) + 0.5f) * stepY);
		};
		for (size_t b = 0; b < 3u; ++b)
		{
			const float y = map0.y + (static_cast<float>(b) + 0.5f) * stepY;
			parch::Text(dl, Type::Title, ImVec2(map0.x, y - 22.0f), parch::Ink(), kBranches[b].name, true);
			parch::Text(dl, Type::Small, ImVec2(map0.x, y + 3.0f), parch::InkSoft(), kBranches[b].sub);
			dl->AddLine(ImVec2(map0.x + kLabelW, y), ImVec2(map0.x + avail.x, y), IM_COL32(196, 172, 119, 255), 1.5f);
		}
		// Branche choisie à un niveau, -1 si aucune.
		auto chosenBranch = [&](uint32_t level) -> int
		{
			for (size_t b = 0; b < 3u; ++b)
				if (const SkillTreeCell* c = cellAt(b, level); c != nullptr && c->status == SkillCellStatus::Chosen)
					return static_cast<int>(b);
			return -1;
		};
		// Colonne du niveau détaillé.
		if (m_selectedLevel >= l0 && m_selectedLevel <= l1)
		{
			const float cx = center(0, m_selectedLevel).x;
			dl->AddRectFilled(ImVec2(cx - stepX * 0.5f + 2.0f, map0.y), ImVec2(cx + stepX * 0.5f - 2.0f, map0.y + mapH), IM_COL32(138, 58, 36, 28), 8.0f);
		}
		// Le chemin relie les choix faits de niveau en niveau, page précédente comprise.
		for (uint32_t level = l0; level <= l1; ++level)
		{
			const int to = chosenBranch(level);
			const int from = level > 1u ? chosenBranch(level - 1u) : -1;
			if (to < 0 || from < 0)
				continue;
			ImVec2 a = center(static_cast<size_t>(from), level - 1u);
			a.x = std::max(a.x, map0.x + kLabelW);
			const ImVec2 z = center(static_cast<size_t>(to), level);
			dl->AddLine(a, z, parch::Gold(), 7.0f);
			dl->AddLine(a, z, IM_COL32(247, 227, 172, 255), 2.0f);
		}
		for (uint32_t level = l0; level <= l1; ++level)
		{
			for (size_t b = 0; b < 3u; ++b)
			{
				const SkillTreeCell* cell = cellAt(b, level);
				if (cell == nullptr)
					continue;
				const bool chosen = cell->status == SkillCellStatus::Chosen;
				const bool open = cell->status == SkillCellStatus::Available;
				const bool dismissed = !chosen && !open && level <= state.playerLevel; // écartée par un autre choix
				const float size = (chosen || open) ? big : (dismissed ? big * 0.68f : big * 0.78f);
				const ImVec2 c = center(b, level);
				const ImVec2 q0(c.x - size * 0.5f, c.y - size * 0.5f);
				const ImVec2 q1(c.x + size * 0.5f, c.y + size * 0.5f);
				ImGui::SetCursorScreenPos(q0);
				ImGui::PushID(cell->skill.skillId.c_str());
				if (ImGui::InvisibleButton("##noeud", ImVec2(size, size)))
				{
					m_selectedLevel = level;
					m_confirmSkillId.clear();
				}
				const bool hovered = ImGui::IsItemHovered();
				ImGui::PopID();
				if (open || chosen || hovered)
					dl->AddRect(ImVec2(q0.x - 4, q0.y - 4), ImVec2(q1.x + 4, q1.y + 4),
						open ? IM_COL32(138, 58, 36, 120) : IM_COL32(168, 130, 58, 120), 11.0f, 0, 4.0f);
				const uint64_t tex = iconOf(*cell);
				dl->AddRectFilled(q0, q1, IM_COL32(29, 29, 36, 255), 7.0f);
				if (tex != 0u)
					dl->AddImageRounded(static_cast<ImTextureID>(tex), q0, q1, ImVec2(0, 0), ImVec2(1, 1), IM_COL32_WHITE, 7.0f);
				// Voile parchemin sur ce qui n'est pas accessible : lisible, mais en retrait.
				if (dismissed)
					dl->AddRectFilled(q0, q1, IM_COL32(230, 218, 190, 170), 7.0f);
				else if (!chosen && !open)
					dl->AddRectFilled(q0, q1, IM_COL32(190, 172, 134, 135), 7.0f);
				dl->AddRect(q0, q1, open ? parch::kSeal : (chosen ? parch::Gold() : IM_COL32(165, 142, 92, 255)), 7.0f, 0, (chosen || open) ? 2.5f : 1.0f);
				if (hovered)
				{
					ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12.0f, 8.0f));
					ImGui::BeginTooltip();
					ImGui::PushTextWrapPos(320.0f);
					ImGui::TextUnformatted(cell->skill.name.c_str());
					ImGui::TextDisabled("%s", EffectText(cell->skill.description).c_str());
					ImGui::PopTextWrapPos();
					ImGui::EndTooltip();
					ImGui::PopStyleVar();
				}
			}
			char num[12];
			std::snprintf(num, sizeof(num), "%u", level);
			const bool sel = level == m_selectedLevel;
			parch::TextCenter(dl, Type::Small, center(0, level).x, map0.y + mapH - kLegendH + 4.0f,
				sel ? parch::kSeal : (level <= state.playerLevel ? parch::Ink() : parch::InkSoft()), num, sel || level <= state.playerLevel);
		}

		// --- Pied : les trois techniques du niveau choisi, côte à côte.
		const ImVec2 s0(origin.x, origin.y + avail.y - sheetH);
		const ImVec2 s1(origin.x + avail.x, origin.y + avail.y);
		dl->AddRectFilled(s0, s1, parch::RowActive(), 8.0f);
		dl->AddRect(s0, s1, parch::Gold(), 8.0f, 0, 1.5f);
		const int picked = chosenBranch(m_selectedLevel);
		const bool reachable = m_selectedLevel <= state.playerLevel;
		char head[96];
		if (!reachable)
			std::snprintf(head, sizeof(head), "Niveau %u : à venir", m_selectedLevel);
		else if (picked >= 0)
			std::snprintf(head, sizeof(head), "Niveau %u : votre choix est fait", m_selectedLevel);
		else
			std::snprintf(head, sizeof(head), "Niveau %u : choisissez votre technique", m_selectedLevel);
		parch::Text(dl, Type::Title, ImVec2(s0.x + 16.0f, s0.y + 9.0f), reachable && picked < 0 ? IM_COL32(122, 46, 26, 255) : parch::Ink(), head, true);
		if (reachable && picked < 0)
		{
			const char* warn = "Choix définitif : les deux autres sont écartées.";
			if (parch::Measure(Type::Small, warn).x + parch::Measure(Type::Title, head).x + 60.0f < avail.x)
				parch::TextRight(dl, Type::Small, s1.x - 16.0f, s0.y + 12.0f, parch::InkSoft(), warn);
		}
		constexpr float kGap = 14.0f;
		const float cardW = (avail.x - 32.0f - 2.0f * kGap) / 3.0f;
		const ImVec2 k0(s0.x + 16.0f, s0.y + 40.0f);
		const float cardH = s1.y - 14.0f - k0.y;
		for (size_t b = 0; b < 3u; ++b)
		{
			const SkillTreeCell* cell = cellAt(b, m_selectedLevel);
			if (cell == nullptr)
				continue;
			const ImVec2 c0(k0.x + static_cast<float>(b) * (cardW + kGap), k0.y);
			const ImVec2 c1(c0.x + cardW, c0.y + cardH);
			const bool chosen = cell->status == SkillCellStatus::Chosen;
			parch::Card(dl, c0, c1, chosen, false);
			const float icon = std::clamp(cardH - 62.0f, 52.0f, 84.0f);
			const uint64_t tex = iconOf(*cell);
			if (tex != 0u)
				dl->AddImageRounded(static_cast<ImTextureID>(tex), ImVec2(c0.x + 12, c0.y + 12), ImVec2(c0.x + 12 + icon, c0.y + 12 + icon),
					ImVec2(0, 0), ImVec2(1, 1), IM_COL32_WHITE, 7.0f);
			const float tx = c0.x + icon + 24.0f;
			const float tw = c1.x - 12.0f - tx;
			parch::Text(dl, Type::Body, ImVec2(tx, c0.y + 10.0f), parch::Ink(), parch::Fit(Type::Body, cell->skill.name, tw).c_str(), true);
			char cost[64];
			std::snprintf(cost, sizeof(cost), "Coût %u %%, recharge %u s", cell->skill.resourceCostPercent, cell->skill.cooldownMs / 1000u);
			parch::Text(dl, Type::Small, ImVec2(tx, c0.y + 35.0f), parch::InkSoft(), parch::Fit(Type::Small, cost, tw).c_str());
			const float effectMaxH = c1.y - 52.0f - (c0.y + 56.0f);
			const std::string effect = EffectText(cell->skill.description);
			if (parch::Measure(Type::Small, effect.c_str(), tw).y <= effectMaxH + 4.0f)
				parch::Text(dl, Type::Small, ImVec2(tx, c0.y + 56.0f), parch::Ink(), effect.c_str(), false, tw);
			else
				parch::Text(dl, Type::Small, ImVec2(tx, c0.y + 56.0f), parch::Ink(), parch::Fit(Type::Small, effect, tw).c_str());

			// État ou bouton, en bas à droite de la carte.
			const float by = c1.y - 48.0f;
			if (chosen)
				parch::TextRight(dl, Type::Body, c1.x - 14.0f, by + 10.0f, parch::Good(), "Apprise", true);
			else if (cell->status == SkillCellStatus::Available)
			{
				// Deux clics : le serveur n'offre aucun retour en arrière.
				const bool confirming = m_confirmSkillId == cell->skill.skillId;
				const char* label = confirming ? "Confirmer" : "Choisir";
				const float bw = parch::Measure(Type::Title, "Confirmer").x + 34.0f;
				ImGui::SetCursorScreenPos(ImVec2(c1.x - 12.0f - bw, by));
				ImGui::PushID(static_cast<int>(b));
				if (parch::Button(label, ImVec2(bw, 38.0f), true))
				{
					if (confirming)
					{
						m_presenter->ChooseSkill(cell->skill.level, cell->skill.skillId);
						m_confirmSkillId.clear();
					}
					else
						m_confirmSkillId = cell->skill.skillId;
				}
				ImGui::PopID();
			}
			else
				parch::TextRight(dl, Type::Small, c1.x - 14.0f, by + 12.0f, parch::InkSoft(), reachable ? "Écartée" : "Verrouillée");
		}
		ImGui::SetCursorScreenPos(s0);
		ImGui::Dummy(ImVec2(avail.x, sheetH));
	}
}

#else  // !_WIN32 — stub no-op (pas d'ImGui hors client Windows).

namespace engine::render
{
	void ClassSkillTreeImGuiRenderer::Render() {}
}

#endif
