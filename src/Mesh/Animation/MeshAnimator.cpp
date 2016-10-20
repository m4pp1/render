#include "stdafx.h"
#include "Mesh/Animation/MeshAnimator.h"
#include "Mesh/Animation/Skeleton.h"
#include "Mesh/Animation/Animation.h"
#include "Device.h"

MeshAnimator::MeshAnimator(Skeleton* skeleton)
    :   m_skeleton(skeleton) // tbh don't think we need this after construction complete
    ,   m_activeAnim(NULL)
    ,   m_time(0)
{
    Device* device = Device::Get();
    size_t numBones = skeleton->GetFlatBonesArray().size();
    assert(numBones < Device::MaxBonesPerMesh);
    UINT cbSize = (UINT)(sizeof(DirectX::XMMATRIX) * numBones);
    m_constantBuffer = device->CreateConstantBuffer(NULL, cbSize, true);
}

MeshAnimator::~MeshAnimator()
{
    //TODO: how to free this?
    //delete m_constantBuffer;
}

void MeshAnimator::Update(float dt)
{
    m_time = fmodf(m_time + dt, m_activeAnim->m_duration);
    m_activeAnim->SetTime(m_time);

    m_skeleton->BuildWorldMatrix(); // TODO: this is a bit clunky, writing directly into the (supposedly shared) skeleton

    Device* device = Device::Get();
    DirectX::XMMATRIX* dstBoneMatrices = (DirectX::XMMATRIX*)device->Map(m_constantBuffer);
    const Skeleton::BoneVector& flatBonesArray = m_skeleton->GetFlatBonesArray();

    for (size_t i = 0; i < flatBonesArray.size(); ++i)
    {
        *dstBoneMatrices++ = DirectX::XMMatrixTranspose( // transpose; because cpu matrices are row major, while HLSL matrices are column major (alt: declare g_boneMatrix as 'row_major matrix')
            flatBonesArray[i]->GetInverseBindMatrix() * flatBonesArray[i]->GetGlobalMatrix());
    }
    device->Unmap(m_constantBuffer);
}

void MeshAnimator::PreRender(Device* device)
{
    device->SetVertexConstantBuffer(m_constantBuffer, Device::SkinningVertexSlot);
}
