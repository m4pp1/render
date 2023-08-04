#include "stdafx.h"
#include "Renderer/Camera/CameraInput.h"
#include "Renderer/Camera/Inputs/FlyCameraInput.h"
#include "Renderer/Camera/Inputs/OrbitCameraInput.h"
#include "Renderer/DebugUtil/DebugText.h"
#include "RenderAPI/Core/Camera/Camera.h"
#include "RenderAPI/Device.h"
#include "System/Input.h"

#define DEFAULT_ORBIT_CAMERA

float CameraMoveSpeed = 0.05f;//1.0f;
float CameraRotateSpeed = ((float)M_PI * 2.0f) / 60.0f;
float MouseSpeedMultiplier = 0.1f;

OrbitCameraInput    g_orbitCameraInput;
FlyCameraInput      g_flyCameraInput;

typedef std::vector<BaseCameraInput*> CameraVector;

BaseCameraInput*                g_activeCameraInput = NULL;
CameraVector                    g_allCameras;
bool                            g_firstUpdate;

void CameraInput::Init()
{
#if 0 // original values before i used 'dt' >_<
    CameraMoveSpeed   = 0.25f * 0.05f;//1.0f;
    CameraRotateSpeed = 0.5f * ((float)M_PI * 2.0f) / 60.0f;
#else
    CameraMoveSpeed = 0.25f * 0.05f * 60.0f;
    CameraRotateSpeed = 0.5f * ((float)M_PI * 2.0f);
    MouseSpeedMultiplier = 0.1f * 60.0f;
#endif

    g_orbitCameraInput.Init();
    g_flyCameraInput.Init();

    g_allCameras.clear();
    g_allCameras.push_back(&g_orbitCameraInput);
    g_allCameras.push_back(&g_flyCameraInput);

    #ifdef DEFAULT_ORBIT_CAMERA
    g_activeCameraInput = &g_orbitCameraInput;
    #else
    g_activeCameraInput = &g_flyCameraInput;
    #endif

    g_firstUpdate = true;
}

// helper class to avoid having to make DebugGraphNode depdendant on us
// remember to register the initable *after* DebugGraphNode
// tbh we could also have Render() callback things and have it called before DebugGraphNode
class CameraViewportTextCallback : public DeviceInitable
{
public:
    CameraViewportTextCallback() {}

    void BeginView(Device* device) override
    {
        CameraInput::DebugRender(device);
    }
};

DeviceInitable* CameraInput::CreateInitable()
{
    return new CameraViewportTextCallback;
}

void CameraInput::SetOrbitCamera(bool orbit)
{
    if (orbit)
        g_activeCameraInput = &g_orbitCameraInput;
    else
        g_activeCameraInput = &g_flyCameraInput;

    //g_firstUpdate = true;
}

void CameraInput::SetRot(const glm::vec3& rot)
{
    g_orbitCameraInput.SetRot(rot);
    g_flyCameraInput.SetRot(rot);
}

void CameraInput::SetZoom(const float zoom)
{
    g_orbitCameraInput.SetZoom(zoom);
}

void CameraInput::InitForScene(glm::vec3 sceneCentre, float sceneRadius)
{
    for(std::vector<BaseCameraInput*>::iterator iter = g_allCameras.begin(); iter != g_allCameras.end(); ++iter)
        (*iter)->InitForScene(sceneCentre, sceneRadius);
}

void CameraInput::SetupForTerrain()
{
    //CameraRotateSpeed *= 0.25f;
    //CameraMoveSpeed *= 0.25f;
}

void CameraInput::SetPos(const glm::vec3& pos)
{
    g_flyCameraInput.SetPos(pos);
}

void CameraInput::Update(Device* device, Camera* camera, float dt)
{
    const Input::State& state = Input::GetState();

    // update camera
    if (g_firstUpdate)
    {
        assert(g_activeCameraInput);
        g_activeCameraInput->UpdateCameraFromVars(camera);
        g_firstUpdate = false;
    }

#if 0 // this is done in View::InternalRender()
    // set camera to device
    device->SetCamera(camera);
#endif

    // handle cycle through cameras
    if (Input::Pressed(' '))
        NextCamera();

    // update camera for next frame
    BaseCameraInput::CommonCameraData commonData;
    commonData.m_moveSpeed = CameraMoveSpeed * dt;
    commonData.m_rotateSpeed = CameraRotateSpeed * dt;
    commonData.m_mouseSpeedMultiplier = MouseSpeedMultiplier * dt;

    assert(g_activeCameraInput);
    g_activeCameraInput->UpdateVarsFromInputs(state, camera, commonData);

    // finally, update the camera with the new variables
    g_activeCameraInput->UpdateCameraFromVars(camera);
}

void CameraInput::NextCamera()
{
    CameraVector::iterator iter = std::find(g_allCameras.begin(), g_allCameras.end(), g_activeCameraInput);
    assert(iter != g_allCameras.end());

    while (true)
    {
        if (*iter != g_activeCameraInput)
        {
            g_activeCameraInput = *iter;
            break;
        }

        if (++iter == g_allCameras.end())
            iter = g_allCameras.begin();
    }
}

void CameraInput::DebugRender(Device* device)
{
    g_activeCameraInput->DebugRender(device);
}
