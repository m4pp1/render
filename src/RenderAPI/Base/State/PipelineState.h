#pragma once
#include "stdafx.h"

class PipelineState
{
public:
	virtual ~PipelineState() {}

protected:
	PipelineState() {}
	PipelineState(const PipelineState&);
};