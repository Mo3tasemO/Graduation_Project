/* 
 * File:   HAL_ADS1299_CFG.h
 * Author: Moata
 *
 * Created on November 29, 2026, 12:08 AM
 */

#ifndef HAL_ADS1299_CFG_H
#define	HAL_ADS1299_CFG_H

#include "config/default/peripheral/coretimer/plib_coretimer.h"

#define ADS1299_INTERNAL_OSCILLATOR_FREQ    2048000U
#define delay_us(dl_us)     (CORETIMER_DelayUs(dl_us))
#define delay_ms(dl_ms)     (CORETIMER_DelayMs(dl_ms))


#endif	/* HAL_ADS1299_CFG_H */

