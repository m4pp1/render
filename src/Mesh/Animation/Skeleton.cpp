#include "stdafx.h"
#include "Mesh/Animation/Skeleton.h"
#include "contrib/assimp/include/scene.h"

aiNode* FindNode(const aiString& name, aiNode* node)
{
    if (node->mName == name)
        return node;

    for (unsigned int i = 0; i < node->mNumChildren; ++i)
    {
        aiNode* child = node->mChildren[i];
        aiNode* result = FindNode(name, child);

        if (result)
            return result;
    }

    return NULL;
}

aiBone* FindBone(const aiMesh* mesh, const aiString& name)
{
    for (aiBone** srcBonePtr = mesh->mBones; srcBonePtr < mesh->mBones + mesh->mNumBones; ++srcBonePtr)
    {
        aiBone* srcBone = *srcBonePtr;
        if (srcBone->mName == name)
            return srcBone;
    }
    return NULL;
}

typedef std::map<struct aiNode*, bool> KeepBoneMap;

void GatherBones(const aiMesh* mesh, const aiScene* srcScene, const aiNode* meshNode, KeepBoneMap& keepBones)
{
    for (aiBone** srcBonePtr = mesh->mBones; srcBonePtr < mesh->mBones + mesh->mNumBones; ++srcBonePtr)
    {
        aiBone* srcBone = *srcBonePtr;
        aiNode* srcNode = FindNode(srcBone->mName, srcScene->mRootNode);
        assert(srcNode);

        aiNode* iterNode = srcNode->mParent;
        while (iterNode)
        {
            keepBones[iterNode] = true;

            if (iterNode == meshNode || iterNode == meshNode->mParent)
            {
                break;
            }

            iterNode = iterNode->mParent;
        }
    }
}

void BuildSkeletonFromNode(const aiMesh* mesh, aiNode* srcNode, Skeleton* skeleton, Bone* dstParentBone, const KeepBoneMap& keepBoneMap, bool isRootNode)
{
    DirectX::XMMATRIX srcNodeMatrix = DirectX::XMMatrixTranspose(DirectX::XMLoadFloat4x4((const DirectX::XMFLOAT4X4*)&srcNode->mTransformation));

    KeepBoneMap::const_iterator iter = keepBoneMap.find(srcNode);
    if (iter != keepBoneMap.end())
    {
        aiBone* srcBone = FindBone(mesh, srcNode->mName);

        Bone* newBone = new Bone;
        newBone->name = srcNode->mName.C_Str();
        newBone->matrix = srcBone ? DirectX::XMMatrixTranspose(DirectX::XMLoadFloat4x4((const DirectX::XMFLOAT4X4*)&srcBone->mOffsetMatrix)) : DirectX::XMMatrixIdentity();
        if (srcBone)
        {
            DirectX::XMMATRIX matrix = DirectX::XMLoadFloat4x4((const DirectX::XMFLOAT4X4*)&srcBone->mOffsetMatrix);
            matrix = DirectX::XMMatrixTranspose(matrix);
            //matrix = DirectX::XMMatrixInverse(NULL, matrix);

            newBone->matrix = srcNodeMatrix;//matrix;//matrix * srcNodeMatrix;//srcNodeMatrix * matrix;
        }
        else
            newBone->matrix = srcNodeMatrix;// DirectX::XMMatrixIdentity();

        newBone->parent = dstParentBone;

        if (isRootNode)
            newBone->matrix = DirectX::XMMatrixIdentity();

        if (isRootNode)
            skeleton->root = newBone;
        else
            dstParentBone->children.push_back(newBone);

        for (unsigned int i = 0; i < srcNode->mNumChildren; ++i)
        {
            aiNode* srcNodeChild = srcNode->mChildren[i];
            BuildSkeletonFromNode(mesh, srcNodeChild, skeleton, newBone, keepBoneMap, false);
        }
    }
}

Skeleton* BuildSkeleton(const aiMesh* mesh, const aiScene* srcScene, const struct aiNode* meshNode)
{
    KeepBoneMap keepBoneMap;
    GatherBones(mesh, srcScene, meshNode, keepBoneMap);

    // start traversal from the parent of the mesh
    Skeleton* skeleton = new Skeleton;
    BuildSkeletonFromNode(mesh, /*srcScene->mRootNode*/(aiNode*)meshNode->mParent, skeleton, NULL, keepBoneMap, true);

    return skeleton;
}
