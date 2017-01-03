//--------------------------------------------------------------------------------------
// Globals
//--------------------------------------------------------------------------------------
cbuffer cbPerObject : register(b0)
{
    float4  g_vAmbientColour    : packoffset(c0);
    float4  g_vDiffuseColour    : packoffset(c1);

    float3  g_vMatSpecularColour   : packoffset(c2);
    float   g_vMatSpecularShininess: packoffset(c2.w);

    /*
    float3  g_vSpotColour       : packoffset(c2);
    float   g_fPadding          : packoffset(c2.w)

    float3  g_vSpotPosition     : packoffset(c3);
    float   g_fSpotRadius       : packoffset(c3.w);
    */

    float4 g_vEyeWorldPos : packoffset(c3);
    matrix g_mView : packoffset(c4);
    matrix g_mInvView : packoffset(c8);
    float g_fReflectivity : packoffset(c12);
};

cbuffer cbPerFrame : register(b1)
{
    float3        g_vLightDir           : packoffset(c0);
    float         g_fAmbient            : packoffset(c0.w);
};

//--------------------------------------------------------------------------------------
// Textures and Samplers
//--------------------------------------------------------------------------------------

// for texture/samplers, see 'TextureSlot' enum

#ifdef DIFFUSE_TEXTURE
Texture2D    g_diffuseTexture : register(t0);
SamplerState g_diffuseSampler : register(s0);
#endif

#ifdef NORMAL_TEXTURE
Texture2D    g_normalTexture : register(t1);
SamplerState g_normalSampler : register(s1);
#endif

#ifdef SPECULAR_TEXTURE
Texture2D    g_specularTexture : register(t2);
SamplerState g_specularSampler : register(s2);
#endif

#ifdef HEIGHTMAP_TEXTURE
Texture2D    g_heightTexture : register(t3);
SamplerState g_heightSampler : register(s3);
#endif

#ifdef REFLECT_TEXTURE
TextureCube  g_reflectTexture : register(t4);
SamplerState g_reflectSampler : register(s4);
#endif

//--------------------------------------------------------------------------------------
// Input / Output structures
//--------------------------------------------------------------------------------------
struct PS_INPUT // TODO: it sucks we have to duplciate this in SimpleVertex and SimplePixel
{
    #ifdef LIGHTING
    float3 vNormal      : NORMAL;
    #ifdef HAS_TANGENTS_AND_BINORMAL
    float3 vBiNormal    : BINORMAL;
    float3 vTangent     : TANGENT;
    #endif
    #endif

    #ifdef HAS_UV_CHANNEL_0
    float2 vTexCoord0   : TEXCOORD0;
    #endif

    #ifdef HAS_UV_CHANNEL_1
    float2 vTexCoord1   : TEXCOORD1;
    #endif

    #ifdef HAS_UV_CHANNEL_2
    float2 vTexCoord2   : TEXCOORD2;
    #endif

    #ifdef SPECULAR_LIGHTING
        #ifdef TANGENT_SPACE_LIGHTING
            float3 vPositionView : TEXCOORD3;
        #else
            float3 vPositionWorld : TEXCOORD3;
        #endif
    #endif

    #ifdef HEIGHTMAP_TEXTURE
    float2 vTexCoordT : TEXCOORD4;
    float2 vTexCoordB : TEXCOORD5;
    float2 vTexCoordL : TEXCOORD6;
    float2 vTexCoordR : TEXCOORD7;
    #endif

    #ifdef VERTEX_COLOURS
    float4 vColour      : COLOR0;
    #endif
};

//--------------------------------------------------------------------------------------
// Pixel Shader
//--------------------------------------------------------------------------------------
float4 main(PS_INPUT Input) : SV_TARGET
{
    float4 colour = float4(1,1,1,1);

    #if 0//def TANGENT_SPACE_LIGHTING
    float3 lightDir = mul(float4(g_vLightDir, 0), g_mView).xyz;
    #else
    float3 lightDir = normalize(g_vLightDir);
    #endif

    #ifdef DIFFUSE_TEXTURE
    colour = g_diffuseTexture.Sample(g_diffuseSampler, DIFFUSE_TEXTURE_TEXCOORD);
    #endif

    #ifdef OBJECT_COLOUR
    colour = colour * g_vDiffuseColour;
    #endif

    #ifdef VERTEX_COLOURS
    colour = colour * Input.vColour;
    #endif

    #ifdef LIGHTING

    #ifdef HEIGHTMAP_TEXTURE
    {
        // sample neighbours
        float fHeightT = g_heightTexture.Sample(g_heightSampler, Input.vTexCoordT).r;
        float fHeightB = g_heightTexture.Sample(g_heightSampler, Input.vTexCoordB).r;
        float fHeightL = g_heightTexture.Sample(g_heightSampler, Input.vTexCoordL).r;
        float fHeightR = g_heightTexture.Sample(g_heightSampler, Input.vTexCoordR).r;

        // calculate bump from neighbours
        float3 vBump;
        float scale = 0.7f;
        vBump.x = (fHeightR - fHeightL) * scale;
        vBump.y = (fHeightT - fHeightB) * scale;
        vBump.z = /*1.0f - */sqrt(
            (vBump.y * vBump.y) +
            (vBump.x * vBump.x));
        vBump = normalize(vBump);

        // transform texture space to world space
        Input.vNormal =
            vBump.x * Input.vTangent +
            vBump.y * Input.vBiNormal +
            vBump.z * Input.vNormal;
    }
    #endif

    #ifdef NORMAL_TEXTURE
    {
        float3 vBump = g_normalTexture.Sample(g_normalSampler, NORMAL_TEXTURE_TEXCOORD);

        // texture scale to normal scale
        vBump = (vBump * 2.0f) - 1.0f;

        // transform texture space to world space
        Input.vNormal =
            vBump.x * Input.vTangent +
            vBump.y * Input.vBiNormal +
            vBump.z * Input.vNormal;
        Input.vNormal = normalize(Input.vNormal);
    }
    #endif

    #ifdef DIFFUSE_LIGHTING
    float fDiffuse = saturate(dot(lightDir, Input.vNormal));
    colour.rgb *= fDiffuse;
    #endif

    #if defined(SPECULAR_LIGHTING) && 1

    //if (fDiffuse > 0) // needed? (yup, otherwise we specular light the backface)
    {
    #if 0//def TANGENT_SPACE_LIGHTING
        // this does use tangent space lighting, 
        // but also (per link below and it's wikipedia link) uses the the blinn-phong shading model, which uses half vectors
        float3 lightVector = lightDir; // or spotPos - position
        float3 viewVector = normalize(Input.vPositionView);
        float3 halfVector = normalize(viewVector + lightVector);/*reflect(-lightVector, Input.vNormal);*/

        float attenuation = 1.0f; // float attenuation = saturate(1.0 - length(lightVector)/spotRadius); lightVector = normalize(lightVector);

        float fSpecular = pow(
            saturate(dot(halfVector, Input.vNormal)),
            g_vMatSpecularShininess);
    #else
        // additional ref, per http://stackoverflow.com/questions/26639402/specular-reflection-in-hlsl
        
        #ifdef TANGENT_SPACE_LIGHTING
        float3 vertexToEye = normalize(-Input.vPositionView);
        #else
        float3 vertexToEye = normalize(g_vEyeWorldPos - Input.vPositionWorld);
        #endif

        #if 0 // Blinn–Phong
        float3 L = lightDir; // nb. not negated. so presumably my light vector is wrong
        float3 halfVector = normalize(L + vertexToEye);
        float fSpecular = saturate(dot(Input.vNormal, halfVector));
        #else // full Phong (reflect() is expensive)
        float3 lightReflect = normalize(reflect(-lightDir, Input.vNormal));
        float fSpecular = saturate(dot(vertexToEye, lightReflect));
        #endif

        fSpecular = pow(fSpecular, g_vMatSpecularShininess);
    #endif

    #ifdef SPECULAR_TEXTURE
        fSpecular *= g_specularTexture.Sample(g_specularSampler, SPECULAR_TEXTURE_TEXCOORD).r;
    #endif

        colour.rgb += (g_vMatSpecularColour * fSpecular);
    }

    #endif

//colour = float4(Input.vNormal, 1);
    #endif

    #if defined(REFLECT_TEXTURE) && 1 // this is pretty much right, the xz of the env maps seem reversed for some reason though
    #ifdef TANGENT_SPACE_LIGHTING
    float3 vertexToEye = -normalize(g_vEyeWorldPos - Input.vPositionView);
    #else
    float3 vertexToEye = -normalize(g_vEyeWorldPos - Input.vPositionWorld);
    #endif
    float3 lightReflect = normalize(reflect(vertexToEye, Input.vNormal)); 


    // transform reflect vector back to world space for the texture lookup
    lightReflect = mul(lightReflect, g_mInvView);

    colour.rgb += g_reflectTexture.Sample(g_reflectSampler, lightReflect).rgb * g_fReflectivity;
    #endif

    #ifdef LIGHTING
    colour += g_fAmbient * g_vAmbientColour;
    #endif

    return colour;
}