#include "stdafx.h"
#include "Renderer/Loader/AssImp/AssImpHelper.h"

#include "contrib/assimp/include/scene.h"

DirectX::XMMATRIX AssImpGetNodeLocalMatrix(const aiNode* srcNode)
{
    const aiMatrix4x4& srcMatrix = srcNode->mTransformation;
    DirectX::XMMATRIX dstMatrix = DirectX::XMLoadFloat4x4((DirectX::XMFLOAT4X4*)&srcMatrix);
    assert(sizeof(srcMatrix) == sizeof(dstMatrix));

    dstMatrix = DirectX::XMMatrixTranspose(dstMatrix);

    return dstMatrix;
}

DirectX::XMMATRIX AssImpGetNodeWorldMatrix(const aiNode* srcNode)
{
    std::vector<DirectX::XMMATRIX> stack;
    do
    {
        DirectX::XMMATRIX localMatrix = AssImpGetNodeLocalMatrix(srcNode);
        stack.push_back(localMatrix);

        srcNode = srcNode->mParent;
    } while (srcNode);

    DirectX::XMMATRIX worldMatrix = DirectX::XMMatrixIdentity();
    for(std::vector<DirectX::XMMATRIX>::const_reverse_iterator iter = stack.rbegin(); iter != stack.rend(); ++iter)
    {
        DirectX::XMMATRIX localMatrix = *iter;
        worldMatrix = localMatrix * worldMatrix;
    }

    return worldMatrix;
}