#include "stdafx.h"
#include "RenderAPI/DeviceTypes.h"
#ifdef USE_ASSIMP
#include "Renderer/Loader/AssImp/AssImpSceneLoader.h"
#endif
#include "Renderer/Loader/PSK/PSKLoader.h"
#include "Renderer/Loader/W2Mesh/W2MeshLoader.h"
#include "Renderer/Scene/Resources/Resources.h"

class AppResourcesWrapper : public ResourcesWrapper
{
public:
    void Init()
    {
        Resources::Init();
        Resources::RegisterLoader(new PSKResourceLoader);
        Resources::RegisterLoader(new W2MeshResourceLoader);
        #ifdef USE_ASSIMP
        Resources::RegisterLoader(new AssImpMeshResourceLoader);
        #endif
    }
    void Done()
    {
        Resources::Done();
    }
};
