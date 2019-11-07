#include "stdafx.h"
#include "Renderer/Loader/W2Mesh/W2MeshMaterial.h"
#include "Renderer/Loader/W2Mesh/W2MeshLoader.h"
#include "Renderer/Material/GenericMaterial.h"

#include "RenderAPI/Core/Manager/MaterialManager.h"
#include "RenderAPI/Core/Manager/TextureManager.h"
#include "RenderAPI/Base/Material/MaterialSetup.h"
#include "RenderAPI/Base/Material/Material.h"
#include "RenderAPI/Base/Texture/Texture.h"
#include "System/FileSystem.h"
#include "System/Log.h"

//
void ProcessTexture(const LoadContext& ctx, GenericMaterialSetup& materialSetup, char* type, char* textureName, std::vector<Texture*>& loadedTextures)
{
	std::string filename = textureName;

    // strip path
    size_t path = filename.find_last_of('\\');
    filename = filename.substr(path + 1);

    // xbm pointer to release
    Texture* xbm = NULL;

    // fix extension
    size_t index = filename.find(".xbm");
    assert(index != std::string::npos);

    std::string pngFilename(filename);
    pngFilename.replace(index, 4, ".png");

    if (FileSystem::Exists(pngFilename))
    {
       filename = pngFilename;
    }
    else
    {
        xbm = ImportXBM(filename.c_str(), *ctx.resourceParams); // note: will return a cloned (addref'd) Texture
        assertm(xbm, "failed importing xbm file: %s", filename.c_str());
        filename = xbm->GetName();
    }

    // build
    GenericMaterialSlotID slotId = num_GenericMaterialSlotID;
    if (!strcmp(type, "Diffuse"))
        slotId = GenericMaterialSlotID_Diffuse0;
    else if (!strcmp(type, "Normal"))
        slotId = GenericMaterialSlotID_Normal0;
    else if (!strcmp(type, "DetailNormal"))
        slotId = GenericMaterialSlotID_DetailNormal0;
    else if (!strcmp(type, "DetailNormal1"))
        slotId = GenericMaterialSlotID_DetailNormal1;
    else if (!strcmp(type, "DetailNormal2"))
        slotId = GenericMaterialSlotID_DetailNormal2;
    else if (!strcmp(type, "SpecularTexture"))
        slotId = GenericMaterialSlotID_Specular0;

    // apply if necessary
    if (slotId != num_GenericMaterialSlotID)
    {
        GenericMaterialTextureSetup textureSetup(slotId);

        if (xbm)
        {
            textureSetup.m_name = filename;
            textureSetup.m_existingTexture = xbm;

            loadedTextures.push_back(textureSetup.m_existingTexture);
        }
        else
        {
            textureSetup.Init(filename);
        }

        materialSetup.SetTexture(ShaderType_Frag, textureSetup);
    }
    else
    {
        if (xbm)
            TextureManager::Free(xbm);
    }
}

// video::SMaterial CW3ENTMeshFileLoader::ReadIMaterialProperty(io::IReadFile* file)
void ProcessIMaterial(const LoadContext& ctx, const int materialIndex, GenericMaterialSetup& matSetup)
{
    // keep ref to these textures until the Material can take ownership.
    // we could have the TextureSetup keep a refcount, or just move to shared_ptr<>
    std::vector<Texture*> heldTextures;

	char suffix[8];
    sprintf_s(suffix, "#%d", materialIndex);

    matSetup.m_name = ctx.filename;
    matSetup.m_name.append(suffix);

    GenericMaterialVertexConstantBufferData& vertData = matSetup.m_genericVert;
    GenericMaterialPixelConstantBufferData& fragData = matSetup.m_genericFrag;

    fragData.m_matAmbientColour = DirectX::XMFLOAT4(1, 1, 1, 1);
    fragData.m_matDiffuseColour = DirectX::XMFLOAT4(1, 1, 1, 1);
    fragData.m_matSpecularColourShininess = DirectX::XMFLOAT4(1, 1, 1, 100.0f);

    Log("IMaterial\n");

    s32 numProperty;
    fread(&numProperty, 1, sizeof(s32), ctx.fin);

    for (s32 i = 0; i < numProperty; ++i)
    {
        int back = ftell(ctx.fin);

        struct // brilliant, an alternative backwards header
        {
            s32 size;
            u16 chan;
            u16 type;
        } propHeader;

        fread(&propHeader, 1, sizeof(propHeader), ctx.fin);

        assert(propHeader.chan <= ctx.nameTable.strings.size());

        char* chan = ctx.nameTable.strings[propHeader.chan];
        char* type = ctx.nameTable.strings[propHeader.type];

        if (!strcmp(type, "handle:ITexture"))
        {
            u8 texID;
            fread(&texID, 1, sizeof(u8), ctx.fin);
            texID = 255 - texID;

            assert(texID < ctx.nameTable.files.size());

            char* filename = ctx.nameTable.files[texID];
            ProcessTexture(ctx, matSetup, chan, filename, heldTextures);

            Log("- %s: %s\n", chan, filename);
        }
        else if (!strcmp(type, "Float"))
        {
            float value;
            fread(&value, 1, sizeof(float), ctx.fin);

            Log("- %s: %.02f\n", chan, value);

            if (!strcmp(chan, "DetailPower"))
                fragData.m_detailPower = value;
            else if (!strcmp(chan, "DetailRange"))
                fragData.m_detailRange = value;
            else if (!strcmp(chan, "RSpecScale"))
            {
                if (value != 0)
                    fragData.m_matSpecularColourShininess.w = (1.0f / value) * 20.0f; // magic nubmers :(
                // else .. something
            }
        }
        else if (!strcmp(type, "Color")) // see MaterialsExplorer.cpp
        {
            u8 rgba[4];

            fseek(ctx.fin, 9, SEEK_CUR);
            fread(&rgba[0], 1, sizeof(u8), ctx.fin);
            fseek(ctx.fin, 8, SEEK_CUR);
            fread(&rgba[1], 1, sizeof(u8), ctx.fin);
            fseek(ctx.fin, 8, SEEK_CUR);
            fread(&rgba[2], 1, sizeof(u8), ctx.fin);
            fseek(ctx.fin, 8, SEEK_CUR);
            fread(&rgba[3], 1, sizeof(u8), ctx.fin);

            Log("- %s: {%02x, %02x, %02x, %02x}\n", chan, rgba[0], rgba[1], rgba[2], rgba[3]);

            float frgba[4];
            for (int i = 0; i < 4; ++i)
            {
                frgba[i] = float(rgba[i]) / 255.0f;
            }

            if (!strcmp(chan, "SpecularColor"))
            {
                fragData.m_matSpecularColourShininess.x = frgba[0];
                fragData.m_matSpecularColourShininess.y = frgba[1];
                fragData.m_matSpecularColourShininess.z = frgba[2];
            }

        }
        else if (!strcmp(type, "Vector") || !strcmp(type, "Color")) // see MaterialsExplorer.cpp
        {
            float xyzw[4];

            fseek(ctx.fin, 9, SEEK_CUR);
            fread(&xyzw[0], 1, sizeof(float), ctx.fin);
            fseek(ctx.fin, 8, SEEK_CUR);
            fread(&xyzw[1], 1, sizeof(float), ctx.fin);
            fseek(ctx.fin, 8, SEEK_CUR);
            fread(&xyzw[2], 1, sizeof(float), ctx.fin);
            fseek(ctx.fin, 8, SEEK_CUR);
            fread(&xyzw[3], 1, sizeof(float), ctx.fin);

            Log("- %s: {%.02f, %.02f, %.02f, %.02f}\n", chan, xyzw[0], xyzw[1], xyzw[2], xyzw[3]);

            if (!strcmp(chan, "DetailTile"))
            {
                fragData.m_detailTile0[0] = xyzw[0];
                fragData.m_detailTile0[1] = xyzw[1];
            }
            else if (!strcmp(chan, "DetailTile1"))
            {
                fragData.m_detailTile1[0] = xyzw[0];
                fragData.m_detailTile1[1] = xyzw[1];
            }
            else if (!strcmp(chan, "DetailTile2"))
            {
                fragData.m_detailTile2[0] = xyzw[0];
                fragData.m_detailTile2[1] = xyzw[1];
            }
        }
        else
        {
            assert(false);
        }

        fseek(ctx.fin, back + propHeader.size, SEEK_SET);
    }

#if 1
    // i think this is probably redundant as we already set the texture into the matSetup
    //leak?!
    //for(Texture* xbm : heldTextures)
    //    TextureManager::Free(xbm);
#else
    return nullptr; // TODO: come back to this
#endif
}

// video::SMaterial CW3ENTMeshFileLoader::W3_CMaterialInstance(io::IReadFile* file, W3_DataInfos infos)
bool ProcessMaterialInstance(const LoadContext& ctx, const ContentChunkHeader& chunk, const int materialIndex, GenericMaterialSetup& matSetup)
{
    while (ftell(ctx.fin) < chunk.offset + chunk.size)
    {
        PropertyHeader header;
        if (header.Load(ctx))
        {
            if (!strcmp(header.name, "baseMaterial"))
            {
                u8 fileID;
                fread(&fileID, 1, sizeof(u8), ctx.fin);
                fileID = 255 - fileID;
                fseek(ctx.fin, 3, SEEK_CUR);

                // check for w2mi extension and call ReadW2MIFile()
                // i seem to get .w2mg, which is what is visible in "File|Show linked files"
                // this looks to create a child 'mesh file loader' from the linked file and take the first material from it
                // skipping, as my test files don't do this
                char* file = ctx.nameTable.files[fileID];
                Log("baseMaterial: %s\n", file);
            }

            fseek(ctx.fin, header.end, SEEK_SET);
        }
        else
        {
            fseek(ctx.fin, -2, SEEK_CUR); // likely this should go in the Load() func, will see based on further usage

            // call ReadIMaterialProperty()
            ProcessIMaterial(ctx, materialIndex, matSetup);

            return true;
        }
    }

    return false;
}
