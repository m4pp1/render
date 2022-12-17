#include "CommonPixel.hlsl"
#include "Lighting.hlsl"
#include "GenericShared.hlsl"
#include "PushConstants.hlsl"

VK_BINDING(MaterialDescriptorSet_DiffuseTexture, DescriptorSet_Material) Texture2D    g_diffuseTexture : register(t0);
VK_BINDING(MaterialDescriptorSet_DiffuseTexture, DescriptorSet_Material) SamplerState g_diffuseSampler : register(s0);

void main(VS_TO_FS Input, out PS_OUTPUT Output)
{
    float4 colour = float4(1, 1, 1, 1);
    float3 specularColor = float3(1, 1, 1);
    float specularPower = 1.0f;

    #ifdef DIFFUSE_TEXTURE
    colour = g_diffuseTexture.Sample(g_diffuseSampler, DIFFUSE_TEXTURE_TEXCOORD);
    #endif

    //colour.rgb = float3(DIFFUSE_TEXTURE_TEXCOORD, 0);

#ifdef DEFERRED_LIGHTING
    Output.diffuseColour = colour;
    Output.specularColour = specularColor;
    Output.specularColour.a = PackSpecPower(specularPower);
    Output.normal = PackNormal(Input.vNormal);
#else
    #ifdef LIGHTING
    colour.rgb = ApplyLighting(
        g_lighting,
        Input.vPositionView,
        Input.vNormal,
        colour.rgb, // diffuse
        specularColor,
        specularPower);
    #endif

    Output.finalColour = colour;
#endif

#ifdef VELOCITY
    output.velocity = PackVelocity(
        Input.vCurrPos.xy / Input.vCurrPos.w -
        Input.vLastPos.xy / Input.vLastPos.w);
#endif
}
