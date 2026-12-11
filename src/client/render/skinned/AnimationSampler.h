#pragma once

#include "src/client/render/skinned/AnimationClip.h"
#include "src/client/render/skinned/Skeleton.h"
#include "src/shared/math/Math.h"

#include <vector>

namespace engine::render::skinned
{

/// Echantillonneur de pose : combine un Skeleton et un AnimationClip pour
/// produire les matrices locales (puis globales, puis finales) a un instant t.
///
/// Conception en trois etapes pour faciliter le debug et permettre des
/// optimisations futures (ex. cache des matrices globales) :
///   1) SamplePose          : echantillonne les keyframes -> matrices locales TRS.
///   2) ComputeGlobalMatrices (tache 6) : applique la hierarchie parent->enfant.
///   3) ComputeFinalMatrices  (tache 7) : multiplie par inverseBindGlobal pour
///      obtenir les matrices a uploader au shader de skinning.
class AnimationSampler
{
public:
    /// Echantillonne le clip a l'instant t (secondes) et renvoie une matrice
    /// locale 4x4 par bone (taille = skeleton.bones.size()).
    ///
    /// Pour chaque bone, compose une matrice TRS a partir des keyframes des trois
    /// canaux (translation / rotation / scale). Si un canal est absent (track
    /// vide), retombe sur une valeur par defaut :
    ///   - translation : translation de bindLocal (bind pose)
    ///   - rotation    : rotation de bindLocal (bind pose)
    ///   - scale       : echelle de bindLocal (bind pose)
    /// (FIX.22, 11/12/2026 : la rotation retombait sur l'identite ; un clip qui
    /// n'anime pas la rotation du bassin — Sitting_Idle_Loop de la bibliotheque
    /// UE5 — couchait alors le personnage sur le dos.)
    ///
    /// \param skeleton Squelette de reference (definit le nombre de bones et la bind pose).
    /// \param clip     Clip d'animation. Si clip.tracks.size() < bones.size(), les bones
    ///                 sans piste prennent la valeur par defaut decrite ci-dessus.
    /// \param t        Instant d'echantillonnage en secondes. Hors-plage : InterpolateKeyframes clampe.
    /// \return Vecteur de matrices locales 4x4 (column-major), aligne sur skeleton.bones.
    static std::vector<engine::math::Mat4> SamplePose(const Skeleton& skeleton,
                                                       const AnimationClip& clip,
                                                       float t);

    // Walks the bone hierarchy (parent always before child) and returns global matrices.
    // Requires locals.size() == skeleton.bones.size().
    static std::vector<engine::math::Mat4> ComputeGlobalMatrices(const Skeleton& skeleton,
                                                                  const std::vector<engine::math::Mat4>& locals);

    // Multiplies each global matrix by the bone's inverse-bind matrix.
    // The result is what gets uploaded to the bone matrix SSBO.
    // Requires globals.size() == skeleton.bones.size().
    static std::vector<engine::math::Mat4> ComputeFinalMatrices(const Skeleton& skeleton,
                                                                 const std::vector<engine::math::Mat4>& globals);

    /// Decompose une matrice locale TRS (column-major, sans cisaillement) en
    /// translation, rotation (quaternion unitaire) et echelle par axe.
    /// Sert de valeur de repli aux canaux absents d'un clip (\ref SamplePose,
    /// AnimationCrossfade). Une echelle nulle sur un axe donne la rotation identite.
    static void DecomposeTRS(const engine::math::Mat4& m,
                             engine::math::Vec3& translation,
                             engine::math::Quat& rotation,
                             engine::math::Vec3& scale);

    /// Position du bone \p boneIndex dans le repere du squelette (origine du modele),
    /// pour le clip \p clip echantillonne a l'instant \p t. Sert a caler une pose
    /// sur un decor (FIX.22 : bassin de l'emote « Sit » pose sur l'assise).
    /// \return false si \p boneIndex est hors du squelette.
    static bool BoneModelPosition(const Skeleton& skeleton,
                                  const AnimationClip& clip,
                                  float t,
                                  int boneIndex,
                                  engine::math::Vec3& outPosition);

    // Composes a translation/rotation/scale triplet into a 4x4 matrix (column-major).
    // Used by SamplePose internally and by AnimationCrossfade for pose interpolation.
    static engine::math::Mat4 ComposeTRS(const engine::math::Vec3& translation,
                                          const engine::math::Quat& rotation,
                                          const engine::math::Vec3& scale);
};

}  // namespace engine::render::skinned
