#include "stdafx.h"
#include "Tweak/TweakWindow/TweakFloatControl.h"
#include "DebugUtil/Log.h"

class Float1Wrapper : public FloatWrapper
{
public:
    Float1Wrapper(TweakPolledVar<float>* var)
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

private:
    TweakPolledVar<float>* m_var;
};

TweakFloatControl::TweakFloatControl(HINSTANCE hInst, HWND hWndParent, int y, TweakBase* var)
    : TweakControl(hInst, hWndParent, y, var, GroupHeight)
    , m_floatHelper(m_group.m_hWnd, hInst, new Float1Wrapper((TweakPolledVar<float>*)var), 0, "Val")
{
}

TweakFloatControl::~TweakFloatControl()
{
}

void TweakFloatControl::UpdateFromVar()
{
    m_floatHelper.UpdateEdit();
    m_floatHelper.UpdateScrollBar();
}

bool TweakFloatControl::WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam, LRESULT& lResult)
{
    return m_floatHelper.WndProc(hWnd, message, wParam, lParam, lResult);
}
