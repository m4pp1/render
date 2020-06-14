#include "stdafx.h"
#include "Renderer/Loader/AssImp/AssImpAnimationLoader.h"
#include "Renderer/Mesh/Animation/AnimationSet.h"
#include "Renderer/Mesh/Animation/Skeleton.h"
#include "Renderer/Mesh/Animation/Animation.h"

#ifdef _WINDOWS
#include "contrib/assimp/include/scene.h"
#else
#include <assimp/scene.h>
#endif

AnimationChannel* ProcessAnimationChannel(const aiNodeAnim* aiChannel, SkeletonBone* foundBone, float duration, float timeScale)
{
    PosKeys* posKeys = new PosKeys;
    RotKeys* rotKeys = new RotKeys;
    ScaleKeys* scaleKeys = new ScaleKeys;

    // nb. we use two keys and pad below if there was previously only one;
    // this means we always have a 'next' node to interpolate to
    size_t numPositionKeys = std::max(aiChannel->mNumPositionKeys, 2U);
    size_t numRotationKeys = std::max(aiChannel->mNumRotationKeys, 2U);
    size_t numScaleKeys = std::max(aiChannel->mNumScalingKeys, 2U);

    {
        posKeys->keys.resize(numPositionKeys);
        PosKeys::KeyPair* nativeKey = posKeys->FirstKey();
        for (aiVectorKey* aiKey = aiChannel->mPositionKeys; aiKey < aiChannel->mPositionKeys + aiChannel->mNumPositionKeys; ++aiKey, ++nativeKey)
        {
            nativeKey->time = (float)aiKey->mTime * timeScale;
            memcpy(&nativeKey->value, &aiKey->mValue, sizeof(glm::vec3));
        }
        if (aiChannel->mNumPositionKeys == 1)
        {
            nativeKey->time = duration;
            nativeKey->value = nativeKey[-1].value;
        }
    }

    {
        rotKeys->keys.resize(numRotationKeys);
        RotKeys::KeyPair* nativeKey = rotKeys->FirstKey();
        for (aiQuatKey* aiKey = aiChannel->mRotationKeys; aiKey < aiChannel->mRotationKeys + aiChannel->mNumRotationKeys; ++aiKey, ++nativeKey)
        {
            nativeKey->time = (float)aiKey->mTime * timeScale;
            nativeKey->value = glm::quat( // nb. rather weird layout (also the weird ctor setup, they are stored in memory: xyzw though
                -aiKey->mValue.w,
                 aiKey->mValue.x,
                 aiKey->mValue.y,
                 aiKey->mValue.z);
        }
        if (aiChannel->mNumRotationKeys == 1)
        {
            nativeKey->time = duration;
            nativeKey->value = nativeKey[-1].value;
        }
    }

    {
        scaleKeys->keys.resize(numScaleKeys);
        PosKeys::KeyPair* nativeKey = scaleKeys->FirstKey();
        for (aiVectorKey* aiKey = aiChannel->mScalingKeys; aiKey < aiChannel->mScalingKeys + aiChannel->mNumScalingKeys; ++aiKey, ++nativeKey)
        {
            nativeKey->time = (float)aiKey->mTime * timeScale;
            memcpy(&nativeKey->value, &aiKey->mValue, sizeof(glm::vec3));
        }
        if (aiChannel->mNumScalingKeys == 1)
        {
            nativeKey->time = duration;
            nativeKey->value = nativeKey[-1].value;
        }
    }

    return new AnimationChannel(foundBone, posKeys, rotKeys, scaleKeys);
}

Animation* ProcessAnimation(Skeleton* skeleton, const struct aiAnimation* aiAnim)
{
    float ticksPerSecond = aiAnim->mTicksPerSecond ? (float)aiAnim->mTicksPerSecond : 25.0f;
    float tickDuration = 1.0f / ticksPerSecond;
    float duration = (float)aiAnim->mDuration * tickDuration;

    Animation* nativeAnim = new Animation(duration);

    for (unsigned int i = 0; i < aiAnim->mNumChannels; ++i)
    {
        aiNodeAnim* aiChannel = aiAnim->mChannels[i];
        const aiString& channelNode = aiChannel->mNodeName;
        SkeletonBone* foundBone = skeleton->FindBone(channelNode.C_Str());

        if (foundBone)
        {
            AnimationChannel* nativeChannel = ProcessAnimationChannel(aiChannel, foundBone, duration, tickDuration);

            nativeAnim->AddChannel(nativeChannel);
        }
    }

    return nativeAnim;
}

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

AnimationSet* AssImpLoadAnimationSet(Skeleton* skeleton, const struct aiScene* srcScene)
{
    if (IsAnyAnimationApplicable(skeleton, srcScene))
    {
        AnimationSet* animSet = new AnimationSet(skeleton);

        for (unsigned int i = 0; i < srcScene->mNumAnimations; ++i)
        {
            aiAnimation* aiAnim = srcScene->mAnimations[i];
            Animation* nativeAnim = ProcessAnimation(skeleton, aiAnim);

            animSet->AddAnimation(nativeAnim);
        }

        return animSet;
    }

    return NULL;
}
