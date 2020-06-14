#include "stdafx.h"
#include "Renderer/Mesh/Animation/AnimationChannel.h"
#include "Renderer/Mesh/Animation/Skeleton.h"
#include "contrib/glm/ext/quaternion_common.hpp"
#include "Maths/MiscGLM.h"
#ifdef ANDROID
// TODO: we can't use skeletal animation atm anyway, but also i haven't imported contrib/assimp
#else
#include "contrib/assimp/include/scene.h"
#endif

AnimationChannel::AnimationChannel(SkeletonBone* bone, const PosKeys* posKeys, const RotKeys* rotKeys, const ScaleKeys* scaleKeys)
    :   m_bone(bone)
    ,   m_posKeys(posKeys)
    ,   m_rotKeys(rotKeys)
    ,   m_scaleKeys(scaleKeys)
{
}
AnimationChannel::~AnimationChannel()
{
    delete m_posKeys;
    delete m_rotKeys;
    delete m_scaleKeys;
}

glm::vec3 VectorInterpolator(const glm::vec3 from, const glm::vec3 to, float lerp)
{
    return glm::lerp(from, to, lerp);
}

glm::quat QuatInterpolator(const glm::quat from, const glm::quat to, float lerp)
{
    return glm::slerp(from, to, lerp);
}

// turns out assimp already has a function to build the rotation matrix for you
// this was equivalent to 'DirectX::XMMatrixTranspose(DirectX::XMMatrixRotationQuaternion(rot))'
// which was what i had been using before
// TODO: clearly we can improve on this, and remove the dependency
static void BuildRotationMatrix(const glm::quat& rot, glm::matrix& rotMatrix)
{
#ifdef ANDROID
    assert(false);
#else
    aiQuaternion quat(rot.w, rot.x, rot.y, rot.z);
    aiMatrix3x3 matrix33 = quat.GetMatrix();
    rotMatrix = glm::identity_matrix();
    rotMatrix[0][0] = matrix33.a1;
    rotMatrix[0][1] = matrix33.a2;
    rotMatrix[0][2] = matrix33.a3;
    rotMatrix[1][0] = matrix33.b1;
    rotMatrix[1][1] = matrix33.b2;
    rotMatrix[1][2] = matrix33.b3;
    rotMatrix[2][0] = matrix33.c1;
    rotMatrix[2][1] = matrix33.c2;
    rotMatrix[2][2] = matrix33.c3;
#endif
}

void AnimationChannel::SetBoneMatrixForTime(glm::matrix& boneMatrix, float time, float totalTime) const
{
    glm::vec3 pos = m_posKeys->GetValue(time, VectorInterpolator);
    glm::quat rot = m_rotKeys->GetValue(time, QuatInterpolator);
    glm::vec3 sca = m_scaleKeys->GetValue(time, VectorInterpolator);

    // TODO: this could definitely be more efficient
    glm::matrix posMatrix = glm::translate(pos);
    glm::matrix rotMatrix;
    BuildRotationMatrix(rot, rotMatrix);
    glm::matrix scaMatrix = glm::scale(glm::identity_matrix(), sca);

    //  NOTE: this is the order AssImp data requires
    boneMatrix = glm::mul(glm::mul(scaMatrix, rotMatrix), posMatrix);
}

