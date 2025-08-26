#include "stdafx.h"
#include "System/Android/AndroidInput.h"
#include "System/Log.h"

//#define DEBUG_INPUT

namespace Input
{
    struct AndroidState
    {
        glm::vec2 m_windowSize;

        static const int MaxTouch = 8;
        glm::vec2 m_touch[MaxTouch];
        int m_touchMask;

        int m_numTouch;
        glm::vec2 m_touchCentre;
        float m_touchRadius;

        static const int MaxKeys = 256;
        byte m_keyState[MaxKeys] = {0};
    };

    AndroidState g_currState;
    AndroidState g_lastState;

    Input::State g_appState;

    void Init(const ApplicationInitData &initData)
    {
        memset(&g_appState, 0, sizeof(g_appState));
    }

    void Done()
    {
    }

    void PreMessageLoopUpdate()
    {
    }

    int32_t onMotionEvent(android_app *state, AInputEvent *event)
    {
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
            size_t pointerLookupIndex = (size_t) ((action & AMOTION_EVENT_ACTION_POINTER_INDEX_MASK)
                >> AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT);

            size_t pointerID = (size_t) AMotionEvent_getPointerId(event,pointerLookupIndex);
            assert(pointerID < ARRAY_SIZE(g_currState.m_touch));
            g_currState.m_touch[pointerID].x = AMotionEvent_getX(event, pointerLookupIndex);
            g_currState.m_touch[pointerID].y = AMotionEvent_getY(event, pointerLookupIndex);

            if (motionEvent == AMOTION_EVENT_ACTION_DOWN ||
                motionEvent == AMOTION_EVENT_ACTION_POINTER_DOWN)
                g_currState.m_touchMask |= (1 << pointerID);
            else
                g_currState.m_touchMask &= ~(1 << pointerID);
        }
            break;

        case AMOTION_EVENT_ACTION_MOVE:
            // move events have a count, then we read data for evey 'pointerLookupIndex' in that range
            for (size_t pointerLookupIndex = 0;
                 pointerLookupIndex < AMotionEvent_getPointerCount(event); ++pointerLookupIndex)
            {
                size_t pointerID = (size_t) AMotionEvent_getPointerId(event, pointerLookupIndex);
                assert(pointerID < ARRAY_SIZE(g_currState.m_touch));
                g_currState.m_touch[pointerID].x = AMotionEvent_getX(event, pointerLookupIndex);
                g_currState.m_touch[pointerID].y = AMotionEvent_getY(event, pointerLookupIndex);
            }
            break;
        default:
            handled = false;
            break;
        }

        g_currState.m_windowSize.x = ANativeWindow_getWidth (state->window);
        g_currState.m_windowSize.y = ANativeWindow_getHeight(state->window);

        return handled;
    }

    int translateKey(int key)
    {
        switch(key)
        {
        case AKEYCODE_DPAD_LEFT:
            return VK_LEFT;
        case AKEYCODE_DPAD_RIGHT:
            return VK_RIGHT;
        case AKEYCODE_DPAD_UP:
            return VK_UP;
        case AKEYCODE_DPAD_DOWN:
            return VK_DOWN;
        case AKEYCODE_SHIFT_LEFT:
            return VK_SHIFT;
        case AKEYCODE_SPACE:
            return ' ';
        default:
            if (key >= AKEYCODE_A && key <= AKEYCODE_Z)
            {
                return 'A' + (key - AKEYCODE_A);
            }
        }

        return 0; // not handled
    }

    void changeKeyState(int key, bool pressed)
    {
        #ifdef DEBUG_INPUT
        Log("changeKeyState(%d %c) -> %d\n", key, isprint(key) ? key : '?', pressed);
        #endif
        g_currState.m_keyState[key] = pressed;
    }

    int32_t onKeyEvent(android_app *state, AInputEvent *event)
    {
        int action = AKeyEvent_getAction(event);
        int code = translateKey(AKeyEvent_getKeyCode(event));

        if (code)
        {
            switch(action)
            {
            case AKEY_EVENT_ACTION_DOWN:
                changeKeyState(code, true);
                return true;
            case AKEY_EVENT_ACTION_UP:
                changeKeyState(code, false);
                return true;
            case AKEY_EVENT_ACTION_MULTIPLE:
                // possible implementation here https://github.com/SFML/SFML/blob/master/src/SFML/Window/Android/WindowImplAndroid.cpp
                // for now i'll just return 'unhandled'
                break;
            }
        }

        return false;
    }

    int32_t onInputEvent(android_app *state, AInputEvent *event)
    {
        switch(AInputEvent_getType(event))
        {
        case AINPUT_EVENT_TYPE_MOTION:
            return onMotionEvent(state, event);
        case AINPUT_EVENT_TYPE_KEY:
            return onKeyEvent(state, event);
        default:
            break;
        }

        return false;
    }

    void Update(float dt)
    {
        #ifdef DEBUG_INPUT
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

        for (int i = 0; i < AndroidState::MaxTouch; ++i)
        {
            if (g_currState.m_touchMask & (1 << i))
            {
                g_currState.m_touchCentre += g_currState.m_touch[i];
                g_currState.m_numTouch++;
            }
        }
        g_currState.m_touchCentre /= (float) g_currState.m_numTouch;

        // pass 2: find radius
        const glm::vec2 &centre = g_currState.m_touchCentre;
        float radius = 0;
        for (int i = 0; i < AndroidState::MaxTouch; ++i)
        {
            if (g_currState.m_touchMask & (1 << i))
            {
                float dist = glm::distance(g_currState.m_touch[i], centre);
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

            //Log("radius delta = %.02f", g_currState.m_touchRadius - g_lastState.m_touchRadius);
            g_appState.m_mouseWheel = (int) (g_currState.m_touchRadius - g_lastState.m_touchRadius);
        }
        else if (g_lastState.m_numTouch == 1)
        {
            // single-touch: treat as drag

            int heldID = -1;
            for (int i = 0; i < 8; ++i)
                if ((1 << i) & g_currState.m_touchMask)
                    heldID = i;

            assert(heldID != -1);
            g_appState.m_mouseMoveX = (int) (g_currState.m_touch[heldID].x -
                                             g_lastState.m_touch[heldID].x);
            g_appState.m_mouseMoveY = (int) (g_currState.m_touch[heldID].y -
                                             g_lastState.m_touch[heldID].y);
            g_appState.m_mouseButtons = Input::State::MouseButtonL;
        }

        if (g_currState.m_numTouch == 1)
        {
            g_appState.m_mouseHomX =  (((centre.x / g_currState.m_windowSize.x) * 2.0f) - 1.0f);
            g_appState.m_mouseHomY = -(((centre.y / g_currState.m_windowSize.y) * 2.0f) - 1.0f);
        }
        else
            g_appState.m_mouseHomX = g_appState.m_mouseHomY = 0;
    }

    void EndFrame()
    {
        g_lastState = g_currState;
    }

    const State& GetState()
    {
        return g_appState;
    }

    bool Held(int key)
    {
        assert(key < AndroidState::MaxKeys);
        return (g_currState.m_keyState[key] != 0);
    }

    bool Pressed(int key)
    {
        assert(key < AndroidState::MaxKeys);

        bool last = (g_lastState.m_keyState[key] != 0);
        bool curr = (g_currState.m_keyState[key] != 0);

        return curr && !last;
    }

    bool Released(int key)
    {
        assert(key < AndroidState::MaxKeys);

        bool last = (g_lastState.m_keyState[key] != 0);
        bool curr = (g_currState.m_keyState[key] != 0);

        return last && !curr;
    }
}