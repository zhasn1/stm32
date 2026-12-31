#include "cs43l22.h"
#include "stdio.h"

static codec_state cs43l22_state = NOTREADY;

int cs43l22_mute(void)
{
    uint8_t i2c_data;
    int status_i2c = HAL_OK; // nonzero if write fails

    // headphone channel is off, page 38
    i2c_data = 0xff;
    status_i2c |= HAL_I2C_Mem_Write(&CS43L22_I2C, CS43L22_I2C_ADDRESS, CS43l22_POWCON2_REG, 1, &i2c_data, 1, 100);

    // mute headphone A and B, page 52
    i2c_data = 0x01;
    status_i2c |= HAL_I2C_Mem_Write(&CS43L22_I2C, CS43L22_I2C_ADDRESS, CS43l22_HEADAVOL_REG, 1, &i2c_data, 1, 100);
    status_i2c |= HAL_I2C_Mem_Write(&CS43L22_I2C, CS43L22_I2C_ADDRESS, CS43l22_HEADBVOL_REG, 1, &i2c_data, 1, 100);
    return status_i2c;
}

int cs43l22_unmute(void)
{
    uint8_t i2c_data;
    int status_i2c = HAL_OK;

    // unmute headphone A and B, page 52
    i2c_data = 0x00;
    status_i2c |= HAL_I2C_Mem_Write(&CS43L22_I2C, CS43L22_I2C_ADDRESS, CS43l22_HEADAVOL_REG, 1, &i2c_data, 1, 100);
    status_i2c |= HAL_I2C_Mem_Write(&CS43L22_I2C, CS43L22_I2C_ADDRESS, CS43l22_HEADBVOL_REG, 1, &i2c_data, 1, 100);

    // turn on headphone
    i2c_data = 0xaf;
    status_i2c |= HAL_I2C_Mem_Write(&CS43L22_I2C, CS43L22_I2C_ADDRESS, CS43l22_POWCON2_REG, 1, &i2c_data, 1, 100);

    return status_i2c;
}

codec_state get_cs43l22_state(void)
{
    return cs43l22_state;
}

int cs43l22_init(void)
{
    HAL_StatusTypeDef status_i2c = 0;
    uint8_t i2c_data;
    HAL_GPIO_WritePin(CS43L22_RST_Port, CS43L22_RST_Pin, GPIO_PIN_RESET);
    HAL_Delay(100);
    HAL_GPIO_WritePin(CS43L22_RST_Port, CS43L22_RST_Pin, GPIO_PIN_SET);
    HAL_Delay(100);

    // power off the codec, page 38
    i2c_data = 0x01;
    status_i2c = HAL_I2C_Mem_Write(&CS43L22_I2C, CS43L22_I2C_ADDRESS, CS43l22_POWCON1_REG, 1, &i2c_data, 1, 100);
    if (status_i2c)
    {
        return status_i2c;
    }

    // required setup, page 32
    i2c_data = 0x99;
    status_i2c = HAL_I2C_Mem_Write(&CS43L22_I2C, CS43L22_I2C_ADDRESS, 0x00, 1, &i2c_data, 1, 100);
    if (status_i2c)
    {
        return status_i2c;
    }
    i2c_data = 0x80;
    status_i2c = HAL_I2C_Mem_Write(&CS43L22_I2C, CS43L22_I2C_ADDRESS, 0x47, 1, &i2c_data, 1, 100);
    if (status_i2c)
    {
        return status_i2c;
    }
    // set then clear bit 7 of 0x32
    status_i2c = HAL_I2C_Mem_Read(&CS43L22_I2C, CS43L22_I2C_ADDRESS, 0x32, 1, &i2c_data, 1, 100);
    if (status_i2c)
    {
        return status_i2c;
    }
    i2c_data |= 0x80;
    status_i2c = HAL_I2C_Mem_Write(&CS43L22_I2C, CS43L22_I2C_ADDRESS, 0x32, 1, &i2c_data, 1, 100);
    if (status_i2c)
    {
        return status_i2c;
    }
    i2c_data &= (uint8_t)~0x80u;
    status_i2c = HAL_I2C_Mem_Write(&CS43L22_I2C, CS43L22_I2C_ADDRESS, 0x32, 1, &i2c_data, 1, 100);
    if (status_i2c)
    {
        return status_i2c;
    }
    i2c_data = 0x00;
    status_i2c = HAL_I2C_Mem_Write(&CS43L22_I2C, CS43L22_I2C_ADDRESS, 0x00, 1, &i2c_data, 1, 100);
    if (status_i2c)
    {
        return status_i2c;
    }

    // output to headphones, page 38
    i2c_data = 0b10101111;
    status_i2c = HAL_I2C_Mem_Write(&CS43L22_I2C, CS43L22_I2C_ADDRESS, CS43l22_POWCON2_REG, 1, &i2c_data, 1, 100);
    if (status_i2c)
    {
        return status_i2c;
    }

    // clock auto-detect, page 61
    i2c_data = 0b10000000;
    status_i2c = HAL_I2C_Mem_Write(&CS43L22_I2C, CS43L22_I2C_ADDRESS, CS43l22_CLKCON_REG, 1, &i2c_data, 1, 100);
    if (status_i2c)
    {
        return status_i2c;
    }

    status_i2c = (HAL_StatusTypeDef)cs43l22_set_volume(231); // 0 dB
    if (status_i2c)
    {
        return status_i2c;
    }

    // I2S, up to 24-bit, page 40
    i2c_data = 0b00000100;
    status_i2c = HAL_I2C_Mem_Write(&CS43L22_I2C, CS43L22_I2C_ADDRESS, CS43l22_INTERCON1_REG, 1, &i2c_data, 1, 100);
    if (status_i2c)
    {
        return status_i2c;
    }

    // soft ramp on, de-emphasis off, page 44
    i2c_data = 0b00000010;
    status_i2c = HAL_I2C_Mem_Write(&CS43L22_I2C, CS43L22_I2C_ADDRESS, CS43l22_MISCON_REG, 1, &i2c_data, 1, 100);
    if (status_i2c)
    {
        return status_i2c;
    }

    // headphone gain
    i2c_data = 0b10100000;
    status_i2c = HAL_I2C_Mem_Write(&CS43L22_I2C, CS43L22_I2C_ADDRESS, CS43l22_PLAYCON1_REG, 1, &i2c_data, 1, 100);
    if (status_i2c)
    {
        return status_i2c;
    }

    // PCM volume, page 47
    i2c_data = 0x00;
    status_i2c = HAL_I2C_Mem_Write(&CS43L22_I2C, CS43L22_I2C_ADDRESS, CS43l22_PCMAVOLCON_REG, 1, &i2c_data, 1, 100);
    if (status_i2c)
    {
        return status_i2c;
    }

    i2c_data = 0x00;
    status_i2c = HAL_I2C_Mem_Write(&CS43L22_I2C, CS43L22_I2C_ADDRESS, CS43l22_PCMBVOLCON_REG, 1, &i2c_data, 1, 100);
    if (status_i2c)
    {
        return status_i2c;
    }

    cs43l22_state = READY;
    return 0;
}

int cs43l22_play(uint16_t *pbuffer, uint32_t size)
{
    int status = HAL_OK;

    if (cs43l22_state != READY && cs43l22_state != STOP)
    {
        return 0; // already playing or paused
    }

    // start I2S first, codec needs MCK, page 31
    status = HAL_I2S_Transmit_DMA(&CS43L22_I2S, pbuffer, (uint16_t)size);
    if (status)
    {
        return status;
    }

    return cs43l22_power_on();
}

// Power up the codec, I2S must already be running, page 31
int cs43l22_power_on(void)
{
    int status = HAL_OK;
    uint8_t i2c_data;

    if (cs43l22_state != READY && cs43l22_state != STOP)
    {
        return 0; // already playing or paused
    }

    // soft ramp on, page 44
    i2c_data = 0b00000010;
    status = HAL_I2C_Mem_Write(&CS43L22_I2C, CS43L22_I2C_ADDRESS, CS43l22_MISCON_REG, 1, &i2c_data, 1, 100);
    if (status)
    {
        return status;
    }

    status = cs43l22_unmute();
    if (status)
    {
        return status;
    }

    // power on, page 37
    i2c_data = 0x9e;
    status = HAL_I2C_Mem_Write(&CS43L22_I2C, CS43L22_I2C_ADDRESS, CS43l22_POWCON1_REG, 1, &i2c_data, 1, 100);
    if (status)
    {
        return status;
    }

    cs43l22_state = PLAY;
    return 0;
}

int cs43l22_pause(void)
{
    HAL_StatusTypeDef status_i2c = 0;
    uint8_t i2c_data;

    if (cs43l22_state == PLAY || cs43l22_state == RESUME)
    {
        status_i2c = cs43l22_mute();
        if (status_i2c)
        {
            return status_i2c;
        }

        // powered off, page 38
        i2c_data = 0x01;
        status_i2c = HAL_I2C_Mem_Write(&CS43L22_I2C, CS43L22_I2C_ADDRESS, CS43l22_POWCON1_REG, 1, &i2c_data, 1, 100);
        if (status_i2c)
        {
            return status_i2c;
        }
        cs43l22_state = PAUSE;
        HAL_I2S_DMAPause(&CS43L22_I2S);
    }
    return 0;
}

int cs43l22_resume(void)
{
    HAL_StatusTypeDef status_i2c = HAL_OK;
    uint8_t i2c_data;

    if (cs43l22_state == PAUSE)
    {
        status_i2c = cs43l22_unmute();
        if (status_i2c)
        {
            return status_i2c;
        }
        // power on, page 38
        i2c_data = 0b10011110;
        status_i2c = HAL_I2C_Mem_Write(&CS43L22_I2C, CS43L22_I2C_ADDRESS, CS43l22_POWCON1_REG, 1, &i2c_data, 1, 100);
        if (status_i2c)
        {
            return status_i2c;
        }
        cs43l22_state = RESUME;
        HAL_I2S_DMAResume(&CS43L22_I2S);
    }
    return 0;
}

int cs43l22_stop(void)
{
    HAL_StatusTypeDef status_i2c = 0;
    uint8_t i2c_data;
    if (cs43l22_state != STOP)
    {
        status_i2c = cs43l22_mute();
        if (status_i2c)
        {
            return status_i2c;
        }
        // power-down sequence, page 31
        i2c_data = 0x00;
        status_i2c = HAL_I2C_Mem_Write(&CS43L22_I2C, CS43L22_I2C_ADDRESS, CS43l22_MISCON_REG, 1, &i2c_data, 1, 100);
        if (status_i2c)
        {
            return status_i2c;
        }
        // powered off, page 37
        i2c_data = 0x9f;
        status_i2c = HAL_I2C_Mem_Write(&CS43L22_I2C, CS43L22_I2C_ADDRESS, CS43l22_POWCON1_REG, 1, &i2c_data, 1, 100);
        if (status_i2c)
        {
            return status_i2c;
        }
        // keep MCK on for 100 us or the codec can pop
        HAL_Delay(1);
        cs43l22_state = STOP;
        HAL_I2S_DMAStop(&CS43L22_I2S);
    }
    return 0;
}

void cs43l22_read_reg(uint8_t reg, uint8_t *reg_value)
{
    HAL_I2C_Mem_Read(&CS43L22_I2C, CS43L22_I2C_ADDRESS, reg, 1, reg_value, 1, 100);
}

int cs43l22_set_volume(uint8_t volume)
{
    int status_i2c = HAL_OK;
    // 231 is 0 dB, 0.5 dB per step, page 51
    if (volume > 0xe6)
    {
        volume -= 0xe7;
    }
    else
    {
        volume += 0x19;
    }
    status_i2c |= HAL_I2C_Mem_Write(&CS43L22_I2C, CS43L22_I2C_ADDRESS, CS43l22_MASAVOL_REG, 1, &volume, 1, 100);
    status_i2c |= HAL_I2C_Mem_Write(&CS43L22_I2C, CS43L22_I2C_ADDRESS, CS43l22_MASBVOL_REG, 1, &volume, 1, 100);
    return status_i2c;
}

void HAL_I2S_TxCpltCallback(I2S_HandleTypeDef *hi2s)
{
    if (hi2s == &CS43L22_I2S)
    {
        AUDIO_I2S_TxCpltCallback();
    }
}

void HAL_I2S_TxHalfCpltCallback(I2S_HandleTypeDef *hi2s)
{
    if (hi2s == &CS43L22_I2S)
    {

        AUDIO_I2S_TxHalfCpltCallback();
    }
}
__weak void AUDIO_I2S_TxCpltCallback(void)
{
}
__weak void AUDIO_I2S_TxHalfCpltCallback(void)
{
}

// Chip ID register, page 37
int cs43l22_read_id(uint8_t *id)
{
    return HAL_I2C_Mem_Read(&CS43L22_I2C, CS43L22_I2C_ADDRESS, CS43l22_ID_REG, 1, id, 1, 100);
}
