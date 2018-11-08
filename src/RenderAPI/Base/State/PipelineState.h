#pragma once
#include "stdafx.h"
// include some helpers
// probably Pipeline should be initialised with a PipelineStateSetup
// this would make it less tedious to create a pipeline with default states
#include "RenderAPI/Base/State/RasteriserState.h"
#include "RenderAPI/Base/State/DepthStencilState.h"
#include "RenderAPI/Base/State/BlendState.h"

class PipelineState
{
public:
	virtual ~PipelineState() {}

protected:
	PipelineState() {}
	PipelineState(const PipelineState&);
};