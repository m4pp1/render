#include "stdafx.h"
#include "RenderAPI/Base/Buffer/VertexLayoutSetup.h"

size_t VertexLayoutSetup::GetBytesForFormat(const Format format)
{
    size_t size = 0;
    switch (format)
    {
    case Format_Float2: size = 2 * 4; break;
    case Format_Float3: size = 3 * 4; break;
    case Format_Float4: size = 4 * 4; break;
    case Format_XYZ10W2:size = 4;     break;
    case Format_Byte4:  size = 4;     break;
    default:            assert(0);
    }
    return size;
}

size_t VertexLayoutSetup::GetOffsetForSemantic(const Semantic semantic, const unsigned int index) const
{
    size_t currOffset = 0;
    for (ElementVector::const_iterator iter = m_elements.begin(); iter != m_elements.end(); ++iter)
    {
        const VertexLayoutSetup::Element& element = *iter;

        if (element.m_semantic == semantic && element.m_semanticIndex == index)
            return currOffset;

        currOffset += GetBytesForFormat(element.m_format);
    }

    return -1;
}

size_t VertexLayoutSetup::GetStructSize() const
{
    size_t size = 0;

    for (ElementVector::const_iterator iter = m_elements.begin(); iter != m_elements.end(); ++iter)
    {
        size += GetBytesForFormat(iter->m_format);
    }

    return size;
}
