#include "stdafx.h"
#include "Renderer/Mesh/Animation/Instance/MeshAnimator.h"
#include "Renderer/Mesh/Animation/Skeleton.h"
#include "Renderer/Mesh/Animation/AnimationSet.h"
#include "Renderer/Mesh/Animation/Animation.h"
#include "RenderAPI/Base/Buffer/ConstantBuffer.h"
#include "RenderAPI/Device.h"

MeshAnimator::MeshAnimator(const AnimationSet* animationSet)
    :   m_animationSet(animationSet)
    ,   m_activeAnim(NULL)
    ,   m_time(0)
{
    Device* device = Device::Get();
    const Skeleton* skeleton = m_animationSet->GetSkeleton();

    size_t numBones = skeleton->GetFlatBonesArray().size();
    assert(numBones < Device::MaxBonesPerMesh);
#ifdef SKINNING_USE_CONSTANT_BUFFER
    UINT cbSize = (UINT)(sizeof(DirectX::XMMATRIX) * Device::MaxBonesPerMesh); // NOTE: could be numBones, but changed to Device::MaxBonesPerMesh to avoid dx errors
    m_constantBuffer = device->CreateConstantBuffer(std::string("boneCB"), NULL, cbSize, true);
#else
    m_transposedBoneMatrix.resize(numBones);
#endif

    m_flatBoneLocalMatrix.resize(numBones);
    m_flatBoneWorldMatrix.resize(numBones);

    skeleton->InitialPopulateFlatBoneLocalMatrixArray(m_flatBoneLocalMatrix);

    SetAnimation(0);
}

MeshAnimator::~MeshAnimator()
{
#ifdef SKINNING_USE_CONSTANT_BUFFER
    delete m_constantBuffer;
#endif
}

void MeshAnimator::SetAnimation(const size_t index)
{
    m_activeAnim = m_animationSet->GetAnimation(index);
}

void MeshAnimator::Update(float dt)
{
    const Skeleton* skeleton = m_animationSet->GetSkeleton();

    m_time = fmodf(m_time + dt, m_activeAnim->GetDuration());
    m_activeAnim->UpdateBonesForTime(m_flatBoneLocalMatrix, m_time);

    BuildFlatBoneWorldMatrices(skeleton->GetRoot(), DirectX::XMMatrixIdentity());

    Device* device = Device::Get();
#ifdef SKINNING_USE_CONSTANT_BUFFER
    DirectX::XMMATRIX* dstBoneMatrices = (DirectX::XMMATRIX*)device->Map(m_constantBuffer);
#else
    DirectX::XMMATRIX* dstBoneMatrices = &m_transposedBoneMatrix[0];
#endif
    const Skeleton::BoneVector& flatBonesArray = skeleton->GetFlatBonesArray();

    for (size_t i = 0; i < flatBonesArray.size(); ++i)
    {
        *dstBoneMatrices++ = DirectX::XMMatrixTranspose( // transpose; because cpu matrices are row major, while HLSL matrices are column major (alt: declare g_boneMatrix as 'row_major matrix')
            flatBonesArray[i]->GetInverseBindMatrix() * m_flatBoneWorldMatrix[i]);
    }
#ifdef SKINNING_USE_CONSTANT_BUFFER
    device->Unmap(m_constantBuffer);
#endif
}

void MeshAnimator::BuildFlatBoneWorldMatrices(SkeletonBone* bone, const DirectX::XMMATRIX& parentMatrix)
{
    size_t boneIndex = bone->GetBoneIndex();
    const DirectX::XMMATRIX& localMatrix = m_flatBoneLocalMatrix[boneIndex];

    DirectX::XMMATRIX globalMatrix = localMatrix * parentMatrix;
    m_flatBoneWorldMatrix[boneIndex] = globalMatrix;

    const SkeletonBone::BoneVector& children = bone->GetChildren();
    for (SkeletonBone::BoneVector::const_iterator iter = children.begin(); iter != children.end(); ++iter)
    {
        BuildFlatBoneWorldMatrices(*iter, globalMatrix);
    }
}

void MeshAnimator::DebugRender(Device* device, const DirectX::XMMATRIX& matrix)
{
    m_animationSet->GetSkeleton()->DebugRender(m_flatBoneLocalMatrix, matrix);
}

void MeshAnimator::PreRender(Device* device)
{
#ifdef SKINNING_USE_CONSTANT_BUFFER
    device->SetVertexConstantBuffer(Device::VertexConstantBufferID_PerObjectBones, m_constantBuffer);
#else
    device->SetBoneMatrices(&m_transposedBoneMatrix[0], m_transposedBoneMatrix.size());
#endif
}
