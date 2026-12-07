/* 
 * File:   HAL_ADS1299.h
 * Author: Moata
 *
 * Created on November 29, 2026, 12:08 AM
 */

#ifndef HAL_ADS1299_H
#define	HAL_ADS1299_H

/* Section : Includes */
#include <stdbool.h>
#include <stdint.h>
#include "HAL_ADS1299_CFG.h"
#include "config/default/peripheral/gpio/plib_gpio.h"
#include "config/default/peripheral/spi/spi_master/plib_spi1_master.h"
/* Section: Macro Declarations */

// ADS1299 REGISTERS
#define ADS1299_ID_REGISTER                  0x00   // Read Only Register
#define ADS1299_CONFIG1_REGISTER             0x01
#define ADS1299_CONFIG2_REGISTER             0x02
#define ADS1299_CONFIG3_REGISTER             0x03
#define ADS1299_LOFF_REGISTER                0x04
#define ADS1299_CH1SET_REGISTER              0x05
#define ADS1299_CH2SET_REGISTER              0x06
#define ADS1299_CH3SET_REGISTER              0x07
#define ADS1299_CH4SET_REGISTER              0x08
#define ADS1299_CH5SET_REGISTER              0x09
#define ADS1299_CH6SET_REGISTER              0x0A
#define ADS1299_CH7SET_REGISTER              0x0B
#define ADS1299_CH8SET_REGISTER              0x0C
#define ADS1299_BIAS_SENSP_REGISTER          0x0D
#define ADS1299_BIAS_SENSN_REGISTER          0x0E
#define ADS1299_LOFF_SENSP_REGISTER          0x0F
#define ADS1299_LOFF_SENSN_REGISTER          0x10
#define ADS1299_LOFF_FLIP_REGISTER           0x11
#define ADS1299_LOFF_STATP_REGISTER          0x12
#define ADS1299_LOFF_STATN_REGISTER          0x13
#define ADS1299_GPIO_REGISTER                0x14
#define ADS1299_MISC1_REGISTER               0x15
#define ADS1299_MISC2_REGISTER               0x16
#define ADS1299_CONFIG4_REGISTER             0x17

// ADS1299 SPI Command Definitions
// 1- System Commands
#define ADS1299_SEND_COMMAND_WAKEUP     0x02
#define ADS1299_SEND_COMMAND_STANDBY    0x04
#define ADS1299_SEND_COMMAND_RESET      0x06
#define ADS1299_SEND_COMMAND_START      0x08
#define ADS1299_SEND_COMMAND_STOP       0x0A
// 2- Data Read Commands
#define ADS1299_SEND_COMMAND_RDATAC     0x10
#define ADS1299_SEND_COMMAND_SDATAC     0x11
#define ADS1299_SEND_COMMAND_RDATA      0x12
// 3- Register Read Commands
#define ADS1299_RREG(st_add)            (0x20 | st_add)
#define ADS1299_WREG(st_add)            (0x40 | st_add)
/*-------------------------------------------------------------------------------------------------------------------*/
// Configuration Register 1
// Daisy-chain mode
#define ADS1299_CONFIG1_DAISY_CHAIN_MODE       0x00
#define ADS1299_CONFIG1_MULTIPLE_READBACK_MODE 0x40

// Internal clock output disabled
#define ADS1299_CONFIG1_CLK_OUTPUT_DISABLED    0x00
// Internal clock output enabled
#define ADS1299_CONFIG1_CLK_OUTPUT_ENABLED     0x20

// Output data rate: 16 kSPS
#define ADS1299_CONFIG1_DR_16000_SPS            0x00
// Output data rate: 8 kSPS
#define ADS1299_CONFIG1_DR_8000_SPS             0x01
// Output data rate: 4 kSPS
#define ADS1299_CONFIG1_DR_4000_SPS             0x02
// Output data rate: 2 kSPS
#define ADS1299_CONFIG1_DR_2000_SPS             0x03
// Output data rate: 1 kSPS
#define ADS1299_CONFIG1_DR_1000_SPS             0x04
// Output data rate: 500 SPS
#define ADS1299_CONFIG1_DR_500_SPS              0x05
// Output data rate: 250 SPS
#define ADS1299_CONFIG1_DR_250_SPS              0x06

// Reserved bits: write 1 to bit 7 and bit 4, 0 to bit 3
#define ADS1299_CONFIG1_RESERVED_BITS           0x90
/*-------------------------------------------------------------------------------------------------------------------*/
//Configuration Register 2
#define ADS1299_CONFIG2_RESERVED_BITS            0xC0
// Selects the test signal source
#define ADS1299_CONFIG2_CAL_EXT                  0x00
#define ADS1299_CONFIG2_CAL_INT                  0x10

// Selects the test signal amplitude
#define ADS1299_CONFIG2_CAL_AMP_1X               0x00
#define ADS1299_CONFIG2_CAL_AMP_2X               0x04

// Selects the test signal frequency
#define ADS1299_CONFIG2_CAL_FREQ_FCLK_DIV_2_21   0x00
#define ADS1299_CONFIG2_CAL_FREQ_FCLK_DIV_2_20   0x01
#define ADS1299_CONFIG2_CAL_FREQ_RESERVED        0x02
#define ADS1299_CONFIG2_CAL_FREQ_DC              0x03
/*-------------------------------------------------------------------------------------------------------------------*/
//Configuration Register 3
// Internal reference buffer powered down
#define ADS1299_CONFIG3_REFBUF_DISABLED         0x00
// Internal reference buffer enabled
#define ADS1299_CONFIG3_REFBUF_ENABLED          0x80

// BIAS measurement disabled
#define ADS1299_CONFIG3_BIAS_MEAS_DISABLED      0x00
// BIAS measurement enabled
#define ADS1299_CONFIG3_BIAS_MEAS_ENABLED       0x10

// External BIASREF signal
#define ADS1299_CONFIG3_BIASREF_EXTERNAL        0x00
// Internal BIASREF = (AVDD + AVSS) / 2
#define ADS1299_CONFIG3_BIASREF_INTERNAL        0x08

// BIAS buffer powered down
#define ADS1299_CONFIG3_BIAS_BUFFER_DISABLED    0x00
// BIAS buffer enabled
#define ADS1299_CONFIG3_BIAS_BUFFER_ENABLED     0x04

// BIAS sense disabled
#define ADS1299_CONFIG3_BIAS_SENSE_DISABLED     0x00
// BIAS sense enabled
#define ADS1299_CONFIG3_BIAS_SENSE_ENABLED      0x02

// Reserved bits: always write 11 to bits 6:5
#define ADS1299_CONFIG3_RESERVED_BITS           0x60

// BIAS lead-off status (read-only)
#define ADS1299_CONFIG3_BIAS_CONNECTED          0x00
#define ADS1299_CONFIG3_BIAS_DISCONNECTED       0x01
/*-------------------------------------------------------------------------------------------------------------------*/
//Lead-Off Control Register
// Comparator threshold: positive 95%, negative 5%
#define ADS1299_LOFF_COMP_TH_95_5               0x00
// Comparator threshold: positive 92.5%, negative 7.5%
#define ADS1299_LOFF_COMP_TH_92_5_7_5           0x20
// Comparator threshold: positive 90%, negative 10%
#define ADS1299_LOFF_COMP_TH_90_10              0x40
// Comparator threshold: positive 87.5%, negative 12.5%
#define ADS1299_LOFF_COMP_TH_87_5_12_5          0x60
// Comparator threshold: positive 85%, negative 15%
#define ADS1299_LOFF_COMP_TH_85_15              0x80
// Comparator threshold: positive 80%, negative 20%
#define ADS1299_LOFF_COMP_TH_80_20              0xA0
// Comparator threshold: positive 75%, negative 25%
#define ADS1299_LOFF_COMP_TH_75_25              0xC0
// Comparator threshold: positive 70%, negative 30%
#define ADS1299_LOFF_COMP_TH_70_30              0xE0

// Lead-off current: 6 nA
#define ADS1299_LOFF_CURRENT_6_NA               0x00
// Lead-off current: 24 nA
#define ADS1299_LOFF_CURRENT_24_NA              0x04
// Lead-off current: 6 uA
#define ADS1299_LOFF_CURRENT_6_UA               0x08
// Lead-off current: 24 uA
#define ADS1299_LOFF_CURRENT_24_UA              0x0C

// DC lead-off detection
#define ADS1299_LOFF_FREQ_DC                    0x00

// AC lead-off detection: 7.8 Hz
#define ADS1299_LOFF_FREQ_7_8_HZ                0x01
// AC lead-off detection: 31.2 Hz
#define ADS1299_LOFF_FREQ_31_2_HZ               0x02
// AC lead-off detection: fDR / 4
#define ADS1299_LOFF_FREQ_FDR_DIV_4             0x03
/*-------------------------------------------------------------------------------------------------------------------*/
//Individual Channel Settings
// Channel normal operation
#define ADS1299_CHnSET_POWER_NORMAL             0x00
// Channel power-down
#define ADS1299_CHnSET_POWER_DOWN               0x80

// PGA gain = 1
#define ADS1299_CHnSET_GAIN_1                   0x00
// PGA gain = 2
#define ADS1299_CHnSET_GAIN_2                   0x10
// PGA gain = 4
#define ADS1299_CHnSET_GAIN_4                   0x20
// PGA gain = 6
#define ADS1299_CHnSET_GAIN_6                   0x30
// PGA gain = 8
#define ADS1299_CHnSET_GAIN_8                   0x40
// PGA gain = 12
#define ADS1299_CHnSET_GAIN_12                  0x50
// PGA gain = 24
#define ADS1299_CHnSET_GAIN_24                  0x60

// SRB2 disconnected
#define ADS1299_CHnSET_SRB2_DISCONNECTED        0x00
// SRB2 connected
#define ADS1299_CHnSET_SRB2_CONNECTED           0x08

// Normal electrode input
#define ADS1299_CHnSET_MUX_NORMAL               0x00
// Input shorted
#define ADS1299_CHnSET_MUX_SHORTED              0x01
// BIAS measurement
#define ADS1299_CHnSET_MUX_BIAS_MEASUREMENT     0x02
// MVDD supply measurement
#define ADS1299_CHnSET_MUX_MVDD                 0x03
// Temperature sensor
#define ADS1299_CHnSET_MUX_TEMPERATURE          0x04
// Internal test signal
#define ADS1299_CHnSET_MUX_TEST_SIGNAL           0x05
// BIAS_DRP
#define ADS1299_CHnSET_MUX_BIAS_DRP             0x06
// BIAS_DRN
#define ADS1299_CHnSET_MUX_BIAS_DRN             0x07
/*-------------------------------------------------------------------------------------------------------------------*/
// Bias Drive Positive Derivation Register
// BIAS positive input channel selection
#define ADS1299_BIAS_SENSP_CH1                  0x01
#define ADS1299_BIAS_SENSP_CH2                  0x02
#define ADS1299_BIAS_SENSP_CH3                  0x04
#define ADS1299_BIAS_SENSP_CH4                  0x08
#define ADS1299_BIAS_SENSP_CH5                  0x10
#define ADS1299_BIAS_SENSP_CH6                  0x20
#define ADS1299_BIAS_SENSP_CH7                  0x40
#define ADS1299_BIAS_SENSP_CH8                  0x80
#define ADS1299_BIAS_SENSP_ALL_DISABLED          0x00
#define ADS1299_BIAS_SENSP_ALL_ENABLED           0xFF
/*-------------------------------------------------------------------------------------------------------------------*/
//Bias Drive Negative Derivation Register
// BIAS negative input channel selection
#define ADS1299_BIAS_SENSN_CH1                  0x01
#define ADS1299_BIAS_SENSN_CH2                  0x02
#define ADS1299_BIAS_SENSN_CH3                  0x04
#define ADS1299_BIAS_SENSN_CH4                  0x08
#define ADS1299_BIAS_SENSN_CH5                  0x10
#define ADS1299_BIAS_SENSN_CH6                  0x20
#define ADS1299_BIAS_SENSN_CH7                  0x40
#define ADS1299_BIAS_SENSN_CH8                  0x80
#define ADS1299_BIAS_SENSN_ALL_DISABLED          0x00
#define ADS1299_BIAS_SENSN_ALL_ENABLED           0xFF
/*-------------------------------------------------------------------------------------------------------------------*/
//Positive Signal Lead-Off Detection Register
// Positive input lead-off detection
#define ADS1299_LOFF_SENSP_CH1                  0x01
#define ADS1299_LOFF_SENSP_CH2                  0x02
#define ADS1299_LOFF_SENSP_CH3                  0x04
#define ADS1299_LOFF_SENSP_CH4                  0x08
#define ADS1299_LOFF_SENSP_CH5                  0x10
#define ADS1299_LOFF_SENSP_CH6                  0x20
#define ADS1299_LOFF_SENSP_CH7                  0x40
#define ADS1299_LOFF_SENSP_CH8                  0x80
/*-------------------------------------------------------------------------------------------------------------------*/
//Negative Signal Lead-Off Detection Register
// Negative input lead-off detection
#define ADS1299_LOFF_SENSN_CH1                  0x01
#define ADS1299_LOFF_SENSN_CH2                  0x02
#define ADS1299_LOFF_SENSN_CH3                  0x04
#define ADS1299_LOFF_SENSN_CH4                  0x08
#define ADS1299_LOFF_SENSN_CH5                  0x10
#define ADS1299_LOFF_SENSN_CH6                  0x20
#define ADS1299_LOFF_SENSN_CH7                  0x40
#define ADS1299_LOFF_SENSN_CH8                  0x80
/*-------------------------------------------------------------------------------------------------------------------*/
//Lead-Off Flip Register
// Lead-off polarity: flipped
#define ADS1299_LOFF_FLIP_CH1                   0x01
#define ADS1299_LOFF_FLIP_CH2                   0x02
#define ADS1299_LOFF_FLIP_CH3                   0x04
#define ADS1299_LOFF_FLIP_CH4                   0x08
#define ADS1299_LOFF_FLIP_CH5                   0x10
#define ADS1299_LOFF_FLIP_CH6                   0x20
#define ADS1299_LOFF_FLIP_CH7                   0x40
#define ADS1299_LOFF_FLIP_CH8                   0x80
/*-------------------------------------------------------------------------------------------------------------------*/
//Lead-Off Positive Signal Status Register 
// Positive electrode lead-off status   (READ ONLY)
#define ADS1299_LOFF_STATP_CH1                  0x01
#define ADS1299_LOFF_STATP_CH2                  0x02
#define ADS1299_LOFF_STATP_CH3                  0x04
#define ADS1299_LOFF_STATP_CH4                  0x08
#define ADS1299_LOFF_STATP_CH5                  0x10
#define ADS1299_LOFF_STATP_CH6                  0x20
#define ADS1299_LOFF_STATP_CH7                  0x40
#define ADS1299_LOFF_STATP_CH8                  0x80
/*-------------------------------------------------------------------------------------------------------------------*/
// Lead-Off Negative Signal Status Register
// Negative electrode lead-off status   (READ ONLY)
#define ADS1299_LOFF_STATN_CH1                  0x01
#define ADS1299_LOFF_STATN_CH2                  0x02
#define ADS1299_LOFF_STATN_CH3                  0x04
#define ADS1299_LOFF_STATN_CH4                  0x08
#define ADS1299_LOFF_STATN_CH5                  0x10
#define ADS1299_LOFF_STATN_CH6                  0x20
#define ADS1299_LOFF_STATN_CH7                  0x40
#define ADS1299_LOFF_STATN_CH8                  0x80
/*-------------------------------------------------------------------------------------------------------------------*/
// General-Purpose I/O Register
// GPIO data bits: GPIOD[4:1]
#define ADS1299_GPIO_DATA_GPIO1                0x10
#define ADS1299_GPIO_DATA_GPIO2                0x20
#define ADS1299_GPIO_DATA_GPIO3                0x40
#define ADS1299_GPIO_DATA_GPIO4                0x80

// GPIO configured as output
#define ADS1299_GPIO_OUTPUT_GPIO1              0x00
#define ADS1299_GPIO_OUTPUT_GPIO2              0x00
#define ADS1299_GPIO_OUTPUT_GPIO3              0x00
#define ADS1299_GPIO_OUTPUT_GPIO4              0x00

// GPIO configured as input
#define ADS1299_GPIO_INPUT_GPIO1               0x01
#define ADS1299_GPIO_INPUT_GPIO2               0x02
#define ADS1299_GPIO_INPUT_GPIO3               0x04
#define ADS1299_GPIO_INPUT_GPIO4               0x08
/*-------------------------------------------------------------------------------------------------------------------*/
//Miscellaneous 1 Register
// SRB1 disconnected from channel inverting inputs
#define ADS1299_MISC1_SRB1_DISCONNECTED        0x00
// SRB1 connected to all channel inverting inputs
#define ADS1299_MISC1_SRB1_CONNECTED           0x20
/*-------------------------------------------------------------------------------------------------------------------*/
//Miscellaneous 2 Register
// MISC2 is reserved for future use
#define ADS1299_MISC2_RESERVED                 0x00
/*-------------------------------------------------------------------------------------------------------------------*/
//Configuration Register 4
// Continuous conversion mode
#define ADS1299_CONFIG4_CONTINUOUS_MODE         0x00
// Single-shot conversion mode
#define ADS1299_CONFIG4_SINGLE_SHOT_MODE        0x08

// Lead-off comparators disabled
#define ADS1299_CONFIG4_LOFF_COMP_DISABLED     0x00
// Lead-off comparators enabled
#define ADS1299_CONFIG4_LOFF_COMP_ENABLED      0x02
/*-------------------------------------------------------------------------------------------------------------------*/




/* Section: Macro Functions Declarations */

#define ADS1299_CONFIG1_VALUE(DAISY_CFG, CLK_CFG, DR_CFG) \
    ((DAISY_CFG) | (CLK_CFG) | (DR_CFG) | \
     ADS1299_CONFIG1_RESERVED_BITS)

#define ADS1299_CONFIG2_VALUE(INT_CAL_CFG, CAL_AMP_CFG, CAL_FREQ_CFG) \
    ((INT_CAL_CFG) | (CAL_AMP_CFG) | (CAL_FREQ_CFG) | \
     ADS1299_CONFIG2_RESERVED_BITS)

#define ADS1299_CONFIG3_VALUE(REFBUF_CFG, BIAS_MEAS_CFG, BIASREF_INIT_CFG,  \
                                BIAS_BUF_CFG, BIAS_SEN_CFG)                 \
    ((REFBUF_CFG)       |                                                   \
     (BIAS_MEAS_CFG)    |                                                   \
     (BIASREF_INIT_CFG) |                                                   \
     (BIAS_BUF_CFG)     |                                                   \
     (BIAS_SEN_CFG)     |                                                   \
     ADS1299_CONFIG3_RESERVED_BITS)

/* Section: Data Type Declarations */

#define ADS1299_CONFIG3_INIT      ADS1299_CONFIG3_VALUE(ADS1299_CONFIG3_REFBUF_DISABLED,    \
                                                        ADS1299_CONFIG3_BIAS_MEAS_ENABLED,  \
                                                        ADS1299_CONFIG3_BIASREF_INTERNAL,   \
                                                        ADS1299_CONFIG3_BIAS_BUFFER_ENABLED,\
                                                        ADS1299_CONFIG3_BIAS_SENSE_DISABLED)


typedef enum { ADS1299_OK = 0,
               ADS1299_NOK,
               ADS1299_ERR_SPI, 
               ADS1299_ERR_ID,
               ADS1299_ERR_CFG, 
               ADS1299_ERR_TIMEOUT 
}ADS1299_STATUS_T;

// Output data rate These bits determine the output data rate of the device. fMOD = fCLK / 2
typedef enum {
    OUT_DATA_RATE_16KSPS = 0,
    OUT_DATA_RATE_8KSPS,
    OUT_DATA_RATE_4KSPS,
    OUT_DATA_RATE_2KSPS,
    OUT_DATA_RATE_1KSPS,
    OUT_DATA_RATE_500SPS,
    OUT_DATA_RATE_250SPS,
}CONFIG1_REG_DR_CFG_T;

typedef enum {
    ADS1299_GAIN_1 = 0,
    ADS1299_GAIN_2,
    ADS1299_GAIN_4,
    ADS1299_GAIN_6,
    ADS1299_GAIN_8,
    ADS1299_GAIN_12,
    ADS1299_GAIN_24,
}CHnSET_REG_GAIN_CFG_T;

typedef enum {
    ADS1299_MUX_NORMAL = 0,
    ADS1299_MUX_SHORTED,
    ADS1299_MUX_BIAS_MEASUREMENT,
    ADS1299_MUX_MVDD,
    ADS1299_MUX_TEMPERATURE,
    ADS1299_MUX_TEST_SIGNAL,
    ADS1299_MUX_BIAS_DRP,
    ADS1299_MUX_BIAS_DRN
}CHnSET_REG_MUX_CFG_T;

typedef enum {
    ADS1299_POWER_NORMAL = 0,
    ADS1299_POWER_DOWN,
}CHnSET_REG_PD_CFG_T;

typedef enum {
    ADS1299_SRB2_DISCONNECTED = 0,
    ADS1299_SRB2_CONNECTED,
}CHnSET_REG_SRB2_CFG_T;

typedef struct
{
    /* CONFIG1 */
    uint8_t data_rate;
    uint8_t daisy_cfg;
    uint8_t clock_output_enable;
    /* CONFIG2 */
    uint8_t test_signal_source;
    uint8_t test_signal_amplitude;
    uint8_t test_signal_frequency;
    /* CONFIG3 */
    uint8_t reference_buffer_enable;
    uint8_t bias_measure_enable;
    uint8_t bias_reference_internal;
    uint8_t bias_buffer_enable;
    uint8_t bias_sense_enable;
    /* LOFF */
    uint8_t lead_off_threshold;
    uint8_t lead_off_current;
    uint8_t lead_off_frequency;
    /* Channel configuration: CH1SET to CH8SET */
    struct
    {
        uint8_t gain : 3;
        uint8_t input_mux : 3;
        uint8_t power_down : 1;
        uint8_t srb2_enable : 1;
    } channel[8];
    /* BIAS configuration */
    uint8_t bias_sensp_mask;
    uint8_t bias_sensn_mask;
    /* Lead-off channel selection */
    uint8_t lead_off_sensp_mask;
    uint8_t lead_off_sensn_mask;
    uint8_t lead_off_flip_mask;
    /* GPIO */
    uint8_t gpio_direction;
    uint8_t gpio_output_data;
    /* MISC1 */
    uint8_t srb1_enable;
    /* CONFIG4 */
    uint8_t single_shot_mode;
    uint8_t lead_off_comparator_enable;
} ADS1299_Config_t;




/* Section: Function Declarations */
ADS1299_STATUS_T ADS1299_INIT(ADS1299_Config_t *ADS1299_CFG);    // INIT ADC CHIP
ADS1299_STATUS_T ADS1299_START_CONV(ADS1299_Config_t *ADS1299_CFG);
ADS1299_STATUS_T ADS1299_SEND_COMMAND(const uint8_t *buf, uint32_t len); // System/Data Read Commands
ADS1299_STATUS_T ADS1299_READ_REG_DATA(uint8_t reg_address, uint8_t *ret_data); // RREG
ADS1299_STATUS_T ADS1299_READ_DATA(uint8_t reg_address, uint8_t *ret_data, size_t len);  // ADC returns 27 Bytes Of data
ADS1299_STATUS_T ADS1299_STOP_CONV(ADS1299_Config_t *ADS1299_CFG);
void ADS1299_RESET_CHIP(void);
bool ADS1299_CONV_STATUS(ADS1299_Config_t *ADS1299_CFG); // DRDY is an output signal which transitions from high to low indicating new conversion data are ready
#endif	/* HAL_ADS1299_H */

