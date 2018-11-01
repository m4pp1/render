#pragma once

class Camera;
class Device;

namespace CameraInput
{
    void        Init();

    // accessors for stale code
    void        SetOrbitCamera(bool orbit);
    void        SetRot(const DirectX::XMFLOAT3& rot);
    void        SetZoom(const float zoom);
    void        SetPos(const DirectX::XMFLOAT3& pos);
    void        SetupForTerrain();

    void        InitForScene(DirectX::XMVECTOR sceneCentre, float sceneRadius);
    void        Update(Device* device, Camera* camera, float dt);
    void        NextCamera();
    void        DebugRender(Device* device);
}