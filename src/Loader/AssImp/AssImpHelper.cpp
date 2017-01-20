#include "stdafx.h"
#include "Loader/AssImp/AssImpHelper.h"

#include "contrib/assimp/include/scene.h"

DirectX::XMMATRIX AssImpGetNodeLocalMatrix(const aiNode* srcNode)
{
    const aiMatrix4x4& srcMatrix = srcNode->mTransformation;
    DirectX::XMMATRIX dstMatrix = DirectX::XMLoadFloat4x4((DirectX::XMFLOAT4X4*)&srcMatrix);
    assert(sizeof(srcMatrix) == sizeof(dstMatrix));

    dstMatrix = DirectX::XMMatrixTranspose(dstMatrix);

    return dstMatrix;
}
