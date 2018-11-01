#pragma once
#include "stdafx.h"
#include "RenderAPI/Base/Shader/ShaderCodeSetup.h"

class ShaderCode
{
public:
    virtual ~ShaderCode() {}

protected:
    ShaderCode() {}
    ShaderCode(const ShaderCode&);
};
