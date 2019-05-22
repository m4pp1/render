// hopefully we can refactor this into something more generic, like ConstantBuffer
#pragma once
#include "stdafx.h"

class BoneMatrices
{
public:
    virtual ~BoneMatrices() {}

protected:
    BoneMatrices() {}
    BoneMatrices(const BoneMatrices&);
};
