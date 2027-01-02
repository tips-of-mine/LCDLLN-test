#pragma once
// ProfessionCatalog — métiers et recettes, version commune client / shard (17/12/2026).
//
// Lit deux fichiers de game/data/crafting :
//   - professions.json : nom, description, maîtres (archétypes de PNJ) et boutiques
//     (vendor_id) où le métier s'apprend ;
//   - recipes.json : les recettes (même fichier que CraftingSystem côté shard), avec le
//     nom affiché et les ingrédients.
//
// Le CLIENT s'en sert pour l'affichage (onglet Métiers, atelier, leçons de la boutique).
// Le SHARD s'en sert pour valider un apprentissage : métier connu du catalogue et maître
// proche. La fabrication reste validée par CraftingSystem (autorité serveur).
//
// Parsing : engine::core::Config (aplatit le JSON, ex. "professions[0].key"), comme
// ItemCatalog. Aucune dépendance supplémentaire.

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace engine::crafting
{
	/// CMB-11 (02/01/2027) — « métier » des recettes que tout le monde connaît (cuisson au feu) : sans
	/// maître, sans niveau, absentes de l'atelier. Proposées par le client près d'un feu allumé.
	inline constexpr std::string_view kCommonCookingKey = "cooking";

	/// Un métier du catalogue.
	struct ProfessionInfo
	{
		std::string key;         ///< jeton réseau et données (ex. "blacksmithing").
		std::string name;        ///< nom affiché (ex. « Forge »).
		std::string description; ///< phrase d'accroche affichée.
		std::string icon;        ///< emblème, chemin relatif au contenu ("" = pictogramme).
		std::vector<uint32_t> trainerArchetypes; ///< archétypes de PNJ qui enseignent le métier.
		std::vector<uint32_t> vendorIds;         ///< boutiques où la leçon est proposée.
	};

	/// Un ingrédient de recette.
	struct RecipeIngredientInfo
	{
		uint32_t itemId = 0;
		uint32_t quantity = 0;
	};

	/// Une recette, pour l'affichage.
	struct RecipeInfo
	{
		std::string id;
		std::string name; ///< nom affiché ; vide = nom de l'objet produit.
		std::string professionKey;
		uint32_t skillRequired = 1;
		uint32_t outputItemId = 0;
		uint32_t outputQuantity = 1;
		float craftTimeSec = 0.0f;
		std::vector<RecipeIngredientInfo> ingredients;
	};

	/// Distance maximale (m, plan XZ) entre le joueur et un maître pour apprendre un métier.
	/// Plus large que la portée d'interaction : le PNJ se déplace pendant la discussion.
	inline constexpr float kTrainerMaxDistanceMeters = 12.0f;

	/// Rang affiché pour un niveau de métier (paliers de CraftingSystem : 75, 150, 225, 300).
	/// \return « Apprenti », « Compagnon », « Expert », « Artisan » ou « Maître ».
	const char* ProfessionRankLabel(uint32_t skillLevel);

	/// Catalogue en lecture seule après chargement. Pas de verrou : charger au démarrage.
	class ProfessionCatalog final
	{
	public:
		/// Charge les métiers. \return false si le JSON est illisible ou sans métier valide.
		bool LoadProfessionsFromJson(const std::string& jsonText);
		/// Charge les recettes (triées par niveau requis). \return false si illisible ou vide.
		bool LoadRecipesFromJson(const std::string& jsonText);

		/// Métier de jeton \p key, ou nullptr.
		const ProfessionInfo* Find(std::string_view key) const;
		/// Tous les métiers, dans l'ordre du fichier.
		const std::vector<ProfessionInfo>& Professions() const { return m_professions; }
		/// Recettes d'un métier, par niveau requis croissant.
		std::vector<const RecipeInfo*> RecipesOf(std::string_view professionKey) const;
		/// Toutes les recettes.
		const std::vector<RecipeInfo>& Recipes() const { return m_recipes; }
		/// Métiers enseignés dans la boutique \p vendorId.
		std::vector<const ProfessionInfo*> TaughtAtVendor(uint32_t vendorId) const;
		/// Vrai si l'archétype de PNJ \p archetypeId enseigne \p key.
		bool IsTrainer(uint32_t archetypeId, std::string_view key) const;

	private:
		std::vector<ProfessionInfo> m_professions;
		std::vector<RecipeInfo> m_recipes;
	};
}
