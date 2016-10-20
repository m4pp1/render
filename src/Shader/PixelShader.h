#pragma once

class PixelShader
{
public:
    virtual ~PixelShader() {}

protected:
    PixelShader() {}
    PixelShader(const PixelShader&);
};
