/* 
 * File:   Application.h
 * Author: Moata
 *
 * Created on September 14, 2026, 1:25 PM
 */

#ifndef APPLICATION_H
#define	APPLICATION_H

#include "pic32m_builtins.h"
#include "device.h"
#include "HAL_LAYER/ADS1299/HAL_ADS1299.h"


ADS1299_Config_t ADS1299 = {
    .data_rate = OUT_DATA_RATE_250SPS,
    .daisy_cfg = ADS1299_CONFIG1_DAISY_CHAIN_MODE,
    .clock_output_enable = ADS1299_CONFIG1_CLK_OUTPUT_DISABLED,
    
    .test_signal_source = ADS1299_CONFIG2_CAL_EXT,
    .test_signal_amplitude = ADS1299_CONFIG2_CAL_AMP_1X,
    .test_signal_frequency   = ADS1299_CONFIG2_CAL_FREQ_FCLK_DIV_2_21,
    
    .reference_buffer_enable = ADS1299_CONFIG3_REFBUF_ENABLED,
    .bias_measure_enable     = ADS1299_CONFIG3_BIAS_MEAS_DISABLED,
    .bias_reference_internal = ADS1299_CONFIG3_BIASREF_INTERNAL,
    .bias_buffer_enable      = ADS1299_CONFIG3_BIAS_BUFFER_ENABLED,
    .bias_sense_enable       = ADS1299_CONFIG3_BIAS_SENSE_DISABLED,
    
    .lead_off_threshold      = ADS1299_LOFF_COMP_TH_95_5,
    .lead_off_current        = ADS1299_LOFF_CURRENT_6_NA,
    .lead_off_frequency      = ADS1299_LOFF_FREQ_DC,
    
    .channel[0].power_down  = ADS1299_POWER_NORMAL,
    .channel[0].gain        = ADS1299_GAIN_24,
    .channel[0].input_mux   = ADS1299_MUX_NORMAL,
    .channel[0].srb2_enable = ADS1299_SRB2_DISCONNECTED,
    
    .channel[1].power_down  = ADS1299_POWER_NORMAL,
    .channel[1].gain        = ADS1299_GAIN_24,
    .channel[1].input_mux   = ADS1299_MUX_NORMAL,
    .channel[1].srb2_enable = ADS1299_SRB2_DISCONNECTED,
    
    .channel[2].power_down  = ADS1299_POWER_NORMAL,
    .channel[2].gain        = ADS1299_GAIN_24,
    .channel[2].input_mux   = ADS1299_MUX_NORMAL,
    .channel[2].srb2_enable = ADS1299_SRB2_DISCONNECTED,
    
    .channel[3].power_down  = ADS1299_POWER_NORMAL,
    .channel[3].gain        = ADS1299_GAIN_24,
    .channel[3].input_mux   = ADS1299_MUX_NORMAL,
    .channel[3].srb2_enable = ADS1299_SRB2_DISCONNECTED,
    
    .channel[4].power_down  = ADS1299_POWER_NORMAL,
    .channel[4].gain        = ADS1299_GAIN_24,
    .channel[4].input_mux   = ADS1299_MUX_NORMAL,
    .channel[4].srb2_enable = ADS1299_SRB2_DISCONNECTED,
    
    .channel[5].power_down  = ADS1299_POWER_NORMAL,
    .channel[5].gain        = ADS1299_GAIN_24,
    .channel[5].input_mux   = ADS1299_MUX_NORMAL,
    .channel[5].srb2_enable = ADS1299_SRB2_DISCONNECTED,
    
    .channel[6].power_down  = ADS1299_POWER_NORMAL,
    .channel[6].gain        = ADS1299_GAIN_24,
    .channel[6].input_mux   = ADS1299_MUX_NORMAL,
    .channel[6].srb2_enable = ADS1299_SRB2_DISCONNECTED,
    
    .channel[7].power_down  = ADS1299_POWER_NORMAL,
    .channel[7].gain        = ADS1299_GAIN_24,
    .channel[7].input_mux   = ADS1299_MUX_NORMAL,
    .channel[7].srb2_enable = ADS1299_SRB2_DISCONNECTED,
    
    .bias_sensp_mask         = ADS1299_BIAS_SENSP_ALL_ENABLED,
    .bias_sensn_mask         = ADS1299_BIAS_SENSN_ALL_DISABLED,
    
    .lead_off_sensp_mask     = 0x00,
    .lead_off_sensn_mask     = 0x00,
    .lead_off_flip_mask      = 0x00,
    
    .gpio_direction          = 0x0F,
    .gpio_output_data        = 0x00,
    
    .srb1_enable             = ADS1299_SRB1_CONNECTED,
    
    .single_shot_mode           = ADS1299_CONTINUOUS_CONV_MODE,
    .lead_off_comparator_enable = ADS1299_LOFF_COMP_DISABLED,
};







#endif	/* APPLICATION_H */

