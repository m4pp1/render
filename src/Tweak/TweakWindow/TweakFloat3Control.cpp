#include "stdafx.h"
#include "Tweak/TweakWindow/TweakFloat3Control.h"
#include "DebugUtil/Log.h"

class Float3Wrapper : public FloatWrapper
{
public:
    Float3Wrapper(TweakPolledVar<DirectX::XMFLOAT3>* var, size_t offset)
        : m_var(var)
        , m_offset(offset)
    {
    }

    float Get()
    {
        const DirectX::XMFLOAT3* float3 = m_var->GetForTweakSystem();
        float* valPtr = (float*)float3;
        return valPtr[m_offset];
    }
    void Set(float val)
    {
        DirectX::XMFLOAT3 float3 = *m_var->GetForTweakSystem();
        float* valPtr = (float*)&float3;

        valPtr[m_offset] = val;

        m_var->SetFromTweakSystem(float3);
    }

private:
    TweakPolledVar<DirectX::XMFLOAT3>* m_var;
    size_t m_offset;
};

TweakFloat3Control::TweakFloat3Control(HINSTANCE hInst, HWND hWndParent, int y, TweakBase* var)
    : TweakControl(hInst, hWndParent, y, var, GroupHeight * 3)
    , m_floatHelperX(m_group.m_hWnd, hInst, new Float3Wrapper((TweakPolledVar<DirectX::XMFLOAT3>*)var, 0), 0 * GroupHeight, "X")
    , m_floatHelperY(m_group.m_hWnd, hInst, new Float3Wrapper((TweakPolledVar<DirectX::XMFLOAT3>*)var, 1), 1 * GroupHeight, "Y")
    , m_floatHelperZ(m_group.m_hWnd, hInst, new Float3Wrapper((TweakPolledVar<DirectX::XMFLOAT3>*)var, 2), 2 * GroupHeight, "Z")
{
}

TweakFloat3Control::~TweakFloat3Control()
{
}

void TweakFloat3Control::UpdateFromVar()
{
    m_floatHelperX.UpdateAll();
    m_floatHelperY.UpdateAll();
    m_floatHelperZ.UpdateAll();
}

bool TweakFloat3Control::WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam, LRESULT& lResult)
{
    return
        m_floatHelperX.WndProc(hWnd, message, wParam, lParam, lResult) ||
        m_floatHelperY.WndProc(hWnd, message, wParam, lParam, lResult) ||
        m_floatHelperZ.WndProc(hWnd, message, wParam, lParam, lResult);
}
