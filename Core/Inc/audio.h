#ifndef INC_AUDIO_H_
#define INC_AUDIO_H_

#include "main.h"

// audio in and out on I2S3
// in: Pmod I2S2, out: CS43L22
// 24-bit at 48 kHz

#define AUDIO_SAMPLE_RATE 48000u
#define AUDIO_BLOCK_FRAMES 32u // 1500 blocks per sec
typedef enum
{
    AUDIO_OK = 0,
    AUDIO_FAULT_NOT_FULL_DUPLEX,
    AUDIO_FAULT_START, // DMA didn't start
    AUDIO_FAULT_CODEC, // codec didn't power up
    AUDIO_FAULT_DMA,   // DMA error stopped the audio
} audio_fault_t;

typedef enum
{
    AUDIO_MODE_LIVE = 0,
    AUDIO_MODE_TONE,
} audio_mode_t;

typedef struct
{
    float peak_dbfs;
    float rms_dbfs;
    float dc;
} audio_level_t;

// for debugging, [0] = left, [1] = right
extern volatile audio_level_t audio_in_level[2]; // input level
extern volatile int32_t audio_in_last[8][2];     // last 8 input frames
extern volatile uint32_t audio_blocks;           // goes up by 1500 a second
extern volatile uint32_t audio_errors;
extern volatile uint32_t audio_slips;
extern volatile audio_fault_t audio_fault;

// CPU load
extern volatile uint32_t audio_cycles;
extern volatile uint32_t audio_cycles_max;
extern volatile uint32_t audio_clips;
extern volatile float audio_limit_gain_min;

audio_fault_t audio_start(audio_mode_t mode);

void audio_poll(void);

#endif /* INC_AUDIO_H_ */
