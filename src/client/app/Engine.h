#pragma once

#include "src/client/render/ImGuiOverlay.h"
#include "src/client/gameplay/NameplateVisibility.h"
#include "src/client/gameplay/PerceptionModel.h"
#include "src/shared/core/Config.h"
#include "src/shared/core/Profiler.h"
#include "src/shared/core/Time.h"
#include "src/shared/core/memory/FrameArena.h"
#include "src/client/audio/AudioEngine.h"
#include "src/client/audio/Ambience.h"
#include "src/client/audio/CombatAudioCues.h"
#include "src/client/audio/InteractionAudio.h"
#include "src/client/audio/Footsteps.h"
#include "src/client/audio/UiAudioCues.h"
#include "src/client/auth/AuthUi.h"
#include "src/client/chat/ChatUi.h"
#include "src/client/mail/MailUi.h"
#include "src/client/quest/QuestUi.h"
#include "src/client/quest/QuestTextCatalog.h"
#include "src/client/quest/QuestGiverTable.h"
#include "src/client/quest/QuestPoiTable.h"
#include "src/client/social/IgnoreListUi.h"
#include "src/client/gmtickets/GmTicketUi.h"
#include "src/client/reputation/ReputationUi.h"
#include "src/client/exploits/ExploitsUi.h" // SP2 anniversaires (2026-07-18)
#include "src/client/render/ExploitsImGuiRenderer.h"
#include "src/client/arena/ArenaUi.h"
#include "src/client/battleground/BattleGroundUi.h"
#include "src/client/outdoorpvp/OutdoorPvpUi.h"
#include "src/client/weather/WeatherUi.h"
#include "src/client/events/GameEventUi.h"
#include "src/client/guild/GuildUi.h"
#include "src/client/auction/AuctionUi.h"
#include "src/client/loot/LootRollUi.h"
#include "src/client/lfg/LfgUi.h"
#include "src/client/cinematics/CinematicUi.h"
#include "src/client/skills/SkillBookUi.h"
#include "src/client/grimoire/GrimoireUi.h"
#include "src/client/trade/TradeWindowUi.h"
#include "src/client/economy/AuctionUi.h"
#include "src/client/net/GameplayUdpClient.h"
#include "src/client/inventory/InventoryUi.h"
#include "src/shared/items/ItemCatalog.h"
// Combat SP2 — présentateurs combat câblés (HUD cible/log + panneau avancé).
#include "src/client/combat/CombatHud.h"
#include "src/client/combat/AdvancedCombatUi.h"
// Combat SP3 — barre d'action (kits de sorts) + BuffBar (auras répliquées).
#include "src/client/combat/BuffBarPresenter.h"
#include "src/client/gameplay/SpellKitCatalog.h"
#include "src/client/gameplay/ClassSkillCatalog.h"
#include "src/client/render/SkillIconCache.h"
#include "src/client/render/WorldMapImGuiRenderer.h"
#include "src/client/world/places/WorldPlaces.h"
#include "src/shared/world/MapFeatures.h"
#include "src/client/skills/ClassSkillTreeUi.h"
// Combat SP4 — FX visuels d'auras (halo aux pieds des entités).
#include "src/client/combat/AuraFXSystem.h"
// Réticule de ciblage au sol (cercles + cône de vision 120°, decal orienté).
#include "src/client/combat/TargetReticleSystem.h"
// Groupes SP1 — cadres de groupe (M32.2 enfin câblé).
#include "src/client/social/PartyHud.h"
// Métiers SP1 — barre de récolte (M36.1) + panneau d'artisanat (M36.2).
#include "src/client/crafting/HarvestCastBar.h"
#include "src/client/crafting/CraftingUi.h"
#include "src/client/debug/ProfilerHud.h"
#include "src/client/economy/ShopUi.h"
#include "src/client/ui_common/UIModel.h"
#include "src/shared/platform/Input.h"
#include "src/shared/platform/Window.h"
#include "src/client/render/AerialFogRange.h"
#include "src/client/ui_common/WindowOpenOrder.h"
#include "src/client/render/AssetRegistry.h"
#include "src/client/render/CameraOcclusionFade.h"
#include "src/client/world/scatter/ScatterField.h"
#include "src/client/world/scatter/FarProxyRules.h"
#include "src/client/render/InteriorEyeAdaptation.h"
#include "src/client/render/DecalSystem.h"
#include "src/client/render/FrameGraph.h"
#include "src/client/render/vk/VkDeviceContext.h"
#include "src/client/render/vk/VkFrameSync.h"
#include "src/client/render/vk/VkInstance.h"
#include "src/client/render/vk/VkSwapchain.h"
#include "src/client/render/ShaderCache.h"
#include "src/client/render/ShaderCompiler.h"
#include "src/client/render/ShaderHotReload.h"
#include "src/client/render/AuthGlyphPass.h"
#include "src/client/render/AuthLogoPass.h"
#include "src/client/render/TaaJitter.h"
#include "src/client/render/Camera.h"
#include "src/client/render/CascadedShadowMaps.h"
#include "src/client/render/UnderwaterPass.h"
#include "src/client/render/WaterMeshGpu.h"
#include "src/client/render/WaterPass.h"
#include "src/client/render/TransmissivePass.h"
#include "src/client/render/VortexPass.h"
#include "src/client/render/ScreenSpaceReflectionPass.h"
#include "src/client/render/VisualMood.h"
#include "src/client/render/TonemapPass.h"
#include "src/client/render/DayNightCycle.h"
#include "src/client/render/SkyPass.h"
#include "src/client/render/gi/DdgiVolume.h"
#include "src/client/render/gi/DdgiUpdatePass.h"
#include "src/client/render/gi/DdgiQuality.h"
#include "src/client/render/InteriorProbe.h"
#include "src/client/render/ParticleSystem.h"
#include "src/client/render/SnowTracks.h"
#include "src/client/render/WeatherFxPass.h"
#include "src/client/render/WeatherShelter.h"
#include "src/client/render/WeatherSystem.h"
#include "src/client/render/DynamicLightSystem.h"
#include "src/shared/world/water/WaterSurfaces.h"
#include "src/client/world/water/SeaGrid.h"
#include "src/client/world/water/SeaSwell.h"
#include "src/shared/math/Frustum.h"
#include "src/shared/math/Math.h"
#include "src/shared/world/WorldModel.h"
#include "src/client/world/CreatureCatalog.h"
#include "src/client/world/EntityPropCatalog.h"
#include "src/client/world/ChunkBudgetStats.h"
#include "src/client/world/LodConfig.h"
#include "src/client/world/HlodRuntime.h"
#include "src/shared/world/ProbeData.h"
#include "src/client/world/StreamingScheduler.h"
#include "src/client/world/StreamCache.h"
#include "src/client/render/vk/DeferredDestroyQueue.h"
#include "src/client/render/GpuUploadQueue.h"
#include "src/client/render/vk/StagingAllocator.h"
#include "src/client/render/terrain/TerrainRenderer.h"
#include "src/client/world/terrain/HeightmapHeightField.h"
#include "src/client/world/terrain/ChunkHeightField.h"
#include "src/client/render/terrain_chunk/TerrainChunkRenderer.h"
// Sous-projet A (Task 15) : skinned humanoid avatar runtime.
#include "src/client/render/skinned/SkinnedRenderer.h"
#include "src/client/render/skinned/SkinnedMesh.h"
#include "src/client/render/skinned/ModularAvatar.h"
#include "src/client/render/skinned/SkinnedMeshLoader.h"
#include "src/client/render/skinned/AvatarMaterialRouting.h"
#include "src/client/render/skinned/NpcOutfit.h"
#include "src/client/render/skinned/AnimationSampler.h"
// Sous-projet B.1 (Task 11) : crossfade entre clips de locomotion (7 etats).
#include "src/client/render/skinned/AnimationCrossfade.h"
// Sous-projet B.1 (Task 9) : physics + collision pour l'avatar joueur.
#include "src/client/gameplay/CharacterController.h"
#include "src/client/gameplay/MoveReconciler.h"
#include "src/client/gameplay/TerrainCollider.h"
#include "src/client/gameplay/CompositeWorldCollider.h"
#include "src/client/gameplay/CellWorldCollider.h"
#include "src/client/world/cells/CellWorldFrame.h"
#include "src/client/world/cells/CellHeightFields.h"
#include "src/client/world/cells/CellAssetLoader.h"
#include "src/client/world/BuildingCollisionCatalog.h"
#if defined(_WIN32)
#include "src/client/render/terrain/TerrainEditingTools.h"
#endif
// Sous-projet C MVP (Task 12) — viewport offscreen pour l'apercu race
// dans l'ecran ImGui de creation de personnage.
#include "src/client/render/race/RacePreviewViewport.h"
// Cellule de dialogue PNJ (logique pure + journal).
#include "src/client/dialogue/DialogueTree.h"
#include "src/client/dialogue/DialoguePresenter.h"
#include "src/client/dialogue/QuestConversationJournal.h"
#include "src/shared/crafting/ProfessionCatalog.h"
#include "src/client/world/discovery/MapDiscoveryClient.h"
#include "src/client/settings/ViewDistancePreset.h"

struct GLFWwindow;

namespace engine::render
{
	class AuthImGuiRenderer;
	class ChatImGuiRenderer;
	class DialogueImGuiRenderer;
	class QuestImGuiRenderer;
	class MailImGuiRenderer;
	class GmTicketImGuiRenderer;
	class ReputationImGuiRenderer;
	class CharacterSheetImGuiRenderer;
	class LfgImGuiRenderer;
	class CinematicImGuiRenderer;
	class ProfessionsImGuiRenderer;
	class GrimoireImGuiRenderer;
	class ClassSkillTreeImGuiRenderer;
	class CharacterWindowImGuiRenderer;
	class ArenaImGuiRenderer;
	class BattleGroundImGuiRenderer;
	class OutdoorPvpImGuiRenderer;
	class WeatherImGuiRenderer;
	class GameEventImGuiRenderer;
	class GuildImGuiRenderer;
	class AuctionImGuiRenderer;
	class ShopImGuiRenderer;
	class LootRollImGuiRenderer;
	class DeferredPipeline;
}

#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace engine
{
	/// METEO.1 — pluie, neige, sable et particules de combat d'une image (WeatherFxPass).
	struct WeatherFxFrame
	{
		engine::render::WeatherFxUbo ubo{};
		engine::render::WeatherShelter shelter;
		std::vector<engine::render::ParticleInstanceGpu> particles;
		/// METEO.2 — météo au sol lue par lighting.frag : neige, flaques, ciel couvert, empreintes.
		engine::render::WeatherGroundHeader ground{};
		engine::render::SnowTracks::CellTable printCells{};
		std::vector<engine::render::SnowPrintGpu> prints;
	};

	/// Minimal render state produced by Update and consumed by Render.
	struct RenderState
	{
		engine::render::Camera camera;
		engine::math::Mat4 viewMatrix;
		engine::math::Mat4 projMatrix;
		engine::math::Mat4 viewProjMatrix;
		/// ViewProj SANS le jitter TAA (= projMatrix non-jitterée * viewMatrix).
		/// Utilisée par la passe nuages : raymarcher avec la matrice jitterée fait
		/// trembler le rayon en sous-pixel chaque frame -> scintillement des nuages
		/// (haute fréquence, non reprojetables par le TAA). Stable temporellement.
		engine::math::Mat4 viewProjMatrixUnjittered;
		/// M07.1: ViewProj from previous frame (for TAA reprojection).
		engine::math::Mat4 prevViewProjMatrix;
		/// M07.1: Current frame jitter in NDC (x, y), applied to projection.
		float jitterCurrNdc[2]{ 0.0f, 0.0f };
		engine::math::Frustum frustum;
		engine::render::CascadesUniform cascades;
		// Snapshot des point lights actives pour la passe Lighting. Rempli au
		// moment de l'assemblage du RenderState (même endroit que cascades),
		// lu dans le lambda Lighting → découple m_dynamicLights du thread de
		// rendu (anti data-race).
		std::vector<engine::render::ActivePointLight> pointLights;
		/// v1.0.118 — assombrissement des zones d'ambiance locales [0, 1] (copie de
		/// Engine::m_ambianceDarkness), appliqué au soleil et à l'ambiant de la passe Lighting.
		float ambianceDarkness = 0.0f;
		/// Playtest ORA-47 (22/12/2026) — zone d'ambiance la plus proche de la caméra, éteinte au
		/// pixel par lighting.frag : {x, z, rayon, assombrissement} (repère de rendu ; w = 0 :
		/// aucune zone, ancien réglage global) et {plancher, plafond, 0, 0}.
		float ambianceZone[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
		float ambianceZoneY[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
		/// 06/12/2026 — vortex de portail proches de la caméra (copie de Engine::m_portalVortices,
		/// repère de rendu, éclat lissé), dessinés par la passe Water (VortexPass).
		std::vector<engine::render::VortexDraw> vortices;
		/// METEO.1 — précipitations et particules, dessinées en dernier par la passe Water.
		WeatherFxFrame weatherFx;
		/// METEO.1 — lumière ambiante de la salle close la plus proche (lighting.frag).
		engine::render::InteriorProbe interiorProbe{};
		float objectModelMatrix[16] = {
			1.0f, 0.0f, 0.0f, 0.0f,
			0.0f, 1.0f, 0.0f, 0.0f,
			0.0f, 0.0f, 1.0f, 0.0f,
			0.0f, 0.0f, 0.0f, 1.0f
		};
		bool objectVisible = true;

		// Placeholder draw-list marker.
		uint32_t drawItemCount = 0;
		/// M09.5: Debug overlay HLOD state (e.g. "HLOD: 3 inst: 5 culled: 2").
		std::string hlodDebugText;
		/// M18.1: Debug overlay profiler state (CPU totals + GPU pass breakdown).
		std::string profilerDebugText;
		/// M29.1: Chat panel text (history + input) for debug overlay / future HUD renderer.
		std::string chatDebugText;
		/// M35.2: Vendor shop + inventory interaction debug HUD (requires `client.gameplay_udp.enabled`).
		std::string gameplayHudDebugText;
		/// STAB.13: Login/register panel text (until master/shard gate completes).
		std::string authHudText;
	};

	/// Engine loop: BeginFrame/Update/Render/EndFrame with double-buffered RenderState.
	class Engine final
	{
	public:
		Engine(int argc, char** argv);
		~Engine();
		Engine(const Engine&) = delete;
		Engine& operator=(const Engine&) = delete;

		/// Run the main loop until quit is requested.
		int Run();

		/// Registers a shader for hot-reload (path relative to paths.content, e.g. "shaders/foo.vert").
		void WatchShader(std::string_view relativePath, engine::render::ShaderStage stage, std::string_view defines = {});

		/// Returns the shader cache (e.g. to get SPIR-V by key).
		engine::render::ShaderCache& GetShaderCache() { return m_shaderCache; }
		const engine::render::ShaderCache& GetShaderCache() const { return m_shaderCache; }

		/// M07.2: TAA history ping-pong. next = write target this frame, prev = read (previous frame).
		engine::render::ResourceId GetTaaHistoryPrevId() const;
		engine::render::ResourceId GetTaaHistoryNextId() const;

		/// Sous-projet C MVP — Retourne le mesh skinned pour la race `raceId`,
		/// ou le mesh "humains" si la race est inconnue / pas chargee. Retourne
		/// nullptr si meme "humains" est absent (cas pathologique : boot rate).
		/// Utilise par EnterWorld pour resoudre le mesh du perso joueur, et
		/// par RacePreviewViewport pour l'apercu race dans l'ecran de
		/// creation de personnage.
		engine::render::skinned::SkinnedMesh* GetRaceMesh(const std::string& raceId);

		/// Variante genre-explicite : resout le mesh raceId pour `gender`
		/// ("male"/"female"). Cherche "raceId|gender", retombe sur le male de la
		/// race, puis sur "humains|male", puis nullptr. Utilise par l'apercu de
		/// creation (bascule de genre live) et en interne par GetRaceMesh.
		engine::render::skinned::SkinnedMesh* GetRaceMesh(const std::string& raceId,
		                                                  const std::string& gender);

		/// Change le genre actif de l'avatar ("male"/"female") : met a jour
		/// m_avatarGender (mesh + materiau de peau du genre seront pris au prochain
		/// EnterWorld et par l'apercu) et persiste le choix (fichier dedie merge au
		/// boot). Sans effet si gender invalide. Appele par le selecteur de creation.
		void SetAvatarGender(const std::string& gender);

		/// Combat SP1 fix — Y d'affichage « équivalent centre capsule » d'une
		/// entité distante. Les JOUEURS répliquent un centre capsule fiable
		/// (positionY serveur reprise telle quelle). Les MOBS, NODES de récolte
		/// et LOOT BAGS répliquent le Y brut de leur donnée de spawn (souvent
		/// 0.0) que le serveur ne colle jamais au terrain (pas de heightfield
		/// serveur) : sans correction ils se dessinent SOUS le terrain — mesh
		/// invisible (depth-testé) et plaque flottante au ras du sol (foreground
		/// sans depth test). On échantillonne donc la heightmap CLIENT et on
		/// renvoie sol + 0.9 m, cohérent avec l'offset -0.9 (centre→pieds) du
		/// rendu skinné. Affichage uniquement : le Y serveur reste l'autorité
		/// gameplay (les tests de portée serveur sont en XZ).
		/// v1.0.143 — PNJ à ALTITUDE RÉELLE (bit kEntityStateRealHeight : paliers et volées
		/// de la ville-tour) : posé sur la surface marchable (dalle, marche) trouvée sous son
		/// Y répliqué, pas sur la heightmap (qui est le rocher, des dizaines de mètres plus bas).
		/// \param isPlayer    true si l'entité est un joueur (playerClientId != 0).
		/// \param serverY     Y répliqué par le serveur (mètres monde).
		/// \param worldX,worldZ  position horizontale pour l'échantillon terrain.
		/// \param stateFlags  drapeaux répliqués de l'entité (kEntityStateRealHeight).
		float ResolveRemoteDisplayCenterY(bool isPlayer, float serverY,
		                                  float worldX, float worldZ, uint32_t stateFlags = 0u) const;

		/// Persiste et applique le genre d'un personnage donne, par NOM
		/// (fix client interim #1 : le genre n'est pas encore stocke serveur).
		/// Met a jour m_avatarGender pour la session ET ecrit
		/// `characters.<nom>.gender` dans character_appearance.json (merge au boot),
		/// pour que l'EnterWorld d'un perso existant retrouve son genre au relog.
		/// Sans effet si gender invalide ; repli sur SetAvatarGender si nom vide.
		/// Appele a la creation de personnage (nom + genre finaux).
		void SetCharacterGender(const std::string& characterName, const std::string& gender);

		/// Genre actif courant ("male"/"female").
		const std::string& GetAvatarGender() const { return m_avatarGender; }

	private:
		/// Clef de stockage d'un mesh de race dans m_raceMeshes : "raceId|gender".
		static std::string RaceMeshKey(const std::string& raceId, const std::string& gender)
		{
			return raceId + "|" + gender;
		}

		/// CMB-10 — vrai si un clic sur \p entityId frappe. Un PNJ ou un animal paisible n'est que
		/// ciblé au premier clic ; il faut cliquer de nouveau pour le frapper (pas d'agression par erreur).
		bool ClickStrikes(engine::server::EntityId entityId, const engine::client::UIModel& uiModel) const;

		void BeginFrame();
		void Update();
		// --- Sous-étapes d'Update() (découpage, aucun changement de comportement) ---
#if defined(_WIN32)
		/// World editor : traite les demandes de la session d'édition en début de frame
		/// (zone neuve : chunks plats + rebuild GPU, changement de carte : undo vidé,
		/// documents réinitialisés). No-op hors --world-editor. Main thread, appelée par Update().
		void UpdateWorldEditorSession();
#endif
#if defined(_WIN32)
		/// World editor : recrée la cible offscreen du viewport si le ScenePanel a changé
		/// de taille à la frame précédente. Effet de bord : vkDeviceWaitIdle + destruction /
		/// recréation de m_editorViewportTarget. Main thread, appelée par Update().
		void ResizeWorldEditorViewportTarget();
#endif
#if defined(_WIN32)
		/// World editor : rend la coquille de l'éditeur (panneaux ImGui) pour la frame.
		/// Doit être appelée après ImGui::NewFrame et avant ImGui::Render.
		/// \param out état de rendu de la frame en cours d'écriture. Main thread.
		void RenderWorldEditorShell(engine::RenderState& out);
#endif
		/// World editor : caméra libre de l'éditeur (rotation au clic droit, déplacement
		/// clavier) quand l'overlay de l'éditeur est prêt.
		/// \param out état de rendu de la frame (caméra écrite). \param dt pas de temps (s).
		/// \param mouseSensitivity,invertY,movementLayout réglages de contrôle. Main thread.
		void UpdateWorldEditorCamera(engine::RenderState& out, double dt, float mouseSensitivity, bool invertY, engine::render::MovementLayout movementLayout);
#if defined(_WIN32)
		/// World editor : overlay du viewport (grille, gizmos, picking, outils terrain)
		/// et entrées souris dans la vue 3D de l'éditeur.
		/// \param out état de rendu de la frame en cours d'écriture. Main thread.
		void UpdateWorldEditorViewportOverlay(engine::RenderState& out);
#endif
#if defined(_WIN32)
		/// Crée et initialise paresseusement l'overlay ImGui (contexte partagé par
		/// l'éditeur et les fenêtres de jeu : guilde, hôtel des ventes, loot…) dès que
		/// Vulkan, la swapchain et la fenêtre sont prêts. Effet de bord : alloue
		/// m_worldEditorImGui et les renderers ImGui. Main thread, appelée par Update().
		void InitImGuiOverlayIfNeeded();
#endif
#if defined(_WIN32)
		/// Écrans de connexion en ImGui (render.auth_ui.imgui.enabled) : construit la frame
		/// ImGui des écrans d'authentification et appelle ImGui::Render. Main thread, appelée
		/// par Update() après NewFrame.
		void RenderAuthImGuiFrame();
#endif
#if defined(_WIN32)
		/// Fenêtres de jeu en ImGui (après authentification, hors éditeur) : chat, HUD,
		/// inventaire, guilde, hôtel des ventes, menus Pause / Options… puis ImGui::Render.
		/// \param out état de rendu de la frame en cours d'écriture. Main thread.
		void RenderInGameImGuiFrame(engine::RenderState& out);
#if defined(_WIN32)
		// --- Sous-étapes de RenderInGameImGuiFrame() (2) (définies dans EngineUpdateUi.cpp) ---
		/// Touche Tab : cycle des mobs vivants par distance croissante au joueur (ciblage). Main thread, frame ImGui ouverte.
		void HandleTabTargetingImGui(engine::RenderState& out, const engine::client::UIModel& uiModel, const bool& keysAllowed);
		/// Cadres de groupe et ciblage allié au clic (désélection de l'allié hors groupe). Main thread, frame ImGui ouverte.
		void RenderPartyFramesImGui(ImDrawList* fg, const engine::client::UIModel& uiModel, const bool& mouseAllowed);
		/// Bourse du joueur (or / argent / bronze), coin bas-droit. Main thread, frame ImGui ouverte.
		void RenderWalletImGui(float& dw, float& dh, ImDrawList* fg, const engine::client::UIModel& uiModel);
		/// Barre de menu principale en jeu (menu Panneaux). Main thread, frame ImGui ouverte.
		void RenderMainMenuBarImGui();
		/// Fenêtre Personnage (onglets) quand elle est ouverte. Main thread, frame ImGui ouverte.
		void RenderCharacterWindowImGui(float& dw, float& dh);
		// --- fin : Sous-étapes de RenderInGameImGuiFrame() (2) (définies dans EngineUpdateUi.cpp) ---
#endif
#if defined(_WIN32)
		// --- Sous-étapes de RenderInGameImGuiFrame() (définies dans EngineUpdateUi.cpp) ---
		/// Enseignes de service (atelier décors) : nom du service, traduit dans la langue
		/// du joueur, en info-bulle au survol du panneau ; un clic l'épingle au-dessus du
		/// panneau quelques secondes. Main thread, frame ImGui ouverte.
		void RenderServiceSignTooltipImGui(engine::RenderState& out, const int& ivw, const int& ivh, ImDrawList* fg, const bool& worldOverlaysHidden);
		/// Boîte à outils (10/12/2026) — débogage : trace le contour des murs invisibles des
		/// cellules chargées, à moins de 60 m du joueur (rouge : mur haut, vérifié aussi par le
		/// shard ; jaune : garde-corps bas, client seul). Actif après la commande locale `/murs`.
		/// Effet de bord : dessine dans \p fg. Main thread, pendant la frame ImGui.
		void RenderBlockerDebugImGui(engine::RenderState& out, int ivw, int ivh, ImDrawList* fg);
		/// Marqueurs flottants des interactibles (nom, « [E] » à portée, liens PNJ), projetés sur l'écran. Main thread, frame ImGui ouverte.
		void RenderInteractableMarkersImGui(engine::RenderState& out, const int& ivw, const int& ivh, ImDrawList* fg, const bool& worldOverlaysHidden);
		/// Plaques de nom au-dessus des avatars et mobs distants (masquées sous un menu modal). Main thread, frame ImGui ouverte.
		void RenderNameplatesImGui(engine::RenderState& out, const int& ivw, const int& ivh, ImDrawList* fg, const bool& worldOverlaysHidden, const engine::client::NameplateVisibilityParams& plateParams);
		/// Cadre de la cible (PV, niveau, état) en combat. Main thread, frame ImGui ouverte.
		void RenderTargetFrameImGui(float& dw, ImDrawList* fg, const engine::client::UIModel& uiModel);
		/// Panneau combat avancé (touche J) : DPS et journal filtrable. Main thread, frame ImGui ouverte.
		void RenderAdvancedCombatPanelImGui(float& dw);
		/// Barre d'action (touches 1-0, sorts du profil, glisser-déposer) et ceinture de consommables ; envoie les sorts / objets utilisés au shard. Main thread, frame ImGui ouverte.
		void RenderActionBarAndBeltImGui(float& dw, float& dh, ImDrawList* fg, const engine::client::UIModel& uiModel, const bool& keysAllowed, const std::vector<engine::client::SpellDisplay>& effectiveKit);
		/// Barres d'auras du joueur et de la cible, cercles d'aura aux pieds des entités. Main thread, frame ImGui ouverte.
		void RenderBuffBarsImGui(engine::RenderState& out, float& dw, float& dh, const int& ivw, const int& ivh, ImDrawList* fg, const engine::client::UIModel& uiModel);
		/// Fenêtre Artisanat (recettes, fabrication). Main thread, frame ImGui ouverte.
		/// 17/12/2026 : fenêtre « Atelier » (F3 ou K) ; envoie aussi les demandes de fabrication de
		/// l'onglet Métiers de la fenêtre Personnage.
		void RenderCraftingWindowImGui(float& dw, const engine::client::UIModel& uiModel);
		/// Prépare la fenêtre Personnage à son ouverture, quel que soit le chemin (touche, menu,
		/// commande) : liste d'exploits demandée au master, avatar posé dans l'aperçu 3D.
		/// À n'appeler qu'à l'ouverture : SetMesh remet l'animation à zéro.
		void OnCharacterWindowOpened();
		/// Jauges du joueur (PV et ressource), bas-centre de l'écran. Main thread, frame ImGui ouverte.
		void RenderPlayerGaugesImGui(float& dw, float& dh, ImDrawList* fg, const engine::client::UIModel& uiModel);
		/// Boîte à outils (06/12/2026) — suivi des objectifs de la carte instanciée (quête ou
		/// raid) où se trouve le joueur : titre, une ligne « libellé  n / total » par objectif,
		/// issue. 09/12/2026 (décision du propriétaire) : plus au centre de la vue — colonne de
		/// droite, sous le suivi de quêtes (ComputeInstanceTrackerAnchor), repliable d'un clic
		/// sur son titre (m_instanceTrackerCollapsed : titre et « atteints / total » seuls).
		/// Rien n'est dessiné hors carte instanciée ou sans objectif.
		/// \param dw largeur de l'affichage (pixels).
		/// Main thread, dans une frame ImGui ouverte.
		void RenderInstanceTrackerImGui(float dw, const engine::client::UIModel& uiModel);
		/// Lot 3 bis (09/12/2026) — jauge d'alerte d'une infiltration : barre et libellé au
		/// centre bas de l'écran, au-dessus des jauges du joueur, dessinés seulement quand un
		/// garde voit le joueur (UIModel::stealthAlert, ComputeStealthGaugeView). Jaune : vu ;
		/// orange : repéré, avec le compte à rebours de l'alarme ; rouge : alarme donnée
		/// (affichée kStealthGeneralShownSec puis masquée).
		/// \param dw, dh taille de l'affichage (pixels). \param fg calque de premier plan.
		/// Main thread, dans une frame ImGui ouverte.
		void RenderStealthGaugeImGui(float dw, float dh, ImDrawList* fg, const engine::client::UIModel& uiModel);
		/// Menu pause en jeu (Échap) : Reprendre, Options, Déconnecter, Quitter. Main thread, frame ImGui ouverte.
		void RenderPauseMenuImGui(float& dw, float& dh);
		// --- fin : Sous-étapes de RenderInGameImGuiFrame() (définies dans EngineUpdateUi.cpp) ---
#endif
#endif
		/// Branche « en jeu » (écran d'authentification fermé) : entrée dans le monde
		/// (EnterWorldCommand, connexion gameplay), événements et reconnexion de la session
		/// master, sauvegarde périodique de position, texte de surimpression (bannière, chat).
		/// \param out état de rendu de la frame en cours d'écriture. Main thread.
		void UpdateInWorldSession(engine::RenderState& out);
		/// Gameplay hors éditeur (--editor inactif) : entrées joueur, déplacement du personnage
		/// (CharacterController, collisions, bateau), caméra orbitale, machine à états de
		/// locomotion et actions. \param out état de rendu (caméra, avatar) ; \param dt pas (s) ;
		/// \param mouseSensitivity,invertY,movementLayout réglages de contrôle ;
		/// \param authGateActive écran d'authentification affiché (gèle l'input). Main thread.
		void UpdateGameplay(engine::RenderState& out, double dt, float mouseSensitivity, bool invertY, engine::render::MovementLayout movementLayout, bool authGateActive);
		// --- fin des sous-étapes d'Update() ---
		// --- Rappels du FrameGraph (anciens lambdas d'InitGraphicsAndScene, définis dans EngineInit.cpp) ---
		/// Passe FrameGraph géométrie : remplit le GBuffer (terrain, décor, avatars, ciel).
		/// \param cmd tampon de commandes de la frame ; \param reg registre du FrameGraph. Appelée par le FrameGraph à chaque frame, pendant Render() (main thread).
		void RecordGeometryFramePass(VkCommandBuffer cmd, engine::render::Registry& reg);
		/// Passe FrameGraph éclairage différé (GBuffer + ombres -> SceneColor HDR).
		/// \param cmd tampon de commandes de la frame ; \param reg registre du FrameGraph. Appelée par le FrameGraph à chaque frame, pendant Render() (main thread).
		void RecordLightingFramePass(VkCommandBuffer cmd, engine::render::Registry& reg);
		/// Passe FrameGraph eau (surfaces d'eau sur SceneColor HDR).
		/// \param cmd tampon de commandes de la frame ; \param reg registre du FrameGraph. Appelée par le FrameGraph à chaque frame, pendant Render() (main thread).
		void RecordWaterFramePass(VkCommandBuffer cmd, engine::render::Registry& reg);
		/// Passe FrameGraph brouillard volumétrique.
		/// \param cmd tampon de commandes de la frame ; \param reg registre du FrameGraph. Appelée par le FrameGraph à chaque frame, pendant Render() (main thread).
		void RecordVolumetricFogFramePass(VkCommandBuffer cmd, engine::render::Registry& reg);
		/// Passe FrameGraph nuages (demi-résolution).
		/// \param cmd tampon de commandes de la frame ; \param reg registre du FrameGraph. Appelée par le FrameGraph à chaque frame, pendant Render() (main thread).
		void RecordCloudsFramePass(VkCommandBuffer cmd, engine::render::Registry& reg);
		/// Passe FrameGraph TAA : anticrénelage temporel (historique A/B, réinitialisation si invalide).
		/// \param cmd tampon de commandes de la frame ; \param reg registre du FrameGraph. Appelée par le FrameGraph à chaque frame, pendant Render() (main thread).
		void RecordTaaFramePass(VkCommandBuffer cmd, engine::render::Registry& reg);
		/// Passe FrameGraph « Present » : copie SceneColor_LDR vers le backbuffer et overlays finaux.
		/// \param cmd tampon de commandes de la frame ; \param reg registre du FrameGraph. Appelée par le FrameGraph à chaque frame, pendant Render() (main thread).
		void RecordPresentFramePass(VkCommandBuffer cmd, engine::render::Registry& reg);
		// --- Intégration éditeur ---
		// Définies dans EngineEditor.cpp, compilé UNIQUEMENT dans lcdlln_world_editor.exe
		// (avec la bibliothèque engine_editor). Le jeu (lcdlln.exe) lie à la place
		// EngineEditorStubs.cpp : versions neutres, l'éditeur n'y est pas embarqué.
		/// Lit les options de lancement de l'éditeur (--world-editor, --editor,
		/// --editor-world, editor.enabled, editor.world.enabled) et renseigne
		/// \ref m_worldEditorExe / \ref m_editorEnabled. Dans le jeu, ces options sont
		/// ignorées (avertissement dans le journal) et tout reste à false.
		/// \param worldEditorWorldFlag [out] true si la coquille WorldEditorShell doit être créée.
		/// Appelée par le constructeur, main thread, après le chargement de la config.
		void ResolveEditorLaunchFlags(int argc, char** argv, bool& worldEditorWorldFlag);
		/// World editor : crée la session d'édition (--world-editor) et branche le crochet
		/// de sauvegarde terrain (heightmap / splat / herbe). Appelée par le constructeur.
		void InitWorldEditorSession();
		/// Modes éditeur au démarrage : EditorMode (--editor) et coquille WorldEditorShell
		/// (--editor-world / --world-editor). En cas d'échec, l'éditeur est désactivé.
		/// Appelée par le constructeur.
		void InitEditorModes(int argc, char** argv, bool worldEditorWorldFlag);
		/// World editor : libère la cible offscreen du viewport (vkDeviceWaitIdle déjà fait).
		void ShutdownEditorViewportTarget();
#if defined(_WIN32)
		/// World editor : libère le cache de vignettes et persiste le layout du shell
		/// AVANT l'arrêt du contexte ImGui (cf. commentaires d'origine).
		void ShutdownEditorUiBeforeImGui();
#endif
#if defined(_WIN32)
		/// World editor : détruit les panneaux ImGui de l'éditeur (après l'arrêt de l'overlay).
		void ReleaseWorldEditorImGui();
#endif
		/// Arrêt de l'EditorMode et de la coquille WorldEditorShell (layout persisté).
		/// Appelée en fin de Run().
		void ShutdownEditorComponents();
		/// World editor : raccourcis clavier du shell (undo/redo, dupliquer, supprimer,
		/// mode du gizmo E/T/C), hors saisie de texte ImGui.
		void HandleWorldEditorShortcuts();
#if defined(_WIN32)
		/// World editor, début de frame : session, synchro terrain document → GPU,
		/// vignettes de textures importées, références de splat, cache de vignettes.
		void TickWorldEditor();
#endif
#if defined(_WIN32)
		/// World editor : redimensionne la cible du viewport si le ScenePanel existe.
		void ResizeWorldEditorViewportTargetIfNeeded();
#endif
#if defined(_WIN32)
		/// World editor : rend la coquille si elle et l'overlay ImGui sont prêts.
		void RenderWorldEditorShellIfReady(engine::RenderState& out);
#endif
		/// World editor : copie SceneColor_LDR (avant ImGui) dans la cible offscreen du
		/// viewport (blit + barrières). \param fr ressources de la frame ; \param extent taille du backbuffer.
		void CopySceneToEditorViewport(engine::render::FrameResources& fr, VkExtent2D extent);
#if defined(_WIN32)
		/// World editor : crée les panneaux ImGui de l'éditeur (branchés sur l'overlay,
		/// la session, le shell), le cache de vignettes de textures et la cible offscreen
		/// du viewport. Appelée une fois l'overlay ImGui initialisé, avec --world-editor.
		void InitWorldEditorImGuiPanels();
#endif
		/// true si l'EditorMode (--editor) est actif.
		[[nodiscard]] bool HasEditorMode() const;
		/// --editor : mise à jour de l'EditorMode (caméra éditeur). Prérequis : HasEditorMode().
		void UpdateEditorModeFrame(engine::RenderState& out, double dt);
		/// true si le panneau Editor Hub (--editor) a été créé.
		[[nodiscard]] bool HasEditorHubImGui() const;
		/// World editor : scène d'eau du document de l'éditeur. \return false (sans
		/// toucher \p scene / \p dirty) si la coquille de l'éditeur n'existe pas.
		bool TryGetEditorWaterScene(const engine::world::water::WaterScene*& scene, bool& dirty) const;
		/// World editor : marque la scène d'eau du document comme à jour.
		/// \return false si la coquille de l'éditeur n'existe pas.
		bool ClearEditorWaterDirty();
#if defined(_WIN32)
		/// World editor : thème ImGui de l'éditeur (crochet styleHook d'ImGuiOverlay::Init).
		void ApplyWorldEditorImGuiTheme();
		/// World editor : branche le cycle jour/nuit sur le panneau Atmosphère.
		void BindWorldEditorDayNight();
		/// --editor : crée le panneau Editor Hub (lié à l'EditorMode s'il existe).
		void CreateEditorHubImGui();
		/// --editor : rend le panneau Editor Hub (\p dw, \p dh : taille d'affichage en pixels).
		void RenderEditorHubImGui(float dw, float dh);
#endif
		// --- fin de l'intégration éditeur ---
		/// Envoie une ligne saisie dans le chat (canal, cible, texte) : commandes slash
		bool HandleChatSend(uint8_t channel, std::string_view targetToken, std::string_view text);
		// --- Étapes du constructeur (anciens lambdas et blocs, aucun changement de comportement) ---
		/// Démarrage graphique, appelé par le constructeur une fois glfwInit() réussi :
		/// fenêtre de surface, instance / device / swapchain Vulkan, pipeline différé,
		/// ressources de la scène (terrain, eau, avatar, ciel, nuages…) et passes du FrameGraph.
		/// Chaque échec est journalisé (LOG_WARN) et laisse le moteur sans rendu, comme avant.
		/// Effet de bord : crée l'essentiel des ressources GPU membres. Main thread.
		void InitGraphicsAndScene();
		// --- Sous-étapes d'InitGraphicsAndScene() (définies dans EngineInit.cpp) ---
		/// Démarrage : ressources de la passe d'eau (pool de commandes, WaterMeshGpu, textures) si le pipeline différé est prêt. Main thread, au boot.
		void InitWaterPassResources(const std::function<std::vector<uint32_t>(const char*)>& loadSpirv, bool& pipelineOk);
		/// Démarrage : passes de rendu de l'écran de connexion (glyphes, logo) si le rendu dynamique est disponible. Main thread, au boot.
		void InitAuthGlyphAndLogoPasses(const std::function<std::vector<uint32_t>(const char*)>& loadSpirv);
		/// Démarrage : avatar skinné (mesh, squelette, clips, pipeline) si le pipeline différé existe. Main thread, au boot.
		void InitSkinnedAvatarRenderer(const std::function<std::vector<uint32_t>(const char*)>& loadSpirv);
		/// Démarrage : position initiale du joueur posée sur le sol (échantillonnage terrain + demi-capsule). Main thread, au boot.
		void InitPlayerSpawnPlacement();
		// --- fin : Sous-étapes d'InitGraphicsAndScene() (définies dans EngineInit.cpp) ---
		/// Traite un message poussé par le master (connexion maître post-auth) : chat,
		void HandleMasterPush(uint16_t opcode, const uint8_t* payload, size_t payloadSize);
		// --- Sous-étapes de HandleMasterPush() (définies dans EngineNetwork.cpp) ---
		/// Réponse du master à une commande admin / MJ (kOpcodeAdminCommandResponse) : applique l'effet local (ex. /sky moon) ou journalise le refus. \param payload,payloadSize charge utile reçue. Main thread.
		void HandleAdminCommandResponsePush(const uint8_t* payload, size_t payloadSize);
		// --- fin : Sous-étapes de HandleMasterPush() (définies dans EngineNetwork.cpp) ---
		void Render();
		void EndFrame();

		void SwapRenderState();

		void OnResize(int w, int h);
		void OnQuit();
		/// Menu pause in-game (touche Echap post-auth) : ouvre/ferme le panneau avec
		/// les actions Quitter / Options / Deconnecter. La 1ere version (M44.x) est
		/// minimale ; pas de gating vers UI options ni reset complet du world state.
		void ToggleInGamePauseMenu();
		/// TRV-01 (playtest 13/12/2026) — Échap ne fait qu'UNE action par appui.
		/// Ferme la fenêtre de premier plan (options, dialogue, carte, fenêtre Personnage,
		/// journal de quêtes, panneau combat, jet de butin) et renvoie vrai ; renvoie
		/// faux quand rien n'est ouvert, l'appelant ouvre alors le menu pause.
		/// Le dialogue n'est pas fermé ici : il l'est par son propre Tick dans la même
		/// frame (retour de la page quête vers la conversation compris) ; on se contente
		/// de ne pas ouvrir la pause par-dessus.
		/// \return vrai si l'appui a été consommé par une fenêtre.
		bool HandleEscapeForOpenWindows();
		/// Playtest HUD-21 (25/12/2026) — relève quelles fenêtres (Personnage, Atelier, Journal, Combat
		/// avancé, partage du butin) sont ouvertes, une fois par image : Échap ferme la dernière
		/// ouverte. Effet de bord : m_windowOpenOrder.
		void TrackWindowOpenOrder();
		/// Termine la session in-game et ramene le client a l'ecran de connexion :
		/// ferme la connexion UDP gameplay, marque l'auth UI comme non complete,
		/// repositionne sur Phase::Login. Le master/shard handshake recommencera
		/// au prochain clic Se connecter.
		void RequestLogoutToLoginScreen();
		/// Optional UDP gameplay + shop/inventory HUD (M35.2); controlled by `client.gameplay_udp.enabled`.
		void InitGameplayNet();
		/// Tears down presenters, UI binding, and UDP socket created by \ref InitGameplayNet.
		void ShutdownGameplayNet();
		/// Handles shop open (V), buy clicks/digits, right-drag sell + Y/N confirm when enabled.
		void UpdateGameplayNet(float deltaSeconds);
		/// Drains non-blocking UDP packets into \ref m_uiModelBinding (Welcome excluded; client id from handshake).
		void PumpGameplayPackets();
		/// Consomme et applique les commandes de réglages (vidéo / audio / contrôles / jeu)
		/// stagées par l'écran d'options (\ref AuthUiPresenter). Idempotent : chaque
		/// `ConsumePending*Settings()` renvoie une commande vide tant qu'aucun apply n'est
		/// demandé, donc l'appel est sûr CHAQUE FRAME (auth comme in-game). C'est ce qui
		/// permet de réutiliser l'écran d'options en jeu (refactor B2).
		///
		/// \param authGateActive true tant que le flux d'auth n'est pas terminé. Garde-fou
		///        réseau : la (ré)initialisation / l'arrêt du réseau gameplay
		///        (\ref InitGameplayNet / \ref ShutdownGameplayNet) déclenchés par un
		///        changement de `client.gameplay_udp.enabled` ne sont effectués QUE pendant
		///        l'auth, pour ne pas couper intempestivement une session gameplay active
		///        si l'utilisateur applique des réglages en jeu. La persistance config et
		///        les catégories vidéo/audio/contrôles sont appliquées inconditionnellement.
		void ApplyConsumedSettingsCommands(bool authGateActive);
		/// Load optional zone probe and atmosphere assets from content-relative paths.
		void LoadZoneProbeAssets();
		/// Charge un .spv terrain (même chargeur que l’éditeur monde).
		std::vector<uint32_t> LoadTerrainSpirvWords(const char* relativeSpvPath);

		/// M100 — Task 12 : crée le descriptor set layout / pool / UBO host-visible /
		/// descriptor set utilisés comme set 0 (caméra) du `TerrainChunkPipeline`.
		/// Rempli par \ref UpdateTerrainChunkCameraUbo chaque frame avec viewProj.
		///
		/// \param outError Renseigné en cas d'échec.
		/// \return true si toutes les ressources sont créées.
		bool CreateTerrainChunkCameraResources(std::string& outError);

		/// M100 — Task 12 : libère les ressources caméra créées par
		/// \ref CreateTerrainChunkCameraResources. Idempotent.
		void DestroyTerrainChunkCameraResources();

		/// M100 — Task 12 : copie `viewProjMat4` (16 floats) dans le mapped pointer
		/// du UBO caméra. Doit être appelé avant `RenderVisibleChunks` chaque frame.
		void UpdateTerrainChunkCameraUbo(const float* viewProjMat4);
#if defined(_WIN32)
		/// World editor : (re)construit le terrain GPU (heightmap, splat, herbe) et
		/// les outils de sculpture à partir du document ouvert dans la session.
		/// No-op hors --world-editor, sans device Vulkan ou sans session, et si le
		/// document n'a pas de heightmap. Effet de bord : vkDeviceWaitIdle, puis
		/// destruction / recréation de m_terrain et m_worldEditorTerrainTools.
		/// Main thread uniquement (définie dans EngineEditor.cpp).
		void RebuildWorldEditorTerrainGpu();

		/// M100.46+ — Pont CPU TerrainDocument → GPU HeightmapData.
		/// Itère les chunks chargés du TerrainDocument du Shell, copie leurs
		/// heights float (mètres) vers la HeightmapData CPU uint16 du
		/// TerrainRenderer (conversion par `terrain.height_scale`), puis
		/// pousse au GPU via `m_worldEditorTerrainTools.FlushHeightmap`.
		///
		/// Appelée chaque frame uniquement si `m_worldEditorTerrainNeedsSync`
		/// est vrai (flag set par le callback `OnChunkChanged` du document).
		/// No-op si l'éditeur monde n'est pas actif ou si les structures
		/// ne sont pas valides.
		void SyncWorldEditorHeightmapFromDocument();

		/// Si WorldEditorSession::ConsumeSplatRefsDirty() == true, repack les
		/// 4 layers (procedural fallback + textures importees via le cache)
		/// dans m_terrain.GetSplatting() et reuploade le GPU array.
		/// A appeler chaque frame en world-editor mode, apres les autres ticks.
		/// No-op si --world-editor non actif ou cache non pret.
		void ProcessSplatRefsDirty();
#endif

		engine::core::Config m_cfg;

		engine::platform::Window m_window;
		engine::platform::Input m_input;

		engine::render::VkInstance m_vkInstance;
		engine::render::VkDeviceContext m_vkDeviceContext;
		engine::render::VkSwapchain m_vkSwapchain;
		std::array<engine::render::FrameResources, 2> m_frameResources{};
		engine::render::ShaderCache m_shaderCache;
		engine::render::ShaderHotReload m_shaderHotReload;
		uint32_t m_currentFrame = 0;
		GLFWwindow* m_glfwWindowForVk = nullptr;
		bool m_swapchainResizeRequested = false;

		engine::render::FrameGraph m_frameGraph;
		engine::render::Registry m_fgRegistry;
		engine::render::ResourceId m_fgSceneColorId      = engine::render::kInvalidResourceId;
		engine::render::ResourceId m_fgBackbufferId      = engine::render::kInvalidResourceId;
		engine::render::ResourceId m_fgGBufferAId        = engine::render::kInvalidResourceId;
		engine::render::ResourceId m_fgDecalOverlayId    = engine::render::kInvalidResourceId;
		engine::render::ResourceId m_fgGBufferBId        = engine::render::kInvalidResourceId;
		engine::render::ResourceId m_fgGBufferCId        = engine::render::kInvalidResourceId;
		/// M07.3: velocity buffer (currNDC - prevNDC), R16G16F.
		engine::render::ResourceId m_fgGBufferVelocityId = engine::render::kInvalidResourceId;
		engine::render::ResourceId m_fgDepthId           = engine::render::kInvalidResourceId;
		/// SceneColor_HDR: output of the deferred lighting pass (R16G16B16A16_SFLOAT). Added in M03.2.
		engine::render::ResourceId m_fgSceneColorHDRId   = engine::render::kInvalidResourceId;
		/// M100.14 — SceneColor_HDR_PostWater: SceneColor_HDR ping-pong target after the
		/// Water render pass writes back into the HDR scene. Bloom_Prefilter / Bloom_Combine
		/// (et toute autre passe HDR aval) lisent désormais ce resource id au lieu de
		/// m_fgSceneColorHDRId. Si WaterPass::Init échoue, un fallback Water_Passthrough
		/// (vkCmdCopyImage) garantit que cette ressource est bien renseignée chaque frame.
		engine::render::ResourceId m_fgSceneColorHDRPostWaterId = engine::render::kInvalidResourceId;
		/// M45.2 — SceneColor_HDR_Fogged: SceneColor_HDR_PostWater après application du
		/// brouillard volumique + god rays (VolumetricFog), ou copie passthrough si la
		/// passe fog est invalide. Lu en SampledRead par Bloom_Prefilter / Bloom_Combine.
		engine::render::ResourceId m_fgSceneColorFoggedId = engine::render::kInvalidResourceId;
		/// Nuages — SceneColor_HDR_Clouds : SceneColor_HDR_Fogged après composition
		/// des nuages volumétriques (CloudPass). Lu en SampledRead par Bloom
		/// (Prefilter + Combine) lorsque la passe nuages est active. Même desc que
		/// Fogged (R16G16B16A16_SFLOAT, extent swapchain).
		engine::render::ResourceId m_fgCloudsId = engine::render::kInvalidResourceId;
		/// Lot 1 (2026-07-18) — Clouds_Half : cible RÉDUITE de la marche des nuages
		/// (RGBA16F, extent swapchain >> m_cloudsExtentPower). rgb = couleur
		/// pré-multipliée, a = visibilité scène. Lue par Clouds_Composite.
		engine::render::ResourceId m_fgCloudsHalfId = engine::render::kInvalidResourceId;
		/// Puissance de réduction de la cible nuages (extentScalePower FrameGraph) :
		/// render.clouds.resolution_divider 1/2/4 → 0/1/2. Défaut 1 (demi-résolution).
		uint32_t m_cloudsExtentPower = 1;

		/// Temps réel cumulé (secondes) pour l'advection des nuages par le vent
		/// (push-constant CloudPass). Avancé chaque frame par le dt d'Update.
		float m_cloudTimeSeconds = 0.0f;
		/// M45.2 — true si VolumetricFogPass::IsValid() au boot (passe fog active) ;
		/// sinon Engine enregistre un passthrough (copie PostWater -> Fogged).
		bool m_volumetricFogReady = false;
		/// M45.3 — SceneColor_HDR_Dof : SceneColor_HDR_WithBloom après profondeur de
		/// champ / bokeh (DepthOfField), ou copie passthrough si la passe DoF est
		/// invalide. Lu en SampledRead par Tonemap (à la place de WithBloom).
		engine::render::ResourceId m_fgSceneColorDofId = engine::render::kInvalidResourceId;
		/// M45.3 — true si DepthOfFieldPass::IsValid() au boot (passe DoF active) ;
		/// sinon Engine enregistre un passthrough (copie WithBloom -> Dof).
		bool m_dofReady = false;
		/// M45.7 — GI dynamique DDGI. DÉSACTIVÉ par défaut (gi.ddgi.enabled=false) :
		/// le volume n'est PAS alloué, la passe DDGI_Update n'est PAS enregistrée et
		/// le LightingPass garde useDdgi=0 => rendu STRICTEMENT identique au chemin
		/// probes statiques. Activé seulement si la config + l'allocation réussissent.
		engine::render::gi::DdgiVolume m_ddgiVolume;
		/// M45.7 — passe compute qui met à jour l'atlas d'irradiance du volume DDGI.
		engine::render::gi::DdgiUpdatePass m_ddgiUpdatePass;
		/// M45.7 — true uniquement si la qualité DDGI est dynamique ET allocation/init réussis.
		bool m_ddgiEnabled = false;
		/// M45.8 — amortissement : 1 sonde sur N mise à jour par frame (>= 1).
		/// Dérivé du niveau de qualité (DynamicLow=8, DynamicHigh=2). Poussé au
		/// shader ddgi_update via DdgiUpdateParams::gridSpacing.w.
		uint32_t m_ddgiUpdateDivisor = 4;
		/// M45.8 — intensité du terme indirect DDGI dans le lighting. Dérivée du
		/// niveau de qualité (DynamicLow=0.5, DynamicHigh=1.0 ; 0 si statique).
		/// Poussée au LightingPass via LightParams::ddgiAtlas[3].
		float m_ddgiIntensity = 1.0f;
		/// SceneColor_LDR: output of the tonemap pass (R8G8B8A8_UNORM). Added in M03.4.
		engine::render::ResourceId m_fgSceneColorLDRId   = engine::render::kInvalidResourceId;
		/// M08.2: SceneColor_HDR + bloom (combine pass output); tonemap reads this.
		engine::render::ResourceId m_fgSceneColorHDRWithBloomId = engine::render::kInvalidResourceId;
		/// M37.3: UnderwaterHDR — output of the underwater post-effect pass (R16G16B16A16_SFLOAT).
		engine::render::ResourceId m_fgUnderwaterHDRId = engine::render::kInvalidResourceId;
		/// SSAO_Raw: output of SSAO generate pass (R16F). M06.2.
		engine::render::ResourceId m_fgSsaoRawId        = engine::render::kInvalidResourceId;
		/// SSAO_Blur_Temp: intermediate for bilateral blur H pass. M06.3.
		engine::render::ResourceId m_fgSsaoBlurTempId   = engine::render::kInvalidResourceId;
		/// SSAO_Blur: output of bilateral blur (2 passes). M06.3.
		engine::render::ResourceId m_fgSsaoBlurId       = engine::render::kInvalidResourceId;
		/// M07.2: TAA history ping-pong (format LDR = input TAA format).
		engine::render::ResourceId m_fgHistoryAId       = engine::render::kInvalidResourceId;
		engine::render::ResourceId m_fgHistoryBId        = engine::render::kInvalidResourceId;
		/// Shadow maps per cascade (depth + sampled). Added in M04.2.
		std::array<engine::render::ResourceId, engine::render::kCascadeCount> m_fgShadowMapIds{};
		/// M08.1: Bloom mip pyramid (BloomMip0 = full res, .. BloomMip5 = 1/32).
		std::array<engine::render::ResourceId, engine::render::kBloomMipCount> m_fgBloomDownMipIds{};
		std::array<engine::render::ResourceId, engine::render::kBloomMipCount> m_fgBloomUpMipIds{};

		/// All deferred passes (geometry, shadow, SSAO, lighting, bloom, tonemap, TAA). Init/Destroy in Engine.cpp.
		std::unique_ptr<engine::render::DeferredPipeline> m_pipeline;
		engine::render::AuthGlyphPass m_authGlyphPass;
		engine::render::AuthLogoPass m_authLogoPass;
		engine::render::MeshHandle m_geometryMeshHandle;
		/// Texture peau de l'avatar (1x1 sRGB violet clair, visible sur sol blanc et ciel sombre).
		engine::render::TextureHandle m_avatarSkinTextureHandle;
		/// Index materiel HABIT de l'avatar dans la MaterialDescriptorCache
		/// (0 = default fallback, non-zero = materiel dedie). Materiau par defaut
		/// applique a tous les sous-maillages sauf ceux listes comme "peau".
		uint32_t m_avatarMaterialId = 0u;
		/// Index materiel PEAU de l'avatar, un par genre (corps/mains). 0 si la
		/// texture de peau correspondante est absente -> les sous-maillages peau
		/// retombent sur l'habit. Le draw choisit l'id selon m_avatarGender.
		uint32_t m_avatarBodyMaterialIdMale = 0u;
		uint32_t m_avatarBodyMaterialIdFemale = 0u;
		/// Index materiel PEAU teinte FONCEE (skinColorIdx=1), un par genre. 0 si la
		/// texture _Dark est absente -> le draw retombe sur la teinte claire.
		uint32_t m_avatarBodyMaterialIdMaleDark = 0u;
		uint32_t m_avatarBodyMaterialIdFemaleDark = 0u;
		/// Playtest 17/12/2026 — habits des PNJ par famille de rôle (garde, marchand…),
		/// indexés par NpcOutfitKind - 1. 0 = texture absente -> habit du joueur
		/// (m_avatarMaterialId). Créés au boot avec le matériau habit.
		std::array<uint32_t, engine::render::skinned::kNpcOutfitVariantCount> m_npcOutfitMaterialIds{};
		/// Index matériau d'habit d'un PNJ d'après son nom et son rôle affichés ;
		/// m_avatarMaterialId si aucune famille ne correspond ou si la variante manque.
		uint32_t NpcOutfitMaterialFor(std::string_view name, std::string_view role) const;
		/// Genre actif de l'avatar ("male" / "female"). Pilote le mesh in-world
		/// (GetRaceMesh) ET le materiau de peau au draw. Modifie en live par le
		/// selecteur de creation (SetAvatarGender) ; defaut depuis config au boot.
		std::string m_avatarGender = "male";
		/// Teinte de peau active in-world : 0 = claire (défaut), 1 = foncée.
		/// Appliquée à EnterWorld depuis enterCmd.skinColorIdx (DB serveur,
		/// migration 0068) ; pilote le choix du matériau de peau au draw.
		int m_avatarSkinTone = 0;
		/// Genre pour lequel le diagnostic peau a deja ete logge (evite le spam
		/// par frame ; on relogue uniquement au changement de genre). Cf. le bloc
		/// [AvatarSkinDiag] dans Engine.cpp (rendu de l'avatar skinne).
		std::string m_avatarSkinDiagLoggedGender;
		/// Noms de materiaux glTF (ex. "MI_Regular_Male") dont les sous-maillages
		/// recoivent le materiau de peau du genre actif. Tout autre nom -> habit.
		/// Renseigne depuis client.character_creation.body_material_names.
		std::vector<std::string> m_avatarBodyMaterialNames;
		/// Depth bias applique aux sous-maillages PEAU (corps) au draw pour les
		/// pousser DERRIERE l'habit coplanaire et eviter le z-fighting/flicker
		/// (« parait double ») sur l'avatar modulaire (peau sous l'habit, bras).
		/// Reglable a chaud via client.character_creation.skin_depth_bias_* (pas
		/// de rebuild necessaire pour ajuster). Defauts sensibles si absent.
		float m_avatarSkinDepthBiasConstant = 4.0f;
		float m_avatarSkinDepthBiasSlope    = 4.0f;
		engine::render::DecalSystem m_decalSystem;
		std::vector<engine::render::VisibleDecal> m_visibleDecals;

		/// M37.3: underwater post-effect pass (blue tint, depth fog, blur vignette).
		engine::render::UnderwaterPass m_underwaterPass;
		/// M37.3: true when camera.y < waterLevel (underwater detection result, updated each frame).
		bool m_isUnderwater = false;

		/// M100.14 — Water rendering FG-intégré (lit la WaterScene M100.13).
		/// \note WaterPass::Init nécessite VMA + skybox cube + normal map ; sur les
		///       builds STAB.7 (VMA disabled) la passe reste invalide et le fallback
		///       Water_Passthrough (vkCmdCopyImage SceneColor_HDR → PostWater) prend
		///       le relais — le rendu reste fonctionnel, juste sans réflexion.
		engine::render::WaterPass    m_waterPass;
		/// 05/12/2026 — décors transmissifs (cristaux…) : dessinés dans la passe Water, après
		/// l'eau, à partir des lots préparés par RecordScatterGeometry (même frame).
		engine::render::TransmissivePass m_transmissivePass;
		std::unordered_set<uint32_t> m_transmissiveMaterials;            ///< indices de matériaux transmissifs
		/// Playtest ORA-01/02 (12/12/2026) — indices des matériaux d'étoffe (MI_Decor_Cloth_*) :
		/// leurs lots flottent au vent (InstanceBatch::windSway, gbuffer_geometry.vert).
		std::unordered_set<uint32_t> m_windSwayMaterials;
		/// METEO.1 — matériaux d'herbe, de culture et de feuillage (InstanceBatch::foliageSway).
		std::unordered_set<uint32_t> m_foliageSwayMaterials;
		std::vector<engine::render::InstanceBatch> m_transmissiveBatches; ///< lots de la frame en cours
		VkBuffer m_transmissiveInstBuffer = VK_NULL_HANDLE;               ///< tampon d'instances de ces lots
		/// Soleil et ambiance de la dernière passe d'éclairage (pour l'éclairage simple des
		/// décors transmissifs) : xyz = direction vers le soleil / radiance, ambiance en luminance.
		float m_transSunDir[3] = { 0.0f, 1.0f, 0.0f };
		float m_transSunColor[3] = { 1.0f, 1.0f, 1.0f };
		float m_transAmbient = 0.2f;
		/// 06/12/2026 — vortex de portail (entrées de quête et de raid, sorties) : dessinés dans
		/// la passe Water, après les décors transmissifs, depuis RenderState::vortices.
		engine::render::VortexPass m_vortexPass;
		/// METEO.1 — pluie, neige, sable, éclaboussures et particules de combat.
		engine::render::WeatherFxPass m_weatherFxPass;
		/// METEO.1 — déplacement des gouttes (rg = NDC, b = 1), lu par le TAA. Créée seulement si
		/// WeatherFxPass est prête ; kInvalidResourceId sinon (le TAA garde la vélocité du décor).
		engine::render::ResourceId m_fgFxVelocityId = engine::render::kInvalidResourceId;
		/// Buffer GPU des meshes d'eau (lakes + rivers). Reconstruit à la demande
		/// lorsque la WaterScene devient dirty (mode éditeur ou client).
		engine::render::WaterMeshGpu m_waterMeshGpu;
		/// Long-lived command pool dédié aux uploads water (RESET between Rebuilds).
		/// Évite le coût vkCreateCommandPool/vkDestroyCommandPool par frame d'édition.
		VkCommandPool m_waterTransferPool = VK_NULL_HANDLE;
		/// Textures muettes 1×1 pour WaterPass (créées au boot si VMA dispo).
		/// normalMap = (128,128,255) = normale plate vers le haut.
		/// skybox = cube 6 faces = bleu ciel (fallback réflexion).
		VkImage        m_waterNormalMapImg     = VK_NULL_HANDLE;
		VkDeviceMemory m_waterNormalMapMem     = VK_NULL_HANDLE;
		VkImageView    m_waterNormalMapView    = VK_NULL_HANDLE;
		VkSampler      m_waterNormalMapSampler = VK_NULL_HANDLE;
		VkImage        m_waterSkyboxImg        = VK_NULL_HANDLE;
		VkDeviceMemory m_waterSkyboxMem        = VK_NULL_HANDLE;
		VkImageView    m_waterSkyboxView       = VK_NULL_HANDLE;
		VkSampler      m_waterSkyboxSampler    = VK_NULL_HANDLE;
		/// Scene d'eau côté client (post-EnterWorld). Nullptr en mode --world-editor
		/// (ce mode utilise WaterDocument du WorldEditorShell). Non encore renseignée
		/// par la chaîne de chargement client M100.14 → la passe restera inactive
		/// tant que m_clientWaterScene reste vide ou non-dirty.
		std::shared_ptr<engine::world::water::WaterScene> m_clientWaterScene;
		/// Drapeau dirty côté client : mis à true à chaque réception/rechargement
		/// d'une WaterScene. Reset à false par le rebuild GPU (cf. Engine::Render).
		bool m_waterClientSceneDirty = false;

		/// EAU.6 — houle de la mer (clé `render.water.sea_swell_m`), la MÊME pour le
		/// rendu (WaterPass) et la nage (TerrainCollider) : le joueur flotte sur la
		/// vague qu'il voit.
		engine::world::water::SeaSwellParams m_seaSwell{};
		/// EAU.6 — grille de mer autour du joueur (repère de rendu), envoyée au GPU
		/// avec la scène d'eau client. Vide hors de la mer.
		engine::world::water::SeaGridCpu m_seaGrid;
		/// EAU.6 — grille à reconstruire (scène d'eau ou repère de rendu changés).
		bool m_seaGridDirty = true;
		/// EAU.6 — frames avant un nouvel essai quand le sol n'était pas chargé.
		uint32_t m_seaGridRetryFrames = 0;
		/// EAU.6 — numéro de la dernière vague arrivée au rivage (son du ressac).
		long long m_surfBreakIndex = 0;

		/// EAU.6 — horloge des vagues (s) : la même pour le rendu de l'eau, la nage
		/// et le son du ressac (frames / 60, comme l'horloge historique de l'eau).
		float WaterTimeSeconds() const { return static_cast<float>(m_currentFrame) / 60.0f; }
		/// EAU.6 — reconstruit la grille de mer autour de \p playerRenderPos si le
		/// joueur s'est déplacé d'un pas de recalage (64 m), si la scène d'eau a
		/// changé, ou pour affiner un bord échantillonné avant le chargement du sol.
		/// Marque le mesh d'eau à renvoyer au GPU. Main thread.
		void UpdateSeaGrid(const engine::math::Vec3& playerRenderPos);
		/// EAU.6 — son du ressac : une vague qui déferle à chaque arrivée au rivage,
		/// calée sur la montée de l'eau, si la côte est proche. Main thread.
		void UpdateSurfAudio();

		/// M38.1: day/night cycle (time-of-day, sun direction, sky gradient colours).
		engine::render::DayNightCycle m_dayNight;

		/// WorldClock sync (Task 6.2) — accumulateur (s) du controle de derive.
		/// Incremente chaque frame dans Update() ; quand il depasse
		/// m_worldClockDriftCheckSec on renvoie un WorldClockStateRequest (203)
		/// au master pour rafraichir l'offset d'horloge (correction sub-seconde).
		float m_worldClockResyncTimer = 0.0f;
		/// Intervalle de re-synchro horloge (s), lu depuis
		/// game.worldclock.drift_check_sec (defaut 300). <=0 desactive la re-sync.
		float m_worldClockDriftCheckSec = 300.0f;

		bool m_iblLastDaytime = true; ///< jour (vrai) ou nuit à la dernière capture IBL (RND-10, 25/12/2026).
		std::array<float, 3> m_iblLastSunDir { 0.0f, 1.0f, 0.0f }; ///< dernière dir soleil capturée pour l'IBL (suivi jour/nuit).
		float m_iblRegenTimer = 0.0f;                              ///< throttle de re-capture IBL (s).

		/// Sky pass V1 (M38.1 + Phase 5 Lunar) : pipeline ciel + disque lunaire
		/// procedural via push-constants. Consomme sky.frag et sky.vert. Le
		/// pipeline est cree au boot dans InitVulkan ; m_skyPassReady passe a
		/// true uniquement si la creation reussit (sinon fallback : le ciel
		/// reste un clearColor simple, sans rendering du disque lunaire).
		engine::render::SkyPass m_skyPass;
		bool                    m_skyPassReady = false;

		// ---- METEO.1 (EngineWeather.cpp) -----------------------------------------------
		/// Applique une météo annoncée par le shard. Effet de bord : m_weatherSystem.
		void ApplyServerWeather(const engine::server::WeatherUpdateMessage& message);
		/// Rétablit sans fondu la dernière météo annoncée (changement de carte).
		void ReapplyServerWeather();
		/// Avance météo, particules, vent et abri. Main thread, une fois par image.
		void UpdateWeather(float dt, const engine::render::Camera& camera, bool inGame);
		/// Note si le joueur est sur un biome de désert (blocs de 250 m, 2 fois par seconde) et
		/// réapplique la météo quand cela change : ni pluie ni neige sur le désert.
		void UpdateWeatherDesert(float dt);
		/// Tient à jour la carte des abris autour de \p eye (sol, toits, tentes, salles closes).
		/// METEO.2 : calcul étalé, au plus kShelterBudgetMs par image ; la carte affichée n'est
		/// remplacée qu'une fois la nouvelle complète. \param needed faux : rien à calculer.
		void UpdateWeatherShelter(float dt, const engine::math::Vec3& eye, bool needed);
		float WeatherSurfaceHeight(float x, float z);
		struct ScatterLayer;
		void AddWeatherCovers(const ScatterLayer& layer);
		/// METEO.3 — brume du matin, nappes et brume des lacs de forêt (EngineMist.cpp).
		void UpdateMist(float dt, bool inGame);
		/// Lac de forêt le plus proche, à moins de 150 m de \p player : écrit son contour
		/// (m_mistLakeCenter, m_mistLakeRadii). \return faux s'il n'y en a pas. Toutes les 4 s au plus.
		bool FindMistLake(const engine::math::Vec3& player);
		/// Couleur de la brume à cette heure (rgb linéaire).
		void MistColor(float outRgb[3]) const;
		/// METEO.4 : brume du lac et bourrasques de sable pour weather_fx.frag.
		void FillAir(engine::render::WeatherFxUbo& u, bool inGame) const;
		void FillMist(engine::render::WeatherGroundHeader& g) const;
		/// Code de biome du lore en coordonnées GLOBALES ; '\0' si la cellule n'est pas chargée.
		char BiomeCodeAtGlobal(double gx, double gz) const;
		/// Empreintes dans la neige et respiration visible des personnages proches.
		void UpdateSnowLife(float dt);
		void BreatheAndWalk(uint64_t walkerId, const engine::math::Vec3& feet, float yaw, float heightM, float mouthForwardM,
			bool walks, float strideM, float footLengthM, float dt);
		/// Remplit RenderState::weatherFx.ground et les empreintes.
		void FillWeatherGround(RenderState& out, bool inGame);
		/// Manteau de neige [0, 1] à l'altitude du joueur.
		float CurrentSnowCover() const;
		/// Couleur et part du ciel couvert (rgb linéaire, [0, 1]).
		void WeatherSky(float outRgbShare[4]) const;
		/// Part du soleil (ou de la lune) qui traverse les nuages, le brouillard ou le sable.
		float WeatherSunFactor() const;
		/// Hauteur (m) d'une entité : 1,8 m à l'échelle du modèle, ou celle de l'animal.
		float EntityHeight(const engine::client::UIRemoteEntity& re) const;
		/// Écrit dans le journal les images trop longues (saccades), une ligne par seconde au plus.
		void LogSlowFrame(float dt, bool inGame);
		/// Remplit RenderState::weatherFx et interiorProbe (après les matrices et la zone d'ambiance).
		void FillWeatherFx(RenderState& out, bool inGame);
		void FillInteriorProbe(RenderState& out);
		/// Dessine météo et particules dans la passe Water. Thread de rendu.
		void RecordWeatherFx(VkCommandBuffer cmd, engine::render::Registry& reg, const RenderState& rs, uint32_t frameIdx);
		/// Déclenche les particules d'un évènement de combat (identifiant du son, CombatFxRules.h).
		void SpawnCombatFx(std::string_view soundId, const engine::math::Vec3& position);
		/// Raccourcit la portée de vue par brouillard, sable, neige et pluie.
		engine::render::AerialFogRange ApplyWeatherToFog(engine::render::AerialFogRange range) const;
		/// Sol mouillé [0, 1] sous la limite de neige (reflets, flaques) : sèche en quelques minutes.
		float CurrentWetness() const;

		engine::render::ParticleSystem m_particles;
		engine::render::WeatherShelter m_weatherShelter;
		float m_weatherShelterX = 1.0e9f, m_weatherShelterZ = 1.0e9f; ///< centre du dernier calcul
		float m_weatherShelterAgeS = 0.0f;
		engine::render::WeatherShelter m_weatherShelterNext; ///< carte en cours de calcul
		int m_weatherShelterRow = -1;              ///< prochaine rangée (-1 : aucun calcul en cours)
		size_t m_weatherShelterLayer = 0;          ///< prochain champ de décor à parcourir
		float m_weatherShelterNextX = 0.0f, m_weatherShelterNextZ = 0.0f;
		std::unordered_map<uint64_t, float> m_weatherWaterY; ///< surface de l'eau par carré de 4 m (calcul en cours)
		float m_mistGroundY = 0.0f;                ///< altitude de référence de la brume (m, lissée)
		float m_mistDrift[2] = { 0.0f, 0.0f };     ///< dérive cumulée des nappes (m)
		float m_mistLakeCenter[2] = { 0.0f, 0.0f }; ///< lac embrumé (repère de rendu, m)
		float m_mistLakeLevelY = 0.0f;
		float m_mistLakeRadii[32] = {};            ///< distance de la rive dans 32 directions (m)
		float m_mistLakeAmount = 0.0f;             ///< brume [0, 1], monte et descend en 6 s
		bool m_mistLakeFound = false;
		float m_sandDir[2] = { 1.0f, 0.0f };       ///< sens du vent au début de la tempête de sable (unitaire)
		float m_sandTravel = 0.0f;                 ///< chemin parcouru par les bourrasques (m)
		std::vector<uint8_t> m_treeMesh;           ///< par meshId : 1 = arbre
		float m_mistLakeTimer = 0.0f;              ///< avant la prochaine recherche de lacs (s)
		engine::render::SnowTracks m_snowTracks;
		std::unordered_map<uint64_t, float> m_breathClock; ///< avant la prochaine expiration (s), par personnage
		float m_weatherUpdateMs = 0.0f;            ///< durée d'UpdateWeather à la dernière image
		float m_slowFrameMaxMs = 0.0f;             ///< image la plus longue depuis la dernière ligne
		float m_slowFrameWeatherMs = 0.0f;
		uint32_t m_slowFrameCount = 0;
		float m_slowFrameAgeS = 0.0f;
		float m_frameUsualMs = 16.7f;              ///< durée habituelle d'une image (moyenne glissante)
		float m_weatherShelteredAmount = 0.0f;     ///< joueur à l'abri [0, 1] (son étouffé)
		std::vector<uint8_t> m_weatherCoverMesh;   ///< par meshId : 1 = pièce couvrante
		float m_weatherFall[4] = { 0.0f, 0.0f, 0.0f, 0.0f }; ///< chute cumulée (m) et temps (s)
		float m_weatherWindOffset[2] = { 0.0f, 0.0f };       ///< décalage cumulé du vent (m)
		float m_weatherDt = 0.0f;                  ///< durée de la dernière image (s)
		float m_windClock = 0.0f;                  ///< horloge des étoffes et feuillages (s)
		float m_windStrength = 1.0f;               ///< force du vent (ClothWindStrengthForSpeed)
		engine::server::WeatherUpdateMessage m_serverWeather{};
		bool m_hasServerWeather = false;
		bool m_weatherInDesert = false;            ///< joueur sur un biome de désert
		bool m_weatherDesertJump = true;           ///< déplacement brusque : changer sans fondu
		float m_weatherDesertTimer = 0.0f;         ///< avant le prochain contrôle (s)
		double m_weatherDesertX = 0.0, m_weatherDesertZ = 0.0; ///< position au dernier contrôle (repère global)
		uint32_t m_weatherRevisionApplied = 0;
		engine::render::InteriorProbe m_interiorProbe{};
		bool m_interiorProbeValid = false;

		/// M38.2, METEO.1 — fondus de la météo (pluie, neige, vent, éclairs).
		engine::render::WeatherSystem m_weatherSystem;

		/// M38.3: dynamic point-light system (streetlamps, torches, window emissive).
		engine::render::DynamicLightSystem m_dynamicLights;

		engine::render::AssetRegistry m_assetRegistry;
		/// Overlay ImGui commun (contexte, polices, rendu) : fenêtres de jeu ET éditeur.
		std::unique_ptr<engine::render::ImGuiOverlay> m_imguiOverlay;
		/// Panneaux de l'éditeur monde (créé seulement avec --world-editor), dessinés via m_imguiOverlay.
		/// Overlay auth Dear ImGui (cycle de vie ImGui partagé avec \ref m_worldEditorImGui sur Windows).
		std::unique_ptr<engine::render::AuthImGuiRenderer> m_authImGui;
		/// Phase 3.11.1 — Panneau chat Dear ImGui (post-auth, partage le même contexte ImGui que m_authImGui).
		std::unique_ptr<engine::render::ChatImGuiRenderer> m_chatImGui;
		/// CMANGOS.18 (Phase 3.18 step 4) — Panneau boite mail (post-auth, ImGui).
		/// Partage le contexte ImGui avec m_authImGui / m_chatImGui. Visibilite
		/// pilotee par \c m_mailVisible (toggle via slash command /mail).
		std::unique_ptr<engine::render::MailImGuiRenderer> m_mailImGui;
		/// CMANGOS.32 (Phase 5.32 step 3+4) — Panneau "Support GM" (post-auth, ImGui).
		/// Partage le contexte ImGui avec m_authImGui / m_chatImGui / m_mailImGui.
		/// Visibilite pilotee par \c m_gmTicketsVisible (toggle via slash command /ticket).
		std::unique_ptr<engine::render::GmTicketImGuiRenderer> m_gmTicketImGui;
		/// CMANGOS.24 (Phase 3.24 step 3+4) — Panneau "Reputation" (post-auth, ImGui).
		/// Partage le contexte ImGui avec auth/chat/mail/gmtickets. Visible uniquement
		/// quand m_reputationVisible (toggle via slash command /rep ou /reputation).
		std::unique_ptr<engine::render::ReputationImGuiRenderer> m_reputationImGui;
		/// CMANGOS.33 (Phase 5.33 step 3+4) — Panneau "LFG" (post-auth, ImGui).
		/// Partage le contexte ImGui avec auth/chat/mail/gmtickets/reputation.
		/// Visible uniquement quand m_lfgVisible (toggle via slash command /lfg).
		std::unique_ptr<engine::render::LfgImGuiRenderer> m_lfgImGui;
		/// CMANGOS.30 (Phase 5.30 step 3+4) — Overlay cinematique (black bars
		/// + skip hint). Visible uniquement quand une cinematique est en cours
		/// de lecture (m_cinematicUi.GetState().isPlaying). Toggle pilote par
		/// les push 108 du master.
		std::unique_ptr<engine::render::CinematicImGuiRenderer> m_cinematicImGui;
		/// CMANGOS.39 (Phase 4.39 step 3+4) — Panneau "Skill Book" (post-auth, ImGui).
		/// Partage le contexte ImGui avec auth/chat/mail/gmtickets/reputation/lfg.
		/// Visible uniquement quand m_skillBookVisible (toggle via slash command
		/// /skills ou touche B).
		/// Métiers (17/12/2026) — onglet « Métiers » de la fenêtre Personnage et fenêtre « Atelier ».
		std::unique_ptr<engine::render::ProfessionsImGuiRenderer> m_professionsImGui;
		/// Métiers, recettes et maîtres (crafting/professions.json + recipes.json), affichage seulement.
		engine::crafting::ProfessionCatalog m_professionCatalog;
		/// Vrai si la fenêtre Personnage était ouverte à la frame précédente (détection d'ouverture).
		bool m_characterWindowWasVisible = false;
		/// Grimoire (Task 13) — Renderer ImGui du panneau Grimoire / Carnet de
		/// techniques. Partage le contexte ImGui post-auth. Visible quand
		/// m_grimoireVisible (toggle via touche V remappable ou /grimoire / /sorts).
		std::unique_ptr<engine::render::GrimoireImGuiRenderer> m_grimoireImGui;
		/// CMANGOS.21 (Phase 5.21 step 3+4) — Panneau "Arena" (post-auth, ImGui).
		/// Partage le contexte ImGui avec les autres panneaux post-auth.
		/// Visible uniquement quand m_arenaVisible (toggle via slash command
		/// /arena ou touche A).
		std::unique_ptr<engine::render::ArenaImGuiRenderer> m_arenaImGui;
		/// CMANGOS.10 (Phase 5 step 3+4) — Panneau "BattleGround" (post-auth, ImGui).
		/// Partage le contexte ImGui avec les autres panneaux post-auth.
		/// Visible uniquement quand m_battleGroundVisible (toggle via slash
		/// command /bg ou touche G) ou quand un match BG est actif (le
		/// scoreboard s'affiche tout seul, push 136).
		std::unique_ptr<engine::render::BattleGroundImGuiRenderer> m_battleGroundImGui;
		/// CMANGOS.36 (Phase 5.36 step 3+4) — Panneau "Outdoor PvP" (post-auth, ImGui).
		/// Partage le contexte ImGui avec les autres panneaux post-auth.
		/// Visible uniquement quand m_outdoorPvpVisible (toggle via slash
		/// command /pvp ou touche P).
		std::unique_ptr<engine::render::OutdoorPvpImGuiRenderer> m_outdoorPvpImGui;
		/// CMANGOS.42 (Phase 4.42 step 3+4) — Panneau "Weather" (post-auth, ImGui).
		/// Partage le contexte ImGui avec les autres panneaux post-auth.
		/// Le panel principal est visible uniquement quand m_weatherVisible
		/// (toggle via slash command /weather ou touche Y). Le HUD top-right
		/// est rendu independamment du flag des que activeZoneId est set.
		std::unique_ptr<engine::render::WeatherImGuiRenderer> m_weatherImGui;
		/// CMANGOS.31 (Phase 5.31 step 3+4) — Panneau "Game Events" (post-auth, ImGui).
		/// Partage le contexte ImGui avec les autres panneaux post-auth.
		/// Le panel principal est visible uniquement quand m_gameEventVisible
		/// (toggle via slash command /events ou touche E). Le toast 5s sur
		/// dernier StateChange reçu est rendu independamment du flag.
		std::unique_ptr<engine::render::GameEventImGuiRenderer> m_gameEventImGui;
		/// CMANGOS.21 (Phase 5.21 step 3+4 Guilds) — Panneau "Guilds" (post-auth, ImGui).
		/// Partage le contexte ImGui avec les autres panneaux post-auth.
		/// Le panel principal est visible uniquement quand m_guildVisible
		/// (toggle via slash command /guild ou touche U). Le toast 5s sur
		/// dernier MotdUpdate reçu est rendu independamment du flag.
		std::unique_ptr<engine::render::GuildImGuiRenderer> m_guildImGui;
		/// CMANGOS.09 (Phase 5.09 step 3+4 AuctionHouse) — Panneau "Auction
		/// House" (post-auth, ImGui). Partage le contexte ImGui avec les
		/// autres panneaux post-auth. Le panel principal est visible
		/// uniquement quand m_auctionHouseVisible (toggle via slash command
		/// /ah ou touche H). Les toasts 5s sur derniere bid + dernier
		/// AuctionExpired sont rendus independamment du flag.
		std::unique_ptr<engine::render::AuctionImGuiRenderer> m_auctionHouseImGui;
		/// CMANGOS.17 (Phase 3.17 step 3+4 Loot) — Panneau "Loot Roll" (post-auth, ImGui).
		/// Le panel principal est visible uniquement quand m_lootRollVisible
		/// (toggle via slash command \c /loot ou touche L). Le toast 5s sur
		/// dernier RollResult reçu est rendu independamment du flag.
		std::unique_ptr<engine::render::LootRollImGuiRenderer> m_lootRollImGui;
		/// M43.4 — Panneau "Editor Hub" overlay quand `--editor` actif.

		// --- Dialogue PNJ (cellule dédiée) ---
		engine::client::DialoguePresenter m_dialogue;                                        ///< Logique runtime du dialogue.
		std::unique_ptr<engine::render::DialogueImGuiRenderer> m_dialogueImGui;              ///< Rendu (Windows).
		std::unique_ptr<engine::render::ShopImGuiRenderer> m_shopImGui;                      ///< Playtest ECO-01 : fenêtre de boutique.
		std::unique_ptr<engine::client::QuestConversationJournal> m_dialogueJournal;         ///< Journal local (créé au login).
		bool m_dialogueActive = false;                                                       ///< Vrai pendant un dialogue (verrouille le déplacement).
		/// SP2 — id réseau (npcTargetId) du PNJ dont le dialogue est actuellement
		/// ouvert (copié depuis InteractableEntity::npcTargetId à l'ouverture via
		/// OpenDialogue). Cible réelle des QuestAccept/TurnInRequest (Task 4/4b) au
		/// lieu de UIModel.giverList.npcTargetId (périmé/vide si le dialogue est
		/// ouvert sans Talk préalable). Vidé à la fermeture du dialogue.
		std::string m_currentDialogueNpcTargetId;
		/// FIX.23 — dernier PNJ ouvert en conversation (gardé après la fermeture) : sa liste de
		/// quêtes, si elle arrive après coup, n'ouvre pas l'ancien panneau « Quêtes du PNJ ».
		std::string m_lastDialogueNpcTargetId;

		/// État propre à l'éditeur (EditorMode, panneaux ImGui de l'éditeur, Editor Hub,
		/// session, coquille WorldEditorShell, cible offscreen du viewport, cache de
		/// vignettes, état du drag de gizmo de scène). Type opaque : défini dans
		/// EngineEditor.cpp (lcdlln_world_editor.exe) ; toujours nul dans le jeu.
		/// Créé à la première utilisation (Engine::Ed()), détruit avec l'Engine.
		struct EditorState;
		/// Destructeur de \ref EditorState, défini là où le type est complet.
		struct EditorStateDeleter
		{
			void operator()(EditorState* state) const noexcept;
		};
		std::unique_ptr<EditorState, EditorStateDeleter> m_editorState;
		/// Accès à l'état éditeur, créé à la première utilisation. Défini uniquement
		/// dans EngineEditor.cpp (n'existe pas dans le jeu). Main thread.
		EditorState& Ed();

		/// Sous-projet C MVP (Task 12) — Viewport offscreen Vulkan dedie
		/// a l'apercu 3D du mesh skinned d'une race dans l'ecran ImGui
		/// AuthImGuiCharacterCreate. Init au boot apres ImGui_ImplVulkan_Init
		/// (meme bloc que m_editorViewportTarget) puis passe au
		/// AuthImGuiRenderer via SetRacePreview(). Shutdown avant le
		/// EditorViewportRenderTarget pour respecter l'ordre LIFO de
		/// liberation des descriptors ImGui (idem que m_editorViewportTarget).
		engine::render::race::RacePreviewViewport m_racePreviewViewport;

		/// Phase 2 — horodatage (EngineNowSec) du dernier Tick de l'aperçu race,
		/// pour calculer un delta-time robuste alimentant la rotation orbit +
		/// l'échantillonnage d'animation. 0 = pas encore tické.
		float m_racePreviewLastNowSec = 0.0f;

		/// Sous-projet A (Task 15) — Runtime skinned avatar humanoide (Y Bot Mixamo).
		/// Remplace le cube `avatar_placeholder.mesh` post-EnterWorld lorsque le glb
		/// est chargeable et que le pipeline Vulkan s'initialise correctement.
		/// Init lazy : tente une seule fois au boot apres la creation du materiel
		/// avatar (cf. Engine.cpp ~ligne 3736). Si Init du renderer ou du mesh
		/// echoue, m_skinnedAvatarReady reste a false et le draw retombe sur le
		/// cube placeholder (preservation du chemin de fallback existant).
		///
		/// Cycle de vie :
		///   - Init   : une fois au boot, dans le bloc de cration du DeferredPipeline.
		///   - Record : chaque frame in-game, dans la lambda FrameGraph "Geometry"
		///              via `GeometryPass::RecordTerrainChunkBatch` (passe LOAD
		///              compatible — meme formats GBuffer + depth).
		///   - Destroy: au Shutdown, juste avant `m_pipeline->Destroy` (les
		///              ressources Vulkan dependent du device, pas du pipeline).
		engine::render::skinned::SkinnedRenderer                  m_skinnedRenderer;
		/// Sous-projet C MVP — Pointeur vers le mesh skinned de la race du
		/// perso courant. Pointe par defaut vers m_raceMeshes["humains"] au
		/// boot (si le mesh humain a ete charge avec succes ; null sinon, et
		/// l'avatar fallback sur le cube placeholder via m_skinnedAvatarReady
		/// = false). Sera reassigne par EnterWorld (Task 8) depuis le race_str
		/// du payload — cf. Engine::GetRaceMesh (Task 7) qui resout race_str
		/// -> SkinnedMesh* via m_raceMeshes avec fallback humains.
		engine::render::skinned::SkinnedMesh*                     m_currentSkinnedMesh = nullptr;
		/// Chantier 2 SP1 — avatar modulaire de l'avatar local : Body = mesh courant
		/// + parties équipées (placeholder pour l'instant, cf. /modular). Le rendu
		/// dessine chaque partie active avec les mêmes matrices d'os.
		engine::render::skinned::ModularAvatar                   m_modularAvatar;
		/// Parties placeholder possédées (uploadées GPU) pour la commande /modular
		/// (Task 4). Générées depuis le squelette du corps.
		std::vector<std::unique_ptr<engine::render::skinned::SkinnedMesh>> m_placeholderParts;
		/// Sous-projet C MVP — Map race_str -> mesh skinned + clips charges
		/// au boot. Remplit a partir d'un CharacterCreationPresenter local
		/// (instancie dans le bloc skinned-pipeline d'Engine::Init, Init()
		/// parse races.json synchronement, lifetime limitee au bloc). Engine
		/// n'a pas (encore) de membre presenter permanent ; le parsing est
		/// donc fait 2x au worst-case (ici au boot + une fois plus tard via
		/// l'AuthUI quand l'utilisateur ouvre l'ecran de creation perso).
		/// Seules les races avec meshPath non vide sont chargees ; les
		/// autres sont silencieusement skip (l'utilisateur ne pourra pas
		/// creer un perso avec cette race tant que le mesh n'est pas defini).
		///
		/// Cycle de vie : peuple au boot dans le bloc skinned-pipeline, libere
		/// au Shutdown (boucle sur la map -> SkinnedMesh::Destroy avant
		/// m_skinnedRenderer.Destroy). Les SkinnedMesh sont stockes par valeur :
		/// les pointeurs `m_currentSkinnedMesh` restent stables tant que la map
		/// n'est pas modifiee apres le boot (pas de rehash apres le remplissage).
		std::unordered_map<std::string, engine::render::skinned::SkinnedMesh> m_raceMeshes;
		/// Combat SP1 — apparences d'archétypes de créatures (nom/niveau/mesh/
		/// échelle), chargées au boot depuis creatures/archetypes.json (tolérant :
		/// catalogue vide = rendu mob en fallback). Consommé par la plaque de nom
		/// et RecordRemoteAvatars pour les entités archetypeId != 0.
		engine::client::CreatureCatalog                           m_creatureCatalog;
		std::chrono::steady_clock::time_point                     m_playerAnimStartTime;
		/// True une fois SkinnedRenderer::Init OK + SkinnedMeshLoader::Load OK.
		/// Sert de gate per-frame : si false, on dessine le cube placeholder.
		bool                                                      m_skinnedAvatarReady = false;

		/// Sous-projet B.1 (Task 11) — State machine de locomotion de l'avatar.
		/// 7 etats :
		///   - Idle           : clip "Idle" looped, perso immobile au sol.
		///   - StartWalking   : clip "StartWalking" one-shot (lift-off de Idle vers
		///                      la marche pleine vitesse). Transite vers Walk ou Run
		///                      a la fin du clip.
		///   - Walk           : clip "Walk" looped, marche normale (input.run = false).
		///                      Renomme de "Walking" (A polish) -> "Walk" pour la
		///                      coherence Mixamo + brievete.
		///   - Run            : clip "Run" looped, course (input.run = true / Shift).
		///   - Jump           : clip "Jump" one-shot, phase takeoff (les premiers 40%
		///                      du clip), declenche par input.jumpPressed depuis Idle/
		///                      Walk/Run/StartWalking.
		///   - Fall           : clip "Fall" looped, en l'air apres la fin du takeoff
		///                      ou si le CC perd le contact sol sans avoir saute.
		///   - Land           : clip "Land" one-shot au touch ground depuis Fall.
		///                      Transite vers Idle/Walk/Run selon input a la fin du clip.
		///
		/// Transitions driven par `CharacterController::IsGrounded()`, `input.jumpPressed`,
		/// `input.run` et `moveDirXZ` (cf. `Engine::Update`). Crossfade entre clips
		/// par `m_avatarCrossfade.Play(...)` (kCrossfadeDuration = 0.15 s).
		///
		/// **Visibilite public** : l'enum est expose en public pour que les helpers
		/// free-function `StateToClipName` / `ClipLoops` (anonymous namespace de
		/// `Engine.cpp`) puissent y acceder depuis l'exterieur de la classe (C++
		/// access control s'applique meme depuis le meme TU). Aucun client externe
		/// d'Engine ne devrait s'en servir — c'est de l'interface interne render/anim.
	public:
		enum class AvatarLocomotionState
		{
			Idle,
			StartWalking,
			Walk,
			WalkBack,
			Run,
			Sprint,
			CrouchIdle,
			CrouchWalk,
			Roll,
			Emote,
			Attack,
			Cast,
			Interact,
			Punch,
			Jump,
			Fall,
			Land,
			SwimIdle,
			SwimForward
		};
	private:
		AvatarLocomotionState                                     m_avatarLocoState = AvatarLocomotionState::Idle;
		/// Instant (s, EngineNowSec) du dernier appui sur Ctrl — détection du
		/// double-tap pour déclencher la roulade/esquive (Roll). -10 = jamais.
		float                                                    m_lastCtrlTapSec = -10.0f;
		/// Emote en cours de demande (slash command), consommée par la state machine
		/// de locomotion : passe l'avatar en état Emote (anim en boucle, annulée au
		/// déplacement). m_currentEmoteRole = rôle d'anim actif (clip joué en Emote).
		std::string                                              m_pendingEmoteRole;
		std::string                                              m_currentEmoteRole;
		/// Combo coups de poing : role d'anim du poing en cours (Punch=Jab / PunchCross)
		/// et bascule Jab<->Cross a chaque coup. Clip dynamique (cf. point de lecture).
		std::string                                              m_currentPunchRole = "Punch";
		bool                                                     m_punchAlt = false;
		/// Interaction : rôle d'anim joué par l'état Interact (clip dynamique, même
		/// patron que m_currentPunchRole). "Interact" par défaut (geste générique sur E) ;
		/// passe à "PickUp_Table" près d'un coffre (se pencher → saisir → se redresser).
		std::string                                              m_currentInteractRole = "Interact";
		/// Verrou de déplacement : instant (s, EngineNowSec) jusqu'auquel les entrées
		/// de déplacement de l'avatar sont neutralisées (MoveInput vide) pendant un
		/// geste verrouillant (ouverture de coffre). Toujours tester via
		/// `EngineNowSec() < m_avatarMoveLockUntilSec` (jamais `!= 0`). 0 = aucun verrou.
		float                                                    m_avatarMoveLockUntilSec = 0.0f;
		/// Anti-flottement (retour de test 2026-07-20) — instant (EngineNowSec)
		/// où l'avatar a PERDU le sol ; -1 tant qu'il est au sol. La SM ne passe
		/// en Fall qu'après 150 ms sans sol (tolérance « coyote » : les micro
		/// oscillations d'IsGrounded au bord d'un obstacle ne déclenchent plus
		/// la boucle Land->Fall->Land).
		float                                                    m_avatarUngroundedSinceSec = -1.0f;
		/// Sequence de sort : phase (0=Enter,1=Shoot,2=Exit) + clip a rejouer en
		/// cours d'etat (vide=aucun ; consomme 1 fois par la SM, rejoue un one-shot
		/// sans changer d'etat). Garde-fou 3s dans le case Cast => jamais bloque.
		int                                                      m_castPhase = 0;
		std::string                                              m_avatarPendingClipRole;
		/// Interaction (touche E) v1 : entites interactibles (objets / PNJ). Cibles
		/// de TEST invisibles (pas de rendu/dialogue avance) -> a remplacer par de
		/// vraies entites. m_interactableInRange = index a portee (-1 = aucun).
		struct InteractableEntity
		{
			engine::math::Vec3 position{};
			float radius = 2.5f;
			bool isNpc = false;
			std::string label;
			std::string role; ///< Sous-titre affiché dans la cellule de dialogue (ex. "Garde du pont").
			std::string message;
			/// SP2 — id réseau du PNJ (ex. "npc:elder_marn"), cohérent avec
			/// quest_givers.json/quest_definitions.json côté shard. Chargé depuis
			/// `world.interactables.<i>.npc_target_id` (vide si non-PNJ ou non déclaré :
			/// aucun Talk n'est alors envoyé à l'ouverture du dialogue).
			std::string npcTargetId;
			/// Dialogue PNJ multi-lignes (format legacy, optionnel). Conservé comme
			/// source de repli : converti en \ref dialogueTree au chargement
			/// (\see DialogueConfigLoader). Pour les objets non-PNJ, on affiche `message`.
			std::vector<std::string> dialogue;
			/// Arbre de dialogue (format moderne). Si vide, le client le construit à partir
			/// de \ref dialogue (legacy) au chargement. \see DialogueConfigLoader.
			engine::client::DialogueTree dialogueTree;
			/// Mesh statique optionnel du prop (chantier B). Chemin relatif à
			/// paths.content (ex. "meshes/props/Chest_Wood.gltf"). Vide = pas de mesh
			/// rendu (marqueur ImGui seul, comportement historique).
			std::string meshPath;
			float meshScale = 1.0f;    ///< Échelle uniforme appliquée au mesh.
			float meshYawDeg = 0.0f;   ///< Rotation Y (degrés) du mesh.
			/// Boîte à outils (07/12/2026) — siège (`world.interactables.<i>.seat`) : la touche
			/// d'interaction assoit le joueur en \ref position, tourné vers (seatDirX, seatDirZ),
			/// à sa hauteur debout décalée de seatYOffset mètres.
			bool  isSeat = false;
			float seatDirX = 0.0f;
			float seatDirZ = 1.0f;
			float seatYOffset = 0.0f;
			/// FIX.22 (11/12/2026) — dessus de l'assise au-dessus du sol (m, zone.json `seat_height`).
			/// > 0 : le bassin de l'emote « Sit » est calé sur l'assise (\ref ComputeAvatarSitPelvis) ;
			/// 0 (rebord, souche, ancienne donnée) : placement historique, pieds au sol.
			float seatHeight = 0.0f;
			/// Playtest du 18/12/2026 — PNJ debout sur une plate-forme marchable (dais de l'Oracle) :
			/// hauteur des pieds au-dessus du relief (m, zone.json `ground_offset`) ; 0 = sur le relief.
			float groundOffset = 0.0f;
			/// Boîte à outils (10/12/2026) — couchage (zone.json `seat_pose` = "lie") : le joueur
			/// s'allonge (emote « Lie »), la tête à l'opposé de (seatDirX, seatDirZ).
			bool  seatLie = false;
			float meshRotXDeg = 0.0f;  ///< Pré-rotation X (degrés) — conversion GLTF Y-up vers monde Z-up (ex. -90 pour les races). Appliquée avant yaw.
			/// Boîte à outils (07/12/2026) — OBJET À DEUX ÉTATS (`world.interactables.<i>.mechanism`,
			/// docs/world/BOITE_A_OUTILS.md) : levier, herse, trappe, coffre. \ref meshPath est la
			/// partie fixe ; \ref mechanismMobileMesh la partie mobile, affichée dans sa pose
			/// fermée ou ouverte selon l'état tenu par le shard (MechanismState 111).
			std::string mechanismId;          ///< identifiant (mechanisms.json) ; vide = pas un mécanisme
			/// Lot 3 (08/12/2026) — OBJET DE QUÊTE (`world.interactables.<i>.quest_object`) :
			/// à la touche d'interaction, le client envoie « object:<id> » au shard (objectifs
			/// interagir / enquêter / sauver) puis affiche \ref message. Vide = pas un objet de quête.
			std::string questObjectId;
			bool  mechanismUsable = false;    ///< le joueur peut l'actionner (touche d'interaction)
			std::string mechanismMobileMesh;  ///< mesh de la partie mobile (vide = aucune)
			bool  mechanismLift = false;      ///< faux : la partie mobile pivote ; vrai : elle se lève
			float mechanismHinge[3] = { 0.0f, 0.0f, 0.0f }; ///< charnière, repère du mesh (m, échelle 1)
			int   mechanismHingeAxis = 0;     ///< axe de la charnière dans le repère du mesh : 0 = X, 2 = Z
			float mechanismTravel = 0.0f;     ///< course : degrés (pivot) ou mètres à l'échelle 1 (levée)
			bool  mechanismBaseSolid = true;  ///< la partie fixe bloque le passage (faux : trappe au sol)
			float mechanismGateHalfWidthM = 0.0f; ///< herse : demi-largeur du mur fermé (m), 0 = aucun mur
			float mechanismGateHeightM = 0.0f;    ///< herse : hauteur du mur fermé (m)
			bool  mechanismOpen = false;      ///< état affiché (suit le shard)
			int   mechanismPropClosed = -1;   ///< indice dans m_props de la partie mobile, pose fermée
			int   mechanismPropOpen = -1;     ///< indice dans m_props de la partie mobile, pose ouverte
		};
		std::vector<InteractableEntity> m_interactables;
		/// Boîte à outils (07/12/2026) — révision de UIModel::mechanismOpen déjà appliquée aux
		/// interactibles (Engine::SyncMechanismVisuals).
		uint32_t m_mechanismRevisionApplied = 0;
		/// Boîte à outils (07/12/2026) — s'asseoir sur un siège (interactible `seat`). Le
		/// personnage GLISSE vers l'assise à la vitesse de marche (un saut de position serait
		/// refusé par les règles de mouvement du shard), y est maintenu sans physique avec
		/// l'emote « Sit », puis glisse vers sa place debout quand le joueur se déplace ou saute.
		enum class SeatPhase : uint8_t { None, Approaching, Seated, Leaving };
		SeatPhase          m_seatPhase = SeatPhase::None;
		engine::math::Vec3 m_seatCenter{};    ///< assise (centre de capsule, repère de rendu)
		engine::math::Vec3 m_seatReturnPos{}; ///< place debout d'où le joueur s'est assis
		engine::math::Vec3 m_seatHeld{};      ///< dernière position imposée (détecte un téléport)
		float              m_seatYaw = 0.0f;  ///< orientation une fois assis (radians)
		bool               m_seatLie = false; ///< la place en cours est un lit (emote « Lie »)
		/// FIX.22 — position du bassin de l'avatar courant dans sa pose « Sit », dans le repère
		/// du modèle (après importTransform : pieds à l'origine, +Z = face). false si l'avatar
		/// n'a ni clip « Sit » ni bassin connu (« pelvis » UE5, « mixamorig:Hips » Mixamo).
		bool ComputeAvatarSitPelvis(engine::math::Vec3& outModelPos) const;
		int m_interactableInRange = -1;

		/// Une partie de prop = un sous-ensemble de matériau (un MeshAsset GPU + son
		/// index matériau bindless). Un prop multi-matériaux a plusieurs parties.
		struct PropPart
		{
			engine::render::MeshHandle mesh;
			uint32_t materialIndex = 0;
			/// Variante du matériau avec MaterialFlags::Highlight (teinte de surbrillance).
			/// Utilisée au draw quand le prop est l'interactible ciblé (chantier C).
			uint32_t highlightMaterialIndex = 0;
		};
		/// Prop rendu in-world : matrice modèle monde + parties (une par matériau).
		struct PropRenderable
		{
			engine::math::Mat4 modelMatrix = engine::math::Mat4::Identity();
			std::vector<PropPart> parts;
			/// Index dans m_interactables (pour comparer à m_interactableInRange et
			/// décider la surbrillance). -1 si non lié à un interactible.
			int interactableIndex = -1;
			/// Boîte à outils (07/12/2026) — prop non dessiné et jamais occulteur : pose (fermée
			/// ou ouverte) d'un objet à deux états qui n'est pas son état courant.
			bool hidden = false;
			/// Position monde (base) du prop, pour le culling de distance dans
			/// RecordPropsGeometry (sommets cuits en monde, modelMatrix=identité).
			engine::math::Vec3 worldPos{ 0.0f, 0.0f, 0.0f };
			/// Anti-occlusion caméra — centre monde de la sphère englobante (AABB des
			/// sommets cuits). Utilisé par CameraOcclusionFade pour le fondu.
			engine::math::Vec3 occluderCenter{ 0.0f, 0.0f, 0.0f };
			/// Anti-occlusion caméra — rayon monde de la sphère ; 0 = non occulteur.
			float occluderRadius = 0.0f;
		};
		/// Props statiques rendus (chantier B), construits au boot depuis les
		/// interactibles ayant un meshPath. Cf. LoadInteractableProps / RecordPropsGeometry.
		std::vector<PropRenderable> m_props;

		// ---- Monde ouvert (chantier « Royaumes ») : décor + bâtiments INSTANCIÉS ----
		/// Toutes les instances statiques du monde (scatter.bin + pièces de
		/// buildings.bin) : matrices posées au sol + grille de visibilité. Cf. EngineWorld.cpp.
		engine::world::scatter::ScatterField m_scatterField;
		/// Mesh GPU partagé par toutes les instances d'un même chemin (indexé par meshId
		/// du champ) : parties par matériau + AABB locale (pour bornes et collisions).
		struct ScatterMeshGpu
		{
			std::vector<PropPart> parts;
			/// Niveaux de détail optionnels (atelier décors) : [0] = <mesh>_LOD1.gltf,
			/// [1] = <mesh>_LOD2.gltf, [2] = <mesh>_BB.gltf (billboard). Vide = niveau
			/// absent : le rendu retombe sur le niveau plus détaillé disponible.
			std::vector<PropPart> lodParts[3];
			/// Enseigne de service (atelier décors) : identifiant du service tiré du nom
			/// du mesh (Sign_Service_<id>), vide pour tout autre décor.
			std::string serviceKey;
			engine::math::Vec3 localMin{ 0.0f, 0.0f, 0.0f };
			engine::math::Vec3 localMax{ 0.0f, 0.0f, 0.0f };
			bool attempted = false; ///< chargement déjà tenté (succès ou échec mémorisé)
			bool valid = false;
		};
		std::vector<ScatterMeshGpu> m_scatterMeshes;
		/// Enseigne de service visible à la frame précédente (atelier décors) : centre du
		/// panneau dans le repère de rendu et identifiant du service.
		struct VisibleServiceSign
		{
			engine::math::Vec3 pos{ 0.0f, 0.0f, 0.0f };
			float distM = 0.0f;
			std::string key;
		};
		/// Remplie par RecordScatterGeometry (panneaux à moins de
		/// client.service_sign.max_distance_m, 40 m), lue par RenderServiceSignTooltipImGui.
		std::vector<VisibleServiceSign> m_visibleServiceSigns;
		/// Panneau cliqué : son nom reste affiché au-dessus du panneau quelques secondes.
		std::string m_pinnedServiceSign;
		engine::math::Vec3 m_pinnedServiceSignPos{ 0.0f, 0.0f, 0.0f };
		double m_pinnedServiceSignUntil = 0.0;
		/// Seuils (m) LOD1 / LOD2 / billboard du décor instancié (world.scatter.*).
		float m_scatterLodM[3] = { 30.0f, 70.0f, 110.0f };
		/// Cache de matériaux du rendu instancié (nom de matériau glTF -> index bindless).
		std::unordered_map<std::string, uint32_t> m_scatterMatCache;
		/// Anneau de buffers d'instances (mat4) HOST_VISIBLE, un par frame en vol.
		static constexpr uint32_t kScatterFrameSlots = 3u;
		std::array<VkBuffer, kScatterFrameSlots> m_scatterInstBuf{};
		std::array<VkDeviceMemory, kScatterFrameSlots> m_scatterInstMem{};
		std::array<void*, kScatterFrameSlots> m_scatterInstMapped{};
		std::array<uint32_t, kScatterFrameSlots> m_scatterInstCapacity{}; ///< capacité (instances) par slot
		std::vector<uint32_t> m_scatterVisible;  ///< scratch : instances visibles de la frame
		/// FIX.13 — volume du décor de la dernière frame (journal [Perf]).
		struct PerfScatterStats
		{
			size_t total = 0;    ///< instances résidentes (tous champs)
			size_t visible = 0;  ///< instances retenues (distance + frustum)
			size_t parts = 0;    ///< instances × parties de mesh envoyées
			size_t batches = 0;  ///< lots instanciés (draw calls)
			uint32_t layers = 0; ///< champs de décor (zone + cellules)
		};
		PerfScatterStats m_perfScatter;
		/// FIX.13 — Journalise le dernier relevé du profileur (CPU par phase, GPU
		/// par passe) et le volume de la scène (décor, collisions, résolution).
		/// Appelée par Run toutes les debug.perf_log_interval_s secondes.
		void LogPerfSummary();
		bool m_scatterOverflowLogged = false;

		/// Aperçu éditeur — nombre de props « monde » (scenery + bâtiments posés)
		/// présents dans m_props après le boot. SyncEditorBuildingPreview ne touche
		/// QU'aux props de brouillon ajoutés au-delà de ce seuil, pour ne pas
		/// effacer le décor/les bâtiments chargés au boot.
		size_t m_editorBaselinePropCount = 0;

		/// Gizmo éditeur — position monde de la pièce de bâtiment active (cible du
		/// gizmo), calculée dans SyncEditorBuildingPreview. m_editorGizmoValid =
		/// false si aucune pièce active.
		engine::math::Vec3 m_editorGizmoPos{};
		bool m_editorGizmoValid = false;

		/// Aperçu éditeur — origine MONDE (XZ), yaw et échelle du groupe avec
		/// lesquels le brouillon de bâtiment a été rendu au dernier rebuild de
		/// SyncEditorBuildingPreview. Mémorisé pour que le picking viewport
		/// (clic = sélection de la pièce la plus proche) calcule la position
		/// monde de chaque pièce avec la MÊME transform que celle affichée.
		float m_editorPreviewOriginX = 0.0f;
		float m_editorPreviewOriginZ = 0.0f;
		float m_editorPreviewYaw     = 0.0f;
		float m_editorPreviewScale   = 1.0f;
		bool  m_editorPreviewValid   = false;

		/// fix/hiz-gate-off — flag global Hi-Z occlusion culling (lu depuis
		/// render.hiz.enabled au boot). false par défaut : la passe HiZ_Build n'est
		/// PAS enregistrée dans le frame graph (sinon HiZPyramidPass réécrit son
		/// descriptor set unique en vol => violation de validation chaque frame), et
		/// le GpuDrivenCullingPass reçoit un view Hi-Z nul => il retombe sur son
		/// fallback Hi-Z conservateur (occlusionEnabled=false). Rendu inchangé car le
		/// cull ne culait que le cube placeholder inerte. Réactivable (=true) si le
		/// GPU-cull est un jour réellement branché sur plusieurs draw-items.
		bool m_hiZEnabled = false;

		/// Élément de décor solide non interactif (arbres, props nature) chargé depuis
		/// world.scenery. Rendu comme un prop ; ne participe pas à l'interaction (touche E).
		struct SceneryInstance
		{
			std::string meshPath;
			float x = 0.0f, z = 0.0f;
			float yawDeg = 0.0f;
			float scale = 1.0f;
			float collisionRadius = 0.0f; ///< 0 = empreinte XZ auto du mesh.
			bool  solid = true;            ///< false = pas de collision (sous-bois traversable).
		};
		std::vector<SceneryInstance> m_scenery;

		/// Cache matériau par nom (Furniture/Metal/Cloth/Bark...) -> {index, index highlight},
		/// partagé entre props interactifs et décor pour dédupliquer les matériaux. Vidé au
		/// début de LoadInteractableProps.
		std::unordered_map<std::string, std::pair<uint32_t, uint32_t>> m_trimMatCache;

		/// Cache de textures 1×1 de couleur plate (clé = RGB packé 0xRRGGBB), pour
		/// colorer les pièces de bâtiment dont le glTF ne fournit aucune texture
		/// (murs/sols : matériaux MI_Plaster/MI_WoodTrim sans image → blanc sinon).
		std::unordered_map<uint32_t, engine::render::TextureHandle> m_solidColorTextures;
		/// Retourne (en la créant/mettant en cache) une texture 1×1 sRGB de la
		/// couleur donnée, à utiliser comme baseColor d'un matériau plat.
		engine::render::TextureHandle SolidColorTexture(uint8_t r, uint8_t g, uint8_t b);

		/// Collisionneur composite (terrain + cylindres des props/décor/PNJ). Construit au
		/// boot par LoadInteractableProps + LoadScenery, consommé par CharacterController.
		engine::gameplay::CompositeWorldCollider m_worldCollider;

		/// Catalogue de collision des pièces de bâtiment (boîtes fines orientées +
		/// portes franchissables), chargé au boot dans LoadBuildings depuis
		/// <content>/collision/building_pieces.json. Consulté par
		/// BuildPropFromMeshMatrix ; un mesh absent retombe sur le cylindre par défaut.
		engine::world::BuildingCollisionCatalog m_buildingCollisionCatalog;

		/// Charge les meshes glTF statiques des interactibles (groupés par matériau,
		/// matériaux trim chargés dans le cache bindless) et peuple m_props. (Re)construit
		/// aussi m_worldCollider (terrain + cylindres). À appeler au boot, après l'init du
		/// pipeline (cache matériaux valide) et le parse des interactibles. Main thread.
		void LoadInteractableProps();

		/// Charge le décor solide depuis world.scenery (arbres, props nature) : mesh baké
		/// comme un prop + cylindre de collision enregistré dans m_worldCollider. À appeler
		/// au boot juste après LoadInteractableProps (qui réinitialise le collisionneur).
		void LoadScenery();

		/// Auberge éditable — Charge les bâtiments de la zone active. La carte ne
		/// stocke que des RÉFÉRENCES (`instances/zone_<id>/buildings.bin`,
		/// BuildingPlacement : type + variante + transform) ; on résout chaque
		/// référence contre la bibliothèque `buildings/templates/<type>.json`
		/// (BuildingTemplateLibrary) pour obtenir les pièces. Pour chaque pièce,
		/// compose la matrice monde `T(origine) · Ry(yaw) · S(scale) · T(local)
		/// · R(euler local) · S(scale local)` et la rend via
		/// `BuildPropFromMeshMatrix` (bake SANS ground-snap par pièce : l'origine
		/// du bâtiment est snappée une seule fois, les pièces gardent leur Y
		/// local pour empiler toit / étage). À appeler après LoadScenery.
		void LoadBuildings();

		/// Aperçu 3D live des bâtiments dans la vue de l'ÉDITEUR. Reconstruit
		/// `m_props` (que l'éditeur n'utilise que pour cet aperçu) à partir des
		/// placements du `BuildingDocument` (résolus via la bibliothèque) + du
		/// brouillon en cours du `BuildingEditorPanel` (rendu à la position de
		/// pose courante), via `BuildPropFromMeshMatrix`. No-op hors mode éditeur
		/// ou si l'aperçu n'est pas marqué « sale » (edge-triggered : on ne
		/// reconstruit qu'après un changement, pour éviter la création de
		/// ressources GPU à chaque frame). À appeler dans la boucle éditeur,
		/// avant le rendu des props.
		void SyncEditorBuildingPreview();

		/// Dessine le gizmo de la pièce de bâtiment active en overlay ImGui :
		/// axes de translation + anneaux de rotation, X=rouge / Y=vert / Z=bleu,
		/// projetés monde→écran via la viewProj courante. No-op hors éditeur ou si
		/// aucune pièce active. À appeler pendant la frame ImGui de l'éditeur.
		void DrawEditorBuildingGizmo();

		/// Gère le cliquer-glisser sur le gizmo (étape 3.2) : saisit un axe de
		/// translation (ligne) ou un anneau de rotation au clic, puis applique le
		/// déplacement/rotation à la pièce SÉLECTIONNÉE du brouillon pendant le
		/// drag. Conversion écran→monde→local cohérente avec la transform du
		/// groupe mémorisée (m_editorPreview*). \param mouseX,mouseY position
		/// souris (pixels fenêtre). \return true si un handle du gizmo capture la
		/// souris cette frame (le clic ne doit alors PAS sélectionner une pièce).
		/// No-op (false) hors mode édition bâtiment, sans pièce sélectionnée, ou
		/// si le gizmo n'est pas valide. À appeler dans l'input viewport éditeur.
		bool UpdateEditorBuildingGizmoDrag(int mouseX, int mouseY);

		/// Taille MONDE des handles du gizmo (longueur d'axe + rayon d'anneau),
		/// proportionnelle à la distance caméra→gizmo pour une taille ~CONSTANTE à
		/// l'écran (sinon minuscule de loin / énorme de près). Doit être identique
		/// dans le dessin et le picking, d'où ce helper partagé. \param axisLen,ringR out.
		void GizmoHandleSizes(float& axisLen, float& ringR) const;

		// Gizmo drag — état du glissement en cours (axe saisi, mode, suivi souris).
		int   m_gizmoDragAxis = -1;       ///< axe saisi 0=X/1=Y/2=Z ; -1 = aucun
		int   m_gizmoDragMode = 0;        ///< 0 = translation, 1 = rotation
		float m_gizmoDragLastX = 0.0f;    ///< dernière position souris X (pixels)
		float m_gizmoDragLastY = 0.0f;    ///< dernière position souris Y (pixels)
		float m_gizmoDragLastAngle = 0.0f;///< dernier angle souris/centre (rad, mode rotation)
		float m_gizmoDragAxisSx = 0.0f;   ///< direction écran de l'axe (unité) X
		float m_gizmoDragAxisSy = 0.0f;   ///< direction écran de l'axe (unité) Y
		float m_gizmoDragWorldPerPix = 0.0f; ///< mètres monde par pixel le long de l'axe (translation)
		int   m_gizmoDragRefreshTick = 0;    ///< compteur de frames pour rafraîchir le mesh pendant le drag (throttle)

		/// Roadmap-6 (2026-07-19) — Dessine le gizmo de transformation des
		/// ENTITÉS DE SCÈNE sélectionnées (EditorSelection du shell) en overlay
		/// ImGui : selon le mode du shell (E/T/C), axes de translation X/Y/Z,
		/// anneau de rotation yaw, ou poignée d'échelle uniforme — sur l'entité
		/// PRIMAIRE, plus un marqueur sur chaque entité de la multi-sélection.
		/// No-op hors éditeur, sans sélection à transform, ou en mode édition
		/// bâtiment (le gizmo bâtiment garde la main). Main thread, frame ImGui.
		void DrawEditorSceneGizmo();

		/// Roadmap-6 — Gère le cliquer-glisser du gizmo de scène : saisit un
		/// handle au clic (axe / anneau yaw / poignée d'échelle selon le mode),
		/// applique la transformation à TOUTES les entités éditables de la
		/// sélection pendant le drag (écriture directe via TransformWriter),
		/// puis pousse au relâchement UNE étape d'annulation
		/// (SetEntityTransformCommand par entité, CompositeCommand si
		/// plusieurs). \param mouseX,mouseY position souris (pixels fenêtre).
		/// \return true si le gizmo capture la souris cette frame (le clic ne
		/// doit alors PAS être interprété par le picking/outils terrain).
		bool UpdateEditorSceneGizmoDrag(int mouseX, int mouseY);

		/// Roadmap-6 — Taille MONDE des handles du gizmo de scène (même règle
		/// « ~constante à l'écran » que GizmoHandleSizes, mais centrée sur une
		/// position arbitraire). \param pos centre monde du gizmo (mètres).
		void SceneGizmoHandleSizes(const engine::math::Vec3& pos, float& axisLen, float& ringR) const;

		// Gizmo de scène — état du glissement en cours (Roadmap-6).
		int   m_sceneGizmoDragAxis = -1;    ///< translation : axe saisi 0=X/1=Y/2=Z ; rotation/échelle : 0 ; -1 = aucun
		int   m_sceneGizmoDragMode = 0;     ///< mode au moment de la saisie : 0=translation, 1=rotation yaw, 2=échelle
		float m_sceneGizmoDragLastX = 0.0f; ///< dernière position souris X (pixels)
		float m_sceneGizmoDragLastY = 0.0f; ///< dernière position souris Y (pixels)
		float m_sceneGizmoDragLastAngle = 0.0f; ///< dernier angle souris/centre (rad, mode rotation)
		// (Les transforms de la sélection au début du drag sont dans EditorState.)

		/// Charge le coffre (Chest_Wood) en mesh SKINNE (squelette + clips Open/Close)
		/// pour l'animer a l'interaction. A appeler au boot apres LoadInteractableProps.
		void LoadAnimatedChest();
		/// Dessine le coffre anime (pose courante du crossfade) dans la passe Geometry.
		void RecordAnimatedChest(VkCommandBuffer cmd, engine::render::Registry& reg,
		                         const engine::RenderState& rs);

		/// v1.0.125 — charge (une fois, au premier bateau répliqué) le dromon des lignes
		/// maritimes (models/props/ships/dromon/dromon.glb, un os) et son matériau
		/// (textures PNG à côté du .glb). Effet de bord : m_boatMesh, matériau GPU créé.
		/// Thread principal, pipeline prêt.
		void LoadBoatMesh();
		/// v1.0.125 — dessine les bateaux répliqués (archetype kBoatArchetypeId) dans la passe
		/// Geometry, à leur pose lissée (m_remoteSmoothed), jusqu'à client.boats.render_distance_m.
		void RecordBoats(VkCommandBuffer cmd, engine::render::Registry& reg, const engine::RenderState& rs);
		/// v1.0.125 — pose de rendu (repère de rendu, lissée) du bateau \p boatEntityId :
		/// centre à la ligne de flottaison et cap ; \p outDocked = drapeau « à quai ».
		/// \return false si le bateau n'est pas répliqué (hors intérêt).
		bool BoatRenderPose(uint64_t boatEntityId, float& outX, float& outY, float& outZ, float& outYaw, bool& outDocked) const;

		/// 10/12/2026 — objet mobile (chariot d'escorte, reliquaire d'opération) : maillage à
		/// un os chargé depuis game/data/models/props/entities/<id>/ avec ses matériaux.
		struct EntityPropMesh
		{
			engine::render::skinned::SkinnedMesh mesh;
			std::vector<uint32_t> submeshMat; ///< matériau GPU de chaque sous-maillage
			bool loaded = false;              ///< faux : objet introuvable (journalisé une fois)
			float boundCenterY = 1.0f;        ///< sphère englobante (m), cf. EntityPropInfo
			float boundRadius = 2.0f;
		};
		/// Charge (une seule tentative par identifiant) l'objet mobile \p propId. Effet de
		/// bord : entrée de m_entityProps, matériaux GPU créés. \return nullptr si l'objet
		/// est introuvable ou illisible (l'entité reste alors invisible, sa plaque seule).
		EntityPropMesh* LoadEntityProp(const std::string& propId);
		/// Vrai si l'archétype \p archetypeId se dessine comme un objet mobile (model.prop).
		bool IsEntityPropArchetype(uint32_t archetypeId) const;
		/// Dessine dans la passe Geometry les entités répliquées dont l'archétype déclare un
		/// objet mobile, à leur pose lissée, posées sur le sol du client (même règle que les
		/// créatures), jusqu'à client.entity_props.render_distance_m.
		void RecordEntityProps(VkCommandBuffer cmd, engine::render::Registry& reg, const engine::RenderState& rs);
		/// Playtest PNJ-01 (16/12/2026) — dessine les PNJ fixes (interactibles \c npc dont le
		/// mesh est un personnage, `models/characters/...`) avec l'avatar animé de leur race au
		/// repos (clip Idle), au lieu du rendu statique qui les montrait blancs, bras en croix.
		/// Au plus 4 PNJ, les plus proches (anneau de matrices partagé avec RecordRemoteAvatars
		/// et RecordEntityProps). À appeler dans la passe géométrie, après RecordEntityProps.
		void RecordInteractableNpcs(VkCommandBuffer cmd, engine::render::Registry& reg, const engine::RenderState& rs);
		/// Vrai si l'interactible \p e est un PNJ à rendre en avatar animé (cf.
		/// RecordInteractableNpcs) ; \p outGender reçoit "female" si le mesh est un modèle
		/// féminin (`Female_` dans le chemin), sinon "male".
		static bool IsSkinnedInteractableNpc(const InteractableEntity& e, std::string& outGender);

		/// Helper partagé : charge un mesh statique, cuit sa transformation monde dans les
		/// sommets, l'ancre au sol, crée ses matériaux (texture trim OU couleur de sommet si
		/// pas de texture), l'ajoute à m_props et, si \p solid, enregistre un cylindre de
		/// collision. Voir l'implémentation pour le détail des paramètres.
		void BuildPropFromMesh(const std::string& meshPath, float wx, float wz,
			float yawDeg, float rotXDeg, float scale, int interactableIndex,
			bool solid, float collisionRadius, bool snapToGround = true,
			const engine::math::Mat4* localPre = nullptr);
		/// Boîte à outils (07/12/2026) — props d'un objet à deux états (interactible \p index) :
		/// partie fixe, partie mobile cuite dans ses deux poses (fermée visible, ouverte
		/// masquée), mur de collision d'une herse. Effet de bord : m_props, m_worldCollider,
		/// indices mémorisés dans l'interactible. Main thread, GPU au repos.
		void BuildMechanismProps(size_t index);
		/// Aligne l'affichage et les collisions des objets à deux états sur l'état reçu du
		/// shard (UIModel::mechanismOpen) : pose visible, herse franchissable ou non.
		/// \param firstIndex premier interactible à traiter (0 = tous). Main thread.
		void SyncMechanismVisuals(size_t firstIndex = 0);
		/// Butin des gros coffres (08/12/2026) — remet à la fenêtre de tirage les propositions
		/// (LootRollOffer 113) et résultats (LootRollResult 114) reçus du shard. Ouvre la
		/// fenêtre à l'arrivée d'un tirage et la referme quand il n'en reste plus, si c'est
		/// elle qui l'a ouverte (m_lootRollAutoOpened). Thread principal, une fois par image.
		void SyncLootRolls();
		/// Collision d'une pièce de bâtiment posée par `worldM` (catalogue
		/// building_pieces.json, sinon cylindre « mur ») dans \p target. Cf. Engine.cpp.
		void RegisterBuildingPieceCollision(const std::string& meshPath, const engine::math::Mat4& worldM,
			float cx, float cz, float radiusAuto, float minY, float maxY, float collisionRadius,
			engine::gameplay::CompositeWorldCollider& target);

		/// Variante de BuildPropFromMesh qui CUIT une matrice monde explicite
		/// \p worldM dans les sommets, SANS ré-ancrage au sol (pas de lift
		/// `groundY - minY`). Utilisée pour les pièces d'un Building, dont le Y
		/// local est autoritaire (toit/étage empilés). Le cylindre de collision
		/// (si \p solid) est posé sous l'empreinte XZ réelle des sommets bakés,
		/// de leur minimum à leur maximum Y monde. Partage `m_trimMatCache`.
		/// \param worldM matrice modèle monde complète (déjà composée).
		void BuildPropFromMeshMatrix(const std::string& meshPath,
			const engine::math::Mat4& worldM, int interactableIndex,
			bool solid, float collisionRadius);

		/// Dessine les props (m_props) dans la passe Geometry, après l'avatar : un
		/// GeometryPass.Record par partie (matériau) avec loadOp=LOAD (superposition au
		/// GBuffer terrain/avatar). No-op si pas de props ou pas de load pass.
		// ---- Monde ouvert (EngineWorld.cpp) ----
		/// Charge le décor instancié de la zone active (`world.scatter_path`, défaut
		/// instances/zone_<zone>/scatter.bin) : pose au sol, bornes, collisions.
		/// Doit être appelé main thread APRÈS l'init du terrain (GroundHeightAt) et
		/// de m_worldCollider (LoadInteractableProps). Effet de bord : peuple
		/// m_scatterField, m_scatterMeshes (meshes GPU partagés) et m_worldCollider.
		void LoadScatterWorld();
		/// Charge (une fois) le mesh GPU partagé d'un meshId du champ : parties par
		/// matériau, AABB locale. \return false si le mesh est introuvable/vide.
		/// Effet de bord : crée meshes GPU et matériaux (AssetRegistry, MaterialDescriptorCache).
		bool EnsureScatterMesh(uint32_t meshId);
		/// Charge un glTF de décor en parties GPU (une par matériau) ; renvoie false si
		/// absent ou vide. `outMin/outMax` reçoivent l'AABB locale si non nuls.
		bool LoadScatterParts(const std::string& meshPath, std::vector<PropPart>& out,
			engine::math::Vec3* outMin, engine::math::Vec3* outMax);
		/// Partie(s) à dessiner pour un mesh du décor selon la distance caméra (m).
		const std::vector<PropPart>& ScatterPartsForDistance(const ScatterMeshGpu& mesh, float distM) const;
		/// Destination d'un chargement de décor instancié / bâtiments : champ de
		/// rendu, collisionneur, origine GLOBALE retranchée aux positions du fichier
		/// (0 en zone historique, centre de la cellule dans le monde « Royaumes »)
		/// et hauteur du sol dans le repère de la cible.
		struct InstanceTarget
		{
			engine::world::scatter::ScatterField* field = nullptr;
			engine::gameplay::CompositeWorldCollider* collider = nullptr;
			/// v1.0.145 — champ des silhouettes lointaines du bâti (FarProxyRules.h) ;
			/// nullptr = pas de silhouettes (zones historiques).
			engine::world::scatter::ScatterField* farProxy = nullptr;
			double originX = 0.0;
			double originZ = 0.0;
			std::function<float(float, float)> ground;
		};
		/// Cible historique : m_scatterField, m_worldCollider, sol de m_terrainCollider.
		InstanceTarget LegacyInstanceTarget();
		/// Charge un scatter.bin (chemin relatif au contenu) dans \p target.
		/// \return nombre d'instances posées. Main thread (meshes GPU partagés).
		size_t LoadScatterInto(const std::string& rel, const InstanceTarget& target);
		/// Charge un buildings.bin (chemin absolu/résolu) dans \p target.
		/// \return nombre de pièces posées. Main thread.
		int LoadBuildingsInto(const std::string& fullPath, const InstanceTarget& target);
		/// Pose dans \p target les instances [\p first, \p first + \p count[ d'un
		/// scatter.bin DÉJÀ décodé (tâche de fond) : meshes partagés, ancrage au sol,
		/// collisions. Par tranches, la pose s'étale sur plusieurs frames. \p label =
		/// nom pour les journaux. \return nombre d'instances posées. Main thread.
		size_t PlaceScatterFile(const engine::world::instances::ScatterFile& file,
			const InstanceTarget& target, const std::string& label,
			size_t first = 0, size_t count = static_cast<size_t>(-1));
		/// Pose dans \p target les pièces des bâtiments [\p first, \p first + \p count[
		/// DÉJÀ décodés (placements + bibliothèque de types). \return nombre de pièces
		/// posées. Main thread.
		int PlaceBuildings(const std::vector<engine::world::instances::BuildingPlacement>& placements,
			const engine::world::instances::BuildingTemplateLibrary& library,
			const InstanceTarget& target, const std::string& label,
			size_t first = 0, size_t count = static_cast<size_t>(-1));
		/// Ajoute au champ de \p target une instance posée par `model` (déjà au sol,
		/// repère de la cible) et, si \p solid, sa collision (catalogue de pièces si
		/// \p buildingPiece, sinon cylindre de tronc/rocher de rayon \p collisionRadius,
		/// 0 = auto) dans le collisionneur de la cible.
		void AddScatterInstance(uint32_t meshId, const engine::math::Mat4& model, uint8_t cullClass,
			uint8_t flags, bool solid, bool buildingPiece, float collisionRadius, const InstanceTarget& target);
		/// v1.0.145 — ajoute au champ des silhouettes de \p target (si présent) la silhouette
		/// \p shape / \p family couvrant la boîte [\p lo, \p hi] exprimée dans le repère
		/// \p frame (repère de la cible × repère local). Rien si la boîte est trop petite
		/// (kFarProxyMinExtentM) ou si le mesh de silhouette est introuvable. Main thread.
		void AddFarProxyBox(engine::world::scatter::FarProxyShape shape, const char* family,
			const engine::math::Mat4& frame, const engine::math::Vec3& lo, const engine::math::Vec3& hi,
			const InstanceTarget& target);
		/// v1.0.145 — silhouette lointaine d'une pièce posée par PlaceScatterFile (rempart, tour,
		/// palais…) : copie en billboard si son mesh en a un, sinon bloc / toit / flèche selon
		/// ClassifyFarProxy (RND-07 : pont de pierre, la pièce elle-même au niveau le plus léger). Grande classe seulement ; billboard réservé aux pièces de bâti
		/// (flag kScatterFlagBuildingPiece), formes pour les murs, tours et toitures. Main thread.
		void AddFarProxyForPiece(uint32_t meshId, const engine::math::Mat4& model, uint8_t cullClass,
			uint8_t flags, const InstanceTarget& target);
		/// RND-09 — portée de la brume pour la caméra de \p rs : réglages world.fog.*, bornes du
		/// préréglage graphique, altitude (AerialFogRange.h). Commune au relief (Lighting), à l'eau
		/// (Water) et au bas du ciel (Sky). Lecture seule, thread de rendu.
		engine::render::AerialFogRange ResolveFogRange(const engine::RenderState& rs) const;
		/// Enregistre les draws instanciés du décor visible (distance par classe +
		/// frustum) dans le GBuffer (render pass LOAD de GeometryPass). Main thread,
		/// pendant l'enregistrement de la passe Geometry (après RecordPropsGeometry).
		void RecordScatterGeometry(VkCommandBuffer cmd, engine::render::Registry& reg,
			const engine::RenderState& rs);
		/// Champ de décor instancié et son décalage (m) dans le repère de rendu : le
		/// champ historique (0, 0) et, en monde « Royaumes », un champ par cellule.
		struct ScatterLayer
		{
			const engine::world::scatter::ScatterField* field = nullptr;
			float offsetX = 0.0f;
			float offsetZ = 0.0f;
			/// Identifiant stable du champ (clé des occulteurs) : 0 = champ historique,
			/// 1 + ((n & 7) << 3 | (e & 7)) pour une cellule — unique entre cellules
			/// voisines (< 8 cellules d'écart), indépendant de l'ordre de chargement.
			std::uint32_t id = 0;
			/// Décalage ajouté à l'index d'instance dans l'identifiant d'occulteur :
			/// 0 pour le décor stocké, kScatterFillerItemBase pour la forêt de
			/// remplissage de la même cellule (même \ref id, plages disjointes).
			std::uint32_t itemBase = 0;
			/// v1.0.145 — champ des silhouettes lointaines (règle FarProxyVisible).
			bool farProxy = false;
		};
		/// Base des index d'instance de la forêt de remplissage (identifiants
		/// d'occulteurs) : le décor stocké d'une cellule reste sous 8 M d'instances.
		static constexpr std::uint32_t kScatterFillerItemBase = 0x800000u;
		/// Base des index d'instance des silhouettes lointaines (plage disjointe ; elles
		/// ne sont jamais des occulteurs).
		static constexpr std::uint32_t kScatterFarProxyItemBase = 0x400000u;
		/// Liste les champs de décor à dessiner cette frame (non vides) : décor stocké
		/// puis forêt de remplissage de chaque cellule.
		void GatherScatterLayers(std::vector<ScatterLayer>& out) const;
		/// Identifiant d'occulteur stable d'une instance (champ \p layer, index \p item) :
		/// kScatterOccluderIdBase | layer << 24 | item (128 champs × 16 M d'instances).
		static std::uint32_t ScatterOccluderId(std::uint32_t layer, std::uint32_t item)
		{
			return kScatterOccluderIdBase | ((layer & 0x7Fu) << 24) | (item & 0xFFFFFFu);
		}
		/// Ajoute à \p out les occulteurs du décor instancié proches du segment
		/// caméra→joueur (ids = ScatterOccluderId).
		void CollectScatterOccluders(const engine::math::Vec3& camera, const engine::math::Vec3& focus,
			std::vector<engine::render::OccluderSphere>& out) const;
		/// Crée / agrandit le buffer d'instances du slot \p slot (jamais en vol : un
		/// slot n'est réutilisé que kScatterFrameSlots frames plus tard).
		/// \return false si échec Vulkan (le décor n'est alors pas dessiné cette frame).
		bool EnsureScatterInstanceBuffer(uint32_t slot, uint32_t capacity);
		/// Libère l'anneau de buffers d'instances (après vkDeviceWaitIdle).
		void DestroyScatterResources();
		/// Charge collision/building_pieces.json dans m_buildingCollisionCatalog
		/// (boîtes fines des pièces de bâtiment). Idempotent (recharge). Doit
		/// précéder LoadScatterWorld et LoadBuildings. Effet de bord : lecture disque.
		void LoadBuildingCollisionCatalog();
		/// Monde jouable — lieux du monde (places.json), chargés paresseusement au
		/// premier HUD en jeu (\ref EnsureWorldPlaces).
		engine::client::WorldPlaces m_worldPlaces;
		/// FIX.12 — routes, rues et bâtiments de la carte du monde
		/// (world/<monde>/map_features.bin), chargés avec m_worldPlaces.
		engine::world::mapfeatures::MapFeatures m_worldMapFeatures;
		bool m_worldPlacesAttempted = false;
		/// Bannière « Vous entrez à … » (réarmée à chaque EnterWorld).
		engine::client::PlaceBannerTracker m_placeBanner;
		/// Fenêtre Carte du monde (touche M) : visibilité + zoom/pan.
		bool m_worldMapVisible = false;
		/// Carte à découvrir (brouillard de la carte du monde), par personnage :
		/// cases révélées autour du joueur, persistées par le master (208–210).
		engine::client::MapDiscoveryClient m_mapDiscovery;
		/// Révélation active (entrée en jeu dans le monde en cellules).
		bool m_mapDiscoveryActive = false;
		/// Prochain envoi des cases nouvellement révélées au master.
		std::chrono::steady_clock::time_point m_mapDiscoveryNextSend{};
		engine::render::WorldMapViewState m_worldMapView;
		/// Race du personnage en jeu (payload EnterWorld) : mesh, perception, hostilité.
		std::string m_localRaceId;
		/// Faction de jeu du personnage local (characters.faction_str via CHARACTER_LIST,
		/// ex. "lumiere") : met en évidence sa ville de départ sur la carte (v1.0.61).
		/// Vide = personnage sans faction.
		std::string m_localFactionId;
		/// Conditions lunaires (12/12/2026) — vrai dès que le master a donné la phase de la lune
		/// (opcodes 193/194) ou qu'un MJ l'a forcée (/sky moon) : avant, la phase est inconnue.
		bool m_lunarPhaseKnown = false;
		/// Conditions lunaires (12/12/2026) — phase courante du cycle des portes (0..7,
		/// LunarCalendar::ToCyclePhase de la phase reçue du master), 0xFF tant qu'elle est inconnue.
		uint8_t CurrentLunarCyclePhase() const;
		/// Charge `world/<monde>/places.json` une seule fois (monde = zone active).
		/// Effet de bord : lecture disque, log si absent. Main thread.
		void EnsureWorldPlaces();

		// ---- Monde « Royaumes » en cellules de 10 km (EngineCells.cpp) ----
		// Actif si world.active_zone = "royaumes". Le moteur travaille dans un repère
		// de RENDU centré sur la cellule du joueur (m_renderFrame) ; les positions
		// réseau (shard, master) sont GLOBALES et converties aux frontières.

		/// Boîte à outils (10/12/2026) — contour d'un mur invisible (world.blockers), gardé pour
		/// l'affichage de débogage (`/murs`). Positions GLOBALES (m).
		struct BlockerOutline
		{
			double gx = 0.0, gz = 0.0;           ///< centre du rectangle au sol
			float axisX = 1.0f, axisZ = 0.0f;    ///< axe long, unitaire
			float halfAlong = 0.0f, halfThick = 0.0f;
			float loY = 0.0f, hiY = 0.0f;        ///< bas et haut
		};
		/// Vrai : les contours des murs invisibles sont tracés (commande locale `/murs`).
		bool m_showBlockerDebug = false;

		/// Cellule résidente côté rendu : terrain GPU + décor instancié + collisions,
		/// stockés en coordonnées LOCALES à la cellule (centre = 0,0).
		struct CellRenderTile
		{
			/// Murs invisibles de la cellule (affichage de débogage `/murs`).
			std::vector<BlockerOutline> blockerOutlines;
			engine::world::cells::CellCoord cell{};
			std::unique_ptr<engine::render::terrain::TerrainRenderer> terrain;
			std::unique_ptr<engine::world::scatter::ScatterField> scatter;
			/// v1.0.145 — silhouettes lointaines du bâti de la cellule (même repère local),
			/// dessinées au-delà de la distance de culling du bâti (FarProxyRules.h).
			std::unique_ptr<engine::world::scatter::ScatterField> farProxy;
			std::unique_ptr<engine::gameplay::CompositeWorldCollider> collider;
			/// Décor et bâtiments décodés restant à poser (nullptr = tout est posé),
			/// avec l'avancement de la pose par tranches (cf. ContinueCellPlacement).
			std::unique_ptr<engine::world::cells::CellAssets> pending;
			size_t scatterNext = 0;
			size_t buildingNext = 0;
			/// SND.2 — sols de la cellule (sons de pas) ; nul si pas de splat.
			std::shared_ptr<const engine::world::cells::CellSurfaceMap> surface;
			/// SND.4 — biomes du lore (zone.json audio.biome_grid) pour les ambiances.
			std::string biomeGrid;
			int biomeGridSize = 0;
			/// FORET.1 — densité forestière de la cellule (nulle = pas de forêt de
			/// remplissage) et forêt de remplissage posée autour du joueur : champ de
			/// décor et collisions (troncs) en coordonnées LOCALES à la cellule,
			/// reconstruits quand le joueur s'est déplacé (UpdateForestFiller).
			std::shared_ptr<const engine::world::instances::ForestMask> forestMask;
			std::unique_ptr<engine::world::scatter::ScatterField> filler;
			std::unique_ptr<engine::gameplay::CompositeWorldCollider> fillerCollider;
			/// Centre GLOBAL (m) de la dernière construction ; NaN = jamais construite.
			double fillerCenterX = std::numeric_limits<double>::quiet_NaN();
			double fillerCenterZ = std::numeric_limits<double>::quiet_NaN();
		};
		/// Tuile retirée : détruite quelques frames plus tard (ressources GPU encore en vol).
		struct RetiredCellTile
		{
			CellRenderTile tile;
			uint64_t retiredAtFrame = 0;
		};

		/// Constructeur : si le monde actif est en cellules, lit la liste des cellules
		/// générées (world/<monde>/places.json) et fusionne les réglages client
		/// (brouillard, culling…) du zone.json d'une cellule, sans son contenu.
		/// \return true si le monde en cellules est actif. Effet de bord : m_cfg modifié.
		bool LoadCellWorldSettings();
		/// Relit `world/<carte active>/places.json` : cellules générées de la carte
		/// active (m_generatedCells). \return false si aucune (carte non générée).
		/// Effet de bord : lecture disque. Main thread.
		bool LoadGeneratedCellsOfActiveMap();
		/// Lit l'eau (water.bin) de toutes les cellules générées de la carte active,
		/// reconstruit la scène d'eau de rendu et la relie au collisionneur (nage).
		/// Effet de bord : m_cellWaterGlobal, m_clientWaterScene. Main thread.
		void LoadCellWorldWater();
		/// Seconde carte (Les Enfers) — change la carte résidente : arrête le thread de
		/// chargement, attend le GPU (vkDeviceWaitIdle), détruit toutes les tuiles,
		/// vide heightmaps, eau, PNJ statiques, props, marqueurs et échecs, puis relit
		/// les cellules générées, l'eau, les POI de quêtes et (à la prochaine ouverture)
		/// la carte du monde de \p map. Le chargement des cellules autour du point
		/// d'arrivée est fait ensuite par EnterCellWorldAt (synchrone).
		/// Main thread, sous l'écran de chargement (coûteux : à ne pas appeler par frame).
		/// \return true si la carte a changé.
		bool SwitchCellMap(engine::world::cells::CellMap map);
		/// Seconde carte — suit la carte annoncée par le shard (zone du dernier ZoneChange,
		/// UIModel playerStats.zoneId) : si elle diffère de la carte active, SwitchCellMap
		/// puis message système dans le chat. \return true si la carte a changé.
		/// Main thread (UpdateGameplayNet, avant l'application du ForcePosition).
		bool FollowServerCellMap();
		/// Boot du rendu (après les passes, avant le FrameGraph) : sources de hauteur,
		/// eau de toutes les cellules générées (la passe eau est choisie au premier
		/// FrameGraph), origine initiale. Main thread.
		void InitCellWorldBoot();
		/// Carte à découvrir — entrée en jeu : oublie la carte précédente et demande
		/// au master celle du personnage (opcode 208, page 0). Main thread.
		void StartMapDiscovery();
		/// Carte à découvrir — chaque frame en jeu : révèle les cases autour du
		/// joueur et envoie périodiquement (10 s) les cellules modifiées (210).
		void UpdateMapDiscovery();
		/// Envoie au master toutes les cellules modifiées (paquets de 16 au plus).
		void FlushMapDiscovery();
		/// Applique la distance de vue du préréglage « Qualité graphique »
		/// (render.quality_preset) : plan lointain de la caméra, rayon des tuiles de
		/// rendu des cellules, distance des patches de terrain, culling du décor.
		/// Les clés world.cells.* explicites de config.json restent prioritaires.
		/// Main thread ; appelée au boot et à l'application des options vidéo.
		void ApplyViewDistancePreset();
		/// À l'entrée en monde / à une téléportation : place l'origine sur la cellule
		/// de la position GLOBALE et charge synchronement ce qui l'entoure.
		void EnterCellWorldAt(double globalX, double globalZ);
		/// Chaque frame (après le déplacement du joueur) : rebase si le joueur a changé
		/// de cellule, chargement / déchargement des cellules selon les rayons, purge
		/// des tuiles retirées. \param synchronous true = tout charger maintenant.
		void UpdateCellStreaming(bool synchronous);
		/// Streaming autour du point GLOBAL (gx, gz). Asynchrone : intègre les résultats
		/// du thread de travail (au plus une tuile de rendu par appel), retire les tuiles
		/// lointaines, demande les cellules manquantes (la plus proche d'abord, au plus
		/// kCellJobsInFlight en vol). \p synchronous : tout charger maintenant au main
		/// thread (boot, téléportation). Aucun rebase ici.
		void UpdateCellStreamingAround(double globalX, double globalZ, bool synchronous);
		/// Demande de chargement d'une cellule (copie de m_cfg prise ici, main thread).
		engine::world::cells::CellAssetJob MakeCellJob(engine::world::cells::CellCoord cell, bool wantRender) const;
		/// Rend résidente la heightmap CPU de \p assets (déplacée) et, au premier
		/// chargement de la cellule, ses interactibles et marqueurs de respawn.
		void IntegrateCellHeights(engine::world::cells::CellAssets& assets);
		/// Vrai si au moins une cellule résidente a un terrain GPU valide.
		bool HasCellTerrainToDraw() const;
		/// Détruit les framebuffers en cache des terrains de cellules (redimensionnement).
		void InvalidateCellTerrainFramebuffers();
		/// Change l'origine du repère de rendu : décale le joueur, la caméra, les
		/// entités, les interactibles, l'eau, les terrains. Main thread.
		void RebaseRenderOrigin(engine::world::cells::CellCoord newOrigin);
		/// Heightmap CPU de la cellule chargée SYNCHRONEMENT (+ interactibles, marqueurs
		/// au premier chargement). \return false si la cellule n'a pas de heightmap.
		bool EnsureCellHeights(engine::world::cells::CellCoord cell);
		/// Crée la tuile de rendu d'une cellule à partir des données préparées \p assets
		/// (consommées) : terrain GPU tout de suite ; décor et bâtiments posés par
		/// tranches aux frames suivantes, ou immédiatement si \p placeAllNow
		/// (chargement synchrone). Main thread : envois GPU.
		bool LoadCellTile(engine::world::cells::CellAssets& assets, bool placeAllNow);
		/// Avance la pose différée du décor / des bâtiments : une tuile, une tranche
		/// (\p unlimited = tout poser). Main thread, chaque frame.
		void ContinueCellPlacement(bool unlimited);
		/// FORET.1 — forêt de remplissage : pour chaque tuile dotée d'une densité
		/// forestière et proche du joueur (\p globalX, \p globalZ, m), régénère les
		/// arbres et le sous-bois dans m_forestFillerRadiusM dès que le joueur s'est
		/// déplacé de m_forestFillerStepM depuis la dernière construction ; vide le
		/// remplissage des tuiles trop lointaines. Effet de bord : champs filler et
		/// collisionneurs des tuiles, décalages des collisions (RefreshCellOffsets).
		/// Main thread, chaque frame (après ContinueCellPlacement).
		void UpdateForestFiller(double globalX, double globalZ);
		/// FORET.1 — lit world.forest.* (activation, rayon, pas de reconstruction) ;
		/// rayon par défaut = distance de culling des arbres (world.scatter.cull_large_m
		/// × facteur du préréglage) + 30 m. Appelée par ApplyViewDistancePreset.
		void ApplyForestFillerSettings();
		/// Retire la tuile d'indice \p index (destruction différée).
		void RetireCellTile(size_t index);
		/// Détruit les tuiles retirées depuis assez longtemps (\p all = toutes, au shutdown).
		void DestroyRetiredCellTiles(bool all);
		/// Ajoute à m_interactables les entrées `world.interactables.N.*` de \p cfg, positions
		/// retranchées de (\p originX, \p originZ) (0,0 = zone historique ; origine de
		/// rendu pour une cellule dont le zone.json est en coordonnées globales).
		void AppendInteractables(const engine::core::Config& cfg, double originX, double originZ);
		/// v1.0.118 — ajoute les lumières ponctuelles (`world.point_lights`) et les zones
		/// d'ambiance (`world.ambiance_zones`) du zone.json \p cfg d'une cellule, positions
		/// GLOBALES converties dans le repère de rendu courant. \param zoneId cellule d'origine.
		/// Effet de bord : m_dynamicLights et m_ambianceZones grandissent. Main thread.
		void AppendCellLightsAndAmbiance(const engine::core::Config& cfg, uint32_t zoneId);
		/// Boîte à outils (06/12/2026) — ajoute au collisionneur \p collider d'une cellule ses
		/// murs invisibles (`world.blockers` du zone.json \p cfg, docs/world/BOITE_A_OUTILS.md) :
		/// boîtes orientées sans mesh, barrières latérales pures.
		/// \param centerX,centerZ centre GLOBAL de la cellule (m) : le collisionneur d'une
		///        cellule est en coordonnées locales à ce centre.
		/// \param cellName nom de la cellule (journal).
		/// \param outlines reçoit le contour de chaque mur ajouté (affichage de débogage).
		/// Effet de bord : \p collider et \p outlines grandissent (index spatial invalidé). Main thread.
		void AppendCellBlockers(const engine::core::Config& cfg, double centerX, double centerZ,
			engine::gameplay::CompositeWorldCollider& collider, const std::string& cellName,
			std::vector<BlockerOutline>& outlines) const;
		/// 06/12/2026 — ajoute les vortex de portail (`world.vortices`) du zone.json \p cfg d'une
		/// cellule, positions GLOBALES converties dans le repère de rendu courant.
		/// \param zoneId cellule d'origine. Effet de bord : m_portalVortices grandit. Main thread.
		void AppendCellVortices(const engine::core::Config& cfg, uint32_t zoneId);
		/// 06/12/2026 — vortex de la frame : éclat cible (vif si chaque quête exigée est acceptée,
		/// prête à rendre ou terminée — même règle que les passages du shard —, terne sinon),
		/// lissé sur ≈ 1 s ; copie dans \p out des vortex à moins de 200 m de la caméra et
		/// lumière ponctuelle de chacun (ajoutée à \p lights avant le tri des 64 plus proches).
		/// \param dtSeconds pas de temps de la frame (s). Main thread.
		void UpdatePortalVortices(float dtSeconds, RenderState& out,
			std::vector<engine::render::ActivePointLight>& lights);
		/// v1.0.118 — assombrissement cible des zones d'ambiance au point (x, y, z) du repère
		/// de rendu (bord adouci sur le dernier quart du rayon et sur 4 m en hauteur) ; le
		/// maximum des zones qui contiennent le point, 0 hors zone. Fonction pure de m_ambianceZones.
		float AmbianceDarknessAt(float x, float y, float z) const;
		/// Construit les props (meshes + collisions) des interactibles d'indice
		/// \p firstIndex et suivants, SANS toucher aux props existants ni au cache de
		/// matériaux (monde « Royaumes » : ajout incrémental à l'arrivée d'une cellule).
		/// Effet de bord : m_props, m_worldCollider, AssetRegistry. Main thread.
		void AppendInteractableProps(size_t firstIndex);
		/// Décale les props déjà construits (matrice modèle, centres) et les
		/// primitives de m_worldCollider de (\p dx, \p dz) m — rebase de l'origine,
		/// sans recharger de mesh ni recréer de matériau.
		void TranslateStaticProps(float dx, float dz);
		/// Reconstruit m_clientWaterScene (rendu) à partir de l'eau GLOBALE des cellules,
		/// plus (lot D, bug 3) la mer de repli des cellules manquantes autour de
		/// \ref m_cellFallbackSeaCenter (CellSeaFallback.h). Remet
		/// \ref m_cellWaterFallbackDirty à false et marque le mesh d'eau à renvoyer au
		/// GPU (m_waterClientSceneDirty). Main thread.
		void RebuildCellWater();
		/// Lot D (bug 3) — vrai si la cellule \p cell de la carte active n'a pas de
		/// contenu affichable : non générée, ou chargement en échec (m_failedCells)
		/// sans mer propre dans son water.bin. Pur lecture d'état, main thread.
		bool IsCellMissingForSea(engine::world::cells::CellCoord cell) const;
		/// Lot D (bug 3) — cellules manquantes à couvrir de mer de repli autour de
		/// \p center (rayon selon la distance de vue courante). \p out vidé puis rempli.
		void SelectCellFallbackSea(engine::world::cells::CellCoord center,
			std::vector<engine::world::cells::CellCoord>& out) const;
		/// Lot D (bug 3) — mémorise l'échec de chargement de \p cell (m_failedCells) et
		/// demande la reconstruction de l'eau (mer de repli) à la prochaine frame.
		void MarkCellFailed(engine::world::cells::CellCoord cell);
		/// Recalcule les décalages des terrains et des collisionneurs de cellules.
		void RefreshCellOffsets();
		/// Dessine les terrains des cellules résidentes (le premier efface le GBuffer).
		/// \return true si au moins un terrain a été enregistré.
		bool RecordCellTerrains(VkCommandBuffer cmd, engine::render::Registry& reg, const engine::RenderState& rs);
		/// Hauteur du sol (m) en coordonnées de rendu : cellules en monde « Royaumes »,
		/// terrain historique sinon.
		float SampleGroundHeight(float x, float z) const;
		/// Playtest RND-09 (25/12/2026) — met à jour \c m_landShare : la mer est-elle en vue au bord
		/// du relief affiché ? Sinon le bas du ciel et l'eau prennent la brume du relief, même au sol.
		/// Carte sans mer (Enfers, Lune, intérieurs) : 0, rien ne change. \param dtS durée de l'image (s).
		void UpdateLandShare(double dtS);
		/// Libère toutes les ressources du monde en cellules (shutdown, avant le device).
		void ShutdownCellWorld();

		bool m_cellWorld = false;
		/// Seconde carte (Les Enfers) — carte résidente (une seule à la fois) : dossiers
		/// zones/cell_* ou zones/enfers_*, world/<carte>/ pour les lieux et la carte.
		engine::world::cells::CellMap m_activeCellMap = engine::world::cells::CellMap::Royaumes;
		/// Lore v1.0.149 — vrai si la carte résidente est la Lune (ciel lunaire avec la Terre,
		/// ni nuages ni météo). Main thread.
		bool IsLunarMapActive() const
		{
			return m_cellWorld && m_activeCellMap == engine::world::cells::CellMap::Lune;
		}
		/// Lore v1.0.149 (décision 8b du 06/12/2026) — fondu de transition entre cartes : opacité
		/// [0, 1] du voile posé sur l'écran au changement de carte, qui se dissipe en ≈ 1,2 s.
		float m_mapTransitionFade = 0.0f;
		/// v1.0.149 — demande une capture IBL immédiate (changement de ciel au changement de carte).
		bool m_iblForceRegen = false;
		/// v1.0.149 — dessine le voile de transition entre cartes sur \p fg (taille \p w × \p h)
		/// et le dissipe de \p dtSeconds. Aucun effet si le voile est déjà levé. Main thread.
		void DrawMapTransitionFade(ImDrawList* fg, float w, float h, float dtSeconds);
		engine::world::cells::RenderFrame m_renderFrame;
		engine::world::cells::GeneratedCellSet m_generatedCells;
		std::unique_ptr<engine::world::cells::CellHeightFields> m_cellHeights;
		/// v1.0.145 — altitude du sol sous la caméra, lissée, pour tenir la couche de nuages
		/// au-dessus du relief (render.clouds.min_ground_clearance_m) ; NaN = pas encore lue.
		float m_cloudGroundSmoothedM = std::numeric_limits<float>::quiet_NaN();
		engine::gameplay::CellWorldCollider m_cellCollider;
		std::vector<CellRenderTile> m_cellTiles;
		std::vector<RetiredCellTile> m_retiredCellTiles;
		/// Cellules dont les interactibles / marqueurs ont déjà été chargés.
		std::unordered_set<uint32_t> m_cellsWithStaticContent;
		/// Thread de travail (lecture disque + décodage + normal map) et résultats
		/// récupérés mais pas encore intégrés (budget d'une tuile par frame).
		engine::world::cells::CellAssetLoader m_cellLoader;
		std::vector<engine::world::cells::CellAssets> m_cellReady;
		/// Demandes en vol au plus (file + en cours + prêtes) : borne la mémoire
		/// (~60 Mo par tuile) et garde la priorité aux cellules les plus proches.
		static constexpr size_t kCellJobsInFlight = 2;
		/// Cellules dont le chargement a échoué (zone.json / heightmap / terrain absents
		/// ou illisibles) : jamais retentées dans la session (pas de relecture par frame).
		std::unordered_set<uint32_t> m_failedCells;
		/// Lot D (bug 3) — cellule autour de laquelle la mer de repli a été posée
		/// (cellule du joueur à la dernière reconstruction de l'eau).
		engine::world::cells::CellCoord m_cellFallbackSeaCenter{};
		/// Lot D (bug 3) — cellules couvertes par la mer de repli (ordre de
		/// SelectFallbackSeaCells) : comparées chaque frame pour ne reconstruire
		/// l'eau que si l'ensemble change.
		std::vector<engine::world::cells::CellCoord> m_cellFallbackSeaCells;
		/// Lot D (bug 3) — vrai si une cellule vient d'échouer : eau à reconstruire.
		bool m_cellWaterFallbackDirty = false;
		/// Eau de chaque cellule chargée, en coordonnées GLOBALES (float, telles que lues).
		std::unordered_map<uint32_t, engine::world::water::WaterScene> m_cellWaterGlobal;
		/// Rayons (m, distance au bord de la cellule) : terrain/décor chargés, déchargés
		/// (hystérésis), heightmaps CPU ; distance d'affichage des patchs de terrain.
		float m_cellRenderRadiusM = 2500.0f;
		float m_cellUnloadRadiusM = 3500.0f;
		float m_cellHeightRadiusM = 6000.0f;
		float m_cellTerrainDrawDistanceM = 2500.0f;
		/// FORET.1 — forêt de remplissage : activée, rayon (m) autour du joueur, pas de
		/// reconstruction (m de déplacement) ; cf. ApplyForestFillerSettings.
		bool m_forestFillerEnabled = true;
		float m_forestFillerRadiusM = 180.0f;
		/// Rayon (m) du sous-bois de remplissage (≤ m_forestFillerRadiusM ; cf. ApplyForestFillerSettings).
		float m_forestFillerUnderRadiusM = 110.0f;
		float m_forestFillerStepM = 24.0f;
		/// Distances de vue du préréglage courant (cf. ApplyViewDistancePreset).
		engine::client::ViewDistanceSettings m_viewDistance{};
		/// Compteur d'appels du streaming (journalisation périodique).
		uint64_t m_cellFrameCounter = 0;
		/// Point d'arrivée GLOBAL au boot (avant l'EnterWorld), cf. LoadCellWorldSettings.
		double m_cellBootGlobalX = 0.0;
		double m_cellBootGlobalZ = 0.0;
		/// Met à jour la bannière de lieu puis dessine bannière + carte (si ouverte).
		/// \param fg draw list foreground ImGui ; \param dw,dh framebuffer (px) ;
		/// \param dtSec durée de frame (s). Main thread, entre NewFrame et Render.
		void DrawWorldPlacesHud(ImDrawList* fg, float dw, float dh, float dtSec);

		/// Monde vivant — rayon (m) pour parler à un PNJ d'ambiance avec E.
		static constexpr float kAmbientTalkRadiusM = 2.6f;
		/// Playtest QST-03 (18/12/2026) : portée minimale d'interaction d'un PNJ fixe (m).
		static constexpr float kNpcInteractMinRadiusM = 3.0f;
		/// Entité du PNJ d'ambiance à portée de parole (0 = aucun) : évite de
		/// répéter l'invite dans le chat à chaque frame.
		uint32_t m_ambientNpcInRange = 0u;
		/// Entité du PNJ d'ambiance en conversation (0 = dialogue statique/aucun).
		/// Playtest HUD-07 (18/12/2026) : rectangles écran (gauche, haut, droite, bas) des
		/// étiquettes de PNJ fixes et des runes de quête posées cette frame ; les plaques
		/// des entités répliquées les évitent (elles se superposaient : Marn, garde, villageois).
		std::vector<std::array<float, 4>> m_overlayLabelRects;
		uint32_t m_dialogueRemoteEntityId = 0u;
		/// Playtest PNJ-03 (18/12/2026) : position du joueur à l'ouverture d'un dialogue avec
		/// un PNJ d'ambiance ; la conversation tient tant que le joueur reste à portée de ce
		/// point (le PNJ qui reprend sa marche ne la coupe plus).
		float m_dialogueAnchorX = 0.0f;
		float m_dialogueAnchorZ = 0.0f;
		/// Arbres de dialogue des PNJ d'ambiance déjà chargés (par dialogue id).
		std::unordered_map<std::string, engine::client::DialogueTree> m_ambientDialogueCache;
		/// Bit de tête des ids d'occulteurs du décor instancié (≠ indices de m_props).
		static constexpr std::uint32_t kScatterOccluderIdBase = 0x80000000u;

		void RecordPropsGeometry(VkCommandBuffer cmd, engine::render::Registry& reg,
		                         const engine::RenderState& rs);
		/// TD.2 — dessine les avatars des joueurs distants (m_uiModelBinding remoteEntities)
		/// dans la passe Geometry, un GeometryPass.Record par entité avec le mesh placeholder
		/// (m_geometryMeshHandle), à leur position/orientation réseau. Path instancié éprouvé
		/// (identique aux props) — évite le SkinnedRenderer (anneau 3 slots). No-op si aucune
		/// entité distante / pas de mesh / pas de load pass.
		void RecordRemoteAvatars(VkCommandBuffer cmd, engine::render::Registry& reg,
		                         const engine::RenderState& rs);
		/// B2/ST5 — Recharge les binds clavier persistés (keybinds.json) dans la
		/// config runtime (m_cfg) pour une prise d'effet LIVE des remaps faits via
		/// l'écran d'options unifié, sans redémarrage du client.
		///
		/// L'écran d'options écrit keybinds.json (controls.keybind.*) mais ne touche
		/// pas m_cfg. Comme BuildMoveInput / la résolution des touches d'action lisent
		/// m_cfg.GetString("controls.keybind.*") à chaque frame, re-merger le fichier
		/// dans m_cfg suffit à appliquer les nouveaux binds immédiatement.
		///
		/// Réutilise le mécanisme de boot : Config::LoadFromFile merge (override) les
		/// clés du fichier par-dessus les valeurs existantes — pas de duplication de
		/// parseur. Fichier absent/malformé -> no-op (les binds courants sont conservés).
		/// Effet de bord : modifie m_cfg ; à appeler en main thread (fermeture overlay).
		void ReloadKeybindsFromDisk();
		/// Instant d'entrée dans l'état courant. Utilisé pour :
		///   - détecter la fin de StartWalking / Jump / Land (durée écoulée >= clip.duration).
		///   - tracer la transition Jump -> Fall après 40% du clip Jump (takeoff).
		std::chrono::steady_clock::time_point                     m_avatarLocoStateEnterTime;
		/// Sous-projet B.1 (Task 11) — Crossfade entre clips de locomotion.
		///
		/// `Play(clip, loops, nowSec)` est appele dans `Engine::Update` a chaque
		/// transition d'etat (la state machine remplit `m_avatarLocoState` puis
		/// declenche le crossfade vers le clip correspondant). `Sample(skel, nowSec)`
		/// est appele dans le lambda Geometry pour produire la pose locale qui
		/// alimente `ComputeGlobalMatrices` + `ComputeFinalMatrices` + `Record`.
		///
		/// La meme valeur de `now` (secondes depuis steady_clock::time_since_epoch())
		/// doit etre utilisee dans Play et Sample : sinon le t reel applique au clip
		/// est decale et la pose initiale "snap" au lieu de demarrer a 0.
		engine::render::skinned::AnimationCrossfade               m_avatarCrossfade;
		// Coffre anime (Chest_Wood) : rendu via le pipeline skinne pour jouer
		// Chest_Open/Chest_Close a l'interaction (remplace le rendu statique du coffre).
		engine::render::skinned::SkinnedMesh                      m_chestMesh;
		// v1.0.125 — bateaux des lignes maritimes (dromon) et mode « à bord ».
		engine::render::skinned::SkinnedMesh                      m_boatMesh;
		bool                                                     m_boatMeshTried = false;
		bool                                                     m_boatMeshLoaded = false;
		std::vector<uint32_t>                                    m_boatSubmeshMat;
		/// 10/12/2026 — objets mobiles déjà demandés, par identifiant (chargés ou non).
		std::unordered_map<std::string, EntityPropMesh>          m_entityProps;
		/// Bateau à bord duquel est le joueur (0 = à terre) ; position sur le pont dans le
		/// repère du bateau (m) ; dernière pose connue du bateau (si hors intérêt un instant).
		uint64_t                                                 m_aboardBoatEntityId = 0;
		engine::math::Vec3                                       m_aboardLocal{ 0.0f, 0.0f, 0.0f };
		float                                                    m_aboardLastX = 0.0f, m_aboardLastY = 0.0f, m_aboardLastZ = 0.0f, m_aboardLastYaw = 0.0f;
		bool                                                     m_aboardLastDocked = false;
		/// Bateau à quai le plus proche à portée d'embarquement (0 = aucun), calculé chaque frame.
		uint64_t                                                 m_boardableBoatEntityId = 0;
		engine::render::skinned::AnimationCrossfade               m_chestCrossfade;
		bool                                                     m_chestLoaded = false;
		bool                                                     m_chestOpen = false;
		/// Instant (EngineNowSec) auquel le coffre se referme automatiquement après
		/// ouverture. Armé/réarmé à chaque interaction E ; comparé chaque frame.
		float                                                    m_chestAutoCloseAtSec = 0.0f;
		engine::math::Vec3                                       m_chestPos{ 0.0f, 0.0f, 0.0f };
		float                                                    m_chestYawDeg = 0.0f;
		float                                                    m_chestScale = 1.0f;
		float                                                    m_chestRotXDeg = 0.0f;
		int                                                      m_chestInteractableIndex = -1;
		uint32_t                                                 m_chestMatFurniture = 0u;
		uint32_t                                                 m_chestMatMetal = 0u;
		std::vector<uint32_t>                                    m_chestSubmeshMat;

		/// Sous-projet B.1 (Task 9) — Physics et collision pour le joueur.
		///
		/// `m_characterController` integre la cinematique du joueur (deplacement
		/// + gravite + saut + steps) ; sa position est lue chaque frame et
		/// poussee vers `m_orbitalCameraController.SetTargetPosition` (la camera
		/// suit le perso). `m_terrainCollider` est bind sur `m_terrain` au boot
		/// (apres `m_terrain.Init`) ; il implemente l'interface IWorldCollider
		/// consommee par `CharacterController::Update` pour les sweep capsule.
		///
		/// `m_avatarYaw` suit la direction de mouvement (snap immediat sur
		/// `atan2(moveDirXZ.x, moveDirXZ.z)`) ; la model matrix de l'avatar
		/// applique directement `R_y(yaw)`. La direction de "face" intrinseque
		/// du mesh Mixamo Y Bot est +Z dans son repere local. La valeur initiale
		/// pi correspond a "dos a la camera" pour une camera a yaw=0 (forward
		/// camera = -Z), de sorte que le perso au spawn (avant tout input) est
		/// vu de dos.
		///
		/// `m_lastMoveInput` memorise la derniere intention d'input clavier
		/// pour que la state machine de locomotion (Task 11 etendra a 7 etats)
		/// puisse decider Idle/Walk/Run/Jump sans avoir a reconstruire l'input.
		engine::gameplay::CharacterController                     m_characterController;
		engine::gameplay::TerrainCollider                         m_terrainCollider;
		/// Phase 2 (chantier C) — sources de hauteur injectées dans
		/// `m_terrainCollider` au boot (BindHeightFields). `m_chunkField`
		/// (terrain.bin résidents) prioritaire si résident ; `m_heightmapField`
		/// (wrappe `m_terrain`) en repli. Non-owning vis-à-vis de leurs sources.
		std::unique_ptr<engine::world::terrain::HeightmapHeightField> m_heightmapField;
		std::unique_ptr<engine::world::terrain::ChunkHeightField>     m_chunkField;
		float                                                     m_avatarYaw = 3.14159265f;
		uint32_t m_gameplayInputSeq = 0;         ///< TC.2 : séquence monotone des Input UDP.
		/// ETAPE3.3 — images de simulation locale par commande (recalage + rejeu).
		engine::gameplay::MoveReconciler m_moveHistory;
		/// ETAPE3.4 — échec du canal fiable déjà signalé au joueur (une fois par session).
		bool m_reliableFailureNotified = false;
		/// ETAPE3.3 — horloge de simulation du mouvement (ms), envoyée dans chaque commande.
		double m_moveClientTimeMs = 0.0;
		/// ETAPE3.3 — instants (horloge de simulation) du dernier saut / de la dernière esquive.
		uint32_t m_moveLastJumpMs = 0;
		uint32_t m_moveLastDodgeMs = 0;
		/// ETAPE3.3 — époque de mouvement (dernier ForcePosition reçu).
		uint16_t m_moveEpoch = 0;
		/// ETAPE3.3 — dernière commande dont la position officielle a été appliquée.
		uint32_t m_moveLastCorrectedSeq = 0;
		float    m_gameplayInputAccumSec = 0.0f; ///< TC.2 : accumulateur de cadence d'envoi.
		/// TD.3 : position lissée d'un avatar distant (interpolation exponentielle vers la
		/// cible snapshot, mise à jour par frame dans UpdateGameplayNet).
		struct RemoteAvatarSmoothed { float x = 0.0f; float y = 0.0f; float z = 0.0f; float yaw = 0.0f; bool valid = false; };
		/// TD.3 : positions lissées par EntityId. Si une entité n'y figure pas, le rendu
		/// (RecordRemoteAvatars) retombe sur sa position snapshot brute (graceful).
		std::unordered_map<engine::server::EntityId, RemoteAvatarSmoothed> m_remoteSmoothed;

		/// TD.7 : état d'animation d'un avatar distant. Une instance d'AnimationCrossfade
		/// par avatar distant (état stateful : clip courante, blend en cours). Le clip
		/// est dérivé de la vélocité serveur (Idle si |v| < seuil, Walk sinon). lastClipName
		/// évite de relancer le même clip chaque frame (qui réinitialiserait le timer et
		/// causerait des glitches). Hashmap purgée en même temps que m_remoteSmoothed dans
		/// UpdateGameplayNet (entités sorties d'AoI / déconnexion).
		struct RemoteAvatarAnim
		{
			engine::render::skinned::AnimationCrossfade crossfade;
			std::string lastClipName;
			/// LOD d'animation (retour de test 2026-07-20 : chute 60→12 fps avec ~26
			/// avatars skinnés 65 os échantillonnés chaque frame). Pose finale mise en
			/// cache par RecordRemoteAvatars ; au-delà de la distance de LOD elle n'est
			/// ré-échantillonnée qu'à ~10 Hz, entre deux on redessine cette pose.
			std::vector<engine::math::Mat4> cachedFinals;
			/// Horodatage (EngineNowSec) du dernier Sample réel ; < 0 = jamais échantillonné.
			float lastSampleSec = -1.0f;
		};
		std::unordered_map<engine::server::EntityId, RemoteAvatarAnim> m_remoteAnims;
		/// Playtest PNJ-01 — état d'animation des PNJ fixes rendus en avatars (clé = index
		/// dans m_interactables). Vidé quand la liste des interactibles est reconstruite.
		std::unordered_map<int, RemoteAvatarAnim> m_interactableNpcAnims;
		engine::gameplay::MoveInput                               m_lastMoveInput{};

		/// Terrain décalé (jeu + world editor exclusif : un seul actif selon le binaire / reload).
		engine::render::terrain::TerrainRenderer m_terrain;
		/// M100 — Task 12 : runtime mesh-terrain par chunk avec splat 8-layer.
		/// Cohabite avec `m_terrain` legacy : skippe les chunks sans terrain.bin/splat.bin.
		std::unique_ptr<engine::render::terrain_chunk::TerrainChunkRenderer> m_terrainChunkRenderer;
		// Phase 0 (chantier C) : nombre de chunks dessinés à la frame précédente.
		// Lu par le gating terrain legacy (rendu exclusif anti z-fighting).
		// Remis à jour chaque frame à la fin du bloc de dessin des chunks.
		std::uint32_t m_lastFrameChunkDrawCount = 0u;
		/// Lot D (bug 5) — vrai une fois journalisé que les chunks hérités ne sont pas
		/// demandés dans le monde en cellules (une seule ligne par session). Main thread.
		bool m_cellChunkTerrainSkipLogged = false;
		/// M100 — Task 12 : descriptor set layout pour le set 0 caméra
		/// (UBO `CameraUBO { mat4 viewProj; }`) du `TerrainChunkPipeline`.
		VkDescriptorSetLayout m_terrainChunkCameraSetLayout = VK_NULL_HANDLE;
		/// M100 — Task 12 : pool descriptor set pour allouer le set caméra.
		VkDescriptorPool m_terrainChunkCameraPool = VK_NULL_HANDLE;
		/// M100 — Task 12 : descriptor set caméra (set 0) écrit chaque frame.
		VkDescriptorSet m_terrainChunkCameraSet = VK_NULL_HANDLE;
		/// M100 — Task 12 : UBO host-visible (64 octets, mat4 viewProj).
		VkBuffer m_terrainChunkCameraUbo = VK_NULL_HANDLE;
		VkDeviceMemory m_terrainChunkCameraUboMem = VK_NULL_HANDLE;
		void* m_terrainChunkCameraUboMapped = nullptr;
#if defined(_WIN32)
		engine::render::terrain::TerrainEditingTools m_worldEditorTerrainTools;
#endif
		/// M100.46+ — Pont TerrainDocument → HeightmapData GPU. Mis à true
		/// quand `TerrainDocument::OnCommit` est appelé (callback enregistré
		/// au boot éditeur monde) ; consommé au tick suivant par
		/// `SyncWorldEditorHeightmapFromDocument` qui copie les chunks du
		/// document dans la heightmap CPU (uint16) puis appelle
		/// `FlushHeightmap` pour pousser au GPU.
		std::atomic<bool> m_worldEditorTerrainNeedsSync{ false };
		/// M08.4: Optional color grading LUT (strip 256x16 .texr). Loaded from config color_grading.lut_path.
		engine::render::TextureHandle m_colorGradingLutHandle;
		/// Fond plein écran pour l’écran auth (PNG sous paths.content, ex. ui/login/background.png).
		engine::render::TextureHandle m_authUiBackgroundTexture;
		bool m_authUiBackgroundLayoutReady = false;
		engine::render::TextureHandle m_authLogoTexture;
		engine::render::TextureHandle m_authLogoSuccessTexture;
		engine::render::TextureHandle m_authLogoErrorTexture;
		engine::render::TextureHandle m_authUiInfoLoginTexture;
		engine::render::TextureHandle m_authUiInfoRegisterTexture;
		engine::render::TextureHandle m_authFlagFrTexture;
		engine::render::TextureHandle m_authFlagEnTexture;
		bool m_authLogoImageLayoutReady = false;
		bool m_authUiInfoLoginLayoutReady = false;
		bool m_authUiInfoRegisterLayoutReady = false;
		bool m_authFlagFrLayoutReady = false;
		bool m_authFlagEnLayoutReady = false;
		/// Centralised GPU allocator (VMA). Opaque pointer; cast to VmaAllocator in Engine.cpp.
		void* m_vmaAllocator = nullptr;
		engine::audio::AudioEngine m_audioEngine;
		/// SND.2 — cadence des pas du personnage local (EngineAudio.cpp).
		engine::audio::FootstepCadence m_footstepCadence;
		/// SND.2 — oriente l'oreille audio sur la caméra (direction du regard).
		void UpdateAudioListener(const engine::render::Camera& camera);
		/// SND.2 — joue les pas, réceptions et brasses du personnage local selon
		/// sa vitesse et le sol sous ses pieds. \param dt durée de la frame (s).
		/// Appelée après la mise à jour du contrôleur de personnage (main thread).
		void UpdateFootstepAudio(float dt);
		/// SND.3 — photo de l'état observé par les sons d'interface (niveau, quêtes,
		/// discussion, bourse, inventaire, fenêtres ouvertes, carte, bannière de lieu).
		engine::audio::UiAudioSnapshot BuildUiAudioSnapshot() const;
		/// SND.3 — joue les sons d'interface : clic ImGui (élément activé à l'appui)
		/// et évènements de jeu (comparaison avec la photo précédente).
		/// \param inGame false sur les écrans de connexion (seuls les clics sonnent).
		/// Doit être appelée pendant la frame ImGui, avant ImGui::Render() (main thread).
		void UpdateUiAudio(bool inGame);
		engine::audio::UiAudioSnapshot m_uiAudioPrev;  ///< SND.3 — photo de la frame précédente
		bool m_uiAudioWasActive = false;               ///< SND.3 — un élément ImGui était actif
		/// SND.3 — frames de chauffe après l'entrée en jeu (aucun son d'évènement).
		uint32_t m_uiAudioWarmupFrames = 240;
		/// SND.3 — nom du personnage local (pour ne pas sonner sur ses propres messages).
		std::string m_localCharacterNameForAudio;
		/// SND.4 — ce que le joueur entend autour de lui : biome du lore, arbres,
		/// eau proche, ville, altitude, neige, heure, météo.
		engine::audio::AmbienceInputs BuildAmbienceInputs() const;
		/// SND.4 — démarre / fond / arrête les boucles d'ambiance (recalcul toutes
		/// les 0,5 s, fondus de 2,5 à 3 s) et le tonnerre d'orage.
		/// \param dt durée de la frame (s) ; \param inGame false : tout s'éteint.
		/// Main thread.
		void UpdateAmbienceAudio(float dt, bool inGame);
		/// Rendu naturel (12/12/2026) — ambiance visuelle sous le joueur : carte résidente
		/// (Enfers, Lune, intérieurs) sinon biome du lore de la cellule (recalcul toutes les
		/// 0,5 s), atténuée par la pluie, fondue vers la cible (render.mood.transition_s).
		/// Lue par le tonemapping (étalonnage) et l'éclairage (densité de brume lointaine).
		/// \param dt durée de la frame (s) ; \param inGame false : retour au neutre.
		/// Effet de bord : m_visualMood. Main thread.
		void UpdateVisualMood(float dt, bool inGame);
		/// Rendu naturel — remplit la courbe (AgX par défaut, render.tonemap.curve), le look
		/// AgX, l'étalonnage de l'ambiance et le vignettage des push constants du tonemapping.
		/// Effet de bord : cache du calibrage d'exposition AgX. Thread de rendu (lambda FG).
		void FillNaturalTonemap(engine::render::TonemapPass::TonemapParams& tp);
		/// Rendu naturel — intensité de pluie [0, 1] (pluie ou orage) pour l'ambiance et
		/// le son. 0 sur la Lune, sous la neige et hors météo.
		float CurrentRainAmount() const;
		/// Ambiance visuelle courante (fondue) ; neutre hors jeu.
		engine::render::MoodGrade m_visualMood{};
		/// Ambiance cible sous le joueur (recalculée toutes les 0,5 s).
		engine::render::MoodKind m_visualMoodKind = engine::render::MoodKind::Plain;
		float m_visualMoodTimer = 0.0f; ///< prochain recalcul de la cible (s)
		/// Cache du calibrage AgX (recalculé si le look change dans la config).
		float m_agxMatchPower = -1.0f;
		float m_agxMatchSat   = -1.0f;
		float m_agxMatchValue = 1.0f;
		/// Rendu naturel — reflets en espace écran (sols mouillés, métal, dalles), dessinés
		/// dans la passe « Water » juste après la copie de la scène (avant l'eau).
		engine::render::ScreenSpaceReflectionPass m_ssrPass;
		std::array<uint32_t, engine::audio::kAmbienceLayerCount> m_ambienceVoices{}; ///< voix par couche (0 = muette)
		std::array<float, engine::audio::kAmbienceLayerCount> m_ambienceLevels{};    ///< dernier volume demandé
		float m_ambienceTimer = 0.0f;   ///< SND.4 — prochain recalcul (s)
		float m_thunderTimer = 15.0f;   ///< SND.4 — prochain coup de tonnerre (s)
		/// SND.5 — photo de l'état de combat observé par les sons (journal de combat,
		/// PV des entités, incantation, auras du joueur).
		engine::audio::CombatAudioSnapshot BuildCombatAudioSnapshot() const;
		/// SND.5 — joue les sons de combat et de sorts (impacts à la position des
		/// cibles, ratés, coups encaissés, morts, incantations, auras) et gère le
		/// battement de cœur en santé basse. \param inGame false : tout se tait.
		/// Main thread, après la mise à jour du modèle UI de la frame.
		void UpdateCombatAudio(bool inGame);
		engine::audio::CombatAudioSnapshot m_combatAudioPrev; ///< SND.5 — photo précédente
		uint32_t m_heartbeatVoice = 0;                        ///< SND.5 — boucle du cœur (0 = muette)
		/// SND.6 — photo de la récolte / de l'artisanat du joueur (type de nœud,
		/// métier, progression, qualité du dernier objet).
		engine::audio::InteractionAudioSnapshot BuildInteractionAudioSnapshot() const;
		/// SND.6 — boucle de geste pendant la récolte / l'artisanat, son de fin.
		/// \param inGame false : la boucle s'arrête. Main thread.
		void UpdateInteractionAudio(bool inGame);
		engine::audio::InteractionAudioSnapshot m_interactionAudioPrev; ///< SND.6 — photo précédente
		uint32_t m_interactionLoopVoice = 0;   ///< SND.6 — voix de la boucle (0 = aucune)
		std::string m_interactionLoopId;       ///< SND.6 — son de la boucle en cours
		engine::core::Profiler m_profiler;
		engine::client::ProfilerHudPresenter m_profilerHud;
		engine::client::AuthUiPresenter m_authUi;
		engine::client::ChatUiPresenter m_chatUi;
		/// CMANGOS.18 (Phase 3.18 step 4) — Presenter boite mail. Recoit les
		/// reponses opcodes 50/52/54/56/58 via le push handler du master ;
		/// fire-and-forget des requetes 49/51/53/55/57 via \c m_authUi.
		engine::client::MailUiPresenter m_mailUi;
		/// CMANGOS.18 (Phase 3.18 step 4) — Visibilite du panneau mail
		/// (toggle via slash command \c /mail). Faux par defaut.
		bool                            m_mailVisible = false;
		/// Presenter quete cote client (systeme B, shard). Alimente via
		/// \c ApplyModel (observer \c m_uiModelBinding) — QuestDelta/GiverList.
		engine::client::QuestUiPresenter m_questUi;
		/// SP2 Task 5 — Rendu ImGui journal + tracker + panneau donneur.
		/// Partage le contexte ImGui avec m_authImGui / m_chatImGui / m_dialogueImGui.
		std::unique_ptr<engine::render::QuestImGuiRenderer> m_questImGui;
		/// SP2 Task 5 — Textes de quete (titre/description/etapes) resolus par
		/// locale, charges une fois au boot (\c client.locale, repli \c fr).
		engine::client::QuestTextCatalog m_questTextCatalog;
		/// SP2 (Task 3, table jamais chargee jusqu'ici) — Table PNJ -> quetes
		/// offer/turnin, chargee une fois au boot depuis quests/quest_givers.json.
		/// Non consommee directement par QuestImGuiRenderer (le panneau donneur
		/// lit UIModel.giverList, deja resolu cote reseau) ; conservee ici pour
		/// un futur usage (marqueurs monde Task 6, resolution locale hors-ligne).
		engine::client::QuestGiverTable m_questGiverTable;
		/// SP3 Task 3 — Table des positions minimap (targetId -> [x,z]),
		/// chargee une fois au boot depuis quests/quest_poi.json et injectee
		/// dans le presenter via \c QuestUiPresenter::SetPoiTable. Consommee
		/// par \c QuestUiPresenter::RebuildMinimap pour poser les marqueurs
		/// de POI de quete sur le radar (QuestImGuiRenderer::RenderMinimap).
		engine::client::QuestPoiTable m_questPoiTable;
		/// CMANGOS.25 (Phase 3.25 step 3+4) — Presenter liste d'ignore. Recoit
		/// les reponses opcodes 69/71/73 via le push handler du master ;
		/// fire-and-forget des requetes 68/70/72 via
		/// \c m_authUi.SendGenericRequestAsync.
		engine::client::IgnoreListUiPresenter m_ignoreListUi;
		/// CMANGOS.32 (Phase 5.32 step 3+4) — Presenter boite a tickets support GM.
		/// Recoit les reponses opcodes 77/79/81/82 via le push handler du master ;
		/// fire-and-forget des requetes 76/78/80 via
		/// \c m_authUi.SendGenericRequestAsync.
		engine::client::GmTicketUiPresenter m_gmTicketUi;
		/// CMANGOS.32 (Phase 5.32 step 3+4) — Visibilite du panneau Support GM
		/// (toggle via slash command \c /ticket ou \c /gmticket). Faux par defaut.
		bool                                m_gmTicketsVisible = false;
		/// CMANGOS.24 (Phase 3.24 step 3+4) — Presenter de la liste de reputations.
		/// Recoit la reponse opcode 96 et le push 97 via le push handler du master ;
		/// fire-and-forget de la requete 95 via \c m_authUi.SendGenericRequestAsync.
		engine::client::ReputationUiPresenter m_reputationUi;
		/// SP2 anniversaires (2026-07-18) — Presenter de la liste « mes
		/// exploits » (opcodes 206/207). Requête au premier affichage de la
		/// fenêtre Personnage (F1) ; réponse via le push handler du master.
		engine::client::ExploitsUiPresenter   m_exploitsUi;
		/// CMANGOS.24 (Phase 3.24 step 3+4) — Visibilite du panneau Reputation
		/// (toggle via slash command \c /rep ou \c /reputation). Faux par defaut.
		bool                                  m_reputationVisible = false;
		/// R1-B (Task 4) — Renderer ImGui de la feuille de personnage (stats
		/// derivees). Lit directement \c m_uiModelBinding.GetModel().playerStats
		/// (pas de presenter dedie). Instancie avec les autres renderers ImGui.
		std::unique_ptr<engine::render::CharacterSheetImGuiRenderer> m_characterSheetImGui;
		/// R1-B (Task 4) — Visibilite de la feuille de personnage (toggle touche X
		/// hors combat). Faux par defaut.
		bool                                  m_characterSheetVisible = false;
		/// CMANGOS.33 (Phase 5.33 step 3+4) — Presenter de la fenetre LFG
		/// (LookForGroup). Recoit les responses opcodes 101/103/105 et la push
		/// notification 106 via le push handler du master ; fire-and-forget des
		/// requetes 100/102/104/107 via \c m_authUi.SendGenericRequestAsync.
		engine::client::LfgUiPresenter        m_lfgUi;
		/// CMANGOS.33 (Phase 5.33 step 3+4) — Visibilite du panneau LFG (toggle
		/// via slash command \c /lfg). Faux par defaut.
		bool                                  m_lfgVisible = false;
		/// CMANGOS.30 (Phase 5.30 step 3+4) — Presenter de lecture cinematique.
		/// Recoit le push opcode 108 (PlayNotification) + responses 110/112 via
		/// le push handler du master ; envoie 109 (Ack) et 111 (SkipRequest)
		/// via \c m_authUi.SendGenericRequestAsync. Tick chaque frame quand
		/// une cinematique est active (interpolation camera + sound cues).
		engine::client::CinematicUiPresenter  m_cinematicUi;
		/// CMANGOS.27 (Phase 4.27 step 3+4) — Presenter de la fenetre d'echange
		/// direct entre 2 joueurs. Recoit les responses opcodes 84/87/89/92 et
		/// les push notifications 85/90/94 via le push handler du master ;
		/// fire-and-forget des requetes 83/86/88/91/93 via
		/// \c m_authUi.SendGenericRequestAsync.
		engine::client::TradeWindowUiPresenter m_tradeWindowUi;
		/// CMANGOS.39 (Phase 4.39 step 3+4) — Presenter de la skill book cote
		/// client. Recoit les responses opcodes 114/116/118 et la push 119
		/// via le push handler du master ; fire-and-forget des requetes
		/// 113/115/117 via \c m_authUi.SendGenericRequestAsync.
		engine::client::SkillBookUiPresenter m_skillBookUi;
		/// CMANGOS.39 (Phase 4.39 step 3+4) — Visibilite du panneau Skill Book
		/// (toggle via slash command \c /skills ou touche B). Faux par defaut.
		bool                                  m_skillBookVisible = false;
		/// Grimoire (Task 13) — Presenter du panneau Grimoire / Carnet de techniques.
		/// Reçoit le layout autoritaire via UIModel.actionBarLayout (kind 89 ACK).
		/// Émet SetActionBarLayout via m_gameplayUdp.SendSetActionBarLayout (kind 88).
		engine::client::GrimoireUiPresenter   m_grimoireUi;
		/// Grimoire (Task 13) — Visibilite du panneau Grimoire (toggle touche V
		/// remappable via controls.keybind.grimoire, ou /grimoire / /sorts). Faux par defaut.
		bool                                  m_grimoireVisible = false;
		/// SP-D — Presenter de l'arbre de compétences par-classe.
		/// Lit ClassSkillCatalog + UIModel.classId/knownSkillIds ; émet SendChooseClassSkill.
		engine::client::ClassSkillTreeUiPresenter m_classSkillTreeUi;
		/// SP-D — Visibilité du panneau arbre de compétences (toggle touche Y remappable
		/// via controls.keybind.skilltree, ou /arbre / /competences). Faux par défaut.
		bool                                  m_classSkillTreeVisible = false;
		/// Bascule HUD carte : quand vrai, boussole + radar minimap + tracker de
		/// quêtes sont masqués (touche controls.keybind.hud_toggle, défaut U).
		/// Retour joueur : pouvoir « boucher » ces overlays. Journal + panneau
		/// donneur non concernés (interactifs). Faux par défaut (HUD visible).
		bool                                  m_hudMapClusterHidden = false;
		/// Cran de zoom du radar minimap (0..4 -> 200/400/600/800/1000 m, cf.
		/// engine::client::kMinimapZoomLevelsM). Chargé de client.quest.minimap.zoom_level
		/// au boot (défaut 600 m), modifié par la molette/clic sur le radar, persisté
		/// dans minimap_settings.json. Le rayon effectif est poussé au presenter via
		/// SetMinimapRadius.
		int                                   m_minimapZoomIndex = 2;
		/// SP-D — Renderer ImGui du panneau arbre de compétences.
		/// Forward-déclaré dans Engine.h (ClassSkillTreeImGuiRenderer).
		std::unique_ptr<engine::render::ClassSkillTreeImGuiRenderer> m_classSkillTreeImGui;
		/// Chantier 1 — fenêtre Personnage unifiée à onglets (touche F1). Regroupe
		/// perso 3D + inventaire + caractéristiques + argent (onglet défaut) et
		/// délègue aux renderers Compétences/Techniques/Arbre en mode embarqué.
		std::unique_ptr<engine::render::CharacterWindowImGuiRenderer> m_characterWindowImGui;
		/// SP2 anniversaires (2026-07-18) — renderer de l'onglet Exploits de la
		/// fenêtre Personnage (lit m_exploitsUi ; pas de fenêtre autonome).
		std::unique_ptr<engine::render::ExploitsImGuiRenderer> m_exploitsImGui;
		/// SP-E - Cache d'icones de competences (PNG -> texture ImGui), partage par
		/// l'arbre, le Grimoire et la barre d'action. Init apres ImGui, Shutdown avant.
		engine::client::SkillIconCache m_skillIconCache;
		/// CMANGOS.21 (Phase 5.21 step 3+4) — Presenter de la fenetre Arena.
		/// Recoit les responses opcodes 121/123/125/128 et les push notifications
		/// 126/129 via le push handler du master ; fire-and-forget des requetes
		/// 120/122/124/127 via \c m_authUi.SendGenericRequestAsync.
		engine::client::ArenaUiPresenter      m_arenaUi;
		/// CMANGOS.21 (Phase 5.21 step 3+4) — Visibilite du panneau Arena
		/// (toggle via slash command \c /arena ou touche A). Faux par defaut.
		bool                                  m_arenaVisible = false;
		/// CMANGOS.10 (Phase 5 step 3+4) — Presenter de la fenetre BattleGround.
		/// Recoit les responses opcodes 131/133/135 et les push notifications
		/// 136/137/138 via le push handler du master ; fire-and-forget des
		/// requetes 130/132/134/139 via \c m_authUi.SendGenericRequestAsync.
		engine::client::BattleGroundUiPresenter m_battleGroundUi;
		/// CMANGOS.10 (Phase 5 step 3+4) — Visibilite du panneau BattleGround
		/// (toggle via slash command \c /bg ou touche G). Faux par defaut.
		bool                                  m_battleGroundVisible = false;
		/// CMANGOS.36 (Phase 5.36 step 3+4) — Presenter de la fenetre OutdoorPvp.
		/// Recoit les responses opcodes 141/143/145/147 et les push notifications
		/// 148/149 via le push handler du master ; fire-and-forget des requetes
		/// 140/142/144/146 via \c m_authUi.SendGenericRequestAsync.
		engine::client::OutdoorPvpUiPresenter m_outdoorPvpUi;
		/// CMANGOS.36 (Phase 5.36 step 3+4) — Visibilite du panneau OutdoorPvp
		/// (toggle via slash command \c /pvp ou touche P). Faux par defaut.
		bool                                  m_outdoorPvpVisible = false;
		/// CMANGOS.42 (Phase 4.42 step 3+4) — Presenter de la fenetre Weather.
		/// Recoit les responses opcodes 151/153/155 et la push notification
		/// 156 via le push handler du master ; fire-and-forget des requetes
		/// 150/152/154 via \c m_authUi.SendGenericRequestAsync.
		engine::client::WeatherUiPresenter   m_weatherUi;
		/// CMANGOS.42 (Phase 4.42 step 3+4) — Visibilite du panneau Weather
		/// (toggle via slash command \c /weather ou touche Y). Faux par defaut.
		/// Le HUD top-right est rendu independamment quand activeZoneId set.
		bool                                  m_weatherVisible = false;
		/// CMANGOS.31 (Phase 5.31 step 3+4) — Presenter de la fenetre GameEvents.
		/// Recoit les responses opcodes 158/160/162 et la push notification
		/// 163 (StateChange) via le push handler du master ; fire-and-forget
		/// des requetes 157/159/161 via \c m_authUi.SendGenericRequestAsync.
		engine::client::GameEventUiPresenter  m_gameEventUi;
		/// CMANGOS.31 (Phase 5.31 step 3+4) — Visibilite du panneau GameEvents
		/// (toggle via slash command \c /events ou touche E). Faux par defaut.
		/// Le toast 5s sur dernier StateChange reçu est rendu independamment.
		bool                                  m_gameEventVisible = false;
		/// CMANGOS.21 (Phase 5.21 step 3+4 Guilds) — Presenter de la fenetre Guildes.
		/// Recoit les responses opcodes 165/167/169/171 et la push notification
		/// 172 (MotdUpdate) via le push handler du master ; fire-and-forget des
		/// requetes 164/166/168/170 via \c m_authUi.SendGenericRequestAsync.
		engine::client::GuildUiPresenter      m_guildUi;
		/// CMANGOS.21 (Phase 5.21 step 3+4 Guilds) — Visibilite du panneau Guildes
		/// (toggle via slash command \c /guild ou touche U). Faux par defaut.
		/// Le toast 5s sur dernier MotdUpdate reçu est rendu independamment.
		bool                                  m_guildVisible = false;
		/// CMANGOS.09 (Phase 5.09 step 3+4 AuctionHouse) — Presenter de la
		/// fenetre Hotel des Ventes. Recoit les responses opcodes
		/// 174/176/178/180 et la push notification 181 (AuctionExpired) via
		/// le push handler du master ; fire-and-forget des requetes
		/// 173/175/177/179 via \c m_authUi.SendGenericRequestAsync.
		engine::client::AuctionHousePresenter m_auctionHouseUi;
		/// CMANGOS.09 (Phase 5.09 step 3+4 AuctionHouse) — Visibilite du
		/// panneau Hotel des Ventes (toggle via slash command \c /ah ou
		/// touche H). Faux par defaut. Le toast 5s sur derniere bid + le
		/// toast 5s sur dernier AuctionExpired reçu sont rendus
		/// independamment.
		bool                                  m_auctionHouseVisible = false;
		/// CMANGOS.17 (Phase 3.17 step 3+4 Loot) — Presenter de la fenetre Loot
		/// Roll. Recoit les push opcodes 182/185 et la response 184/187 via le
		/// push handler du master ; fire-and-forget des requetes 183/186 via
		/// \c m_authUi.SendGenericRequestAsync.
		engine::client::LootRollUiPresenter   m_lootRollUi;
		/// CMANGOS.17 (Phase 3.17 step 3+4 Loot) — Visibilite du panneau Loot Roll
		/// (toggle via slash command \c /loot ou touche L). Faux par defaut.
		/// Le toast 5s sur dernier RollResult reçu est rendu independamment.
		bool                                  m_lootRollVisible = false;
		/// Playtest HUD-05 (18/12/2026) : instant (s, horloge ImGui) d'apparition de la
		/// fenêtre Butin automatique ; elle se referme seule après 10 s sans survol.
		double                                m_lootWindowShownAt = -1.0;
		/// Nombre d'objets affichés au dernier affichage (un nouveau butin relance le délai).
		size_t                                m_lootWindowEntryCount = 0;
		/// Butin des gros coffres (08/12/2026) — vrai si la fenêtre a été ouverte par
		/// l'arrivée d'un tirage (et non par le joueur) : elle se referme alors seule.
		bool                                  m_lootRollAutoOpened = false;
		/// 09/12/2026 — décompte d'instance replié par le joueur (clic sur son titre). Remis à
		/// faux à chaque nouvelle session de jeu (valeur par défaut) ; thread principal.
		bool                                  m_instanceTrackerCollapsed = false;
		/// Lot 3 bis — instant (EngineNowSec) où la jauge d'alerte est passée à « alarme
		/// donnée » ; < 0 = pas à cet état. Sert à la masquer quelques secondes plus tard.
		float                                 m_stealthGeneralSinceSec = -1.0f;
		/// Phase 3.5 — Bannière "Bienvenue, X" affichée transitoirement après EnterWorld.
		/// Vide quand inactive. Comparée à \c steady_clock::now() chaque frame.
		std::string                                  m_enterWorldBannerText;
		std::chrono::steady_clock::time_point        m_enterWorldBannerExpiry{};

		/// Phase 3.6.6 — Identité du personnage actif (renseignée à la consommation de
		/// EnterWorldCommand). 0 = pas de perso actif (pré-EnterWorld ou post-Shutdown).
		uint64_t                                     m_currentCharacterId = 0;
		/// Niveau du personnage actif (renseigné à la consommation de EnterWorldCommand
		/// depuis CHARACTER_LIST). Sert à l'arbre de compétences (paliers verrouillés +
		/// affichage « Niveau joueur »). 1 par défaut (pré-EnterWorld / perso pré-migration).
		uint32_t                                     m_activeCharacterLevel = 1;
		/// Phase 3.6.6 — Prochain instant où la sauvegarde périodique de position sera envoyée.
		/// Initialisé à now + intervalle au moment de la consommation EnterWorldCommand.
		std::chrono::steady_clock::time_point        m_nextSavePositionTime{};
		/// Etape 6 : derniere position synchronisee. Permet de detecter le mouvement
		/// (delta > seuil) et de raccourcir l'intervalle de save tant que le perso
		/// bouge. Reinitialisee au EnterWorld depuis le spawn.
		engine::math::Vec3                            m_lastSyncedPosition{ 0.f, 0.f, 0.f };
		/// Phase 3.6.6 — Intervalle entre deux sauvegardes périodiques (configurable via
		/// `client.save_position.interval_sec`, défaut 30s).
		std::chrono::seconds                         m_savePositionIntervalSec{ 30 };
		/// Phase 3.6.6 — Vrai si la sauvegarde finale au Shutdown a déjà été envoyée
		/// (évite les doublons si Shutdown est appelé deux fois).
		bool                                         m_shutdownPositionSaved = false;
		/// M35.2 — optional UDP gameplay + vendor shop / inventory presenters.
		bool m_gameplayNetInitialized = false;
		/// FIX.1 — instant (EngineNowSec) depuis lequel la session UDP attend son Welcome ;
		/// -1 = Welcome reçu (ou pas encore en attente). Pilote le bandeau d'état du HUD.
		float m_gameplayWelcomeWaitSinceSec = -1.0f;

		/// FIX.10 — Perception du personnage (gameplay/perception.json, classeur de
		/// game design). Chargée au démarrage avec le catalogue de créatures.
		engine::client::PerceptionModel m_perceptionModel;

		/// FIX.10 — paramètres courants d'affichage des plaques : champ de vision =
		/// Perception du personnage (niveau, classe, race, sexe) ou, si le modèle n'est
		/// pas chargé, client.nameplate.vision_distance_m (40 m) ; cœur du cercle
		/// (niveau révélé) ; « sens des animaux » selon la classe
		/// (client.nameplate.animal_sense_classes, défaut "hunter").
		/// Main thread (lit m_cfg, le UIModel et la race / le genre du perso).
		engine::client::NameplateVisibilityParams CurrentNameplateParams() const;

		/// FIX.10 — catégorie d'affichage d'une entité distante (joueur, PNJ
		/// d'ambiance, animal, mob hostile, autre = butin / nœud de récolte).
		engine::client::NameplateCategory ClassifyRemoteForNameplate(
			const engine::client::UIRemoteEntity& remote) const;
		engine::client::UIModelBinding m_uiModelBinding{};
		engine::client::ShopUiPresenter m_shopUi{};
		engine::client::AuctionUiPresenter m_auctionUi{};
		engine::client::InventoryUiPresenter m_invUi{};
		/// Chantier 2 SP-A — catalogue d'objets client (noms/slots/bonus pour la
		/// fenêtre Personnage : panneau équipement + tooltips). Chargé au boot depuis
		/// game/data/items/items.json ; source d'AFFICHAGE seulement (le serveur reste
		/// autoritaire sur slot/bonus).
		engine::items::ItemCatalog m_itemCatalog{};
		// ---------------------------------------------------------------------
		// Combat SP2 — binds combat (embryon du registre central, Lot E) :
		//   clic gauche = sélection de cible (pick écran-espace sur les mobs)
		//   Tab         = cycle de cible (mobs vivants par distance croissante)
		//   T           = attaque de la cible courante (AttackRequest)
		//   J           = panneau combat avancé (DPS meter + log filtrable)
		// Présentateurs : écrits en M16.2/M39.4, câblés ici pour la première fois.
		// ---------------------------------------------------------------------
		engine::client::CombatHudPresenter m_combatHud{};
		engine::client::AdvancedCombatPresenter m_advancedCombat{};
		/// Combat SP3 — binds : touches 1-4 = sorts du kit du profil (slots 1-4).
		/// Catalogue d'affichage des sorts (même JSON que le serveur, tolérant).
		engine::client::SpellKitCatalog m_spellCatalog{};
		/// SP-D — Catalogue client des compétences par-classe (gameplay/class_skills/*.json).
		/// Politique tolérante : absent/invalide = catalogue vide + LOG_WARN (non bloquant).
		engine::client::ClassSkillCatalog m_classSkillCatalog{};
		/// Combat SP3 — BuffBar (M31.2) : auras du joueur et de la cible.
		engine::client::BuffBarPresenter m_buffBar{};
		/// Combat SP4 — FX d'auras (couche données ; rendu = halo écran-espace
		/// coloré aux pieds, couleur résolue par ResolveAuraVisuals).
		engine::client::AuraFXSystem m_auraFx{};
		/// Réticule de ciblage au sol sous l'ennemi sélectionné : deux cercles
		/// clairs + secteur de vision 120° foncé tournant avec le yaw répliqué.
		/// Decal différé persistant (remplace le rendu provisoire ImGui v12).
		engine::client::TargetReticleSystem m_targetReticle{};
		/// Groupes SP1 — cadres de groupe (PV/mana/nom/chef) + ciblage allié.
		engine::client::PartyHudPresenter m_partyHud{};
		/// Groupes SP1 — allié sélectionné au clic sur un cadre (entityId ==
		/// clientId pour les joueurs, invariant ServerApp::HandleHello) ; 0 = soi.
		/// Consommé par les sorts SingleAlly de la barre d'action (SP3).
		uint64_t m_selectedAllyEntityId = 0;
		/// Métiers SP1 — binds : E = récolter le node à portée (priorité aux
		/// interactibles locaux), K = panneau d'artisanat.
		engine::client::HarvestCastBarPresenter m_harvestBar{};
		engine::client::CraftingUiPresenter m_craftingUi{};
		bool m_craftingVisible = false;
		engine::client::WindowOpenOrder<5> m_windowOpenOrder; ///< HUD-21 : 0 Personnage, 1 Atelier, 2 Journal, 3 Combat avancé, 4 partage du butin
		/// Validation v12 — compte à rebours (s) de l'indication « Hors de
		/// portee » sous le cadre cible. Armé quand T part alors que la cible
		/// est au-delà de la portée de mêlée : le serveur rejette ces attaques
		/// EN SILENCE (aucun message wire de rejet), sans cette indication le
		/// joueur ne comprend pas pourquoi « rien ne se passe ».
		float m_outOfRangeHintSec = 0.0f;
		/// Playtest du 17/12/2026 (soir) — raison d'une touche de technique sans effet (pas de cible,
		/// recharge, ressource, portée), affichée 1,5 s au-dessus de la barre d'action.
		/// Playtest du 17/12/2026 (soir) — invite d'interaction (« E : parler à Garde du guet »)
		/// affichée au-dessus de la barre d'action tant qu'une cible est à portée ; vide = aucune.
		/// Remplace les lignes « Près de … - appuyez sur E » qui inondaient le chat.
		std::string m_interactPromptText;
		std::string m_combatHintText;
		float m_combatHintSec = 0.0f;
		/// Affiche \p text au-dessus de la barre d'action pendant 1,5 s (remplace le message en cours).
		void ShowCombatHint(std::string text)
		{
			m_combatHintText = std::move(text);
			m_combatHintSec = 1.5f;
		}
		/// Validation v12 — combat à la souris. Le clic droit MAINTENU pilote
		/// la caméra (mouselook) : un « clic » droit = pression relâchée sans
		/// mouvement (≤ kRmbClickMaxDriftPx). On mémorise la position de la
		/// pression pour discriminer clic et drag au relâchement.
		float m_rmbPressMouseX = 0.0f;
		float m_rmbPressMouseY = 0.0f;
		bool m_rmbClickCandidate = false;
		/// Playtest 17/12/2026 — clic droit commencé sur une fenêtre d'interface : la caméra
		/// ne tourne pas tant que le bouton reste enfoncé (EngineUpdateGameplay).
		bool m_rmbLookBlockedByUi = false;
		/// Validation v12 — true tant que le clip de mort de l'avatar local est
		/// posé (évite de le rejouer chaque frame ; la SM locomotion est gelée
		/// pendant la mort et relancée sur Idle au respawn).
		bool m_avatarDeathClipPlaying = false;

		/// Validation v12 (wire v13) — marqueur monde d'un point de réapparition
		/// (lecture CLIENT du même `respawn/respawn_points.txt` que le serveur :
		/// label flottant + anneau au sol, pour rendre cimetières et auberges
		/// visibles sur la carte de démo). Y résolu par la heightmap au rendu.
		struct RespawnMarker
		{
			uint8_t destinationType = 0; ///< kRespawnDestination* (0 cimetière, 1 auberge).
			uint32_t zoneId = 0;
			float x = 0.0f;
			float z = 0.0f;
		};
		std::vector<RespawnMarker> m_respawnMarkers;

		/// v1.0.118 — zone d'ambiance locale d'une cellule (zone.json `world.ambiance_zones`,
		/// ex. fond sombre du gouffre de Thurvhal), en repère de RENDU : cylindre de centre
		/// (x, z), de rayon radiusM, entre floorY et topY (m). darkness 0 = jour inchangé,
		/// 1 = nuit noire (soleil, ambiant et plafond d'exposition atténués).
		struct AmbianceZone
		{
			uint32_t zoneId = 0;
			float x = 0.0f, z = 0.0f, radiusM = 0.0f;
			float floorY = 0.0f, topY = 0.0f;
			float darkness = 0.0f;
		};
		std::vector<AmbianceZone> m_ambianceZones;
		/// Playtest ORA-47 (22/12/2026) — zone d'ambiance à éteindre au pixel pour une caméra en
		/// (x, y, z) : celle qui la contient, sinon la plus proche de son bord à moins de 300 m ;
		/// nullptr sinon. Fonction pure de m_ambianceZones.
		const AmbianceZone* NearestAmbianceZone(float x, float y, float z) const;
		/// Assombrissement courant [0, 1] (lissé dans le temps), lu par la passe Lighting via
		/// le RenderState et par l'auto-exposition. Main thread.
		float m_ambianceDarkness = 0.0f;
		/// RND-09 (25/12/2026) — part de terre au bord du relief affiché [0, 1], lissée (LandShareAroundCamera).
		float m_landShare = 0.0f;
		float m_landShareTarget = 0.0f;   ///< dernière mesure (deux fois par seconde)
		double m_landShareTimerS = 0.0;   ///< temps restant avant la prochaine mesure (s)
		/// ORA-57 : adaptation de l'œil dans une salle close (plafond d'exposition). Main thread.
		engine::render::InteriorEyeAdaptation m_interiorEye;
		/// 06/12/2026 — vortex de portail chargés (cellules résidentes de la carte active).
		struct PortalVortex
		{
			uint32_t zoneId = 0;                     ///< cellule d'origine
			float x = 0.0f, groundY = 0.0f, z = 0.0f; ///< pied du vortex (repère de rendu, m)
			float yawRad = 0.0f;                     ///< orientation du disque (rad)
			float radius = 2.5f;                     ///< rayon du disque (m)
			uint8_t kind = 0;                        ///< 0 quête (bleu), 1 raid (violet), 2 voyage (vert, v1.0.149)
			std::vector<std::string> requiredQuests; ///< quêtes exigées (vide = toujours vif)
			/// v1.0.149 — factions toujours admises (arche de la Tour Carrée : vif pour elles).
			std::vector<std::string> freeFactions;
			/// 09/12/2026 — objet à deux états qui commande le passage (`requires_mechanism`) :
			/// tant qu'il est fermé, le vortex n'est ni dessiné ni éclairé. Vide = aucun.
			std::string requiredMechanism;
			/// Conditions lunaires (12/12/2026) — phases du cycle des portes (0..7) hors
			/// desquelles le vortex est terne (`lunar_phases`). Vide = toute phase.
			std::vector<uint8_t> lunarPhases;
			float glow = -1.0f;                      ///< éclat lissé [0, 1] ; < 0 = pas encore évalué
		};
		std::vector<PortalVortex> m_portalVortices;
		/// Playtest du 17/12/2026 (« toujours pas de fumée qui sort du trou ») — colonne de fumée
		/// animée (VortexPass, mode 2) à la place du décor « Oracle_Hole_Smoke » (tubes figés,
		/// invisibles en jeu). Repérée au placement du décor (PlaceScatterFile) ; repère de rendu.
		struct SmokeColumn
		{
			float x = 0.0f, baseY = 0.0f, z = 0.0f; ///< fond du puits (repère de rendu, m)
			/// Playtest NPK-06 (25/12/2026) : tourbillon de vent (sommet des Neuf Pics) au lieu de la
			/// fumée du puits ; décor posé à une échelle < 0,9, pied à \c baseY.
			bool wind = false;
		};
		std::vector<SmokeColumn> m_smokeColumns;
		/// Playtest ORA-40 (18/12/2026) : foyers des lumières de type « fire » (bûchers du camp de
		/// l'Oracle) : une flamme y est dessinée (VortexDraw mode 2 orangé) ; \c autoNight : la nuit seulement.
		/// Playtest LUM-01 (20/12/2026) : aussi les torches, braseros, feux de chaudron et lanternes
		/// des localités (types « torch_flame », « fire_small », « lantern ») : \c scale réduit la
		/// flamme (1 = bûcher de 2,4 m), son pied est à 40 % de sa hauteur sous la lumière.
		struct FireSpot
		{
			float x = 0.0f, y = 0.0f, z = 0.0f; ///< hauteur de la lumière (repère de rendu, m)
			bool autoNight = true;
			float scale = 1.0f;                 ///< taille de la flamme (1 = bûcher)
		};
		std::vector<FireSpot> m_fireSpots;
		/// CMB-11 — plat que le joueur en \p position peut cuire : feu allumé à moins de 3,5 m (bûcher,
		/// brasero ou feu de chaudron ; ni torche ni lanterne) et ingrédients dans le sac. nullptr sinon.
		const engine::crafting::RecipeInfo* CookableNearFire(const engine::math::Vec3& position) const;
		/// Ajoute à \p out les flammes des foyers proches de la caméra (bûchers jusqu'à 400 m,
		/// petites flammes moins loin), 96 au plus, les plus proches. Main thread.
		void AppendFireDraws(RenderState& out) const;
		/// Playtest PAN-01 (20/12/2026) — poteau indicateur aux flèches nommées (zone.json
		/// `world.signposts`) : pied du poteau (repère de rendu) et, par flèche, le texte affiché
		/// (« Lhumbrecht · 8,7 km ») et la direction (unitaire, XZ). Lu avec les lumières de cellule.
		struct SignpostLabel
		{
			float x = 0.0f, y = 0.0f, z = 0.0f;
			struct Arrow { std::string text; float dx = 1.0f, dz = 0.0f; };
			std::vector<Arrow> arrows;
		};
		std::vector<SignpostLabel> m_signposts;
		/// Dessine les noms des flèches des poteaux à moins de 14 m du personnage sur \p dl (liste
		/// d'arrière-plan ImGui), et « +XX PV » au-dessus du personnage après un soin (FX-01).
		/// \param ivw, ivh taille de la vue en pixels (même espace que WorldToScreenPx).
		/// \param hidden panneau ou menu ouvert : rien n'est dessiné (le soin reçu est quand même relevé).
		/// Main thread, dans la frame ImGui du jeu.
		void RenderSignpostAndHealLabelsImGui(engine::RenderState& out, int ivw, int ivh, ImDrawList* dl, bool hidden);
		/// Playtest FX-01 (20/12/2026) — soin reçu (potion) : début de l'effet (s, horloge
		/// EngineNowSec ; < 0 = aucun) et PV rendus, pour le halo vert et « +XX PV ».
		float m_healFxStartSec = -1.0f;
		/// Playtest FX-04 (22/12/2026) — durée du halo de soin et de sa lueur verte (s).
		static constexpr float kHealFxDurationS = 2.0f;
		uint32_t m_healFxAmount = 0;
		uint32_t m_healFxSerialSeen = 0;
		/// Playtest QST-14 (20/12/2026 soir, « aucun message à la remise d'une quête ») : écrit
		/// « Quête terminée : <titre> (+XX XP · +YY pb) » dans le chat quand une quête vue en cours
		/// ou prête à rendre passe à « terminée ». Une quête vue pour la première fois déjà
		/// terminée (synchro de connexion) n'écrit rien. Main thread, chaque frame de jeu.
		void UpdateQuestCompletionChat();
		std::unordered_map<std::string, uint8_t> m_questStatusSeen;
		/// Playtest CTL-09 (20/12/2026 soir) — le chat avait le clavier à la frame précédente ;
		/// instant (EngineNowSec, < 0 = jamais) où il l'a perdu : un Échap dans les 0,5 s qui
		/// suivent n'ouvre pas le menu Pause.
		bool m_chatFocusLastFrame = false;
		float m_chatFocusLostSec = -1.0f;
		/// Ajoute à \p out le halo vert qui monte autour du personnage après un soin (≈ 1,2 s).
		void AppendHealFxDraws(RenderState& out) const;
		/// Ajoute à \p out les couches de fumée des colonnes à moins de 400 m de la caméra
		/// (VortexDraw mode 2, tournées vers la caméra). Main thread.
		void AppendSmokeColumnDraws(RenderState& out) const;
		/// Playtest du 18/12/2026 — vrai si le curseur est sur la mini-carte (disque, glissière de
		/// zoom et son libellé) alors qu'elle est affichée (en jeu, groupe carte non masqué).
		/// La souris lui est alors réservée : molette et clic règlent le zoom, sans frapper,
		/// cibler ni zoomer la caméra.
		bool IsMouseOverMinimap() const;
		/// Espace écran du radar (taille de vue et souris) : celui d'ImGui sous Windows (même
		/// espace que le rendu du radar), sinon framebuffer et souris fenêtre.
		void MinimapPointerSpace(float& viewW, float& viewH, float& mouseX, float& mouseY) const;

		/// Charge les marqueurs de réapparition depuis le fichier data partagé.
		/// Tolérant : fichier absent/ligne invalide = marqueurs vides + WARN
		/// (l'affichage est purement informatif, le serveur reste l'autorité).
		void LoadRespawnMarkers();
		/// Combat SP3 — cooldowns AFFICHÉS de la barre d'action (spellId → fin en
		/// secondes EngineNowSec) ; purement cosmétique, le serveur fait foi.
		std::unordered_map<std::string, float> m_spellCooldownUiUntilSec;
		/// Combat SP2 — visibilité du panneau combat avancé (touche J).
		bool m_advancedCombatVisible = false;
		/// Combat SP2 — throttle local d'envoi d'AttackRequest (le serveur reste
		/// l'autorité du cooldown réel ; ceci évite juste le spam réseau).
		float m_attackSendCooldownSec = 0.0f;
		engine::client::GameplayUdpClient m_gameplayUdp{};
		size_t m_uiObserverHandle = 0;
		bool m_pendingSellActive = false;
		uint32_t m_pendingSellVendorId = 0;
		uint32_t m_pendingSellItemId = 0;
		uint32_t m_pendingSellQty = 0;
		uint32_t m_pendingSellUnitGold = 0;
		std::string m_gameplayVendorTalkTarget;
		std::string m_gameplayAuctionTalkTarget;

		engine::core::Time m_time;
		engine::core::memory::FrameArena m_frameArena;
		engine::render::FpsCameraController m_fpsCameraController;
		/// Controleur camera 3eme personne post-EnterWorld (vue orbitale arriere).
		/// Utilise UNIQUEMENT in-game (post-auth, pas en mode --editor / --world-editor).
		engine::render::OrbitalCameraController m_orbitalCameraController;
		/// Anti-occlusion caméra — calcule par frame le fondu tramé des props
		/// occultant la vue caméra→joueur. Math pure, alimenté dans la boucle Update.
		engine::render::CameraOcclusionFade m_cameraOcclusionFade;
		engine::world::World m_world;
		engine::world::StreamingScheduler m_streamingScheduler;
		engine::world::StreamCache m_streamCache;
		engine::render::DeferredDestroyQueue m_deferredDestroyQueue;
		engine::render::GpuUploadQueue m_gpuUploadQueue;
		engine::render::StagingAllocator m_stagingAllocator;
		engine::world::ChunkBudgetStats m_chunkStats;
		engine::world::LodConfig m_lodConfig;
		engine::world::HlodRuntime m_hlodRuntime;
		engine::world::ProbeSet m_zoneProbes;
		engine::world::AtmosphereSettings m_zoneAtmosphere;
		std::vector<engine::world::ChunkDrawDecision> m_chunkDrawDecisions;

		std::array<RenderState, 2> m_renderStates{};
		std::atomic<uint32_t> m_renderReadIndex{ 0 };

		bool m_quitRequested = false;
		/// ETAPE5.1 — vrai quand le master a signalé la perte du shard (traité à la frame suivante).
		bool m_shardLostPending = false;
		/// ETAPE5.3 — la perte vient d'un arrêt ordonné du cluster (message « maintenance »).
		bool m_shardLostByShutdown = false;
		/// v1.0.146 — transfert vers un autre shard annoncé par le master (carte instanciée :
		/// entrée dans un exemplaire du shard d'instances, ou retour devant la porte). Traité à
		/// la frame suivante par ApplyShardTransfer.
		bool m_shardTransferPending = false;
		uint32_t m_shardTransferTargetShardId = 0;
		std::string m_shardTransferEndpoint;
		/// v1.0.146 — refait l'EnterWorld du personnage actif vers m_shardTransferTargetShardId
		/// (clé UDP neuve) puis rouvre la session de jeu sur m_shardTransferEndpoint. Main thread.
		void ApplyShardTransfer();
		/// \c true si la ligne de commande contient \c --world-editor (injecté par lcdlln_world_editor.exe uniquement).
		bool m_worldEditorExe = false;
		bool m_editorEnabled = false;
		/// Menu pause in-game ouvert : la touche Echap post-auth bascule cet etat
		/// (au lieu de quitter le client). Tant qu'il est actif, le menu ImGui est
		/// dessine au-dessus du monde et propose Quitter / Options / Deconnecter.
		bool m_inGamePauseMenuVisible = false;
		/// Mini-panel options in-game ouvert via le bouton Options du menu pause.
		/// Contient les controles essentiels (volume master, plein ecran, vsync,
		/// sensibilite souris) ; pas le full panel auth Options qui necessite un
		/// flux specifique (AuthScreenOptions). Releve des paliers d'un PR ulterieur.
		bool m_inGameOptionsPanelVisible = false;
		bool m_vsync = true;
		double m_fixedDt = 0.0;
		int m_width = 0;
		int m_height = 0;
		/// Count repeated VK_SUBOPTIMAL_KHR returns for the same client size.
		uint32_t m_suboptimalStreak = 0;
		int m_suboptimalWidth = 0;
		int m_suboptimalHeight = 0;
		/// M07.1: When true, TAA prev history is invalid (resize/FOV/teleport); next frame prev = curr.
		bool m_taaHistoryInvalid = true;
		/// M07.2: True after first TAA history init (both buffers filled); on reset we copy only to next.
		bool m_taaHistoryEverFilled = false;
	};
}
