#pragma once
#include "stdafx.h"
#include "Renderer/Mesh/Animation/AnimationKey.h"

// note: AssImpAnimationLoader.cpp (and other loaders) should ensure that we always have >1 key. when only one key exists, duplicate it
// this ensures we always have a from/to key for the interpolation.
template<class T> struct AnimationKeys
{
    typedef AnimationKey<T> KeyPair;
    typedef T Value;

    typedef std::vector<KeyPair> KeyPairVector;
    KeyPairVector keys;

    KeyPair* FirstKey()
    {
        return &keys[0];
    }

    const KeyPair* FirstKey() const
    {
        return &keys[0];
    }

    const KeyPair* LastKey() const
    {
        assert(keys.size());
        return &keys[keys.size() - 1];
    }

    const KeyPair* FindKey(float time) const
    {
#if 0
        assert(time >= FirstKey()->time);
#else
        if (time < FirstKey()->time)
            return FirstKey();
#endif
        assert(time < LastKey()->time); // it's probably weird that you can't interpolate to the end time, but it does mean we always have a 'from' and 'to' key

        const KeyPair* curr = FirstKey();
        const KeyPair* tail = LastKey();

        for (; curr < tail; ++curr)
        {
            const KeyPair* next = curr + 1;

            if (time < next->time)
                return curr;
        }

        return curr;
    }

    typedef T Interpolater(const T from, const T to, float lerp);

    T GetValue(float time, Interpolater interpolator) const
    {
        const KeyPair* foundKey = FindKey(time);
        const KeyPair* nextKey = foundKey + 1;

        float range = nextKey->time - foundKey->time;
        float lerp = (time - foundKey->time) / range;

        return interpolator(foundKey->value, nextKey->value, lerp);
    }
};
