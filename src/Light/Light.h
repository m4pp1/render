#include "stdafx.h"
#pragma once

struct Light
{
    DirectX::XMFLOAT3   mVector;
    bool                mIsDirectional;

    DirectX::XMFLOAT3   mColour;
};
