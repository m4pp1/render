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

        ShaderCodeSetup vertexSetup(ShaderType_Vertex, L"SimpleVertex.hlsl");
        ShaderCodeSetup pixelSetup(ShaderType_Pixel, L"SimplePixel.hlsl");

        if (mats.size())
        {
            vertexSetup.AddTextureDefines("DIFFUSE_TEXTURE", 0);
            pixelSetup.AddTextureDefines ("DIFFUSE_TEXTURE", 0);
        }

        Device* device = Device::Get();

        std::unique_ptr<ShaderCode> vertexShaderCode = std::unique_ptr<ShaderCode>(device->Compile(vertexSetup));
        std::unique_ptr<ShaderCode> pixelShaderCode = std::unique_ptr<ShaderCode>(device->Compile(pixelSetup));

        VertexShader* vertexShader = device->CreateVertexShader(vertexShaderCode.get());
        PixelShader* pixelShader = device->CreatePixelShader(pixelShaderCode.get());

        VertexLayoutSetup layoutSetup;
        layoutSetup.Add(VertexLayoutSetup::Semantic_Position, 0, VertexLayoutSetup::Format_Float3);
        layoutSetup.Add(VertexLayoutSetup::Semantic_TexCoord, 0, VertexLayoutSetup::Format_Float2);

        std::unique_ptr<VertexLayout> layout = std::unique_ptr<VertexLayout>(device->CreateLayout(layoutSetup, vertexShaderCode.get()));

        size_t structSize = layout->GetStructSize();
        size_t numFloats = (structSize / sizeof(float)) * vertex.size();
        float* dstStart = new float[numFloats];

        VVertex* srcVertex = &vertex[0];
        for (float* dst = dstStart; dst < dstStart + numFloats;)
        {
            VPoint* srcPoint = &points[srcVertex->PointIndex];
            
            *dst++ = srcPoint->Point.X;
            *dst++ = srcPoint->Point.Y;
            *dst++ = srcPoint->Point.Z;
            *dst++ = srcVertex->U;
            *dst++ = srcVertex->V;
            srcVertex++;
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
            pixelData->m_matAmbientColour = DirectX::XMFLOAT4(0, 0, 0, 0);
            pixelData->m_matDiffuseColour = DirectX::XMFLOAT4(1, 1, 1, 1);

            if (mats.size())
            {
                VMaterial* srcMaterial = &mats[0];

                TextureSetup textureSetup;
                textureSetup.m_path = srcMaterial->MaterialName;
                textureSetup.m_path.append(".tga");

                wchar_t cwd[256];
                GetCurrentDirectory(sizeof(cwd), cwd);
                SetCurrentDirectory(L"models\\acc"); // TODO: fixme

                material->SetMaterialSlotData(MaterialSlotID_Diffuse0, textureSetup);

                SetCurrentDirectory(cwd);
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
