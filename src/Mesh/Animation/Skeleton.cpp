#include "stdafx.h"
#include "Mesh/Animation/Skeleton.h"
#include "contrib/assimp/include/scene.h"
#include "DebugUtil/Locators.h"
#include "DebugUtil/Text.h"
#include "DebugUtil/Line.h"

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

aiBone* FindBone(const aiMesh* mesh, const aiString& name) // TODO: FindBoneInMesh or something?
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

        aiNode* iterNode = srcNode;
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

void BuildSkeletonFromNode(const aiMesh* mesh, aiNode* srcNode, Skeleton* skeleton, Bone* dstParentBone, const KeepBoneMap& keepBoneMap, bool isRootNode, MeshWeightData& meshWeightData)
{
    DirectX::XMMATRIX srcNodeMatrix = DirectX::XMMatrixTranspose(DirectX::XMLoadFloat4x4((const DirectX::XMFLOAT4X4*)&srcNode->mTransformation));

    KeepBoneMap::const_iterator iter = keepBoneMap.find(srcNode);
    if (iter != keepBoneMap.end())
    {
        aiBone* srcBone = FindBone(mesh, srcNode->mName);

        Bone* newBone = new Bone;
        newBone->name = srcNode->mName.C_Str();
        if (isRootNode)
            newBone->matrix = DirectX::XMMatrixIdentity(); // discard matrix of root node, as it will be passed to the render function anyway
        else
            newBone->matrix = srcNodeMatrix;

        if (isRootNode)
            skeleton->root = newBone;
        else
            dstParentBone->children.push_back(newBone);

        for (unsigned int i = 0; i < srcNode->mNumChildren; ++i)
        {
            aiNode* srcNodeChild = srcNode->mChildren[i];
            BuildSkeletonFromNode(mesh, srcNodeChild, skeleton, newBone, keepBoneMap, false, meshWeightData);
        }

        if (srcBone)
        {
            size_t dstBoneIndex = skeleton->flatBonesArray.size();
            skeleton->flatBonesArray.push_back(newBone);

            newBone->inverseBindMatrix = DirectX::XMMatrixTranspose(DirectX::XMLoadFloat4x4((const DirectX::XMFLOAT4X4*)&srcBone->mOffsetMatrix));

            for (unsigned int i = 0; i < srcBone->mNumWeights; ++i)
            {
                const aiVertexWeight& srcWeight = srcBone->mWeights[i];

                BoneIndexWeightPair dstWeight;
                dstWeight.boneIndex = dstBoneIndex;
                dstWeight.boneWeight = srcWeight.mWeight;

                meshWeightData[srcWeight.mVertexId].push_back(dstWeight);
            }
        }
        else
        {
            newBone->inverseBindMatrix = DirectX::XMMatrixIdentity();
        }
    }
}

Skeleton* BuildSkeleton(const aiMesh* mesh, const aiScene* srcScene, const struct aiNode* meshNode, MeshWeightData& meshWeightData)
{
    KeepBoneMap keepBoneMap;
    GatherBones(mesh, srcScene, meshNode, keepBoneMap);

    // start traversal from the parent of the mesh
    Skeleton* skeleton = new Skeleton;
    BuildSkeletonFromNode(mesh, (aiNode*)meshNode->mParent, skeleton, NULL, keepBoneMap, true, meshWeightData);

    return skeleton;
}

Bone* Bone::FindBone(const std::string& findName)
{
    if (name == findName)
        return this;

    for (std::vector<Bone*>::iterator iter = children.begin(); iter != children.end(); ++iter)
    {
        Bone* child = *iter;
        Bone* result = child->FindBone(findName);

        if (result)
            return result;
    }

    return NULL;
}

void Bone::BuildWorldMatrix(const DirectX::XMMATRIX& parentMatrix)
{
    globalMatrix = matrix * parentMatrix;

    for (std::vector<Bone*>::const_iterator iter = children.begin(); iter != children.end(); ++iter)
    {
        (*iter)->BuildWorldMatrix(globalMatrix);
    }
}

void Bone::Render(const DirectX::XMMATRIX& parentMatrix)
{
    DirectX::XMMATRIX boneWorldMatrix = matrix * parentMatrix;

    Locators::Render(boneWorldMatrix);
    Text::Render3D(name.c_str(), boneWorldMatrix.r[3], DirectX::XMFLOAT4(1, 1, 0, 1));
    Line::Render3D(parentMatrix.r[3], boneWorldMatrix.r[3]);

    for (std::vector<Bone*>::const_iterator iter = children.begin(); iter != children.end(); ++iter)
    {
        (*iter)->Render(boneWorldMatrix);
    }
}

