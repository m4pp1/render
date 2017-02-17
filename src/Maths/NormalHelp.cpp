#include "stdafx.h"
#include "Maths/NormalHelp.h"

// TODO: PSKLoader.cpp should use this and we need a better struct than VTriangle

/*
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
*/