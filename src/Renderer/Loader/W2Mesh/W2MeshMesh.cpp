#include "stdafx.h"
#include "Renderer/Loader/W2Mesh/W2MeshMesh.h"
#include "Renderer/Loader/W2Mesh/W2MeshLoader.h"
#include "Renderer/Scene/Object/MeshSceneObject.h"
#include "Renderer/Material/GenericMaterial.h"
#include "System/FileSystem.h"

#include "RenderAPI/Core/Manager/MaterialManager.h"
#include "RenderAPI/Core/Manager/TextureManager.h"
#include "RenderAPI/Base/Material/Material.h"
#include "RenderAPI/Base/Shader/ShaderCode.h"
#include "RenderAPI/Base/Buffer/VertexLayoutSetup.h"
#include "RenderAPI/Base/State/PipelineState.h"
#include "RenderAPI/Base/Texture/Texture.h" // MAT_TODO: remove me once x2bias resolve
#include "RenderAPI/Device.h"
#include "Renderer/Mesh/Mesh.h"
#include "Renderer/Scene/Object/MeshSceneObject.h"

struct Vector4
{
    union
    {
        struct { float x, y, z, w; };
        float v[4];
    };
};

// SVertexBufferInfos: "Informations about the .buffer file"
#pragma pack(push, 1)
struct RenderChunk
{
    u8          pad1;
    u32         posOffset;
    u32         uvOffset;
    u32         normalOffset;
    u8          pad2[9];
    u32         indicesOffset;
    u8          pad3; // 0x1d
    u16         numVertices;
    u32         numIndices;
    u8          pad4[3];
    u8          lod;
};
#pragma pack(pop)

// SBufferInfos
struct CookedData
{
    u32                         indexBufferSize;
    u32                         indexBufferOffs;
    u32                         vertexBufferSize;
    Vector4                     quantizationScale;
    Vector4                     quantizationOffs;
    std::vector<Vector4>        bones;
    std::vector<RenderChunk>    renderChunks; // aka bufferInfoArray
};

// void CW3ENTMeshFileLoader::ReadRenderChunksProperty(io::IReadFile* file, SBufferInfos* buffer)
void ProcessRenderChunksProperty(const LoadContext& ctx, CookedData& cookedData)
{
    s32 numElements;
    fread(&numElements, 1, sizeof(s32), ctx.fin); // seemingly ignored

    u8 numBuffers = fgetc(ctx.fin);

    cookedData.renderChunks.resize(numBuffers);
    fread(&cookedData.renderChunks[0], numBuffers, sizeof(RenderChunk), ctx.fin);
}

// SBufferInfos CW3ENTMeshFileLoader::ReadSMeshCookedDataProperty(io::IReadFile* file)
void ProcessMeshCookedData(const LoadContext& ctx, CookedData& cookedData)
{
    u8 dummy = fgetc(ctx.fin);

    PropertyHeader header;
    while (header.Load(ctx))
    {
        if (!strcmp(header.name, "indexBufferSize"))
        {
            fread(&cookedData.indexBufferSize, 1, sizeof(u32), ctx.fin);
        }
        else if (!strcmp(header.name, "indexBufferOffset"))
        {
            fread(&cookedData.indexBufferOffs, 1, sizeof(u32), ctx.fin);
        }
        else if (!strcmp(header.name, "vertexBufferSize"))
        {
            fread(&cookedData.vertexBufferSize, 1, sizeof(u32), ctx.fin);
        }
        else if (!strcmp(header.name, "quantizationScale"))
        {
            // core::vector3df CW3ENTMeshFileLoader::ReadVector3Property(io::IReadFile* file)
            // note: that function actually explains the weird skipping (which we should really resolve)

            u8 dummy = fgetc(ctx.fin);
            Vector4 pos;

            fseek(ctx.fin, 8, SEEK_CUR);
            fread(&pos.x, 1, sizeof(float), ctx.fin);
            fseek(ctx.fin, 8, SEEK_CUR);
            fread(&pos.y, 1, sizeof(float), ctx.fin);
            fseek(ctx.fin, 8, SEEK_CUR);
            fread(&pos.z, 1, sizeof(float), ctx.fin);
            fseek(ctx.fin, 8, SEEK_CUR);
            fread(&pos.w, 1, sizeof(float), ctx.fin); // 0

            cookedData.quantizationScale = pos;
        }
        else if (!strcmp(header.name, "quantizationOffset"))
        {
            u8 dummy = fgetc(ctx.fin);
            Vector4 pos;

            fseek(ctx.fin, 8, SEEK_CUR);
            fread(&pos.x, 1, sizeof(float), ctx.fin);
            fseek(ctx.fin, 8, SEEK_CUR);
            fread(&pos.y, 1, sizeof(float), ctx.fin);
            fseek(ctx.fin, 8, SEEK_CUR);
            fread(&pos.z, 1, sizeof(float), ctx.fin);
            fseek(ctx.fin, 8, SEEK_CUR);
            fread(&pos.w, 1, sizeof(float), ctx.fin); // 1

            cookedData.quantizationOffs = pos;
        }
        else if (!strcmp(header.name, "bonePositions"))
        {
            // core::array<core::vector3df> CW3ENTMeshFileLoader::ReadBonesPosition(io::IReadFile* file)
            u8 numBones = fgetc(ctx.fin);
            u8 dummy = fgetc(ctx.fin);

            for (u32 i = 0; i < numBones; ++i)
            {
                Vector4 pos;

                fseek(ctx.fin, 8, SEEK_CUR);
                fread(&pos.x, 1, sizeof(float), ctx.fin);
                fseek(ctx.fin, 8, SEEK_CUR);
                fread(&pos.y, 1, sizeof(float), ctx.fin);
                fseek(ctx.fin, 8, SEEK_CUR);
                fread(&pos.z, 1, sizeof(float), ctx.fin);
                fseek(ctx.fin, 8, SEEK_CUR);
                fread(&pos.w, 1, sizeof(float), ctx.fin);

                fseek(ctx.fin, 3, SEEK_CUR);

                cookedData.bones.push_back(pos);
            }
        }
        else if (!strcmp(header.name, "renderChunks"))
        {
            ProcessRenderChunksProperty(ctx, cookedData);
        }
        else if (!strcmp(header.name, "renderLODs"))
        {
            // ReadRenderLODSProperty()
            // reads lod distances, ignore
        }

        fseek(ctx.fin, header.end, SEEK_SET);
    }
}

// SMeshInfos
struct MeshInfo
{
    MeshInfo()
        : firstVertex(0)
        , firstIndex(0)
        , materialID(0)
    {
    }

    u32     numIndices;
    u32     numVertices;
    u32     firstVertex;
    u32     firstIndex;
    bool    skinned;        // else static
    u8      numBonesPerVertex;
    u32     materialID;
};

// core::array<SMeshInfos> CW3ENTMeshFileLoader::ReadSMeshChunkPackedProperty(io::IReadFile* file)
void ProcessChunks(const LoadContext& ctx, std::vector<MeshInfo>& meshInfoArray)
{
    u32 numChunks;
    fread(&numChunks, 1, sizeof(u32), ctx.fin);

    u8 dummy = fgetc(ctx.fin);

    for (u8 i = 0; i < numChunks; ++i)
    {
        MeshInfo info;

        PropertyHeader header;
        while (header.Load(ctx))
        {
            if (!strcmp(header.name, "numIndices"))
            {
                fread(&info.numIndices, 1, sizeof(u32), ctx.fin);
            }
            else if (!strcmp(header.name, "numVertices"))
            {
                fread(&info.numVertices, 1, sizeof(u32), ctx.fin);
            }
            else if (!strcmp(header.name, "firstVertex"))
            {
                fread(&info.firstVertex, 1, sizeof(u32), ctx.fin);
            }
            else if (!strcmp(header.name, "firstIndex"))
            {
                fread(&info.firstIndex, 1, sizeof(u32), ctx.fin);
            }
            else if (!strcmp(header.name, "vertexType"))
            {
                // EMeshVertexType CW3ENTMeshFileLoader::ReadEMVTProperty(io::IReadFile* file)
                u16 type;
                fread(&type, 1, sizeof(u16), ctx.fin);

                char* eMeshVertexType = ctx.nameTable.strings[type];
                if (!strcmp(eMeshVertexType, "MVT_SkinnedMesh"))
                {
                    info.skinned = true;
                }
                else
                {
                    assert(!strcmp(eMeshVertexType, "MVT_StaticMesh")); // guess
                    info.skinned = false;
                }
            }
            else if (!strcmp(header.name, "numBonesPerVertex"))
            {
                fread(&info.numBonesPerVertex, 1, sizeof(u8), ctx.fin);
            }
            else if (!strcmp(header.name, "materialID"))
            {
                fread(&info.materialID, 1, sizeof(u32), ctx.fin);
            }
        
            fseek(ctx.fin, header.end, SEEK_SET);
        }

        fseek(ctx.fin, -1, SEEK_CUR);
        meshInfoArray.push_back(info);
    }
}

// fix cursed DXGI_FORMAT_R10G10B10A2_UNORM -> VK_FORMAT_A2R10G10B10_UNORM_PACK32 mapping
void FixR10G10B10A2(u8* buffer)
{
    u32* u32buffer = (u32*)buffer;
    u32 data = *u32buffer;

    u32 r = (data >> 22);
    u32 g = (data >> 12) & 0x3ff;
    u32 b = (data >>  2) & 0x3ff;
    u32 a = (data & 3);

    data = (a << 30) | (r << 20) | (g << 10) | b;
    *u32buffer = data;
}

// bool CW3ENTMeshFileLoader::W3_ReadBuffer(io::IReadFile* file, SBufferInfos bufferInfos, SMeshInfos meshInfos)
bool ReadMesh(const LoadContext& ctx, const CookedData& cookedData, const MeshInfo& meshInfo, const std::vector<GenericMaterialSetup> materials)
{
	RenderChunk bufferInfo;
    u32 firstVertexOffset = 0;
    u32 firstIndexOffset = 0;
    {
        u32 numVertices = 0;
        u32 numIndices = 0;

        // wtf spider code is this? both loops set vBufferInfo? (which is genuinely used below)
        for (int i = 0; i < cookedData.renderChunks.size(); ++i)
        {
            numVertices += cookedData.renderChunks[i].numVertices;
            if (numVertices > meshInfo.firstVertex)
            {
                bufferInfo = cookedData.renderChunks[i];
                firstVertexOffset = meshInfo.firstVertex - (numVertices - bufferInfo.numVertices);
                break;
            }
        }

        for (int i = 0; i < cookedData.renderChunks.size(); ++i)
        {
            numIndices += cookedData.renderChunks[i].numIndices;
            if (numIndices > meshInfo.firstIndex)
            {
                bufferInfo = cookedData.renderChunks[i];
                firstIndexOffset = meshInfo.firstIndex - (numIndices - bufferInfo.numIndices);
                break;
            }
        }
    }

    // skip lower level lods
    if (bufferInfo.lod != 1)
        return false;

    //
    std::string bufferName = ctx.filename;
    bufferName.append(".1.buffer");

    FILE* bufferFin = fopen(bufferName.c_str(), "rb");
    if (!bufferFin)
        return false;

    const int PosComponents = 3; // nb. was previously 4, but my Semantic_Position is Format_Float3
    struct Vertex
    {
        float   pos[PosComponents];
        u8      normtang[8]; // normal and tangent, encoded as r10g10b10a2 (ie. exactly what the vertex shader uses). MeshDebug_RenderNormals obvs cannot handle this
        float   uv[2];
    };

    std::vector<Vertex> verts;
    verts.resize(meshInfo.numVertices);

    u32 vertexSize = 8;
    if (meshInfo.skinned)
        vertexSize += (meshInfo.numBonesPerVertex * 2);

    fseek(bufferFin, bufferInfo.posOffset + firstVertexOffset * vertexSize, SEEK_SET);
    for (u32 i = 0; i < meshInfo.numVertices; ++i)
    {
        u16 xyzw[4];
        fread(&xyzw, sizeof(u16), 4, bufferFin);

        if (meshInfo.skinned)
        {
            // don't bother loading this for now
            fseek(bufferFin, meshInfo.numBonesPerVertex * 2, SEEK_CUR);
        }

        for (int j = 0; j < PosComponents; ++j)
        {
            verts[i].pos[j] =
                ((float)xyzw[j] / 65535.f)
                * cookedData.quantizationScale.v[j]
                + cookedData.quantizationOffs.v[j];
        }
    }

    fseek(bufferFin, bufferInfo.uvOffset + firstVertexOffset * 4, SEEK_SET);
    for (u32 i = 0; i < meshInfo.numVertices; ++i)
    {
        u16 uv[2];
        fread(&uv, sizeof(u16), 2, bufferFin);

        for (int j = 0; j < 2; ++j)
        {
            verts[i].uv[j] = HalfToFloat(uv[j]);
        }
    }

    fseek(bufferFin, bufferInfo.normalOffset + firstVertexOffset * 8, SEEK_SET);
    for (u32 i = 0; i < meshInfo.numVertices; ++i)
    {
        u8* buffer = verts[i].normtang;
        fread(buffer, 1, 8, bufferFin);
#if defined(VULKAN) && 0 // doesn't seem to be necessary, but keeping as i don't want to have to go through this again ;)
        FixR10G10B10A2(buffer + 0);
        FixR10G10B10A2(buffer + 4);
#endif
    }

    fseek(bufferFin, cookedData.indexBufferOffs + bufferInfo.indicesOffset + firstIndexOffset * 2, SEEK_SET);
    std::vector<u32> indices;
    indices.resize(meshInfo.numIndices);
    for (u32 i = 0; i < meshInfo.numIndices; ++i)
    {
        u16 idx;
        fread(&idx, sizeof(u16), 1, bufferFin);

        indices[i] = idx;
    }

    // TODO: some mechanism for material reuse
    // clunky way of cloning a material
    //assert(meshInfo.materialID <= materials.size());
    //std::string materialName = materials[meshInfo.materialID].m_name;
    //Material* material = MaterialManager::GetAndAddRef(materialName);
    const GenericMaterialSetup& matSetup = materials[meshInfo.materialID];

    // TODO: really should stop copying all this code :P
    Device* device = Device::Get();

    ShaderCodeSetup vertSetup(ShaderType_Vert, "GenericVertex.hlsl", &matSetup.GetDefines(ShaderType_Vert));
    ShaderCodeSetup fragSetup(ShaderType_Frag, "GenericPixel.hlsl",  &matSetup.GetDefines(ShaderType_Frag));

    ctx.resourceParams->ApplyToShaderCodeSetup(vertSetup, fragSetup);

    vertSetup.AddDefine("UNSIGNED_NORMAL_ETC", "1");

    vertSetup.AddDefine("LIGHTING", "1");
    fragSetup.AddDefine("LIGHTING", "1");

    fragSetup.AddDefine("AMBIENT_LIGHTING", "1");

    vertSetup.AddDefine("DIFFUSE_LIGHTING", "1");
    fragSetup.AddDefine("DIFFUSE_LIGHTING", "1");

    vertSetup.AddDefine("SPECULAR_LIGHTING", "1");
    fragSetup.AddDefine("SPECULAR_LIGHTING", "1");

    vertSetup.AddDefine("HAS_TANGENTS", "1");
    fragSetup.AddDefine("HAS_TANGENTS_AND_BINORMALS", "1");

    VertexLayoutSetup layoutSetup;
    layoutSetup.Add(VertexLayoutSetup::Semantic_Position, 0, VertexLayoutSetup::Format_Float3);
    layoutSetup.Add(VertexLayoutSetup::Semantic_Normal,   0, VertexLayoutSetup::Format_XYZ10W2);        // MAT_TODO: may break on vulkan, see VK_FORMAT_A2R10G10B10_UNORM_PACK32
    layoutSetup.Add(VertexLayoutSetup::Semantic_Tangent,  0, VertexLayoutSetup::Format_XYZ10W2);
    
    std::vector<unsigned int> uvChannels;
#if 1
    // TODO: /is/ this right?
    for(int i = 0; i < num_GenericMaterialSlotID; ++i)
    {
        const MaterialTextureSetup* texSetup = matSetup.GetTextureSlot(ShaderType_Frag, (GenericMaterialSlotID)i);

        if (texSetup)
        {
            unsigned int uvChannel = texSetup->m_uvChannel;

            if (std::find(uvChannels.begin(), uvChannels.end(), uvChannel) == uvChannels.end())
                uvChannels.push_back(uvChannel);
        }
    }
#else // TODO: fixme
#endif

    assert(uvChannels.size() < 2);

    for(unsigned int uvChannel : uvChannels)
        layoutSetup.Add(VertexLayoutSetup::Semantic_TexCoord, uvChannel, VertexLayoutSetup::Format_Float2);

    if (uvChannels.size() == 0)
        layoutSetup.Add(VertexLayoutSetup::Semantic_Padding, 0, VertexLayoutSetup::Format_Float2);

    size_t structSize = layoutSetup.GetStructSize();
    assert(structSize == sizeof(Vertex));

    VertexBuffer* vertexBuffer = device->CreateVertexBuffer(ResourceName("assImpVB"), &verts[0], (uint)structSize, (uint)verts.size(), layoutSetup, false);
    uint numVertices = (uint)verts.size();

    IndexBuffer* indexBuffer = device->CreateIndexBuffer(ResourceName("assImpIB"), &indices[0], (uint)indices.size());
    uint numIndices = (uint)indices.size();

    Bounds bounds;
    if (numVertices)
    {
        for (Vertex* srcVertex = &verts[0]; srcVertex < &verts[0] + verts.size(); ++srcVertex)
        {
            bounds.Union((glm::vec3&)*srcVertex->pos);
        }
    }

    PipelineStateSetup pipelineStateSetup(layoutSetup, vertSetup, fragSetup, DeviceTopology_TriList);
    pipelineStateSetup.m_rasterisation.m_cullMode = /*CullMode_Front;*/ CullMode_None; // TODO: i think we have a winding order problem

    std::string pipelineName = matSetup.m_name + "-pipeline";
    PipelineState* pipelineState = device->CreatePipelineState(ResourceName(pipelineName.c_str()), pipelineStateSetup);

    Material* material = MaterialManager::GetAndAddRef(matSetup.m_name);
    if (!material)
        material = MaterialManager::Alloc(pipelineState, matSetup);

#ifdef MESH_DEBUG
    MeshDebugData debugData;
    debugData.m_layout = layoutSetup;
    debugData.m_numVertices = numVertices;
    debugData.m_streamData = (unsigned char*)&verts[0];
#endif

    Mesh* mesh = new Mesh(
        pipelineState,
        vertexBuffer,
        indexBuffer,
        numIndices,
        NULL,
        NULL,
        material,
        bounds,
#ifdef MESH_DEBUG
        &debugData);
#else
        NULL);
#endif

    MeshSceneObject::Setup setup;
    setup.name = "main";
    setup.mesh = mesh;
    SceneObject::Create<MeshSceneObject>(setup, ctx.attachObject);

    fclose(bufferFin);

    return true;
}

// void CW3ENTMeshFileLoader::ReadMaterialsProperty(io::IReadFile* file)
void ProcessMaterials(const LoadContext& ctx, std::vector<GenericMaterialSetup>& materials)
{
    s32 numChunks;
    fread(&numChunks, sizeof(s32), 1, ctx.fin);

    for (int i = 0; i < numChunks; ++i)
    {
        u8 matFileID;
        fread(&matFileID, sizeof(u8), 1, ctx.fin);
        fseek(ctx.fin, 3, SEEK_CUR);

        matFileID = 255 - matFileID;

        if (matFileID < ctx.nameTable.files.size())
        {

            // these point to .w2mi files
            // materials explorer can't load these

            const char* pathedFilename = ctx.nameTable.files[matFileID];

            // >> hack path here, rather than in the FileSystem
            //    we expect w2mesh's to have windows paths
            char* hack = (char*)pathedFilename;
            for(char* c = hack; *c; c++)
                if (*c == '\\')
                    *c = '/';
            // <<

            std::string dir, name, ext;
            FileSystem::SplitFilename(pathedFilename, dir, name, ext);

            std::string localFilename = name;
            localFilename.append(".");
            localFilename.append(ext);

            GenericMaterialSetup matSetup;
            bool ok = ImportW2MIMaterial(localFilename.c_str(), *ctx.resourceParams, matSetup);
            assertm(ok, "failed importing material file: %s", localFilename.c_str());

            materials.push_back(matSetup);
        }
        // else: possibly there is a problem here, if so it's not handled by witcherconverter either
    }
}

// void CW3ENTMeshFileLoader::W3_CMesh(io::IReadFile* file, W3_DataInfos infos)
void ProcessMesh(const LoadContext& ctx, const ContentChunkHeader& chunk, const std::vector<GenericMaterialSetup>& materials)
{
    CookedData cookedData;
    std::vector<MeshInfo> meshInfoArray;
    std::vector<GenericMaterialSetup> localMaterials;
    std::vector<GenericMaterialSetup> allMaterials = materials;
    bool isStatic = false;

    PropertyHeader header;
    while (header.Load(ctx))
    {
        if (!strcmp(header.name, "cookedData"))
        {
            ProcessMeshCookedData(ctx, cookedData);
        }
        else if (!strcmp(header.name, "chunks"))
        {
            ProcessChunks(ctx, meshInfoArray);
        }
        else if (!strcmp(header.name, "materials"))
        {
            std::vector<GenericMaterialSetup> newMaterials;
            ProcessMaterials(ctx, newMaterials);

            for (std::vector<GenericMaterialSetup>::iterator iter = newMaterials.begin(); iter != newMaterials.end(); ++iter)
            {
                localMaterials.push_back(*iter);
                allMaterials.push_back(*iter);
            }
        }
        else if (!strcmp(header.name, "isStatic"))
        {
            u8 value = fgetc(ctx.fin);
            isStatic = (value != 0);
        }

        fseek(ctx.fin, header.end, SEEK_SET);
    }

    if (!isStatic && cookedData.bones.size())
    {
        // ReadBones()
        fseek(ctx.fin, -4, SEEK_CUR); // rewind past the header (probably indicates there was a 'count' we missed)
        //ProcessSkeleton(fin, nameTable);
    }

    for (int i = 0; i < meshInfoArray.size(); ++i)
    {
        if (ReadMesh(ctx, cookedData, meshInfoArray[i], allMaterials))
        {
            //return; // bail out on the first mesh, for now
        }
    }

    //for (int i = 0; i < localMaterials.size(); ++i)
    //{
    //    MaterialManager::Free(localMaterials[i]);
    //}
}
