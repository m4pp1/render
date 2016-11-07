#include "stdafx.h"
#include "Resources/Resources.h"
#include "Loader/AssImp/AssImpSceneLoader.h"
#include "SceneObject/SceneObjectTypeRegistry.h"

class Resource
{
public:
    Resource(const std::string& name)
        :   m_name(name)
        ,   m_master(new SceneObject)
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
    SceneObject* m_master;
    unsigned int m_loadedRefCount;
    typedef std::vector<SceneObject*> InstanceVector;
    InstanceVector m_instancedClones;
};

namespace Resources
{
    typedef std::vector<Resource*> ResourceVector;
    ResourceVector g_resources;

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

    Resource* Resources::Load(const char* filename)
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
        AssImpLoadScene(filename, resource->m_master);

        g_resources.push_back(resource);

        return resource;
    }

    void Resources::Free(Resource* resource)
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

    SceneObject* Resources::CreateInstance(Resource* resource)
    {
        struct CloneHelper
        {
            static void RecursiveClone(SceneObject* srcNode, SceneObject* dstNode)
            {
                const SceneObject::SceneObjectList srcChildren = srcNode->GetChildren();
                for (SceneObject::SceneObjectList::const_iterator iter = srcChildren.begin(); iter != srcChildren.end(); ++iter)
                {
                    SceneObject* srcChild = *iter;

                    SceneObject* dstChild = Clone(srcChild);
                    dstNode->AddChild(dstChild);

                    RecursiveClone(srcChild, dstChild);
                }
            }
        };

        ResourceVector::iterator iter = std::find(g_resources.begin(), g_resources.end(), resource);
        assert(iter != g_resources.end()); // check resource still registered

        SceneObject* clone = Clone(resource->m_master);
        clone->SetCloneRoot();
        CloneHelper::RecursiveClone(resource->m_master, clone);
        resource->m_instancedClones.push_back(clone);
        return clone;
    }

    void Resources::ReleaseInstance(SceneObject* root)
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