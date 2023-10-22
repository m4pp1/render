#include "stdafx.h"
#include "Renderer/Scene/Resources/Resources.h"
#include "Renderer/Scene/Object/SceneObject.h"
#include "System/FileSystem.h"

namespace Resources
{
    void ReleaseInstance(SceneObject* root);

    typedef std::vector<Resource*> ResourceVector;
    ResourceVector g_resources;
}

class SceneObjectRoot : public SceneObject
{
public:
    SceneObjectRoot()
        : SceneObject()
        , m_isMaster(true)
    {
    }

    ~SceneObjectRoot()
    {
        if (m_isMaster == false)
            Resources::ReleaseInstance(this);
    }

    SceneObjectRoot(SceneObject* cloneSource)
        : SceneObject(cloneSource)
        , m_isMaster(false)
    {
    }

    // important: public method
    virtual SceneObject* CloneSelf()
    {
        return new SceneObjectRoot(this);
    }

private:
    bool m_isMaster;
};

class Resource
{
public:
    Resource(const std::string& name, const ResourceParams& params)
        :   m_name(name)
        ,   m_params(params)
        ,   m_master(new SceneObjectRoot)
        ,   m_loadedRefCount(1)
    {
        m_master->SetName(name);
        m_master->SetNullBounds();
    }

    ~Resource()
    {
        assert(m_instancedClones.size() == 0); // everthing should have been deleted from the Scene by the time we get here
        delete m_master;
    }

    std::string m_name;
    ResourceParams m_params;
    SceneObjectRoot* m_master;
    unsigned int m_loadedRefCount;
    typedef std::vector<SceneObject*> InstanceVector;
    InstanceVector m_instancedClones;
};

namespace Resources
{
    std::vector<ResourceLoader*> g_loaders;

    void Init()
    {
    }

    void RegisterLoader(ResourceLoader* loader)
    {
        assertm(std::find(g_loaders.begin(), g_loaders.end(), loader) == g_loaders.end(), "loader already registered");
        g_loaders.push_back(loader);
    }

    void Done()
    {
        for (Resource* resource : g_resources)
            delete resource;
        g_resources.clear();

        for (ResourceLoader* loader : g_loaders)
            delete loader;
        g_loaders.clear();
    }

    Resource* Load(const char* filename, const ResourceParams& params)
    {
        for (Resource* resource : g_resources)
        {
            if (resource->m_name == filename && resource->m_params.Matches(params))
            {
                resource->m_loadedRefCount++;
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

            Resource* resource = new Resource(filename, params);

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

        assert(resource->m_loadedRefCount > 0);
        --resource->m_loadedRefCount;

        if (resource->m_loadedRefCount == 0)
        {
            assert(resource->m_instancedClones.size() == 0); // all instances must have been destroyed to free the resource

            g_resources.erase(iter);
            delete resource;
        }
    }

    SceneObject* CreateInstance(Resource* resource)
    {
        struct CloneHelper
        {
            static void RecursiveClone(SceneObject* srcNode, SceneObject* dstNode)
            {
                const SceneObject::SceneObjectList& srcChildren = srcNode->GetChildren();
                for (SceneObject::SceneObjectList::const_iterator iter = srcChildren.begin(); iter != srcChildren.end(); ++iter)
                {
                    SceneObject* srcChild = *iter;

                    SceneObject* dstChild = srcChild->CloneSelf();
                    dstNode->AddChild(dstChild);

                    RecursiveClone(srcChild, dstChild);
                }
            }
        };

        ResourceVector::iterator iter = std::find(g_resources.begin(), g_resources.end(), resource);
        assert(iter != g_resources.end()); // check resource still registered

        SceneObject* clone = resource->m_master->CloneSelf();
        CloneHelper::RecursiveClone(resource->m_master, clone);
        resource->m_instancedClones.push_back(clone);
        return clone;
    }

    void ReleaseInstance(SceneObject* root)
    {
        for (ResourceVector::iterator resourceIter = g_resources.begin(); resourceIter != g_resources.end(); ++resourceIter)
        {
            Resource* resource = *resourceIter;
            Resource::InstanceVector& resourceInstances = resource->m_instancedClones;

            Resource::InstanceVector::iterator foundInstance = std::find(resourceInstances.begin(), resourceInstances.end(), root);
            if (foundInstance != resourceInstances.end())
            {
                resourceInstances.erase(foundInstance);
                return;
            }
        }

        assert(false); // root is not an instance clone of any resource
    }
}