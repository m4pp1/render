#include "stdafx.h"
#include "RenderAPI/DeviceTypes.h"
#include "Renderer/Loader/AssImp/AssImpSceneLoader.h"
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
        Resources::RegisterLoader(new AssImpMeshResourceLoader);
    }
    void Done()
    {
        Resources::Done();
    }
};
