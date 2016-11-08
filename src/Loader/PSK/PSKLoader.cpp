#include "stdafx.h"
#include "SceneObject/SceneObject.h"
#include "DebugUtil/Log.h"
#include "Mesh/Mesh.h"
#include "Shader/ShaderCode.h"
#include "Buffer/VertexLayout.h"
#include "Buffer/VertexLayoutSetup.h"
#include "Material/MaterialSetup.h"
#include "Material/MaterialSlot.h"
#include "Material/MaterialManager.h"
#include "Material/Material.h"
#include "SceneObject/MeshSceneObject.h"
#include "Device.h"

typedef char ANSICHAR;
typedef UINT16 _WORD;
#include "contrib/unreal/UnrealAnimDataStructs.h" // https://udn.epicgames.com/Two/rsrc/Two/BinaryFormatSpecifications/UnrealAnimDataStructs.h

const bool PSKLoaderDebug_CacheNormals = 1;

template<typename T>
void ReadArray(std::vector<T>& vec, FILE* fin)
{
    VChunkHeader header;
    fread(&header, sizeof(header), 1, fin);

    vec.resize(header.DataCount);
    fread(&vec[0], sizeof(T), header.DataCount, fin);
}

struct Colour { unsigned char ARGB[4]; };

void ImportPSK(const char* filename, SceneObject* attachObject)
{
    FILE* fin;
    
    if (!fopen_s(&fin, filename, "rb"))
    {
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

        std::vector<VPoint> pointNormals;
        pointNormals.resize(vertex.size());

        std::string normalsFile = "normals-";
        normalsFile.append(filename);
        FILE* fin;
        if (!fopen_s(&fin, normalsFile.c_str(), "rb") && PSKLoaderDebug_CacheNormals)
        {
            // try to load from a previous run
            fread(&pointNormals[0], sizeof(VPoint), pointNormals.size(), fin);
            fclose(fin);
        }
        else
        {
            // https://www.opengl.org/wiki/Calculating_a_Surface_Normal
            std::vector<VPoint> faceNormals;
            faceNormals.resize(tris.size());
            unsigned int faceIndex = 0;
            for (std::vector<VTriangle>::const_iterator triIter = tris.begin(); triIter != tris.end(); ++triIter, ++faceIndex)
            {
                size_t pi1 = vertex[triIter->WedgeIndex[0]].PointIndex;
                size_t pi2 = vertex[triIter->WedgeIndex[1]].PointIndex;
                size_t pi3 = vertex[triIter->WedgeIndex[2]].PointIndex;

                VPoint* p1 = &points[pi1];
                VPoint* p2 = &points[pi2];
                VPoint* p3 = &points[pi3];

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

            // http://www.flipcode.com/archives/Vertex_Normals.shtml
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

            FILE* fout;
            if (!fopen_s(&fout, normalsFile.c_str(), "wb"))
            {
                fwrite(&pointNormals[0], sizeof(VPoint), pointNormals.size(), fout);
                fclose(fout);
            }
        }

        ShaderCodeSetup vertexSetup(ShaderType_Vertex, "SimpleVertex.hlsl");
        ShaderCodeSetup pixelSetup(ShaderType_Pixel, "SimplePixel.hlsl");

        if (mats.size())
        {
            vertexSetup.AddTextureDefines("DIFFUSE_TEXTURE", 0);
            pixelSetup.AddTextureDefines ("DIFFUSE_TEXTURE", 0);
        }

        vertexSetup.AddDefine("LIGHTING", "1");
        pixelSetup.AddDefine ("LIGHTING", "1");

        vertexSetup.AddDefine("DIFFUSE_LIGHTING", "1");
        pixelSetup.AddDefine ("DIFFUSE_LIGHTING", "1");

        Device* device = Device::Get();

        std::unique_ptr<ShaderCode> vertexShaderCode = std::unique_ptr<ShaderCode>(device->Compile(vertexSetup));
        std::unique_ptr<ShaderCode> pixelShaderCode = std::unique_ptr<ShaderCode>(device->Compile(pixelSetup));

        VertexShader* vertexShader = device->CreateVertexShader(vertexShaderCode.get());
        PixelShader* pixelShader = device->CreatePixelShader(pixelShaderCode.get());

        VertexLayoutSetup layoutSetup;
        layoutSetup.Add(VertexLayoutSetup::Semantic_Position, 0, VertexLayoutSetup::Format_Float3);
        layoutSetup.Add(VertexLayoutSetup::Semantic_TexCoord, 0, VertexLayoutSetup::Format_Float2);
        layoutSetup.Add(VertexLayoutSetup::Semantic_Normal, 0, VertexLayoutSetup::Format_Float3);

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

            VPoint* srcNormal = &pointNormals[pointIndex];
            *dst++ = srcNormal->Point.X;
            *dst++ = srcNormal->Point.Y;
            *dst++ = srcNormal->Point.Z;
        }

        VertexBuffer* vertexBuffer = device->CreateVertexBuffer(ResourceName("assImpVB"), dstStart, (UINT)structSize, (UINT)vertex.size(), layout.get(), false);
        unsigned int numVertices = (UINT)vertex.size();

        std::vector<UINT32> dstIndices;
        dstIndices.resize(tris.size() * 3);
        UINT32* dstIndex = &dstIndices[0];
        for (VTriangle* srcTri = &tris[0]; srcTri < &tris[0] + tris.size(); ++srcTri)
        {
            for (unsigned int p = 0; p < 3; ++p)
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

        MaterialSetup matSetup;
        matSetup.m_name = filename;
        matSetup.m_cullMode = CullMode_None; // or CullMode_Front (ie. winding order is reversed)

        Material* material = MaterialManager::GetAndAddRef(matSetup.m_name);
        if (!material)
        {
            material = MaterialManager::Alloc(matSetup);
            
            Material::PixelConstantBufferData* pixelData = material->GetPixelConstantBufferCache();
            pixelData->m_matAmbientColour = DirectX::XMFLOAT4(1, 1, 1, 1);
            pixelData->m_matDiffuseColour = DirectX::XMFLOAT4(1, 1, 1, 1);
            material->UpdateConstantBufferDataFromCache();

            if (mats.size())
            {
                VMaterial* srcMaterial = &mats[0];

                TextureSetup textureSetup;
                textureSetup.m_path = srcMaterial->MaterialName;
                textureSetup.m_path.append(".tga");

                material->SetMaterialSlotData(MaterialSlotID_Diffuse0, textureSetup);
            }
        }

        Mesh* mesh = new Mesh(
            vertexBuffer,
            indexBuffer,
            numIndices,
            vertexShader,
            pixelShader,
            NULL,
            material,
            bounds);

        MeshSceneObject* sceneObject = new MeshSceneObject(mesh);
        attachObject->AddChild(sceneObject);
    }
}
