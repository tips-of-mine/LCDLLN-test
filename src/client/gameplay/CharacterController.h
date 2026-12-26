#pragma once

#include "src/shared/core/Log.h"
#include "src/shared/math/Math.h"

#include <cstdint>

namespace engine::gameplay
{
	/// World collision query needed by CharacterController.
	/// Implementations must perform a capsule sweep test and provide hit fraction in [0,1].
	class IWorldCollider
	{
	public:
		struct Capsule
		{
			float radius = 0.3f;  ///< metres
			float height = 1.8f;  ///< metres (sphere-to-sphere total height)
		};

		struct WaterQuery
		{
			bool inWater = false;
			// World-space Y of the water surface at the query location.
			float surfaceY = 0.0f;
			// Underwater depth in meters: positive when center is below surface.
			float depth = 0.0f;
		};

		struct SweepHit
		{
			bool hit = false;
			float fraction = 1.0f;     ///< 0..1 where 1 means "no hit"
			engine::math::Vec3 normal{ 0.0f, 1.0f, 0.0f }; ///< world-space collision normal
			/// L'obstacle touché est un escalier (mesh « escalier ») : le contrôleur
			/// autorise alors la montée à grande hauteur (step-up jusqu'à maxClimb),
			/// contrairement à un mur normal plafonné à maxStep. Cf. PropCylinder::stair.
			bool stair = false;
		};

		virtual ~IWorldCollider() = default;

		/// Sweep capsule center from startCenter to endCenter.
		/// \return true if a collision occurred; outHit.fraction in [0,1].
		virtual bool SweepCapsule(const Capsule& capsule,
			const engine::math::Vec3& startCenter,
			const engine::math::Vec3& endCenter,
			SweepHit& outHit) const = 0;

		/// Balayage contre le SOL seul (terrain, sans props ni bâtiments). Sert à la
		/// récupération anti-encastrement du contrôleur : un perso passé sous le
		/// terrain y est remonté, mais un plancher d'étage AU-DESSUS de lui (maison
		/// à deux niveaux) ne doit pas l'y téléporter. Défaut : SweepCapsule.
		virtual bool SweepGround(const Capsule& capsule,
			const engine::math::Vec3& startCenter,
			const engine::math::Vec3& endCenter,
			SweepHit& outHit) const
		{
			return SweepCapsule(capsule, startCenter, endCenter, outHit);
		}

		/// Optional water volume query for swimming/flying.
		/// Default implementation returns `inWater=false`.
		virtual bool QueryWater(const engine::math::Vec3& worldCenter, WaterQuery& out) const
		{
			(void)worldCenter;
			out = WaterQuery{};
			return false;
		}
	};

	struct MoveInput
	{
		/// Desired direction on XZ plane (y ignored). Length can be 0.
		engine::math::Vec3 moveDirXZ{ 0.0f, 0.0f, 0.0f };
		bool run = false;
		/// Sprint (vitesse max). Prioritaire sur `run`. Mappé sur Alt côté caller.
		bool sprint = false;
		/// Accroupi (vitesse réduite). Prioritaire sur run/sprint. Mappé sur Ctrl.
		bool crouch = false;
		/// Jump edge trigger (true on the frame the player presses jump).
		bool jumpPressed = false;

		/// Swimming vertical control (maps to space/ctrl in caller).
		bool swimUpPressed = false;
		bool swimDownPressed = false;

		/// Flying mode toggle (optional, stamina-based).
		bool flyPressed = false;
	};

	class CharacterController final
	{
	public:
		struct Config
		{
			float walkSpeed = 5.0f;  ///< range: 4-6 m/s
			float runSpeed = 9.0f;   ///< range: 8-10 m/s
			float sprintSpeed = 13.0f; ///< range: 12-14 m/s (Alt maintenu)
			// (Roadmap-2 2026-07-19 : ces trois vitesses peuvent être écrasées
			// à chaud par SetMoveSpeeds — valeurs autoritaires du serveur,
			// équipement + buffs d'auras inclus, cf. PlayerStats kind 79.)
			float crouchSpeed = 2.5f;  ///< range: 2-3 m/s (Ctrl maintenu)
			float acceleration = 25.0f; ///< m/s^2
			float friction = 20.0f;     ///< m/s^2 (horizontal decel when no input)

			float gravity = -20.0f; ///< m/s^2
			/// v1.0.148 — vitesse limite de chute (m/s), sous la chute bornée du shard
			/// (MovementLimits::maxFallMetersPerSecond, 60 m/s) : sans elle, une chute de
			/// 600 m (plongeoir de Magistrya) atteignait 155 m/s et la position officielle
			/// du shard restait loin derrière celle du client. 0 = sans limite.
			float maxFallSpeed = 55.0f;

			float maxSlopeDeg = 45.0f; ///< walkable slope
			float maxStep = 0.3f;      ///< m — lissage des petites marches/terrain
			/// Hauteur max de montée sur un obstacle « solide marchable » (prop/mesh)
			/// lors d'un step-up. Réglé généreux pour rendre les meshes marchables
			/// QUELLE QUE SOIT leur hauteur (demande de design) : en butant un prop on
			/// monte sur son dessus jusqu'à `maxClimb`. Au-delà, le prop reste un mur.
			/// Tunable : augmenter pour grimper des structures plus hautes.
			float maxClimb = 3.0f;     ///< m

			// Saut realiste : apex = jumpSpeed^2 / (2*|gravity|). Avec gravity=-20,
			// jumpSpeed=4.9 -> ~0.60 m (env. 1/3 de la taille 1.8 m, saut humain pose).
			// Auparavant 9.0 -> ~2.0 m (irrealiste, ~1.1x la taille).
			float jumpSpeed = 4.9f;       ///< m/s, impulse applied when jumping
			float airControlMultiplier = 0.5f; ///< 50% of ground control
			float coyoteTimeSec = 0.1f;   ///< allow jump shortly after leaving ground
			float jumpBufferSec = 0.1f;   ///< allow jump shortly before landing

			// Esquive / roulade (dodge). Impulsion horizontale appliquee au passage
			// en etat Roll (cf. Engine SM). I-frames d'invincibilite differees au
			// systeme de combat reel (cote serveur).
			float dodgeSpeed = 11.0f;       ///< m/s, vitesse de l'impulsion d'esquive
			float dodgeDurationSec = 0.45f; ///< duree de l'impulsion (~ duree du clip Roll)

			// Swimming parameters.
			float waterGravityMultiplier = 0.3f; ///< reduced gravity factor while submerged
			float waterHorizontalDamping = 6.0f; ///< horizontal velocity damping (1/s)
			float waterVerticalControlAccel = 20.0f; ///< m/s^2 toward vertical intent
			float waterSurfaceBreachingAccel = 18.0f; ///< upward force near surface
			/// Profondeur (m, centre de capsule sous la surface) de la zone « près de la surface ».
			/// Playtest AVA-03 (20/12/2026, « nage bras écartés, comme en T ») : 0,25 m laissait la
			/// poitrine et les bras hors de l'eau ; à 0,75 m l'équilibre (poussée 18·(1 − d/0,75)
			/// contre 6 m/s² de pesanteur dans l'eau) tient le centre à ≈ 0,5 m sous la surface :
			/// épaules au ras de l'eau, bras de la nage dans l'eau, tête dehors.
			float waterSurfaceBreachingDepth = 0.75f;
			/// Poussée d'Archimède (m/s²) : sans « plonger » enfoncé, le nageur remonte
			/// vers la surface depuis n'importe quelle profondeur (avant : il coulait au
			/// fond des eaux profondes — mer, grands lacs). Doit dépasser
			/// |gravity| × waterGravityMultiplier (6 m/s² avec gravity = −20) : 10 m/s²
			/// donnent une remontée nette de ~4 m/s², vitesse limite ~1,6 m/s.
			float waterBuoyancyAccel = 10.0f;
			/// Amortissement vertical dans l'eau (1/s) : pas de rebond à la surface.
			float waterVerticalDamping = 2.5f;
			/// Playtest CTL-10 (25/12/2026, 207 bascules nage / chute en 67 s de traversée d'un lac) :
			/// le même seuil (centre au ras de la surface) servait à entrer dans l'eau et à en sortir.
			/// Un nageur reste en nage tant que son centre n'est pas à plus de cette hauteur (m)
			/// au-dessus de la surface, sans saut ni sol sous les pieds.
			float waterExitMarginM = 0.35f;

			// Flying parameters (optional).
			bool enableFlying = true;
			float flyVerticalControlAccel = 25.0f; ///< m/s^2 toward vertical intent while flying
			float flyMaxStamina = 1.0f; ///< seconds of flight stamina (simplified)
			float flyStaminaDrainPerSec = 1.0f; ///< stamina drain while flying

			IWorldCollider::Capsule capsule{};
		};

		CharacterController();
		explicit CharacterController(const Config& cfg);
		~CharacterController();

		bool Init(const engine::math::Vec3& startCenter);

		/// Updates position and velocity using sweeps (capsule vs world).
		/// \return true if update succeeded; false on invalid inputs.
		bool Update(float dt, const MoveInput& input, const IWorldCollider& world);

		bool IsGrounded() const { return m_isGrounded; }
		/// True quand le controller est en mode nage (immersion detectee par
		/// IWorldCollider::QueryWater). Consomme par la state machine d'anim.
		bool IsInWater() const { return m_mode == MovementMode::Water; }
		/// Playtest FLY-01 (21/12/2026) — vrai en vol (vol de maître de jeu /fly compris) : l'avatar
		/// joue alors sa pose d'attente au lieu de la chute (bras en T).
		bool IsFlying() const { return m_mode == MovementMode::Fly; }
		engine::math::Vec3 GetPosition() const { return m_positionCenter; }
		/// Monde « Royaumes » : déplace le personnage de (dx, dz) m SANS toucher à
		/// son état (vitesse, sol, saut, esquive) — changement d'origine de rendu.
		void Translate(float dx, float dz) { m_positionCenter.x += dx; m_positionCenter.z += dz; }
		/// Mur invisible : replace le personnage en (x, z) en gardant Y et l'état
		/// vertical ; la vitesse horizontale est annulée.
		void BlockHorizontalAt(float x, float z) { m_positionCenter.x = x; m_positionCenter.z = z; m_velocity.x = 0.0f; m_velocity.z = 0.0f; }
		/// v1.0.125 — à bord d'un bateau : pose le personnage en \p center (centre de la
		/// capsule, repère de rendu) SUR le pont, immobile et au sol (l'Engine déplace le
		/// personnage dans le repère du bateau ; aucune physique terrain / eau à bord).
		void PlaceOnPlatform(const engine::math::Vec3& center)
		{
			m_positionCenter = center;
			m_velocity = engine::math::Vec3(0.0f, 0.0f, 0.0f);
			m_isGrounded = true;
			m_mode = MovementMode::Ground;
		}
		engine::math::Vec3 GetVelocity() const { return m_velocity; }
		IWorldCollider::Capsule GetCapsule() const { return m_capsule; }

		/// Roadmap-2 (2026-07-19) — écrase les vitesses de déplacement par les
		/// valeurs AUTORITAIRES du serveur (PlayerStats kind 79 : base classe
		/// + équipement + buffs d'auras). Appelée chaque frame par l'Engine
		/// (idempotente, valeurs ignorées si <= 0). Les autres paramètres
		/// (gravité, saut, esquive…) restent ceux de la config locale.
		void SetMoveSpeeds(float walk, float run, float sprint)
		{
			if (walk > 0.0f)   m_cfg.walkSpeed = walk;
			if (run > 0.0f)    m_cfg.runSpeed = run;
			if (sprint > 0.0f) m_cfg.sprintSpeed = sprint;
		}

		/// ADM.1 — multiplicateur de vitesse de maître de jeu (/speed, monture ; 0 =
		/// gelé). Appliqué à la vitesse visée ET à l'accélération (une vitesse ×10 est
		/// atteinte aussi vite qu'une vitesse normale). Borné à [0, 20]. Appelée chaque
		/// frame par l'Engine (idempotente).
		void SetSpeedMultiplier(float multiplier)
		{
			m_speedMultiplier = multiplier < 0.0f ? 0.0f : (multiplier > 20.0f ? 20.0f : multiplier);
		}
		/// ADM.1 — vol de maître de jeu (/fly) : vol sans limite d'endurance, vitesse
		/// verticale pilotée directement (Espace / Accroupi), arrêt net sans touche.
		/// Le mode vol lui-même reste piloté par MoveInput::flyPressed.
		void SetGmFlight(bool enabled) { m_gmFlight = enabled; }

		/// Declenche une impulsion d'esquive (roulade) dans la direction XZ donnee.
		/// Pendant `dodgeDurationSec`, la vitesse horizontale est forcee a
		/// `dodgeSpeed` dans cette direction ; collision (sweep) et gravite restent
		/// appliquees (on peut rouler dans un mur / au bord d'une falaise). Sans
		/// effet si `dirXZ` est ~nul. Appele par l'Engine au passage en etat Roll.
		void ApplyDodgeImpulse(const engine::math::Vec3& dirXZ);

	private:
		static float DotXZ(const engine::math::Vec3& a, const engine::math::Vec3& b)
		{
			return a.x * b.x + a.z * b.z;
		}

		static engine::math::Vec3 ProjectOnPlane(const engine::math::Vec3& v, const engine::math::Vec3& n)
		{
			const float d = v.x * n.x + v.y * n.y + v.z * n.z;
			return engine::math::Vec3(v.x - d * n.x, v.y - d * n.y, v.z - d * n.z);
		}

		static bool IsWalkable(const engine::math::Vec3& normal, float maxSlopeCos)
		{
			return normal.y >= maxSlopeCos;
		}

		/// \param obstacleIsStair  L'obstacle buté est un escalier (SweepHit::stair) :
		///        autorise alors un step-up jusqu'à `maxClimb` (montée d'escalier).
		///        Sinon (mur, bâtiment, prop normal) le step-up est plafonné à
		///        `maxStep` pour ne PAS grimper les parois verticales (anti-« vol »).
		bool TryStepUp(const MoveInput& input, float dt, float timeRemaining,
			const IWorldCollider& world,
			const engine::math::Vec3& startPos,
			const engine::math::Vec3& horizontalDisp,
			const engine::math::Vec3& currentVel,
			bool obstacleIsStair,
			engine::math::Vec3& outPos,
			engine::math::Vec3& outVel,
			bool& outGrounded);

	private:
		Config m_cfg{};
		IWorldCollider::Capsule m_capsule{};
		enum class MovementMode
		{
			Ground,
			Air,
			Water,
			Fly
		};
		MovementMode m_mode = MovementMode::Air;
		float m_staminaSec = 0.0f;
		engine::math::Vec3 m_positionCenter{ 0.0f, 0.0f, 0.0f };
		engine::math::Vec3 m_velocity{ 0.0f, 0.0f, 0.0f };
		bool m_isGrounded = false;
		float m_timeSinceLeftGroundSec = 0.0f;
		float m_timeSinceJumpPressedSec = 999.0f; // invalid until jumpPressed occurs
		// Esquive en cours : temps restant (s) et direction XZ normalisee. Tant que
		// m_dodgeTimeRemaining > 0, la vitesse horizontale est forcee (cf. Update).
		float m_dodgeTimeRemaining = 0.0f;
		/// ADM.1 — multiplicateur de vitesse de MJ (1 = normal).
		float m_speedMultiplier = 1.0f;
		/// ADM.1 — vol de MJ sans endurance.
		bool m_gmFlight = false;
		engine::math::Vec3 m_dodgeDirXZ{ 0.0f, 0.0f, 0.0f };
	};
}

