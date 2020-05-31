#pragma once
#include "stdafx.h"

class TweakBase;

// user classes derive from TweakClass
// this should be the only class you have to interact with
class TweakClass
{
public:
    friend class TweakSystem;
    friend class TweakBase;

    TweakClass();

    // delete any vars we hold (causing them to be unregistered from TweakSystem)
    ~TweakClass();

protected:
    enum EAxisType { AxisType_XYZ, AxisType_RGB };
    static const int InvalidID = -1;

    // for registering member variables
    // these will [construct a TweakPolledVar to] be registered with the TweakSystem. 
    // it will poll for changes and update its ui.
    void RegisterFloat(const char* name, float& memberVar, const int id = InvalidID);
    void RegisterFloat3(const char* name, DirectX::XMFLOAT3& memberVar, EAxisType axisType, const int id = InvalidID);
    void RegisterRangedFloat (const char* name, float& memberVar, float minVal, float maxVal, const int id = InvalidID);
    void RegisterRangedFloat3(const char* name, DirectX::XMFLOAT3& memberVar, EAxisType axisType, float minVal, float maxVal, const int id = InvalidID);
    void RegisterInt(const char* name, int& memberVar, const int id = InvalidID);
    void RegisterBool(const char* name, bool& memberVar, const int id = InvalidID);
    void RegisterCallback(const char* name, const int id = InvalidID);

    // ultimately these will completely replace DX versions, for now, they forward
    void RegisterFloat3(const char* name, glm::vec3& memberVar, EAxisType axisType, const int id = InvalidID)
    {
        RegisterFloat3(name, (DirectX::XMFLOAT3&)memberVar, axisType, id);
    }
    void RegisterRangedFloat3(const char* name, glm::vec3& memberVar, EAxisType axisType, float minVal, float maxVal, const int id = InvalidID)
    {
        RegisterRangedFloat3(name, (DirectX::XMFLOAT3&)memberVar, axisType, minVal, maxVal, id);
    }

    // TweakSystem will call this back when *it* changes a variable.
    // hook this if you need to rebuild/upload a constant buffer for example.
    virtual void TweakEventRaised(int id) {}

private:
    void RegisterVar(TweakBase* var);
    std::string SuffixName(const char* name, EAxisType axisType, int index) const;

    static const char* m_rgbSuffix[3];
    static const char* m_xyzSuffix[3];

    std::vector<TweakBase*> m_vars;
};
