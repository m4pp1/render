#include "stdafx.h"
#include "System/Android/AndroidInput.h"
#include "System/Log.h"

struct AndroidState
{
    struct TouchState
    {
        float   m_touchX;
        float   m_touchY;
    };

    static const int MaxTouch = 8;
    TouchState m_touch[MaxTouch];
    int m_touchMask;

    static const int MaxKeys = 256;
    byte m_keyState[MaxKeys] = { 0 };
};

AndroidState    g_currState;
AndroidState    g_lastState;

Input::State    g_appState;

void Input::Init(const ApplicationInitData& initData)
{
    memset(&g_appState, 0, sizeof(g_appState));
}

void Input::Done()
{
}

void Input::PreMessageLoopUpdate()
{
    memcpy(&g_lastState, &g_currState, sizeof(g_lastState));
    memset(&g_currState, 0, sizeof(g_currState));
}

int32_t Input::onInputEvent(android_app *state, AInputEvent *event)
{
    if (AInputEvent_getType(event) != AINPUT_EVENT_TYPE_MOTION)
        return false;

    //int action = AMotionEvent_getAction(event);
    //int flags = action & AMOTION_EVENT_ACTION_MASK;

    bool handled = true;
    float x = AMotionEvent_getX(event, 0);
    float y = AMotionEvent_getY(event, 0);

    switch (AMotionEvent_getAction(event) & AMOTION_EVENT_ACTION_MASK)
    {
    case AMOTION_EVENT_ACTION_DOWN:
        Log("down");
        g_currState.m_touch[0].m_touchX = x;
        g_currState.m_touch[0].m_touchY = y;
        g_currState.m_touchMask |= 1;
        break;
    case AMOTION_EVENT_ACTION_MOVE:
        {
            g_currState.m_touch[0].m_touchX = x;
            g_currState.m_touch[0].m_touchY = y;
            g_currState.m_touchMask |= 1;
        }
        break;
    case AMOTION_EVENT_ACTION_CANCEL:
    case AMOTION_EVENT_ACTION_UP:
        Log("up");
        break;
    default:
        handled = false;
        break;
    }

    return handled;
}

void Input::Update(float dt)
{
    memset(&g_appState, 0, sizeof(g_appState));

    if (g_currState.m_touchMask && g_lastState.m_touchMask)
    {
        g_appState.m_mouseMoveX = (int)(g_currState.m_touch[0].m_touchX - g_lastState.m_touch[0].m_touchX);
        g_appState.m_mouseMoveY = (int)(g_currState.m_touch[0].m_touchY - g_lastState.m_touch[0].m_touchY);
        g_appState.m_mouseButtons = Input::State::MouseButtonL;

        //Log("move: %.02f, %.02f", deltaX, deltaY);
    }
}

const Input::State& Input::GetState()
{
    return g_appState;
}

bool Input::Held(int key)
{
    assert(key < AndroidState::MaxKeys);
    return (g_currState.m_keyState[key] != 0);
}

bool Input::Pressed(int key)
{
    assert(key < AndroidState::MaxKeys);

    bool last = (g_lastState.m_keyState[key] != 0);
    bool curr = (g_currState.m_keyState[key] != 0);

    return curr && !last;
}

bool Input::Released(int key)
{
    assert(key < AndroidState::MaxKeys);

    bool last = (g_lastState.m_keyState[key] != 0);
    bool curr = (g_currState.m_keyState[key] != 0);

    return last && !curr;
}
