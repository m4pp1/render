#pragma once
#include "stdafx.h"
#include "Shader/ShaderCodeSetup.h"

class ShaderCode
{
public:
    virtual ~ShaderCode() {}

protected:
    ShaderCode() {}
    ShaderCode(const ShaderCode&);
};
