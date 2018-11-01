#pragma once

// possibly we can manage to define the class entirely here
// then have no derived type in dx11/
// might be a bit optimistic
class VertexShader
{
public:
    virtual ~VertexShader() {}

protected:
    VertexShader() {}
    VertexShader(const VertexShader&);
};
