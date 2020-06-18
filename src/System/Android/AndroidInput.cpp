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

    bool handled = true;

    int action = AMotionEvent_getAction(event);
    int motionEvent = action & AMOTION_EVENT_ACTION_MASK;
    int pointerBit = (action & AMOTION_EVENT_ACTION_POINTER_INDEX_MASK) >> AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT;
    int pointerIndex = AMotionEvent_getPointerId(event, pointerBit);

#if 0
    const char* eventNames[] =
    {
        "DOWN",
        "UP  ",
        "MOVE",
        "CANC",
        "OUTS",
        "down",
        "up  ",
        "HOVR",
    };
    if (motionEvent < ARRAY_SIZE(eventNames))
    {
        Log("%s bit:%d pointer:%d (count=%d)", eventNames[motionEvent], pointerBit, pointerIndex, AMotionEvent_getPointerCount(event));
    }
#endif

    switch (motionEvent)
    {
    case AMOTION_EVENT_ACTION_DOWN:
    case AMOTION_EVENT_ACTION_POINTER_DOWN:
    //case AMOTION_EVENT_ACTION_MOVE:
        g_currState.m_touch[pointerIndex].m_touchX = AMotionEvent_getX(event, pointerIndex);
        g_currState.m_touch[pointerIndex].m_touchY = AMotionEvent_getY(event, pointerIndex);
        g_currState.m_touchMask |= (1 << pointerIndex);
        break;

    case AMOTION_EVENT_ACTION_MOVE:
        for(pointerBit = 0; pointerBit < AMotionEvent_getPointerCount(event); ++pointerBit)
        {
            pointerIndex = AMotionEvent_getPointerId(event, pointerBit);
            g_currState.m_touch[pointerIndex].m_touchX = AMotionEvent_getX(event, pointerIndex);
            g_currState.m_touch[pointerIndex].m_touchY = AMotionEvent_getY(event, pointerIndex);
            g_currState.m_touchMask |= (1 << pointerIndex);
        }
        break;

    case AMOTION_EVENT_ACTION_UP:
    case AMOTION_EVENT_ACTION_POINTER_UP:
    case AMOTION_EVENT_ACTION_CANCEL:
        g_currState.m_touch[pointerIndex].m_touchX = AMotionEvent_getX(event, pointerIndex);
        g_currState.m_touch[pointerIndex].m_touchY = AMotionEvent_getY(event, pointerIndex);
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

#if 1
    Log("Frame");
    for(int i = 0; i < AndroidState::MaxTouch; ++i)
    {
        if (g_currState.m_touchMask & (1 << i))
        {
            Log("INPUT %d dn %5.02f %5.02f",
                i,
                g_currState.m_touch[i].m_touchX,
                g_currState.m_touch[i].m_touchY);
        }
        else
        {
            Log("INPUT %d up", i);
        }
    }
#endif

    if ((g_currState.m_touchMask & 1) && (g_lastState.m_touchMask & 1))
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
