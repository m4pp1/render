// a thing which wraps rendering to a set of targets and doing postprocessing on them
// can't figure out a name yet, 
// - View doesn't cut it, because you might want several views to be rendered to the same backbuffer
//   and we already have a View class
#pragma once
#include "stdafx.h"

// TBD
class PostProcess;

class Potato
{
public:
    virtual ~Potato() {}

    // this might be better off being a Device method
    // then we have more control of when its to be used
    // tbh you could even use a PotatoSetup and build your stack of PostProcess there
    //void AddPostProcess(PostProcess* postProcess) { m_postProcess.push_back(postProcess); }

protected:
    Potato(const Potato&);
    Potato() {}

    //std::vector<PostProcess*> m_postProcess;
};
