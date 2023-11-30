#include "stdafx.h"
#include "Renderer/Scene/Resources/Resources.h"
#include "Renderer/Scene/Object/SceneObject.h"
#include "Renderer/Scene/Scene.h"
#include "System/FileSystem.h"

class Resource
{
public:
    Resource(const std::string& name, const ResourceParams& params, Scene* scene)
        :   m_name(name)
        ,   m_params(params)
        ,   m_refCount(1)
    {
        SceneObject::Setup setup;
        setup.name = name;
        m_master = SceneObject::Create<SceneObject>(setup, scene->GetRoot());
        m_master->SetNullBounds();
    }

    ~Resource()
    {
    }

    std::string m_name;
    ResourceParams m_params;
    SceneObject* m_master;
    unsigned int m_refCount;
};

namespace Resources
{
    std::vector<ResourceLoader*> g_loaders;

    typedef std::vector<Resource*> ResourceVector;
    ResourceVector g_resources;
    Scene* g_scene;

    void Init()
    {
        g_scene = new Scene(nullptr);
        g_scene->GetRoot()->SetName("resources");
    }

    void RegisterLoader(ResourceLoader* loader)
    {
        assertm(std::find(g_loaders.begin(), g_loaders.end(), loader) == g_loaders.end(), "loader already registered");
        g_loaders.push_back(loader);
    }

    void Done()
    {
        assertm(g_resources.size() == 0, "some resources were not manually Free()d");

        for (ResourceLoader* loader : g_loaders)
            delete loader;
        g_loaders.clear();

        delete g_scene;
        g_scene = nullptr;
    }

    Resource* Load(const char* filename, const ResourceParams& params)
    {
        for (Resource* resource : g_resources)
        {
            if (resource->m_name == filename && resource->m_params.Matches(params))
            {
                resource->m_refCount++;
                return resource;
            }
        }

        std::string dir, name, ext;
        FileSystem::SplitFilename(filename, dir, name, ext);

        if (FileSystem::PushCWD(dir))
        {
            std::string fullName(name);
            fullName.append(".");
            fullName.append(ext);

            Resource* resource = new Resource(filename, params, g_scene);

            bool foundLoader = false;
            for (ResourceLoader* loader : g_loaders)
            {
                if (loader->SupportsExtension(ext.c_str()))
                {
                    loader->Import(fullName.c_str(), params, resource->m_master);
                    foundLoader = true;
                }
            }

            if (!foundLoader)
                assertm(false, "%s: no loader found for file", filename);

            FileSystem::PopCWD();

            g_resources.push_back(resource);

            return resource;
        }

        assert(false);
        return NULL;
    }

    void Free(Resource* resource)
    {
        ResourceVector::iterator iter = std::find(g_resources.begin(), g_resources.end(), resource);
        assert(iter != g_resources.end()); // check resource still registered

        assert(resource->m_refCount > 0);
        --resource->m_refCount;

        if (resource->m_refCount == 0)
        {
            //assert(resource->m_instancedClones.size() == 0); // all instances must have been destroyed to free the resource

            g_resources.erase(iter);
            delete resource;
        }
    }

    SceneObject* CreateInstance(Resource* resource, SceneObject* attachObject)
    {
        struct CloneHelper
        {
            static void RecursiveClone(SceneObject* srcNode, SceneObject* dstNode)
            {
                const SceneObject::SceneObjectList& srcChildren = srcNode->GetChildren();
                for (SceneObject::SceneObjectList::const_iterator iter = srcChildren.begin(); iter != srcChildren.end(); ++iter)
                {
                    SceneObject* srcChild = *iter;
                    SceneObject* dstChild = SceneObject::Clone(srcChild, dstNode);

                    RecursiveClone(srcChild, dstChild);
                }
            }
        };

        ResourceVector::iterator iter = std::find(g_resources.begin(), g_resources.end(), resource);
        assert(iter != g_resources.end()); // check resource still registered

        SceneObject* clone = SceneObject::Clone(resource->m_master, attachObject);
        CloneHelper::RecursiveClone(resource->m_master, clone);
        return clone;
    }

    SceneObject* GetRootAndAddRef(Resource* resource)
    {
        resource->m_refCount++;
        return resource->m_master;
    }
}