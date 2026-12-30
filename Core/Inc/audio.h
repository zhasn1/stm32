#ifndef INC_AUDIO_H_
#define INC_AUDIO_H_

#include "main.h"

// audio in and out on I2S3
// in: Pmod I2S2, out: CS43L22
// 24-bit at 48 kHz

#define AUDIO_SAMPLE_RATE 48000u
#define AUDIO_BLOCK_FRAMES 32u // 1500 blocks a second

typedef enum
{
    AUDIO_OK = 0,
    AUDIO_FAULT_NOT_FULL_DUPLEX,
    AUDIO_FAULT_START, // DMA didn't start
    AUDIO_FAULT_CODEC, // codec didn't power up
    AUDIO_FAULT_DMA,   // DMA error stopped the audio
} audio_fault_t;

typedef struct
{
    float peak_dbfs; // loudest sample
    float rms_dbfs;
    float dc; // average, -1 to 1
} audio_level_t;

// for debuggingm, [0] = left, [1] = right
extern volatile audio_level_t in_lvl[2]; // input lvl, updated every 100 ms
extern volatile int32_t in_snap[8][2];   // last 8 input frames
extern volatile uint32_t audio_blocks;   // goes up by 1500 a second
extern volatile uint32_t audio_errors;   // should stay 0
extern volatile uint32_t audio_rx_slips; // input out of step, should stay 0
extern volatile audio_fault_t audio_fault;

audio_fault_t audio_start(void);

void audio_poll(void);

#endif /* INC_AUDIO_H_ */
