#include "src/client/render/ClassSkillTreeImGuiRenderer.h"
#include "src/client/skills/ClassSkillTreeUi.h"
#include "src/client/render/SkillIconCache.h"

#if defined(_WIN32)
#	include "imgui.h"

#include <cctype>
#include <string>

namespace engine::render
{
	namespace
	{
		/// TRV-05 (playtest 13/12/2026) — libellé français d'un type d'effet de compétence
		/// (les jetons anglais restent ceux des données et du réseau).
		/// \param kind jeton du catalogue (damage, defense, heal, buff, debuff, control…).
		/// \return libellé affiché ; le jeton brut s'il est inconnu.
		std::string EffectKindLabelFr(const std::string& rawKind)
		{
			std::string kind = rawKind; // jetons des données en casse mixte (« Damage »)
			for (char& c : kind)
				c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
			if (kind == "damage") return "dégâts";
			if (kind == "defense") return "défense";
			if (kind == "heal") return "soin";
			if (kind == "buff") return "renfort";
			if (kind == "debuff") return "affaiblissement";
			if (kind == "control") return "contrôle";
			if (kind == "dot") return "dégâts sur la durée";
			if (kind == "hot") return "soin sur la durée";
			if (kind == "aoe") return "zone";
			if (kind == "summon") return "invocation";
			return rawKind;
		}
	}

	void ClassSkillTreeImGuiRenderer::Render()
	{
		if (m_presenter == nullptr || (!m_embedded && !m_enabled) || !m_presenter->IsInitialized())
		{
			return;
		}
		const auto& state = m_presenter->GetState();

		// Mode embarqué : dessine dans l'onglet courant sans fenêtre propre.
		bool open = true;
		if (!m_embedded)
		{
			const float panelW = 860.f;
			const float panelH = 620.f;
			const float vpW = (m_viewportW > 0) ? static_cast<float>(m_viewportW) : 1280.f;
			const float vpH = (m_viewportH > 0) ? static_cast<float>(m_viewportH) : 720.f;
			ImGui::SetNextWindowPos(ImVec2((vpW - panelW) * 0.5f, (vpH - panelH) * 0.5f),
			                        ImGuiCond_FirstUseEver);
			ImGui::SetNextWindowSize(ImVec2(panelW, panelH), ImGuiCond_FirstUseEver);
			ImGui::SetNextWindowBgAlpha(0.96f);

			// Titre sans la classe (elle est deja affichee dans la ligne « Classe : ... »
			// ci-dessous -> evite le doublon). ##id stable pour ImGui.
			open = ImGui::Begin("Arbre de compétences##ln_skilltree", nullptr, ImGuiWindowFlags_NoCollapse);
		}
		if (open)
		{
			ImGui::TextDisabled("Classe : %s   |   Niveau joueur : %u",
			    state.classId.empty() ? "(inconnue)" : state.classId.c_str(),
			    state.playerLevel);
			ImGui::Separator();

			// 3 colonnes ALIGNEES (single / aoe / def) via des child-windows côte à
			// côte (SameLine) : l'ancienne API ImGui::Columns + un child par colonne
			// décalait les en-têtes verticalement.
			static const char* kBranchLabels[] = { "Branche : Single", "Branche : AoE", "Branche : Def" };
			static const char* kBranchIds[]    = { "single", "aoe", "def" };
			static const char* kWrapIds[]      = { "##skt_wrap_single", "##skt_wrap_aoe", "##skt_wrap_def" };
			static const char* kChildIds[]     = { "##skt_col_single", "##skt_col_aoe", "##skt_col_def" };

			const float kGap = 6.0f;
			const float kColW = (ImGui::GetContentRegionAvail().x - 2.0f * kGap) / 3.0f;
			const float kHeaderH = 52.0f;

			for (int colIdx = 0; colIdx < 3; ++colIdx)
			{
				if (colIdx > 0) { ImGui::SameLine(0.0f, kGap); }
				ImGui::BeginChild(kWrapIds[colIdx], ImVec2(kColW, 0.0f), false);

				// Cherche la branche correspondante dans l'état.
				const engine::client::SkillTreeBranch* branch = nullptr;
				if (colIdx < static_cast<int>(state.branches.size()))
				{
					branch = &state.branches[static_cast<size_t>(colIdx)];
				}
				const char* branchId = (branch != nullptr && !branch->id.empty())
					? branch->id.c_str() : kBranchIds[colIdx];

				// En-tête de colonne : image de branche si disponible
				// (icons/skills/branches/<branche>.png), sinon le libellé texte.
				bool headerDrawn = false;
				if (m_iconCache != nullptr)
				{
					const std::string branchIconPath =
						std::string("icons/skills/branches/") + branchId + ".png";
					float bw = 0.0f, bh = 0.0f;
					const uint64_t bTex = m_iconCache->GetOrLoad(branchIconPath, &bw, &bh);
					if (bTex != 0)
					{
						// Pleine largeur de colonne, hauteur PROPORTIONNELLE au ratio
						// natif (evite l'etirement vertical). Repli sur kHeaderH si la
						// taille native est inconnue.
						const float drawW = ImGui::GetContentRegionAvail().x;
						const float drawH = (bw > 0.0f) ? (drawW * bh / bw) : kHeaderH;
						ImGui::Image(static_cast<ImTextureID>(bTex), ImVec2(drawW, drawH));
						headerDrawn = true;
					}
				}
				if (!headerDrawn)
				{
					ImGui::TextUnformatted(kBranchLabels[colIdx]);
				}
				ImGui::Separator();

				// Zone défilante pour les 60 paliers.
				ImGui::BeginChild(kChildIds[colIdx], ImVec2(0, 0), true);

				if (branch == nullptr || branch->tiers.empty())
				{
					ImGui::TextDisabled("(aucun skill)");
				}
				else
				{
					for (const engine::client::SkillTreeCell& cell : branch->tiers)
					{
						ImGui::PushID(cell.skill.skillId.c_str());

						// Icône du palier (si disponible) à gauche du libellé. Repli
						// silencieux sur le texte seul si pas de cache / pas d'icône.
						if (m_iconCache != nullptr && !cell.skill.iconFile.empty() && !state.classId.empty())
						{
							const std::string iconPath =
								"icons/skills/" + state.classId + "/" + cell.skill.iconFile;
							const uint64_t texId = m_iconCache->GetOrLoad(iconPath);
							if (texId != 0)
							{
								ImGui::Image(static_cast<ImTextureID>(texId), ImVec2(28.0f, 28.0f));
								ImGui::SameLine();
							}
						}

						// Nom du skill seul (sans préfixe « Tier N — » : l'ordre vertical
						// de la colonne traduit déjà la progression).
						ImGui::TextUnformatted(cell.skill.name.c_str());

						// Tags compacts (coût / CD / effet).
						// TRV-05 (playtest 13/12/2026) — libellés en français : « recharge »
						// au lieu de « CD », type d'effet traduit (« damage » → « dégâts »).
						const std::string tags =
						    std::string("coût ") + std::to_string(cell.skill.resourceCostPercent) + "%"
						    + "  recharge " + std::to_string(cell.skill.cooldownMs / 1000u) + " s"
						    + "  " + EffectKindLabelFr(cell.skill.effectKind);
						ImGui::TextDisabled("%s", tags.c_str());

						// Affichage selon statut.
						switch (cell.status)
						{
							case engine::client::SkillCellStatus::Chosen:
								ImGui::TextColored(ImVec4(0.2f, 0.9f, 0.2f, 1.f), "  Appris");
								break;

							case engine::client::SkillCellStatus::Available:
							{
								const std::string btnLabel =
								    std::string("Choisir##") + branch->id
								    + "_" + std::to_string(cell.skill.tier);
								if (ImGui::Button(btnLabel.c_str()))
								{
									m_presenter->ChooseSkill(cell.skill.level, cell.skill.skillId);
								}
								break;
							}

							case engine::client::SkillCellStatus::Locked:
								ImGui::TextDisabled("  (niveau %u)", cell.skill.tier);
								break;
						}

						ImGui::Separator();
						ImGui::PopID();
					}
				}

				ImGui::EndChild(); // zone défilante des paliers
				ImGui::EndChild(); // wrapper de colonne (alignement)
			}
		}
		if (!m_embedded)
			ImGui::End();
	}
}

#else  // !_WIN32 — stub no-op (pas d'ImGui hors client Windows).

namespace engine::render
{
	void ClassSkillTreeImGuiRenderer::Render() {}
}

#endif
