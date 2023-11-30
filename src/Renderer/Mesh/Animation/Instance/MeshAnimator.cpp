#include "stdafx.h"
#include "Renderer/Mesh/Animation/Instance/MeshAnimator.h"
#include "Renderer/Mesh/Animation/Skeleton.h"
#include "Renderer/Mesh/Animation/AnimationSet.h"
#include "Renderer/Mesh/Animation/Animation.h"
#include "RenderAPI/Base/Buffer/StructuredBuffer.h"
#include "RenderAPI/Device.h"
#include "Maths/MiscGLM.h"

MeshAnimator::MeshAnimator(const Skeleton* skeleton, const AnimationSet* animationSet)
    :   m_skeleton(skeleton)
    ,   m_animationSet(new AnimationSet(skeleton))
    ,   m_activeAnim(NULL)
    ,   m_time(0)
{
    Device* device = Device::Get();

    size_t numBones = skeleton->GetFlatBonesArray().size();
    assert(numBones < Device::MaxBonesPerMesh);
    m_boneMatrices = device->CreateStructuredBuffer(std::string("boneCB"), nullptr, Device::GlobalBufferType_BoneMatrices, (uint)sizeof(glm::matrix), (uint)numBones, true);

    m_flatBoneLocalMatrix.resize(numBones);
    m_flatBoneWorldMatrix.resize(numBones);

    skeleton->InitialPopulateFlatBoneLocalMatrixArray(m_flatBoneLocalMatrix);

    if (animationSet)
        ImportAnimations(animationSet);

    if (m_animationSet->GetNumAnimations())
        SetAnimation(0);
}

MeshAnimator::~MeshAnimator()
{
    delete m_boneMatrices;
}

void MeshAnimator::ImportAnimations(const AnimationSet* otherAnimationSet)
{
    for (size_t i = 0; i < otherAnimationSet->GetNumAnimations(); ++i)
    {
        const Animation* animation = otherAnimationSet->GetAnimation(i);
        m_animationSet->AddAnimation(animation);
    }
}

void MeshAnimator::SetAnimation(const size_t index)
{
    m_activeAnim = m_animationSet->GetAnimation(index);
}

void MeshAnimator::Update(float dt)
{
    if (m_activeAnim)
    {
        m_time = fmodf(m_time + dt, m_activeAnim->GetDuration());
        m_activeAnim->UpdateBonesForTime(m_flatBoneLocalMatrix, m_time);
    }

    BuildFlatBoneWorldMatrices(m_skeleton->GetRoot(), glm::identity_matrix());

    Device* device = Device::Get();

    glm::matrix* dstBoneMatrices = (glm::matrix*)device->Map(m_boneMatrices);
    {
        const Skeleton::BoneVector& flatBonesArray = m_skeleton->GetFlatBonesArray();

        for (size_t i = 0; i < flatBonesArray.size(); ++i)
        {
            *dstBoneMatrices++ = glm::transpose( // transpose; because cpu matrices are row major, while HLSL matrices are column major (alt: declare g_boneMatrix as 'row_major matrix')
                glm::mul(flatBonesArray[i]->GetInverseBindMatrix(), m_flatBoneWorldMatrix[i]));
        }
    }
    device->Unmap(m_boneMatrices);
}

void MeshAnimator::BuildFlatBoneWorldMatrices(SkeletonBone* bone, const glm::matrix& parentMatrix)
{
    size_t boneIndex = bone->GetBoneIndex();
    const glm::matrix& localMatrix = m_flatBoneLocalMatrix[boneIndex];

    glm::matrix globalMatrix = glm::mul(localMatrix, parentMatrix);
    m_flatBoneWorldMatrix[boneIndex] = globalMatrix;

    const SkeletonBone::BoneVector& children = bone->GetChildren();
    for (SkeletonBone::BoneVector::const_iterator iter = children.begin(); iter != children.end(); ++iter)
    {
        BuildFlatBoneWorldMatrices(*iter, globalMatrix);
    }
}

void MeshAnimator::DebugRender(Device* device, const glm::matrix& matrix, const float scale)
{
    m_skeleton->DebugRender(m_flatBoneLocalMatrix, matrix, scale);
}
