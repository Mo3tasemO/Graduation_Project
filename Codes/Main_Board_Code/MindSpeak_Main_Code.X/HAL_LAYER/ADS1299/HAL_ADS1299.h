/* 
 * File:   HAL_ADS1299.h
 * Author: Moata
 *
 * Created on November 29, 2026, 12:08 AM
 */

#ifndef HAL_ADS1299_H
#define	HAL_ADS1299_H

/* Section : Includes */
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

/* Section: Macro Functions Declarations */
/* Section: Data Type Declarations */


/* Section: Function Declarations */
void ADS1299_INIT(void);    // INIT ADC CHIP
void ADS1299_DEINIT(void);  // When PWDN is pulled low, all on-chip circuitry is powered down
void ADS1299_START_CONV(void);
void ADS1299_SEND_COMMAND(uint8_t command); // System/Data Read Commands
void ADS1299_WRITE_REGISTER_COMMAND(uint8_t reg_address, uint8_t command); // WREG
void ADS1299_READ_COMMAND(uint8_t reg_address, uint8_t *ret_command); // RREG
void ADS1299_READ_DATA(uint8_t *ret_data[]);  // ADC returns 27 Bytes Of data
void ADS1299_STOP_CONV(void);
void ADS1299_RESET_CHIP(void);
uint8_t ADS1299_CONV_STATUS(void); // DRDY is an output signal which transitions from high to low indicating new conversion data are ready
#endif	/* HAL_ADS1299_H */

