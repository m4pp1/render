#pragma once

// main will contain wWinMain() or whatever platform equivalent
// then call methods on gApplication declared and defined in another file

// i /think/ where possible we should try and keep general system init
// out of here, otherwise it becomes duplicated accross platforms

struct ApplicationOption
{
    ApplicationOption(const char* arg, const char* text, bool& state)
        : m_arg(arg)
        , m_text(text)
        , m_state(state)
    {
    }

    const char* m_arg;
    const char* m_text;
    bool&       m_state;
};

// note: platforms can derive this if they want to add data
struct ApplicationInitData
{
    int         m_displayW;
    int         m_displayH;
};

struct ApplicationTickData
{
    // currently unused
};

class Application
{
public:
    // ctor must do nothing
    Application() {} 

    // remaining functions will be called by main
    // clearly the models thing is pretty awful
    virtual void LoadConfig() = 0;
    virtual std::vector<ApplicationOption>& GetOptions() = 0;
    virtual void GatherSamples(std::vector<std::string>& samples, int& defaultSample) = 0;
    virtual void SetArguments(const std::vector<std::string>& arguments) = 0;

    virtual bool Init(const ApplicationInitData& initData, const size_t initDataSize) = 0;
    virtual void PreTick() = 0;
    virtual bool Tick(const ApplicationTickData& tickData) = 0;
    virtual void Done() = 0;
};

// something must globally declare this with a concrete class
extern Application* gApplication;
