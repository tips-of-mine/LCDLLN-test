// Monde jouable (chantier « Royaumes ») — carte du monde + bannière de lieu.
#include "src/client/render/WorldMapImGuiRenderer.h"
#include "src/client/ui_common/NumberFormat.h"
#include "src/client/world/places/WorldMapPresentation.h"
#include "src/client/world/places/WorldMapZoom.h"

#include "src/client/world/discovery/MapDiscoveryClient.h"
#include "src/client/world/places/WorldPlaces.h"
#include "src/shared/world/MapDiscovery.h"
#include "src/shared/world/MapFeatures.h"
#include "src/shared/world/WorldCells.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#if defined(_WIN32)
#	include "imgui.h"

namespace engine::render
{
	namespace
	{
		/// Couleur de marqueur par peuple dominant de la ville.
		ImU32 RaceColor(const std::string& race, int alpha = 255)
		{
			if (race == "humains") return IM_COL32(232, 208, 140, alpha);
			if (race == "elfes") return IM_COL32(128, 212, 120, alpha);
			if (race == "orcs") return IM_COL32(214, 128, 76, alpha);
			if (race == "nains") return IM_COL32(170, 178, 214, alpha);
			if (race == "demons") return IM_COL32(222, 82, 92, alpha);
			return IM_COL32(196, 196, 196, alpha);
		}

		/// Rayon du marqueur (px, à zoom 1) selon l'importance de la ville.
		float KindRadius(const std::string& kind)
		{
			if (kind == "capitale") return 6.5f;
			if (kind == "grande_ville" || kind == "forteresse") return 5.0f;
			if (kind == "ville") return 4.2f;
			return 3.2f;
		}

		/// Texte avec ombre portée (lisibilité sur la carte).
		void ShadowText(ImDrawList* dl, ImVec2 p, ImU32 col, const char* text)
		{
			dl->AddText(ImVec2(p.x + 1.0f, p.y + 1.0f), IM_COL32(0, 0, 0, 200), text);
			dl->AddText(p, col, text);
		}

		// --- Habillage parchemin (23/11/2026) -----------------------------------
		// La carte ne doit plus ressembler à une fenêtre système : fond parchemin
		// clair, encre brune, cadre usé, rouleaux de bois en haut et en bas. Couleurs
		// naturelles, peu saturées (direction artistique : réaliste / peint).

		/// Facteur d'échelle de l'habillage (25/11/2026) : proportionnel à la police
		/// courante (base 16 px), jamais sous 1. Sur un écran très large la police
		/// est agrandie : rouleaux, bords et filets suivent au lieu de rester à
		/// quelques pixels. Main thread, police ImGui courante.
		float SkinScale()
		{
			return std::max(1.0f, ImGui::GetFontSize() / 16.0f);
		}
		/// Hauteur (px) d'un rouleau de bois sur les bords haut et bas (à l'échelle).
		float RollH()
		{
			return 30.0f * SkinScale();
		}
		/// Débord horizontal (px) des rouleaux de part et d'autre de la fenêtre.
		float RollOverhang()
		{
			return 0.45f * RollH();
		}

		/// Textures de l'habillage (25/11/2026, rendues par Blender —
		/// tools/asset_pipeline/ui/map_parchment_blender.py). 0 = texture absente :
		/// repli sur le dessin vectoriel d'origine.
		struct ParchmentSkin
		{
			ImTextureID roll = 0;      ///< ui/map/map_roll.png (rouleau complet, 3 tranches)
			ImTextureID parchment = 0; ///< ui/map/map_parchment.png (répétable)
			ImTextureID edge = 0;      ///< ui/map/map_edge.png (bord usé, 9 tranches)
			float rollAspect = 6.4f;   ///< largeur / hauteur de map_roll.png
		};

		/// Part de la largeur de map_roll.png occupée par chaque pommeau (bague
		/// comprise) : ces tranches ne sont jamais étirées.
		constexpr float kRollCapFrac = 0.115f;
		/// Teinte (multiplicative) du parchemin vierge des zones inexplorées.
		constexpr ImU32 kFogTint = IM_COL32(210, 186, 146, 255);
		/// Repli sans texture : parchemin vierge uni des zones inexplorées.
		constexpr ImU32 kFogFlat = IM_COL32(178, 152, 110, 255);

		/// Côté (px) d'une tuile de parchemin à l'écran.
		float ParchmentTilePx()
		{
			return 384.0f * SkinScale();
		}

		/// Recouvre le rectangle [\p a, \p b] par la texture répétable \p tex, en
		/// tuiles de \p tile px alignées sur \p origin (le sampler ImGui est en
		/// CLAMP : chaque tuile coupée est émise avec ses propres UV). \p tint
		/// multiplie la couleur. N'écrit que dans \p dl.
		void AddTiledImage(ImDrawList* dl, ImTextureID tex, ImVec2 a, ImVec2 b, ImVec2 origin, float tile, ImU32 tint)
		{
			if (b.x <= a.x || b.y <= a.y || tile <= 0.0f)
				return;
			const int tx0 = static_cast<int>(std::floor((a.x - origin.x) / tile));
			const int tx1 = static_cast<int>(std::floor((b.x - origin.x - 0.001f) / tile));
			const int ty0 = static_cast<int>(std::floor((a.y - origin.y) / tile));
			const int ty1 = static_cast<int>(std::floor((b.y - origin.y - 0.001f) / tile));
			for (int ty = ty0; ty <= ty1; ++ty)
				for (int tx = tx0; tx <= tx1; ++tx)
				{
					const float ox = origin.x + tx * tile, oy = origin.y + ty * tile;
					const ImVec2 c0(std::max(a.x, ox), std::max(a.y, oy));
					const ImVec2 c1(std::min(b.x, ox + tile), std::min(b.y, oy + tile));
					if (c1.x <= c0.x || c1.y <= c0.y)
						continue;
					dl->AddImage(tex, c0, c1, ImVec2((c0.x - ox) / tile, (c0.y - oy) / tile),
						ImVec2((c1.x - ox) / tile, (c1.y - oy) / tile), tint);
				}
		}

		/// Couleurs ImGui poussées par PushParchmentStyle (à dépiler par PopParchmentStyle).
		constexpr int kParchmentColorCount = 15;
		/// Variables de style poussées par PushParchmentStyle.
		constexpr int kParchmentVarCount = 3;

		/// Empile le style parchemin de la fenêtre carte : fond, encre, cadre, boutons,
		/// info-bulles (les info-bulles ouvertes pendant la fenêtre héritent du style).
		/// Effet de bord : pile de styles ImGui ; appeler PopParchmentStyle après End().
		void PushParchmentStyle()
		{
			ImGui::PushStyleColor(ImGuiCol_WindowBg,         ImVec4(0.87f, 0.80f, 0.64f, 0.98f)); // parchemin
			ImGui::PushStyleColor(ImGuiCol_PopupBg,          ImVec4(0.89f, 0.83f, 0.68f, 0.97f)); // info-bulles
			ImGui::PushStyleColor(ImGuiCol_Border,           ImVec4(0.38f, 0.25f, 0.13f, 1.00f)); // bord usé brun
			ImGui::PushStyleColor(ImGuiCol_Text,             ImVec4(0.24f, 0.16f, 0.09f, 1.00f)); // encre
			ImGui::PushStyleColor(ImGuiCol_TextDisabled,     ImVec4(0.43f, 0.33f, 0.22f, 1.00f)); // encre pâlie
			ImGui::PushStyleColor(ImGuiCol_Separator,        ImVec4(0.38f, 0.25f, 0.13f, 0.70f));
			ImGui::PushStyleColor(ImGuiCol_Button,           ImVec4(0.77f, 0.67f, 0.49f, 0.90f)); // parchemin foncé
			ImGui::PushStyleColor(ImGuiCol_ButtonHovered,    ImVec4(0.71f, 0.60f, 0.39f, 1.00f));
			ImGui::PushStyleColor(ImGuiCol_ButtonActive,     ImVec4(0.63f, 0.50f, 0.31f, 1.00f));
			ImGui::PushStyleColor(ImGuiCol_ResizeGrip,        ImVec4(0.38f, 0.25f, 0.13f, 0.25f));
			ImGui::PushStyleColor(ImGuiCol_ResizeGripHovered, ImVec4(0.38f, 0.25f, 0.13f, 0.55f));
			ImGui::PushStyleColor(ImGuiCol_ResizeGripActive,  ImVec4(0.38f, 0.25f, 0.13f, 0.80f));
			ImGui::PushStyleColor(ImGuiCol_FrameBg,          ImVec4(0.77f, 0.67f, 0.49f, 0.60f));
			ImGui::PushStyleColor(ImGuiCol_TitleBg,          ImVec4(0.55f, 0.38f, 0.21f, 1.00f)); // inutilisé (sans barre), par cohérence
			ImGui::PushStyleColor(ImGuiCol_TitleBgActive,    ImVec4(0.55f, 0.38f, 0.21f, 1.00f));
			ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 2.0f);
			ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 2.0f);
			// Marge haute / basse : place pour les rouleaux de bois.
			ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(16.0f * SkinScale(), RollH() * 0.75f + 6.0f));
		}

		/// Dépile le style empilé par PushParchmentStyle.
		void PopParchmentStyle()
		{
			ImGui::PopStyleVar(kParchmentVarCount);
			ImGui::PopStyleColor(kParchmentColorCount);
		}

		/// Dessine un rouleau de bois horizontal centré verticalement sur \p cy, de
		/// \p x0 à \p x1 (px), avec deux pommeaux aux extrémités. Avec la texture
		/// \p skin.roll : 3 tranches (pommeaux à leur proportion, corps étiré — le
		/// fil du bois est parallèle à l'axe). Sans texture : dessin vectoriel.
		void DrawWoodRoll(ImDrawList* dl, const ParchmentSkin& skin, float x0, float x1, float cy)
		{
			const float h = RollH();
			if (skin.roll != 0)
			{
				const float top = cy - h * 0.5f, bot = cy + h * 0.5f;
				const float capW = std::min(h * skin.rollAspect * kRollCapFrac, (x1 - x0) * 0.5f);
				dl->AddImage(skin.roll, ImVec2(x0, top), ImVec2(x0 + capW, bot), ImVec2(0, 0), ImVec2(kRollCapFrac, 1));
				dl->AddImage(skin.roll, ImVec2(x0 + capW, top), ImVec2(x1 - capW, bot), ImVec2(kRollCapFrac, 0), ImVec2(1.0f - kRollCapFrac, 1));
				dl->AddImage(skin.roll, ImVec2(x1 - capW, top), ImVec2(x1, bot), ImVec2(1.0f - kRollCapFrac, 0), ImVec2(1, 1));
				return;
			}
			const float top = cy - h * 0.5f, bot = cy + h * 0.5f, mid = cy - h * 0.12f;
			const ImU32 light = IM_COL32(150, 104, 62, 255), dark = IM_COL32(74, 46, 24, 255);
			// Corps : clair vers le haut (lumière), sombre vers le bas.
			dl->AddRectFilledMultiColor(ImVec2(x0, top), ImVec2(x1, mid), dark, dark, light, light);
			dl->AddRectFilledMultiColor(ImVec2(x0, mid), ImVec2(x1, bot), light, light, dark, dark);
			dl->AddLine(ImVec2(x0, top + 3.0f), ImVec2(x1, top + 3.0f), IM_COL32(186, 140, 92, 120), 1.0f); // reflet
			dl->AddRect(ImVec2(x0, top), ImVec2(x1, bot), IM_COL32(48, 30, 16, 255), 2.0f, 0, 1.2f);
			// Pommeaux tournés.
			for (const float x : { x0, x1 })
			{
				dl->AddCircleFilled(ImVec2(x, cy), h * 0.62f, IM_COL32(96, 62, 32, 255));
				dl->AddCircleFilled(ImVec2(x - h * 0.12f, cy - h * 0.14f), h * 0.28f, IM_COL32(140, 96, 56, 255));
				dl->AddCircle(ImVec2(x, cy), h * 0.62f, IM_COL32(48, 30, 16, 255), 0, 1.2f);
			}
		}

		/// Fond de la fenêtre courante : parchemin texturé répété puis bord usé en 9
		/// tranches (repli : bandes dégradées). À appeler juste après Begin (sous le
		/// contenu) ; dessine sur la draw list de la fenêtre, hors de sa découpe.
		void DrawParchmentBackground(const ParchmentSkin& skin)
		{
			ImDrawList* dl = ImGui::GetWindowDrawList();
			const ImVec2 wp = ImGui::GetWindowPos();
			const ImVec2 ws = ImGui::GetWindowSize();
			const ImVec2 we(wp.x + ws.x, wp.y + ws.y);
			dl->PushClipRectFullScreen();
			if (skin.parchment != 0)
				AddTiledImage(dl, skin.parchment, wp, we, wp, ParchmentTilePx(), IM_COL32_WHITE);
			if (skin.edge != 0)
			{
				// 9 tranches : coins à taille fixe, bords étirés, centre vide.
				const float c = std::min({ 40.0f * SkinScale(), ws.x * 0.5f, ws.y * 0.5f });
				const float k = 0.25f; // part de la texture occupée par un coin
				const float xs[4] = { wp.x, wp.x + c, we.x - c, we.x };
				const float ys[4] = { wp.y, wp.y + c, we.y - c, we.y };
				const float us[4] = { 0.0f, k, 1.0f - k, 1.0f };
				for (int j = 0; j < 3; ++j)
					for (int i = 0; i < 3; ++i)
					{
						if (i == 1 && j == 1)
							continue;
						dl->AddImage(skin.edge, ImVec2(xs[i], ys[j]), ImVec2(xs[i + 1], ys[j + 1]),
							ImVec2(us[i], us[j]), ImVec2(us[i + 1], us[j + 1]));
					}
				dl->PopClipRect();
				return;
			}
			// Bords vieillis : bandes dégradées (brun translucide -> transparent).
			const float e = 16.0f;
			const ImU32 edge = IM_COL32(120, 84, 44, 90), clear = IM_COL32(120, 84, 44, 0);
			dl->AddRectFilledMultiColor(wp, ImVec2(wp.x + e, we.y), edge, clear, clear, edge);
			dl->AddRectFilledMultiColor(ImVec2(we.x - e, wp.y), we, clear, edge, edge, clear);
			dl->AddRectFilledMultiColor(wp, ImVec2(we.x, wp.y + e * 2.0f), edge, edge, clear, clear);
			dl->AddRectFilledMultiColor(ImVec2(wp.x, we.y - e * 2.0f), we, clear, clear, edge, edge);
			dl->PopClipRect();
		}

		/// Rouleaux de bois sur les bords haut et bas de la fenêtre courante, par-dessus
		/// le contenu. À appeler juste avant End ; celui du haut est fixe, celui du
		/// bas suit le déroulé (bord bas de la fenêtre).
		void DrawParchmentRolls(const ParchmentSkin& skin)
		{
			ImDrawList* dl = ImGui::GetWindowDrawList();
			const ImVec2 wp = ImGui::GetWindowPos();
			const ImVec2 ws = ImGui::GetWindowSize();
			const float h = RollH(), ov = RollOverhang();
			dl->PushClipRectFullScreen();
			DrawWoodRoll(dl, skin, wp.x - ov, wp.x + ws.x + ov, wp.y + h * 0.15f);
			DrawWoodRoll(dl, skin, wp.x - ov, wp.x + ws.x + ov, wp.y + ws.y - h * 0.15f);
			dl->PopClipRect();
		}

		/// FIX.12 / FIX.15 — Dessine plans d'eau, routes, rues et bâtiments (map_features.bin) visibles
		/// dans la vue. \param worldToScreen projette un point GLOBAL (x, z) à
		/// l'écran ; \param wx0,wz0,wx1,wz1 emprise monde de la vue (m) ;
		/// \param pxPerM échelle courante (px par mètre). Rues masquées au-delà de
		/// 6 km visibles, bâtiments au-delà de 8 km (illisibles, coût inutile).
		/// Doit précéder le voile : ce qui n'est pas découvert reste caché.
		template <typename WorldToScreen>
		void DrawMapFeatures(ImDrawList* dl, const engine::world::mapfeatures::MapFeatures& f,
			float wx0, float wz0, float wx1, float wz1, float pxPerM, WorldToScreen&& worldToScreen)
		{
			namespace mf = engine::world::mapfeatures;
			const float visibleM = wx1 - wx0;
			const bool showStreets = visibleM <= 6000.0f;
			const bool showBuildings = visibleM <= 8000.0f;
			// Playtest PRF-01 (18/12/2026) : la vue d'ensemble faisait tomber le jeu à 17 i/s
			// (Update 66-72 ms) : chaque sommet de chaque route et rivière du monde était
			// envoyé à ImGui, souvent plusieurs par pixel. Les sommets à moins de 1,5 px du
			// précédent sont sautés (même tracé à l'écran) ; les chemins disparaissent
			// au-delà de 60 km visibles (moins d'un pixel de large, illisibles).
			const bool showPaths = visibleM <= 60000.0f;
			static thread_local std::vector<ImVec2> pts;
			pts.clear();
			const auto pushDecimated = [](std::vector<ImVec2>& out, ImVec2 p, bool force) {
				if (!out.empty() && !force)
				{
					const float dx = p.x - out.back().x, dy = p.y - out.back().y;
					if (dx * dx + dy * dy < 1.5f * 1.5f)
						return;
				}
				out.push_back(p);
			};
			// FIX.15 — plans d'eau d'abord (routes et ponts par-dessus) : lacs en
			// éventail depuis leur centre (contours étoilés), rivières en
			// polylignes, d'au moins 1,5 px pour rester visibles en vue large.
			const ImU32 waterCol = IM_COL32(64, 112, 168, 255);
			for (const mf::MapWater& w : f.waters)
			{
				if (w.PointCount() < 2u)
					continue;
				if (w.maxX < wx0 || w.minX > wx1 || w.maxZ < wz0 || w.minZ > wz1)
					continue;
				pts.clear();
				for (size_t i = 0; i < w.PointCount(); ++i)
					pushDecimated(pts, worldToScreen(w.xz[2 * i], w.xz[2 * i + 1]), i + 1 == w.PointCount());
				if (pts.size() < 2u)
					continue;
				if (w.kind == mf::MapWaterKind::Lake && pts.size() >= 3u)
				{
					float cx = 0.0f, cz = 0.0f;
					mf::LakeCenter(w, cx, cz);
					const ImVec2 c = worldToScreen(cx, cz);
					for (size_t i = 0; i < pts.size(); ++i)
						dl->AddTriangleFilled(c, pts[i], pts[(i + 1) % pts.size()], waterCol);
					// Contour : un petit lac reste visible même réduit à quelques pixels.
					dl->AddPolyline(pts.data(), static_cast<int>(pts.size()), waterCol, ImDrawFlags_Closed, 1.5f);
				}
				else
				{
					const float thick = std::clamp(w.widthM * pxPerM, 1.5f, 16.0f);
					dl->AddPolyline(pts.data(), static_cast<int>(pts.size()), waterCol, ImDrawFlags_None, thick);
				}
			}
			// Ordre : chemins et rues d'abord, grandes routes par-dessus.
			static constexpr mf::MapRoadKind kOrder[4] = { mf::MapRoadKind::Street, mf::MapRoadKind::Path, mf::MapRoadKind::Road, mf::MapRoadKind::Major };
			for (mf::MapRoadKind kind : kOrder)
			{
				if (kind == mf::MapRoadKind::Street && !showStreets)
					continue;
				if (kind == mf::MapRoadKind::Path && !showPaths)
					continue;
				ImU32 col = IM_COL32(176, 140, 92, 255);
				float minPx = 1.5f;
				switch (kind)
				{
				case mf::MapRoadKind::Major: col = IM_COL32(214, 176, 112, 255); minPx = 2.5f; break;
				case mf::MapRoadKind::Road: col = IM_COL32(190, 152, 100, 255); minPx = 2.0f; break;
				case mf::MapRoadKind::Path: col = IM_COL32(156, 128, 92, 255); minPx = 1.2f; break;
				case mf::MapRoadKind::Street: col = IM_COL32(208, 194, 164, 255); minPx = 1.2f; break;
				}
				for (const mf::MapRoad& r : f.roads)
				{
					if (r.kind != kind || r.PointCount() < 2u)
						continue;
					if (r.maxX < wx0 || r.minX > wx1 || r.maxZ < wz0 || r.minZ > wz1)
						continue;
					pts.clear();
					for (size_t i = 0; i < r.PointCount(); ++i)
						pushDecimated(pts, worldToScreen(r.xz[2 * i], r.xz[2 * i + 1]), i + 1 == r.PointCount());
					if (pts.size() < 2u)
						continue;
					const float thick = std::clamp(r.widthM * pxPerM, minPx, 14.0f);
					dl->AddPolyline(pts.data(), static_cast<int>(pts.size()), col, ImDrawFlags_None, thick);
				}
			}
			if (!showBuildings)
				return;
			const ImU32 fill = IM_COL32(120, 96, 78, 255);
			const ImU32 edge = IM_COL32(40, 30, 24, 255);
			float c[8];
			for (const mf::MapBuilding& b : f.buildings)
			{
				const float r = std::max(b.halfW, b.halfD) * 1.42f;
				if (b.x + r < wx0 || b.x - r > wx1 || b.z + r < wz0 || b.z - r > wz1)
					continue;
				mf::BuildingCorners(b, c);
				const ImVec2 a = worldToScreen(c[0], c[1]), bb = worldToScreen(c[2], c[3]);
				const ImVec2 cc = worldToScreen(c[4], c[5]), d = worldToScreen(c[6], c[7]);
				dl->AddQuadFilled(a, bb, cc, d, fill);
				// Contour seulement quand le bâtiment fait quelques pixels.
				if (r * pxPerM >= 4.0f)
					dl->AddQuad(a, bb, cc, d, edge, 1.0f);
			}
		}

		/// Voile des zones non découvertes. \param worldToScreen projette un point
		/// GLOBAL (x, z) à l'écran (projection affine : même échelle partout) ;
		/// \param u0,v0,u1,v1 emprise de la vue en coordonnées normalisées carte.
		///
		/// Lot D (bug 4) — trois régimes selon la taille d'une case à l'écran :
		///  - case ≥ 1,5 px : le contour lissé (dsc::IsPointRevealedSmooth) est
		///    calculé dans une grille locale qui inclut les cases des cellules
		///    voisines ; une cellule JAMAIS visitée qui touche une cellule visitée
		///    est traitée comme des cases cachées de cette même grille (le contour
		///    arrondi traverse donc la frontière de cellule au lieu d'être coupé
		///    net). Sous-cases de bord : 2 à 12 par côté dès 6 px, 1 à 2 en dessous
		///    (avant : carrés bruts sous 6 px) ;
		///  - case < 1,5 px : le contour est sous le pixel ; les cases sont
		///    regroupées en blocs d'au moins 1,5 px, voilés si moins de la moitié de
		///    leurs cases est découverte (sous-échantillonnage moyenné, coût ≤ une
		///    lecture par case comme avant) ;
		///  - cellules jamais visitées sans voisine visitée : voilées en entier
		///    (séries fusionnées par rangée).
		/// Coût : voisinage 5 × 5 par table de sommes (O(1) par case). Main thread
		/// (ImGui), entre NewFrame et Render ; n'écrit que dans \p dl.
		template <typename WorldToScreen>
		void DrawDiscoveryFog(ImDrawList* dl, const engine::client::MapDiscoveryClient& disc,
			const engine::client::WorldPlaces& places, float u0, float v0, float u1, float v1, WorldToScreen&& worldToScreen,
			ImTextureID fogTex, ImVec2 tileOrigin, float tilePx)
		{
			namespace cells = engine::world::cells;
			namespace dsc = engine::world::discovery;
			// FIX.12 — voile opaque : rien de la carte ne doit transparaître hors des
			// zones explorées. 25/11/2026 : le noir est remplacé par du parchemin
			// vierge (texture répétée, teintée), comme une carte ancienne pas
			// encore tracée ; repli uni si la texture manque.
			float wx0 = 0, wz0 = 0, wx1 = 0, wz1 = 0;
			places.MapUvToWorld(u0, v0, wx0, wz0);
			places.MapUvToWorld(u1, v1, wx1, wz1);
			const cells::CellCoord nw = cells::CellFromPosition(std::min(wx0, wx1), std::min(wz0, wz1));
			const cells::CellCoord se = cells::CellFromPosition(std::max(wx0, wx1), std::max(wz0, wz1));
			const double C = cells::kCellSizeMeters;
			const double T = dsc::kTileM;
			const int R = dsc::kDisplaySmoothRadiusTiles;
			const int N = dsc::kTilesPerSide;
			const double vx0 = std::min(wx0, wx1), vx1 = std::max(wx0, wx1);
			const double vz0 = std::min(wz0, wz1), vz1 = std::max(wz0, wz1);
			// Rectangle de voile (monde) ; \p alpha255 = opacité (255 = opaque, bord flou en dessous).
			auto rect = [&](double xa, double za, double xb, double zb, int alpha255 = 255) {
				const ImVec2 a = worldToScreen(static_cast<float>(xa), static_cast<float>(za));
				const ImVec2 b = worldToScreen(static_cast<float>(xb), static_cast<float>(zb));
				const ImVec2 lo(std::min(a.x, b.x), std::min(a.y, b.y)), hi(std::max(a.x, b.x), std::max(a.y, b.y));
				const auto withAlpha = [alpha255](ImU32 c) {
					return (c & ~IM_COL32_A_MASK) | (static_cast<ImU32>(alpha255) << IM_COL32_A_SHIFT);
				};
				if (fogTex != 0)
					AddTiledImage(dl, fogTex, lo, hi, tileOrigin, tilePx, withAlpha(kFogTint));
				else
					dl->AddRectFilled(lo, hi, withAlpha(kFogFlat));
			};
			// Taille d'une case à l'écran (px), mesurée près de la vue.
			const float pxPerTile = std::fabs(worldToScreen(static_cast<float>(vx0 + T), static_cast<float>(vz0)).x
				- worldToScreen(static_cast<float>(vx0), static_cast<float>(vz0)).x);
			const bool fine = pxPerTile >= 1.5f;
			// Sous-cases par côté pour une case de bord (régime fin).
			const int sub = pxPerTile >= 6.0f ? std::clamp(static_cast<int>(pxPerTile / 4.0f), 2, 12)
				: std::clamp(static_cast<int>(pxPerTile / 2.5f), 1, 2);
			const double subM = T / sub;
			// Poids gaussiens SÉPARABLES de dsc::IsPointRevealedSmooth (même σ =
			// kDisplaySmoothSigmaM, même voisinage (2R + 1)², même seuil 0,5), précalculés
			// pour les \ref sub positions d'un échantillon dans sa case : un point de la
			// sous-case s est à (s + 0,5) / sub case du bord, sa case voisine d à
			// (d + 0,5 − (s + 0,5) / sub) cases. exp(−(dx² + dz²) / 2σ²) =
			// exp(−dx² / 2σ²) · exp(−dz² / 2σ²) : 2 × 5 poids au lieu de 25 exp et 25
			// appels indirects par échantillon (≈ 25 fois plus rapide, même contour).
			const int K = 2 * R + 1;
			std::vector<double> wSub(static_cast<size_t>(sub) * static_cast<size_t>(K));
			std::vector<double> wSum(static_cast<size_t>(sub), 0.0);
			{
				const double inv2s2 = 1.0 / (2.0 * dsc::kDisplaySmoothSigmaM * dsc::kDisplaySmoothSigmaM);
				for (int s = 0; s < sub; ++s)
					for (int d = -R; d <= R; ++d)
					{
						const double off = ((d + 0.5) - (s + 0.5) / sub) * T;
						const double w = std::exp(-off * off * inv2s2);
						wSub[static_cast<size_t>(s) * static_cast<size_t>(K) + static_cast<size_t>(d + R)] = w;
						wSum[static_cast<size_t>(s)] += w;
					}
			}

			// Une des 8 voisines de \p c a-t-elle été visitée ? (son contour lissé
			// peut alors déborder dans \p c).
			auto touchesVisited = [&](cells::CellCoord c) -> bool {
				for (int dn = -1; dn <= 1; ++dn)
					for (int de = -1; de <= 1; ++de)
						if ((dn != 0 || de != 0) && disc.Find(cells::CellCoord{ c.n + dn, c.e + de }) != nullptr)
							return true;
				return false;
			};

			// Grilles réutilisées d'une cellule à l'autre (évite une allocation par cellule).
			std::vector<uint8_t> grid;
			std::vector<int> sat;

			// Régime fin : cellule \p c (\p bm nul = jamais visitée, cases toutes cachées).
			auto drawCellSmooth = [&](cells::CellCoord c, const dsc::CellBitmap* bm) {
				const cells::CellPoint mn = cells::CellMinCorner(c);
				// Cases de la cellule recoupant la vue (le reste est hors écran).
				const int tx0 = std::clamp(static_cast<int>(std::floor((vx0 - mn.x) / T)), 0, N - 1);
				const int tx1 = std::clamp(static_cast<int>(std::floor((vx1 - mn.x) / T)), 0, N - 1);
				const int tz0 = std::clamp(static_cast<int>(std::floor((vz0 - mn.z) / T)), 0, N - 1);
				const int tz1 = std::clamp(static_cast<int>(std::floor((vz1 - mn.z) / T)), 0, N - 1);
				// Grille locale des cases découvertes (vue + marge R), lue une seule
				// fois : les cases hors cellule viennent des cellules voisines.
				const int gw = tx1 - tx0 + 1 + 2 * R, gh = tz1 - tz0 + 1 + 2 * R;
				grid.assign(static_cast<size_t>(gw) * static_cast<size_t>(gh), 0u);
				const dsc::CellBitmap* lastNb = nullptr;
				cells::CellCoord lastCell{ c.n + 1000, c.e };
				for (int lz = 0; lz < gh; ++lz)
					for (int lx = 0; lx < gw; ++lx)
					{
						const int tx = tx0 - R + lx, tz = tz0 - R + lz;
						bool f = false;
						if (tx >= 0 && tz >= 0 && tx < N && tz < N)
							f = bm != nullptr && bm->Get(tx, tz);
						else
						{
							const dsc::TileRef t = dsc::TileAt(mn.x + (tx + 0.5) * T, mn.z + (tz + 0.5) * T);
							if (t.cell != lastCell) { lastCell = t.cell; lastNb = disc.Find(t.cell); }
							f = lastNb != nullptr && lastNb->Get(t.tx, t.tz);
						}
						grid[static_cast<size_t>(lz) * static_cast<size_t>(gw) + static_cast<size_t>(lx)] = f ? 1u : 0u;
					}
				// Table de sommes (gw + 1) × (gh + 1) : voisinage 5 × 5 en O(1).
				const size_t sw = static_cast<size_t>(gw) + 1u;
				sat.assign(sw * (static_cast<size_t>(gh) + 1u), 0);
				for (int lz = 0; lz < gh; ++lz)
					for (int lx = 0; lx < gw; ++lx)
						sat[(static_cast<size_t>(lz) + 1u) * sw + static_cast<size_t>(lx) + 1u] =
							grid[static_cast<size_t>(lz) * static_cast<size_t>(gw) + static_cast<size_t>(lx)]
							+ sat[static_cast<size_t>(lz) * sw + static_cast<size_t>(lx) + 1u]
							+ sat[(static_cast<size_t>(lz) + 1u) * sw + static_cast<size_t>(lx)]
							- sat[static_cast<size_t>(lz) * sw + static_cast<size_t>(lx)];
				// Sous-case (sx, sz) de la case (tx, tz) affichée « découverte » : moyenne
				// gaussienne séparable du voisinage (2R + 1)² lu dans la grille locale
				// (équivalent de dsc::IsPointRevealedSmooth, cf. wSub).
				// 25/11/2026 : renvoie la COUVERTURE lissée dans [0, 1] (et non plus le
				// seul test ≥ 0,5) : le bord de zone est voilé en fondu (WorldMapFogAlpha).
				auto coverage = [&](int tx, int tz, int sx, int sz) -> float {
					const double* wx = &wSub[static_cast<size_t>(sx) * static_cast<size_t>(K)];
					const double* wz = &wSub[static_cast<size_t>(sz) * static_cast<size_t>(K)];
					const size_t lx0 = static_cast<size_t>(tx - tx0), lz0 = static_cast<size_t>(tz - tz0);
					double f = 0.0;
					for (int dj = 0; dj < K; ++dj)
					{
						const uint8_t* row = &grid[(lz0 + static_cast<size_t>(dj)) * static_cast<size_t>(gw) + lx0];
						double rowSum = 0.0;
						for (int di = 0; di < K; ++di)
							if (row[di] != 0u)
								rowSum += wx[di];
						f += wz[dj] * rowSum;
					}
					return static_cast<float>(f / (wSum[static_cast<size_t>(sx)] * wSum[static_cast<size_t>(sz)]));
				};
				// Niveau d'opacité quantifié d'une sous-case (0 = pas de voile).
				auto fogLevel = [&](int tx, int tz, int sx, int sz) -> int {
					return engine::client::WorldMapFogLevel(engine::client::WorldMapFogAlpha(coverage(tx, tz, sx, sz)));
				};
				const int maxLevel = engine::client::kWorldMapFogLevels - 1;
				// État du voisinage 5 × 5 d'une case : 0 rien, 1 mélange, 2 tout découvert.
				const int all = (2 * R + 1) * (2 * R + 1);
				auto neighbourhood = [&](int tx, int tz) -> int {
					const size_t xa = static_cast<size_t>(tx - tx0), xb = xa + static_cast<size_t>(2 * R + 1);
					const size_t za = static_cast<size_t>(tz - tz0), zb = za + static_cast<size_t>(2 * R + 1);
					const int n = sat[zb * sw + xb] - sat[za * sw + xb] - sat[zb * sw + xa] + sat[za * sw + xa];
					return n == 0 ? 0 : (n == all ? 2 : 1);
				};
				for (int tz = tz0; tz <= tz1; ++tz)
				{
					int tx = tx0;
					while (tx <= tx1)
					{
						const int state = neighbourhood(tx, tz);
						if (state == 2) { ++tx; continue; }
						if (state == 1)
						{
							// Bord de zone : sous-cases voilées en fondu, par séries
							// horizontales de même niveau d'opacité.
							int rowLvl[12];
							for (int sz = 0; sz < sub; ++sz)
							{
								// Niveaux de la rangée calculés une seule fois (sub ≤ 12).
								for (int k = 0; k < sub; ++k)
									rowLvl[k] = fogLevel(tx, tz, k, sz);
								int sx = 0;
								while (sx < sub)
								{
									const int lvl = rowLvl[sx];
									if (lvl == 0) { ++sx; continue; }
									const int s0 = sx;
									while (sx < sub && rowLvl[sx] == lvl) ++sx;
									rect(mn.x + tx * T + s0 * subM, mn.z + tz * T + sz * subM,
										mn.x + tx * T + sx * subM, mn.z + tz * T + (sz + 1) * subM,
										lvl * 255 / maxLevel);
								}
							}
							++tx;
							continue;
						}
						// Série de cases entièrement voilées (aucune découverte autour).
						const int start = tx;
						while (tx <= tx1 && neighbourhood(tx, tz) == 0) ++tx;
						rect(mn.x + start * T, mn.z + tz * T, mn.x + tx * T, mn.z + (tz + 1) * T);
					}
				}
			};

			// Vue large : blocs de B × B cases (≥ 1,5 px), voilés si moins de la
			// moitié de leurs cases est découverte. \p bm non nul (cellule visitée).
			auto drawCellCoarse = [&](cells::CellCoord c, const dsc::CellBitmap& bm) {
				const cells::CellPoint mn = cells::CellMinCorner(c);
				const int B = std::clamp(static_cast<int>(std::ceil(1.5f / std::max(pxPerTile, 1.0e-4f))), 1, N);
				const int tx0 = std::clamp(static_cast<int>(std::floor((vx0 - mn.x) / T)), 0, N - 1);
				const int tx1 = std::clamp(static_cast<int>(std::floor((vx1 - mn.x) / T)), 0, N - 1);
				const int tz0 = std::clamp(static_cast<int>(std::floor((vz0 - mn.z) / T)), 0, N - 1);
				const int tz1 = std::clamp(static_cast<int>(std::floor((vz1 - mn.z) / T)), 0, N - 1);
				auto blockHidden = [&](int bx, int bz) -> bool {
					const int xa = bx * B, xb = std::min(N, xa + B);
					const int za = bz * B, zb = std::min(N, za + B);
					int n = 0;
					for (int tz = za; tz < zb; ++tz)
						for (int tx = xa; tx < xb; ++tx)
							n += bm.Get(tx, tz) ? 1 : 0;
					return 2 * n < (xb - xa) * (zb - za);
				};
				for (int bz = tz0 / B; bz <= tz1 / B; ++bz)
				{
					int bx = tx0 / B;
					while (bx <= tx1 / B)
					{
						if (!blockHidden(bx, bz)) { ++bx; continue; }
						const int start = bx;
						while (bx <= tx1 / B && blockHidden(bx, bz)) ++bx;
						rect(mn.x + start * B * T, mn.z + bz * B * T,
							mn.x + std::min(N, bx * B) * T, mn.z + std::min(N, (bz + 1) * B) * T);
					}
				}
			};

			// Nord = n le plus grand = z le plus petit.
			for (int n = nw.n; n >= se.n; --n)
			{
				int runStart = 0;
				bool inRun = false;
				for (int e = nw.e; e <= se.e + 1; ++e)
				{
					const bool atEnd = e > se.e;
					const cells::CellCoord c{ n, e };
					const dsc::CellBitmap* bm = atEnd ? nullptr : disc.Find(c);
					// Cellule dessinée case par case : visitée, ou (régime fin) voisine
					// d'une visitée ; sinon voilée en entier, par séries fusionnées.
					const bool detail = !atEnd && (bm != nullptr || (fine && touchesVisited(c)));
					const bool hidden = !atEnd && !detail;
					if (hidden && !inRun) { inRun = true; runStart = e; }
					if ((!hidden || atEnd) && inRun)
					{
						const cells::CellPoint a = cells::CellMinCorner({ n, runStart });
						const cells::CellPoint b = cells::CellMinCorner({ n, e - 1 });
						rect(a.x, a.z, b.x + C, b.z + C);
						inRun = false;
					}
					if (!detail)
						continue;
					if (fine)
						drawCellSmooth(c, bm);
					else
						drawCellCoarse(c, *bm);
				}
			}
		}
	}

	void DrawWorldMapWindow(bool* open, const WorldMapHudInput& in, WorldMapViewState& view)
	{
		if (open == nullptr || !*open || in.places == nullptr || !in.places->IsLoaded())
			return;
		const engine::client::WorldPlaces& places = *in.places;

		// Fenêtre carrée centrée au premier affichage (~80 % de la hauteur).
		const float side0 = std::max(320.0f, std::min(in.viewportW, in.viewportH) * 0.8f);
		ImGui::SetNextWindowSize(ImVec2(side0, side0 + 56.0f), ImGuiCond_FirstUseEver);
		// Playtest HUD-17 (19/12/2026) : la carte s'ouvrait à droite de l'écran (position gardée
		// dans imgui.ini d'une session précédente, autre résolution) : recentrée à chaque ouverture.
		ImGui::SetNextWindowPos(ImVec2(in.viewportW * 0.5f, in.viewportH * 0.5f), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
		// Playtest MAP-06 (20/12/2026) : sur un écran très large et peu haut, la carte (taille
		// gardée dans imgui.ini ou carré de 80 % du petit côté + en-tête) dépassait sous le bas
		// de l'écran. Taille bornée à 95 % de la vue dans les deux sens.
		ImGui::SetNextWindowSizeConstraints(ImVec2(std::min(320.0f, in.viewportW * 0.95f), std::min(200.0f, in.viewportH * 0.95f)),
			ImVec2(std::max(200.0f, in.viewportW * 0.95f), std::max(200.0f, in.viewportH * 0.95f)));
		const std::string title = places.DisplayName().empty() ? std::string("Carte du monde") : places.DisplayName();
		ParchmentSkin skin;
		skin.roll = static_cast<ImTextureID>(in.rollTexture);
		skin.parchment = static_cast<ImTextureID>(in.parchmentTexture);
		skin.edge = static_cast<ImTextureID>(in.edgeTexture);
		if (in.rollTexW > 0.0f && in.rollTexH > 0.0f)
			skin.rollAspect = in.rollTexW / in.rollTexH;

		// Déroulé du parchemin (23/11/2026). Frame 0 de l'ouverture : fenêtre invisible,
		// on relève sa taille pleine (celle mémorisée par ImGui). Frames suivantes : la
		// hauteur est imposée de l'en-tête à la taille pleine (bord haut fixe, le rouleau
		// du bas descend). Ensuite la taille n'est plus imposée (redimensionnement libre).
		const ImGuiIO& io = ImGui::GetIO();
		const bool measuring = view.fullH <= 0.0f;
		const bool unrolling = !measuring && !view.unrollDone;
		if (unrolling)
		{
			view.unrollElapsedS += std::max(0.0f, io.DeltaTime);
			const float f = engine::client::WorldMapUnrollFraction(view.unrollElapsedS, engine::client::kWorldMapUnrollSeconds);
			const float minH = ImGui::GetTextLineHeightWithSpacing() + 2.0f * (RollH() * 0.75f + 6.0f) + 8.0f;
			ImGui::SetNextWindowSize(ImVec2(view.fullW, engine::client::WorldMapUnrollHeight(f, minH, view.fullH)), ImGuiCond_Always);
			// Playtest MAP-06 (25/12/2026, carte coupée en bas à la première ouverture) : la position
			// était fixée avant que la taille soit connue ; elle est posée, bord haut fixe, d'après la
			// taille pleine pendant tout le déroulé.
			ImGui::SetNextWindowPos(ImVec2(std::max(0.0f, (in.viewportW - view.fullW) * 0.5f),
				std::max(0.0f, (in.viewportH - view.fullH) * 0.5f)), ImGuiCond_Always);
			if (f >= 1.0f)
				view.unrollDone = true;
		}

		PushParchmentStyle();
		if (measuring)
			ImGui::PushStyleVar(ImGuiStyleVar_Alpha, 0.0f);
		// Pas de barre de titre ImGui : en-tête dessiné dans le corps (nom + X).
		// La fenêtre reste déplaçable (glisser l'en-tête ou le cadre) et redimensionnable.
		// Pendant le déroulé, NoSavedSettings : une hauteur intermédiaire ne doit pas
		// être enregistrée dans l'.ini (la prochaine ouverture la prendrait pour pleine).
		const ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoScrollbar
			| ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoCollapse
			| (unrolling ? ImGuiWindowFlags_NoSavedSettings : ImGuiWindowFlags_None);
		const bool visible = ImGui::Begin("###carte_du_monde", nullptr, flags);
		if (measuring)
		{
			view.fullW = ImGui::GetWindowSize().x;
			view.fullH = ImGui::GetWindowSize().y;
			ImGui::PopStyleVar();
		}
		if (!visible || measuring)
		{
			ImGui::End();
			PopParchmentStyle();
			return;
		}
		DrawParchmentBackground(skin);

		// En-tête : nom de la carte centré (encre), bouton X à droite.
		{
			const float closeW = ImGui::GetFrameHeight();
			const float titleW = ImGui::CalcTextSize(title.c_str()).x;
			const float regionW = ImGui::GetContentRegionAvail().x;
			const float startX = ImGui::GetCursorPosX();
			ImGui::SetCursorPosX(startX + std::max(0.0f, (regionW - titleW) * 0.5f));
			ImGui::TextUnformatted(title.c_str());
			ImGui::SameLine(startX + std::max(0.0f, regionW - closeW));
			if (ImGui::Button("X##carte_fermer", ImVec2(closeW, 0.0f)))
				*open = false;
			ImGui::Separator();
		}

		float pu = 0.5f, pv = 0.5f;
		const bool playerOnMap = places.WorldToMapUv(in.playerX, in.playerZ, pu, pv);
		// FIX.11 — zoom exprimé en mètres visibles : ouverture sur ≈ defaultViewM
		// autour du joueur (sinon toute la carte : un déplacement ne se voyait pas),
		// zoom maximal ≈ minViewM visibles.
		const float maxZoom = engine::client::WorldMapMaxZoom(places.SizeM(), in.minViewM);
		if (view.initPending)
		{
			view.zoom = engine::client::WorldMapZoomForView(places.SizeM(), in.defaultViewM, maxZoom);
			view.followPlayer = true;
			view.anchorValid = false;
			view.initPending = false;
		}
		view.zoom = std::clamp(view.zoom, 1.0f, maxZoom);
		// Taille des marqueurs / libellés : réglée pour z <= 8, figée au-delà.
		const float markerZoom = engine::client::WorldMapMarkerZoom(view.zoom);

		// Lot D (bug 1) — la zone de dessin suit la région de contenu de la fenêtre à
		// chaque frame (avant : carré min(largeur, hauteur), figé quand on n'élargissait
		// que dans une direction). Pas d'étirement : une seule échelle px / unité carte
		// pour les deux axes ; le zoom fixe ce que montre le PLUS PETIT côté (≈ sizeM /
		// zoom mètres, cf. « ~x km visibles »), le grand côté en montre davantage.
		ImVec2 avail = ImGui::GetContentRegionAvail();
		// Pendant le déroulé, la mise en page se fait sur la taille pleine : la carte ne
		// change pas d'échelle, elle est simplement découverte par le bas.
		if (unrolling)
			avail.y += std::max(0.0f, view.fullH - ImGui::GetWindowSize().y);
		// Playtest MAP-01 (15/12/2026) : l'aide du bas était coupée (une seule ligne, sous le
		// rouleau de bois) ; deux lignes de pied + marge pour le rouleau.
		// Playtest MAP-02 (18/12/2026) : l'aide débordait encore du cadre — la 1re ligne porte
		// des boutons (plus hauts qu'une ligne de texte) et le rouleau couvre le bas.
		const float footerH = ImGui::GetFrameHeightWithSpacing() + ImGui::GetTextLineHeightWithSpacing()
			+ RollH() * 0.75f + 6.0f;
		const float canvasW = std::max(64.0f, avail.x);
		const float canvasH = std::max(64.0f, avail.y - footerH);
		const float pxPerUv = std::min(canvasW, canvasH) * view.zoom;
		const ImVec2 p0 = ImGui::GetCursorScreenPos();
		const ImVec2 p1(p0.x + canvasW, p0.y + canvasH);
		float halfU = 0.5f * canvasW / pxPerUv;
		float halfV = 0.5f * canvasH / pxPerUv;

		// Interaction : molette = zoom, glisser = déplacer.
		ImGui::InvisibleButton("##carte_zone", ImVec2(canvasW, canvasH));
		const bool hovered = ImGui::IsItemHovered();
		// Centre borné : la vue reste sur la carte ; un axe plus grand que la carte
		// entière (fenêtre très allongée, zoom 1) reste centré sur la carte.
		auto clampCenter = [&]()
		{
			const float ref = std::min(canvasW, canvasH) * view.zoom;
			halfU = 0.5f * canvasW / ref;
			halfV = 0.5f * canvasH / ref;
			view.centerU = halfU >= 0.5f ? 0.5f : std::clamp(view.centerU, halfU, 1.0f - halfU);
			view.centerV = halfV >= 0.5f ? 0.5f : std::clamp(view.centerV, halfV, 1.0f - halfV);
		};

		// Lot D (bug 2) — suivi du joueur (comportement choisi) :
		//  - par défaut (ouverture, « Centrer ») la carte suit le joueur : recentrée à
		//    chaque frame ; la molette zoome alors AUTOUR DU JOUEUR sans couper le suivi
		//    (avant : la molette et le moindre glisser coupaient le suivi pour de bon,
		//    il fallait « Centrer » à chaque fois) ;
		//  - glisser la carte coupe le suivi (exploration libre ; la molette zoome alors
		//    autour du curseur) ;
		//  - le suivi revient seul quand, bouton relâché, le joueur s'est déplacé d'au
		//    moins kRefollowMoveM depuis la fin du glisser ET sort de la vue (marge de
		//    10 % de chaque bord) : regarder la carte à l'arrêt ne la fait pas sauter,
		//    marcher hors du cadre la ramène sur le personnage. « Vue d'ensemble »
		//    (carte entière) garde toujours le joueur en vue : pas de retour forcé.
		constexpr float kRefollowMoveM = 12.0f;
		const bool dragging = ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Left);
		if (dragging)
		{
			view.followPlayer = false;
			// Ancre = position du joueur à la fin du glisser (mise à jour tant qu'il dure).
			view.anchorX = in.playerX;
			view.anchorZ = in.playerZ;
			view.anchorValid = true;
		}
		else if (!view.followPlayer && playerOnMap)
		{
			if (!view.anchorValid)
			{
				view.anchorX = in.playerX;
				view.anchorZ = in.playerZ;
				view.anchorValid = true;
			}
			const float dx = in.playerX - view.anchorX, dz = in.playerZ - view.anchorZ;
			const bool moved = dx * dx + dz * dz >= kRefollowMoveM * kRefollowMoveM;
			const bool inView = std::fabs(pu - view.centerU) <= halfU * 0.8f && std::fabs(pv - view.centerV) <= halfV * 0.8f;
			if (moved && !inView)
				view.followPlayer = true;
		}
		if (view.followPlayer && playerOnMap) { view.centerU = pu; view.centerV = pv; }
		clampCenter();

		if (hovered && io.MouseWheel != 0.0f)
		{
			const float newZoom = std::clamp(view.zoom * (io.MouseWheel > 0.0f ? 1.25f : 0.8f), 1.0f, maxZoom);
			if (!(view.followPlayer && playerOnMap))
			{
				// Exploration libre : le point sous le curseur reste fixe à l'écran.
				const float mu = view.centerU - halfU + (io.MousePos.x - p0.x) / pxPerUv;
				const float mv = view.centerV - halfV + (io.MousePos.y - p0.y) / pxPerUv;
				const float k = view.zoom / newZoom;
				view.centerU = mu + (view.centerU - mu) * k;
				view.centerV = mv + (view.centerV - mv) * k;
			}
			view.zoom = newZoom;
			if (view.followPlayer && playerOnMap) { view.centerU = pu; view.centerV = pv; }
			clampCenter();
		}
		if (dragging)
		{
			const float ref = std::min(canvasW, canvasH) * view.zoom;
			view.centerU -= io.MouseDelta.x / ref;
			view.centerV -= io.MouseDelta.y / ref;
			clampCenter();
		}

		// Échelle et emprise finales de la frame (après zoom / glisser).
		const float scale = std::min(canvasW, canvasH) * view.zoom; // px par unité carte
		const float u0 = view.centerU - halfU, v0 = view.centerV - halfV;
		const float u1 = view.centerU + halfU, v1 = view.centerV + halfV;
		auto toScreen = [&](float u, float v) { return ImVec2(p0.x + (u - u0) * scale, p0.y + (v - v0) * scale); };

		ImDrawList* dl = ImGui::GetWindowDrawList();
		dl->PushClipRect(p0, p1, true);
		// Fond (hors carte quand la fenêtre est plus large que la carte entière).
		// Hors carte : même parchemin vierge que l'inexploré (tuiles calées sur la
		// fenêtre : le papier ne glisse pas quand on déplace la carte).
		const ImVec2 paperOrigin = ImGui::GetWindowPos();
		if (skin.parchment != 0)
			AddTiledImage(dl, skin.parchment, p0, p1, paperOrigin, ParchmentTilePx(), kFogTint);
		else
			dl->AddRectFilled(p0, p1, kFogFlat);
		if (in.mapTexture != 0)
		{
			// Image limitée à la carte [0, 1] (pas de répétition de texture au-delà).
			const float iu0 = std::max(0.0f, u0), iv0 = std::max(0.0f, v0);
			const float iu1 = std::min(1.0f, u1), iv1 = std::min(1.0f, v1);
			if (iu1 > iu0 && iv1 > iv0)
				dl->AddImage(static_cast<ImTextureID>(in.mapTexture), toScreen(iu0, iv0), toScreen(iu1, iv1), ImVec2(iu0, iv0), ImVec2(iu1, iv1));
		}
		else
		{
			dl->AddRectFilled(p0, p1, IM_COL32(40, 58, 46, 255));
			ShadowText(dl, ImVec2(p0.x + 10.0f, p0.y + 10.0f), IM_COL32(220, 220, 220, 255), "Carte indisponible (world_map.png)");
		}

		auto worldToScreen = [&](float x, float z) {
			float u = 0, v = 0;
			places.WorldToMapUv(x, z, u, v);
			return toScreen(u, v);
		};
		// FIX.12 / FIX.15 — eau, routes, rues et bâtiments (avant le voile : l'inexploré les cache).
		if (in.features != nullptr && !in.features->Empty())
		{
			float wx0 = 0, wz0 = 0, wx1 = 0, wz1 = 0;
			places.MapUvToWorld(u0, v0, wx0, wz0);
			places.MapUvToWorld(u1, v1, wx1, wz1);
			const float pxPerM = scale / std::max(1.0f, places.SizeM());
			DrawMapFeatures(dl, *in.features, wx0, wz0, wx1, wz1, pxPerM, worldToScreen);
		}

		// Carte à découvrir : voile sur ce qui n'a pas été exploré.
		if (in.discovery != nullptr)
			DrawDiscoveryFog(dl, *in.discovery, places, u0, v0, u1, v1, worldToScreen,
				skin.parchment, paperOrigin, ParchmentTilePx());
		auto discovered = [&](float x, float z) { return in.discovery == nullptr || in.discovery->IsDiscovered(x, z); };

		// Régions : nom en filigrane au centre, seulement quand le curseur est dans la
		// région (vue d'ensemble, centre découvert) — 23/11/2026, plus de nom permanent.
		const engine::client::PlaceRegion* cursorRegion = nullptr;
		if (hovered)
		{
			float mx = 0, mz = 0;
			places.MapUvToWorld(u0 + (io.MousePos.x - p0.x) / scale, v0 + (io.MousePos.y - p0.y) / scale, mx, mz);
			cursorRegion = places.RegionAt(mx, mz);
		}
		for (const engine::client::PlaceRegion& r : places.Regions())
		{
			if (!engine::client::WorldMapRegionNameVisible(view.zoom, &r == cursorRegion,
					discovered((r.xMin + r.xMax) * 0.5f, (r.zMin + r.zMax) * 0.5f)))
				continue;
			float ru = 0, rv = 0;
			places.WorldToMapUv((r.xMin + r.xMax) * 0.5f, (r.zMin + r.zMax) * 0.5f, ru, rv);
			const ImVec2 c = toScreen(ru, rv);
			const ImVec2 ts = ImGui::CalcTextSize(r.name.c_str());
			// Filigrane un peu plus marqué qu'avant (il n'apparaît plus qu'au survol).
			dl->AddText(ImVec2(c.x - ts.x * 0.5f, c.y - ts.y * 0.5f), IM_COL32(255, 255, 255, 120), r.name.c_str());
		}

		// Lieux remarquables : losanges violets.
		const engine::client::PlacePoi* hoveredPoi = nullptr;
		const engine::client::PlaceCity* hoveredCity = nullptr;
		float bestHover = 10.0f * 10.0f;
		for (const engine::client::PlacePoi& p : places.Pois())
		{
			if (!discovered(p.x, p.z))
				continue;
			float u = 0, v = 0;
			places.WorldToMapUv(p.x, p.z, u, v);
			const ImVec2 s = toScreen(u, v);
			const float r = 4.0f + markerZoom * 0.4f;
			dl->AddQuadFilled(ImVec2(s.x, s.y - r), ImVec2(s.x + r, s.y), ImVec2(s.x, s.y + r), ImVec2(s.x - r, s.y), IM_COL32(176, 120, 226, 235));
			dl->AddQuad(ImVec2(s.x, s.y - r), ImVec2(s.x + r, s.y), ImVec2(s.x, s.y + r), ImVec2(s.x - r, s.y), IM_COL32(20, 10, 30, 255));
			const float d2 = (io.MousePos.x - s.x) * (io.MousePos.x - s.x) + (io.MousePos.y - s.y) * (io.MousePos.y - s.y);
			if (hovered && d2 < bestHover) { bestHover = d2; hoveredPoi = &p; }
		}

		// Villes : disque coloré par peuple, liseré doré pour une ville de départ
		// (épais pour celle de la race du joueur), croix grise pour une ruine.
		const std::string myFaction = in.playerFaction ? in.playerFaction : "";
		for (const engine::client::PlaceCity& c : places.Cities())
		{
			const bool myStart = !myFaction.empty() && std::find(c.startFor.begin(), c.startFor.end(), myFaction) != c.startFor.end();
			// Playtest MAP-01 (15/12/2026) : un personnage neuf ne voyait aucun repère sur sa
			// carte. Sa ville de départ et les capitales (connues de tous) sont toujours
			// signalées, même sous le voile ; le reste attend d'être découvert.
			if (!discovered(c.x, c.z) && !myStart && c.kind != "capitale")
				continue;
			float u = 0, v = 0;
			places.WorldToMapUv(c.x, c.z, u, v);
			const ImVec2 s = toScreen(u, v);
			const float r = KindRadius(c.kind) * (0.8f + 0.25f * markerZoom);
			const bool ruin = c.state == "ruine";
			const bool isStart = !c.startFor.empty();
			dl->AddCircleFilled(s, r, ruin ? IM_COL32(120, 112, 104, 235) : RaceColor(c.race, 240));
			dl->AddCircle(s, r, IM_COL32(20, 16, 12, 255), 0, 1.5f);
			if (isStart) dl->AddCircle(s, r + 3.0f, IM_COL32(255, 210, 90, 255), 0, myStart ? 3.0f : 1.5f);
			if (ruin)
			{
				dl->AddLine(ImVec2(s.x - r, s.y - r), ImVec2(s.x + r, s.y + r), IM_COL32(40, 30, 30, 255), 1.5f);
				dl->AddLine(ImVec2(s.x - r, s.y + r), ImVec2(s.x + r, s.y - r), IM_COL32(40, 30, 30, 255), 1.5f);
			}
			else if (c.state == "reconstruction")
			{
				// Ville en reconstruction : un seul trait (demi-croix des ruines).
				dl->AddLine(ImVec2(s.x - r, s.y + r), ImVec2(s.x + r, s.y - r), IM_COL32(40, 30, 30, 255), 1.5f);
			}
			// Playtest MAP-02 (18/12/2026) : vue d'ensemble « sans nom de ville ni capitale ».
			// Nom sous le marqueur : capitales toujours, villes importantes et départ du joueur
			// dès que la carte est un peu zoomée, autres lieux en zoom rapproché.
			{
				const bool major = c.kind == "capitale" || myStart;
				const bool medium = c.kind == "grande_ville" || c.kind == "forteresse" || c.kind == "ville";
				if (!c.name.empty() && (major || (medium && markerZoom >= 2.5f) || markerZoom >= 5.0f))
				{
					const ImVec2 nts = ImGui::CalcTextSize(c.name.c_str());
					ShadowText(dl, ImVec2(s.x - nts.x * 0.5f, s.y + r + 4.0f),
						major ? IM_COL32(255, 236, 190, 255) : IM_COL32(236, 226, 206, 235), c.name.c_str());
				}
			}
			const float d2 = (io.MousePos.x - s.x) * (io.MousePos.x - s.x) + (io.MousePos.y - s.y) * (io.MousePos.y - s.y);
			if (hovered && d2 < std::max(bestHover, (r + 3.0f) * (r + 3.0f))) { bestHover = d2; hoveredCity = &c; hoveredPoi = nullptr; }
		}

		// Lore v1.0.114 — lieux secrets découverts par le joueur : étoile à quatre
		// branches turquoise cerclée de noir (distincte des losanges violets et des
		// disques des villes), visible même sous le voile (le joueur y est allé).
		const engine::server::DiscoveredPlaceWire* hoveredSecret = nullptr;
		if (in.secretPlaces != nullptr)
			for (const engine::server::DiscoveredPlaceWire& p : *in.secretPlaces)
			{
				if (p.map != in.currentMap)
					continue;
				float u = 0, v = 0;
				places.WorldToMapUv(p.x, p.z, u, v);
				const ImVec2 s = toScreen(u, v);
				const float r = 6.0f + markerZoom * 0.4f, k = r * 0.35f;
				const ImVec2 star[8] = { ImVec2(s.x, s.y - r), ImVec2(s.x + k, s.y - k), ImVec2(s.x + r, s.y), ImVec2(s.x + k, s.y + k),
					ImVec2(s.x, s.y + r), ImVec2(s.x - k, s.y + k), ImVec2(s.x - r, s.y), ImVec2(s.x - k, s.y - k) };
				// Étoile (concave) remplie en éventail depuis le centre.
				for (int i = 0; i < 8; ++i)
					dl->AddTriangleFilled(s, star[i], star[(i + 1) % 8], IM_COL32(64, 224, 208, 245));
				dl->AddPolyline(star, 8, IM_COL32(10, 30, 30, 255), ImDrawFlags_Closed, 1.5f);
				const float d2 = (io.MousePos.x - s.x) * (io.MousePos.x - s.x) + (io.MousePos.y - s.y) * (io.MousePos.y - s.y);
				if (hovered && d2 < std::max(bestHover, (r + 2.0f) * (r + 2.0f)))
				{
					bestHover = d2;
					hoveredSecret = &p;
					hoveredCity = nullptr;
					hoveredPoi = nullptr;
				}
			}

		// Joueur : flèche orientée selon son cap (avant = (sin yaw, cos yaw), +Z = bas).
		if (playerOnMap)
		{
			const ImVec2 s = toScreen(pu, pv);
			const float fx = std::sin(in.playerYaw), fz = std::cos(in.playerYaw);
			const float L = 11.0f, W = 6.0f;
			const ImVec2 tip(s.x + fx * L, s.y + fz * L);
			const ImVec2 left(s.x - fx * W * 0.6f + fz * W, s.y - fz * W * 0.6f - fx * W);
			const ImVec2 right(s.x - fx * W * 0.6f - fz * W, s.y - fz * W * 0.6f + fx * W);
			dl->AddTriangleFilled(tip, left, right, IM_COL32(255, 70, 50, 255));
			dl->AddTriangle(tip, left, right, IM_COL32(255, 255, 255, 255), 1.5f);
		}
		dl->PopClipRect();
		// Cadre de la carte à l'encre brune (double filet), hors découpe de la carte.
		// 25/11/2026 : épaisseurs à l'échelle de l'habillage (lisibles en grand écran).
		{
			const float k = SkinScale();
			const float g = 4.0f * k;
			dl->AddRect(ImVec2(p0.x - g, p0.y - g), ImVec2(p1.x + g, p1.y + g), IM_COL32(72, 46, 24, 150), 0.0f, 0, 1.0f * k);
			dl->AddRect(p0, p1, IM_COL32(60, 38, 20, 255), 0.0f, 0, 2.5f * k);
		}

		// Info-bulle du lieu survolé.
		if (hoveredSecret != nullptr)
		{
			// Lore v1.0.114 — lieu secret découvert : nom, genre, mention « découvert ».
			ImGui::BeginTooltip();
			ImGui::TextUnformatted(hoveredSecret->name.c_str());
			ImGui::TextDisabled("%s", engine::client::PlaceKindLabel(hoveredSecret->kind).c_str());
			ImGui::TextColored(ImVec4(0.4f, 0.95f, 0.85f, 1.0f), "Lieu secret decouvert");
			ImGui::EndTooltip();
		}
		else if (hoveredCity != nullptr)
		{
			ImGui::BeginTooltip();
			ImGui::TextUnformatted(hoveredCity->name.c_str());
			std::string line = engine::client::PlaceKindLabel(hoveredCity->kind);
			if (hoveredCity->state == "ruine") line += " (en ruine)";
			else if (hoveredCity->state == "reconstruction") line += " (en reconstruction)";
			if (!hoveredCity->race.empty()) line += " - " + hoveredCity->race;
			ImGui::TextDisabled("%s", line.c_str());
			if (!hoveredCity->startFor.empty())
			{
				std::string starts;
				for (const std::string& s : hoveredCity->startFor) starts += (starts.empty() ? "" : ", ") + s;
				ImGui::TextColored(ImVec4(1.0f, 0.82f, 0.35f, 1.0f), "Ville de depart : %s", starts.c_str());
			}
			if (const engine::client::PlaceRegion* reg = places.RegionAt(hoveredCity->x, hoveredCity->z))
				ImGui::TextDisabled("%s", reg->name.c_str());
			if (!hoveredCity->description.empty())
			{
				ImGui::PushTextWrapPos(ImGui::GetFontSize() * 22.0f);
				ImGui::TextUnformatted(hoveredCity->description.c_str());
				ImGui::PopTextWrapPos();
			}
			ImGui::EndTooltip();
		}
		else if (hoveredPoi != nullptr)
		{
			ImGui::BeginTooltip();
			ImGui::TextUnformatted(hoveredPoi->name.c_str());
			ImGui::TextDisabled("%s", engine::client::PlaceKindLabel(hoveredPoi->kind).c_str());
			if (!hoveredPoi->description.empty())
			{
				ImGui::PushTextWrapPos(ImGui::GetFontSize() * 22.0f);
				ImGui::TextUnformatted(hoveredPoi->description.c_str());
				ImGui::PopTextWrapPos();
			}
			ImGui::EndTooltip();
		}

		// Pied : lieu courant, coordonnées, aide.
		const engine::client::PlaceCity* here = places.CityAt(in.playerX, in.playerZ, 6.0f);
		const engine::client::PlaceRegion* region = places.RegionAt(in.playerX, in.playerZ);
		std::string where = here ? here->name : (region ? region->name : std::string("Terres sauvages"));
		ImGui::Text("%s  (%.0f, %.0f)", where.c_str(), in.playerX, in.playerZ);
		ImGui::SameLine();
		if (ImGui::SmallButton("Centrer")) { view.followPlayer = true; }
		ImGui::SameLine();
		if (ImGui::SmallButton("Vue d'ensemble"))
		{
			view.zoom = 1.0f;
			view.followPlayer = false;
			view.centerU = view.centerV = 0.5f;
			view.anchorX = in.playerX;
			view.anchorZ = in.playerZ;
			view.anchorValid = true;
		}
		ImGui::SameLine();
		// FIX.11 — échelle courante (côté visible).
		{
			const float visibleM = engine::client::WorldMapVisibleMeters(places.SizeM(), view.zoom);
			if (visibleM >= 1000.0f)
				ImGui::TextDisabled("~%s km visibles", engine::client::FormatDecimalFr(visibleM / 1000.0f, 1).c_str()); // TXT-06 : virgule
			else
				ImGui::TextDisabled("~%.0f m visibles", visibleM);
		}
		ImGui::TextDisabled("Molette : zoom - Glisser : d\xC3\xA9placer - M : fermer");
		DrawParchmentRolls(skin);
		ImGui::End();
		PopParchmentStyle();
	}

	void DrawPlaceBanner(ImDrawList* fg, float dw, float /*dh*/, const engine::client::PlaceBannerTracker& banner,
		engine::client::ZoneLevelTone tone)
	{
		if (fg == nullptr || !banner.Visible())
			return;
		const float a = banner.Alpha();
		const int ia = static_cast<int>(std::clamp(a, 0.0f, 1.0f) * 255.0f);
		ImFont* font = ImGui::GetFont();
		const float titleSize = ImGui::GetFontSize() * 2.0f;
		const float subSize = ImGui::GetFontSize() * 1.1f;
		const ImVec2 ts = font->CalcTextSizeA(titleSize, 4096.0f, 0.0f, banner.Title().c_str());
		const ImVec2 ss = font->CalcTextSizeA(subSize, 4096.0f, 0.0f, banner.Subtitle().c_str());
		const float y = 108.0f;
		const float x = (dw - ts.x) * 0.5f;
		// Filets décoratifs de part et d'autre du titre.
		const float lineW = std::max(ts.x, ss.x) * 0.5f + 40.0f;
		const float cx = dw * 0.5f;
		fg->AddLine(ImVec2(cx - lineW, y + ts.y + 4.0f), ImVec2(cx + lineW, y + ts.y + 4.0f), IM_COL32(214, 180, 104, ia * 3 / 4), 1.5f);
		fg->AddText(font, titleSize, ImVec2(x + 2.0f, y + 2.0f), IM_COL32(0, 0, 0, ia * 4 / 5), banner.Title().c_str());
		// v1.0.118 — couleur du nom de zone selon l'écart de niveau (gris, vert, jaune, orange, rouge).
		uint8_t tr = 246, tg = 226, tb = 172;
		engine::client::ZoneLevelToneRgb(tone, tr, tg, tb);
		fg->AddText(font, titleSize, ImVec2(x, y), IM_COL32(tr, tg, tb, ia), banner.Title().c_str());
		if (!banner.Subtitle().empty())
		{
			const ImVec2 sp((dw - ss.x) * 0.5f, y + ts.y + 10.0f);
			fg->AddText(font, subSize, ImVec2(sp.x + 1.0f, sp.y + 1.0f), IM_COL32(0, 0, 0, ia * 4 / 5), banner.Subtitle().c_str());
			fg->AddText(font, subSize, sp, IM_COL32(220, 214, 200, ia), banner.Subtitle().c_str());
		}
	}
}

#else // !_WIN32 — pas d'ImGui lié : no-op (le client jouable est Windows).

namespace engine::render
{
	void DrawWorldMapWindow(bool*, const WorldMapHudInput&, WorldMapViewState&) {}
	void DrawPlaceBanner(ImDrawList*, float, float, const engine::client::PlaceBannerTracker&, engine::client::ZoneLevelTone) {}
}

#endif
