#pragma once

// needs a bit more ;)
class BlendStateSetup
{
public:
    BlendStateSetup() : AlphaBlend(false) {}

    bool AlphaBlend;
};

class BlendState
{
public:
    virtual ~BlendState() {}

protected:
    BlendState() {}
    BlendState(const BlendState&);
};