#include "stdafx.h"
#include "Mesh/Animation/Skeleton.h"
#include "contrib/assimp/include/scene.h"
#include "DebugUtil/Locators.h"
#include "DebugUtil/Text.h"
#include "DebugUtil/Line.h"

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
