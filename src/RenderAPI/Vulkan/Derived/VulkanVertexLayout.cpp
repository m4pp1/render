#include "stdafx.h"
#include "RenderAPI/Vulkan/Derived/VulkanVertexLayout.h"

const int VulkanLayout_MaxColours = 4; // renderdoc seems to freak out when EVulkanLayout_TexCoordBase gives numbers >= 16
const int VulkanLayout_MaxTexCoord = 8;

enum EVulkanLocation
{
    EVulkanLayout_Position,             // 0
    EVulkanLayout_Normal,               // 1
    EVulkanLayout_BiNormal,             // 2
    EVulkanLayout_Tangent,              // 3
    EVulkanLayout_BlendIndices,         // 4
    EVulkanLayout_BlendWeight,          // 5
    EVulkanLayout_ColourBase = 8,       // 8
    EVulkanLayout_TexCoordBase =        /*12*/ EVulkanLayout_ColourBase + VulkanLayout_MaxColours,
};

struct Format
{
    VkFormat        format;
    unsigned int    bytes;      // TODO: i think baseclass does this?
} formatLUT[] =
{
    { VK_FORMAT_R32G32_SFLOAT,              2 * 4 },    // Format_Float2
    { VK_FORMAT_R32G32B32_SFLOAT,           3 * 4 },    // Format_Float3
    { VK_FORMAT_R32G32B32A32_SFLOAT,        4 * 4 },    // Format_Float4
    { VK_FORMAT_A2B10G10R10_UNORM_PACK32,   4 },        // Format_XYZ10W2 << from the name i'd assume this needs more swizzling, but just swapping RB seems ok for W2MeshMesh
    { VK_FORMAT_R8G8B8A8_UNORM,             4 },        // Format_Byte4
};

struct Location
{
    const char*     name;
    EVulkanLocation base;
    unsigned int    max;
} locationLUT[VertexLayoutSetup::num_Semantic] =
{
    { "Position",       EVulkanLayout_Position,         1                         },  // Semantic_Position
    { "TexCoord",       EVulkanLayout_TexCoordBase,     VulkanLayout_MaxTexCoord  },  // Semantic_TexCoord
    { "Normal",         EVulkanLayout_Normal,           1                         },  // Semantic_Normal
    { "BiNormal",       EVulkanLayout_BiNormal,         1                         },  // Semantic_BiNormal,
    { "Tangent",        EVulkanLayout_Tangent,          1                         },  // Semantic_Tangent,
    { "Colour",         EVulkanLayout_ColourBase,       VulkanLayout_MaxColours   },  // Semantic_Colour
    { "BlendIndices",   EVulkanLayout_BlendIndices,     1                         },  // Semantic_BlendIndices
    { "BlendWeight",    EVulkanLayout_BlendWeight,      1                         },  // Semantic_BlendWeight
};

VulkanVertexLayout::VulkanVertexLayout(const VertexLayoutSetup& setup)
{
    // fill m_inputAttributeDescriptions[]

    const std::vector<VertexLayoutSetup::Element>& elements = setup.GetElements();
    uint32_t offset = 0;
    for (VertexLayoutSetup::ElementVector::const_iterator iter = elements.begin(); iter != elements.end(); ++iter)
    {
        const VertexLayoutSetup::Element& inElement = *iter;
        const Format& format = formatLUT[inElement.m_format];

        if (inElement.m_semantic != VertexLayoutSetup::Semantic_Padding)
        {
            const Location& location = locationLUT[inElement.m_semantic];

            VkVertexInputAttributeDescription outAttribute;

            outAttribute.binding = 0;

            outAttribute.location = location.base + inElement.m_semanticIndex;
            assert(inElement.m_semanticIndex < location.max);

            outAttribute.format = format.format;
            outAttribute.offset = offset;

            m_inputAttributeDescriptions.push_back(outAttribute);
        }

        offset += format.bytes;
    }

    m_structSize = offset;

    // fill m_inputBindingDescription
    // TODO: support instancing (DX11 needs it too)
    m_inputBindingDescription = {};
    m_inputBindingDescription.binding = 0; // index into array of bindings
    m_inputBindingDescription.stride = (uint32_t)m_structSize;
    m_inputBindingDescription.inputRate = VK_VERTEX_INPUT_RATE_VERTEX; // or VK_VERTEX_INPUT_RATE_INSTANCE

    // fill m_createInfo
    memset(&m_createInfo, 0, sizeof(m_createInfo));
    m_createInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
    m_createInfo.vertexBindingDescriptionCount = 1;
    m_createInfo.pVertexBindingDescriptions = &m_inputBindingDescription;
    m_createInfo.vertexAttributeDescriptionCount = (uint32_t)m_inputAttributeDescriptions.size();
    m_createInfo.pVertexAttributeDescriptions = m_inputAttributeDescriptions.data();
}

const char* VulkanVertexLayout::GetName(uint32_t vulkanLocation, uint32_t& index)
{
    for (int s = 0; s < VertexLayoutSetup::num_Semantic; ++s)
    {
        const Location& loc = locationLUT[s];

        uint32_t smin = loc.base;
        uint32_t smax = smin + loc.max - 1;
        if (vulkanLocation >= smin && vulkanLocation <= smax)
        {
            index = vulkanLocation - smin;
            return loc.name;
        }
    }

    assert(false);
    return nullptr;
}
