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


int main ( void )
{
    uint8_t frame[27];
    uint8_t pkt[27];
    static uint8_t cnt;
    /* Initialize all modules */
    SYS_Initialize ( NULL );

    /* Retry until the ADS1299 answers with the right ID (e.g. supplies still settling) */
    while (ADS1299_INIT(&ADS1299) != ADS1299_OK) {
        delay_ms(100);
    }
    ADS1299_START_CONV(&ADS1299);          /* RDATAC + START, enables the DRDY interrupt */

    while ( true )
    {
        /* Maintain state machines of all polled MPLAB Harmony modules. */
        SYS_Tasks ( );
        if (ADS1299_GetFrame(frame)) {
            uint8_t seq = cnt++;               /* count every sample, sent or not, so gaps are visible */
            if(!UART1_WriteIsBusy()){
                pkt[0] = 0xA0;                    /* header */
                pkt[1] = seq;                     /* sample counter, detects lost samples */
                memcpy(&pkt[2], &frame[3], 24);   /* 8 channels x 3 bytes */
                pkt[26] = 0xC0;                   /* footer */
                UART1_Write(pkt, 27);
            }
        }
    }

    /* Execution should not come here during normal operation */

    return ( EXIT_FAILURE );
}


/*******************************************************************************
 End of File
*/

