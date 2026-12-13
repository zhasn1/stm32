/*
 * extern "C" wrapper around Jezar's Freeverb revmodel.
 */

#include "freeverb_c.h"

#include <stdint.h>

#include "revmodel.hpp"

static revmodel model;

enum
{
    P_ROOM,
    P_DAMP,
    P_WET,
    P_DRY,
    P_WIDTH,
    P_FREEZE,
    P_COUNT
};

static volatile float pending_value[P_COUNT];
static volatile uint8_t pending_flag[P_COUNT];

static void post(int p, float v)
{
    pending_value[p] = v;
    pending_flag[p] = 1;
}

static void apply_pending(void)
{
    for (int p = 0; p < P_COUNT; p++)
    {
        if (!pending_flag[p])
            continue;
        pending_flag[p] = 0;
        float v = pending_value[p];
        switch (p)
        {
        case P_ROOM:
            model.setroomsize(v);
            break;
        case P_DAMP:
            model.setdamp(v);
            break;
        case P_WET:
            model.setwet(v);
            break;
        case P_DRY:
            model.setdry(v);
            break;
        case P_WIDTH:
            model.setwidth(v);
            break;
        case P_FREEZE:
            model.setmode(v);
            break;
        default:
            break;
        }
    }
}

extern "C"
{

    void freeverb_process(const float *in, float *out, int frames)
    {
        apply_pending();

        /* revmodel takes non-const pointers but only reads the inputs. */
        float *inL = const_cast<float *>(in);
        model.processreplace(inL, inL + 1, out, out + 1, frames, 2);
    }

    void freeverb_set_roomsize(float v)
    {
        post(P_ROOM, v);
    }
    void freeverb_set_damp(float v)
    {
        post(P_DAMP, v);
    }
    void freeverb_set_wet(float v)
    {
        post(P_WET, v);
    }
    void freeverb_set_dry(float v)
    {
        post(P_DRY, v);
    }
    void freeverb_set_width(float v)
    {
        post(P_WIDTH, v);
    }
    void freeverb_set_freeze(int on)
    {
        post(P_FREEZE, on ? 1.0f : 0.0f);
    }

} /* extern "C" */
