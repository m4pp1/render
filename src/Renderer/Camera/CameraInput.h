#pragma once

class Camera;
class Device;
class DeviceInitable;

namespace CameraInput
{
    void        Init();
    DeviceInitable* CreateInitable();

    // accessors for stale code
    void        SetOrbitCamera(bool orbit);
    void        SetRot(const glm::vec3& rot);
    void        SetZoom(const float zoom);
    void        SetPos(const glm::vec3& pos);
    void        SetupForTerrain();

    void        InitForScene(glm::vec3 sceneCentre, float sceneRadius);
    void        Update(Device* device, Camera* camera, float dt);
    void        NextCamera();
    void        DebugRender(Device* device);
}