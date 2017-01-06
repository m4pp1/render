#include "stdafx.h"
#pragma once

struct Light
{
    DirectX::XMFLOAT3   mVector;        // position or view space direction
    float               mRadius;

    DirectX::XMFLOAT3   mColour;
    bool                mIsPoint;       // else, is directional
};
