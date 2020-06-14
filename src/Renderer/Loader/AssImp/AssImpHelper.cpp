#include "stdafx.h"
#include "Renderer/Loader/AssImp/AssImpHelper.h"
#include "Maths/MiscGLM.h"
#ifdef _WINDOWS
#include "contrib/assimp/include/scene.h"
#else
#include <assimp/scene.h>
#endif

glm::matrix AssImpGetNodeLocalMatrix(const aiNode* srcNode)
{
    const aiMatrix4x4& srcMatrix = srcNode->mTransformation;
    const glm::matrix dstMatrix = glm::transpose((const glm::matrix&)srcMatrix);
    assert(sizeof(srcMatrix) == sizeof(dstMatrix));

    return dstMatrix;
}

glm::matrix AssImpGetNodeWorldMatrix(const aiNode* srcNode)
{
    std::vector<glm::matrix> stack;
    do
    {
        glm::matrix localMatrix = AssImpGetNodeLocalMatrix(srcNode);
        stack.push_back(localMatrix);

        srcNode = srcNode->mParent;
    } while (srcNode);

    glm::matrix worldMatrix = glm::identity_matrix();
    for(std::vector<glm::matrix>::const_reverse_iterator iter = stack.rbegin(); iter != stack.rend(); ++iter)
    {
        glm::matrix localMatrix = *iter;
        worldMatrix = glm::mul(localMatrix, worldMatrix);
    }

    return worldMatrix;
}