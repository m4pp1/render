#include "stdafx.h"
#include "RenderAPI/Base/State/PipelineState.h"
#include "System/crc32.h"

void PipelineStateVariant::RebuildHash()
{
    RollingCRC crc;

    for (const ShaderDefine& define : m_additionalFragDefines)
    {
        crc.Add(define.name);
        crc.Add(define.definition);
    }

    crc.Add(m_numOutputs);

    m_hash = crc.Get();
}
