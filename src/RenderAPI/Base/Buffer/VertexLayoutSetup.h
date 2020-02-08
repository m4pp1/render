#pragma once
#include "stdafx.h"
#include "System/crc32.h"

class VertexLayoutSetup
{
public:
    enum Semantic
    {
        Semantic_Position,
        Semantic_TexCoord,
        Semantic_Normal,
        Semantic_BiNormal,
        Semantic_Tangent,
        Semantic_Colour,
        Semantic_BlendIndices,
        Semantic_BlendWeight,
        Semantic_Padding,           // workaround for vulkan's pedantry that all vertex attributes are consumed. these count to padding, but should be skipped
        num_Semantic
    };

    enum Format
    {
        Format_Float2,
        Format_Float3,
        Format_Float4,
        Format_XYZ10W2,
        Format_Byte4,
        num_Format
    };

    struct Element
    {
        Semantic        m_semantic;
        unsigned int    m_semanticIndex;
        Format          m_format;
    };
    typedef std::vector<Element> ElementVector;

    VertexLayoutSetup()
    {
    }

    void Add(Semantic semantic, unsigned int index, Format format)
    {
        Element element = { semantic, index, format };
        m_elements.push_back(element);
    }

    static size_t GetBytesForFormat(const Format format);

    size_t GetStructSize() const;
    size_t GetOffsetForSemantic(const Semantic semantic, const unsigned int index) const;

    const std::vector<Element>& GetElements() const { return m_elements; }

    void CRC(RollingCRC& crc) const
    {
        for (const Element& element : m_elements)
            crc.Add(element);
    }

private:
    ElementVector m_elements;
};