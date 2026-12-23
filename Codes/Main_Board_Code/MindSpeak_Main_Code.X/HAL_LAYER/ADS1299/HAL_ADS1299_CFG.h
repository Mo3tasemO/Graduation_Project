/* 
 * File:   HAL_ADS1299_CFG.h
 * Author: Moata
 *
 * Created on November 29, 2026, 12:08 AM
 */

#ifndef HAL_ADS1299_CFG_H
#define	HAL_ADS1299_CFG_H

#include "config/default/peripheral/coretimer/plib_coretimer.h"
#include "string.h"
#define ADS1299_INTERNAL_OSCILLATOR_FREQ    2048000U


#define ADS1299_DATA_FRAME_SIZE    27U
#define ADS1299_RING_FRAMES 16          /* power of 2 */


#define ADS1299_SETTLING_TIME_250SPS_TCLK    32777U
#define ADS1299_SETTLING_TIME_500SPS_TCLK    16393U
#define ADS1299_SETTLING_TIME_1KSPS_TCLK     8201U
#define ADS1299_SETTLING_TIME_2KSPS_TCLK     4105U
#define ADS1299_SETTLING_TIME_4KSPS_TCLK     2057U
#define ADS1299_SETTLING_TIME_8KSPS_TCLK     1033U
#define ADS1299_SETTLING_TIME_16KSPS_TCLK    521U


#define delay_us(dl_us)     (CORETIMER_DelayUs(dl_us))
#define delay_ms(dl_ms)     (CORETIMER_DelayMs(dl_ms))


#endif	/* HAL_ADS1299_CFG_H */

