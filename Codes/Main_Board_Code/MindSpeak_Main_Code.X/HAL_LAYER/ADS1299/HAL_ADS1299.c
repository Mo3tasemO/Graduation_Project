/* 
 * File:   HAL_ADS1299.c
 * Author: Moata
 *
 * Created on November 29, 2026, 12:08 AM
 */


#include "HAL_ADS1299.h"

static void ADS1299_CONFIG1_REG_CFG(ADS1299_Config_t *ADS1299_CFG);
static void ADS1299_CONFIG2_REG_CFG(ADS1299_Config_t *ADS1299_CFG);
static void ADS1299_CONFIG3_REG_CFG(ADS1299_Config_t *ADS1299_CFG);
static void ADS1299_CONFIG4_REG_CFG(ADS1299_Config_t *ADS1299_CFG);
static void ADS1299_LOFF_REG_CFG(ADS1299_Config_t *ADS1299_CFG);
static void ADS1299_CHnSET_REG_CFG(ADS1299_Config_t *ADS1299_CFG);
static void ADS1299_BIAS_SENP_REG_CFG(ADS1299_Config_t *ADS1299_CFG);
static void ADS1299_BIAS_SENN_REG_CFG(ADS1299_Config_t *ADS1299_CFG);
static void ADS1299_LOFF_SENSP_REG_CFG(ADS1299_Config_t *ADS1299_CFG);
static void ADS1299_LOFF_SENSN_REG_CFG(ADS1299_Config_t *ADS1299_CFG);
static void ADS1299_LOFF_FLIP_REG_CFG(ADS1299_Config_t *ADS1299_CFG);
static void ADS1299_MISC1_REG_CFG(ADS1299_Config_t *ADS1299_CFG);
static void ADS1299_SPI_Callback(uintptr_t ctx);
static void ADS1299_DRDY_Callback(EXTERNAL_INT_PIN pin, uintptr_t ctx);
static void ADS1299_SPI_Callback(uintptr_t ctx);

static volatile bool     ads_streaming;     /* true only between START_CONV and STOP_CONV */
static volatile bool     ads_frame_busy;
static volatile uint32_t ads_missed, ads_sync_err;
static uint8_t           ads_rx[ADS1299_DATA_FRAME_SIZE];
static const uint8_t     ads_tx[ADS1299_DATA_FRAME_SIZE] = {0};

static uint8_t           ring[ADS1299_RING_FRAMES][ADS1299_DATA_FRAME_SIZE];
static volatile uint8_t  ring_head;         /* written by ISR only */
static volatile uint8_t  ring_tail; 




ADS1299_STATUS_T ADS1299_INIT(ADS1299_Config_t *ADS1299_CFG){
    ADS1299_STATUS_T ret = ADS1299_NOK;
    uint8_t sdatac = ADS1299_SEND_COMMAND_SDATAC;
    uint8_t ADS_ID = 0;
    if(NULL == ADS1299_CFG){
        ret = ADS1299_NOK;
    }
    else{
        // Power Up Sequence
        ADS1299_RESET_CHIP();
        ADS1299_SEND_COMMAND(&sdatac, 1);
        ADS1299_READ_REG_DATA(0x00, &ADS_ID);
        if(ADS_ID != 0x3E){
            return ADS1299_ERR_ID;
        }
        ADS1299_CONFIG1_REG_CFG(ADS1299_CFG);
        ADS1299_CONFIG2_REG_CFG(ADS1299_CFG);
        ADS1299_CONFIG3_REG_CFG(ADS1299_CFG);
        ADS1299_LOFF_REG_CFG(ADS1299_CFG);
        ADS1299_CHnSET_REG_CFG(ADS1299_CFG);
        ADS1299_BIAS_SENP_REG_CFG(ADS1299_CFG);
        ADS1299_BIAS_SENN_REG_CFG(ADS1299_CFG);
        ADS1299_LOFF_SENSP_REG_CFG(ADS1299_CFG);
        ADS1299_LOFF_SENSN_REG_CFG(ADS1299_CFG);
        ADS1299_LOFF_FLIP_REG_CFG(ADS1299_CFG);
        ADS1299_MISC1_REG_CFG(ADS1299_CFG);
        ADS1299_CONFIG4_REG_CFG(ADS1299_CFG);
        ret = ADS1299_OK;
    }
    return ret;
}

ADS1299_STATUS_T ADS1299_START_CONV(ADS1299_Config_t *ADS1299_CFG){
    ADS1299_STATUS_T ret = ADS1299_NOK;
    uint8_t cmd_start = ADS1299_SEND_COMMAND_START;
    uint8_t cmd_rdatac = ADS1299_SEND_COMMAND_RDATAC;
    if(NULL == ADS1299_CFG){
        ret = ADS1299_NOK;
    }
    else{
        ring_head = ring_tail = 0;
        ads_frame_busy = false;
        SPI1_CallbackRegister(ADS1299_SPI_Callback, 0);
        EVIC_ExternalInterruptCallbackRegister(EXTERNAL_INT_4, ADS1299_DRDY_Callback, 0);
        ADS1299_SEND_COMMAND(&cmd_rdatac, 1);
        ads_streaming = true;
        EVIC_ExternalInterruptEnable(EXTERNAL_INT_4);   /* enable before START */
        ADS1299_SEND_COMMAND(&cmd_start, 1);
        ret = ADS1299_OK;
    }
    return ret;
}

ADS1299_STATUS_T ADS1299_SEND_COMMAND(const uint8_t *cmd, uint32_t len){
    ADS1299_STATUS_T ret = ADS1299_NOK;
    if(NULL == cmd){
        ret = ADS1299_NOK;
    }
    else{
        GPIO_RB15_CS1_Clear();
        SPI1_Write((void *)cmd, len);
        while (SPI1_IsBusy());
        GPIO_RB15_CS1_Set();
        delay_us(10);               /* >= 4 tCLK between commands */
        ret = ADS1299_OK;
    }
    return ret;
}

ADS1299_STATUS_T ADS1299_READ_REG_DATA(uint8_t reg_address, uint8_t *ret_data){
    ADS1299_STATUS_T ret = ADS1299_NOK;
    uint8_t data_tx[3] = {
            ADS1299_RREG(reg_address),
            0x00,
            0x00
        };
    uint8_t data_rx[3] = {0};
    if(NULL == ret_data){
        return ADS1299_NOK;
    }
    else{
        GPIO_RB15_CS1_Clear();
        SPI1_WriteRead(data_tx, 3, data_rx, 3);
        while(SPI1_IsBusy());
        GPIO_RB15_CS1_Set();
        delay_us(10);
        *ret_data = data_rx[2];
        ret = ADS1299_OK;
    }
    return ret;
}

ADS1299_STATUS_T ADS1299_READ_DATA(uint8_t *ret_data){
    uint8_t tx_dummy[ADS1299_DATA_FRAME_SIZE] = {0};
    if(NULL == ret_data){
        return ADS1299_NOK;
    }
    else{
        GPIO_RB15_CS1_Clear();
        SPI1_WriteRead(&tx_dummy, ADS1299_DATA_FRAME_SIZE, ret_data, ADS1299_DATA_FRAME_SIZE);
        while(SPI1_IsBusy());
        GPIO_RB15_CS1_Set();
        return ADS1299_OK;
    }
}

ADS1299_STATUS_T ADS1299_STOP_CONV(ADS1299_Config_t *ADS1299_CFG){
    ADS1299_STATUS_T ret = ADS1299_NOK;
    uint8_t cmd_stop = ADS1299_SEND_COMMAND_STOP;
    uint8_t cmd_sdatac = ADS1299_SEND_COMMAND_SDATAC;
    if(NULL == ADS1299_CFG){
        ret = ADS1299_NOK;
    }
    else{
        EVIC_ExternalInterruptDisable(EXTERNAL_INT_4);
        while (ads_frame_busy);                 /* let a running frame finish */
        ads_streaming = false;
        ADS1299_SEND_COMMAND(&cmd_stop, 1);
        ADS1299_SEND_COMMAND(&cmd_sdatac, 1);
        ret = ADS1299_OK;        
    }
    return ret;
}
ADS1299_STATUS_T ADS1299_GPIO_WRITE_DATA(ADS1299_Config_t *ADS1299_CFG, uint8_t gpio_data){
    if(NULL == ADS1299_CFG){
        return ADS1299_NOK;
    }
    else{
        uint8_t data = ((gpio_data & 0x0F) << 4) | (ADS1299_CFG -> gpio_direction & 0x0F);
        uint8_t gpio_cmd[3] = {
                    ADS1299_WREG(ADS1299_GPIO_REGISTER),
                    0x00,
                    data,
        };
        ADS1299_SEND_COMMAND(gpio_cmd, 3);
        return ADS1299_OK;
    }    
}

ADS1299_STATUS_T ADS1299_GPIO_READ_DATA(ADS1299_Config_t *ADS1299_CFG, uint8_t *ret_data){
    if((NULL == ADS1299_CFG) || (NULL == ret_data)){
        return ADS1299_NOK;
    }
    else{
        ADS1299_READ_REG_DATA(ADS1299_GPIO_REGISTER, ret_data);
        return ADS1299_OK;
    }
}

void ADS1299_RESET_CHIP(void){
    delay_ms(150);
    GPIO_RB10_ADC_RESET_Clear();
    delay_us(10);
    GPIO_RB10_ADC_RESET_Set();
    delay_us(50); // Issue Reset Pulse, Wait for 18 tCLKs
}

ADS1299_CONV_STATUS_T ADS1299_CONV_STATUS(void){
    if(GPIO_RA0_DRDY_Get() == ADS1299_CONV_DONE){
        return ADS1299_CONV_DONE;
    }
    else{
        return ADS1299_CONV_IN_PROGRESS;
    }
}

static void ADS1299_CONFIG1_REG_CFG(ADS1299_Config_t *ADS1299_CFG){
    uint8_t config1_cfg = 0;
    if(ADS1299_CFG->clock_output_enable == ADS1299_CONFIG1_CLK_OUTPUT_ENABLED){
        config1_cfg = ADS1299_CONFIG1_CLK_OUTPUT_ENABLED;
    }
    else if(ADS1299_CFG->clock_output_enable == ADS1299_CONFIG1_CLK_OUTPUT_DISABLED){
        config1_cfg = ADS1299_CONFIG1_CLK_OUTPUT_DISABLED;
    }
    else{
        config1_cfg = ADS1299_CONFIG1_CLK_OUTPUT_DISABLED;
    }
    if(ADS1299_CFG->daisy_cfg == ADS1299_CONFIG1_DAISY_CHAIN_MODE){
        config1_cfg |= ADS1299_CONFIG1_DAISY_CHAIN_MODE;
    }
    else if(ADS1299_CFG->daisy_cfg == ADS1299_CONFIG1_MULTIPLE_READBACK_MODE){
        config1_cfg |= ADS1299_CONFIG1_MULTIPLE_READBACK_MODE;
    }
    else{
        config1_cfg |= ADS1299_CONFIG1_DAISY_CHAIN_MODE;
    }
    switch(ADS1299_CFG->data_rate){
        case OUT_DATA_RATE_16KSPS:
            config1_cfg |= ADS1299_CONFIG1_DR_16000_SPS;
            break;
        case OUT_DATA_RATE_8KSPS:
            config1_cfg |= ADS1299_CONFIG1_DR_8000_SPS;
            break;    
        case OUT_DATA_RATE_4KSPS:
            config1_cfg |= ADS1299_CONFIG1_DR_4000_SPS;
            break;
        case OUT_DATA_RATE_2KSPS:
            config1_cfg |= ADS1299_CONFIG1_DR_2000_SPS;
            break;
        case OUT_DATA_RATE_1KSPS:
            config1_cfg |= ADS1299_CONFIG1_DR_1000_SPS;
            break;
        case OUT_DATA_RATE_500SPS:
            config1_cfg |= ADS1299_CONFIG1_DR_500_SPS;
            break;
        case OUT_DATA_RATE_250SPS:
            config1_cfg |= ADS1299_CONFIG1_DR_250_SPS;
            break;
        default:
            config1_cfg |= ADS1299_CONFIG1_DR_250_SPS;
    }
    config1_cfg |= ADS1299_CONFIG1_RESERVED_BITS;
    uint8_t config1_cmd[3] = {
                      ADS1299_WREG(ADS1299_CONFIG1_REGISTER), 
                      0x00,
                      config1_cfg};
    ADS1299_SEND_COMMAND(config1_cmd, 3);
}

static void ADS1299_CONFIG2_REG_CFG(ADS1299_Config_t *ADS1299_CFG){
    uint8_t config2_cfg = 0;
    if(ADS1299_CFG -> test_signal_source == ADS1299_CONFIG2_CAL_EXT){
        config2_cfg = ADS1299_CONFIG2_CAL_EXT;
    }
    else if(ADS1299_CFG -> test_signal_source == ADS1299_CONFIG2_CAL_INT){
        config2_cfg = ADS1299_CONFIG2_CAL_INT;
    }
    else{
        config2_cfg = ADS1299_CONFIG2_CAL_EXT;
    }
    if(ADS1299_CFG -> test_signal_amplitude == ADS1299_CONFIG2_CAL_AMP_1X){
        config2_cfg |= ADS1299_CONFIG2_CAL_AMP_1X;
    }
    else if(ADS1299_CFG -> test_signal_amplitude == ADS1299_CONFIG2_CAL_AMP_2X){
        config2_cfg |= ADS1299_CONFIG2_CAL_AMP_2X;
    }
    else{
        config2_cfg |= ADS1299_CONFIG2_CAL_AMP_1X;
    }
    switch(ADS1299_CFG -> test_signal_frequency){
        case ADS1299_CONFIG2_CAL_FREQ_FCLK_DIV_2_21:
            config2_cfg |= ADS1299_CONFIG2_CAL_FREQ_FCLK_DIV_2_21;
            break;
        case ADS1299_CONFIG2_CAL_FREQ_FCLK_DIV_2_20:
            config2_cfg |= ADS1299_CONFIG2_CAL_FREQ_FCLK_DIV_2_20;
            break;
        case ADS1299_CONFIG2_CAL_FREQ_DC:
            config2_cfg |= ADS1299_CONFIG2_CAL_FREQ_DC;
            break;
        default :
            config2_cfg |= ADS1299_CONFIG2_CAL_FREQ_FCLK_DIV_2_21;       
    }
    config2_cfg |= ADS1299_CONFIG2_RESERVED_BITS;
    uint8_t config2_cmd[3] = {
                      ADS1299_WREG(ADS1299_CONFIG2_REGISTER), 
                      0x00,
                      config2_cfg};
    ADS1299_SEND_COMMAND(config2_cmd, 3);
}

static void ADS1299_CONFIG3_REG_CFG(ADS1299_Config_t *ADS1299_CFG){
    uint8_t config3_cfg = 0;
    if(ADS1299_CFG -> reference_buffer_enable == ADS1299_CONFIG3_REFBUF_DISABLED){
        config3_cfg = ADS1299_CONFIG3_REFBUF_DISABLED;
    }
    else if(ADS1299_CFG -> reference_buffer_enable == ADS1299_CONFIG3_REFBUF_ENABLED){
        config3_cfg = ADS1299_CONFIG3_REFBUF_ENABLED;
    }
    else{
        config3_cfg = ADS1299_CONFIG3_REFBUF_DISABLED;
    }
    if(ADS1299_CFG -> bias_measure_enable == ADS1299_CONFIG3_BIAS_MEAS_DISABLED){
        config3_cfg |= ADS1299_CONFIG3_BIAS_MEAS_DISABLED;
    }
    else if(ADS1299_CFG -> bias_measure_enable == ADS1299_CONFIG3_BIAS_MEAS_ENABLED){
        config3_cfg |= ADS1299_CONFIG3_BIAS_MEAS_ENABLED;
    }
    else{
        config3_cfg |= ADS1299_CONFIG3_BIAS_MEAS_DISABLED;
    }
    if(ADS1299_CFG -> bias_reference_internal == ADS1299_CONFIG3_BIASREF_EXTERNAL){
        config3_cfg |= ADS1299_CONFIG3_BIASREF_EXTERNAL;
    }
    else if(ADS1299_CFG -> bias_reference_internal == ADS1299_CONFIG3_BIASREF_INTERNAL){
        config3_cfg |= ADS1299_CONFIG3_BIASREF_INTERNAL;
    }
    else{
        config3_cfg |= ADS1299_CONFIG3_BIASREF_INTERNAL;
    }
    if(ADS1299_CFG -> bias_buffer_enable == ADS1299_CONFIG3_BIAS_BUFFER_DISABLED){
        config3_cfg |= ADS1299_CONFIG3_BIAS_BUFFER_DISABLED;
    }
    else if(ADS1299_CFG -> bias_buffer_enable == ADS1299_CONFIG3_BIAS_BUFFER_ENABLED){
        config3_cfg |= ADS1299_CONFIG3_BIAS_BUFFER_ENABLED;
    }
    else{
        config3_cfg |= ADS1299_CONFIG3_BIAS_BUFFER_DISABLED;
    }
    if(ADS1299_CFG -> bias_sense_enable == ADS1299_CONFIG3_BIAS_SENSE_DISABLED){
        config3_cfg |= ADS1299_CONFIG3_BIAS_SENSE_DISABLED;
    }
    else if(ADS1299_CFG -> bias_sense_enable == ADS1299_CONFIG3_BIAS_SENSE_ENABLED){
        config3_cfg |= ADS1299_CONFIG3_BIAS_SENSE_ENABLED;
    }
    else{
        config3_cfg |= ADS1299_CONFIG3_BIAS_SENSE_DISABLED;
    }
    config3_cfg |= ADS1299_CONFIG3_RESERVED_BITS;
    uint8_t config3_cmd[3] = {
                      ADS1299_WREG(ADS1299_CONFIG3_REGISTER), 
                      0x00,
                      config3_cfg};
    ADS1299_SEND_COMMAND(config3_cmd, 3);
}

static void ADS1299_LOFF_REG_CFG(ADS1299_Config_t *ADS1299_CFG){
    uint8_t loff_cfg = 0;
    switch(ADS1299_CFG -> lead_off_threshold){
        case ADS1299_LOFF_COMP_TH_95_5:
            loff_cfg = ADS1299_LOFF_COMP_TH_95_5;
            break;
        case ADS1299_LOFF_COMP_TH_92_5_7_5:
            loff_cfg = ADS1299_LOFF_COMP_TH_92_5_7_5;
            break;
        case ADS1299_LOFF_COMP_TH_90_10:
            loff_cfg = ADS1299_LOFF_COMP_TH_90_10;
            break;
        case ADS1299_LOFF_COMP_TH_87_5_12_5:
            loff_cfg = ADS1299_LOFF_COMP_TH_87_5_12_5;
            break;
        case ADS1299_LOFF_COMP_TH_85_15:
            loff_cfg = ADS1299_LOFF_COMP_TH_85_15;
            break;
        case ADS1299_LOFF_COMP_TH_80_20:
            loff_cfg = ADS1299_LOFF_COMP_TH_80_20;
            break;
        case ADS1299_LOFF_COMP_TH_75_25:
            loff_cfg = ADS1299_LOFF_COMP_TH_75_25;
            break;
        case ADS1299_LOFF_COMP_TH_70_30:
            loff_cfg = ADS1299_LOFF_COMP_TH_70_30;
            break; 
        default:
            loff_cfg = ADS1299_LOFF_COMP_TH_95_5;
    }
    switch(ADS1299_CFG -> lead_off_current){
        case ADS1299_LOFF_CURRENT_6_NA:
            loff_cfg |= ADS1299_LOFF_CURRENT_6_NA;
            break;
        case ADS1299_LOFF_CURRENT_24_NA:
            loff_cfg |= ADS1299_LOFF_CURRENT_24_NA;
            break;
        case ADS1299_LOFF_CURRENT_6_UA:
            loff_cfg |= ADS1299_LOFF_CURRENT_6_UA;
            break;
        case ADS1299_LOFF_CURRENT_24_UA:
            loff_cfg |= ADS1299_LOFF_CURRENT_24_UA;
            break;
        default:
            loff_cfg |= ADS1299_LOFF_CURRENT_6_NA;
    }
    switch(ADS1299_CFG -> lead_off_frequency){
        case ADS1299_LOFF_FREQ_DC:
            loff_cfg |= ADS1299_LOFF_FREQ_DC;
            break;
        case ADS1299_LOFF_FREQ_7_8_HZ:
            loff_cfg |= ADS1299_LOFF_FREQ_7_8_HZ;
            break;
        case ADS1299_LOFF_FREQ_31_2_HZ:
            loff_cfg |= ADS1299_LOFF_FREQ_31_2_HZ;
            break;
        case ADS1299_LOFF_FREQ_FDR_DIV_4:
            loff_cfg |= ADS1299_LOFF_FREQ_FDR_DIV_4;
            break;
        default:
            loff_cfg |= ADS1299_LOFF_FREQ_DC;
    }
    uint8_t loff_cmd[3] = {
                      ADS1299_WREG(ADS1299_LOFF_REGISTER), 
                      0x00,
                      loff_cfg};
    ADS1299_SEND_COMMAND(loff_cmd, 3);
}

static void ADS1299_CHnSET_REG_CFG(ADS1299_Config_t *ADS1299_CFG){
    uint8_t chnset_cfg[8];
    for(int i = 0; i < 8; i++){
        switch(ADS1299_CFG -> channel[i].power_down){
            case ADS1299_POWER_NORMAL:
                chnset_cfg[i] = ADS1299_CHnSET_POWER_NORMAL;
                break;
            case ADS1299_POWER_DOWN:
                chnset_cfg[i] = ADS1299_CHnSET_POWER_DOWN;
                break;
            default:
                chnset_cfg[i] = ADS1299_CHnSET_POWER_NORMAL;                
        }
        switch(ADS1299_CFG -> channel[i].gain){
            case ADS1299_GAIN_1:
                chnset_cfg[i] |= ADS1299_CHnSET_GAIN_1;
                break;
            case ADS1299_GAIN_2:
                chnset_cfg[i] |= ADS1299_CHnSET_GAIN_2;
                break;
            case ADS1299_GAIN_4:
                chnset_cfg[i] |= ADS1299_CHnSET_GAIN_4;
                break;
            case ADS1299_GAIN_6:
                chnset_cfg[i] |= ADS1299_CHnSET_GAIN_6;
                break;
            case ADS1299_GAIN_8:
                chnset_cfg[i] |= ADS1299_CHnSET_GAIN_8;
                break;
            case ADS1299_GAIN_12:
                chnset_cfg[i] |= ADS1299_CHnSET_GAIN_12;
                break;
            case ADS1299_GAIN_24:
                chnset_cfg[i] |= ADS1299_CHnSET_GAIN_24;
                break;      
            default:
                chnset_cfg[i] |= ADS1299_CHnSET_GAIN_1;                
        }
        switch(ADS1299_CFG -> channel[i].input_mux){
            case ADS1299_MUX_NORMAL:
                chnset_cfg[i] |= ADS1299_CHnSET_MUX_NORMAL;
                break;
            case ADS1299_MUX_SHORTED:
                chnset_cfg[i] |= ADS1299_CHnSET_MUX_SHORTED;
                break;
            case ADS1299_MUX_BIAS_MEASUREMENT:
                chnset_cfg[i] |= ADS1299_CHnSET_MUX_BIAS_MEASUREMENT;
                break;
            case ADS1299_MUX_MVDD:
                chnset_cfg[i] |= ADS1299_CHnSET_MUX_MVDD;
                break;
            case ADS1299_MUX_TEMPERATURE:
                chnset_cfg[i] |= ADS1299_CHnSET_MUX_TEMPERATURE;
                break;
            case ADS1299_MUX_TEST_SIGNAL:
                chnset_cfg[i] |= ADS1299_CHnSET_MUX_TEST_SIGNAL;
                break;
            case ADS1299_MUX_BIAS_DRP:
                chnset_cfg[i] |= ADS1299_CHnSET_MUX_BIAS_DRP;
                break;
            case ADS1299_MUX_BIAS_DRN:
                chnset_cfg[i] |= ADS1299_CHnSET_MUX_BIAS_DRN;
                break;      
            default:
                chnset_cfg[i] |= ADS1299_CHnSET_MUX_NORMAL;                
        }
        if(ADS1299_CFG -> channel[i].srb2_enable == ADS1299_SRB2_DISCONNECTED){
            chnset_cfg[i] |= ADS1299_CHnSET_SRB2_DISCONNECTED;                    
        }
        else if(ADS1299_CFG -> channel[i].srb2_enable == ADS1299_SRB2_CONNECTED){
            chnset_cfg[i] |= ADS1299_CHnSET_SRB2_CONNECTED;        
        }
        else{
            chnset_cfg[i] |= ADS1299_CHnSET_SRB2_DISCONNECTED;
        }
    }
    uint8_t chnset_cmd[10] = {
                      ADS1299_WREG(ADS1299_CH1SET_REGISTER), 
                      0x07,
                      chnset_cfg[0],
                      chnset_cfg[1],
                      chnset_cfg[2],
                      chnset_cfg[3],
                      chnset_cfg[4],
                      chnset_cfg[5],
                      chnset_cfg[6],
                      chnset_cfg[7]};
    ADS1299_SEND_COMMAND(chnset_cmd, 10);
}

static void ADS1299_BIAS_SENP_REG_CFG(ADS1299_Config_t *ADS1299_CFG){
    uint8_t bias_senp_cmd[3] = {
                    ADS1299_WREG(ADS1299_BIAS_SENSP_REGISTER),
                    0x00,
                    ADS1299_CFG -> bias_sensp_mask
    };
    ADS1299_SEND_COMMAND(bias_senp_cmd, 3);
}

static void ADS1299_BIAS_SENN_REG_CFG(ADS1299_Config_t *ADS1299_CFG){
    uint8_t bias_senn_cmd[3] = {
                    ADS1299_WREG(ADS1299_BIAS_SENSN_REGISTER),
                    0x00,
                    ADS1299_CFG -> bias_sensn_mask
    };
    ADS1299_SEND_COMMAND(bias_senn_cmd, 3);
}

static void ADS1299_LOFF_SENSP_REG_CFG(ADS1299_Config_t *ADS1299_CFG){
    uint8_t loff_senp_cmd[3] = {
                    ADS1299_WREG(ADS1299_LOFF_SENSP_REGISTER),
                    0x00,
                    ADS1299_CFG -> lead_off_sensp_mask
    };
    ADS1299_SEND_COMMAND(loff_senp_cmd, 3);
}

static void ADS1299_LOFF_SENSN_REG_CFG(ADS1299_Config_t *ADS1299_CFG){
    uint8_t loff_senn_cmd[3] = {
                    ADS1299_WREG(ADS1299_LOFF_SENSN_REGISTER),
                    0x00,
                    ADS1299_CFG -> lead_off_sensn_mask
    };
    ADS1299_SEND_COMMAND(loff_senn_cmd, 3);
}

static void ADS1299_LOFF_FLIP_REG_CFG(ADS1299_Config_t *ADS1299_CFG){
    uint8_t loff_flip_cmd[3] = {
                    ADS1299_WREG(ADS1299_LOFF_FLIP_REGISTER),
                    0x00,
                    ADS1299_CFG -> lead_off_flip_mask
    };
    ADS1299_SEND_COMMAND(loff_flip_cmd, 3);
}

static void ADS1299_MISC1_REG_CFG(ADS1299_Config_t *ADS1299_CFG){
    uint8_t misc1_cfg = 0;
    if(ADS1299_CFG -> srb1_enable == ADS1299_SRB1_DISCONNECTED){
        misc1_cfg = ADS1299_MISC1_SRB1_DISCONNECTED;
    }
    else if(ADS1299_CFG -> srb1_enable == ADS1299_SRB1_CONNECTED){
        misc1_cfg = ADS1299_MISC1_SRB1_CONNECTED;
    }
    else{
        misc1_cfg = ADS1299_MISC1_SRB1_DISCONNECTED;
    }
    uint8_t misc1_cmd[3] = {
                    ADS1299_WREG(ADS1299_MISC1_REGISTER),
                    0x00,
                    misc1_cfg
    };
    ADS1299_SEND_COMMAND(misc1_cmd, 3);
}

static void ADS1299_CONFIG4_REG_CFG(ADS1299_Config_t *ADS1299_CFG){
    uint8_t config4_cfg = 0;
    if(ADS1299_CFG -> single_shot_mode == ADS1299_CONTINUOUS_CONV_MODE){
        config4_cfg = ADS1299_CONFIG4_CONTINUOUS_MODE;
    }
    else if(ADS1299_CFG -> single_shot_mode == ADS1299_SINGLE_SHOT_MODE){
        config4_cfg = ADS1299_CONFIG4_SINGLE_SHOT_MODE;
    }
    else{
        config4_cfg = ADS1299_CONFIG4_CONTINUOUS_MODE;
    }
    if(ADS1299_CFG -> lead_off_comparator_enable == ADS1299_LOFF_COMP_DISABLED){
        config4_cfg |= ADS1299_CONFIG4_LOFF_COMP_DISABLED;
    }
    else if(ADS1299_CFG -> lead_off_comparator_enable == ADS1299_LOFF_COMP_ENABLED){
        config4_cfg |= ADS1299_CONFIG4_LOFF_COMP_ENABLED;
    }
    else{
        config4_cfg |= ADS1299_CONFIG4_LOFF_COMP_DISABLED;
    }
    uint8_t config4_cmd[3] = {
                    ADS1299_WREG(ADS1299_CONFIG4_REGISTER),
                    0x00,
                    config4_cfg
    };
    ADS1299_SEND_COMMAND(config4_cmd, 3);
}

static void ADS1299_DRDY_Callback(EXTERNAL_INT_PIN pin, uintptr_t ctx)
{
    if (ads_frame_busy) { 
        ads_missed++; 
        return; 
    }
    ads_frame_busy = true;
    GPIO_RB15_CS1_Clear();
    if (!SPI1_WriteRead((void *)ads_tx, ADS1299_DATA_FRAME_SIZE, ads_rx, ADS1299_DATA_FRAME_SIZE)) {
        GPIO_RB15_CS1_Set();
        ads_frame_busy = false;
        ads_missed++;
    }
}

static void ADS1299_SPI_Callback(uintptr_t ctx)
{
    if (!ads_streaming){ 
        return;             /* ignore command transfers */
    }
    GPIO_RB15_CS1_Set();

    if ((ads_rx[0] & 0xF0) == 0xC0) {       /* header 1100xxxx */
        uint8_t next = (ring_head + 1) & (ADS1299_RING_FRAMES - 1);
        if (next != ring_tail) {            /* drop frame if full */
            memcpy(ring[ring_head], ads_rx, ADS1299_DATA_FRAME_SIZE);
            ring_head = next;
        } 
        else {
            ads_missed++;
        }
    }
    else {
        ads_sync_err++;
    }
    ads_frame_busy = false;
}

bool ADS1299_GetFrame(uint8_t *out)
{
    if (ring_tail == ring_head){
        return false;
    }
    memcpy(out, ring[ring_tail], ADS1299_DATA_FRAME_SIZE);
    ring_tail = (ring_tail + 1) & (ADS1299_RING_FRAMES - 1);
    return true;
}