// Main file holds master define and interface for DebugGraphNode (which registers other switches with TweakUI)
// Other files just have local switches and globals to reduce dependencies
#pragma once

#include "Tweak/TweakClass.h"

#ifdef _DEBUG
	#define DEBUG_OPTIONS
#endif

class DebugOptionsTweak : public TweakClass
{
public:
	DebugOptionsTweak();
};
