#include "stdafx.h"
#include "RenderAPI/Base/Material/MaterialSetup.h"
#include "RenderAPI/Base/Material/Material.h"
#include "RenderAPI/Base/Texture/Texture.h"
#include "Renderer/Loader/AssImp/AssImpLoaderHacks.h"
#include "Renderer/Loader/MaterialPatch.h" // hopefully transition AssImpLoaderHacks.h to this
#include "Renderer/Scene/Resources/ResourceParams.h"
#include "Renderer/Scene/SceneRenderPass.h"
#include "Renderer/Material/GenericMaterial.h"
#include "System/FileSystem.h"
#include "System/Log.h"

#include <assimp/material.h>

TextureSamplerSetup::Addressing Convert(aiTextureMapMode mapMode)
{
    switch (mapMode)
    {
    case aiTextureMapMode_Wrap:     return TextureSamplerSetup::Addressing_Wrap;
    case aiTextureMapMode_Clamp:    return TextureSamplerSetup::Addressing_Clamp;
    case aiTextureMapMode_Mirror:   return TextureSamplerSetup::Addressing_Mirror;
    default:                        break;
    }
    assert(0);
    return TextureSamplerSetup::num_Addressing;
}

void PopulateTextureSetup(MaterialTextureSetup& textureSetup, aiMaterial* materialData, const aiTextureType textureType, const unsigned int textureIndex, bool stripTexturePaths)
{
    aiString path;
    aiTextureMapping mapping = aiTextureMapping_UV;
    unsigned int texCoordIndex = 0;
    float blend = 1.0f;
    aiTextureOp op = aiTextureOp_Multiply;
    aiTextureMapMode mapMode[3] = { aiTextureMapMode_Wrap, aiTextureMapMode_Wrap, aiTextureMapMode_Wrap };

    aiReturn result = materialData->GetTexture(textureType, textureIndex, &path, &mapping, &texCoordIndex, &blend, &op, &mapMode[0]);
    assert(result == aiReturn_SUCCESS);
    assert(mapping == aiTextureMapping_UV);

    const char* filename = path.C_Str();

    // linux-ise the path for ease of '/' hunting
    for (char* c = const_cast<char*>(filename); *c; c++)
        if (*c == '\\')
            *c = '/';

    if (stripTexturePaths)
    {
        // most samples i have seem to try to load from full paths, generally the textures are in the same dir
        const char* lastSlash = strrchr(filename, '/');
        if (lastSlash)
            filename = lastSlash + 1;
    }

    textureSetup.Init(filename);

    textureSetup.m_sampler.m_uAddressing = Convert(mapMode[0]);
    textureSetup.m_sampler.m_vAddressing = Convert(mapMode[1]);

    //TEMP_REMOVE:assert(texCoordIndex == 0);
    textureSetup.m_uvChannel = texCoordIndex;
}

GenericMaterialSlotID Convert(const aiTextureType textureType, const size_t index)
{
    switch (textureType)
    {
    case aiTextureType_DIFFUSE:     assert(index == 0); return GenericMaterialSlotID_Diffuse0;
    case aiTextureType_SPECULAR:    assert(index == 0); return GenericMaterialSlotID_Specular0;
    case aiTextureType_NORMALS:     assert(index == 0); return GenericMaterialSlotID_Normal0;
    case aiTextureType_HEIGHT:      assert(index == 0); return GenericMaterialSlotID_Height0;
    case aiTextureType_REFLECTION:  assert(index == 0); return GenericMaterialSlotID_Reflect0; // nb. i've yet to repro this
    case aiTextureType_OPACITY:     assert(index == 0); return GenericMaterialSlotID_Mask;
    default:                        break;
    }

    return num_GenericMaterialSlotID;
}

void AssImpLoadMaterial(aiMaterial* data, const std::string& name, const ResourceParams& params, GenericMaterialSetup& materialSetup)
{
    bool stripTexturePaths = ((params.GetFlags() & ResourceParams::LoadFlags_StripTexturePaths) != 0);

    materialSetup.m_name = name;

    // TODO: copy me to other loaders
    params.ApplyToMaterialSetup(materialSetup);

    // *some* materials specify a name
    aiString materialName;
    if (data->Get(AI_MATKEY_NAME, materialName) == aiReturn_SUCCESS)
    {
        materialSetup.m_name = materialName.C_Str();
    }

#if 0 // we'll always run the material setup to keep the loader simple
    // check if material already exists
    Material* material = MaterialManager::GetAndAddRef(materialSetup.m_name);
    if (material == NULL)
#endif
    {
        GenericMaterialVertexConstantBufferData& vertData = materialSetup.m_genericVert;
        GenericMaterialPixelConstantBufferData& fragData = materialSetup.m_genericFrag;

        {
            fragData.m_reflectivity = 1.0f;

            /*if (data->Get(AI_MATKEY_REFLECTIVITY, materialSetup.m_reflectivity) == aiReturn_SUCCESS) // always 0
            ;*/

            aiColor3D ambientColour;
            if (data->Get(AI_MATKEY_COLOR_AMBIENT, ambientColour) == aiReturn_SUCCESS)
            {
                fragData.m_matAmbientColour.x = ambientColour.r;
                fragData.m_matAmbientColour.y = ambientColour.g;
                fragData.m_matAmbientColour.z = ambientColour.b;
            }

            aiColor3D diffuseColour;
            if (data->Get(AI_MATKEY_COLOR_DIFFUSE, diffuseColour) == aiReturn_SUCCESS)
            {
                fragData.m_matDiffuseColour.x = diffuseColour.r;
                fragData.m_matDiffuseColour.y = diffuseColour.g;
                fragData.m_matDiffuseColour.z = diffuseColour.b;
                fragData.m_matDiffuseColour.w = 1.0f;
            }

            aiColor3D specularColour;
            if (data->Get(AI_MATKEY_COLOR_SPECULAR, specularColour) == aiReturn_SUCCESS)
            {
                fragData.m_matSpecularColourShininess.x = specularColour.r;
                fragData.m_matSpecularColourShininess.y = specularColour.g;
                fragData.m_matSpecularColourShininess.z = specularColour.b;
                fragData.m_matSpecularColourShininess.w = 1.0f;

                float shininessStrength;
                if (data->Get(AI_MATKEY_SHININESS, shininessStrength) == aiReturn_SUCCESS)
                {
                    if (shininessStrength == 0)
                    {
                        shininessStrength = 20.0f;
                        Log("%s: hacked zero shininessStrength to %.02f\n", materialSetup.m_name.c_str(), shininessStrength);
                    }

                    fragData.m_matSpecularColourShininess.w = shininessStrength; // the lower the number, the quicker we go to white
                }

                // not really sure about this. when absent, specularColour is fine
                // when present it seems far lower (eg. 0.001568 vs 0.4) so try introducing a boost
                // the "percent" is based on: #define AI_MATKEY_SHININESS_STRENGTH "$mat.shinpercent",0,0
                // (addendum: seems fine. it overbrights like it's supposed to)
                float shininessPercent;
                if (data->Get(AI_MATKEY_SHININESS_STRENGTH, shininessPercent) == aiReturn_SUCCESS)
                {
                    float multiplier = (shininessPercent);
                    fragData.m_matSpecularColourShininess.x *= multiplier;
                    fragData.m_matSpecularColourShininess.y *= multiplier;
                    fragData.m_matSpecularColourShininess.z *= multiplier;
                }
            }
        }

        // setup material textures
        for (unsigned int tt = 0; tt < aiTextureType_UNKNOWN; ++tt)
        {
            aiTextureType texType = (aiTextureType)tt;

            if (Convert(texType, 0) != num_GenericMaterialSlotID)
            {
                for (unsigned int t = 0; t < data->GetTextureCount(texType); ++t)
                {
                    GenericMaterialSlotID materialSlotID = Convert(texType, t);
                    GenericMaterialTextureSetup textureSetup(materialSlotID);
                    PopulateTextureSetup(textureSetup, data, texType, t, stripTexturePaths);

                    if (texType == aiTextureType_NORMALS ||
                        texType == aiTextureType_HEIGHT)
                    {
                       textureSetup.m_forceLinear = true;
                    }

                    if (texType == aiTextureType_OPACITY)
                    {
                        materialSetup.m_useMaskAsTransparency = true; // use this flag for all checks
                        materialSetup.m_sceneRenderPass = SceneRenderPass_Transparent;
                    }

                    if (AssImpLoaderHack_Get() == LaraCroftNormalsMarkedAsHeightMaps && texType == aiTextureType_HEIGHT)
                        texType = aiTextureType_NORMALS;

                    if (AssImpLoaderHack_Get() == KarenMeshWithInvalidUVChannel)
                        textureSetup.m_uvChannel = 0;

                    #if 1 // note: requires dds loader support and _SNORM support
                    if (AssImpLoaderHack_Get() == ClaraCubeWithDuplicatedVertices)
                    {
                        // we have spec and normmal versions of cube, we can't actually tell them apart
                        // but this check will suffice. the normal map we redirect to has been through texconv, so it's in _SNORM texture
                        std::string& firstPath = textureSetup.m_filenames[0];
                        size_t index = firstPath.find("NormalMap.png");
                        if (index != -1)
                            firstPath.replace(index, 13, "NormalMap.dds");
                        else
                        {
                            // didn't seem to be necessary before, but specular rgb is very low currently
                            materialSetup.m_genericFrag.m_matSpecularColourShininess = glm::vec4(1.0, 1.0, 1.0, 50.0f);
                        }
                    }
                    #endif

                    #ifdef _WINDOWS // force sponza to dds for faster load (but ANDROID can't load .dds)
                    if (AssImpLoaderHack_Get() == Sponza)
                    {
                        const char* filename = textureSetup.m_filenames[0].c_str();
                        char* png = const_cast<char*>(strstr(filename, ".png"));
                        assert(png);
                        strcpy(png, ".DDS");
                    }
                    #endif

                    if (AssImpLoaderHack_Get() == KabelendeDubiousReflection && texType == aiTextureType_REFLECTION)
                        continue; // not a cubemap. maybe is aiTextureType_SHININESS or simimlar?

                    //LEGACY:material->SetMaterialSlotData(materialSlotID, textureSetup);
                    materialSetup.SetTexture(ShaderType_Frag, textureSetup);
                }
            }
            else if (data->GetTextureCount(texType))
            {
                Log("%s: material ignored texture type %d\n", name.c_str(), texType);
                for (unsigned int t = 0; t < data->GetTextureCount(texType); ++t)
                {
                    GenericMaterialSlotID materialSlotID = Convert(texType, t);

                    if (materialSlotID != num_GenericMaterialSlotID)
                    {
                        GenericMaterialTextureSetup textureSetup(materialSlotID);
                        PopulateTextureSetup(textureSetup, data, texType, t, stripTexturePaths);
                        Log("- %s\n", textureSetup.m_filenames[0].c_str());
                    }
                }
            }
        }

        // loader doesn't detect this, even in fbx which contained the filename strings
        // nb. the clara.io .obj exported meshes don't contain refs to the files but the zip did
        if (AssImpLoaderHack_Get() == LadyBirdMissingCubeMap)
        {
            {
                if (materialSetup.m_name == "Wings")
                    fragData.m_reflectivity = 0.7f;
                else if (materialSetup.m_name == "Thorax")
                    fragData.m_reflectivity = 0.6f;
                else if (materialSetup.m_name == "Head")
                    fragData.m_reflectivity = 0.6f;
                else if (materialSetup.m_name == "Body Limbs")
                    fragData.m_reflectivity = 0.6f;
                else if (materialSetup.m_name == "Leaf")
                    fragData.m_reflectivity = 0.95f;
                else
                    assert(0);

                fragData.m_reflectivity *= 0.3f;
            }

            GenericMaterialTextureSetup textureSetup(GenericMaterialSlotID_Reflect0);
            textureSetup.InitCubeMap("SwissCastle.jpg"); // png is blurred, jpg is clean
            textureSetup.m_sampler.m_uAddressing = TextureSamplerSetup::Addressing_Clamp;
            textureSetup.m_sampler.m_vAddressing = TextureSamplerSetup::Addressing_Clamp;
            textureSetup.m_uvChannel = 0;

            //material->SetMaterialSlotData(MaterialSlotID_Reflect0, textureSetup);
            materialSetup.SetTexture(ShaderType_Frag, textureSetup);
        }

        if (AssImpLoaderHack_Get() == UntexturedBox)
        {
            GenericMaterialTextureSetup textureSetup(GenericMaterialSlotID_Diffuse0);
            textureSetup.Init("Tiles.png");
            /*LEGACY:material->SetMaterialSlotData(MaterialSlotID_Diffuse0, textureSetup);
            pixelData->m_matDiffuseColour = glm::vec4(1, 1, 1, 1);*/
            fragData.m_matDiffuseColour = glm::vec4(1, 1, 1, 1);
            textureSetup.m_uvChannel = 0;
            materialSetup.SetTexture(ShaderType_Frag, textureSetup);
        }

        // it really sucks AssImp can't get this data out
        if (AssImpLoaderHack_Get() == FXComposerSphere)
        {
            GenericMaterialTextureSetup textureSetup(GenericMaterialSlotID_Diffuse0);
            textureSetup.Init("Default_color.dds");
            //material->SetMaterialSlotData(MaterialSlotID_Diffuse0, textureSetup);
            textureSetup.m_uvChannel = 0;
            materialSetup.SetTexture(ShaderType_Frag, textureSetup);
        }

        // for some reason it's exported norm & spec but the dae doesn't ref them
        if (AssImpLoaderHack_Get() == KarenMeshWithInvalidUVChannel)
        {
            aiTextureType texType = aiTextureType_DIFFUSE;
            if (data->GetTextureCount(texType))
            {
                GenericMaterialSlotID materialSlotID = Convert(texType, 0);
                GenericMaterialTextureSetup textureSetup(materialSlotID);
                PopulateTextureSetup(textureSetup, data, texType, 0, stripTexturePaths);

                const char* filename = textureSetup.m_filenames[0].c_str();
                char name[256];
                strcpy(name, filename);
                size_t offset = strlen(name) - strlen("_dif.tga");
                char* ext = name + offset;

                #if 0 // we need something like this, as mentioned above we're missing refs, but there are definitely two normal maps
                static int i = 0;

                if ((i % 2)==0)
                    strcpy(ext, "_norm.tga");
                else
                    strcpy(ext, "2_norm.tga");
                i++;
                #else
                strcpy(ext, "_norm.tga");
                #endif

                if (FileSystem::Exists(name))
                {
                    GenericMaterialTextureSetup normalSetup(GenericMaterialSlotID_Normal0);
                    normalSetup.Init(name);
                    materialSetup.SetTexture(ShaderType_Frag, normalSetup);
                }

                strcpy(ext, "_cspec.tga");
                if (FileSystem::Exists(name))
                {
                    GenericMaterialTextureSetup specSetup(GenericMaterialSlotID_Specular0);
                    specSetup.Init(name);
                    materialSetup.SetTexture(ShaderType_Frag, specSetup);
                }
            }
        }

        // also used to require an early out elsewhere (during defines setup):
        // if (AssImpLoaderHack_Get() == AlexWithGarbageDiffuse && !mesh->GetNumUVChannels())
        // doesn't seem to cause a problem tho
        if (AssImpLoaderHack_Get() == AlexWithGarbageDiffuse)
        {
            if (data->GetTextureCount(aiTextureType_DIFFUSE) == 1)
            {
                GenericMaterialTextureSetup textureSetup(GenericMaterialSlotID_Diffuse0);
                PopulateTextureSetup(textureSetup, data, aiTextureType_DIFFUSE, 0, stripTexturePaths);

                std::string textureSetupPath = textureSetup.m_filenames[0];
                size_t diffuseLen = strlen(textureSetupPath.c_str());

                const char* suffix = "_dm.dds";
                size_t suffixLen = strlen(suffix);

                char* diffuseSuffix = (char*)textureSetupPath.c_str() + diffuseLen - suffixLen;

                // if it has a diffuse map
                if (diffuseLen > suffixLen && !strcmp(diffuseSuffix, suffix))
                {
                    // add a specular map (i think this is something more specific: .r=spec, .g=?, .b=0, .a=1, maybe one is pow?
                    diffuseSuffix[1] = 's'; // change _dm.dds to _sm.dds

                    textureSetup.SetMaterialSlotID(GenericMaterialSlotID_Specular0);
                    textureSetup.Init(textureSetupPath);
                    materialSetup.SetTexture(ShaderType_Frag, textureSetup);

                    float spec = (strstr(textureSetupPath.c_str(), "head")) ? 0.2f : 1.0f;
                    GenericMaterialPixelConstantBufferData* pixelData = &materialSetup.m_genericFrag;

                    pixelData->m_matSpecularColourShininess.x = spec;
                    pixelData->m_matSpecularColourShininess.y = spec;
                    pixelData->m_matSpecularColourShininess.z = spec;

                    // go for a more spread out highlight
                    pixelData->m_matSpecularColourShininess.w = 4.0f; // 2.0f;
                }

                // if it does't have a normal map (for some reason the outer jacket is missing it), add it
                if (materialSetup.GetTexture(ShaderType_Frag, GenericMaterialSlotID_Height0) == NULL)
                {
                    // add a specular map
                    diffuseSuffix[1] = 'n'; // change _dm.dds to _sm.dds

                    textureSetup.SetMaterialSlotID(GenericMaterialSlotID_Height0);
                    textureSetup.Init(textureSetupPath);
                    materialSetup.SetTexture(ShaderType_Frag, textureSetup);
                }

                // jacket texture seems to get lost without this
                fragData.m_matAmbientColour.x = fragData.m_matAmbientColour.y = fragData.m_matAmbientColour.z = 0.7f; // 0.588
                fragData.m_matDiffuseColour.x = fragData.m_matDiffuseColour.y = fragData.m_matDiffuseColour.z = 1.0f; // 0.588
            }
        }

        if (AssImpLoaderHack_Get() == OlgaZeroSpecular)
        {
            float spec = 1.0f;
            
            if (materialSetup.m_name == "Material__1090")
            {
                spec = 0.2f; // lower spec for face
                //pixelData->m_matSpecularColourShininess.w = 100.0f;
            }

            fragData.m_matSpecularColourShininess.x = spec;
            fragData.m_matSpecularColourShininess.y = spec;
            fragData.m_matSpecularColourShininess.z = spec;
        }

        /* MAT_TODO: fix normals
        if (AssImpLoaderHack_Get() == WitcherAsset)
        {
            const MaterialSlotData* diffuseSlotData  = material->GetMaterialSlotData(MaterialSlotID_Diffuse0);
            const MaterialSlotData* normalSlotData   = material->GetMaterialSlotData(MaterialSlotID_Normal0);

            if (diffuseSlotData && !normalSlotData)
            {
                std::string textureName = diffuseSlotData->m_texture->GetName();

                size_t slashOffset = textureName.find_last_of('/');
                if (slashOffset != std::string::npos)
                {
                    textureName = textureName.substr(slashOffset + 1);
                }

                size_t offset = textureName.find("d01.png");
                if (offset != std::string::npos)
                {
                    MaterialTextureSetup textureSetup;
                    textureSetup.Init(textureName.replace(offset, 7, "n01.dds"));
                    textureSetup.m_forceWICLoader = true;

                    if (FileSystem::Exists(textureSetup.m_filenames[0]))
                    {
                        material->SetMaterialSlotData(MaterialSlotID_Normal0, textureSetup);
                    }
                }
            }
        }*/

        if (materialSetup.m_name == "Insidemouth_teeth")
            data = data;

        if (const ConfigFile* config = params.GetConfigFile())
            MaterialPatch(*config, materialSetup);

        /* LEGACY:
        // finalise
        material->UpdateConstantBufferDataFromCache();*/
    }
}
