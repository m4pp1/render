#include "stdafx.h"
#include "Renderer/Loader/AssImp/AssImpSkinnedSkeletonLoader.h"
#include "Renderer/Mesh/Animation/Skeleton.h"

#include <assimp/scene.h>

typedef std::map<struct aiNode*, bool> KeepBoneMap;

aiNode* FindChildNodeByName(const aiString& name, aiNode* node)
{
    if (node->mName == name)
        return node;

    for (unsigned int i = 0; i < node->mNumChildren; ++i)
    {
        aiNode* child = node->mChildren[i];
        aiNode* result = FindChildNodeByName(name, child);

        if (result)
            return result;
    }

    return NULL;
}

aiBone* FindBoneInMesh(const aiMesh* mesh, const aiString& name)
{
    for (aiBone** srcBonePtr = mesh->mBones; srcBonePtr < mesh->mBones + mesh->mNumBones; ++srcBonePtr)
    {
        aiBone* srcBone = *srcBonePtr;
        if (srcBone->mName == name)
            return srcBone;
    }
    return NULL;
}

void GatherKeepBones(const aiMesh* mesh, const aiScene* srcScene, const aiNode* meshNode, KeepBoneMap& keepBones)
{
    for (aiBone** srcBonePtr = mesh->mBones; srcBonePtr < mesh->mBones + mesh->mNumBones; ++srcBonePtr)
    {
        aiBone* srcBone = *srcBonePtr;
        aiNode* srcNode = FindChildNodeByName(srcBone->mName, srcScene->mRootNode);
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

void BuildSkeletonFromNodeRecursive(const aiMesh* mesh, aiNode* srcNode, Skeleton* skeleton, SkeletonBone* dstParentBone, const KeepBoneMap& keepBoneMap, bool isRootNode, MeshWeightData& meshWeightData)
{
    glm::matrix srcNodeMatrix = glm::transpose((const glm::matrix&)srcNode->mTransformation);

    KeepBoneMap::const_iterator iter = keepBoneMap.find(srcNode);
    if (iter != keepBoneMap.end())
    {
        aiBone* srcBone = FindBoneInMesh(mesh, srcNode->mName);

        glm::matrix newBoneMatrix;
        if (isRootNode)
            newBoneMatrix = glm::identity_matrix(); // discard matrix of root node, as it will be passed to the render function anyway
        else
            newBoneMatrix = srcNodeMatrix;

        glm::matrix inverseBindMatrix;
        if (srcBone)
            inverseBindMatrix = glm::transpose((const glm::matrix&)srcBone->mOffsetMatrix);
        else
            inverseBindMatrix = glm::identity_matrix();

        size_t dstBoneIndex = skeleton->GetFlatBonesArray().size();

        SkeletonBone* newBone = new SkeletonBone(srcNode->mName.C_Str(), dstBoneIndex, newBoneMatrix, inverseBindMatrix);
        skeleton->AddBoneToFlatArray(newBone);

        if (isRootNode)
            skeleton->SetRoot(newBone);
        else
            dstParentBone->AddChild(newBone);

        for (unsigned int i = 0; i < srcNode->mNumChildren; ++i)
        {
            aiNode* srcNodeChild = srcNode->mChildren[i];
            BuildSkeletonFromNodeRecursive(mesh, srcNodeChild, skeleton, newBone, keepBoneMap, false, meshWeightData);
        }

        if (srcBone)
        {
            for (unsigned int i = 0; i < srcBone->mNumWeights; ++i)
            {
                const aiVertexWeight& srcWeight = srcBone->mWeights[i];

                BoneIndexWeightPair dstWeight;
                dstWeight.boneIndex = dstBoneIndex;
                dstWeight.boneWeight = srcWeight.mWeight;

                meshWeightData[srcWeight.mVertexId].push_back(dstWeight);
            }
        }
    }
}

Skeleton* AssImpLoadSkinnedSkeleton(const aiMesh* mesh, const aiScene* srcScene, const struct aiNode* meshNode, MeshWeightData& meshWeightData)
{
    KeepBoneMap keepBoneMap;
    GatherKeepBones(mesh, srcScene, meshNode, keepBoneMap);

    // start traversal from the parent of the mesh
    Skeleton* skeleton = new Skeleton;

    const struct aiNode* srcNode = meshNode->mParent;
    if (!srcNode)
        srcNode = meshNode; // fallback for standalone animations (ie. no library_geometries, afaics assimp creates dummy geometry in this case)

    BuildSkeletonFromNodeRecursive(mesh, (aiNode*)srcNode, skeleton, NULL, keepBoneMap, true, meshWeightData);

    return skeleton;
}
