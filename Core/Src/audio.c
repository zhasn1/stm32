#include "audio.h"

#include <math.h>

#include "cs43l22.h"

#define HW_PER_FRAME 4u
#define HW_PER_HALF (AUDIO_BLOCK_FRAMES * HW_PER_FRAME)
#define BUF_HW (2u * HW_PER_HALF)
#define BUF_SAMPLES (2u * 2u * AUDIO_BLOCK_FRAMES)

#define METER_BLOCKS (AUDIO_SAMPLE_RATE / AUDIO_BLOCK_FRAMES / 10u) // 100 ms
#define METER_FRAMES (METER_BLOCKS * AUDIO_BLOCK_FRAMES)
#define FULL_SCALE 8388608.0f
#define DB_FLOOR (-150.0f)

#define TONE_LEFT_HZ 440.0f
#define TONE_RIGHT_HZ 880.0f
#define TONE_AMPL 0.25f
#define TWO_PI_F 6.28318531f

extern I2S_HandleTypeDef hi2s3;

static uint16_t tx_buf[BUF_HW];
static uint16_t rx_buf[BUF_HW];

volatile audio_level_t in_lvl[2];
volatile int32_t in_snap[8][2];
volatile uint32_t audio_blocks;
volatile uint32_t audio_errors;
volatile uint32_t audio_rx_slips;
volatile audio_fault_t audio_fault = AUDIO_OK;

typedef struct
{
    int32_t peak;
    int64_t sum;
    float sumsq;
} meter_acc_t;

static meter_acc_t acc[2]; // being filled
static uint32_t acc_blocks;
static meter_acc_t done[2]; // ready for audio_poll()
static volatile uint32_t done_ready;

static float tone_phase[2]; // 0 to 1

static void tone_fill(uint16_t *tx)
{
    static const float inc[2] = {TONE_LEFT_HZ / (float)AUDIO_SAMPLE_RATE, TONE_RIGHT_HZ / (float)AUDIO_SAMPLE_RATE};

    for (uint32_t i = 0; i < AUDIO_BLOCK_FRAMES; i++)
    {
        for (uint32_t ch = 0; ch < 2u; ch++)
        {
            int32_t s24 = (int32_t)(TONE_AMPL * 8388607.0f * sinf(TWO_PI_F * tone_phase[ch]));
            tx[HW_PER_FRAME * i + 2u * ch] = (uint16_t)(s24 >> 8);
            tx[HW_PER_FRAME * i + 2u * ch + 1u] = (uint16_t)((uint32_t)s24 << 8);

            tone_phase[ch] += inc[ch];
            if (tone_phase[ch] >= 1.0f)
            {
                tone_phase[ch] -= 1.0f;
            }
        }
    }
}

static void meter_block(const uint16_t *rx)
{
    uint32_t slip = 0;

    for (uint32_t i = 0; i < AUDIO_BLOCK_FRAMES; i++)
    {
        for (uint32_t ch = 0; ch < 2u; ch++)
        {
            uint16_t hi = rx[HW_PER_FRAME * i + 2u * ch];
            uint16_t lo = rx[HW_PER_FRAME * i + 2u * ch + 1u];
            int32_t s24 = (int32_t)(((uint32_t)hi << 16) | lo) >> 8;

            slip |= lo & 0x00FFu;

            int32_t mag = (s24 < 0) ? -s24 : s24;
            if (mag > acc[ch].peak)
            {
                acc[ch].peak = mag;
            }
            acc[ch].sum += s24;
            float x = (float)s24 * (1.0f / FULL_SCALE);
            acc[ch].sumsq += x * x;

            if (i >= AUDIO_BLOCK_FRAMES - 8u)
            {
                in_snap[i - (AUDIO_BLOCK_FRAMES - 8u)][ch] = s24;
            }
        }
    }

    if (slip != 0u)
    {
        audio_rx_slips++;
    }

    if (++acc_blocks >= METER_BLOCKS)
    {
        if (!done_ready)
        {
            done[0] = acc[0];
            done[1] = acc[1];
            done_ready = 1;
        }
        acc[0] = (meter_acc_t){0};
        acc[1] = (meter_acc_t){0};
        acc_blocks = 0;
    }
}

static void audio_block(uint32_t half)
{
    meter_block(&rx_buf[half * HW_PER_HALF]);
    tone_fill(&tx_buf[half * HW_PER_HALF]);
    audio_blocks++;
}

audio_fault_t audio_start(void)
{
    if (hi2s3.Init.FullDuplexMode != I2S_FULLDUPLEXMODE_ENABLE || hi2s3.hdmarx == NULL)
    {
        audio_fault = AUDIO_FAULT_NOT_FULL_DUPLEX;
        return audio_fault;
    }

    tone_fill(&tx_buf[0]);
    tone_fill(&tx_buf[HW_PER_HALF]);

    if (HAL_I2SEx_TransmitReceive_DMA(&hi2s3, tx_buf, rx_buf, (uint16_t)BUF_SAMPLES) != HAL_OK)
    {
        audio_fault = AUDIO_FAULT_START;
        return audio_fault;
    }

    if (cs43l22_power_on() != 0)
    {
        audio_fault = AUDIO_FAULT_CODEC;
        return audio_fault;
    }

    return AUDIO_OK;
}

static float to_db(float power_ratio)
{
    return (power_ratio > 0.0f) ? 10.0f * log10f(power_ratio) : DB_FLOOR;
}

void audio_poll(void)
{
    if (audio_fault != AUDIO_OK)
    {
        HAL_GPIO_WritePin(LD5_GPIO_Port, LD5_Pin, GPIO_PIN_SET); // red LED
    }

    if (!done_ready)
    {
        return;
    }

    for (uint32_t ch = 0; ch < 2u; ch++)
    {
        float peak = (float)done[ch].peak * (1.0f / FULL_SCALE);
        in_lvl[ch].peak_dbfs = to_db(peak * peak);
        in_lvl[ch].rms_dbfs = to_db(done[ch].sumsq / (float)METER_FRAMES);
        in_lvl[ch].dc = (float)done[ch].sum / ((float)METER_FRAMES * FULL_SCALE);
    }
    done_ready = 0;
}

// First half of the buffers is done
void HAL_I2SEx_TxRxHalfCpltCallback(I2S_HandleTypeDef *hi2s)
{
    if (hi2s == &hi2s3)
    {
        audio_block(0);
    }
}

// Second half of the buffers is done
void HAL_I2SEx_TxRxCpltCallback(I2S_HandleTypeDef *hi2s)
{
    if (hi2s == &hi2s3)
    {
        audio_block(1);
    }
}

void HAL_I2S_ErrorCallback(I2S_HandleTypeDef *hi2s)
{
    if (hi2s == &hi2s3)
    {
        audio_errors++;
        audio_fault = AUDIO_FAULT_DMA;
    }
}
