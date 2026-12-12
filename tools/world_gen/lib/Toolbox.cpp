// tools/world_gen — boîte à outils de construction de carte (cf. Toolbox.h et
// docs/world/BOITE_A_OUTILS.md).

#include "Toolbox.h"

#include <zone_builder/JsonDocument.h>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <limits>
#include <mutex>
#include <sstream>
#include <unordered_map>

namespace tools::world_gen::toolbox
{
	namespace
	{
		constexpr double kPi = 3.14159265358979323846;

		// --- Module d'escalier (Stairs_Exterior_Straight, mesuré sur le mesh et repris de
		//     collision/building_pieces.json) : 5 contremarches, la montée va vers -Z local.
		const char* const kStairMesh = "Stairs_Exterior_Straight";
		constexpr double kStairBaseY = -0.2037;  ///< bas du module sous le pivot (m, échelle 1)
		constexpr double kStairTopY = 0.8184;    ///< dessus de la dernière marche (m, échelle 1)
		constexpr double kStairRise = kStairTopY - kStairBaseY; ///< dénivelé d'un module (m, échelle 1)
		constexpr double kStairFrontZ = 1.0007;  ///< bord avant de la première marche (+Z local, m)
		constexpr double kStairBackZ = 1.0772;   ///< bord arrière de la dernière marche (-Z local, m)
		constexpr double kStairRun = kStairFrontZ + kStairBackZ; ///< longueur d'un module (m, échelle 1)
		constexpr double kStairWidth = 1.8;      ///< largeur visible d'un module (m, échelle 1)
		constexpr int kStairRisers = 5;          ///< contremarches par module

		Vec2 Normalized(Vec2 v, Vec2 fallback)
		{
			const double len = std::hypot(v.x, v.z);
			if (len < 1e-9) return fallback;
			return { v.x / len, v.z / len };
		}

		/// Passage + vortex d'une entrée (quête ou raid selon \p kind).
		void PlaceEntrance(World& w, const EntranceSpec& spec, VortexDef::Kind kind)
		{
			PassageSpec p;
			p.id = spec.id; p.name = spec.name;
			p.from = spec.door; p.fromY = spec.doorY; p.radiusM = spec.radiusM;
			p.to = spec.arrival; p.toY = spec.arrivalY; p.toFacing = spec.arrivalFacing;
			p.requiredQuests = spec.requiredQuests; p.deniedMessage = spec.deniedMessage;
			p.toInstance = spec.toInstance;
			PlacePassage(w, p);
			PlaceVortex(w, spec.door, spec.doorY, spec.outward, kind, spec.requiredQuests, spec.radiusM);
		}

		// --- Catalogue. Ordre stable ; tout ajout se fait en fin de famille et se
		//     documente dans docs/world/BOITE_A_OUTILS.md (contrôlé par les tests).
		constexpr uint8_t S = kSolid;
		constexpr uint8_t SP = static_cast<uint8_t>(kSolid | kPiece);
		constexpr Interaction kNone = Interaction::None;
		const ToolDef kCatalog[] = {
			// id, famille, mesh, flags, distance, rayon collision, interaction, lumière, usage
			{ "chaise", "mobilier", "Chair_1", S, kCullNear, 0.0, Interaction::Seat, 0.0, "Assise simple : auberges, maisons, salles communes." },
			{ "chaise_gothique", "mobilier", "Chair_Gothic_1", S, kCullNear, 0.0, Interaction::Seat, 0.0, "Assise haute : temples, salles de conseil, palais." },
			{ "fauteuil", "mobilier", "Armchair_Carved_1", S, kCullNear, 0.0, Interaction::Seat, 0.0, "Assise de notable : bureaux, bibliotheques." },
			{ "tabouret", "mobilier", "Stool", S, kCullNear, 0.0, Interaction::Seat, 0.0, "Assise basse : ateliers, comptoirs, postes de garde." },
			{ "banc", "mobilier", "Bench", S, kCullNear, 0.0, Interaction::Seat, 0.0, "Assise a plusieurs : places, tables longues, salles d'attente." },
			{ "trone_bois", "mobilier", "Throne_Wood_1", S, kCullMedium, 0.0, Interaction::Seat, 0.0, "Siege de chef : un seul par lieu, face a l'entree." },
			{ "table", "mobilier", "Table_Large", S, kCullNear, 0.0, kNone, 0.0, "Table commune ; poser les assises a 0,9 m de son bord." },
			{ "table_nappe", "mobilier", "Table_Large_Cloth", S, kCullNear, 0.0, kNone, 0.0, "Table dressee : auberges, banquets." },
			{ "table_longue", "mobilier", "Table_Carved_Long_1", S, kCullNear, 0.0, kNone, 0.0, "Table de banquet ou de conseil." },
			{ "table_pierre", "mobilier", "Table_Stone_1", S, kCullMedium, 0.0, kNone, 0.0, "Table d'exterieur, d'autel ou de donjon." },
			{ "lit", "mobilier", "Bed_Twin1", S, kCullNear, 0.0, Interaction::Bed, 0.0, "Lit simple : chambres d'auberge, maisons." },
			{ "lit_paillasse", "mobilier", "Bed_Pallet_1", S, kCullNear, 0.0, Interaction::Bed, 0.0, "Couchage pauvre : casernes, geoles, camps." },
			{ "lit_baldaquin", "mobilier", "Bed_Canopy_1", S, kCullMedium, 0.0, Interaction::Bed, 0.0, "Lit de notable : palais, chambres de maitre." },
			{ "armoire", "mobilier", "Wardrobe_Painted_1", S, kCullNear, 0.0, kNone, 0.0, "Rangement haut, dos au mur." },
			{ "bibliotheque", "mobilier", "Bookcase_Tall_1", S, kCullNear, 0.0, kNone, 0.0, "Rayonnage de livres, dos au mur." },
			{ "coffre", "mobilier", "Chest_Wood", S, kCullNear, 0.0, Interaction::Container, 0.0, "Coffre : recompense de curiosite, jamais en plein passage." },
			{ "tonneau", "mobilier", "Barrel", S, kCullNear, 0.0, kNone, 0.0, "Remplissage de caves, quais, arriere-cours." },
			{ "caisse", "mobilier", "Crate_Wooden", S, kCullNear, 0.0, kNone, 0.0, "Remplissage d'entrepots et de quais ; empilable." },

			{ "fontaine", "eau", "Fountain_Basin_1", S, kCullMedium, 0.0, kNone, 0.0, "Repere de place : une par place, au centre ou sur un axe." },
			{ "abreuvoir", "eau", "Trough_Stone_1", S, kCullNear, 0.0, kNone, 0.0, "Pres des ecuries et des entrees de ville." },
			{ "puits", "eau", "Well_Stone_1", SP, kCullMedium, 0.0, kNone, 0.0, "Puits a margelle et toit : cour, place de village, salle basse de donjon." },

			{ "brasero_colonne", "lumiere", "Brazier_Column_1", S, kCullMedium, 0.0, kNone, 10.0, "Marque une entree ou un seuil important ; par paires." },
			{ "brasero_perche", "lumiere", "Brazier_Pole_1", S, kCullMedium, 0.0, kNone, 9.0, "Balise un chemin de nuit, tous les 15 a 25 m." },
			{ "torche_perche", "lumiere", "Torch_Pole_1", S, kCullMedium, 0.0, kNone, 7.0, "Balise legere : camps, sentiers, abords de donjon." },
			{ "lanterne", "lumiere", "Lantern_Globe_1", 0, kCullNear, 0.0, kNone, 6.0, "Lumiere d'interieur ou de porche." },
			{ "feu_de_camp", "lumiere", "Bonfire_Stack_1", S, kCullMedium, 0.0, kNone, 12.0, "Point de repit : camps, salles de repos avant un boss." },

			{ "rocher_1", "roche", "Rock_Medium_1", S, kCullMedium, 0.0, kNone, 0.0, "Rocher moyen ; varier lacet et echelle (0,7 a 1,6)." },
			{ "rocher_2", "roche", "Rock_Medium_2", S, kCullMedium, 0.0, kNone, 0.0, "Rocher moyen ; varier lacet et echelle (0,7 a 1,6)." },
			{ "rocher_3", "roche", "Rock_Medium_3", S, kCullMedium, 0.0, kNone, 0.0, "Rocher moyen ; varier lacet et echelle (0,7 a 1,6)." },
			{ "rocher_mousse_1", "roche", "Rock_Mossy_1", S, kCullMedium, 0.0, kNone, 0.0, "Rocher de foret ou de berge." },
			{ "rocher_mousse_2", "roche", "Rock_Mossy_2", S, kCullMedium, 0.0, kNone, 0.0, "Rocher de foret ou de berge." },
			{ "aiguille_roche", "roche", "Rock_Spire_1", S, kCullFar, 0.0, kNone, 0.0, "Repere visible de loin ; annonce un lieu." },
			{ "arche_roche", "roche", "Rock_Arch_1", S, kCullFar, 0.0, kNone, 0.0, "Porte naturelle : cadre une vue ou une entree." },
			{ "menhir", "roche", "Standing_Stone_1", S, kCullMedium, 0.0, kNone, 0.0, "Pierre dressee : balise d'un lieu ancien." },
			{ "stalagmite_1", "roche", "Stalagmite_1", S, kCullMedium, 0.0, kNone, 0.0, "Concretions de grotte ; varier lacet et echelle (0,6 a 1,5)." },
			{ "stalagmite_2", "roche", "Stalagmite_2", S, kCullMedium, 0.0, kNone, 0.0, "Concretions de grotte ; alterner avec stalagmite_1." },
			{ "colonne_grotte", "roche", "Stalagmite_Column_1", S, kCullMedium, 0.0, kNone, 0.0, "Colonne du sol au plafond d'une galerie de 4 m ; rythme une grotte." },
			{ "eboulis", "roche", "Rubble_Pile_1", S, kCullMedium, 0.0, kNone, 0.0, "Effondrement : condamne un passage ou raconte une ruine." },

			{ "cristal_amas_1", "cristal", "Oracle_Crystal_Cluster_1", S, kCullMedium, 0.0, kNone, 0.0, "Amas de cristal translucide ; collision automatique." },
			{ "cristal_amas_2", "cristal", "Oracle_Crystal_Cluster_2", S, kCullMedium, 0.0, kNone, 0.0, "Grand amas de cristal translucide ; collision automatique." },
			{ "cristal_dalle", "cristal", "Oracle_Crystal_Slab_1", S, kCullFar, 0.0, kNone, 0.0, "Lame de cristal dressee, visible de loin." },
			{ "cristal_eclat", "cristal", "Crystal_Shard_1", S, kCullNear, 0.0, kNone, 0.0, "Eclat de cristal isole (1,2 m) : detail de grotte, par petits groupes." },
			{ "cristal_amas_petit", "cristal", "Crystal_Cluster_Small_1", S, kCullMedium, 0.0, kNone, 0.0, "Petit amas de cristal (1,6 m) hors salle de l'Oracle." },
			{ "cristal_amas_moyen", "cristal", "Crystal_Cluster_Medium_1", S, kCullMedium, 0.0, kNone, 0.0, "Amas de cristal moyen (2,6 m) hors salle de l'Oracle." },

			{ "pilier_donjon", "donjon", "Dungeon_Pillar_1", S, kCullMedium, 0.0, kNone, 0.0, "Rythme une salle ; sert de couvert en combat." },
			{ "grille_donjon", "donjon", "Dungeon_Grate_1", S, kCullMedium, 0.0, kNone, 0.0, "Ferme une cellule ou un passage condamne." },
			{ "herse", "donjon", "Portcullis_1", S, kCullMedium, 0.0, kNone, 0.0, "Ferme un passage principal." },
			{ "cage", "donjon", "Cage_Large", S, kCullNear, 0.0, kNone, 0.0, "Recit par le decor : prisonniers, betes." },
			{ "ossements", "donjon", "Bones_Scatter_1", 0, kCullNear, 0.0, kNone, 0.0, "Recit par le decor : annonce un danger. Sans collision." },
			{ "chaine_crochet", "donjon", "Chain_Hook_1", 0, kCullNear, 0.0, kNone, 0.0, "Detail de geole ou de boucherie. Sans collision." },
			{ "levier", "donjon", "Lever_Floor_1", SP, kCullNear, 0.0, Interaction::Lever, 0.0, "Levier au sol : commande un objet lie (trappe, porte secrete, grille)." },
			{ "dalle_pression", "donjon", "Pressure_Plate_1", SP, kCullNear, 0.0, kNone, 0.0, "Dalle ronde marchable : declencheur au sol, dans l'axe d'un passage." },
			{ "pieux", "donjon", "Stake_Trap_1", S, kCullMedium, 0.0, kNone, 0.0, "Butte de pieux : interdit un recoin, borde une fosse. Infranchissable." },
			{ "cheval_de_frise", "donjon", "Cheval_De_Frise_1", SP, kCullMedium, 0.0, kNone, 0.0, "Barre un couloir de 3 m ou une breche. Infranchissable." },
			{ "trappe", "donjon", "Trapdoor_Floor_1", SP, kCullNear, 0.0, Interaction::Hatch, 0.0, "Trappe au sol, marchable fermee : acces a l'etage du dessous." },
			{ "grille_sol", "donjon", "Floor_Grate_1", SP, kCullNear, 0.0, kNone, 0.0, "Grille au sol marchable : egout, fosse, oubliette." },
			{ "treuil", "donjon", "Winch_1", SP, kCullNear, 0.0, kNone, 0.0, "Treuil : pres d'une herse, d'un puits de mine, d'un pont-levis." },
			{ "hache_oscillante", "donjon", "Pendulum_Axe_1", SP, kCullMedium, 0.0, kNone, 0.0, "Portique en travers d'un couloir de 3 m ; montants solides, passage libre dessous." },
			{ "coffre_verrouille", "donjon", "Chest_Locked_1", SP, kCullNear, 0.0, Interaction::Container, 0.0, "Coffre a butin : fin de salle, recoin garde, jamais en plein passage." },
			{ "porte_secrete", "donjon", "Door_Secret_1", SP, kCullMedium, 0.0, kNone, 0.0, "Pan de mur pivotant : a poser dans l'alignement d'un mur de meme appareil." },
			{ "autel_pierre", "donjon", "Altar_Stone_1", SP, kCullMedium, 0.0, kNone, 0.0, "Autel a degres et cierges : chapelle, crypte, temple." },
			{ "autel_sacrifice", "donjon", "Altar_Sacrifice_1", SP, kCullMedium, 0.0, kNone, 0.0, "Dalle a rigole et vasque : culte sombre, salle de boss." },
			{ "sarcophage", "donjon", "Sarcophagus_1", SP, kCullMedium, 0.0, kNone, 0.0, "Tombeau de pierre : crypte, par rangees ou en piece maitresse." },
			{ "cercueil", "donjon", "Coffin_Wood_1", SP, kCullNear, 0.0, kNone, 0.0, "Cercueil de bois : crypte pauvre, charnier, atelier de fossoyeur." },
			{ "stele_decompte", "donjon", "Tally_Stele_1", SP, kCullMedium, 0.0, kNone, 0.0, "Stele des objectifs : une par carte instanciee, pres de l'arrivee." },
			{ "piedestal", "donjon", "Pedestal_Stone_1", SP, kCullNear, 0.0, kNone, 0.0, "Socle de pierre : porte une statue, une orbe, un coffret." },
			{ "carcan", "donjon", "Stocks_1", SP, kCullMedium, 0.0, kNone, 0.0, "Carcan : place publique, cour de prison, entree de geole." },
			{ "poteau_flagellation", "donjon", "Whipping_Post_1", SP, kCullMedium, 0.0, kNone, 0.0, "Poteau a chaines : cour de caserne, salle de chatiment." },
			{ "bloc_attache", "donjon", "Shackle_Block_1", SP, kCullNear, 0.0, kNone, 0.0, "De de pierre et fers au sol : fond de cellule, cale de navire." },
			{ "boulet_forcat", "donjon", "Ball_Chain_1", 0, kCullNear, 0.0, kNone, 0.0, "Boulet et chaine au sol : detail de cellule. Sans collision." },
			{ "grille_cellule", "donjon", "Cell_Bars_1", SP, kCullMedium, 0.0, kNone, 0.0, "Panneau de barreaux de 2 m : en file pour fermer une geole." },
			{ "porte_cellule", "donjon", "Cell_Door_1", SP, kCullMedium, 0.0, kNone, 0.0, "Porte a barreaux : dans l'alignement des grilles de cellule." },
			{ "bat_flanc", "donjon", "Prison_Cot_1", SP, kCullNear, 0.0, Interaction::Bed, 0.0, "Couchette de prisonnier : une par cellule, contre un mur." },
			{ "litiere_paille", "donjon", "Straw_Pile_1", 0, kCullNear, 0.0, kNone, 0.0, "Paille au sol : cellule, ecurie, coin de dortoir. Sans collision." },
			{ "seau_geole", "donjon", "Bucket_Slop_1", SP, kCullNear, 0.0, kNone, 0.0, "Seau : coin de cellule, pres d'un puits." },
			{ "cage_gibet", "donjon", "Gibbet_Cage_1", SP, kCullFar, 0.0, kNone, 0.0, "Potence et cage a squelette : carrefour, entree de forteresse, cour." },
			{ "chevalet", "donjon", "Torture_Rack_1", SP, kCullMedium, 0.0, kNone, 0.0, "Chevalet : piece maitresse d'une salle de question." },
			{ "table_question", "donjon", "Torture_Table_1", SP, kCullMedium, 0.0, kNone, 0.0, "Table a sangles et outils : salle de question, laboratoire." },
			{ "vierge_fer", "donjon", "Iron_Maiden_1", SP, kCullMedium, 0.0, kNone, 0.0, "Vierge de fer entrouverte : contre un mur de salle de question." },
			{ "guillotine", "donjon", "Guillotine_1", SP, kCullFar, 0.0, kNone, 0.0, "Guillotine : place d'execution, cour de prison." },
			{ "billot", "donjon", "Execution_Block_1", SP, kCullMedium, 0.0, kNone, 0.0, "Billot, hache et panier : place d'execution, cour." },
			{ "roue_supplice", "donjon", "Breaking_Wheel_1", SP, kCullFar, 0.0, kNone, 0.0, "Roue en tete de mat : bord de route, place, rempart." },
			{ "brasero_bourreau", "donjon", "Brazier_Irons_1", SP, kCullMedium, 0.0, kNone, 0.0, "Brasero et fers a marquer : salle de question, forge de geole." },
			{ "tas_cranes", "donjon", "Skull_Pile_1", SP, kCullNear, 0.0, kNone, 0.0, "Tas de cranes : ossuaire, antre, pied d'autel sombre." },
			{ "squelette_gisant", "donjon", "Skeleton_Lying_1", 0, kCullNear, 0.0, kNone, 0.0, "Squelette au sol : cellule oubliee, couloir, piege. Sans collision." },
			{ "squelette_enchaine", "donjon", "Skeleton_Chained_1", SP, kCullMedium, 0.0, kNone, 0.0, "Pilier et squelette pendu aux fers : geole, oubliette." },
			{ "empale", "donjon", "Impaled_Skeleton_1", SP, kCullFar, 0.0, kNone, 0.0, "Pal et squelette : avertissement a l'entree d'un territoire." },
			{ "tetes_piques", "donjon", "Head_Pikes_1", SP, kCullFar, 0.0, kNone, 0.0, "Trois cranes sur piques : porte de camp, rempart, carrefour." },
			{ "corps_linceul", "donjon", "Corpse_Shroud_1", SP, kCullNear, 0.0, kNone, 0.0, "Corps cousu dans un drap : morgue, crypte, charnier. Marchable." },
			{ "bocaux_organes", "donjon", "Organ_Jars_1", SP, kCullNear, 0.0, kNone, 0.0, "Trois bocaux sur planchette : etagere, table de laboratoire." },
			// Lot C3 (10/12/2026) : rituel et magie.
			{ "cercle_rituel", "donjon", "Ritual_Circle_1", 0, kCullMedium, 0.0, kNone, 0.0, "Cercle grave de 4 m et ses cinq bougies : salle de rite, antre de mage. Marchable." },
			{ "pierre_runique", "donjon", "Rune_Stone_1", SP, kCullMedium, 0.0, kNone, 0.0, "Dalle dressee aux signes lumineux : seuil, carrefour de galeries, lieu ancien." },
			{ "obelisque_runique", "donjon", "Rune_Obelisk_1", SP, kCullFar, 0.0, kNone, 0.0, "Obelisque de 4 m a pointe de cristal : centre de salle haute, parvis." },
			{ "orbe_socle", "donjon", "Orb_Pedestal_1", SP, kCullMedium, 0.0, kNone, 0.0, "Orbe lumineuse sur colonne a griffes : cabinet de mage, salle d'enigme." },
			{ "pylone_cristal", "donjon", "Crystal_Pylon_1", SP, kCullMedium, 0.0, kNone, 0.0, "Pile maconnee portant un cristal : par paires ou en cercle autour d'un rite." },
			{ "lutrin_grimoire", "donjon", "Lectern_Grimoire_1", SP, kCullNear, 0.0, kNone, 0.0, "Lutrin et grand livre ouvert : bibliotheque, autel, laboratoire." },
			{ "chaudron", "donjon", "Cauldron_Witch_1", SP, kCullMedium, 0.0, kNone, 0.0, "Chaudron sur son feu : laboratoire, antre de sorciere, cuisine sombre." },
			{ "idole_pierre", "donjon", "Idol_Stone_1", SP, kCullMedium, 0.0, kNone, 0.0, "Figure assise a cornes, yeux de cristal : niche, fond de temple. Aucune figure du lore." },
			{ "coupe_offrandes", "donjon", "Offering_Bowl_1", SP, kCullNear, 0.0, kNone, 0.0, "Vasque d'offrandes sur pied : devant une idole, un autel." },
			{ "encensoir", "donjon", "Incense_Burner_1", SP, kCullNear, 0.0, kNone, 0.0, "Encensoir pendu a son trepied : temple, crypte, chambre de rite." },
			{ "totem_os", "donjon", "Bone_Totem_1", SP, kCullMedium, 0.0, kNone, 0.0, "Mat aux cranes et os lies : camp sauvage, antre, seuil interdit." },
			{ "bassin_divination", "donjon", "Scrying_Basin_1", SP, kCullMedium, 0.0, kNone, 0.0, "Bassin d'eau calme cercle de laiton : salle d'oracle, cabinet de mage." },
			{ "arche_runique", "donjon", "Rune_Arch_1", SP, kCullFar, 0.0, kNone, 0.0, "Arche de pierre gravee, passage libre de 2 m : seuil d'une salle de rite." },
			{ "bougies_sol", "donjon", "Candle_Cluster_1", 0, kCullNear, 0.0, kNone, 0.0, "Bougies fondues au sol : coin de rite, pied d'autel. Sans collision." },
			{ "crane_bougeoir", "donjon", "Skull_Candle_1", 0, kCullNear, 0.0, kNone, 0.0, "Crane coiffe d'une bougie : table, autel, rebord. Sans collision." },
			{ "coffret_reliquaire", "donjon", "Relic_Casket_1", SP, kCullNear, 0.0, kNone, 0.0, "Coffret d'or sur coussin et socle : tresor de chapelle, salle de relique." },
			{ "banniere_rite", "donjon", "Ritual_Banner_1", SP, kCullMedium, 0.0, kNone, 0.0, "Banniere rouge a motif neutre sur hampe : de part et d'autre d'un autel." },
			{ "rouleaux_sorts", "donjon", "Spell_Scrolls_1", 0, kCullNear, 0.0, kNone, 0.0, "Rouleaux epars au sol : cabinet fouille, bibliotheque. Sans collision." },
			{ "pierres_invocation", "donjon", "Summoning_Stones_1", SP, kCullMedium, 0.0, kNone, 0.0, "Cinq pierres levees en cercle de 3,6 m : lieu d'invocation ; on passe entre elles." },
			{ "brasero_froid", "donjon", "Magic_Brazier_1", SP, kCullMedium, 0.0, kNone, 0.0, "Coupe de pierre a flamme froide : allee de temple, salle de garde magique." },
			{ "table_astrale", "donjon", "Star_Table_1", SP, kCullMedium, 0.0, kNone, 0.0, "Table ronde a carte du ciel : observatoire, cabinet de mage." },
			{ "borne_garde", "donjon", "Ward_Stone_1", SP, kCullNear, 0.0, kNone, 0.0, "Borne a signe lumineux : en cercle pour delimiter un lieu protege." },
			{ "oratoire", "donjon", "Shrine_Stone_1", SP, kCullMedium, 0.0, kNone, 0.0, "Petit oratoire de pierre a fronton : bord de galerie, carrefour, cour." },
			// Lots C4 a C9 (10/12/2026) : nature de grotte, mural et suspendu, artisanat et alchimie,
			// guerre, aquatique, remplissage de sol. Objets suspendus et muraux : PlaceHanging, PlaceOnWall.
			{ "stalactite", "donjon", "Stalactite_1", 0, kCullMedium, 0.0, kNone, 0.0, "Concretion pendue a la voute : grottes, galeries naturelles. Suspendue (PlaceHanging)." },
			{ "rideau_stalactites", "donjon", "Stalactite_Cluster_1", 0, kCullMedium, 0.0, kNone, 0.0, "Rideau de stalactites sous 2,4 m de voute. Suspendu (PlaceHanging)." },
			{ "colonne_brisee", "donjon", "Cave_Column_Broken_1", SP, kCullMedium, 0.0, kNone, 0.0, "Souche de colonne de grotte et ses morceaux : salle naturelle, eboulement." },
			{ "rocher_moussu", "donjon", "Boulder_Moss_1", SP, kCullMedium, 0.0, kNone, 0.0, "Gros bloc coiffe de mousse : grotte humide, bord d'eau souterraine." },
			{ "champignon_geant", "donjon", "Mushroom_Giant_1", SP, kCullMedium, 0.0, kNone, 0.0, "Champignon de 2 m a pastilles lumineuses : grotte profonde ; on passe sous le chapeau." },
			{ "champignons_lumineux", "donjon", "Mushroom_Glow_Cluster_1", 0, kCullNear, 0.0, kNone, 0.0, "Touffe de petits champignons lumineux : balise douce d'un chemin de grotte. Sans collision." },
			{ "racines_pendantes", "donjon", "Roots_Hanging_1", 0, kCullMedium, 0.0, kNone, 0.0, "Racines qui percent la voute : galerie sous une foret. Suspendues (PlaceHanging)." },
			{ "vasque_grotte", "donjon", "Cave_Pool_1", 0, kCullMedium, 0.0, kNone, 0.0, "Flaque d'eau claire de 3 m dans son bourrelet de calcite. Marchable, sans collision." },
			{ "cocon_suspendu", "donjon", "Cocoon_Hanging_1", 0, kCullNear, 0.0, kNone, 0.0, "Proie emmaillotee pendue a la voute : antre d'araignees. Suspendu (PlaceHanging)." },
			{ "nid_geant", "donjon", "Nest_Giant_1", SP, kCullMedium, 0.0, kNone, 0.0, "Nid de 2,3 m et ses trois oeufs : aire de creature, corniche, fond de grotte." },
			{ "levier_mural", "donjon", "Wall_Lever_1", 0, kCullNear, 0.0, kNone, 0.0, "Levier de decor fixe au mur (non actionnable ; le levier actionnable est PlaceLever). Mural (PlaceOnWall)." },
			{ "poulie", "donjon", "Pulley_Hanging_1", 0, kCullNear, 0.0, kNone, 0.0, "Poulie et sa corde : au-dessus d'un puits, d'une trappe, d'un monte-charge. Suspendue (PlaceHanging)." },
			{ "anneau_mural", "donjon", "Wall_Ring_1", 0, kCullNear, 0.0, kNone, 0.0, "Anneau de fer scelle : geole, ecurie, quai. Mural (PlaceOnWall)." },
			{ "fers_muraux", "donjon", "Wall_Shackles_1", 0, kCullNear, 0.0, kNone, 0.0, "Deux chaines a bracelets : geole, salle de question. Muraux (PlaceOnWall)." },
			{ "torchere_murale", "donjon", "Wall_Torch_Bracket_1", 0, kCullNear, 0.0, kNone, 6.0, "Torche dans sa bague de fer, avec sa lumiere : couloirs, salles. Murale (PlaceOnWall)." },
			{ "banniere_murale", "donjon", "Wall_Banner_1", 0, kCullMedium, 0.0, kNone, 0.0, "Banniere rouge a losange neutre : salle de garde, temple. Murale (PlaceOnWall)." },
			{ "tapisserie", "donjon", "Wall_Tapestry_1", 0, kCullMedium, 0.0, kNone, 0.0, "Grande tapisserie a losanges : salle noble, chambre. Murale (PlaceOnWall)." },
			{ "panoplie", "donjon", "Wall_Shield_Arms_1", 0, kCullNear, 0.0, kNone, 0.0, "Bouclier et deux epees croisees : caserne, salle d'armes. Murale (PlaceOnWall)." },
			{ "chaine_pendante", "donjon", "Hanging_Chain_1", 0, kCullNear, 0.0, kNone, 0.0, "Chaine de 2,4 m a crochet : boucherie, geole, salle de question. Suspendue (PlaceHanging)." },
			{ "cage_suspendue", "donjon", "Hanging_Cage_1", 0, kCullMedium, 0.0, kNone, 0.0, "Cage ronde au bout de sa chaine : geole, repaire. Suspendue (PlaceHanging)." },
			{ "table_alchimie", "donjon", "Alchemy_Table_1", SP, kCullNear, 0.0, kNone, 0.0, "Table chargee de fioles et d'un rechaud : laboratoire, officine." },
			{ "mortier", "donjon", "Mortar_Pestle_1", SP, kCullNear, 0.0, kNone, 0.0, "Grand mortier de pierre et son pilon : laboratoire, herboristerie." },
			{ "etagere_fioles", "donjon", "Potion_Shelf_1", SP, kCullNear, 0.0, kNone, 0.0, "Meuble a quatre tablettes de fioles et de livres : contre un mur de laboratoire." },
			{ "sechoir_herbes", "donjon", "Herb_Rack_1", SP, kCullNear, 0.0, kNone, 0.0, "Bottes d'herbes pendues a secher : herboristerie, cuisine, laboratoire." },
			{ "athanor", "donjon", "Athanor_1", SP, kCullMedium, 0.0, kNone, 0.0, "Fourneau d'alchimiste en brique : piece maitresse d'un laboratoire." },
			{ "cuve_specimen", "donjon", "Specimen_Tank_1", SP, kCullMedium, 0.0, kNone, 0.0, "Cuve de verre a specimen : laboratoire interdit, cabinet de curiosites." },
			{ "meule", "donjon", "Grindstone_1", SP, kCullNear, 0.0, kNone, 0.0, "Meule a aiguiser sur chevalet : forge, caserne, atelier." },
			{ "soufflet", "donjon", "Bellows_1", SP, kCullNear, 0.0, kNone, 0.0, "Soufflet de forge sur chevalet : pres d'un foyer ou d'un athanor." },
			{ "creuset", "donjon", "Crucible_Stand_1", SP, kCullNear, 0.0, kNone, 0.0, "Creuset rougeoyant sur trepied : laboratoire, fonderie." },
			{ "caisse_reactifs", "donjon", "Reagent_Crate_1", SP, kCullNear, 0.0, kNone, 0.0, "Caisse ouverte de fioles et de sachets : reserve de laboratoire." },
			{ "alambic", "donjon", "Alembic_1", 0, kCullNear, 0.0, kNone, 0.0, "Alambic du kit : a poser sur une table de laboratoire. Sans collision." },
			{ "etabli", "donjon", "Workbench", S, kCullNear, 0.0, kNone, 0.0, "Etabli du kit : atelier, forge, caserne." },
			{ "enclume", "donjon", "Anvil", S, kCullNear, 0.0, kNone, 0.0, "Enclume du kit : forge, atelier d'armurier." },
			{ "ratelier_armes", "donjon", "Weapon_Rack_Floor_1", SP, kCullNear, 0.0, kNone, 0.0, "Ratelier garni de lances et d'epees : caserne, salle de garde." },
			{ "pile_boucliers", "donjon", "Shield_Stack_1", SP, kCullNear, 0.0, kNone, 0.0, "Boucliers ronds appuyes sur un chevalet : caserne, armurerie." },
			{ "baril_fleches", "donjon", "Arrow_Barrel_1", SP, kCullNear, 0.0, kNone, 0.0, "Tonnelet de fleches : rempart, pas de tir, caserne." },
			{ "cible_tir", "donjon", "Archery_Target_1", SP, kCullNear, 0.0, kNone, 0.0, "Cible de paille sur trepied : cour d'exercice." },
			{ "table_guerre", "donjon", "War_Table_1", SP, kCullNear, 0.0, kNone, 0.0, "Table de guerre a carte et pions : salle du commandement." },
			{ "etendard", "donjon", "War_Standard_1", SP, kCullMedium, 0.0, kNone, 0.0, "Haut etendard raye (motif neutre) : entree de camp, cour de caserne." },
			{ "faisceau_lances", "donjon", "Spear_Bundle_1", SP, kCullNear, 0.0, kNone, 0.0, "Gerbe de sept lances dressees : camp, poste de garde." },
			{ "porte_armure", "donjon", "ArmorStand_1", S, kCullNear, 0.0, kNone, 0.0, "Porte-armure du kit : armurerie, chambre d'officier." },
			{ "mannequin", "donjon", "Dummy", S, kCullNear, 0.0, kNone, 0.0, "Mannequin d'exercice du kit : cour d'entrainement." },
			{ "tambour_guerre", "donjon", "WarDrum_1", S, kCullMedium, 0.0, kNone, 0.0, "Tambour de guerre du kit : camp, place d'armes." },
			{ "baliste", "donjon", "Ballista_1", S, kCullMedium, 0.0, kNone, 0.0, "Baliste du kit (3,6 m) : rempart, camp de siege." },
			{ "mantelet", "donjon", "Mantlet_1", S, kCullMedium, 0.0, kNone, 0.0, "Mantelet de siege du kit : camp, abords d'un rempart." },
			{ "grille_egout", "donjon", "Sewer_Grate_1", 0, kCullNear, 0.0, kNone, 0.0, "Grille au ras du sol sur une eau noire : egouts, cours, geoles. Marchable, sans collision." },
			{ "bouche_evacuation", "donjon", "Drain_Pipe_1", 0, kCullNear, 0.0, kNone, 0.0, "Gueule de tuyau qui deverse un filet d'eau : egouts, citernes. Murale (PlaceOnWall, a 0 m du sol)." },
			{ "citerne", "donjon", "Cistern_1", SP, kCullMedium, 0.0, kNone, 0.0, "Grande cuve ronde pleine d'eau, a demi couverte : cave, cour de forteresse." },
			{ "vanne", "donjon", "Sluice_Gate_1", SP, kCullMedium, 0.0, kNone, 0.0, "Vanne de bois a volant : canal, egout, entree d'eau." },
			{ "barque_echouee", "donjon", "Rowboat_Wreck_1", SP, kCullMedium, 0.0, kNone, 0.0, "Barque eventree et sa rame : rive souterraine, greve." },
			{ "pieu_amarrage", "donjon", "Mooring_Post_1", SP, kCullNear, 0.0, kNone, 0.0, "Pieu a cordage et anneau : quai, ponton, rive." },
			{ "ancre", "donjon", "Anchor_1", SP, kCullMedium, 0.0, kNone, 0.0, "Grande ancre plantee debout : quai, epave, decor de port." },
			{ "corail", "donjon", "Coral_Cluster_1", SP, kCullNear, 0.0, kNone, 0.0, "Massif de corail rouge sur son rocher : grotte marine, fond noye." },
			{ "coquillage_geant", "donjon", "Shell_Giant_1", SP, kCullNear, 0.0, kNone, 0.0, "Benitier geant entrouvert sur sa perle : grotte marine, tresor." },
			{ "passerelle_planches", "donjon", "Plank_Bridge_1", SP, kCullMedium, 0.0, kNone, 0.0, "Passerelle de 3,2 m, marchable : par-dessus un canal, une faille, une eau basse." },
			{ "planches_brisees", "donjon", "Debris_Planks_1", 0, kCullNear, 0.0, kNone, 0.0, "Planches cassees en tas : remplissage de sol. Sans collision." },
			{ "poterie_brisee", "donjon", "Broken_Pottery_1", 0, kCullNear, 0.0, kNone, 0.0, "Fond de jarre et tessons : remplissage de sol. Sans collision." },
			{ "gravats", "donjon", "Rubble_Small_1", 0, kCullNear, 0.0, kNone, 0.0, "Pierres et eclats de maconnerie : pied de mur, salle effondree. Sans collision." },
			{ "tas_chiffons", "donjon", "Rags_Pile_1", 0, kCullNear, 0.0, kNone, 0.0, "Hardes entassees : geole, taudis, campement. Sans collision." },
			{ "caisse_eventree", "donjon", "Broken_Crate_1", SP, kCullNear, 0.0, kNone, 0.0, "Caisse defoncee et ses planches : reserve pillee, cave." },
			{ "tonneau_eventre", "donjon", "Broken_Barrel_1", SP, kCullNear, 0.0, kNone, 0.0, "Fut couche ouvert et ses douves : cave, taverne ravagee." },
			{ "poutre_tombee", "donjon", "Fallen_Beam_1", SP, kCullMedium, 0.0, kNone, 0.0, "Poutre calcinee tombee sur des gravats : ruine, salle incendiee." },
			{ "tas_chaines", "donjon", "Chain_Pile_1", 0, kCullNear, 0.0, kNone, 0.0, "Chaine lovee au sol : geole, quai, forge. Sans collision." },
			{ "tas_pieces", "donjon", "Coin_Pile", 0, kCullNear, 0.0, kNone, 0.0, "Petit tas de pieces du kit : sur une table, un coffre, un autel. Sans collision." },

			{ "escalier_module", "escalier", "Stairs_Exterior_Straight", SP, kCullFar, 0.0, kNone, 0.0, "Module de volee : passer par PlaceStairFlight, pas a la main." },
			{ "escalier_colimacon", "escalier", "Stair_Spiral_1", S, kCullMedium, 0.0, kNone, 0.0, "Decor de tour (non gravissable aujourd'hui)." },
			{ "echelle", "escalier", "Ladder_Wood_1", 0, kCullNear, 0.0, kNone, 0.0, "Decor (non gravissable aujourd'hui). Sans collision." },

			{ "cloture_bois", "cloture", "Prop_WoodenFence_Single", SP, kCullMedium, 0.0, kNone, 0.0, "Cloture basse de 2 m : champs, enclos ; boite fine du catalogue de pieces." },
			{ "grille_fer", "cloture", "Fence_Iron_Spear_1", S, kCullMedium, 0.0, kNone, 0.0, "Cloture de cimetiere, de jardin clos." },
			{ "pieu_palissade", "cloture", "Palisade_Stake_1", S, kCullMedium, 0.0, kNone, 0.0, "Palissade de camp ; poser serre." },
		};
	}

	double YawFacing(Vec2 f) { return std::atan2(-f.x, -f.z) * 180.0 / kPi; }
	double YawAlong(Vec2 d) { return std::atan2(-d.z, d.x) * 180.0 / kPi; }

	MeshBoxYZ MeshLocalYZ(const World& w, const std::string& mesh)
	{
		static std::mutex mutex;
		static std::unordered_map<std::string, MeshBoxYZ> cache;
		const std::string rel = "meshes/props/" + mesh + ".gltf";
		// La clé inclut la racine de contenu : les tests génèrent depuis plusieurs racines.
		const std::string key = w.contentRoot + "/" + rel;
		{
			std::lock_guard<std::mutex> lock(mutex);
			if (auto it = cache.find(key); it != cache.end()) return it->second;
		}
		MeshBoxYZ box;
		std::ifstream in(key, std::ios::binary);
		std::stringstream text;
		text << in.rdbuf();
		namespace zb = tools::zone_builder;
		zb::JsonValue root;
		std::string err;
		bool any = false;
		if (in && zb::ParseJsonDocument(text.str(), root, err))
		{
			const zb::JsonValue* meshes = zb::FindObjectMember(root, "meshes");
			const zb::JsonValue* accessors = zb::FindObjectMember(root, "accessors");
			if (meshes && accessors && meshes->type == zb::JsonType::Array && accessors->type == zb::JsonType::Array)
				for (const zb::JsonValue& m : meshes->arrayValue)
				{
					const zb::JsonValue* prims = zb::FindObjectMember(m, "primitives");
					if (!prims || prims->type != zb::JsonType::Array) continue;
					for (const zb::JsonValue& pr : prims->arrayValue)
					{
						const zb::JsonValue* attrs = zb::FindObjectMember(pr, "attributes");
						const zb::JsonValue* pos = attrs ? zb::FindObjectMember(*attrs, "POSITION") : nullptr;
						if (!pos || pos->type != zb::JsonType::Number) continue;
						const size_t ai = static_cast<size_t>(pos->numberValue);
						if (ai >= accessors->arrayValue.size()) continue;
						const zb::JsonValue* mn = zb::FindObjectMember(accessors->arrayValue[ai], "min");
						const zb::JsonValue* mx = zb::FindObjectMember(accessors->arrayValue[ai], "max");
						if (!mn || !mx || mn->arrayValue.size() < 3 || mx->arrayValue.size() < 3) continue;
						const double y0 = mn->arrayValue[1].numberValue, y1 = mx->arrayValue[1].numberValue;
						const double z0 = mn->arrayValue[2].numberValue, z1 = mx->arrayValue[2].numberValue;
						if (!any) { box = { y0, y1, z0, z1 }; any = true; }
						else { box.minY = std::min(box.minY, y0); box.maxY = std::max(box.maxY, y1);
							box.minZ = std::min(box.minZ, z0); box.maxZ = std::max(box.maxZ, z1); }
					}
				}
		}
		std::lock_guard<std::mutex> lock(mutex);
		cache.emplace(key, box);
		return box;
	}

	double PivotYOffset(const World& w, const std::string& mesh, double tiltDeg, double scale, double yPivot)
	{
		const MeshBoxYZ b = MeshLocalYZ(w, mesh);
		const double t = tiltDeg * kPi / 180.0, c = std::cos(t), sn = std::sin(t);
		double lowest = 1e30;
		for (double y : { b.minY, b.maxY })
			for (double z : { b.minZ, b.maxZ })
				lowest = std::min(lowest, y * c - z * sn);
		return yPivot + lowest * scale;
	}

	size_t PlaceProp(World& w, const std::string& mesh, Vec2 p, double yawDeg, double scale, uint8_t flags,
		uint8_t cull, double collisionR, double yOffset, double tiltDeg)
	{
		ScatterDef s;
		s.mesh = "meshes/props/" + mesh + ".gltf";
		s.position = p; s.yawDeg = yawDeg; s.scale = scale; s.flags = flags; s.cullClass = cull;
		s.collisionRadius = collisionR; s.yOffset = yOffset; s.tiltDeg = tiltDeg;
		w.scatter.push_back(std::move(s));
		return w.scatter.size() - 1;
	}

	void PlaceLight(World& w, const std::string& id, Vec2 p, double y, double radiusM, double intensity,
		double r, double g, double b, const char* type, bool autoNight)
	{
		PointLightDef L;
		L.id = id; L.type = type; L.position = p; L.y = y; L.radiusM = radiusM; L.intensity = intensity;
		L.r = r; L.g = g; L.b = b; L.autoNight = autoNight;
		w.pointLights.push_back(std::move(L));
	}

	void PlaceVortex(World& w, Vec2 p, double groundY, Vec2 facing, VortexDef::Kind kind,
		std::vector<std::string> quests, double radiusM, std::string requiresMechanism)
	{
		VortexDef v;
		v.position = p; v.groundY = groundY; v.yawDeg = YawFacing(facing);
		v.radiusM = radiusM; v.kind = kind; v.requiredQuests = std::move(quests);
		v.requiresMechanism = std::move(requiresMechanism);
		w.vortices.push_back(std::move(v));
	}

	void PlacePassage(World& w, const PassageSpec& spec)
	{
		PassageDef p;
		p.id = spec.id; p.name = spec.name; p.position = spec.from; p.y = spec.fromY; p.radiusM = spec.radiusM;
		p.destination = spec.to; p.destY = spec.toY + 0.05; p.destYawDeg = YawFacing(spec.toFacing);
		p.requiredQuests = spec.requiredQuests; p.minGroup = 0; p.deniedMessage = spec.deniedMessage;
		p.toInstance = spec.toInstance; p.instanceExit = spec.instanceExit;
		p.requiresMechanism = spec.requiresMechanism;
		p.lunarPhases = spec.lunarPhases;
		w.passages.push_back(std::move(p));
	}

	void PlaceBlockerBox(World& w, const std::string& id, Vec2 center, Vec2 along, double halfAlongM,
		double halfThickM, double baseY, double heightM)
	{
		if (halfAlongM <= 0.0 || halfThickM <= 0.0 || heightM <= 0.0) return;
		BlockerDef b;
		b.id = id; b.center = center; b.along = Normalized(along, { 1.0, 0.0 });
		b.halfAlongM = halfAlongM; b.halfThickM = halfThickM; b.baseY = baseY; b.heightM = heightM;
		w.blockers.push_back(std::move(b));
	}

	void PlaceBlockerSegment(World& w, const std::string& id, Vec2 a, Vec2 b, double baseY, double heightM,
		double thicknessM)
	{
		const Vec2 d = b - a;
		const double len = std::hypot(d.x, d.z);
		if (len < 1e-6) return;
		PlaceBlockerBox(w, id, (a + b) * 0.5, d, len * 0.5, thicknessM * 0.5, baseY, heightM);
	}

	void PlaceSeat(World& w, Vec2 p, Vec2 facing, double yOffsetM, double radiusM, bool lie, double seatHeightM)
	{
		const Vec2 f = Normalized(facing, { 0.0, 1.0 });
		InteractableDef d;
		d.x = p.x; d.z = p.z; d.radius = radiusM; d.npc = false;
		d.label = lie ? "Lit" : "Siège";
		d.seat = true; d.seatDirX = f.x; d.seatDirZ = f.z; d.seatYOffset = yOffsetM; d.seatLie = lie;
		d.seatHeightM = lie ? 0.0 : seatHeightM;
		w.interactables.push_back(std::move(d));
	}

	namespace
	{
		/// Mécanisme du shard pour \p spec (nature \p kind, portée \p radiusM).
		MechanismGenDef MakeMechanism(const MechanismSpec& spec, const char* kind, double radiusM)
		{
			MechanismGenDef m;
			m.id = spec.id; m.name = spec.name; m.kind = kind;
			m.position = spec.p; m.y = spec.groundY; m.radiusM = radiusM;
			m.event = spec.event; m.notice = spec.notice; m.resetSeconds = spec.resetSeconds;
			return m;
		}

		/// Interactible du client pour \p spec : partie fixe \p baseMesh (vide = aucune) et
		/// partie mobile \p mobileMesh, noms de meshes/props/ sans extension.
		InteractableDef MakeMechanismInteractable(const MechanismSpec& spec, const char* baseMesh, const char* mobileMesh,
			double radiusM, double scale)
		{
			InteractableDef d;
			d.x = spec.p.x; d.z = spec.p.z; d.radius = radiusM; d.npc = false;
			d.label = spec.name;
			if (baseMesh != nullptr && *baseMesh) d.mesh = std::string("meshes/props/") + baseMesh + ".gltf";
			if (mobileMesh != nullptr && *mobileMesh) d.mobileMesh = std::string("meshes/props/") + mobileMesh + ".gltf";
			d.scale = scale; d.yawDeg = spec.yawDeg;
			d.mechanism = spec.id;
			return d;
		}
	}

	void PlaceLever(World& w, const MechanismSpec& spec, std::vector<std::string> opens)
	{
		MechanismGenDef m = MakeMechanism(spec, "lever", 2.2);
		m.opens = std::move(opens);
		w.mechanisms.push_back(std::move(m));
		// Bras : pivot de 48° autour de X, charnière (0 ; 0,33 ; 0) (BOITE_A_OUTILS.md §8).
		InteractableDef d = MakeMechanismInteractable(spec, "Lever_Floor_1_Base", "Lever_Floor_1_Arm", 2.2, 1.0);
		d.mechanismUsable = true;
		d.hingeY = 0.33; d.hingeAxis = 'x'; d.travel = 48.0;
		w.interactables.push_back(std::move(d));
		w.Occupy(spec.p, 0.6);
	}

	void PlaceGate(World& w, const MechanismSpec& spec, double widthM, std::vector<std::string> sequence)
	{
		// Portcullis_1 : 4 m de large, 5,94 m de haut à l'échelle 1.
		const double scale = std::clamp(widthM / 4.0, 0.5, 6.0);
		MechanismGenDef m = MakeMechanism(spec, "gate", std::max(2.5, 0.5 * widthM));
		m.sequence = std::move(sequence);
		w.mechanisms.push_back(std::move(m));
		InteractableDef d = MakeMechanismInteractable(spec, "", "Portcullis_1", std::max(2.5, 0.5 * widthM), scale);
		// Actionnable par le joueur seulement si rien d'autre ne la commande : le shard tranche
		// (Mechanisms::IsDirectlyUsable) ; l'invite n'est proposée que sans suite. Une herse
		// commandée par un levier est marquée non actionnable par FinalizeMechanisms.
		d.mechanismUsable = w.mechanisms.back().sequence.empty();
		d.mobileLift = true; d.travel = 5.2; // levée de 5,2 m à l'échelle 1 : reste prise dans le linteau
		d.gateHalfWidthM = 0.5 * widthM; d.gateHeightM = 5.94 * scale;
		w.interactables.push_back(std::move(d));
	}

	void PlaceTrapdoor(World& w, const MechanismSpec& spec)
	{
		w.mechanisms.push_back(MakeMechanism(spec, "trapdoor", 2.2));
		// Vantail : pivot de 105° autour de Z, charnière (-0,72 ; 0,075 ; 0).
		InteractableDef d = MakeMechanismInteractable(spec, "Trapdoor_Floor_1_Base", "Trapdoor_Floor_1_Leaf", 2.2, 1.0);
		d.mechanismUsable = true;
		d.hingeX = -0.72; d.hingeY = 0.075; d.hingeAxis = 'z'; d.travel = 105.0;
		d.baseSolid = false; // cadre au ras du sol : on marche dessus
		w.interactables.push_back(std::move(d));
	}

	double LootChestScale(LootShare share)
	{
		return share == LootShare::Roll ? 1.0 : 0.7;
	}

	void PlaceLootChest(World& w, const MechanismSpec& spec, uint32_t lootSource, LootShare share)
	{
		MechanismGenDef m = MakeMechanism(spec, "chest", 2.2);
		m.lootSource = lootSource;
		m.lootRoll = share == LootShare::Roll;
		w.mechanisms.push_back(std::move(m));
		// Couvercle : pivot de 100° autour de X, charnière (0 ; 0,5 ; 0,34) — dans le repère
		// du mesh : l'échelle du coffre s'y applique côté client.
		InteractableDef d = MakeMechanismInteractable(spec, "Chest_Locked_1_Base", "Chest_Locked_1_Lid", 2.2, LootChestScale(share));
		d.mechanismUsable = true;
		d.hingeY = 0.5; d.hingeZ = 0.34; d.hingeAxis = 'x'; d.travel = 100.0;
		w.interactables.push_back(std::move(d));
		w.Occupy(spec.p, 0.8);
	}

	void PlaceTriggerZone(World& w, const MechanismSpec& spec, double radiusM)
	{
		w.mechanisms.push_back(MakeMechanism(spec, "zone", radiusM));
	}

	void PlaceQuestSpot(World& w, const std::string& id, const std::string& name, Vec2 p, double groundY, double radiusM)
	{
		QuestSpotGenDef s;
		s.id = id; s.name = name.empty() ? id : name; s.object = false;
		s.position = p; s.y = groundY; s.radiusM = radiusM;
		w.questSpots.push_back(std::move(s));
	}

	void PlaceQuestPoi(World& w, const std::string& target, Vec2 p)
	{
		if (!target.empty())
			w.questPoiExtras.emplace_back(target, p);
	}

	void PlaceQuestObject(World& w, const std::string& id, const std::string& label, const std::string& message,
		Vec2 p, double groundY, double yawDeg, const std::string& mesh, double reachM)
	{
		QuestSpotGenDef s;
		s.id = id; s.name = label.empty() ? id : label; s.object = true;
		s.position = p; s.y = groundY; s.radiusM = reachM;
		w.questSpots.push_back(std::move(s));

		InteractableDef d;
		d.x = p.x; d.z = p.z; d.radius = reachM; d.npc = false;
		d.label = label; d.message = message; d.mesh = mesh; d.yawDeg = yawDeg;
		d.questObject = id;
		w.interactables.push_back(std::move(d));
		if (!mesh.empty()) w.Occupy(p, 1.0);
	}

	void PlaceEscortRoute(World& w, const std::string& id, const std::string& name, uint32_t archetypeId,
		const std::vector<Vec2>& path, std::vector<QuestAmbushGen> ambushes, double speedMps, uint32_t wagonArchetypeId)
	{
		if (id.empty() || archetypeId == 0u || path.size() < 2u)
		{
			w.Warn("escorte '" + id + "' refusee : identifiant, archetype et au moins 2 points requis");
			return;
		}
		QuestEscortGenDef e;
		e.id = id; e.name = name.empty() ? id : name;
		e.archetypeId = archetypeId; e.wagonArchetypeId = wagonArchetypeId; e.speedMps = speedMps;
		for (const Vec2& p : path)
			e.points.push_back(QuestRoutePointGen{ p, w.HeightAt(p) });
		for (const QuestAmbushGen& a : ambushes)
		{
			// Une embuscade au départ ou hors trajet ne se déclencherait jamais (le shard l'ignore).
			if (a.archetypeId == 0u || a.atPoint == 0u || a.atPoint >= path.size())
			{
				w.Warn("escorte '" + id + "' : embuscade ignoree (point " + std::to_string(a.atPoint) + ")");
				continue;
			}
			e.ambushes.push_back(a);
		}
		w.questEscorts.push_back(std::move(e));
	}

	void PlaceGuard(World& w, const std::string& id, const std::string& zone, uint32_t archetypeId,
		const std::vector<Vec2>& path, double yawDeg, double visionDeg, double rangeM, double speedMps)
	{
		if (id.empty() || zone.empty() || archetypeId == 0u || path.empty())
		{
			w.Warn("garde '" + id + "' refuse : identifiant, zone, archetype et au moins 1 point requis");
			return;
		}
		QuestGuardGenDef g;
		g.id = id; g.zone = zone; g.archetypeId = archetypeId;
		g.visionDeg = visionDeg; g.rangeM = rangeM; g.yawDeg = yawDeg; g.speedMps = speedMps;
		for (const Vec2& p : path)
			g.points.push_back(QuestRoutePointGen{ p, w.HeightAt(p) });
		w.questGuards.push_back(std::move(g));
	}

	void FinalizeMechanisms(World& w)
	{
		// Une herse ou une trappe commandée par un levier n'est pas proposée au joueur.
		for (const MechanismGenDef& lever : w.mechanisms)
			for (const std::string& target : lever.opens)
				for (InteractableDef& d : w.interactables)
					if (d.mechanism == target)
						d.mechanismUsable = false;
	}

	SeatLayout SeatLayoutOf(const ToolDef& tool)
	{
		const std::string_view mesh(tool.mesh);
		if (tool.interaction == Interaction::Bed)
		{
			// Le personnage couché (dernière pose de la chute) s'étend de 0,4 m devant son point
			// d'ancrage (pieds) à 1,3 m derrière (tête) : le décalage amène la tête sur l'oreiller.
			// Hauteurs : dessus du matelas ou de la couverture, mesuré sur le mesh.
			if (mesh == "Bed_Twin1") return { 2, 0.9, true, false, 0.3, 0.58 };     // oreillers en -Z, 1,9 m de large
			if (mesh == "Bed_Canopy_1") return { 2, 0.9, true, false, 0.4, 0.64 };  // chevet en -Z, 1,8 m de large
			if (mesh == "Bed_Pallet_1") return { 1, 0.0, true, true, 0.4, 0.34 };   // paillasse en long sur X, couverture en +X
			if (mesh == "Prison_Cot_1") return { 1, 0.0, true, false, 0.4, 0.42 };  // bat-flanc en long sur Z
			return {};
		}
		if (tool.interaction != Interaction::Seat) return {};
		// Banc de 2,8 m : trois places. Tout autre siège du catalogue : une place.
		// FIX.22 — dessus de l'assise, mesuré par lancer de rayon vertical au centre du mesh.
		SeatLayout l{ 1, 0.0 };
		if (mesh == "Bench") { l.count = 3; l.spacingM = 0.85; l.seatHeightM = 0.53; }
		else if (mesh == "Chair_1") l.seatHeightM = 0.47;
		else if (mesh == "Chair_Gothic_1") l.seatHeightM = 0.50;
		else if (mesh == "Armchair_Carved_1") l.seatHeightM = 0.52;
		else if (mesh == "Stool") l.seatHeightM = 0.58;
		else if (mesh == "Throne_Wood_1") l.seatHeightM = 0.56;
		return l;
	}

	size_t AppendSeatsFromScatter(World& w)
	{
		// Mesh (chemin de scatter.bin) → outil d'assise.
		std::unordered_map<std::string, const ToolDef*> seatTools;
		for (const ToolDef& t : kCatalog)
			if (t.interaction == Interaction::Seat || t.interaction == Interaction::Bed)
				seatTools.emplace("meshes/props/" + std::string(t.mesh) + ".gltf", &t);
		size_t added = 0;
		const size_t count = w.scatter.size(); // w.scatter n'est pas modifié ici
		for (size_t i = 0; i < count; ++i)
		{
			const ScatterDef& s = w.scatter[i];
			if (s.tiltDeg != 0.0) continue; // meuble renversé : décor, pas un siège
			const auto it = seatTools.find(s.mesh);
			if (it == seatTools.end()) continue;
			const SeatLayout layout = SeatLayoutOf(*it->second);
			const double yaw = s.yawDeg * kPi / 180.0;
			// Rotation de lacet du client : +X local → (cos, -sin), +Z local → (sin, cos).
			const Vec2 axisX{ std::cos(yaw), -std::sin(yaw) };
			const Vec2 axisZ{ std::sin(yaw), std::cos(yaw) };
			// Direction regardée et axe des places côte à côte (lit en long sur X : inversés).
			const Vec2 forward = layout.alongX ? axisX : axisZ;
			const Vec2 side = layout.alongX ? axisZ : axisX;
			for (int k = 0; k < layout.count; ++k)
			{
				const double across = (k - (layout.count - 1) * 0.5) * layout.spacingM * s.scale;
				PlaceSeat(w, s.position + side * across + forward * (layout.forwardM * s.scale), forward,
					layout.yOffsetM * s.scale, layout.lie ? 1.6 : 1.2, layout.lie, layout.seatHeightM * s.scale);
				++added;
			}
		}
		return added;
	}

	void PlaceQuestEntrance(World& w, const EntranceSpec& spec) { PlaceEntrance(w, spec, VortexDef::Kind::Quest); }
	void PlaceRaidEntrance(World& w, const EntranceSpec& spec) { PlaceEntrance(w, spec, VortexDef::Kind::Raid); }

	void PlaceInstanceExit(World& w, const std::string& id, const std::string& name, Vec2 p, double groundY,
		Vec2 facing, VortexDef::Kind kind, double radiusM)
	{
		PassageSpec x;
		x.id = id; x.name = name; x.from = p; x.fromY = groundY; x.radiusM = radiusM;
		x.to = p; x.toY = groundY; x.toFacing = facing; x.instanceExit = true;
		PlacePassage(w, x);
		PlaceVortex(w, p, groundY, facing, kind, {}, radiusM);
	}

	void PlaceInstanceArrival(World& w, const std::string& templateId, Vec2 p, double y, Vec2 facing)
	{
		InstanceEntryDef e;
		e.templateId = templateId; e.position = p; e.y = y; e.yawDeg = YawFacing(facing);
		w.instanceEntries.push_back(std::move(e));
	}

	StairFlight PlanStairFlight(const StairSpec& spec)
	{
		StairFlight f;
		const double rise = spec.topY - spec.footY;
		const double s0 = std::max(0.25, spec.moduleScale);
		// Sous un demi-module, la contremarche tomberait sous 10 cm : pas d'escalier (une
		// pente de terrain suffit).
		if (!(rise >= 0.5 * kStairRise * s0)) return f;
		f.modules = std::max(1, static_cast<int>(std::lround(rise / (kStairRise * s0))));
		// Petit dénivelé : l'arrondi peut étirer le module (contremarche de 30 cm pour 1,5 m) ;
		// au-delà de +25 %, on ajoute un module (marches plus basses, toujours praticables).
		if (rise / (f.modules * kStairRise) > 1.25 * s0) ++f.modules;
		f.scale = rise / (f.modules * kStairRise);
		f.riserM = kStairRise * f.scale / kStairRisers;
		f.runM = f.modules * kStairRun * f.scale;
		f.columns = std::max(1, static_cast<int>(std::lround(spec.widthM / (kStairWidth * f.scale))));
		f.widthM = f.columns * kStairWidth * f.scale;
		const Vec2 d = Normalized(spec.ascent, { 0.0, 1.0 });
		f.top = spec.foot + d * f.runM;
		f.ok = true;
		return f;
	}

	StairFlight PlaceStairFlight(World& w, const StairSpec& spec)
	{
		const StairFlight f = PlanStairFlight(spec);
		if (!f.ok) return f;
		const Vec2 d = Normalized(spec.ascent, { 0.0, 1.0 });
		const Vec2 side{ -d.z, d.x };
		const double s = f.scale;
		const double yaw = YawFacing(d); // la montée va vers -Z local
		const double pitch = kStairWidth * s;
		for (int i = 0; i < f.modules; ++i)
		{
			const double baseY = spec.footY + i * kStairRise * s;   // bas du module
			const double pivotY = baseY - kStairBaseY * s;           // pivot (dessus de la 1re marche)
			const Vec2 axis = spec.foot + d * ((kStairFrontZ + i * kStairRun) * s);
			for (int c = 0; c < f.columns; ++c)
			{
				const Vec2 p = axis + side * ((c - (f.columns - 1) * 0.5) * pitch);
				PlaceProp(w, kStairMesh, p, yaw, s, static_cast<uint8_t>(kSolid | kPiece), kCullFar, 0.0,
					PivotYOffset(w, kStairMesh, 0.0, s, pivotY - w.HeightAt(p)));
			}
			if (spec.sideBlockers)
			{
				// Un garde-corps par module et par côté : sa base suit la volée.
				const Vec2 mid = spec.foot + d * ((i + 0.5) * kStairRun * s);
				const double off = f.widthM * 0.5 + 0.1;
				const std::string base = (spec.id.empty() ? std::string("escalier") : spec.id) + "_garde_" + std::to_string(i);
				PlaceBlockerBox(w, base + "_g", mid + side * off, d, kStairRun * s * 0.5, 0.1, baseY,
					kStairRise * s + spec.railHeightM);
				PlaceBlockerBox(w, base + "_d", mid - side * off, d, kStairRun * s * 0.5, 0.1, baseY,
					kStairRise * s + spec.railHeightM);
			}
		}
		return f;
	}

	std::span<const ToolDef> Catalog() { return std::span<const ToolDef>(kCatalog); }

	const ToolDef* FindTool(std::string_view id)
	{
		for (const ToolDef& t : kCatalog)
			if (id == t.id) return &t;
		return nullptr;
	}

	size_t Place(World& w, std::string_view id, Vec2 p, double yawDeg, double scale, const std::string& lightId)
	{
		const ToolDef* t = FindTool(id);
		if (!t) return std::numeric_limits<size_t>::max();
		const size_t index = PlaceProp(w, t->mesh, p, yawDeg, scale, t->flags, t->cull, t->collisionR * scale);
		if (t->lightRadiusM > 0.0)
		{
			const MeshBoxYZ box = MeshLocalYZ(w, t->mesh);
			const double flameY = w.HeightAt(p) + (box.maxY - box.minY) * scale * 0.9;
			PlaceLight(w, lightId.empty() ? std::string(t->id) : lightId, p, flameY, t->lightRadiusM, 1.6,
				1.0, 0.55, 0.18, "torch", /*autoNight*/ true);
		}
		return index;
	}

	size_t PlaceOnFloor(World& w, std::string_view id, Vec2 p, double floorY, double yawDeg, double scale,
		const std::string& lightId)
	{
		const ToolDef* t = FindTool(id);
		if (!t) return std::numeric_limits<size_t>::max();
		// Le client pose le bas du mesh sur le terrain puis ajoute yOffset : l'écart au terrain
		// amène l'objet sur le plancher.
		const size_t index = PlaceProp(w, t->mesh, p, yawDeg, scale, t->flags, t->cull, t->collisionR * scale,
			floorY - w.HeightAt(p));
		if (t->lightRadiusM > 0.0)
		{
			const MeshBoxYZ box = MeshLocalYZ(w, t->mesh);
			PlaceLight(w, lightId.empty() ? std::string(t->id) : lightId, p,
				floorY + (box.maxY - box.minY) * scale * 0.9, t->lightRadiusM, 1.6, 1.0, 0.55, 0.18, "torch", /*autoNight*/ true);
		}
		return index;
	}

	size_t PlaceHanging(World& w, std::string_view id, Vec2 p, double ceilingY, double yawDeg, double scale,
		const std::string& lightId)
	{
		const ToolDef* t = FindTool(id);
		if (!t) return std::numeric_limits<size_t>::max();
		const MeshBoxYZ box = MeshLocalYZ(w, t->mesh);
		const double height = (box.maxY - box.minY) * scale;
		// Le client pose le bas du mesh sur le terrain puis ajoute yOffset : le bas est amené à
		// (voûte - hauteur), le sommet touche donc la voûte.
		const size_t index = PlaceProp(w, t->mesh, p, yawDeg, scale, t->flags, t->cull, t->collisionR * scale,
			ceilingY - height - w.HeightAt(p));
		if (t->lightRadiusM > 0.0)
			PlaceLight(w, lightId.empty() ? std::string(t->id) : lightId, p, ceilingY - height * 0.5,
				t->lightRadiusM, 1.6, 1.0, 0.55, 0.18, "torch", /*autoNight*/ true);
		return index;
	}

	size_t PlaceOnWall(World& w, std::string_view id, Vec2 wallPoint, Vec2 outward, double baseY, double scale,
		const std::string& lightId)
	{
		const ToolDef* t = FindTool(id);
		if (!t) return std::numeric_limits<size_t>::max();
		const Vec2 out = Normalized(outward, Vec2{ 0.0, 1.0 });
		const MeshBoxYZ box = MeshLocalYZ(w, t->mesh);
		// Le mesh est centré : son dos est à une demi-profondeur de son origine.
		const double halfDepth = (box.maxZ - box.minZ) * 0.5 * scale;
		const Vec2 p{ wallPoint.x + out.x * halfDepth, wallPoint.z + out.z * halfDepth };
		const size_t index = PlaceProp(w, t->mesh, p, YawFacing(out), scale, t->flags, t->cull, t->collisionR * scale,
			baseY - w.HeightAt(p));
		if (t->lightRadiusM > 0.0)
		{
			const Vec2 flame{ wallPoint.x + out.x * halfDepth * 2.0, wallPoint.z + out.z * halfDepth * 2.0 };
			PlaceLight(w, lightId.empty() ? std::string(t->id) : lightId, flame,
				baseY + (box.maxY - box.minY) * scale * 0.9, t->lightRadiusM, 1.6, 1.0, 0.55, 0.18, "torch", /*autoNight*/ true);
		}
		return index;
	}

	// ---------------------------------------------------------------------------------
	// Kits d'ambiance
	// ---------------------------------------------------------------------------------

	std::vector<KitItem> GeoleCellKit(double widthM, double depthM, CellMood mood)
	{
		std::vector<KitItem> items;
		if (widthM < 3.6 || depthM < 3.6) return items;
		const double half = widthM * 0.5;
		// Bat-flanc (0,8 × 1,95 m) le long du mur de gauche, pied vers la grille.
		items.push_back({ "bat_flanc", depthM - 1.6, -(half - 0.45), 0.0, 1.0 });
		// Paille (1,5 m à l'échelle 0,7) dans le coin de droite, côté grille.
		items.push_back({ "litiere_paille", depthM - 1.4, half - 0.8, 0.0, 0.7 });
		// Seau contre le mur de droite, derrière la paille.
		items.push_back({ "seau_geole", depthM - 2.3, half - 0.28, 0.0, 1.0 });
		switch (mood)
		{
		case CellMood::Occupied: break;
		case CellMood::Shackled:
			items.push_back({ "bloc_attache", depthM - 0.7, -0.5, 180.0, 1.0 });
			items.push_back({ "boulet_forcat", depthM - 1.5, 0.1, 35.0, 1.0 });
			break;
		case CellMood::Forgotten:
			items.push_back({ "squelette_gisant", depthM - 1.4, half - 0.8, 20.0, 1.0 });
			break;
		case CellMood::Chained:
			items.push_back({ "squelette_enchaine", depthM - 0.75, -0.1, 0.0, 1.0 });
			break;
		}
		return items;
	}

	std::vector<KitItem> QuestionPostKit()
	{
		return {
			{ "vierge_fer", 0.6, -2.7, 0.0, 1.0 },        // contre le mur, face à la salle
			{ "table_question", 0.65, 0.0, 0.0, 1.0 },    // contre le mur, long côté le long du mur
			{ "brasero_bourreau", 0.7, 2.5, 0.0, 1.0 },   // contre le mur
			{ "chevalet", 2.7, -0.3, 90.0, 1.0 },         // devant la table, couché le long du mur (1 m de passage)
		};
	}

	std::vector<KitItem> CryptKit()
	{
		return {
			{ "sarcophage", 0.9, 0.0, 0.0, 1.0 },         // le long du mur (2,5 m), au milieu
			{ "cercueil", 1.3, -2.4, 0.0, 1.0 },          // à gauche, pieds vers la salle
			{ "tas_cranes", 0.8, 2.3, 0.0, 1.0 },         // contre le mur, à droite
			{ "bougies_sol", 2.4, 1.3, 0.0, 1.0 },        // devant, sans collision
			{ "crane_bougeoir", 2.3, -1.2, 180.0, 1.6 },  // devant, sans collision
			{ "ossements", 2.9, 0.1, 40.0, 0.8 },         // devant, sans collision
		};
	}

	std::vector<KitItem> LaboratoryKit(double widthM, double depthM)
	{
		std::vector<KitItem> items;
		if (widthM < 12.0 || depthM < 10.0) return items;
		const double half = widthM * 0.5;
		const double mid = depthM * 0.5;
		// Fond de la pièce : fourneau dans le coin gauche, soufflet tourné vers lui, cuve à côté.
		items.push_back({ "athanor", 1.3, -(half - 2.0), 0.0, 1.0 });
		items.push_back({ "soufflet", 1.4, -(half - 4.2), 90.0, 1.0 });
		items.push_back({ "cuve_specimen", 0.9, -0.9, 0.0, 1.0 });
		items.push_back({ "creuset", 2.2, half - 0.9, 0.0, 1.0 });
		// Murs latéraux, côté entrée : mortier à droite, séchoir à gauche (le long du mur).
		items.push_back({ "mortier", depthM - 5.0, half - 0.8, 0.0, 1.0 });
		items.push_back({ "sechoir_herbes", depthM - 5.0, -(half - 0.7), 90.0, 1.0 });
		// De part et d'autre du centre laissé libre.
		items.push_back({ "table_alchimie", mid, -3.6, 90.0, 1.0 });
		items.push_back({ "lutrin_grimoire", mid, 3.2, 270.0, 1.0 });
		items.push_back({ "caisse_reactifs", mid + 1.6, 3.6, 20.0, 1.0 });
		return items;
	}

	std::vector<KitItem> TempleKit(bool withIdol)
	{
		std::vector<KitItem> items;
		if (withIdol) items.push_back({ "idole_pierre", 1.0, 0.0, 0.0, 1.0 });
		for (double side : { -1.0, 1.0 })
		{
			items.push_back({ "brasero_froid", 1.2, side * 3.4, 0.0, 1.0 });
			items.push_back({ "banniere_rite", 0.6, side * 2.2, 0.0, 1.0 });
			items.push_back({ "coupe_offrandes", 2.6, side * 1.6, 0.0, 1.0 });
			items.push_back({ "encensoir", 3.6, side * 3.3, 0.0, 1.0 });
			items.push_back({ "bougies_sol", 6.2, side * 0.9, 0.0, 1.0 });
		}
		items.push_back({ "cercle_rituel", 5.0, 0.0, 0.0, 0.6 }); // 2,4 m de diamètre, sans collision
		return items;
	}

	std::vector<KitItem> CaveKit(int variant, double ceilingM)
	{
		std::vector<KitItem> items;
		switch (((variant % 3) + 3) % 3)
		{
		case 0:
			items.push_back({ "champignon_geant", 1.2, -1.8, 0.0, 1.0 });
			items.push_back({ "champignons_lumineux", 2.4, -0.2, 0.0, 1.0 });
			items.push_back({ "champignons_lumineux", 1.0, 0.9, 120.0, 0.8 });
			items.push_back({ "rocher_moussu", 1.4, 2.6, 60.0, 0.8 });
			break;
		case 1:
			items.push_back({ "colonne_brisee", 1.3, 1.8, 0.0, 1.0 });
			items.push_back({ "vasque_grotte", 2.0, -1.6, 0.0, 0.8 });
			items.push_back({ "champignons_lumineux", 0.8, -3.2, 200.0, 0.9 });
			break;
		default:
			items.push_back({ "stalagmite_1", 1.0, -2.2, 0.0, 1.0 });
			items.push_back({ "stalagmite_2", 1.6, -0.6, 90.0, 0.8 });
			items.push_back({ "nid_geant", 1.8, 2.0, 0.0, 1.0 });
			items.push_back({ "gravats", 3.0, 0.2, 30.0, 1.0 });
			break;
		}
		if (ceilingM > 0.0)
		{
			items.push_back({ "rideau_stalactites", 1.4, 0.4, 0.0, 1.0, KitMount::Ceiling, ceilingM });
			items.push_back({ "stalactite", 2.8, -2.6, 0.0, 1.0, KitMount::Ceiling, ceilingM });
			items.push_back({ variant % 2 == 0 ? "racines_pendantes" : "stalactite", 2.6, 3.0, 140.0, 1.0, KitMount::Ceiling, ceilingM });
		}
		return items;
	}

	std::vector<KitItem> BarracksKit(bool withBeds)
	{
		std::vector<KitItem> items = {
			{ "ratelier_armes", 0.6, -2.4, 0.0, 1.0 },   // fond, face à la cour
			{ "pile_boucliers", 0.8, 0.2, 0.0, 1.0 },
			{ "faisceau_lances", 0.7, 2.4, 0.0, 1.0 },
			{ "etendard", 0.5, -4.5, 0.0, 1.0 },         // aux deux coins du fond
			{ "etendard", 0.5, 4.5, 0.0, 1.0 },
			{ "table_guerre", 3.6, 0.0, 0.0, 1.0 },      // au milieu
			{ "baril_fleches", 5.6, -3.4, 0.0, 1.0 },    // pas de tir : baril et deux cibles
			{ "cible_tir", 6.4, 2.2, 270.0, 1.0 },
			{ "cible_tir", 6.4, 4.2, 270.0, 1.0 },
		};
		if (withBeds)
			for (double v : { -3.8, -1.3, 1.3, 3.8 })
				items.push_back({ "lit_paillasse", 2.2, v, 0.0, 1.0 }); // rangée le long du fond (2 m chacune)
		return items;
	}

	size_t PlaceKit(World& w, const KitFrame& frame, std::span<const KitItem> items, const std::string& idPrefix)
	{
		const Vec2 into = Normalized(frame.into, Vec2{ 0.0, 1.0 });
		const Vec2 right = Normalized(frame.right, Vec2{ 1.0, 0.0 });
		size_t placed = 0;
		for (const KitItem& it : items)
		{
			const Vec2 p{ frame.origin.x + into.x * it.u + right.x * it.v, frame.origin.z + into.z * it.u + right.z * it.v };
			const double a = it.faceDeg * kPi / 180.0;
			const Vec2 face{ into.x * std::cos(a) + right.x * std::sin(a), into.z * std::cos(a) + right.z * std::sin(a) };
			const std::string lightId = idPrefix + "_" + it.tool + "_" + std::to_string(placed);
			// Sol de l'objet : plancher du repère, ou terrain au point de pose.
			const double floorY = frame.onFloor ? frame.floorY : w.HeightAt(p);
			size_t index = 0;
			if (it.mount == KitMount::Wall)
				index = PlaceOnWall(w, it.tool, p, face, floorY + it.heightM, it.scale, lightId);
			else if (it.mount == KitMount::Ceiling)
				index = PlaceHanging(w, it.tool, p, floorY + it.heightM, YawFacing(face), it.scale, lightId);
			else
				index = frame.onFloor
					? PlaceOnFloor(w, it.tool, p, frame.floorY, YawFacing(face), it.scale, lightId)
					: Place(w, it.tool, p, YawFacing(face), it.scale, lightId);
			if (index == std::numeric_limits<size_t>::max())
			{
				w.Warn(std::string("kit : outil inconnu du catalogue : ") + it.tool);
				continue;
			}
			++placed;
		}
		return placed;
	}
}
