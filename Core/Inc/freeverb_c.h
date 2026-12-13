/*
 * C interface to Jezar's Freeverb (revmodel, C++), tuned for 40 kHz.
 *
 * Call freeverb_process() from the audio DMA callback only.
 * The setters can be called from anywhere since they are thread-safe.
 */

#ifndef FREEVERB_C_H
#define FREEVERB_C_H

#ifdef __cplusplus
extern "C"
{
#endif
    void freeverb_process(const float *in, float *out, int frames);

    void freeverb_set_roomsize(float v);
    void freeverb_set_damp(float v);
    void freeverb_set_wet(float v);
    void freeverb_set_dry(float v);
    void freeverb_set_width(float v);
    void freeverb_set_freeze(int on);

#ifdef __cplusplus
}
#endif

#endif /* FREEVERB_C_H */
