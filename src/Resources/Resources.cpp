#include "stdafx.h"
#include "Resources/Resources.h"
#include "Loader/AssImp/AssImpSceneLoader.h"
#include "Loader/PSK/PSKLoader.h"
#include "SceneObject/SceneObject.h"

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
    Resource(const std::string& name)
        :   m_name(name)
        ,   m_master(new SceneObjectRoot)
        ,   m_loadedRefCount(1)
    {
        m_master->SetName(name);
    }
    ~Resource()
    {
        assert(m_instancedClones.size() == 0); // everthing should have been deleted from the Scene by the time we get here
        delete m_master;
    }

    std::string m_name;
    SceneObjectRoot* m_master;
    unsigned int m_loadedRefCount;
    typedef std::vector<SceneObject*> InstanceVector;
    InstanceVector m_instancedClones;
};

namespace Resources
{
    void Init()
    {
    }

    void Done()
    {
        for (ResourceVector::iterator iter = g_resources.begin(); iter != g_resources.end(); ++iter)
        {
            Resource* resource = *iter;
            delete resource;
        }

        g_resources.clear();
    }

    Resource* Load(const char* filename)
    {
        for (ResourceVector::iterator iter = g_resources.begin(); iter != g_resources.end(); ++iter)
        {
            Resource* resource = *iter;
            if (resource->m_name == filename)
            {
                resource->m_loadedRefCount++;
                return resource;
            }
        }

        Resource* resource = new Resource(filename);

        // TODO: ultimately we could look at the filetype and decide which Loader to use
        // for now we just use AssImp
        const char* ext = strrchr(filename, '.');
        assert(ext);
        ext++;
        if (!strcmp(ext, "psk"))
            ImportPSK(filename, resource->m_master);
        else
            AssImpLoadScene(filename, resource->m_master);

        g_resources.push_back(resource);

        return resource;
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
                const SceneObject::SceneObjectList srcChildren = srcNode->GetChildren();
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