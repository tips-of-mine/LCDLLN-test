#pragma once

// Rendu naturel (12/12/2026) — ambiance visuelle par biome et par carte.
//
// Chaque grand milieu a sa « lumière » propre, comme sur les photographies de référence
// du propriétaire : désert chaud et contrasté aux ombres bleutées, forêt aux ombres
// vertes et à l'air chargé (rais de lumière), marais délavé et brumeux, montagne à l'air
// pur, neige froide, côte aux eaux turquoise, Enfers rougeoyants, Lune froide et
// désaturée, intérieurs (donjons) resserrés par un vignettage.
//
// Le moteur choisit l'ambiance sous le joueur (carte résidente, puis biome du lore de la
// cellule), la fond vers la nouvelle en quelques secondes, l'atténue par temps de pluie,
// et l'envoie au tonemapping (étalonnage) et à la perspective aérienne (densité de brume).
//
// Module sans dépendance (testé par tests/VisualMoodTests.cpp) : la correspondance biome
// du lore -> ambiance est faite par l'appelant (Engine::UpdateVisualMood).

#include <cstdint>

namespace engine::render
{
	/// Ambiances visuelles reconnues.
	enum class MoodKind : uint8_t
	{
		Plain = 0, ///< plaine, prairie, zone inconnue (référence neutre)
		Forest,    ///< forêts
		Desert,    ///< déserts, steppes arides
		Mountain,  ///< montagnes rocheuses
		Snow,      ///< hautes montagnes enneigées
		Swamp,     ///< marais
		Coast,     ///< côtes et littoral
		Hell,      ///< carte « Les Enfers »
		Moon,      ///< carte « La Lune »
		Interior,  ///< cartes instanciées (donjons, raids)
		Count
	};

	/// Réglages d'étalonnage d'une ambiance. Valeurs neutres = rendu inchangé.
	struct MoodGrade
	{
		float filter[3]        = { 1.0f, 1.0f, 1.0f }; ///< balance des blancs (multiplicateur RVB linéaire)
		float saturation       = 1.0f;                 ///< 1 = neutre, < 1 délavé, > 1 vif
		float contrast         = 1.0f;                 ///< contraste en espace log autour du gris moyen (1 = neutre)
		float shadowTint[3]    = { 1.0f, 1.0f, 1.0f }; ///< teinte des ombres (virage partiel)
		float shadowTintAmount = 0.0f;                 ///< force du virage des ombres [0, 1]
		float vignette         = 0.0f;                 ///< assombrissement des bords [0, 1]
		float aerialScale      = 1.0f;                 ///< multiplicateur de la densité de brume lointaine
	};

	/// Réglages de référence d'une ambiance (table documentée dans VisualMood.cpp).
	MoodGrade MoodGradeFor(MoodKind kind);

	/// Interpolation linéaire composante par composante (t borné à [0, 1]).
	MoodGrade LerpMood(const MoodGrade& a, const MoodGrade& b, float t);

	/// Ambiance atténuée vers le neutre : \p strength = 0 neutre, 1 pleine, > 1 accentuée
	/// (borné à 2).
	MoodGrade ScaleMood(const MoodGrade& m, float strength);

	/// Effet de la pluie (\p rain01 = intensité [0, 1]) : couleurs délavées, lumière plus
	/// froide, contraste adouci, air plus chargé.
	MoodGrade ApplyRain(const MoodGrade& m, float rain01);

	/// METEO.2 — effet de la neige (\p snow01 : neige qui tombe ou au sol) : lumière froide, plus
	/// de jaune du soleil ; et de l'orage (\p storm01, \p day01 = part de jour) : image
	/// franchement plus sombre de jour, sans boucher la nuit.
	MoodGrade ApplySnow(const MoodGrade& m, float snow01);
	MoodGrade ApplyStorm(const MoodGrade& m, float storm01, float day01);

	/// Facteur de fondu d'une frame (approche exponentielle) : fraction du chemin restant
	/// parcourue en \p dt secondes pour une constante de temps \p tauSeconds.
	/// \return [0, 1] ; 1 si tauSeconds <= 0 (bascule immédiate).
	float MoodBlendFactor(float dt, float tauSeconds);

	/// Nom court (journal, diagnostic).
	const char* MoodName(MoodKind kind);
}
