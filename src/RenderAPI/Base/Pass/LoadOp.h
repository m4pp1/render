#pragma once
#include "stdafx.h"

enum class LoadOp
{
	Load,		// load previous texture contents
	Clear,		// explicitly clear texture
	DontCare,	// previous contents don't matter (as we will overwrite them fully)
};
