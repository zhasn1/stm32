#include "audio.h"

#include <math.h>

#include "cs43l22.h"
#include "freeverb_c.h"

#define HALFWORDS_PER_FRAME 4u
#define HALFWORDS_PER_HALF (AUDIO_BLOCK_FRAMES * HALFWORDS_PER_FRAME)
#define BUF_HALFWORDS (2u * HALFWORDS_PER_HALF)
#define BUF_SAMPLES (2u * 2u * AUDIO_BLOCK_FRAMES)

#define METER_BLOCKS (AUDIO_SAMPLE_RATE / AUDIO_BLOCK_FRAMES / 10u) // 100 ms
#define METER_FRAMES (METER_BLOCKS * AUDIO_BLOCK_FRAMES)
#define FULL_SCALE 8388608.0f
#define DB_FLOOR (-150.0f)

#define TONE_LEFT_HZ 440.0f
#define TONE_RIGHT_HZ 880.0f
#define TONE_AMPL 0.25f
#define TWO_PI_F 6.28318531f

#define MAKEUP_GAIN 2.0f
#define LIMITER_CEILING 0.944f
#define LIMITER_RELEASE 0.003328f

extern I2S_HandleTypeDef hi2s3;

static uint16_t tx_buf[BUF_HALFWORDS];
static uint16_t rx_buf[BUF_HALFWORDS];

volatile audio_level_t audio_in_level[2];
volatile int32_t audio_in_last[8][2];
volatile uint32_t audio_blocks;
volatile uint32_t audio_errors;
volatile uint32_t audio_slips;
volatile audio_fault_t audio_fault = AUDIO_OK;
volatile uint32_t audio_cycles;
volatile uint32_t audio_cycles_max;
volatile uint32_t audio_clips;
volatile float audio_limit_gain_min = 1.0f;

static audio_mode_t audio_mode;

static float fx_in[2u * AUDIO_BLOCK_FRAMES];
static float fx_out[2u * AUDIO_BLOCK_FRAMES];

static float limit_max = 1.0f;
static float limit_delay[2u * AUDIO_BLOCK_FRAMES];
static float limit_gain = 1.0f;

typedef struct
{
    int32_t peak;
    int64_t sum;
    float sumsq;
} meter_t;

static meter_t meter_now[2];
static uint32_t meter_blocks;
static meter_t meter_done[2];
static volatile uint32_t meter_ready;

static float tone_phase[2]; // 0 to 1

static void tone_block(uint16_t *tx)
{
    static const float inc[2] = {TONE_LEFT_HZ / (float)AUDIO_SAMPLE_RATE, TONE_RIGHT_HZ / (float)AUDIO_SAMPLE_RATE};

    for (uint32_t i = 0; i < AUDIO_BLOCK_FRAMES; i++)
    {
        for (uint32_t ch = 0; ch < 2u; ch++)
        {
            int32_t s24 = (int32_t)(TONE_AMPL * 8388607.0f * sinf(TWO_PI_F * tone_phase[ch]));
            tx[HALFWORDS_PER_FRAME * i + 2u * ch] = (uint16_t)(s24 >> 8);
            tx[HALFWORDS_PER_FRAME * i + 2u * ch + 1u] = (uint16_t)((uint32_t)s24 << 8);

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
            uint16_t hi = rx[HALFWORDS_PER_FRAME * i + 2u * ch];
            uint16_t lo = rx[HALFWORDS_PER_FRAME * i + 2u * ch + 1u];
            int32_t s24 = (int32_t)(((uint32_t)hi << 16) | lo) >> 8;

            slip |= lo & 0x00FFu;

            int32_t mag = (s24 < 0) ? -s24 : s24;
            if (mag > meter_now[ch].peak)
            {
                meter_now[ch].peak = mag;
            }
            meter_now[ch].sum += s24;
            float x = (float)s24 * (1.0f / FULL_SCALE);
            meter_now[ch].sumsq += x * x;

            if (i >= AUDIO_BLOCK_FRAMES - 8u)
            {
                audio_in_last[i - (AUDIO_BLOCK_FRAMES - 8u)][ch] = s24;
            }
        }
    }

    if (slip != 0u)
    {
        audio_slips++;
    }

    if (++meter_blocks >= METER_BLOCKS)
    {
        if (!meter_ready)
        {
            meter_done[0] = meter_now[0];
            meter_done[1] = meter_now[1];
            meter_ready = 1;
        }
        meter_now[0] = (meter_t){0};
        meter_now[1] = (meter_t){0};
        meter_blocks = 0;
    }
}

static void limiter_block(float *buf)
{
    float peak = 0.0f;
    for (uint32_t i = 0; i < 2u * AUDIO_BLOCK_FRAMES; i++)
    {
        buf[i] *= MAKEUP_GAIN;
        float mag = fabsf(buf[i]);
        if (mag > peak)
        {
            peak = mag;
        }
    }
    float new_max = (peak > LIMITER_CEILING) ? LIMITER_CEILING / peak : 1.0f;

    float target = limit_gain + (1.0f - limit_gain) * LIMITER_RELEASE;
    if (target > limit_max)
    {
        target = limit_max;
    }
    if (target > new_max)
    {
        target = new_max;
    }

    float step = (target - limit_gain) * (1.0f / (float)AUDIO_BLOCK_FRAMES);
    float g = limit_gain;
    for (uint32_t i = 0; i < AUDIO_BLOCK_FRAMES; i++)
    {
        g += step;
        for (uint32_t ch = 0; ch < 2u; ch++)
        {
            float next = buf[2u * i + ch];
            buf[2u * i + ch] = limit_delay[2u * i + ch] * g;
            limit_delay[2u * i + ch] = next;
        }
    }

    limit_gain = target;
    limit_max = new_max;
    if (target < audio_limit_gain_min)
    {
        audio_limit_gain_min = target;
    }
}

static void reverb_block(const uint16_t *rx, uint16_t *tx)
{
    for (uint32_t i = 0; i < 2u * AUDIO_BLOCK_FRAMES; i++)
    {
        int32_t s24 = (int32_t)(((uint32_t)rx[2u * i] << 16) | rx[2u * i + 1u]) >> 8;
        fx_in[i] = (float)s24 * (1.0f / FULL_SCALE);
    }

    freeverb_process(fx_in, fx_out, (int)AUDIO_BLOCK_FRAMES);
    limiter_block(fx_out);

    for (uint32_t i = 0; i < 2u * AUDIO_BLOCK_FRAMES; i++)
    {
        float y = fx_out[i] * FULL_SCALE;
        if (y > FULL_SCALE - 1.0f)
        {
            y = FULL_SCALE - 1.0f;
            audio_clips++;
        }
        else if (y < -FULL_SCALE)
        {
            y = -FULL_SCALE;
            audio_clips++;
        }

        int32_t s24 = (int32_t)y;
        tx[2u * i] = (uint16_t)(s24 >> 8);
        tx[2u * i + 1u] = (uint16_t)((uint32_t)s24 << 8);
    }
}

static void audio_block(uint32_t half)
{
    uint32_t start = DWT->CYCCNT;

    meter_block(&rx_buf[half * HALFWORDS_PER_HALF]);
    if (audio_mode == AUDIO_MODE_TONE)
    {
        tone_block(&tx_buf[half * HALFWORDS_PER_HALF]);
    }
    else
    {
        reverb_block(&rx_buf[half * HALFWORDS_PER_HALF], &tx_buf[half * HALFWORDS_PER_HALF]);
    }
    audio_blocks++;

    uint32_t used = DWT->CYCCNT - start;
    audio_cycles = used;
    if (used > audio_cycles_max)
    {
        audio_cycles_max = used;
    }
}

audio_fault_t audio_start(audio_mode_t mode)
{
    audio_mode = mode;

    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;

    if (hi2s3.Init.FullDuplexMode != I2S_FULLDUPLEXMODE_ENABLE || hi2s3.hdmarx == NULL)
    {
        audio_fault = AUDIO_FAULT_NOT_FULL_DUPLEX;
        return audio_fault;
    }

    if (mode == AUDIO_MODE_TONE)
    {
        tone_block(&tx_buf[0]);
        tone_block(&tx_buf[HALFWORDS_PER_HALF]);
    }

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

    if (!meter_ready)
    {
        return;
    }

    for (uint32_t ch = 0; ch < 2u; ch++)
    {
        float peak = (float)meter_done[ch].peak * (1.0f / FULL_SCALE);
        audio_in_level[ch].peak_dbfs = to_db(peak * peak);
        audio_in_level[ch].rms_dbfs = to_db(meter_done[ch].sumsq / (float)METER_FRAMES);
        audio_in_level[ch].dc = (float)meter_done[ch].sum / ((float)METER_FRAMES * FULL_SCALE);
    }
    meter_ready = 0;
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
