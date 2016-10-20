#include "stdafx.h"
#include "Mesh/Animation/MeshAnimator.h"
#include "Mesh/Animation/Skeleton.h"
#include "Mesh/Animation/Animation.h"
#include "Device.h"

#include "contrib/assimp/include/scene.h"

bool IsAnimationChannelApplicable(Skeleton* skeleton, aiNodeAnim* channel)
{
    const aiString& channelNode = channel->mNodeName;

    if (skeleton->FindBone(channelNode.C_Str()))
        return true;

    return false;
}

bool IsAnimationApplicable(Skeleton* skeleton, aiAnimation* animation)
{
    for (unsigned int i = 0; i < animation->mNumChannels; ++i)
    {
        aiNodeAnim* channel = animation->mChannels[i];

        if (IsAnimationChannelApplicable(skeleton, channel))
            return true;
    }

    return false;
}

bool IsAnyAnimationApplicable(Skeleton* skeleton, const struct aiScene* srcScene)
{
    for (unsigned int i = 0; i < srcScene->mNumAnimations; ++i)
    {
        aiAnimation* animation = srcScene->mAnimations[i];

        if (IsAnimationApplicable(skeleton, animation))
            return true;
    }

    return false;
}

MeshAnimator* MeshAnimator::CreateMeshAnimator(Skeleton* skeleton, const struct aiScene* srcScene)
{
    if (IsAnyAnimationApplicable(skeleton, srcScene))
    {
        return new MeshAnimator(skeleton, srcScene);
    }

    return NULL;
}

MeshAnimator::MeshAnimator(Skeleton* skeleton, const struct aiScene* srcScene)
    :   m_skeleton(skeleton) // tbh don't think we need this after construction complete
    ,   m_activeAnim(NULL)
    ,   m_time(0)
{
    for (unsigned int i = 0; i < srcScene->mNumAnimations; ++i)
    {
        aiAnimation* aiAnim = srcScene->mAnimations[i];
        Animation* nativeAnim = ProcessAnimation(aiAnim);

        m_animations.push_back(nativeAnim);
    }

    assert(m_animations.size());
    m_activeAnim = m_animations[0];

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

Animation* MeshAnimator::ProcessAnimation(const struct aiAnimation* aiAnim)
{
    Animation* nativeAnim = new Animation;

    float ticksPerSecond = aiAnim->mTicksPerSecond ? (float)aiAnim->mTicksPerSecond : 25.0f;
    float tickDuration = 1.0f / ticksPerSecond;
    nativeAnim->m_duration = (float)aiAnim->mDuration * tickDuration;

    for (unsigned int i = 0; i < aiAnim->mNumChannels; ++i)
    {
        aiNodeAnim* aiChannel = aiAnim->mChannels[i];
        const aiString& channelNode = aiChannel->mNodeName;
        SkeletonBone* foundBone = m_skeleton->FindBone(channelNode.C_Str());

        if (foundBone)
        {
            AnimationChannel* nativeChannel = ProcessAnimationChannel(aiChannel, foundBone, nativeAnim->m_duration, tickDuration);

            nativeAnim->m_channels.push_back(nativeChannel);
        }
    }

    return nativeAnim;
}

AnimationChannel* MeshAnimator::ProcessAnimationChannel(const aiNodeAnim* aiChannel, SkeletonBone* foundBone, float duration, float timeScale)
{
    AnimationChannel* nativeChannel = new AnimationChannel;
    nativeChannel->m_bone = foundBone;

    // nb. we use two keys and pad below if there was previously only one;
    // this means we always have a 'next' node to interpolate to
    size_t numPositionKeys = max(aiChannel->mNumPositionKeys,2);
    size_t numRotationKeys = max(aiChannel->mNumRotationKeys, 2);
    size_t numScaleKeys = max(aiChannel->mNumScalingKeys, 2);

    {
        nativeChannel->m_posKeys.keys.resize(numPositionKeys);
        PosKeys::KeyPair* nativeKey = nativeChannel->m_posKeys.FirstKey();
        for (aiVectorKey* aiKey = aiChannel->mPositionKeys; aiKey < aiChannel->mPositionKeys + aiChannel->mNumPositionKeys; ++aiKey, ++nativeKey)
        {
            nativeKey->time = (float)aiKey->mTime * timeScale;
            nativeKey->value = DirectX::XMLoadFloat3((DirectX::XMFLOAT3*)&aiKey->mValue);
        }
        if (aiChannel->mNumPositionKeys == 1)
        {
            nativeKey->time = duration;
            nativeKey->value = nativeKey[-1].value;
        }
    }

    {
        nativeChannel->m_rotKeys.keys.resize(numRotationKeys);
        PosKeys::KeyPair* nativeKey = nativeChannel->m_rotKeys.FirstKey();
        for (aiQuatKey* aiKey = aiChannel->mRotationKeys; aiKey < aiChannel->mRotationKeys + aiChannel->mNumRotationKeys; ++aiKey, ++nativeKey)
        {
            nativeKey->time = (float)aiKey->mTime * timeScale;
            nativeKey->value = DirectX::XMLoadFloat4(
                &DirectX::XMFLOAT4( // nb. rather weird layout
                    aiKey->mValue.x,
                    aiKey->mValue.y,
                    aiKey->mValue.z,
                    -aiKey->mValue.w));
        }
        if (aiChannel->mNumRotationKeys == 1)
        {
            nativeKey->time = duration;
            nativeKey->value = nativeKey[-1].value;
        }
    }

    {
        nativeChannel->m_scaleKeys.keys.resize(numScaleKeys);
        PosKeys::KeyPair* nativeKey = nativeChannel->m_scaleKeys.FirstKey();
        for (aiVectorKey* aiKey = aiChannel->mScalingKeys; aiKey < aiChannel->mScalingKeys + aiChannel->mNumScalingKeys; ++aiKey, ++nativeKey)
        {
            nativeKey->time = (float)aiKey->mTime * timeScale;
            nativeKey->value = DirectX::XMLoadFloat3((DirectX::XMFLOAT3*)&aiKey->mValue);
        }
        if (aiChannel->mNumScalingKeys == 1)
        {
            nativeKey->time = duration;
            nativeKey->value = nativeKey[-1].value;
        }
    }

    return nativeChannel;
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
