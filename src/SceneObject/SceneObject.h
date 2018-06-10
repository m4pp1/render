#pragma once
#include "stdafx.h"
#include "Maths/Bounds.h"

class Device;
class SceneObject;
class Resource;
class Scene;
class SceneVisTest;
namespace Resources { SceneObject* CreateInstance(Resource* resource); }

class SceneObject : public AlignedClass
{
public:
    typedef std::list<SceneObject*> SceneObjectList;
    friend SceneObject* Resources::CreateInstance(Resource* resource);

    SceneObject();
    virtual ~SceneObject();

    void AddChild(SceneObject* child);
    void RemoveChild(SceneObject* child);
    const SceneObjectList& GetChildren() const { return m_children; }

    SceneObject* GetParent() const { return m_parent; }
    void SetParent(SceneObject* parent) { m_parent = parent; }

    const DirectX::XMMATRIX& GetLocalMatrix() const { return m_matrix; }
    void SetLocalMatrix(const DirectX::XMMATRIX& matrix) { m_matrix = matrix; }

    DirectX::XMMATRIX GetWorldMatrix() const; // cache this?

    const std::string& GetName() const { return m_name; }
    void SetName(const std::string& name) { m_name = name; }

    void UpdateRecursive(Scene* scene, float dt); // does this even make sense
    void RenderRecursive(Device* device, const SceneVisTest& visTest, const DirectX::XMMATRIX& parentMatrix, int sceneRenderPass);

    // BUG: GetWorldBounds() doesn't recurse down, so you only get the bounding for the current object
    // Scene::CalcBounds() could function as a basis for fix
    const Bounds& GetLocalBounds() const { return m_bounds; }
    Bounds GetWorldBounds() const { return m_bounds.Transform(GetWorldMatrix()); } // slow!

protected:
    // for Resources
    SceneObject(SceneObject* cloneSource);
    virtual SceneObject* CloneSelf() { return new SceneObject(this); }
    bool IsClone() const { return m_isClone; }

    bool IsVisible(const SceneVisTest& visTest, const DirectX::XMMATRIX& worldMatrix) const;

    virtual void Update(Scene* scene, float dt) {}
    virtual bool Render(Device* device, const DirectX::XMMATRIX& worldMatrix, const int sceneRenderPass) { return true; }

    Bounds m_bounds;
    std::string m_name;
    DirectX::XMMATRIX m_matrix;

    SceneObject* m_parent;
    SceneObjectList m_children;

private:
    bool m_isClone;
};