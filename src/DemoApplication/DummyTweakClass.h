class DummyTweakClass : public TweakClass
{
public:
    DummyTweakClass()
        : m_needsReload(false)
        , m_debugDeferredLights(true)
    {
        //RegisterFloat("float", m_float, ECallback_Float);
        RegisterCallback("Reload", ECallback_Reload);
        RegisterBool("Debug deferred lights", m_debugDeferredLights);

        RegisterBool("Options.RenderSceneRadius", m_renderSceneRadius);
        RegisterBool("Options.RenderUnitSphere", m_renderUnitSphere);
    }

    void TweakEventRaised(int id)
    {
        if (id == ECallback_Reload)
        {
            m_needsReload = true; // checked and cleared externally
        }
    }

    bool m_needsReload;
    bool m_debugDeferredLights;

    bool m_renderSceneRadius = false;
    bool m_renderUnitSphere = false;

private:
    enum
    {
        ECallback_Float,
        ECallback_Reload,
    };

    float m_float;
};
