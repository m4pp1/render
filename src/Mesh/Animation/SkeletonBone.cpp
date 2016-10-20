#include "stdafx.h"
#include "Mesh/Animation/SkeletonBone.h"
#include "DebugUtil/Locators.h"
#include "DebugUtil/Text.h"
#include "DebugUtil/Line.h"

const bool SkeletonBoneDebug_Any = 0;
const bool SkeletonBoneDebug_Lines = SkeletonBoneDebug_Any && 1;
const bool SkeletonBoneDebug_Locator = SkeletonBoneDebug_Any && 1;
const bool SkeletonBoneDebug_Names = SkeletonBoneDebug_Any && 1;

SkeletonBone::SkeletonBone(const std::string& name, const DirectX::XMMATRIX& localMatrix)
    : m_name(name)
    , m_boneIndex(InvalidBoneIndex)
    , m_localMatrix(localMatrix)
    , m_inverseBindMatrix(DirectX::XMMatrixIdentity())
{
}

SkeletonBone* SkeletonBone::FindChildBone(const std::string& findName)
{
    if (m_name == findName)
        return this;

    for (std::vector<SkeletonBone*>::iterator iter = m_children.begin(); iter != m_children.end(); ++iter)
    {
        SkeletonBone* child = *iter;
        SkeletonBone* result = child->FindChildBone(findName);

        if (result)
            return result;
    }

    return NULL;
}

void SkeletonBone::Render(const DirectX::XMMATRIX& parentMatrix)
{
    DirectX::XMMATRIX boneWorldMatrix = m_localMatrix * parentMatrix;

    if (SkeletonBoneDebug_Locator)
        Locators::Render(boneWorldMatrix);

    if (SkeletonBoneDebug_Names)
        Text::Render3D(m_name.c_str(), boneWorldMatrix.r[3], DirectX::XMFLOAT4(1, 1, 0, 1));

    if (SkeletonBoneDebug_Lines) 
        Line::Render3D(parentMatrix.r[3], boneWorldMatrix.r[3]);

    for (std::vector<SkeletonBone*>::const_iterator iter = m_children.begin(); iter != m_children.end(); ++iter)
    {
        (*iter)->Render(boneWorldMatrix);
    }
}
