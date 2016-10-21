#pragma once
#include "stdafx.h"
#include "Maths/Bounds.h"

class Device;

class SceneObject : public AlignedAllocationPolicy<16>
{
public:
    typedef std::list<SceneObject*> SceneObjectList;

    SceneObject();
    virtual ~SceneObject();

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

    const SceneObjectList& GetChildren() const { return m_children; }

    const DirectX::XMMATRIX& GetLocalMatrix() const { return m_matrix; }
    void SetLocalMatrix(const DirectX::XMMATRIX& matrix) { m_matrix = matrix; }

    DirectX::XMMATRIX GetWorldMatrix() const; // cache this?

    const std::string& GetName() { return m_name; }
    void SetName(const std::string& name) { m_name = name; }

    void UpdateRecursive(float dt); // does this even make sense
    void RenderRecursive(Device* device);

    const Bounds& GetLocalBounds() const { return m_bounds; }
    Bounds GetWorldBounds() const { return m_bounds.Transform(m_matrix); }

protected:
    virtual void Update(float dt) {}
    virtual void Render(Device* device) {}

    Bounds m_bounds;

private:

    SceneObject* m_parent;
    SceneObjectList m_children;
    std::string m_name; // gasp!
    DirectX::XMMATRIX m_matrix;
};