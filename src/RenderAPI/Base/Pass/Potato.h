// a thing which wraps rendering to a set of targets and doing postprocessing on them
// can't figure out a name yet, 
// - View doesn't cut it, because you might want several views to be rendered to the same backbuffer
//   and we already have a View class
#pragma once
#include "stdafx.h"

class Potato
{
public:
    virtual ~Potato() {}

protected:
    Potato(const Potato&);
    Potato() {}
};
