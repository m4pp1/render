#include "stdafx.h"
#include "ObjectRegistry.h"
#include "Callstack.h"
#include "System/Log.h"
#ifdef _WINDOWS
#include "System/RenderDoc.h"
#endif

namespace ObjectRegistry
{
#ifdef ANDROID
#else
    CallstackResolve m_callstackResolve;
#endif

    struct AllocatedObjectKey
    {
        AllocatedObjectKey(const VkObjectType objectType, const uint64_t objectHandle)
        {
            m_objectType = objectType;
            m_objectHandle = objectHandle;
        }

        bool operator<(const AllocatedObjectKey& right) const
        {
            if (m_objectType < right.m_objectType)
                return true;
            else if (m_objectType > right.m_objectType)
                return false;
            else
                return m_objectHandle < right.m_objectHandle;

            return false;
        }

        VkObjectType    m_objectType;
        uint64_t        m_objectHandle;
    };

    struct AllocatedObjectValue
    {
        uint            callstackHash;
    };
    typedef std::map<AllocatedObjectKey, AllocatedObjectValue> TAllocatedObjectsMap;
    TAllocatedObjectsMap m_allocatedObjects;

    const char* VkObjectTypeToName(const VkObjectType objectType)
    {
        #define HANDLE(x) case x: return #x;

        switch (objectType)
        {
            HANDLE(VK_OBJECT_TYPE_UNKNOWN)
            HANDLE(VK_OBJECT_TYPE_INSTANCE)
            HANDLE(VK_OBJECT_TYPE_PHYSICAL_DEVICE)
            HANDLE(VK_OBJECT_TYPE_DEVICE)
            HANDLE(VK_OBJECT_TYPE_QUEUE)
            HANDLE(VK_OBJECT_TYPE_SEMAPHORE)
            HANDLE(VK_OBJECT_TYPE_COMMAND_BUFFER)
            HANDLE(VK_OBJECT_TYPE_FENCE)
            HANDLE(VK_OBJECT_TYPE_DEVICE_MEMORY)
            HANDLE(VK_OBJECT_TYPE_BUFFER)
            HANDLE(VK_OBJECT_TYPE_IMAGE)
            HANDLE(VK_OBJECT_TYPE_EVENT)
            HANDLE(VK_OBJECT_TYPE_QUERY_POOL)
            HANDLE(VK_OBJECT_TYPE_BUFFER_VIEW)
            HANDLE(VK_OBJECT_TYPE_IMAGE_VIEW)
            HANDLE(VK_OBJECT_TYPE_SHADER_MODULE)
            HANDLE(VK_OBJECT_TYPE_PIPELINE_CACHE)
            HANDLE(VK_OBJECT_TYPE_PIPELINE_LAYOUT)
            HANDLE(VK_OBJECT_TYPE_RENDER_PASS)
            HANDLE(VK_OBJECT_TYPE_PIPELINE)
            HANDLE(VK_OBJECT_TYPE_DESCRIPTOR_SET_LAYOUT)
            HANDLE(VK_OBJECT_TYPE_SAMPLER)
            HANDLE(VK_OBJECT_TYPE_DESCRIPTOR_POOL)
            HANDLE(VK_OBJECT_TYPE_DESCRIPTOR_SET)
            HANDLE(VK_OBJECT_TYPE_FRAMEBUFFER)
            HANDLE(VK_OBJECT_TYPE_COMMAND_POOL)
            HANDLE(VK_OBJECT_TYPE_SAMPLER_YCBCR_CONVERSION)
            HANDLE(VK_OBJECT_TYPE_DESCRIPTOR_UPDATE_TEMPLATE)
            HANDLE(VK_OBJECT_TYPE_SURFACE_KHR)
            HANDLE(VK_OBJECT_TYPE_SWAPCHAIN_KHR)
            HANDLE(VK_OBJECT_TYPE_DISPLAY_KHR)
            HANDLE(VK_OBJECT_TYPE_DISPLAY_MODE_KHR)
            HANDLE(VK_OBJECT_TYPE_DEBUG_REPORT_CALLBACK_EXT)
            //whatever these were they aren't in latest sdk ;)
            //HANDLE(VK_OBJECT_TYPE_OBJECT_TABLE_NVX)
            //HANDLE(VK_OBJECT_TYPE_INDIRECT_COMMANDS_LAYOUT_NVX)
            HANDLE(VK_OBJECT_TYPE_DEBUG_UTILS_MESSENGER_EXT)
            HANDLE(VK_OBJECT_TYPE_VALIDATION_CACHE_EXT)
            HANDLE(VK_OBJECT_TYPE_ACCELERATION_STRUCTURE_NV)
            default: break;
        }
        return "unknown";

        #undef HANDLE
    }

    void Created(const VkObjectType objectType, const uint64_t objectHandle)
    {
#ifdef ANDROID
#else
        // create
        ULONG callstackHash = m_callstackResolve.RegisterCurrentCallstack(4);

        AllocatedObjectKey key(objectType, objectHandle);
        assertm(m_allocatedObjects.find(key) == m_allocatedObjects.end(), "%p %s created, but already registered", key.m_objectHandle, VkObjectTypeToName(key.m_objectType));

        AllocatedObjectValue value;
        value.callstackHash = callstackHash;

        m_allocatedObjects[key] = value;
#endif
    }

    void Destroyed(const VkObjectType objectType, const uint64_t objectHandle)
    {
        AllocatedObjectKey key(objectType, objectHandle);

        if (objectType == VK_OBJECT_TYPE_DEVICE/* && RenderDoc::IsRunning()*/)
            return;

        TAllocatedObjectsMap::const_iterator iter = m_allocatedObjects.find(key);
        assertm(iter != m_allocatedObjects.end(), "%x %s deleted but not registered", key.m_objectHandle, VkObjectTypeToName(key.m_objectType));

        m_allocatedObjects.erase(iter);
    }

    static void DumpCallstack(const AllocatedObjectValue& value)
    {
#ifdef ANDROID
#else
        const CallstackResolve::TResolvedCallstack* callstack = m_callstackResolve.Get(value.callstackHash);
        assert(callstack);
        for (CallstackResolve::TResolvedCallstack::const_iterator iter = callstack->begin(); iter != callstack->end(); ++iter)
        {
            // HACK: killing this, i can't resolve callstacks yet anyway
            OutputDebugStringA("  ");
            OutputDebugStringA(iter->c_str());
            OutputDebugStringA("\n");
        }
#endif
    }

    void Leaked(const VkObjectType objectType, const uint64_t objectHandle)
    {
        AllocatedObjectKey key(objectType, objectHandle);

        TAllocatedObjectsMap::const_iterator iter = m_allocatedObjects.find(key);
        assert(iter != m_allocatedObjects.end());

#ifdef ANDROID
        // HACK: killing this, i can't resolve callstacks yet anyway
#else
        OutputDebugStringA("LEAK! see previous line for resource, see below for callstack\n");
#endif
        DumpCallstack(iter->second);

        assert(false);
    }
}