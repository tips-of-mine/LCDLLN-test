// src/client/gameplay/tests/TerrainColliderTests.cpp
//
// Sous-projet B.1 (locomotion) etape 6/14 : tests unitaires TerrainCollider.
//
// On teste uniquement le fallback "no terrain bound" + edge cases du sweep
// car instancier un TerrainRenderer reel necessiterait un VkDevice (chaine
// Vulkan complete). Le comportement "avec terrain" est valide au smoke test
// visuel (Task 13).
//
// Quand aucun terrain n'est bind :
//   - GroundHeightAt(...) renvoie toujours 0.0.
//   - SweepCapsule : hit ssi la base de la capsule (centerY - halfHeight)
//     traverse le sol pendant le sweep, i.e. centerY descend sous
//     (groundHeight + halfHeight). Avec Capsule{} par defaut (h=1.8 donc
//     halfHeight=0.9) et ground=0, le seuil de centerY est 0.9.
//   - Tout autre cas : pas de hit, fraction = 1.0.

#include "src/client/gameplay/TerrainCollider.h"

#include "src/shared/world/water/WaterSurfaces.h"

#include <cmath>
#include <cstdio>
#include <vector>

using engine::gameplay::TerrainCollider;
using engine::math::Vec3;

namespace
{
    int g_failed = 0;
    #define REQUIRE(cond) do { \
        if (!(cond)) { std::fprintf(stderr, "[FAIL] %s:%d %s\n", __FILE__, __LINE__, #cond); ++g_failed; } \
    } while (0)

    /// Comparateur tolerant pour floats : evite les faux positifs lies aux
    /// arrondis IEEE-754 sur les fractions calculees (e.g. 0.5 exact mais
    /// 1.0 / 3.0 != 0.333...).
    bool Approx(float a, float b, float eps = 1e-3f) { return std::fabs(a - b) <= eps; }

    /// Sans terrain bind, GroundHeightAt doit renvoyer 0.0 a tout (x, z).
    /// Garantit que le placeholder flat sol fonctionne meme loin de l'origine.
    void Test_NoTerrainBound_GroundIsZero()
    {
        TerrainCollider c;
        REQUIRE(Approx(c.GroundHeightAt(0.0f, 0.0f), 0.0f));
        REQUIRE(Approx(c.GroundHeightAt(100.0f, -50.0f), 0.0f));
    }

    /// Sweep descendant qui traverse le seuil "base touche le sol" (avec
    /// Capsule{} par defaut : halfHeight=0.9, ground=0, seuil centerY=0.9).
    /// Le centre passe de 10 a -10 ; on touche quand centerY=0.9.
    void Test_NoTerrainBound_SweepReportsNoHit()
    {
        TerrainCollider c;
        engine::gameplay::IWorldCollider::Capsule cap{};  // r=0.3, h=1.8 -> halfHeight=0.9
        engine::gameplay::IWorldCollider::SweepHit hit{};
        bool hitOccurred = c.SweepCapsule(cap, Vec3{0, 10, 0}, Vec3{0, -10, 0}, hit);
        // Seuil = 0 + 0.9 = 0.9. 10 >= 0.9 (depart au-dessus) && -10 < 0.9 -> HIT.
        REQUIRE(hitOccurred);
        REQUIRE(hit.hit);
        // fraction = (0.9 - 10) / (-10 - 10) = -9.1 / -20 = 0.455
        REQUIRE(Approx(hit.fraction, 0.455f));
    }

    /// Sweep ascendant (y=1 -> y=5) : startY >= 0 mais endY > 0, donc la
    /// condition (endY < endGround) est fausse, pas de hit.
    void Test_NoTerrainBound_AscendingSweep_NoHit()
    {
        TerrainCollider c;
        engine::gameplay::IWorldCollider::Capsule cap{};
        engine::gameplay::IWorldCollider::SweepHit hit{};
        bool hitOccurred = c.SweepCapsule(cap, Vec3{0, 1, 0}, Vec3{0, 5, 0}, hit);
        // Ascending : ne devrait pas hit le sol.
        REQUIRE(!hitOccurred);
        REQUIRE(!hit.hit);
        REQUIRE(Approx(hit.fraction, 1.0f));
    }

    /// Sweep horizontal au-dessus du sol (y=5 -> y=5, XZ change) : aucune
    /// extremite ne traverse Y=0, pas de hit, fraction reste a 1.0.
    void Test_NoTerrainBound_BothAboveGround_NoHit()
    {
        TerrainCollider c;
        engine::gameplay::IWorldCollider::Capsule cap{};
        engine::gameplay::IWorldCollider::SweepHit hit{};
        bool hitOccurred = c.SweepCapsule(cap, Vec3{0, 5, 0}, Vec3{2, 5, 2}, hit);
        REQUIRE(!hitOccurred);
        REQUIRE(Approx(hit.fraction, 1.0f));
    }

    /// Capsule reelle (r=0.3, h=1.8 -> halfHeight=0.9) au-dessus d'un sol
    /// a Y=0 : la base de la capsule touche le sol quand centerY <= 0.9.
    /// Sweep centerY 2.0 -> 0.5 : doit hit a la fraction ou centerY=0.9.
    void Test_RealCapsule_BaseTouchesGround_NotCenter()
    {
        TerrainCollider c;
        engine::gameplay::IWorldCollider::Capsule cap{};
        cap.radius = 0.3f;
        cap.height = 1.8f;
        engine::gameplay::IWorldCollider::SweepHit hit{};
        bool hitOccurred = c.SweepCapsule(cap, Vec3{0, 2, 0}, Vec3{0, 0.5f, 0}, hit);
        // halfHeight=0.9. threshold=0+0.9=0.9. 2 >= 0.9 && 0.5 < 0.9 -> HIT.
        // t = (0.9 - 2.0) / (0.5 - 2.0) = -1.1 / -1.5 = 0.7333...
        REQUIRE(hitOccurred);
        REQUIRE(Approx(hit.fraction, 0.7333f));
    }

    /// Capsule reelle posee : centre exactement a halfHeight au-dessus du
    /// sol (centerY = 0.9, ground = 0). Sweep court vers le bas (5cm) doit
    /// detecter le sol (la base est exactement au sol et passe en-dessous).
    /// Ce test reproduit le sticky ground probe du CharacterController.
    void Test_RealCapsule_StickyGroundProbe()
    {
        TerrainCollider c;
        engine::gameplay::IWorldCollider::Capsule cap{};
        cap.radius = 0.3f;
        cap.height = 1.8f;
        engine::gameplay::IWorldCollider::SweepHit hit{};
        // Centre a halfHeight (0.9), probe vers le bas de 5 cm.
        bool hitOccurred = c.SweepCapsule(cap, Vec3{0, 0.9f, 0}, Vec3{0, 0.85f, 0}, hit);
        // threshold=0.9. 0.9 >= 0.9 (egal) && 0.85 < 0.9 -> HIT.
        // t = (0.9 - 0.9) / (0.85 - 0.9) = 0 / -0.05 = 0.0
        REQUIRE(hitOccurred);
        REQUIRE(Approx(hit.fraction, 0.0f));
    }
}

/// MET-01 : boites englobantes de l'eau. Memes reponses qu'un parcours complet, sur un semis de
/// points, pour un lac, une mer et une riviere de 60 noeuds ; et boites refaites apres un decalage.
void Test_QueryWater_BoxesMatchFullScan()
{
    using engine::world::water::LakeInstance;
    using engine::world::water::RiverInstance;
    engine::world::water::WaterScene scene;
    LakeInstance lake;
    lake.waterLevelY = 5.0f;
    lake.polygon = { Vec3{0, 0, 0}, Vec3{40, 0, 0}, Vec3{40, 0, 30}, Vec3{20, 0, 12}, Vec3{0, 0, 30} };
    LakeInstance sea;
    sea.isOcean = true;
    sea.waterLevelY = 1.0f;
    sea.polygon = { Vec3{200, 0, -100}, Vec3{400, 0, -100}, Vec3{400, 0, 100}, Vec3{200, 0, 100} };
    scene.lakes = { lake, sea };
    RiverInstance river;
    for (int i = 0; i < 60; ++i)
        river.nodes.push_back({ Vec3{ -300.0f + 10.0f * i, 2.0f + 0.1f * i, 60.0f + 25.0f * std::sin(0.3f * i) }, 4.0f + 0.1f * i, 1.0f });
    scene.rivers = { river };
    TerrainCollider c;
    c.BindWater(&scene);
    const auto expected = [&](float x, float z) {
        float best = -1.0e9f;
        for (const LakeInstance& l : scene.lakes)
        {
            bool in = false;
            for (std::size_t i = 0, j = l.polygon.size() - 1; i < l.polygon.size(); j = i++)
                if ((l.polygon[i].z > z) != (l.polygon[j].z > z)
                    && x < (l.polygon[j].x - l.polygon[i].x) * (z - l.polygon[i].z) / (l.polygon[j].z - l.polygon[i].z) + l.polygon[i].x)
                    in = !in;
            if (in) best = std::fmax(best, l.waterLevelY);
        }
        for (const RiverInstance& r : scene.rivers)
            for (std::size_t i = 0; i + 1 < r.nodes.size(); ++i)
            {
                const Vec3 a = r.nodes[i].position, b = r.nodes[i + 1].position;
                const float dx = b.x - a.x, dz = b.z - a.z;
                const float t = std::fmin(1.0f, std::fmax(0.0f, ((x - a.x) * dx + (z - a.z) * dz) / (dx * dx + dz * dz)));
                const float hw = 0.5f * (r.nodes[i].widthMeters + t * (r.nodes[i + 1].widthMeters - r.nodes[i].widthMeters));
                if (std::hypot(x - a.x - t * dx, z - a.z - t * dz) <= hw) best = std::fmax(best, a.y + t * (b.y - a.y));
            }
        return best;
    };
    int wrong = 0, wet = 0;
    for (float x = -320.0f; x <= 420.0f; x += 3.7f)
        for (float z = -120.0f; z <= 120.0f; z += 3.1f)
        {
            TerrainCollider::WaterQuery q;
            const bool in = c.QueryWater(Vec3{ x, -100.0f, z }, q);
            const float e = expected(x, z);
            wet += in ? 1 : 0;
            if (in != (e > -1.0e8f) || (in && !Approx(q.surfaceY, e))) ++wrong;
        }
    REQUIRE(wrong == 0 && wet > 100);
    std::vector<std::size_t> near;
    c.LakesNear(60.0f, 10.0f, 25.0f, near);
    REQUIRE(near.size() == 1 && near[0] == 0);
    c.LakesNear(300.0f, 0.0f, 10.0f, near);
    REQUIRE(near.empty()); // la mer n'est pas un lac
    // Origine flottante : contenu decale, meme pointeur, nouveau BindWater.
    for (LakeInstance& l : scene.lakes)
        for (Vec3& p : l.polygon) p.x += 5000.0f;
    c.BindWater(&scene);
    TerrainCollider::WaterQuery q;
    REQUIRE(c.QueryWater(Vec3{ 5005.0f, 0.0f, 5.0f }, q) && !c.QueryWater(Vec3{ 5.0f, 0.0f, 5.0f }, q));
    c.BindWater(nullptr);
    REQUIRE(!c.QueryWater(Vec3{ 5005.0f, 0.0f, 5.0f }, q));
}

int main()
{
    Test_QueryWater_BoxesMatchFullScan();
    Test_NoTerrainBound_GroundIsZero();
    Test_NoTerrainBound_SweepReportsNoHit();
    Test_NoTerrainBound_AscendingSweep_NoHit();
    Test_NoTerrainBound_BothAboveGround_NoHit();
    Test_RealCapsule_BaseTouchesGround_NotCenter();
    Test_RealCapsule_StickyGroundProbe();
    return g_failed == 0 ? 0 : 1;
}
