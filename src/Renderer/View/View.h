// design intention is View is an optional helper layer, if you wanted to use Scene directly instead that should be ok

#pragma once
#include "stdafx.h"
#include "RenderAPI/Device.h" // unusually include Device.h in a header, for it's ViewVars

class Device;
class Camera;
class Scene;
class ViewLighting;
class DeferredLighting;
class Texture;

class View
{
public:
    View()
        : m_name(NULL)
    {
    }

    virtual ~View()
    {
    }

    void SetViewName(const char* passName)
    {
        m_name = passName;
    }

    virtual void Render(Device* device, Camera* camera, Scene& scene, const ViewLighting& viewLighting);

protected:
    void InternalRender(Device* device, Camera* camera, Scene& scene, const ViewLighting& viewLighting, Device::ViewVars* viewVars);

private:
    const char* m_name;
};