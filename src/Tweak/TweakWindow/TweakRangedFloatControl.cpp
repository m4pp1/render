#include "stdafx.h"
#include "Tweak/TweakWindow/TweakRangedFloatControl.h"
#include "DebugUtil/Log.h"

class Float1Wrapper : public FloatWrapper
{
public:
    Float1Wrapper(TweakRangedPolledVar<float, float>* var)
        : m_var(var)
    {
    }

    float Get()
    {
        return *m_var->GetForTweakSystem();
    }

    void Set(float val)
    {
        m_var->SetFromTweakSystem(val);
    }

    void GetMinMax(float& minVal, float& maxVal)
    {
        minVal = m_var->m_min;
        maxVal = m_var->m_max;
    }

private:
    TweakRangedPolledVar<float, float>* m_var;
};

TweakRangedFloatControl::TweakRangedFloatControl(HINSTANCE hInst, HWND hWndParent, int y, TweakBase* var)
    : TweakControl(hInst, hWndParent, var)
    , m_floatHelper(m_hWnd, hInst, new Float1Wrapper((TweakRangedPolledVar<float, float>*)var), ControlYOffset, ControlHeight, GetNameTail(var->GetName()))
{
}

TweakRangedFloatControl::~TweakRangedFloatControl()
{
}

void TweakRangedFloatControl::UpdateFromVar()
{
    m_floatHelper.UpdateEdit();
    m_floatHelper.UpdateScrollBar();
}

void TweakRangedFloatControl::Resize()
{
    m_floatHelper.Resize(m_hWnd, ControlYOffset, ControlHeight);
}

bool TweakRangedFloatControl::WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam, LRESULT& lResult)
{
    if (m_floatHelper.WndProc(hWnd, message, wParam, lParam, lResult))
        return true;

    return TweakControl::WndProc(hWnd, message, wParam, lParam, lResult);
}
