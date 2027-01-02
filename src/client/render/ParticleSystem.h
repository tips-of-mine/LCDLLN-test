#pragma once

// Particules courtes des coups et des sorts (M17.2, refait par METEO.1 le 31/12/2026).
//
// Simulation CPU dans un tampon FIXE (aucune allocation en jeu : « object pooling »), dessinée
// par WeatherFxPass. Les effets sont décrits dans game/data/particles/combat_fx.json et
// déclenchés par les mêmes évènements que les sons de combat (Engine::UpdateCombatAudio) :
// ce que l'on voit et ce que l'on entend partent donc ensemble.
//
// La pluie et la neige ne passent pas par ici (weather_fx.vert, sur le GPU).
// Tests : tests/ParticleSystemTests.cpp.

#include "src/shared/math/Math.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace engine::core { class Config; }

namespace engine::render
{
	/// Description d'un effet (une entrée de `emitters`).
	struct ParticleEmitterDefinition
	{
		std::string id;
		uint32_t count = 0;             ///< particules émises
		float durationSeconds = 0.0f;   ///< étalement de l'émission (0 = toutes d'un coup)
		float lifetimeMin = 0.3f, lifetimeMax = 0.6f; ///< durée de vie (s)
		float startSize = 0.05f, endSize = 0.0f;      ///< rayon (m)
		float spawnRadius = 0.1f;       ///< dispersion au départ (m)
		float speedMin = 1.0f, speedMax = 3.0f;       ///< vitesse radiale (m/s)
		float upSpeed = 0.0f;           ///< vitesse verticale ajoutée (m/s)
		float gravity = 0.0f;           ///< m/s² vers le bas (négatif : monte)
		float drag = 0.0f;              ///< freinage (1/s)
		float stretch = 0.0f;           ///< étirement dans le sens du mouvement (s)
		float fadeIn = 0.0f;            ///< part [0, 1[ de la vie pendant laquelle l'opacité monte
		float colorStart[4] = { 1.0f, 1.0f, 1.0f, 1.0f }; ///< rgb linéaire (HDR permis), alpha
		float colorEnd[4]   = { 1.0f, 1.0f, 1.0f, 0.0f };
		/// 1 = lumière (s'ajoute à la scène, ignore l'éclairage) ; 0 = matière (poussière, éclairée).
		float glow = 1.0f;
	};

	/// Particule prête à dessiner (std430, 48 octets : identique dans weather_fx.vert).
	struct ParticleInstanceGpu
	{
		float positionSize[4]; ///< xyz (repère de rendu, m), w = rayon (m)
		float color[4];        ///< rgb linéaire, a = opacité
		float velocityGlow[4]; ///< xyz = étirement (m), w = glow
	};
	static_assert(sizeof(ParticleInstanceGpu) == 48, "ParticleInstanceGpu : 48 octets (weather_fx.vert)");

	class ParticleSystem final
	{
	public:
		/// Particules simultanées au plus ; au-delà, les nouvelles sont ignorées.
		static constexpr uint32_t kMaxParticles = 1024;

		/// Charge les effets depuis `particles/combat_fx.json` (paths.content). Effet de bord :
		/// lecture disque. \return false si le fichier est absent ou sans effet valide.
		bool Init(const engine::core::Config& config);

		/// Lit les effets depuis un texte JSON (tests). Remplace les définitions.
		bool LoadFromText(std::string_view json);

		/// Déclenche l'effet \p id en \p position. \param scale échelle des tailles et vitesses.
		/// \return false si l'effet est inconnu.
		/// \param drift vitesse ajoutée à toutes les particules (m/s) : souffle dirigé.
		bool Spawn(std::string_view id, const engine::math::Vec3& position, float scale = 1.0f,
			const engine::math::Vec3& drift = engine::math::Vec3{ 0.0f, 0.0f, 0.0f });

		/// Avance la simulation.
		void Tick(float deltaSeconds);

		/// Copie les particules vivantes dans \p out, des plus lointaines aux plus proches de \p eye.
		void Build(const engine::math::Vec3& eye, std::vector<ParticleInstanceGpu>& out) const;

		/// Origine flottante du monde : décale tout de (\p dx, \p dz).
		void Translate(float dx, float dz);

		void Clear();
		uint32_t AliveCount() const { return m_alive; }
		size_t DefinitionCount() const { return m_definitions.size(); }
		bool HasDefinition(std::string_view id) const { return m_definitions.count(std::string(id)) != 0u; }

	private:
		struct Particle
		{
			engine::math::Vec3 position{};
			engine::math::Vec3 velocity{};
			float age = 0.0f;
			float lifetime = 0.0f;
			float scale = 1.0f;
			const ParticleEmitterDefinition* definition = nullptr;
		};
		struct Emitter
		{
			const ParticleEmitterDefinition* definition = nullptr;
			engine::math::Vec3 position{};
			engine::math::Vec3 drift{};
			float scale = 1.0f;
			float age = 0.0f;
			uint32_t emitted = 0;
		};

		void Emit(const Emitter& emitter);
		float NextRandom();
		float Range(float lo, float hi) { return lo + (hi - lo) * NextRandom(); }

		std::unordered_map<std::string, ParticleEmitterDefinition> m_definitions;
		std::vector<Particle> m_pool;   ///< taille fixe ; [0, m_alive) = vivantes
		std::vector<Emitter> m_emitters;
		uint32_t m_alive = 0;
		uint32_t m_rng = 0x12345678u;
	};
}
