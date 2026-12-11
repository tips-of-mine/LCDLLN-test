#include "src/client/render/skinned/AnimationSampler.h"

#include <cmath>

namespace engine::render::skinned
{

/// Compose une matrice TRS (Translation * Rotation * Scale) column-major
/// compatible Vulkan/OpenGL.
///
/// Le scale est applique sur les colonnes 0/1/2 de la matrice de rotation
/// (chaque colonne represente l'axe transforme), la translation occupe
/// la colonne 3 (m[12..14]) et m[15] = 1.
///
/// \param t Translation locale.
/// \param r Rotation locale (quaternion unitaire ; ToMat4 produit une matrice avec colonne 3 nulle).
/// \param s Scale local (applique par axe sur les colonnes de rotation).
engine::math::Mat4 AnimationSampler::ComposeTRS(const engine::math::Vec3& t,
                                                 const engine::math::Quat& r,
                                                 const engine::math::Vec3& s)
{
    engine::math::Mat4 rot = r.ToMat4();
    // Mat4 column-major : colonne k = m[k*4 .. k*4+3]. Scale par axe.
    rot.m[0] *= s.x; rot.m[1] *= s.x; rot.m[2] *= s.x;
    rot.m[4] *= s.y; rot.m[5] *= s.y; rot.m[6] *= s.y;
    rot.m[8] *= s.z; rot.m[9] *= s.z; rot.m[10] *= s.z;
    // Colonne 3 = translation.
    rot.m[12] = t.x; rot.m[13] = t.y; rot.m[14] = t.z;
    rot.m[15] = 1.0f;
    return rot;
}

void AnimationSampler::DecomposeTRS(const engine::math::Mat4& m,
                                    engine::math::Vec3& translation,
                                    engine::math::Quat& rotation,
                                    engine::math::Vec3& scale)
{
    translation = engine::math::Vec3{m.m[12], m.m[13], m.m[14]};
    // Colonnes 0..2 = axes locaux mis a l'echelle (column-major).
    const float sx = std::sqrt(m.m[0] * m.m[0] + m.m[1] * m.m[1] + m.m[2] * m.m[2]);
    const float sy = std::sqrt(m.m[4] * m.m[4] + m.m[5] * m.m[5] + m.m[6] * m.m[6]);
    const float sz = std::sqrt(m.m[8] * m.m[8] + m.m[9] * m.m[9] + m.m[10] * m.m[10]);
    scale = engine::math::Vec3{sx, sy, sz};
    if (sx < 1e-8f || sy < 1e-8f || sz < 1e-8f) {
        rotation = engine::math::Quat::Identity();
        return;
    }
    // Matrice de rotation r[ligne][colonne] (colonnes normalisees).
    const float r00 = m.m[0] / sx, r10 = m.m[1] / sx, r20 = m.m[2] / sx;
    const float r01 = m.m[4] / sy, r11 = m.m[5] / sy, r21 = m.m[6] / sy;
    const float r02 = m.m[8] / sz, r12 = m.m[9] / sz, r22 = m.m[10] / sz;
    // Conversion standard (Shepperd) : branche sur le plus grand terme diagonal.
    engine::math::Quat q{};
    const float trace = r00 + r11 + r22;
    if (trace > 0.0f) {
        const float s = std::sqrt(trace + 1.0f) * 2.0f;
        q.w = 0.25f * s;
        q.x = (r21 - r12) / s;
        q.y = (r02 - r20) / s;
        q.z = (r10 - r01) / s;
    } else if (r00 > r11 && r00 > r22) {
        const float s = std::sqrt(1.0f + r00 - r11 - r22) * 2.0f;
        q.w = (r21 - r12) / s;
        q.x = 0.25f * s;
        q.y = (r01 + r10) / s;
        q.z = (r02 + r20) / s;
    } else if (r11 > r22) {
        const float s = std::sqrt(1.0f + r11 - r00 - r22) * 2.0f;
        q.w = (r02 - r20) / s;
        q.x = (r01 + r10) / s;
        q.y = 0.25f * s;
        q.z = (r12 + r21) / s;
    } else {
        const float s = std::sqrt(1.0f + r22 - r00 - r11) * 2.0f;
        q.w = (r10 - r01) / s;
        q.x = (r02 + r20) / s;
        q.y = (r12 + r21) / s;
        q.z = 0.25f * s;
    }
    const float n = std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
    rotation = (n > 1e-8f) ? engine::math::Quat{q.x / n, q.y / n, q.z / n, q.w / n}
                           : engine::math::Quat::Identity();
}

std::vector<engine::math::Mat4> AnimationSampler::SamplePose(const Skeleton& skeleton,
                                                              const AnimationClip& clip,
                                                              float t)
{
    std::vector<engine::math::Mat4> locals(skeleton.bones.size());
    for (size_t i = 0; i < skeleton.bones.size(); ++i) {
        const Bone& b = skeleton.bones[i];

        // Valeurs de repli = bind pose du bone (translation, rotation, echelle).
        // FIX.22 : la rotation retombait sur l'identite ; les clips de la
        // bibliotheque UE5 qui n'animent pas la rotation du bassin (assis)
        // couchaient alors tout le corps.
        engine::math::Vec3 bindT{}, bindS{1.0f, 1.0f, 1.0f};
        engine::math::Quat bindR = engine::math::Quat::Identity();
        DecomposeTRS(b.bindLocal, bindT, bindR, bindS);

        engine::math::Vec3 tr = bindT;
        engine::math::Quat ro = bindR;
        engine::math::Vec3 sc = bindS;

        if (i < clip.tracks.size()) {
            const BoneTracks& trk = clip.tracks[i];
            tr = InterpolateKeyframes(trk.translation, t, bindT);
            ro = InterpolateKeyframes(trk.rotation, t, bindR);
            sc = InterpolateKeyframes(trk.scale, t, bindS);
        }

        locals[i] = ComposeTRS(tr, ro, sc);
    }
    return locals;
}

bool AnimationSampler::BoneModelPosition(const Skeleton& skeleton,
                                         const AnimationClip& clip,
                                         float t,
                                         int boneIndex,
                                         engine::math::Vec3& outPosition)
{
    if (boneIndex < 0 || static_cast<size_t>(boneIndex) >= skeleton.bones.size())
        return false;
    const std::vector<engine::math::Mat4> globals = ComputeGlobalMatrices(skeleton, SamplePose(skeleton, clip, t));
    const engine::math::Mat4& g = globals[static_cast<size_t>(boneIndex)];
    outPosition = engine::math::Vec3{g.m[12], g.m[13], g.m[14]};
    return true;
}

std::vector<engine::math::Mat4> AnimationSampler::ComputeGlobalMatrices(const Skeleton& skeleton,
                                                                         const std::vector<engine::math::Mat4>& locals)
{
    std::vector<engine::math::Mat4> globals(skeleton.bones.size());
    for (size_t i = 0; i < skeleton.bones.size(); ++i) {
        const int parent = skeleton.bones[i].parentIndex;
        if (parent < 0) {
            globals[i] = locals[i];
        } else {
            globals[i] = globals[parent] * locals[i];
        }
    }
    return globals;
}

std::vector<engine::math::Mat4> AnimationSampler::ComputeFinalMatrices(const Skeleton& skeleton,
                                                                        const std::vector<engine::math::Mat4>& globals)
{
    std::vector<engine::math::Mat4> finals(skeleton.bones.size());
    for (size_t i = 0; i < skeleton.bones.size(); ++i) {
        finals[i] = globals[i] * skeleton.bones[i].inverseBindGlobal;
    }
    return finals;
}

}  // namespace engine::render::skinned
