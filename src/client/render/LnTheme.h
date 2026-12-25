#pragma once

#include <array>
#include <string_view>
#include <vector>

namespace LnTheme
{
	/// Couleur RGBA 0–1, sans dépendance Dear ImGui (utilisable partout).
	struct Rgba
	{
		float r;
		float g;
		float b;
		float a;
	};

	/// Palette complète d'un thème : les 12 rôles de couleur de l'UI.
	struct Palette
	{
		Rgba primary;
		Rgba secondary;
		Rgba accent;
		Rgba background;
		Rgba surface;
		Rgba panel;
		Rgba text;
		Rgba muted;
		Rgba border;
		Rgba success;
		Rgba warning;
		Rgba errorCol;
	};

	namespace detail
	{
		// --- Définition des thèmes (data-driven : ajouter un thème = +1 entrée). ---

		// or_royal : palette historique (dérivée de colors_and_type.css — spec auth).
		inline constexpr Palette kOrRoyal{
			/*primary   */ {0.290f, 0.482f, 0.722f, 1.f}, // #4A7BB8
			/*secondary */ {0.361f, 0.420f, 0.549f, 1.f}, // #5C6B8C
			/*accent    */ {0.910f, 0.773f, 0.431f, 1.f}, // #E8C56E
			/*background */ {0.039f, 0.051f, 0.071f, 1.f}, // #0A0D12
			/*surface   */ {0.071f, 0.094f, 0.133f, 1.f}, // #121822
			/*panel     */ {0.078f, 0.110f, 0.157f, 1.f}, // #141C28
			/*text      */ {0.949f, 0.957f, 0.973f, 1.f}, // #F2F4F8
			/*muted     */ {0.608f, 0.659f, 0.722f, 1.f}, // #9BA8B8
			/*border    */ {0.239f, 0.310f, 0.400f, 1.f}, // #3D4F66
			/*success   */ {0.373f, 0.722f, 0.431f, 1.f}, // #5FB86E
			/*warning   */ {0.910f, 0.647f, 0.361f, 1.f}, // #E8A55C
			/*errorCol  */ {0.769f, 0.251f, 0.251f, 1.f}, // #C44040
		};

		// sylve_emeraude : ambiance nature/elfique. Accent vert-or pâle, surfaces
		// vert-gris sombre. text/muted restent lisibles ; success/warning/errorCol
		// conservés sémantiquement (le danger reste un rouge distinct de l'accent).
		inline constexpr Palette kSylveEmeraude{
			/*primary   */ {0.180f, 0.431f, 0.310f, 1.f}, // #2E6E4F
			/*secondary */ {0.290f, 0.420f, 0.341f, 1.f}, // #4A6B57
			/*accent    */ {0.796f, 0.851f, 0.561f, 1.f}, // #CBD98F
			/*background */ {0.031f, 0.067f, 0.047f, 1.f}, // #08110C
			/*surface   */ {0.067f, 0.110f, 0.086f, 1.f}, // #111C16
			/*panel     */ {0.086f, 0.141f, 0.106f, 1.f}, // #16241B
			/*text      */ {0.937f, 0.957f, 0.925f, 1.f}, // #EFF4EC
			/*muted     */ {0.576f, 0.659f, 0.608f, 1.f}, // #93A89B
			/*border    */ {0.239f, 0.373f, 0.286f, 1.f}, // #3D5F49
			/*success   */ {0.373f, 0.722f, 0.431f, 1.f}, // #5FB86E
			/*warning   */ {0.910f, 0.647f, 0.361f, 1.f}, // #E8A55C
			/*errorCol  */ {0.769f, 0.251f, 0.251f, 1.f}, // #C44040
		};

		// --- Thèmes de race (auth screen, sélecteur de race).
		// Dérivation depuis la primary (p) de chaque race :
		//   background = p × 0.10 ; surface = p × 0.16 ; panel = p × 0.20
		//   secondary  = p + (1-p) × 0.30  (éclaircissement vers blanc)
		//   border     = p × 0.70
		// text / muted / success / warning / errorCol : copies de kOrRoyal
		// (lisibilité + sémantique danger conservée quel que soit le thème de race).

		// kRaceHumains : primary #4A6FA5, accent #C0C8D0.
		inline constexpr Palette kRaceHumains{
			/*primary   */ {0.290f, 0.435f, 0.647f, 1.f}, // #4A6FA5
			/*secondary */ {0.503f, 0.605f, 0.753f, 1.f}, // +30% vers blanc
			/*accent    */ {0.753f, 0.784f, 0.816f, 1.f}, // #C0C8D0
			/*background */ {0.029f, 0.044f, 0.065f, 1.f}, // primary × 0.10
			/*surface   */ {0.046f, 0.070f, 0.104f, 1.f}, // primary × 0.16
			/*panel     */ {0.058f, 0.087f, 0.129f, 1.f}, // primary × 0.20
			/*text      */ {0.949f, 0.957f, 0.973f, 1.f}, // = kOrRoyal
			/*muted     */ {0.608f, 0.659f, 0.722f, 1.f}, // = kOrRoyal
			/*border    */ {0.203f, 0.305f, 0.453f, 1.f}, // primary × 0.70
			/*success   */ {0.373f, 0.722f, 0.431f, 1.f}, // = kOrRoyal
			/*warning   */ {0.910f, 0.647f, 0.361f, 1.f}, // = kOrRoyal
			/*errorCol  */ {0.769f, 0.251f, 0.251f, 1.f}, // = kOrRoyal
		};

		// kRaceOrkhs : primary #5A6B3B, accent #D8CFA8.
		inline constexpr Palette kRaceOrkhs{
			/*primary   */ {0.353f, 0.420f, 0.231f, 1.f}, // #5A6B3B
			/*secondary */ {0.547f, 0.594f, 0.462f, 1.f}, // +30% vers blanc
			/*accent    */ {0.847f, 0.812f, 0.659f, 1.f}, // #D8CFA8
			/*background */ {0.035f, 0.042f, 0.023f, 1.f}, // primary × 0.10
			/*surface   */ {0.056f, 0.067f, 0.037f, 1.f}, // primary × 0.16
			/*panel     */ {0.071f, 0.084f, 0.046f, 1.f}, // primary × 0.20
			/*text      */ {0.949f, 0.957f, 0.973f, 1.f}, // = kOrRoyal
			/*muted     */ {0.608f, 0.659f, 0.722f, 1.f}, // = kOrRoyal
			/*border    */ {0.247f, 0.294f, 0.162f, 1.f}, // primary × 0.70
			/*success   */ {0.373f, 0.722f, 0.431f, 1.f}, // = kOrRoyal
			/*warning   */ {0.910f, 0.647f, 0.361f, 1.f}, // = kOrRoyal
			/*errorCol  */ {0.769f, 0.251f, 0.251f, 1.f}, // = kOrRoyal
		};

		// kRaceDemons : primary #8B1A1A, accent #FF5722.
		inline constexpr Palette kRaceDemons{
			/*primary   */ {0.545f, 0.102f, 0.102f, 1.f}, // #8B1A1A
			/*secondary */ {0.682f, 0.371f, 0.371f, 1.f}, // +30% vers blanc
			/*accent    */ {1.000f, 0.341f, 0.133f, 1.f}, // #FF5722
			/*background */ {0.055f, 0.010f, 0.010f, 1.f}, // primary × 0.10
			/*surface   */ {0.087f, 0.016f, 0.016f, 1.f}, // primary × 0.16
			/*panel     */ {0.109f, 0.020f, 0.020f, 1.f}, // primary × 0.20
			/*text      */ {0.949f, 0.957f, 0.973f, 1.f}, // = kOrRoyal
			/*muted     */ {0.608f, 0.659f, 0.722f, 1.f}, // = kOrRoyal
			/*border    */ {0.382f, 0.071f, 0.071f, 1.f}, // primary × 0.70
			/*success   */ {0.373f, 0.722f, 0.431f, 1.f}, // = kOrRoyal
			/*warning   */ {0.910f, 0.647f, 0.361f, 1.f}, // = kOrRoyal
			/*errorCol  */ {0.769f, 0.251f, 0.251f, 1.f}, // = kOrRoyal
		};

		// kRaceNains : primary #8C5A2B, accent #D4A017.
		inline constexpr Palette kRaceNains{
			/*primary   */ {0.549f, 0.353f, 0.169f, 1.f}, // #8C5A2B
			/*secondary */ {0.684f, 0.547f, 0.418f, 1.f}, // +30% vers blanc
			/*accent    */ {0.831f, 0.627f, 0.090f, 1.f}, // #D4A017
			/*background */ {0.055f, 0.035f, 0.017f, 1.f}, // primary × 0.10
			/*surface   */ {0.088f, 0.056f, 0.027f, 1.f}, // primary × 0.16
			/*panel     */ {0.110f, 0.071f, 0.034f, 1.f}, // primary × 0.20
			/*text      */ {0.949f, 0.957f, 0.973f, 1.f}, // = kOrRoyal
			/*muted     */ {0.608f, 0.659f, 0.722f, 1.f}, // = kOrRoyal
			/*border    */ {0.384f, 0.247f, 0.118f, 1.f}, // primary × 0.70
			/*success   */ {0.373f, 0.722f, 0.431f, 1.f}, // = kOrRoyal
			/*warning   */ {0.910f, 0.647f, 0.361f, 1.f}, // = kOrRoyal
			/*errorCol  */ {0.769f, 0.251f, 0.251f, 1.f}, // = kOrRoyal
		};

		// kRaceElfes : primary #5E4B8B, accent #C9BCE0.
		inline constexpr Palette kRaceElfes{
			/*primary   */ {0.369f, 0.294f, 0.545f, 1.f}, // #5E4B8B
			/*secondary */ {0.558f, 0.506f, 0.682f, 1.f}, // +30% vers blanc
			/*accent    */ {0.788f, 0.737f, 0.878f, 1.f}, // #C9BCE0
			/*background */ {0.037f, 0.029f, 0.055f, 1.f}, // primary × 0.10
			/*surface   */ {0.059f, 0.047f, 0.087f, 1.f}, // primary × 0.16
			/*panel     */ {0.074f, 0.059f, 0.109f, 1.f}, // primary × 0.20
			/*text      */ {0.949f, 0.957f, 0.973f, 1.f}, // = kOrRoyal
			/*muted     */ {0.608f, 0.659f, 0.722f, 1.f}, // = kOrRoyal
			/*border    */ {0.258f, 0.206f, 0.382f, 1.f}, // primary × 0.70
			/*success   */ {0.373f, 0.722f, 0.431f, 1.f}, // = kOrRoyal
			/*warning   */ {0.910f, 0.647f, 0.361f, 1.f}, // = kOrRoyal
			/*errorCol  */ {0.769f, 0.251f, 0.251f, 1.f}, // = kOrRoyal
		};

		/// Une entrée du registre : nom interne (clé config) + palette.
		struct Entry
		{
			std::string_view name;
			Palette palette;
		};

		/// Registre ordonné des thèmes disponibles (ordre d'affichage UI).
		inline const std::array<Entry, 7>& Registry()
		{
			static const std::array<Entry, 7> kRegistry{{
				{"or_royal", kOrRoyal},
				{"sylve_emeraude", kSylveEmeraude},
				{"humains", kRaceHumains},
				{"orkhs", kRaceOrkhs},
				{"demons", kRaceDemons},
				{"nains", kRaceNains},
				{"elfes", kRaceElfes},
			}};
			return kRegistry;
		}

		/// État du thème actif : copie MUTÉE EN PLACE par SetActive. Les alias
		/// kXxx référencent les membres de CETTE instance ; muter en place (et non
		/// rebinder) garde les références valides et à jour. Initialisé via Meyers
		/// singleton, donc construit avant tout usage (pas de SIOF : tous les call
		/// sites lisent à l'exécution, jamais en initialisation statique).
		inline Palette& ActiveStorage()
		{
			static Palette s = kOrRoyal;
			return s;
		}

		/// Nom du thème actif (string_view vers un littéral du registre).
		inline std::string_view& ActiveNameStorage()
		{
			static std::string_view n = "or_royal";
			return n;
		}
	} // namespace detail

	/// Palette du thème actuellement actif (jamais nulle ; défaut or_royal).
	inline const Palette& Active()
	{
		return detail::ActiveStorage();
	}

	/// Nom interne du thème actif (ex. "or_royal") — pour persistance et UI.
	inline std::string_view ActiveName()
	{
		return detail::ActiveNameStorage();
	}

	/// Noms des thèmes disponibles, dans l'ordre d'affichage.
	inline std::vector<std::string_view> Names()
	{
		std::vector<std::string_view> out;
		out.reserve(detail::Registry().size());
		for (const auto& e : detail::Registry())
		{
			out.push_back(e.name);
		}
		return out;
	}

	/// Bascule le thème actif. Renvoie false (et ne change rien) si name inconnu.
	/// Effet de bord : recolore tout l'UI à la frame suivante (via les alias kXxx).
	inline bool SetActive(std::string_view name)
	{
		for (const auto& e : detail::Registry())
		{
			if (e.name == name)
			{
				detail::ActiveStorage() = e.palette; // copie EN PLACE -> alias suivent
				detail::ActiveNameStorage() = e.name;
				return true;
			}
		}
		return false;
	}

	// --- Alias de compatibilité : références VIVANTES vers le thème actif. ---
	// Conservent la syntaxe LnTheme::kAccent sur ~249 call sites existants, mais
	// reflètent désormais le thème courant (références vers les membres de
	// ActiveStorage(), muté en place par SetActive). Aucune édition de call site.
	inline const Rgba& kPrimary = detail::ActiveStorage().primary;
	inline const Rgba& kSecondary = detail::ActiveStorage().secondary;
	inline const Rgba& kAccent = detail::ActiveStorage().accent;
	inline const Rgba& kBackground = detail::ActiveStorage().background;
	inline const Rgba& kSurface = detail::ActiveStorage().surface;
	inline const Rgba& kPanel = detail::ActiveStorage().panel;
	inline const Rgba& kText = detail::ActiveStorage().text;
	inline const Rgba& kMuted = detail::ActiveStorage().muted;
	inline const Rgba& kBorder = detail::ActiveStorage().border;
	inline const Rgba& kSuccess = detail::ActiveStorage().success;
	inline const Rgba& kWarning = detail::ActiveStorage().warning;
	inline const Rgba& kErrorCol = detail::ActiveStorage().errorCol;

	/// Fond de panneau semi-transparent dérivé du panel du thème actif.
	inline Rgba PanelBg(float alpha = 0.72f)
	{
		const Palette& p = Active();
		return Rgba{p.panel.r, p.panel.g, p.panel.b, alpha};
	}

	/// Variante atténuée de l'accent du thème actif (overlays de survol).
	inline Rgba AccentDim(float alpha = 0.10f)
	{
		const Palette& p = Active();
		return Rgba{p.accent.r, p.accent.g, p.accent.b, alpha};
	}

	/// Couleur de bordure « active » : l'accent du thème courant.
	inline Rgba BorderActive()
	{
		return Active().accent;
	}

	/// Fond plein écran de référence : le `background` du thème PAR DÉFAUT
	/// (or_royal), INVARIANT au thème actif. L'écran d'auth l'utilise pour son
	/// fond plein écran afin qu'il reste « comme à l'origine » quel que soit le
	/// thème sélectionné ; seuls les panneaux (PanelBg / kSurface / kAccent…)
	/// suivent le thème de race. Demande utilisateur : changer de thème ne doit
	/// recolorer que les fenêtres, pas le fond.
	inline const Rgba& AuthBackdrop()
	{
		return detail::kOrRoyal.background;
	}
	/// Palette « parchemin et cadre or » (maquette validée le 11/12/2026, FIX.22) : fenêtres de
	/// dialogue PNJ, journal et suivi des quêtes, guidage du radar. Fixe, indépendante du thème
	/// choisi par le joueur (c'est l'habillage d'un objet du monde, pas un réglage d'interface).
	namespace Parchment
	{
		inline constexpr Rgba kBg        {0.925f, 0.878f, 0.769f, 0.98f}; ///< fond parchemin
		inline constexpr Rgba kGold      {0.659f, 0.510f, 0.227f, 1.f};   ///< cadre, filets, pastilles
		inline constexpr Rgba kInk       {0.227f, 0.165f, 0.090f, 1.f};   ///< texte principal
		inline constexpr Rgba kInkSoft   {0.330f, 0.255f, 0.150f, 1.f};   ///< didascalies, libellés (HUD-24, 25/12/2026 : contraste 8:1 sur kBg, 5:1 avant)
		inline constexpr Rgba kRow       {0.953f, 0.914f, 0.824f, 1.f};   ///< ligne de choix
		inline constexpr Rgba kRowHover  {0.937f, 0.878f, 0.741f, 1.f};   ///< ligne survolée
		inline constexpr Rgba kRowActive {0.902f, 0.827f, 0.651f, 1.f};   ///< ligne sélectionnée
		inline constexpr Rgba kQuestNew  {0.722f, 0.537f, 0.173f, 1.f};   ///< « ! » nouvelle quête / objectif en cours
		inline constexpr Rgba kQuestDone {0.247f, 0.420f, 0.200f, 1.f};   ///< « ? » à rendre, objectif atteint
		inline constexpr Rgba kQuestKill {0.847f, 0.290f, 0.235f, 1.f};   ///< créature à abattre
		inline constexpr Rgba kLocked    {0.435f, 0.396f, 0.325f, 1.f};   ///< conditions non remplies (HUD-24 : 4,5:1 sur kBg)
		inline constexpr Rgba kDanger    {0.541f, 0.227f, 0.141f, 1.f};   ///< abandon de quête
		inline constexpr Rgba kBannerBg  {0.875f, 0.906f, 0.788f, 1.f};   ///< bandeau de confirmation
		inline constexpr Rgba kBannerInk {0.184f, 0.290f, 0.110f, 1.f};
		inline constexpr Rgba kMarkInk   {1.0f, 0.97f, 0.9f, 1.f};        ///< lettre dans une pastille

		/// Playtest HUD-10 (25/12/2026) — rôles du thème en version parchemin, pour l'écran Options
		/// ouvert en jeu (même écran que celui de la connexion, qui garde le thème choisi).
		inline constexpr Palette kPalette{
			/*primary   */ kRowActive, /*secondary */ kRow, /*accent    */ {0.478f, 0.310f, 0.086f, 1.f},
			/*background */ kBg, /*surface   */ kRow, /*panel     */ kRowHover,
			/*text      */ kInk, /*muted     */ kInkSoft, /*border    */ kGold,
			/*success   */ kQuestDone, /*warning   */ {0.545f, 0.310f, 0.040f, 1.f}, /*errorCol  */ kDanger};
	}

	/// Remplace le thème actif le temps d'une portée (les alias kXxx suivent), puis le rétablit.
	class ScopedPalette final
	{
	public:
		explicit ScopedPalette(const Palette& palette) : m_saved(detail::ActiveStorage()) { detail::ActiveStorage() = palette; }
		~ScopedPalette() { detail::ActiveStorage() = m_saved; }
		ScopedPalette(const ScopedPalette&) = delete;
		ScopedPalette& operator=(const ScopedPalette&) = delete;

	private:
		Palette m_saved;
	};

} // namespace LnTheme
