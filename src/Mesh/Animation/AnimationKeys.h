#pragma once
#include "stdafx.h"
#include "Mesh/Animation/AnimationKey.h"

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

    KeyPair* LastKey()
    {
        assert(keys.size());
        return &keys[keys.size() - 1];
    }

    typename KeyPairVector::const_iterator FindKey(float time)
    {
        assert(time >= FirstKey()->time);
        assert(time < LastKey()->time); // it's probably weird that you can't interpolate to the end time, but it does mean we always have a 'from' and 'to' key

        KeyPairVector::const_iterator iter = keys.begin();

        for (; iter != keys.end() - 1; ++iter)
        {
            const KeyPair* key = &(*iter);
            const KeyPair* nextKey = key + 1;

            if (time < nextKey->time)
                return iter;
        }

        return iter;
    }

    typedef T Interpolater(const T from, const T to, float lerp);

    T GetValue(float time, Interpolater interpolator)
    {
        PosKeys::KeyPairVector::const_iterator posKey = FindKey(time);
        PosKeys::KeyPairVector::const_iterator posKeyNext(posKey);
        posKeyNext++;

        float range = posKeyNext->time - posKey->time;
        float lerp = (time - posKey->time) / range;

        return interpolator(posKey->value, posKeyNext->value, lerp);
    }
};
