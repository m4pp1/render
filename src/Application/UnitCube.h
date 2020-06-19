// slightly weirdly, there is nowhere in the main loop you can render debug geometry
class UnitCube : public SceneObject
{
public:
    UnitCube() : SceneObject()
    {
        float half = 0.5f;
        m_bounds.Set(
            glm::vec3(-half, -half, -half),
            glm::vec3(+half, +half, +half));
    }

protected:
    void Render(Device* device, const ObjectRenderData& objectRenderData, const SceneRenderPass sceneRenderPass) const override
    {
        DebugBounds::Queue(GetLocalBounds(), objectRenderData.m_worldMatrix, true);

        // bugged
        //float tiny = 0.5f;
        //DirectX::XMMATRIX tinyMatrix = DirectX::XMMatrixScaling(tiny, tiny, tiny);
        //DebugBounds::Queue(GetLocalBounds(), tiny * objectRenderData.m_worldMatrix, true);
    }
};

