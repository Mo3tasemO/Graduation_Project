/* 
 * File:   HAL_ADS1299.c
 * Author: Moata
 *
 * Created on November 29, 2026, 12:08 AM
 */


#include "HAL_ADS1299.h"

ADS1299_STATUS_T ADS1299_INIT(ADS1299_Config_t *ADS1299_CFG){
    ADS1299_STATUS_T ret = ADS1299_OK;
    if(NULL == ADS1299_CFG){
        ret = ADS1299_NOK;
    }
    
    
    ret = ADS1299_OK;
    return ret;
}
ADS1299_STATUS_T ADS1299_DEINIT(ADS1299_Config_t *ADS1299_CFG){
    ADS1299_STATUS_T ret = ADS1299_OK;
    if(NULL == ADS1299_CFG){
        ret = ADS1299_NOK;
    }
    
    
    ret = ADS1299_OK;
    return ret;
}
ADS1299_STATUS_T ADS1299_START_CONV(ADS1299_Config_t *ADS1299_CFG){
    ADS1299_STATUS_T ret = ADS1299_OK;
    if(NULL == ADS1299_CFG){
        ret = ADS1299_NOK;
    }
    
    
    ret = ADS1299_OK;
    return ret;
}
ADS1299_STATUS_T ADS1299_SEND_COMMAND(ADS1299_Config_t *ADS1299_CFG, uint8_t command){
    ADS1299_STATUS_T ret = ADS1299_OK;
    if(NULL == ADS1299_CFG){
        ret = ADS1299_NOK;
    }
    
    
    ret = ADS1299_OK;
    return ret;
}
ADS1299_STATUS_T ADS1299_WRITE_REGISTER_COMMAND(ADS1299_Config_t *ADS1299_CFG, uint8_t reg_address, uint8_t command){
    ADS1299_STATUS_T ret = ADS1299_OK;
    if(NULL == ADS1299_CFG){
        ret = ADS1299_NOK;
    }
    
    
    ret = ADS1299_OK;
    return ret;
}
ADS1299_STATUS_T ADS1299_READ_COMMAND(ADS1299_Config_t *ADS1299_CFG, uint8_t reg_address, uint8_t *ret_command){
    ADS1299_STATUS_T ret = ADS1299_OK;
    if((NULL == ADS1299_CFG) || (NULL == ret_command)){
        ret = ADS1299_NOK;
    }
    
    
    ret = ADS1299_OK;
    return ret;
}
ADS1299_STATUS_T ADS1299_READ_DATA(ADS1299_Config_t *ADS1299_CFG, uint8_t *ret_data, size_t len){
    ADS1299_STATUS_T ret = ADS1299_OK;
    if((NULL == ADS1299_CFG) || (NULL == ADS1299_CFG)){
        ret = ADS1299_NOK;
    }
    
    
    ret = ADS1299_OK;
    return ret;
}
ADS1299_STATUS_T ADS1299_STOP_CONV(ADS1299_Config_t *ADS1299_CFG){
    ADS1299_STATUS_T ret = ADS1299_OK;
    if(NULL == ADS1299_CFG){
        ret = ADS1299_NOK;
    }
    
    
    ret = ADS1299_OK;
    return ret;
}
ADS1299_STATUS_T ADS1299_RESET_CHIP(ADS1299_Config_t *ADS1299_CFG){
    ADS1299_STATUS_T ret = ADS1299_OK;
    if(NULL == ADS1299_CFG){
        ret = ADS1299_NOK;
    }
    
    
    ret = ADS1299_OK;
    return ret;
}
bool ADS1299_CONV_STATUS(ADS1299_Config_t *ADS1299_CFG){
    ADS1299_STATUS_T ret = ADS1299_OK;
    if(NULL == ADS1299_CFG){
        ret = ADS1299_NOK;
    }
    
    
    ret = ADS1299_OK;
    return ret;
}



