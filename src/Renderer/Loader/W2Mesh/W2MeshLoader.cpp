// mostly sourced from W2ENT_QT: The Witcher 3D models converter
#include "stdafx.h"
#include "Renderer/Loader/W2Mesh/W2MeshLoader.h"
#include "Renderer/Loader/W2Mesh/W2MeshCommon.h"
#include "Renderer/Loader/W2Mesh/W2MeshMaterial.h"
#include "Renderer/Loader/W2Mesh/W2MeshMesh.h"
#include "Renderer/Loader/W2Mesh/W2MeshXBM.h"

#include "Renderer/Scene/Object/SceneObject.h"
#include "RenderAPI/Core/Manager/MaterialManager.h"
#include "RenderAPI/Base/Material/Material.h"
#include "RenderAPI/Core/Manager/TextureManager.h"
#include "RenderAPI/Base/Texture/Texture.h"
#include "System/Log.h"

//
struct MeshRoot
{
    enum
    {
        ROOT_StringChunkOffs = 7,
        ROOT_StringChunkSize = 8,
        ROOT_NumFiles = 14,
        ROOT_ContentChunkOffs = 19,
        ROOT_ContentNumChunks = 20,

        num_ROOT = 38
    };

    int data[num_ROOT];

    void Load(FILE* fin)
    {
        fseek(fin, 12, SEEK_SET);
        fread(&data[0], 4, MeshRoot::num_ROOT, fin);
    }
};

class W2MeshLoader
{
public:
    W2MeshLoader(const char* filename, const ResourceParams& params, SceneObject* attachObject)
    {
        FILE* fin;

        if (!fopen_s(&fin, filename, "rb"))
        {
            // void loadTW3StringsAndFiles()

            MeshRoot root;
            root.Load(fin);

            LoadContext ctx;
            ctx.attachObject = attachObject;
            ctx.resourceParams = &params;
            ctx.filename = filename;
            ctx.fin = fin;
            ctx.nameTable.Load(
                fin,
                root.data[MeshRoot::ROOT_StringChunkOffs],
                root.data[MeshRoot::ROOT_StringChunkSize],
                root.data[MeshRoot::ROOT_NumFiles]);

            // CW3ENTMeshFileLoader::W3_load

            int contentChunkOffs = root.data[MeshRoot::ROOT_ContentChunkOffs];
            int contentNumChunks = root.data[MeshRoot::ROOT_ContentNumChunks];

            enum Pass
            {
                Pass_Textures,
                Pass_Materials,
                Pass_Meshes,

                num_Pass
            };

            for (int pass = 0; pass < num_Pass; ++pass)
            {
                fseek(fin, contentChunkOffs, SEEK_SET);
                for (size_t i = 0; i < contentNumChunks; ++i)
                {
                    ContentChunkHeader chunkHeader;
                    fread(&chunkHeader, 1, sizeof(chunkHeader), fin);

                    char* dataTypeName = ctx.nameTable.strings[chunkHeader.dataType];
                    int savePos = ftell(fin);

                    fseek(fin, chunkHeader.offset, SEEK_SET);
                    u8 dummy = fgetc(fin); // nb. +1 is a fudge applied in each function in the original

                    switch (pass)
                    {
                    case Pass_Materials:
                        if (!strcmp(dataTypeName, "CMaterialInstance"))
                        {
                            GenericMaterialSetup matSetup;
                            bool ok = ProcessMaterialInstance(ctx, chunkHeader, (int)m_materials.size(), matSetup);
                            assert(ok);
                            m_materials.push_back(matSetup);
                        }
                        break;

                    case Pass_Textures:
                        if (!strcmp(dataTypeName, "CBitmapTexture"))
                        {
                            Texture* texture = ProcessBitmapTexture(ctx, savePos);
                            m_textures.push_back(texture);
                        }
                        break;

                    case Pass_Meshes:
                        if (!strcmp(dataTypeName, "CMesh") && attachObject)
                        {
                            ProcessMesh(ctx, chunkHeader, m_materials);
                        }
                        break;
                    }

                    fseek(fin, savePos, SEEK_SET);
                }
            }

            //
            fclose(fin);
        }
    }
    ~W2MeshLoader()
    {
        //for (int i = 0; i < m_materials.size(); ++i)
        //{
        //    MaterialManager::Free(m_materials[i]);
        //}

        for (int i = 0; i < m_textures.size(); ++i)
        {
            TextureManager::Free(m_textures[i]);
        }
    }

    const std::vector<GenericMaterialSetup>& GetMaterials() const
    {
        return m_materials;
    }

    const std::vector<Texture*>& GetTextures() const
    {
        return m_textures;
    }

private:
    std::vector<GenericMaterialSetup> m_materials;
    std::vector<Texture*> m_textures;
};

Texture* ImportXBM(const char* filename, const ResourceParams& params)
{
    W2MeshLoader loader(filename, params, NULL);
    std::vector<Texture*> textures = loader.GetTextures();

    if (textures.size())
    {
        Texture* texture = textures[0];

        // clunky way of cloning a texture
        TextureSetup textureSetup;
        textureSetup.Init(texture->GetName());
        Texture* cloneTexture = TextureManager::Load(textureSetup);

        return cloneTexture;
    }

    return NULL;
}

bool ImportW2MIMaterial(const char* filename, const ResourceParams& params, GenericMaterialSetup& matSetup)
{
    W2MeshLoader loader(filename, params, NULL);
    const std::vector<GenericMaterialSetup>& materials = loader.GetMaterials();

    if (materials.size())
    {
        matSetup = materials[0];
        
        return true;
    }

    return false;
}

// bool CW3ENTMeshFileLoader::W3_load(io::IReadFile* file)
void ImportW2Mesh(const char* filename, const ResourceParams& params, SceneObject* attachObject)
{
    W2MeshLoader loader(filename, params, attachObject);

    DirectX::XMMATRIX matrix = attachObject->GetLocalMatrix();
    matrix *= DirectX::XMMatrixRotationX(-(float)M_PI / 2.0f); // so default rotation rotates around waist
    attachObject->SetLocalMatrix(matrix);
}
