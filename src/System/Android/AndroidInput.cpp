#include "stdafx.h"
#include "System/Android/AndroidInput.h"
#include "System/Log.h"

byte            g_oldKeyStates[256] = { 0 };
byte            g_keyStates[256] = { 0 };
Input::State    g_state;

void Input::Init(const ApplicationInitData& initData)
{
    memset(&g_state, 0, sizeof(g_state));
}

void Input::Done()
{
}

void Input::PreMessageLoopUpdate()
{
    memset(&g_state, 0, sizeof(g_state));
    memcpy(g_oldKeyStates, g_keyStates, sizeof(g_keyStates));
}

bool g_pressed;
float g_pressX, g_pressY;
float g_moveX, g_moveY;

int32_t Input::onInputEvent(android_app *state, AInputEvent *event)
{
    if (AInputEvent_getType(event) != AINPUT_EVENT_TYPE_MOTION)
        return false;

    bool handled = true;
    float x = AMotionEvent_getX(event, 0);
    float y = AMotionEvent_getY(event, 0);

    switch (AMotionEvent_getAction(event) & AMOTION_EVENT_ACTION_MASK)
    {
    case AMOTION_EVENT_ACTION_DOWN:
        Log("down");
        g_pressX = x;
        g_pressY = y;
        g_pressed = true;
        break;
    case AMOTION_EVENT_ACTION_MOVE:
        {
            float deltaX = x - g_pressX;
            float deltaY = y - g_pressY;

            Log("move: %.02f, %.02f", deltaX, deltaY);

            g_moveX = deltaX;
            g_moveY = deltaY;

            g_pressX = x;
            g_pressY = y;
        }
        break;
    case AMOTION_EVENT_ACTION_CANCEL:
    case AMOTION_EVENT_ACTION_UP:
        g_pressed = false;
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
    g_state.m_mouseMoveX = g_moveX;
    g_state.m_mouseMoveY = g_moveY;
    g_state.m_mouseButtons = g_pressed ? Input::State::MouseButtonL : 0;

    g_moveX = g_moveY = 0;
}

const Input::State& Input::GetState()
{
    return g_state;
}

bool Input::Held(int key)
{
    assert(key < ARRAY_SIZE(g_keyStates));
    return (g_keyStates[key] != 0);
}

bool Input::Pressed(int key)
{
    assert(key < ARRAY_SIZE(g_keyStates));

    bool last = (g_oldKeyStates[key] != 0);
    bool curr = (g_keyStates[key] != 0);

    return curr && !last;
}

bool Input::Released(int key)
{
    assert(key < ARRAY_SIZE(g_keyStates));

    bool last = (g_oldKeyStates[key] != 0);
    bool curr = (g_keyStates[key] != 0);

    return last && !curr;
}
