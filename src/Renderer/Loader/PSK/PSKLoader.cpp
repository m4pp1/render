// TODO: multiple material support (involves splitting tris by material, then generating unique vertices per mesh)

#include "stdafx.h"
#include "Renderer/Loader/PSK/PSKLoader.h"
#include "Renderer/SceneObject/SceneObject.h"
#include "System/Log.h"
#include "Renderer/Mesh/Mesh.h"
#include "RenderAPI/Base/Shader/ShaderCode.h"
#include "RenderAPI/Base/Buffer/VertexLayout.h"
#include "RenderAPI/Base/Buffer/VertexLayoutSetup.h"
#include "RenderAPI/Base/Material/MaterialSetup.h"
#include "RenderAPI/Base/Material/MaterialSlot.h"
#include "RenderAPI/Core/Manager/MaterialManager.h"
#include "RenderAPI/Base/Material/Material.h"
#include "Renderer/Material/GenericMaterial.h"
#include "RenderAPI/Base/State/DepthStencilState.h"
#include "RenderAPI/Base/State/BlendState.h"
#include "RenderAPI/Base/State/RasteriserState.h"
#include "Renderer/SceneObject/MeshSceneObject.h"
#include "RenderAPI/Device.h"
#include "System/FileSystem.h"

typedef char ANSICHAR;
typedef UINT16 _WORD;
#include "contrib/unreal/UnrealAnimDataStructs.h" // https://udn.epicgames.com/Two/rsrc/Two/BinaryFormatSpecifications/UnrealAnimDataStructs.h

const bool PSKLoaderDebug_CacheNormals = 1;
const bool PSKLoaderDebug_UseNormalMap = 1;

template<typename T>
void ReadArray(std::vector<T>& vec, FILE* fin)
{
    VChunkHeader header;
    fread(&header, sizeof(header), 1, fin);

    vec.resize(header.DataCount);
    fread(&vec[0], sizeof(T), header.DataCount, fin);
}

struct Colour { unsigned char ARGB[4]; };

// for algorithm, see https://www.opengl.org/wiki/Calculating_a_Surface_Normal
void BuildFaceNormals(const std::vector<VTriangle>& tris, const std::vector<VVertex>& vertex, const std::vector<VPoint>& points, std::vector<VPoint>& faceNormals)
{
    faceNormals.resize(tris.size());
    unsigned int faceIndex = 0;
    for (std::vector<VTriangle>::const_iterator triIter = tris.begin(); triIter != tris.end(); ++triIter, ++faceIndex)
    {
        size_t pi1 = vertex[triIter->WedgeIndex[0]].PointIndex;
        size_t pi2 = vertex[triIter->WedgeIndex[1]].PointIndex;
        size_t pi3 = vertex[triIter->WedgeIndex[2]].PointIndex;

        const VPoint* p1 = &points[pi1];
        const VPoint* p2 = &points[pi2];
        const VPoint* p3 = &points[pi3];

        VPoint vecU;
        vecU.Point.X = p2->Point.X - p1->Point.X;
        vecU.Point.Y = p2->Point.Y - p1->Point.Y;
        vecU.Point.Z = p2->Point.Z - p1->Point.Z;

        VPoint vecV;
        vecV.Point.X = p3->Point.X - p1->Point.X;
        vecV.Point.Y = p3->Point.Y - p1->Point.Y;
        vecV.Point.Z = p3->Point.Z - p1->Point.Z;

        VPoint faceNormal;
        faceNormal.Point.X = (vecU.Point.Y * vecV.Point.Z) - (vecU.Point.Z * vecV.Point.Y);
        faceNormal.Point.Y = (vecU.Point.Z * vecV.Point.X) - (vecU.Point.X * vecV.Point.Z);
        faceNormal.Point.Z = (vecU.Point.X * vecV.Point.Y) - (vecU.Point.Y * vecV.Point.X);

        faceNormals[faceIndex] = faceNormal;
    }
}

// for algorithm, see http://www.flipcode.com/archives/Vertex_Normals.shtml
void BuildPointNormals(const std::vector<VTriangle>& tris, const std::vector<VVertex>& vertex, const std::vector<VPoint>& points, const std::vector<VPoint>& faceNormals, std::vector<VPoint>& pointNormals)
{
    for (unsigned int i = 0; i < points.size(); ++i)
    {
        DirectX::XMVECTOR vertexNormal = DirectX::g_XMZero;

        size_t faceIndex = 0;
        for (std::vector<VTriangle>::const_iterator triIter = tris.begin(); triIter != tris.end(); ++triIter, ++faceIndex)
        {
            for (unsigned int p = 0; p < 3; ++p)
            {
                size_t pi = vertex[triIter->WedgeIndex[p]].PointIndex;

                if (pi == i)
                {
                    const VPoint& faceNormal = faceNormals[faceIndex];
                    DirectX::XMVECTOR faceNormalVec = DirectX::XMLoadFloat3((DirectX::XMFLOAT3*)&faceNormal);
                    vertexNormal = DirectX::XMVectorAdd(vertexNormal, faceNormalVec);
                }
            }
        }

        vertexNormal = DirectX::XMVector3Normalize(vertexNormal);
        DirectX::XMStoreFloat3((DirectX::XMFLOAT3*)&pointNormals[i], vertexNormal);
    }
}

// for algorithm, see http://stackoverflow.com/questions/5255806/how-to-calculate-tangent-and-binormal
void BuildBiNormalsAndTangents(const std::vector<VPoint>& pointNormals, std::vector<VPoint>& tangents, std::vector<VPoint>& biNormals)
{
    DirectX::XMVECTOR vZ = DirectX::XMLoadFloat3(&DirectX::XMFLOAT3(0, 0, 1));
    DirectX::XMVECTOR vY = DirectX::XMLoadFloat3(&DirectX::XMFLOAT3(0, 1, 0));
    for (unsigned int i = 0; i < pointNormals.size(); ++i)
    {
        DirectX::XMVECTOR normal = DirectX::XMLoadFloat3((DirectX::XMFLOAT3*)&pointNormals[i]);
        DirectX::XMVECTOR c1 = DirectX::XMVector3Cross(normal, vZ);
        DirectX::XMVECTOR c2 = DirectX::XMVector3Cross(normal, vY);

        DirectX::XMVECTOR tangent;

        if (DirectX::XMVectorGetX(DirectX::XMVector3Length(c1)) >
            DirectX::XMVectorGetX(DirectX::XMVector3Length(c2)))
        {
            tangent = c1;
        }
        else
        {
            tangent = c2;
        }

        tangent = DirectX::XMVector3Normalize(tangent);

        DirectX::XMVECTOR biNormal = DirectX::XMVector3Cross(normal, tangent);
        biNormal = DirectX::XMVector3Normalize(biNormal);

        VPoint vTangent;
        VPoint vBiNormal;
        DirectX::XMStoreFloat3((DirectX::XMFLOAT3*)&vTangent, tangent);
        DirectX::XMStoreFloat3((DirectX::XMFLOAT3*)&vBiNormal, biNormal);

        tangents.push_back(vTangent);
        biNormals.push_back(vBiNormal);
    }
}

void ImportPSK(const char* filename, const ResourceParams& params, SceneObject* attachObject)
{
    FILE* fin;
    errno_t error = fopen_s(&fin, filename, "rb");

    if (error)
    {
        assert(false);
        return;
    }
    
    VChunkHeader mainChunkHeader;
    fread(&mainChunkHeader, sizeof(mainChunkHeader), 1, fin);

    std::vector<VPoint> points;
    std::vector<VVertex> vertex;
    std::vector<VTriangle> tris;
    std::vector<VMaterial> mats;
    std::vector<VBone> bones;
    std::vector<VRawBoneInfluence> weights;
    std::vector<Colour> vertexColours;

    ReadArray(points, fin);
    ReadArray(vertex, fin);
    ReadArray(tris, fin);
    ReadArray(mats, fin);
    ReadArray(bones, fin);
    ReadArray(weights, fin);
    ReadArray(vertexColours, fin);

    fclose(fin);

    // create the material early, so we know if we have a normal texture or not
    bool hasNormalTexture = false;
    MaterialSetup matSetup;
    matSetup.m_name = filename;

    Material* material = MaterialManager::GetAndAddRef(matSetup.m_name);
    if (!material)
    {
        GenericMaterialVertexConstantBufferData vertData;
        GenericMaterialPixelConstantBufferData fragData;

        fragData.m_matAmbientColour = DirectX::XMFLOAT4(1, 1, 1, 1);
        fragData.m_matDiffuseColour = DirectX::XMFLOAT4(1, 1, 1, 1);
        fragData.m_matSpecularColourShininess = DirectX::XMFLOAT4(1, 1, 1, 100.0f);

        if (mats.size())
        {
            VMaterial* srcMaterial = &mats[0];

            {
                std::string filename = srcMaterial->MaterialName;
                filename.append(".tga");

                MaterialTextureSetup textureSetup(MaterialSlotID_Diffuse0);
                textureSetup.Init(filename);

                matSetup.SetTexture(textureSetup);
            }

            if (PSKLoaderDebug_UseNormalMap)
            {
                std::string filename = srcMaterial->MaterialName;
                filename.append("_N");
                filename.append(".tga");

                MaterialTextureSetup textureSetup(MaterialSlotID_Normal0);
                textureSetup.Init(filename);
                textureSetup.m_forceLinear = true;

                if (FileSystem::Exists(filename.c_str()))
                {
                    matSetup.SetTexture(textureSetup);
                    hasNormalTexture = true;
                }
            }

            matSetup.SetVertUniformBytes(&vertData, sizeof(vertData));
            matSetup.SetFragUniformBytes(&vertData, sizeof(vertData));
        }

        material = MaterialManager::Alloc(matSetup);
    }

    std::vector<VPoint> pointNormals;
    pointNormals.resize(vertex.size());

    std::string normalsFile = filename;
    normalsFile.append(".normals");
    {
        FILE* finNormals;
        if (!fopen_s(&finNormals, normalsFile.c_str(), "rb") && PSKLoaderDebug_CacheNormals)
        {
            // try to load from a previous run
            fread(&pointNormals[0], sizeof(VPoint), pointNormals.size(), finNormals);
            fclose(finNormals);
        }
        else
        {
            std::vector<VPoint> faceNormals;
            BuildFaceNormals(tris, vertex, points, faceNormals);

            BuildPointNormals(tris, vertex, points, faceNormals, pointNormals);

            FILE* foutNormals;
            if (!fopen_s(&foutNormals, normalsFile.c_str(), "wb"))
            {
                fwrite(&pointNormals[0], sizeof(VPoint), pointNormals.size(), foutNormals);
                fclose(foutNormals);
            }
        }
    }

    std::vector<VPoint> tangents;
    std::vector<VPoint> biNormals;
    if (hasNormalTexture)
        BuildBiNormalsAndTangents(pointNormals, tangents, biNormals);

    ShaderCodeSetup vertexSetup(ShaderType_Vertex, "SimpleVertex.hlsl");
    ShaderCodeSetup pixelSetup(ShaderType_Pixel, "SimplePixel.hlsl");

    if (mats.size())
    {
        vertexSetup.AddTextureDefines("DIFFUSE_TEXTURE", 0);
        pixelSetup.AddTextureDefines ("DIFFUSE_TEXTURE", 0);

        if (hasNormalTexture)
        {
            vertexSetup.AddTextureDefines("NORMAL_TEXTURE", 0);
            pixelSetup.AddTextureDefines ("NORMAL_TEXTURE", 0);

            // MAT_TODO: not sure what to do here
            //if (material->GetMaterialSlotData(MaterialSlotID_Normal0)->m_isX2Bias)
            //    pixelSetup.AddDefine("NORMAL_TEXTURE_ALREADY_X2BIASED", "1");
        }
    }

    vertexSetup.AddDefine("LIGHTING", "1");
    pixelSetup.AddDefine ("LIGHTING", "1");

    pixelSetup.AddDefine("AMBIENT_LIGHTING", "1");

    vertexSetup.AddDefine("DIFFUSE_LIGHTING", "1");
    pixelSetup.AddDefine ("DIFFUSE_LIGHTING", "1");

    vertexSetup.AddDefine("SPECULAR_LIGHTING", "1");
    pixelSetup.AddDefine ("SPECULAR_LIGHTING", "1");

    if (hasNormalTexture)
    {
        vertexSetup.AddDefine("HAS_TANGENTS_AND_BINORMALS", "1");
        pixelSetup.AddDefine ("HAS_TANGENTS_AND_BINORMALS", "1");
    }

    // apply params, now everything else is done
    params.ApplyToShaderCodeSetup(vertexSetup, pixelSetup);

    Device* device = Device::Get();

    std::unique_ptr<ShaderCode> vertexShaderCode = std::unique_ptr<ShaderCode>(device->Compile(vertexSetup));
    std::unique_ptr<ShaderCode> pixelShaderCode = std::unique_ptr<ShaderCode>(device->Compile(pixelSetup));

    VertexShader* vertexShader = device->CreateVertexShader(vertexShaderCode.get());
    PixelShader* pixelShader = device->CreatePixelShader(pixelShaderCode.get());

    VertexLayoutSetup layoutSetup;
    layoutSetup.Add(VertexLayoutSetup::Semantic_Position, 0, VertexLayoutSetup::Format_Float3);
    layoutSetup.Add(VertexLayoutSetup::Semantic_TexCoord, 0, VertexLayoutSetup::Format_Float2);
    layoutSetup.Add(VertexLayoutSetup::Semantic_Normal, 0, VertexLayoutSetup::Format_Float3);

    if (hasNormalTexture)
    {
        layoutSetup.Add(VertexLayoutSetup::Semantic_BiNormal, 0, VertexLayoutSetup::Format_Float3);
        layoutSetup.Add(VertexLayoutSetup::Semantic_Tangent, 0, VertexLayoutSetup::Format_Float3);
    }

    std::unique_ptr<VertexLayout> layout = std::unique_ptr<VertexLayout>(device->CreateLayout(layoutSetup, vertexShaderCode.get()));

    size_t structSize = layout->GetStructSize();
    size_t numFloats = (structSize / sizeof(float)) * vertex.size();
    float* dstStart = new float[numFloats];

    VVertex* srcVertex = &vertex[0];
    for (float* dst = dstStart; dst < dstStart + numFloats;)
    {
        size_t pointIndex = srcVertex->PointIndex;
        VPoint* srcPoint = &points[pointIndex];
            
        *dst++ = srcPoint->Point.X;
        *dst++ = srcPoint->Point.Y;
        *dst++ = srcPoint->Point.Z;
        *dst++ = srcVertex->U;
        *dst++ = srcVertex->V;
        srcVertex++;

        // nb. reverse normals
        VPoint* srcNormal = &pointNormals[pointIndex];
        *dst++ = -srcNormal->Point.X;
        *dst++ = -srcNormal->Point.Y;
        *dst++ = -srcNormal->Point.Z;

        if (hasNormalTexture)
        {
            VPoint* srcBiNormal = &tangents[pointIndex];
            *dst++ = srcBiNormal->Point.X;
            *dst++ = srcBiNormal->Point.Y;
            *dst++ = srcBiNormal->Point.Z;

            VPoint* srcTangent = &tangents[pointIndex];
            *dst++ = srcTangent->Point.X;
            *dst++ = srcTangent->Point.Y;
            *dst++ = srcTangent->Point.Z;
        }
    }

    VertexBuffer* vertexBuffer = device->CreateVertexBuffer(ResourceName("assImpVB"), dstStart, (UINT)structSize, (UINT)vertex.size(), layout.get(), false);
    unsigned int numVertices = (UINT)vertex.size();

    std::vector<UINT32> dstIndices;
    dstIndices.resize(tris.size() * 3);
    UINT32* dstIndex = &dstIndices[0];
    for (VTriangle* srcTri = &tris[0]; srcTri < &tris[0] + tris.size(); ++srcTri)
    {
        for (int p = 2; p >= 0; --p) // nb. reverse winding order
        {
            *dstIndex++ = srcTri->WedgeIndex[p];
        }
    }

    IndexBuffer* indexBuffer = device->CreateIndexBuffer(ResourceName("assImpIB"), &dstIndices[0], (UINT)dstIndices.size());
    UINT numIndices = (UINT)dstIndices.size();

    Bounds bounds;
    if (numVertices)
    {
        for (VVertex* srcVertex = &vertex[0]; srcVertex < &vertex[0] + vertex.size(); ++srcVertex)
        {
            VPoint* srcPoint = &points[srcVertex->PointIndex];
            DirectX::XMVECTOR pos = DirectX::XMLoadFloat3((DirectX::XMFLOAT3*) srcPoint);

            bounds.Union(pos);
        }
    }

    RasteriserStateSetup rasteriserStateSetup;
    DepthStencilStateSetup depthStencilStateSetup;
    BlendStateSetup blendStateSetup;
    rasteriserStateSetup.m_cullMode = CullMode_None;

    PipelineState* pipelineState = device->CreatePipelineState(
        ResourceName(filename),
        vertexShaderCode.get(),
        pixelShaderCode.get(),
        NULL, // MAT_TODO: ?
        layout.get(),
        Device::Topology::Topology_TriList,
        rasteriserStateSetup,
        depthStencilStateSetup,
        blendStateSetup);

    #ifdef MESH_DEBUG
    MeshDebugData debugData;
    debugData.m_layout = layoutSetup;
    debugData.m_numVertices = numVertices;
    debugData.m_streamData = (unsigned char*)dstStart;
    #endif

    Mesh* mesh = new Mesh(
        pipelineState,
        vertexBuffer,
        indexBuffer,
        numIndices,
        vertexShader,
        pixelShader,
        NULL,
        material,
        bounds,
    #ifdef MESH_DEBUG
        &debugData);
    #else
        NULL);
    #endif 

    delete[] dstStart;

    MeshSceneObject* sceneObject = new MeshSceneObject(mesh);
    sceneObject->SetName("main");
    attachObject->AddChild(sceneObject);
}
