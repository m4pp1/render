#include "stdafx.h"
#pragma once

class Device;

class SceneObject
{
public:
    SceneObject();
    ~SceneObject();

    void AddChild(SceneObject* child)
    {
        m_children.push_back(child);
    }

    void RemoveChild(SceneObject* child)
    {
        m_children.remove(child);
    }

    SceneObject* GetParent() const { return m_parent; }
    void SetParent(SceneObject* parent) { m_parent = parent; }

    const DirectX::XMFLOAT4X4& GetLocalMatrix() const { return m_matrix; }
    void SetLocalMatrix(const DirectX::XMFLOAT4X4& matrix) { m_matrix = matrix; }

    DirectX::XMFLOAT4X4 GetWorldMatrix() const; // cache this?

    const std::string& GetName() { return m_name; }
    void SetName(const std::string& name) { m_name = name; }

    void RenderRecursive(Device* device);

private:
    virtual void Render(Device* device) {}

    typedef std::list<SceneObject*> SceneObjectList;

    SceneObject* m_parent;
    SceneObjectList m_children;
    std::string m_name; // gasp!
    DirectX::XMFLOAT4X4 m_matrix;
};