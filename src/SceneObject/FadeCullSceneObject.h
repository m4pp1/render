// designed to wrap any other (hierarchy of) SceneObject
// all children are culled/faded using a single value
#pragma once
#include "stdafx.h"
#include "SceneObject/SceneObject.h"

class ConstantBuffer;

class FadeCullSceneObject : public SceneObject
{
public:
    FadeCullSceneObject(float fadeDist, float cullDist);
    ~FadeCullSceneObject();

protected:
    bool Render(Device* device, const DirectX::XMMATRIX& worldMatrix, const int sceneRenderPass);

private:
    // can't immediately figure out a better way to do this
    // we could dump them in Device.h then expose a public buffer perhaps
    // then we do the upload in Device::SetPerObjectConstants()?

    // see cbPerObjectUser in SimpleVertex.hlsl
    struct cbPerObjectUserVertexConstantBuffer
    {
    };

    // see cbPerObjectUser in SimplePixel.hlsl
    struct cbPerObjectUserPixelConstantBuffer
    {
        float   g_fade;
    };

    ConstantBuffer* m_vertexConstantBuffer;
    ConstantBuffer* m_pixelConstantBuffer;

    float m_fadeDist;
    float m_cullDist;
};