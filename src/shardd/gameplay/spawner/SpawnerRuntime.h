#pragma once

#include "src/shared/core/Config.h"
#include "src/shardd/gameplay/ambient/AmbientRoutine.h"
#include "src/shardd/gameplay/ambient/DailyAgenda.h"
#include "src/shardd/Movement/StaticObstacleMap.h"
#include "src/shared/world/PopulationClass.h"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace engine::server
{
	/// One data-driven mob spawner loaded from zone content.
	struct SpawnerDefinition
	{
		std::string spawnerId;
		uint32_t zoneId = 0;
		uint32_t archetypeId = 0;
		float positionMetersX = 0.0f;
		float positionMetersY = 0.0f;
		float positionMetersZ = 0.0f;
		uint32_t count = 1;
		uint32_t respawnSeconds = 1;
		float leashDistanceMeters = 24.0f;
		/// Monde vivant — routine d'ambiance optionnelle (`routine` du JSON) ;
		/// kind None = IA de créature historique (errance + riposte).
		ambient::RoutineDefinition routine;
		/// ETAPE4.4 — agenda de métier optionnel (`agenda` du JSON) : s'il est présent,
		/// il remplace la routine pour décider où se trouve le PNJ à chaque heure.
		ambient::AgendaDefinition agenda;
		/// POP.1 — classe de population déclarée (`populationClass` du JSON, optionnelle :
		/// "A".."C" ou "interactive" / "combat" / "extra"). Absente = déduite de
		/// l'archétype au chargement des spawners (cf. ResolveShardPopulationClass).
		std::optional<engine::world::PopulationClass> populationClass;
	};

	/// Server-side spawner runtime: loads zone JSON definitions resolved from `paths.content`.
	class SpawnerRuntime final
	{
	public:
		/// Capture the config used to resolve zone spawner JSON files.
		explicit SpawnerRuntime(const engine::core::Config& config);

		/// Emit shutdown logs when the spawner runtime is destroyed.
		~SpawnerRuntime();

		/// Load every available zone spawner definition and validate the schema.
		bool Init();

		/// Release every loaded spawner definition and emit shutdown logs.
		void Shutdown();

		/// Return the loaded spawner definitions.
		const std::vector<SpawnerDefinition>& GetDefinitions() const { return m_definitions; }

		/// Playtest 17/12/2026 — obstacles du décor lus dans les spawners.json (champ
		/// « obstacles », identifiant de CARTE déjà résolu). Vide si aucun fichier n'en porte.
		const std::vector<engine::server::movement::StaticObstacle>& GetObstacles() const { return m_obstacles; }

	private:
		/// Load spawner JSON files from the `zones/*/spawners.json` content locations.
		bool LoadDefinitions();

		engine::core::Config m_config;
		std::vector<SpawnerDefinition> m_definitions;
		std::vector<engine::server::movement::StaticObstacle> m_obstacles;
		bool m_initialized = false;
	};
}
