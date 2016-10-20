#include "stdafx.h"
#include "Mesh/Animation/MeshAnimator.h"
#include "Mesh/Animation/Skeleton.h"
#include "Mesh/Animation/Animation.h"
#include "Buffer/ConstantBuffer.h"
#include "Device.h"

MeshAnimator::MeshAnimator(Skeleton* skeleton)
    :   m_skeleton(skeleton) // tbh don't think we need this after construction complete
    ,   m_activeAnim(NULL)
    ,   m_time(0)
{
    Device* device = Device::Get();
    size_t numBones = skeleton->GetFlatBonesArray().size();
    assert(numBones < Device::MaxBonesPerMesh);
    UINT cbSize = (UINT)(sizeof(DirectX::XMMATRIX) * Device::MaxBonesPerMesh); // NOTE: could be numBones, but changed to Device::MaxBonesPerMesh to avoid dx errors
    m_constantBuffer = device->CreateConstantBuffer(std::string("boneCB"), NULL, cbSize, true);
}

MeshAnimator::~MeshAnimator()
{
    delete m_constantBuffer;
}

void MeshAnimator::BuildFlatBoneWorldMatrices(std::vector<DirectX::XMMATRIX>& flatBoneWorldMatrix, SkeletonBone* bone, const DirectX::XMMATRIX& parentMatrix) const
{
    DirectX::XMMATRIX globalMatrix = bone->GetLocalMatrix() * parentMatrix;
    size_t boneIndex = bone->GetBoneIndex();

    if (boneIndex != SkeletonBone::InvalidBoneIndex)
        flatBoneWorldMatrix[boneIndex] = globalMatrix;

    const SkeletonBone::BoneVector& children = bone->GetChildren();
    for(SkeletonBone::BoneVector::const_iterator iter = children.begin(); iter != children.end(); ++iter)
    {
        BuildFlatBoneWorldMatrices(flatBoneWorldMatrix, *iter, globalMatrix);
    }
}

void MeshAnimator::Update(float dt)
{
    m_time = fmodf(m_time + dt, m_activeAnim->m_duration);
    m_activeAnim->SetTime(m_time);

    Device* device = Device::Get();
    DirectX::XMMATRIX* dstBoneMatrices = (DirectX::XMMATRIX*)device->Map(m_constantBuffer);
    const Skeleton::BoneVector& flatBonesArray = m_skeleton->GetFlatBonesArray();

    std::vector<DirectX::XMMATRIX> flatBoneWorldMatrix(flatBonesArray.size());
    BuildFlatBoneWorldMatrices(flatBoneWorldMatrix, m_skeleton->GetRoot(), DirectX::XMMatrixIdentity());

    for (size_t i = 0; i < flatBonesArray.size(); ++i)
    {
        *dstBoneMatrices++ = DirectX::XMMatrixTranspose( // transpose; because cpu matrices are row major, while HLSL matrices are column major (alt: declare g_boneMatrix as 'row_major matrix')
            flatBonesArray[i]->GetInverseBindMatrix() * flatBoneWorldMatrix[i]);
    }
    device->Unmap(m_constantBuffer);
}

void MeshAnimator::PreRender(Device* device)
{
    device->SetVertexConstantBuffer(m_constantBuffer, Device::SkinningVertexSlot);
}
