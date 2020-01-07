// note: we retain the setup, to allow us to build variants later
// without affecting the normal dependencies (vertex buffer <- layout <- shader code)
#pragma once
#include "stdafx.h"
#include "RenderAPI/Base/Shader/ShaderCodeSetup.h"

class ShaderCode
{
public:
    virtual ~ShaderCode() {}

    const ShaderCodeSetup& GetSetup() const { return m_setup; }

protected:
    ShaderCode(const ShaderCodeSetup& setup) : m_setup(setup) {}
    ShaderCode(const ShaderCode&);

    ShaderCodeSetup m_setup;
};
