#pragma once
#include "stdafx.h"
#include "Maths/Bounds.h"
#include "Tweak/TweakClass.h"

class Device;
class SceneObject;
class Resource;
class Scene;
class Camera;
class SceneVisTest;
struct ObjectRenderData;
struct SceneGatherData;
struct SceneObjectGatherData;
enum SceneRenderPass : int;

typedef uint64_t SceneObjectSortKey;
typedef uint32_t SceneObjectType;

class SceneObject : public AlignedClass, public TweakClass
{
public:
    typedef std::list<SceneObject*> SceneObjectList;
    friend class ImmediateSceneRenderer;
    friend class FrustumCulledSceneRenderer;

    // construction
    struct Setup
    {
        std::string name;
        glm::matrix* matrix = nullptr;
    };

    template<typename T>
    static T* Create(const typename T::Setup& setup, SceneObject* parent)
    {
        T* instance = new T(setup);
        if (parent)
            parent->AddChild(instance);
        instance->PostCreate();
        return instance;
    }

    static SceneObject* Clone(SceneObject* ref, SceneObject* parent)
    {
        SceneObject* instance = ref->CloneSelf();
        if (parent)
            parent->AddChild(instance);
        instance->PostCreate();
        return instance;
    }

    virtual ~SceneObject();

    virtual bool IsA(SceneObjectType type) const { return false; }
    virtual void PostCreate();

    void SetNullBounds() { m_bounds.SetNull(); }

    void AddChild(SceneObject* child);
    void RemoveChild(SceneObject* child);
    const SceneObjectList& GetChildren() const { return m_children; }
    const SceneObject* GetChildByPath(const char* path) const;
    const SceneObject* GetFirstChildOfType(SceneObjectType type) const;

    SceneObject* GetParent() const { return m_parent; }
    // SetParent() should not be called directly, use AddChild()

    const glm::matrix& GetLocalMatrix() const { return m_matrix; }
    void SetLocalMatrix(const glm::matrix& matrix) { m_matrix = matrix; }

    glm::matrix GetWorldMatrix() const; // cache this?

    const std::string& GetName() const { return m_name; }
    void SetName(const std::string& name) { m_name = name; }
    void GetFullName(std::string& fullname) const;

    // see SceneObjectFlags.h
    const int GetFlags() const { return m_flags; }
    void SetFlags(const int flags) { m_flags = flags; }
    void SetFlagBits(const int flags) { m_flags |= flags; }
    void ClrFlagBits(const int flags) { m_flags &= ~flags; }

    void SetCullAndFadeDistances(float cullDist, float fadeDist);

    void UpdateRecursive(Scene* scene, float dt); // does this even make sense

    bool GatherObjectRenderData(Camera* camera, glm::matrix worldMatrix, ObjectRenderData& data) const;
    void RenderObject(Device* device, const ObjectRenderData& data, const SceneRenderPass sceneRenderPass) const;

    // BUG: GetWorldBounds() doesn't recurse down, so you only get the bounding for the current object
    // Scene::CalcBounds() could function as a basis for fix
    const Bounds& GetLocalBounds() const { return m_bounds; }
    Bounds GetWorldBounds() const { return m_bounds.Transform(GetWorldMatrix()); } // slow!

    const SceneObjectSortKey GetSortKey() const { return m_sortKey; }

    // SceneObjects can hold references to Resources
    void AddRefResource(Resource* resource);
    void ReleaseResource(Resource* resource);
    void ReleaseAllResources();

protected:
    SceneObject(const Setup& setup);
    // for Resources
    SceneObject(SceneObject* cloneSource);
    virtual SceneObject* CloneSelf() { return new SceneObject(this); }
    bool IsClone() const { return m_isClone; }

    virtual void Update(Scene* scene, float dt) {}
    virtual void Render(Device* device, const ObjectRenderData& renderData, const SceneRenderPass sceneRenderPass) const {}

    std::string m_name;
    Bounds m_bounds;
    glm::matrix m_matrix;
    int m_sceneRenderPassMask;

    SceneObject* m_parent;
    SceneObjectList m_children;

    SceneObjectSortKey m_sortKey;

private:
    int m_flags;
    bool m_isClone;
    bool m_isVisible = true;
    float m_cullDist;
    float m_fadeDist;
    std::vector<Resource*> m_heldResources;
};