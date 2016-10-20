#pragma once
#include "stdafx.h"

class SkeletonBone
{
public:
    SkeletonBone(const std::string& name, const DirectX::XMMATRIX& localMatrix);

    void AddChild(SkeletonBone* child) { m_children.push_back(child); }

    void SetLocalMatrix(const DirectX::XMMATRIX& localMatrix) { m_localMatrix = localMatrix; }
    const DirectX::XMMATRIX& GetLocalMatrix() const { return m_localMatrix; }

    const DirectX::XMMATRIX& GetGlobalMatrix() const { return m_globalMatrix; }

    void SetInverseBindMatrix(const DirectX::XMMATRIX& inverseBindMatrix) { m_inverseBindMatrix = inverseBindMatrix; }
    const DirectX::XMMATRIX& GetInverseBindMatrix() const { return m_inverseBindMatrix; }

    void BuildWorldMatrix(const DirectX::XMMATRIX& parentMatrix);
    void Render(const DirectX::XMMATRIX& parentMatrix);
    SkeletonBone* FindChildBone(const std::string& findName);

private:
    std::string         m_name;
    DirectX::XMMATRIX   m_localMatrix;
    DirectX::XMMATRIX   m_globalMatrix; // TODO: probably shouldn't be here, this means we can't animate in parallel. is 'global' a good name, it means the whole hierarchy
    DirectX::XMMATRIX   m_inverseBindMatrix; // TODO: good name?

    std::vector<SkeletonBone*>  m_children;
};
