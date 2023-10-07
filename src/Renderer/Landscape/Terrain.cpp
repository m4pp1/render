#include "stdafx.h"
#include "Renderer/Landscape/Terrain.h"
#include "Renderer/DebugUtil/WriteTGA.h"
#include "RenderAPI/Base/Texture/TextureSampler.h"
#include "RenderAPI/Base/Texture/Texture.h"
#include "RenderAPI/Base/Shader/ShaderCode.h"
#include "RenderAPI/Base/Shader/ShaderCodeSetup.h"
#include "RenderAPI/Base/Shader/VertexShader.h"
#include "RenderAPI/Base/Shader/PixelShader.h"
#include "RenderAPI/Base/Buffer/VertexLayoutSetup.h"
#include "RenderAPI/Base/Buffer/VertexBuffer.h"
#include "RenderAPI/Base/Buffer/IndexBuffer.h"
#include "RenderAPI/Base/Buffer/ConstantBuffer.h"
#include "RenderAPI/Base/Material/MaterialSetup.h"
#include "RenderAPI/Base/Material/Material.h"
#include "RenderAPI/Base/State/PipelineState.h"
#include "RenderAPI/Core/Camera/Camera.h"
#include "RenderAPI/Core/Manager/TextureManager.h"
#include "RenderAPI/Core/Manager/MaterialManager.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/DeviceOptions.h"
#include "System/ConfigFile.h"
#include "System/FileSystem.h"

#if defined(ANDROID) || 0
    #define CPU_TERRAIN // generate normal on cpu
    #define CPU_BLEND   // generate blend values on cpu, note: is a per-vertex blend
    //#define NON_DEPENDANT_READS // slows down
#endif

#if defined(ANDROID) || 0
#else
    #define TRI_PLANAR_TEXTURE_PROJECTION
#endif

// slooooow!
#if /*defined(ANDROID) || */0 // doesn't actually seem to make a lot of difference on android (at least from the default view)
#else
    #define LANDSCAPE_NORMAL_MAPS
#endif

#define USE_CC0_ASSETS

// there are several problems here, one is RenderFullScreenShader() doesn't exist so nothing is actually filling the texture 
// (recreating it dupes Pass and involves resurrecting FullScreenEffect, which tbh was only ever used for legacy PostProcess,
// which we now don't need)
// we can't use copytexture for diff sizes
// as creating a bunch of code just for this seems excessive, i've instead created -reduced versions of the textures which are passed in from render.cpp
// i couldn't figure a way to get these as single channel (aside: the blur wouldn't have been reduced by this macro anyway)
//#define DOWNSCALE_TEXTURE 

//#define USE_ROUGHNESS_TO_DEEPEN_SEA

//#define MAP_WITHOUT_STAGING // only possible in vulkan

#ifdef DOWNSCALE_TEXTURE
int Terrain::m_subDiv = 1024;
const int BytesPerPixel = 1;
#else
int Terrain::m_subDiv = 1024; // original image size was 2048, we're using "-reduced" version now which is 1024
const int BytesPerPixel = 4;
#endif

struct TerrainVertex
{
    glm::vec3           m_pos;
    glm::vec2           m_uv;
    #ifdef CPU_TERRAIN
    glm::vec3           m_normal;
    #ifdef CPU_BLEND
    u8                  m_blend[4];
    #endif
    #endif
};

#ifdef CPU_TERRAIN
class LandscapeSampler
{
public:
    LandscapeSampler(Device* device, Texture* texture, int subDiv)
        : m_device(device)
        , m_subDiv(subDiv)
        , m_source(texture)
    {
        #ifdef MAP_WITHOUT_STAGING
        m_staging = texture;
        #else
        m_staging = device->CreateStagingTextureToRead(texture);
        //m_device->CopyCurrentSwapIndexToStaging(texture, m_staging, true); // avoid CopyTexture as source has numSwapIndex Images
        m_device->CopyTexture(texture, m_staging, true);
        #endif

        unsigned int depthPitch;
        m_bytes = (u8*)m_device->Map(m_staging, 0, true, false, &m_rowPitch, &depthPitch);

        #if 0
        WriteTGA("plap.tga", m_bytes, texture->GetWidth(), texture->GetHeight(), 32);
        #endif

        // we've always been able to use m_subDiv to adjust the sampling size, 
        // but this sampler has never compensated for it, so just sampled the top-left part of the image.
        // this lets us at least sample the full image, though because it's effectively a point sampler
        // it wouldn't be as good as actually downscaling the texture.
        m_lossyScale = texture->GetWidth() / subDiv;
    }
    ~LandscapeSampler()
    {
        m_device->Unmap(m_staging, 0);
        #ifdef MAP_WITHOUT_STAGING
        #else
        TextureManager::Free(m_staging);
        #endif

        TextureManager::Free(m_source);
    }

    float Sample(float u, float v)
    {
        int x = (int)(u * (float)m_subDiv);
        int y = (int)(v * (float)m_subDiv);

        x = std::max(0, std::min(x, m_subDiv - 1));
        y = (m_subDiv - 1) - std::max(0, std::min(y, m_subDiv - 1));

        return (float)(m_bytes[(y * m_rowPitch * m_lossyScale) + (x * BytesPerPixel * m_lossyScale)]) / 255.0f;
    }

private:
    Device* m_device;
    int m_subDiv;
    Texture* m_source;
    Texture* m_staging;
    u8* m_bytes;
    unsigned int m_rowPitch;
    int m_lossyScale;
};

static const float g_transition = 0.1f;

float Ramp(float x, float mid, float width)
{
    float a = 1.0f - (abs(x - mid) / g_transition);
    float b = a + ((width * 0.5f) / g_transition);
    return std::max(0.0f, std::min(1.0f, b));
}
#endif

const char* VertTextureName_Height =        "g_heightTexture";
const char* VertTextureName_Roughness =     "g_roughnessTexture";
const char* FragTextureName_DiffuseArray =  "g_colourTexture";
const char* FragTextureName_NormalArray =   "g_normalTexture";
const char* FragTextureName_Noise =         "g_colourTextureNoise";

#ifdef ANDROID
    // - .dds files will set VK_FORMAT_BC3_UNORM_BLOCK which won't work on mobile.
    // - going by https://aras-p.info/blog/2020/12/08/Texture-Compression-in-2020/
    //   it looks like ASTC would be the equivalent, will come back to that
    // - possibly test m_textureCompressionBC instead of this ifdef?
#else
    #define USE_COMPRESSED_TEXTURES
#endif

#ifdef USE_COMPRESSED_TEXTURES
    #define TERRAIN_TEXTURE_SUFFIX ".dds"
#else
    #define TERRAIN_TEXTURE_SUFFIX ".jpg"
#endif

void TryChangeToCompressedTexture(std::string& filename)
{
#ifdef USE_COMPRESSED_TEXTURES
    size_t pos = filename.rfind(".");
    std::string dds = filename.substr(0, pos + 1) + "dds";
    if (FileSystem::Exists(dds))
        filename = dds;
#endif
}

Terrain::Terrain(Device* device, const ConfigFile& config)
    : m_seaLevel(0)
{
    const ConfigFile::Section* landscapeSection = config.GetSection("landscape");
    const char* heightMap = landscapeSection->GetValue("heightmap");

    //

    MaterialSetup materialSetup;
    materialSetup.m_name = "Terrain"; // MAT_TODO: if a name is mandatory, it should be part of the ctor

    //
    // material
    //

    //FileSystem::PushCWD("terrain");
    MaterialTextureSetup mudSetup(FragTextureName_Noise);
#if 1
    std::string mudMask = landscapeSection->GetValue("mudMask");
    TryChangeToCompressedTexture(mudMask);
    mudSetup.Init(mudMask.c_str());
#elif defined USE_COMPRESSED_TEXTURES
    mudSetup.Init("mud.dds");
#else
    mudSetup.Init("mud.png");
#endif
    mudSetup.m_forceLinear = true;
    materialSetup.SetTexture(ShaderType_Frag, mudSetup);//m_noise = TextureManager::Load(mudSetup);

    MaterialTextureSetup heightMapSetup(VertTextureName_Height);
    heightMapSetup.Init(heightMap);
    heightMapSetup.m_forceLinear = true;
    heightMapSetup.m_allowMapRead = true;
    heightMapSetup.m_sampler.m_uAddressing = TextureSamplerSetup::Addressing_Clamp;
    heightMapSetup.m_sampler.m_vAddressing = TextureSamplerSetup::Addressing_Clamp;
#ifdef DOWNSCALE_TEXTURE
    // optimise heightmap texture down to resolution we'll sample at, and single-channel
    {
        // load temp texture
        Texture* temp = TextureManager::Load(heightMapSetup);

        // create a mono texture
        Texture* heightTexture = device->CreateRenderTarget(ResourceName("MonoHeight"), m_subDiv, m_subDiv, DeviceRenderTargetFormat_R_U8_Linear);

        // create an interpolated sampler (smoothing)
        TextureSamplerSetup samplerSetup;
        samplerSetup.m_interpolate = true;
        TextureSampler* sampler = device->CreateTextureSampler(samplerSetup, heightTexture->GetMipLevels());

        // render from temp to m_heightTexture
        Texture* targets[] = { heightTexture };
        device->SetRenderTargets(targets, ARRAY_SIZE(targets), NULL);
        device->SetPixelShaderResource(0, temp, sampler);
        device->RenderFullScreenShader(Device::FullScreenShader_Copy);

        TextureManager::Free(temp);
        delete sampler;

        heightMapSetup.m_existingTexture = heightTexture;
    }
#endif
    materialSetup.SetTexture(ShaderType_Vert, heightMapSetup);

#ifdef USE_ROUGHNESS_TO_DEEPEN_SEA
    MaterialTextureSetup roughnessSetup(VertTextureName_Roughness);
    roughnessSetup.Init("seamask-blur.tga"); // clunky, should be an input
    roughnessSetup.m_forceLinear = true;
    roughnessSetup.m_allowMapRead = true;
    roughnessSetup.m_sampler.m_uAddressing = TextureSamplerSetup::Addressing_Clamp;
    roughnessSetup.m_sampler.m_vAddressing = TextureSamplerSetup::Addressing_Clamp;
    materialSetup.SetTexture(ShaderType_Vert, roughnessSetup);
#endif

    MaterialTextureSetup blendTextureSetup(FragTextureName_DiffuseArray);


#if 1
    std::vector<std::string> diffuseFilenames;
    std::vector<std::string> normalsFilenames;

    size_t layerIndex = 0;
    for (const ConfigFile::Section& section : config.GetSections())
    {
        if (section.m_name == "terrain.layer")
        {
            std::string diffuse = section.GetValue("diffuse");
            TryChangeToCompressedTexture(diffuse);
            diffuseFilenames.push_back(diffuse);

            normalsFilenames.push_back(section.GetValue("normals"));
            m_vertexCBCopy.m_textureTiling[layerIndex] = atof(section.GetValue("tiling"));

            layerIndex++;
        }
    }
    assert(diffuseFilenames.size() == num_BlendTexture);
#elif defined(USE_CC0_ASSETS)
    filenames[BlendTexture_Sand] = "ground/coast_sand_01_4k.blend/coast_sand_01_diff_4k.jpg";
    filenames[BlendTexture_Grass] = "ground/aerial_grass_rock_4k.blend/aerial_grass_rock_diff_4k.jpg";
    filenames[BlendTexture_Rock] = "ground/rocks_ground_05_4k.blend/rocks_ground_05_diff_4k.jpg";
    filenames[BlendTexture_Snow] = "ground/snow_02_4k.blend/snow_02_diff_4k.jpg";
    filenames[BlendTexture_Mud] = "ground/brown_mud_dry_4k.blend/brown_mud_dry_diff_4k.jpg";
#else
    filenames[BlendTexture_Sand] = "Ground10_1" TERRAIN_TEXTURE_SUFFIX;//"Stones_01_UV_H_CM_1.jpg",//"13-beach-brown-sand-seamless.jpg";
    filenames[BlendTexture_Grass] = "ef238b5a703395ae88807b1e5eb4c5ad" TERRAIN_TEXTURE_SUFFIX;//"3-lawn-seamless-grass-texture.jpg";
    filenames[BlendTexture_Rock] = "Rock_02_UV_H_CM_1" TERRAIN_TEXTURE_SUFFIX;
    filenames[BlendTexture_Snow] = "Ice Cube" TERRAIN_TEXTURE_SUFFIX;
    filenames[BlendTexture_Mud] = "Dirt cracked 00 seamless" TERRAIN_TEXTURE_SUFFIX;//"patchygrass_1.jpg";
#endif

    //TextureSetup blendTextureSetup;
    blendTextureSetup.InitArray("landscapeColour", diffuseFilenames);
    materialSetup.SetTexture(ShaderType_Frag, blendTextureSetup);//m_blendTextureArray = TextureManager::Load(blendTextureSetup);

#ifdef LANDSCAPE_NORMAL_MAPS
    // normal textures generated using http://cpetry.github.io/NormalMap-Online/
    // then run through "texconv -f R8G8B8A8_SNORM" to force SNORM to optimise normal map read
    #ifdef USE_CC0_ASSETS
    #else
    const char* ext = TERRAIN_TEXTURE_SUFFIX;
    #endif

    /*for (std::vector<std::string>::iterator iter = filenames.begin(); iter != filenames.end(); ++iter)
    {
        std::string& name = (*iter);

        #ifdef USE_CC0_ASSETS
        size_t pos = name.rfind("/");
        name = name.substr(0, pos + 1) + "normal.jpg";
        #else
        size_t pos = name.find(ext);
//#ifdef VULKAN
//        // TERRAIN_TODO: implement dds loading with SNORM handling
//        name = name.replace(pos, strlen(ext), ".normal.png");
//#else
        name = name.replace(pos, strlen(ext), ".normal.dds");
//#endif
        #endif
    }*/
    MaterialTextureSetup normalTextureSetup(FragTextureName_NormalArray);
    //int normalTextureLoadResult;
    normalTextureSetup.InitArray("landscapeNormal", /*filenames*/normalsFilenames);
    normalTextureSetup.m_forceLinear = true;
    materialSetup.SetTexture(ShaderType_Frag, normalTextureSetup);//m_normalTextureArray = TextureManager::Load(normalTextureSetup, &normalTextureLoadResult);
#endif

    // these aren't setup yet, not ideal
    materialSetup.AddConstantBuffer(/*4*/"cbData", ShaderType_Vert, &m_vertexCBCopy, sizeof(m_vertexCBCopy));
    materialSetup.AddConstantBuffer(/*4*/"cbData", ShaderType_Frag, &m_pixelCBCopy, sizeof(m_pixelCBCopy));

    //FileSystem::PopCWD();

    //
    // pipeline
    //

    ShaderCodeSetup vertexSetup(ShaderType_Vert, "TerrainVertex.hlsl", nullptr, true);
    ShaderCodeSetup pixelSetup(ShaderType_Frag, "TerrainPixel.hlsl", nullptr, true);

    pixelSetup.AddDefine("LIGHTING", "1");

#if !defined(DEFERRED_LIGHTING) // TODO: ?
    pixelSetup.AddDefine("AMBIENT_LIGHTING", "1");
    pixelSetup.AddDefine("DIFFUSE_LIGHTING", "1");
    pixelSetup.AddDefine("SPECULAR_LIGHTING", "1");
#endif

#ifdef USE_ROUGHNESS_TO_DEEPEN_SEA
    vertexSetup.AddDefine("USE_ROUGHNESS_TO_DEEPEN_SEA", "1");
#endif

#ifdef TRI_PLANAR_TEXTURE_PROJECTION
    pixelSetup.AddDefine("TRI_PLANAR_TEXTURE_PROJECTION", "1");
#endif

#ifdef TERRAIN_DYNAMIC_BLENDS
    pixelSetup.AddDefine("TERRAIN_DYNAMIC_BLENDS", "1");
#endif

#ifdef LANDSCAPE_NORMAL_MAPS
    pixelSetup.AddDefine("LANDSCAPE_NORMAL_MAPS", "1");

    const MaterialTextureSetup* normals = materialSetup.GetTexture(ShaderType_Frag, FragTextureName_NormalArray);
    if (normals->m_existingTexture->GetFlags() & Texture::Flag_SNORM)
        pixelSetup.AddDefine("NORMAL_TEXTURE_ALREADY_X2BIASED", "1");
#endif

#ifdef CPU_TERRAIN
    vertexSetup.AddDefine("CPU_TERRAIN", "1");
    pixelSetup.AddDefine("CPU_TERRAIN", "1");
#endif

#ifdef CPU_BLEND
    vertexSetup.AddDefine("CPU_BLEND", "1");
    pixelSetup.AddDefine("CPU_BLEND", "1");
#endif

#ifdef NON_DEPENDANT_READS
    vertexSetup.AddDefine("NON_DEPENDANT_READS", "1");
    pixelSetup.AddDefine("NON_DEPENDANT_READS", "1");
#endif

    m_clippingPipelineVariant.m_additionalDefines[ShaderType_Vert].push_back(ShaderDefine("CLIPPING", "1"));
    m_clippingPipelineVariant.m_additionalDefines[ShaderType_Frag].push_back(ShaderDefine("CLIPPING", "1"));

    VertexLayoutSetup layoutSetup;
    layoutSetup.Add(VertexLayoutSetup::Semantic_Position, 0, VertexLayoutSetup::Format_Float3);
    layoutSetup.Add(VertexLayoutSetup::Semantic_TexCoord, 0, VertexLayoutSetup::Format_Float2);
#ifdef CPU_TERRAIN
    layoutSetup.Add(VertexLayoutSetup::Semantic_Normal,   0, VertexLayoutSetup::Format_Float3);
    #ifdef CPU_BLEND
    layoutSetup.Add(VertexLayoutSetup::Semantic_TexCoord, 1, VertexLayoutSetup::Format_Byte4);
    #endif
#endif

    PipelineStateSetup pipelineStateSetup(layoutSetup, vertexSetup, pixelSetup, DeviceTopology_TriStrip);

    m_pipeline = device->CreatePipelineState(ResourceName("Landscape"), pipelineStateSetup);

    // material
    m_material = MaterialManager::Alloc(m_pipeline, materialSetup); // MAT_TODO: materials seemingly have to be alloc/free'd using the MaterialManager, so Device::CreateMaterial() is effectively invalid

    // vertex buffer
#ifdef CPU_TERRAIN
    TextureSetup texSetup;
    texSetup.Init(heightMap);

    Texture* heightTexture = TextureManager::Load(texSetup);//m_material->GetTexture(ShaderType_Vert, VertMaterialSlot_Height);
    LandscapeSampler sampler(device, heightTexture, m_subDiv);

    glm::vec2 offsets[4] =
    {
        glm::vec2( 0,-1),
        glm::vec2( 0, 1),
        glm::vec2(-1, 0),
        glm::vec2( 1, 0),
    };
    float pixelSize = 1.0f / m_subDiv;

    float g_startSand = 0.21f;
    float g_startGrass = 0.31f;
    float g_startRock = 0.56f;
    float g_startSnow = 0.875f;

    float g_widthSand = (g_startGrass - g_startSand);
    float g_widthGrass = (g_startRock - g_startGrass);
    float g_widthRock = (g_startSnow - g_startRock);

    float g_midSand = g_startSand + g_widthSand / 2.0f;
    float g_midGrass = g_startGrass + g_widthGrass / 2.0f;
    float g_midRock = g_startRock + g_widthRock / 2.0f;

    float g_forceRockAngle = 0.985f; // higher number = more likely to be rock
    float g_test = 0.42f;
#endif

    size_t numVertices = (m_subDiv + 1) * (m_subDiv + 1);
    TerrainVertex* vertices = new TerrainVertex[numVertices];
    TerrainVertex* v = vertices;
    for (size_t z = 0; z <= m_subDiv; ++z)
    {
        for (size_t x = 0; x <= m_subDiv; ++x)
        {
            float uf = (float)x / (float)m_subDiv;
            float vf = (float)z / (float)m_subDiv;

            float xf = uf - 0.5f;
            float zf = vf - 0.5f;

            v->m_pos = glm::vec3(xf, 0.0f, zf);
            #ifdef CPU_TERRAIN
            float y = sampler.Sample(uf, vf);
            v->m_pos.y = y;
            #endif

            v->m_uv = glm::vec2(uf, 1.0f - vf);

            #ifdef CPU_TERRAIN
            float heightT = sampler.Sample(uf + offsets[0].x * pixelSize, vf + offsets[0].y * pixelSize) / (146.0f / 255.0f);
            float heightB = sampler.Sample(uf + offsets[1].x * pixelSize, vf + offsets[1].y * pixelSize) / (146.0f / 255.0f);
            float heightL = sampler.Sample(uf + offsets[2].x * pixelSize, vf + offsets[2].y * pixelSize) / (146.0f / 255.0f);
            float heightR = sampler.Sample(uf + offsets[3].x * pixelSize, vf + offsets[3].y * pixelSize) / (146.0f / 255.0f);

            glm::vec3 normal;
            normal.x = (heightL - heightR);
            normal.z = (heightT - heightB);
            normal.y = 1.0f - sqrt((normal.x*normal.x) + (normal.z * normal.z));
            v->m_normal = glm::normalize(normal);
            
            #ifdef CPU_BLEND
            float height = y / (146.0f / 255.0f);
            float blendSand  = Ramp(height, g_midSand, g_widthSand);
            float blendGrass = Ramp(height, g_midGrass, g_widthGrass);
            float blendRock  = Ramp(height, g_midRock, g_widthRock);
            float blendSnow  = Ramp(height, 1.0f, (1.0f - g_startSnow) * 2.0f);

            if (height < g_startGrass - g_transition)
            {
                blendSand = 1;
                blendGrass = blendRock = blendSnow = 0;
            }
            else if (height < g_startRock - g_transition)
            {
                float b = blendSand;
                blendSand = b;
                blendGrass = 1 - b;
                blendRock = blendSnow = 0;
            }
            else if (height < g_startSnow - g_transition)
            {
                float b = blendGrass;
                blendSand = 0;
                blendGrass = b;
                blendRock = 1 - b;
                blendSnow= 0;
            }
            else
            {
                float b = blendRock;

                blendSand = blendGrass = 0;
                blendRock = b;
                blendSnow = 1 - b;
            }

            // force blend towards rock for non-upright normals (ie. sheer faces)
            float verticality;
            verticality = glm::dot(normal, glm::vec3(0,1,0)); // DirectX::XMStoreFloat(&verticality, DirectX::XMVector3Dot(xNormal, DirectX::g_XMIdentityR1));
            //verticality = asinf(verticality / (float)M_PI_2);

            float blendRockBase = 0;// blendRock;
            //blendRock += (verticality < g_forceRockAngle) ? 1.0f : 0.0f;
            blendRock += 1.0f - std::min(std::max(verticality / g_forceRockAngle, 0.0f), 1.0f);
            if (verticality < g_test)
                verticality = g_test;
            if (blendRock > 1.0f)
                blendRock = blendRock;
            blendRock = std::min(std::max(blendRock, 0.0f), 1.0f);
            blendSand  *= 1.0f - blendRock;
            blendGrass *= 1.0f - blendRock;
            blendSnow  *= 1.0f - blendRock;

            assert(blendSand >= 0.0f && blendGrass >= 0.0f && blendRock >= 0.0f && blendSnow >= 0.0f);
            assert(blendSand <= 1.0f && blendGrass <= 1.0f && blendRock <= 1.0f && blendSnow <= 1.0f);

            // finally FORCE snow for high points (chav around what the upright code did)
            blendSnow = (height - g_startSnow) / (1.0f - g_startSnow);
            blendSnow = std::max(blendSnow, 0.0f);

            blendSand *= 1.0f - blendSnow;
            blendGrass *= 1.0f - blendSnow;
            blendRock *= 1.0f - blendSnow;

            v->m_blend[0] = (u8)(blendSand  * 255.0f);
            v->m_blend[1] = (u8)(blendGrass * 255.0f);
            v->m_blend[2] = (u8)(blendRock  * 255.0f);
            v->m_blend[3] = (u8)(blendSnow  * 255.0f);

            //v->m_normal = DirectX::XMFLOAT3(0, 1, 0);
            #endif

            #endif

            v++;
        }
    }

    m_vertexBuffer = device->CreateVertexBuffer(ResourceName("TerrainVB"), vertices, (uint)layoutSetup.GetStructSize(), (uint)numVertices, layoutSetup, true);
    m_numVertices = numVertices;

    delete[] vertices;

    // index buffer
    size_t numIndices = ((m_subDiv + 1) * 2 + 2) * (m_subDiv);
    u32* indices = new u32[numIndices];
    u32* iptr = indices;
    int i = 0;
    for (int z = 0; z <= m_subDiv - 1; ++z)
    {
        for (int x = 0; x <= m_subDiv; ++x, ++i)
        {
            *iptr++ = i;
            *iptr++ = i + (m_subDiv + 1);
        }

        // degenerates
        *iptr++ = (i - 1) + (m_subDiv + 1); // last vertex of first row
        *iptr++ = i; // first vertex of second row
    }

    assert(iptr - indices == numIndices);
    for (iptr = indices; iptr < indices + numIndices; ++iptr)
        assert(*iptr < m_numVertices);

    m_indexBuffer = device->CreateIndexBuffer(ResourceName("TerrainIB"), indices, (uint)numIndices);
    m_numIndices = numIndices;

    delete[] indices;

    //
    // constant buffer
    //
    // TERRAIN_TODO: if there is to be a memory backed version of the constant buffers
    // available, then for tweak to be usable, it really has to be exposed without us
    // having to keep it Map()d
    //

    m_vertexCBCopy.m_clipPlane = glm::vec4(0, 1, 0, 1.0f); // TEMP
    m_vertexCBCopy.m_pixelSize = 1.0f / m_subDiv;
/*
#ifdef USE_CC0_ASSETS
    m_vertexCBCopy.m_textureTiling[BlendTexture_Sand] = 1.0f;
    m_vertexCBCopy.m_textureTiling[BlendTexture_Grass] = 0.4f;
    m_vertexCBCopy.m_textureTiling[BlendTexture_Rock] = 0.4f;
    m_vertexCBCopy.m_textureTiling[BlendTexture_Snow] = 1.0f;
    m_vertexCBCopy.m_textureTiling[BlendTexture_Mud] = 3.0f;
#else
    m_vertexCBCopy.m_textureTiling[BlendTexture_Sand] = 3.0f;
    m_vertexCBCopy.m_textureTiling[BlendTexture_Grass] = 3.5f;
    m_vertexCBCopy.m_textureTiling[BlendTexture_Rock] = 1.35f;
    m_vertexCBCopy.m_textureTiling[BlendTexture_Snow] = 1.0f;
    m_vertexCBCopy.m_textureTiling[BlendTexture_Mud] = 3.0f;
#endif
*/
    // pic in https://gamedev.stackexchange.com/questions/51399/what-are-normal-tangent-and-binormal-vectors-and-how-are-they-used
#if 0
    m_vertexCBCopy.m_tangentMatrix = (glm::matrix&)DirectX::XMMatrixTranspose(DirectX::XMMatrixRotationRollPitchYaw(0, 0, (float)-M_PI / 2.0f)); // TODO: less dx
    m_vertexCBCopy.m_binormalMatrix = (glm::matrix&)DirectX::XMMatrixTranspose(DirectX::XMMatrixRotationRollPitchYaw((float)M_PI / 2.0f, 0, 0));
#else // i think this is equivalent
    m_vertexCBCopy.m_tangentMatrix  = glm::yawPitchRoll<float>((float)-M_PI / 2.0f, 0, 0);
    m_vertexCBCopy.m_binormalMatrix = glm::yawPitchRoll<float>(0, 0, (float)-M_PI / 2.0f);
#endif

    m_pixelCBCopy.m_forceRockAngle = 0.44f;
    m_pixelCBCopy.m_mudNoiseTiling = glm::vec3(3.0f, 1.0f, 1.0f);
    m_pixelCBCopy.m_normalMapInfluence = 0.85f;
    m_pixelCBCopy.m_normalZBias = 3.5f;
    m_pixelCBCopy.m_normalZFalloff = 10.0f;

    RebuildPixelConstantBuffer();

    // tweakables
    RegisterRangedFloat3("Landscape.Terrain.ClipNormal", (glm::vec3&)m_vertexCBCopy.m_clipPlane, TweakClass::AxisType_XYZ, 0.0f, 1.0f);
    RegisterRangedFloat ("Landscape.Terrain.ClipDist", m_vertexCBCopy.m_clipPlane.w, -1.0f, 1.0f);


    RegisterRangedFloat("Landscape.Terrain.Tile.Sand", m_vertexCBCopy.m_textureTiling[BlendTexture_Sand], 1.0f, 8.0f);
    RegisterRangedFloat("Landscape.Terrain.Tile.Grass", m_vertexCBCopy.m_textureTiling[BlendTexture_Grass], 1.0f, 8.0f);
    RegisterRangedFloat("Landscape.Terrain.Tile.Rock", m_vertexCBCopy.m_textureTiling[BlendTexture_Rock], 1.0f, 8.0f);
    RegisterRangedFloat("Landscape.Terrain.Tile.Snow", m_vertexCBCopy.m_textureTiling[BlendTexture_Snow], 1.0f, 8.0f);
    RegisterRangedFloat("Landscape.Terrain.Tile.Mud", m_vertexCBCopy.m_textureTiling[BlendTexture_Mud], 1.0f, 8.0f);

#ifdef TERRAIN_DYNAMIC_BLENDS
    m_pixelCBCopy.m_startSand = 0.21f;
    m_pixelCBCopy.m_startGrass = 0.31f;
    m_pixelCBCopy.m_startRock = 0.56f;
    m_pixelCBCopy.m_startSnow = 0.875f;

    RegisterRangedFloat("Landscape.Terrain.Height.Sand", m_pixelCBCopy.m_startSand, 0.0f, 1.0f);
    RegisterRangedFloat("Landscape.Terrain.Height.Grass", m_pixelCBCopy.m_startGrass, 0.0f, 1.0f);
    RegisterRangedFloat("Landscape.Terrain.Height.Rock", m_pixelCBCopy.m_startRock, 0.0f, 1.0f);
    RegisterRangedFloat("Landscape.Terrain.Height.Snow", m_pixelCBCopy.m_startSnow, 0.0f, 1.0f);
#endif

#if 1
    if (const char* data = landscapeSection->GetValue("startRock"))
        m_pixelCBCopy.m_startRock = atof(data);

    if (const ConfigFile::Section* waterSection = config.GetSection("water"))
        if (const char* data = waterSection->GetValue("forcedSeaLevel"))
            m_forcedSeaLevel = atof(data);
#elif defined(USE_CC0_ASSETS)
    m_pixelCBCopy.m_startRock = 0.6f;
#endif

    RegisterRangedFloat("Landscape.Terrain.ForceRockAngle", m_pixelCBCopy.m_forceRockAngle, 0.0f, 1.0f);
    RegisterRangedFloat3("Landscape.Terrain.Tile.MudNoise", m_pixelCBCopy.m_mudNoiseTiling, TweakClass::AxisType_XYZ, 0.0f, 1.0f);
    RegisterRangedFloat("Landscape.Terrain.Normal.MapInfluence", m_pixelCBCopy.m_normalMapInfluence, 0.0f, 1.0f);
    RegisterRangedFloat("Landscape.Terrain.Normal.ZBias", m_pixelCBCopy.m_normalZBias, 0.0f, 20.0f);
    RegisterRangedFloat("Landscape.Terrain.Normal.ZFalloff", m_pixelCBCopy.m_normalZFalloff, 0.0f, 10.0f);
}

Terrain::~Terrain()
{
    Device::Get()->DestroyPipelineState(m_pipeline);
    MaterialManager::Free(m_material);

    delete m_vertexBuffer;
    delete m_indexBuffer;
}

void Terrain::OverrideSeaLevel(float& seaLevel)
{
#if 1
    if (m_forcedSeaLevel >= 0)
        seaLevel = m_forcedSeaLevel;
#elif defined(USE_CC0_ASSETS)
    seaLevel = 0.2f;
#endif
}

void Terrain::RebuildPixelConstantBuffer()
{
    Device* device = Device::Get();

    {
        size_t handle = device->GetMaterialUnformBufferHandle(m_material, ShaderType_Vert, "cbData"); // clearly we could cache this
        VertexCB* vcb = (VertexCB*)device->MapMaterialUniformBuffer(m_material, ShaderType_Vert, handle);
        memcpy(vcb, &m_vertexCBCopy, sizeof(m_vertexCBCopy));

        // for an up vector, clip anything *below* sealevel
        // note: CLIPPING is only defined in one Variant
        vcb->m_clipPlane = glm::vec4(0, 1, 0, -m_seaLevel);

        device->UnmapMaterialUniformBuffer(m_material, ShaderType_Vert, handle);
    }

    {
        size_t handle = device->GetMaterialUnformBufferHandle(m_material, ShaderType_Frag, "cbData"); // clearly we could cache this
        VertexCB* pcb = (VertexCB*)device->MapMaterialUniformBuffer(m_material, ShaderType_Frag, handle);
        memcpy(pcb, &m_pixelCBCopy, sizeof(m_pixelCBCopy));
        device->UnmapMaterialUniformBuffer(m_material, ShaderType_Frag, handle);
    }
}

void Terrain::LandscapeUpdate(float seaLevel)
{
    if (seaLevel != m_seaLevel)
    {
        m_seaLevel = seaLevel;
        RebuildPixelConstantBuffer();
    }
}

void Terrain::Render(Device* device, const glm::matrix& matrix, bool seaClip) const
{
    ScopedDebugEvent marker(device, "Terrain");

    if (seaClip)
        device->PushPipelineStateVariant(m_clippingPipelineVariant);

    device->SetPipelineState(m_pipeline);
    device->SetMaterial(m_material);

    // TERRAIN_TODO: fix me (somehow!?)
    // >> clunky: CLIPPING
    //VertexCB* vcb = (VertexCB*)device->MapUniformBuffer(m_vertexConstantBuffer);
    //memcpy(vcb, &m_vertexCBCopy, sizeof(m_vertexCBCopy));
    //if (clipPlane)
    //    vcb->m_clipPlane = *clipPlane;
    //else
    //    vcb->m_clipPlane = DirectX::XMFLOAT4(0, 0, 0, 1.0f); // clips nothing in my world
    //device->UnmapUniformBuffer(m_vertexConstantBuffer);
    // <<

    device->SetVertexBuffer(m_vertexBuffer);
    device->SetIndexBuffer(m_indexBuffer);

    device->SetObjectRenderData(ObjectRenderData((glm::matrix&)matrix));
    device->DrawIndexed((uint)m_numIndices, 0, 0);

    if (seaClip)
        device->PopPipelineStateVariant();
}
