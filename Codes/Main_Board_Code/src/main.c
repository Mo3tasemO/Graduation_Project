/*******************************************************************************
  Main Source File

  Company:
    Microchip Technology Inc.

  File Name:
    main.c

  Summary:
    This file contains the "main" function for a project.

  Description:
    This file contains the "main" function for a project.  The
    "main" function calls the "SYS_Initialize" function to initialize the state
    machines of all modules in the system
 *******************************************************************************/

// *****************************************************************************
// *****************************************************************************
// Section: Included Files
// *****************************************************************************
// *****************************************************************************

#include <stddef.h>                     // Defines NULL
#include <stdbool.h>                    // Defines true
#include <stdlib.h>                     // Defines EXIT_FAILURE
#include "definitions.h"                // SYS function prototypes
#include "../MindSpeak_Main_Code.X/Application.h"

// *****************************************************************************
// *****************************************************************************
// Section: Main Entry Point
// *****************************************************************************
// *****************************************************************************


ADS1299_Config_t ADS1299 = {
    .data_rate = OUT_DATA_RATE_500SPS,
    .daisy_cfg = ADS1299_CONFIG1_DAISY_CHAIN_MODE,
    .clock_output_enable = ADS1299_CONFIG1_CLK_OUTPUT_DISABLED,
    .test_signal_source = ADS1299_CONFIG2_CAL_INT,
    .test_signal_amplitude = ADS1299_CONFIG2_CAL_AMP_1X,
    
};







int main ( void )
{
    /* Initialize all modules */
    SYS_Initialize ( NULL );

    while ( true )
    {
        /* Maintain state machines of all polled MPLAB Harmony modules. */
        SYS_Tasks ( );
        
    }

    /* Execution should not come here during normal operation */

    return ( EXIT_FAILURE );
}


/*******************************************************************************
 End of File
*/

