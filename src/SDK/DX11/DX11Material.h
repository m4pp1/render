#pragma once
#include "stdafx.h"
#include "Material/Material.h"
#include "SDK/DX11/Texture/DX11Texture.h"
#include "SDK/DX11/Texture/DX11TextureSampler.h"

class DX11Material : public Material
{
public:
    DX11Material(const MaterialSetup& setup)
        : Material(setup)
    {
    }
};