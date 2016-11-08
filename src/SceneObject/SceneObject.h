#pragma once
#include "stdafx.h"
#include "Maths/Bounds.h"

class Device;
enum SceneObjectType;

class SceneObject : public AlignedClass
{
public:
    typedef std::list<SceneObject*> SceneObjectList;

    SceneObject(SceneObjectType sceneObjectType = (SceneObjectType)0);
    SceneObject(SceneObject* cloneSource); // only for use in SceneObjectTypeRegistry
    virtual ~SceneObject();

    SceneObjectType GetSceneObjectType() const { return m_sceneObjectType; }
    void SetCloneRoot() { m_cloneType = CloneType_Root; }

    void AddChild(SceneObject* child)
    {
        m_children.push_back(child);
        child->SetParent(this);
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

    const std::string& GetName() const { return m_name; }
    void SetName(const std::string& name) { m_name = name; }

    void UpdateRecursive(float dt); // does this even make sense
    void RenderRecursive(Device* device);

    const Bounds& GetLocalBounds() const { return m_bounds; }
    Bounds GetWorldBounds() const { return m_bounds.Transform(m_matrix); }

protected:
    virtual void Update(float dt) {}
    virtual void Render(Device* device) {}

    bool IsClone() const { return m_cloneType != CloneType_None; }

    Bounds m_bounds;
    std::string m_name;
    DirectX::XMMATRIX m_matrix;

    SceneObject* m_parent;
    SceneObjectList m_children;

private:
    enum CloneType
    {
        CloneType_None,
        CloneType_Root,
        CloneType_Child
    } m_cloneType;
    SceneObjectType m_sceneObjectType;
};