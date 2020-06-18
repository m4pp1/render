#include "stdafx.h"
#include "System/Android/AndroidInput.h"
#include "System/Log.h"

struct AndroidState
{
    static const int MaxTouch = 8;
    glm::vec2 m_touch[MaxTouch];
    int m_touchMask;

    int m_numTouch;
    glm::vec2 m_touchCentre;
    float m_touchRadius;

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
}

int32_t Input::onInputEvent(android_app *state, AInputEvent *event)
{
    if (AInputEvent_getType(event) != AINPUT_EVENT_TYPE_MOTION)
        return false;

    bool handled = true;

    int action = AMotionEvent_getAction(event);
    int motionEvent = action & AMOTION_EVENT_ACTION_MASK;

    // - android will track pointer down/move/up events, giving you a consistent 'pointerID' for each 'finger'
    //   regardless of how it moves
    // - we track that data in m_touch[] using pointerID as the index
    // - note: use AMotionEvent_getPointerId() to convert an index into an ID
    switch (motionEvent)
    {
    case AMOTION_EVENT_ACTION_DOWN:
    case AMOTION_EVENT_ACTION_POINTER_DOWN:
    case AMOTION_EVENT_ACTION_UP:
    case AMOTION_EVENT_ACTION_POINTER_UP:
        // up and down events get a single 'pointerLookupIndex' bit indicating what has changed
        {
            size_t pointerLookupIndex = (size_t)((action & AMOTION_EVENT_ACTION_POINTER_INDEX_MASK) >> AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT);

            size_t pointerID = (size_t)AMotionEvent_getPointerId(event, (size_t)pointerLookupIndex);
            g_currState.m_touch[pointerID].x = AMotionEvent_getX(event, pointerID);
            g_currState.m_touch[pointerID].y = AMotionEvent_getY(event, pointerID);

            if (motionEvent == AMOTION_EVENT_ACTION_DOWN || motionEvent == AMOTION_EVENT_ACTION_POINTER_DOWN)
                g_currState.m_touchMask |=  (1 << pointerID);
            else
                g_currState.m_touchMask &= ~(1 << pointerID);
        }
        break;

    case AMOTION_EVENT_ACTION_MOVE:
        // move events have a count, then we read data for evey 'pointerLookupIndex' in that range
        for(size_t pointerLookupIndex = 0; pointerLookupIndex < AMotionEvent_getPointerCount(event); ++pointerLookupIndex)
        {
            size_t pointerID = (size_t)AMotionEvent_getPointerId(event, (size_t)pointerLookupIndex);
            g_currState.m_touch[pointerID].x = AMotionEvent_getX(event, pointerID);
            g_currState.m_touch[pointerID].y = AMotionEvent_getY(event, pointerID);
            //g_currState.m_touchMask |= (1 << pointerID);
            Log("MOVE-%d: %d %.02f %.02f", pointerLookupIndex, pointerID, g_currState.m_touch[pointerID].x, g_currState.m_touch[pointerID].y);
        }
        break;
    default:
        handled = false;
        break;
    }

    return handled;
}

void Input::Update(float dt)
{
#if 1
    Log("Frame");
    for(int i = 0; i < AndroidState::MaxTouch; ++i)
    {
        if (g_currState.m_touchMask & (1 << i))
        {
            Log("INPUT %d dn %5.02f %5.02f",
                i,
                g_currState.m_touch[i].x,
                g_currState.m_touch[i].y);
        }
        else
        {
            Log("INPUT %d up", i);
        }
    }
#endif

    // pass 1: count touches and find centre
    g_currState.m_numTouch = 0;
    g_currState.m_touchCentre = glm::vec2(0, 0);

    for(int i = 0; i < AndroidState::MaxTouch; ++i)
    {
        if (g_currState.m_touchMask & (1 << i))
        {
            g_currState.m_touchCentre.x += g_currState.m_touch[i].x;
            g_currState.m_touchCentre.y += g_currState.m_touch[i].y;
            g_currState.m_numTouch++;
        }
    }

    // pass 2: find radius
    const glm::vec2& centre = g_currState.m_touchCentre;
    float radius = 0;
    for(int i = 0; i < AndroidState::MaxTouch; ++i)
    {
        if (g_currState.m_touchMask & (1 << i))
        {
            float xd = g_currState.m_touch[i].x - centre.x;
            float yd = g_currState.m_touch[i].y - centre.y;
            float dist = sqrt(xd * xd) + sqrt(yd * yd); // glm::distance() being no fun
            radius = std::max(dist, radius);
        }
    }
    g_currState.m_touchRadius = radius;

    // set g_appState
    memset(&g_appState, 0, sizeof(g_appState));
    if (g_currState.m_touchMask != g_lastState.m_touchMask)
    {
        // ignore frames where the mask has changed
    }
    else if (g_lastState.m_numTouch > 1)
    {
        // multi-touch: treat as pinch

        Log("radius delta = %.02f", g_currState.m_touchRadius - g_lastState.m_touchRadius);
        g_appState.m_mouseWheel = (int)(g_currState.m_touchRadius - g_lastState.m_touchRadius);
    }
    else if (g_lastState.m_numTouch == 1)
    {
        // single-touch: treat as drag

        int heldID = -1;
        for(int i = 0; i < 8; ++i)
            if ((1<<i) & g_currState.m_touchMask)
                heldID = i;

        assert(heldID != -1);
        g_appState.m_mouseMoveX = (int)(g_currState.m_touch[heldID].x - g_lastState.m_touch[heldID].x);
        g_appState.m_mouseMoveY = (int)(g_currState.m_touch[heldID].y - g_lastState.m_touch[heldID].y);
        g_appState.m_mouseButtons = Input::State::MouseButtonL;
    }

    g_lastState = g_currState;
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
