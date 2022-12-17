#include "stdafx.h"
#include "RenderAPI/Base/State/RasteriserStateSetup.h"
#include "RenderAPI/Base/State/DepthStencilStateSetup.h"
#include "RenderAPI/Base/State/BlendStateSetup.h"

class Device;
class VertexBuffer;
class IndexBuffer;
struct MaterialSetup;
class Material;
class PipelineState;

class UnitCube
{
public:
    UnitCube(
        Device* device,
        const RasteriserStateSetup& rsSetup,
        const DepthStencilStateSetup& dsSetup,
        const BlendStateSetup& bsSetup,
        const MaterialSetup* materialSetup,
        std::vector<std::string>* defines = nullptr,
        const char* vertShaderFilename = nullptr,
        const char* fragShaderFilename = nullptr);
    ~UnitCube();

    Material* GetMaterial() { return m_material; }
    void Render(Device* device, const glm::matrix& matrix);

private:
    Material* m_material;
    PipelineState* m_pipeline;

    VertexBuffer* m_vertexBuffer;
    IndexBuffer* m_indexBuffer;
};