// TODO: multiple material support (involves splitting tris by material, then generating unique vertices per mesh)

#include "stdafx.h"
#include "Renderer/Loader/PSK/PSKLoader.h"
#include "Renderer/Scene/Object/SceneObject.h"
#include "Renderer/Mesh/Mesh.h"
#include "Renderer/Material/GenericMaterial.h"
#include "Renderer/Scene/Object/MeshSceneObject.h"
#include "RenderAPI/Core/Manager/MaterialManager.h"
#include "RenderAPI/Base/Shader/ShaderCode.h"
#include "RenderAPI/Base/Buffer/VertexLayoutSetup.h"
#include "RenderAPI/Base/Material/MaterialSetup.h"
#include "RenderAPI/Base/Material/Material.h"
#include "RenderAPI/Base/State/PipelineState.h"
#include "RenderAPI/Device.h"
#include "System/FileSystem.h"
#include "System/Log.h"

// few typedefs for the unreal include
typedef char ANSICHAR;
typedef unsigned short _WORD;
typedef float FLOAT;
typedef int INT;
#ifdef _WINDOWS
//typedef unsigned long DWORD; << still 32bits
#else
typedef u32 DWORD;
#endif
typedef byte BYTE;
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
        glm::vec3 vertexNormal(0);

        size_t faceIndex = 0;
        for (std::vector<VTriangle>::const_iterator triIter = tris.begin(); triIter != tris.end(); ++triIter, ++faceIndex)
        {
            for (unsigned int p = 0; p < 3; ++p)
            {
                size_t pi = vertex[triIter->WedgeIndex[p]].PointIndex;

                if (pi == i)
                {
                    const VPoint& faceNormal = faceNormals[faceIndex];
                    vertexNormal += (glm::vec3&)faceNormal;
                }
            }
        }

        vertexNormal = glm::normalize(vertexNormal);
        glm::vec3& vecRef = (glm::vec3&)pointNormals[i];
        
        vecRef = vertexNormal;
    }
}

// for algorithm, see http://stackoverflow.com/questions/5255806/how-to-calculate-tangent-and-binormal
void BuildBiNormalsAndTangents(const std::vector<VPoint>& pointNormals, std::vector<VPoint>& tangents, std::vector<VPoint>& biNormals)
{
    glm::vec3 vZ(0, 0, 1);
    glm::vec3 vY(0, 1, 0);
    for (unsigned int i = 0; i < pointNormals.size(); ++i)
    {
        const glm::vec3& normal = (glm::vec3&)pointNormals[i];
        glm::vec3 c1 = glm::cross(normal, vZ);
        glm::vec3 c2 = glm::cross(normal, vY);

        glm::vec3 tangent;

        if (glm::length(c1) > glm::length(c2))
        {
            tangent = c1;
        }
        else
        {
            tangent = c2;
        }

        tangent = glm::normalize(tangent);

        glm::vec3 biNormal = glm::cross(normal, tangent);
        biNormal = glm::normalize(biNormal);

        tangents.push_back((VPoint&)tangent); // TODO: why are these VPoints anyway
        biNormals.push_back((VPoint&)biNormal);
    }
}

void PSKResourceLoader::Import(const char* filename, const ResourceParams& params, SceneObject* attachObject)
{
    FILE* fin = fopen(filename, "rb");

    if (!fin)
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
    GenericMaterialSetup matSetup;
    matSetup.m_name = filename;

    {
        GenericMaterialVertexConstantBufferData& vertData = matSetup.m_genericVert;
        GenericMaterialPixelConstantBufferData& fragData = matSetup.m_genericFrag;

        fragData.m_matAmbientColour = glm::vec4(1, 1, 1, 1);
        fragData.m_matDiffuseColour = glm::vec4(1, 1, 1, 1);
        fragData.m_matSpecularColourShininess = glm::vec4(1, 1, 1, 100.0f);

        if (mats.size())
        {
            VMaterial* srcMaterial = &mats[0];

            {
                std::string filename = srcMaterial->MaterialName;
                filename.append(".tga");

                GenericMaterialTextureSetup textureSetup(GenericMaterialSlotID_Diffuse0);
                textureSetup.Init(filename);

                matSetup.SetTexture(ShaderType_Frag, textureSetup);
            }

            if (PSKLoaderDebug_UseNormalMap)
            {
                std::string filename = srcMaterial->MaterialName;
                filename.append("_N");
                filename.append(".tga");

                GenericMaterialTextureSetup textureSetup(GenericMaterialSlotID_Normal0);
                textureSetup.Init(filename);
                textureSetup.m_forceLinear = true;

                if (FileSystem::Exists(filename.c_str()))
                {
                    matSetup.SetTexture(ShaderType_Frag, textureSetup);
                    hasNormalTexture = true;
                }
            }
        }
    }

    std::vector<VPoint> pointNormals;
    pointNormals.resize(vertex.size());

    std::string normalsFile = filename;
    normalsFile.append(".normals");
    {
        FILE* finNormals;
        if (PSKLoaderDebug_CacheNormals && (finNormals=fopen(normalsFile.c_str(), "rb"))!=nullptr )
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

            FILE* foutNormals = fopen(normalsFile.c_str(), "wb"); // TODO: this probably needs review on android
            if (!foutNormals)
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

    ShaderCodeSetup vertSetup(ShaderType_Vert, "GenericVertex.hlsl", &matSetup.GetDefines(ShaderType_Vert));
    ShaderCodeSetup fragSetup(ShaderType_Frag, "GenericPixel.hlsl",  &matSetup.GetDefines(ShaderType_Frag));

    vertSetup.AddDefine("LIGHTING", "1");
    fragSetup.AddDefine ("LIGHTING", "1");

    fragSetup.AddDefine("AMBIENT_LIGHTING", "1");

    vertSetup.AddDefine("DIFFUSE_LIGHTING", "1");
    fragSetup.AddDefine ("DIFFUSE_LIGHTING", "1");

    vertSetup.AddDefine("SPECULAR_LIGHTING", "1");
    fragSetup.AddDefine ("SPECULAR_LIGHTING", "1");

    if (hasNormalTexture)
    {
        vertSetup.AddDefine("HAS_TANGENTS_AND_BINORMALS", "1");
        fragSetup.AddDefine ("HAS_TANGENTS_AND_BINORMALS", "1");
    }

    // apply params, now everything else is done
    params.ApplyToShaderCodeSetup(vertSetup, fragSetup);

    Device* device = Device::Get();

    VertexLayoutSetup layoutSetup;
    layoutSetup.Add(VertexLayoutSetup::Semantic_Position, 0, VertexLayoutSetup::Format_Float3);
    layoutSetup.Add(VertexLayoutSetup::Semantic_TexCoord, 0, VertexLayoutSetup::Format_Float2);
    layoutSetup.Add(VertexLayoutSetup::Semantic_Normal, 0, VertexLayoutSetup::Format_Float3);

    if (hasNormalTexture)
    {
        layoutSetup.Add(VertexLayoutSetup::Semantic_BiNormal, 0, VertexLayoutSetup::Format_Float3);
        layoutSetup.Add(VertexLayoutSetup::Semantic_Tangent, 0, VertexLayoutSetup::Format_Float3);
    }

    size_t structSize = layoutSetup.GetStructSize();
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

    VertexBuffer* vertexBuffer = device->CreateVertexBuffer(ResourceName("assImpVB"), dstStart, (uint)structSize, (uint)vertex.size(), layoutSetup, false);
    unsigned int numVertices = (uint)vertex.size();

    std::vector<u32> dstIndices;
    dstIndices.resize(tris.size() * 3);
    u32* dstIndex = &dstIndices[0];
    for (VTriangle* srcTri = &tris[0]; srcTri < &tris[0] + tris.size(); ++srcTri)
    {
        for (int p = 2; p >= 0; --p) // nb. reverse winding order
        {
            *dstIndex++ = srcTri->WedgeIndex[p];
        }
    }

    IndexBuffer* indexBuffer = device->CreateIndexBuffer(ResourceName("assImpIB"), &dstIndices[0], (uint)dstIndices.size());
    uint numIndices = (uint)dstIndices.size();

    Bounds bounds;
    if (numVertices)
    {
        for (VVertex* srcVertex = &vertex[0]; srcVertex < &vertex[0] + vertex.size(); ++srcVertex)
        {
            VPoint* srcPoint = &points[srcVertex->PointIndex];
            glm::vec4 pos(srcPoint->Point.X, srcPoint->Point.Y, srcPoint->Point.Z, 1);

            bounds.Union(pos);
        }
    }

    PipelineStateSetup pipelineStateSetup(layoutSetup, vertSetup, fragSetup, DeviceTopology_TriList);
    pipelineStateSetup.m_rasterisation.m_cullMode = CullMode_None;

    PipelineState* pipelineState = device->CreatePipelineState(ResourceName(filename), pipelineStateSetup);

    Material* material = MaterialManager::GetAndAddRef(matSetup.m_name);
    if (!material)
        material = MaterialManager::Alloc(pipelineState, matSetup);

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
        NULL,
        NULL,
        material,
        bounds,
        #ifdef MESH_DEBUG
        &debugData);
        #else
        NULL);
        #endif 

    delete[] dstStart;

    MeshSceneObject::Setup setup;
    setup.mesh = mesh;
    setup.name = "main";
    SceneObject::Create<MeshSceneObject>(setup, attachObject);
}
