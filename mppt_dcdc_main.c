//#############################################################################
//
// FILE:   mppt_dcdc_main.c
//
// TITLE: This is the main file for the solution, following is the
//         <solution>.c -> solution source file
//         <solution>.h -> solution header file
//         <solution>_settings.h -> powerSUITE generated settings
//         <solution>_hal.c -> solution hardware abstraction layer
//         <solution>_hal.h -> solution hardware abstraction layer header file
//         <solution>_clatask.cla -> cla task file
//
//#############################################################################
// $TI Release: TIDM_SOLAR_DCDC v1.00.00.00 $
// $Release Date: Tue Aug 26 14:08:12 CDT 2025 $
// $Copyright:
// Copyright (C) 2021 Texas Instruments Incorporated - http://www.ti.com/
//
// Redistribution and use in source and binary forms, with or without 
// modification, are permitted provided that the following conditions 
// are met:
// 
//   Redistributions of source code must retain the above copyright 
//   notice, this list of conditions and the following disclaimer.
// 
//   Redistributions in binary form must reproduce the above copyright
//   notice, this list of conditions and the following disclaimer in the 
//   documentation and/or other materials provided with the   
//   distribution.
// 
//   Neither the name of Texas Instruments Incorporated nor the names of
//   its contributors may be used to endorse or promote products derived
//   from this software without specific prior written permission.
// 
// THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS 
// "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT 
// LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
// A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT 
// OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, 
// SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT 
// LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
// DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
// THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT 
// (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE 
// OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
// $
//#############################################################################

//
// the includes
//
#include "mppt_dcdc.h"

//
// Globals
//

//
// ISR counters
//
volatile uint32_t isr1Ticker = 0;
volatile uint32_t isr2Ticker = 0;

//
// State Machine Related
//

//
// Virtual Timers slaved off CPU Timer 0 (A events)
//
uint16_t vTimer0 = 0;

//
// Virtual Timers slaved off CPU Timer 1 (B events)
//
uint16_t vTimer1 = 0;

//
// Variable declarations for state machine
//
void (*alpha_State_Ptr)(void);
void (*A_Task_Ptr)(void);
void (*B_Task_Ptr)(void);

//
// State Machine function prototypes
//

//
// Alpha states
//
void A0(void);
void B0(void);

//
// A branch states
//
void A1(void);

//
// B branch states
//
void B1(void);
void B2(void);
void B3(void);

void main(void)
{
    //
    // This routine sets up the basic device configuration such as
    // initializing PLL, copying code from FLASH to RAM,
    // this routine will also initialize the CPU timers that are used in
    // the background task for this system
    //
    MPPTDCDC_HAL_setupDevice();

    //
    // Initializes background task state machine
    //
    alpha_State_Ptr = &A0;
    A_Task_Ptr = &A1;
    B_Task_Ptr = &B1;

    //
    // Initialize global variables generic to the
    // board like ones used to read current values
    //
    MPPTDCDC_globalVariablesInit();

    //
    // setup SFRA
    //
    MPPTDCDC_setupSFRA();

    //
    // Stop all PWM mode clocks
    //
    MPPTDCDC_HAL_disablePWMCLKCounting();

    //
    // Set up PWM signals for all 3 phases
    //
    MPPTDCDC_HAL_setupPWM();
    //
    //
    // Set up ADCs for application
    //
    MPPTDCDC_HAL_setupADC();

    //
    // ADC offset calibration routine
    //
    //MPPTDCDC_calibrateOffset(MPPT_DCDC_ADC_OFFSET_COUNT);

    //
    // Start ADC trigger
    //
    MPPTDCDC_HAL_setupEPWMtoTriggerADCSOC(MPPT_DCDC_HIGH_FREQ_PWM_A_BASE);
    //
    // setup PWM trip conditions for the board
    //
    MPPTDCDC_HAL_setupBoardProtection();

    //
    // Enable PWM Clocks
    //
    MPPTDCDC_HAL_enablePWMCLKCounting();

    //
    // Setup board GPIOs
    //
    MPPTDCDC_HAL_setupBoardGPIOs();

    //
    // Setup Interrupts
    //
    MPPTDCDC_HAL_setupInterrupt();

    //
    // Infinite loop to run background state tasks
    //

    while (1)
    {
        //
        // State machine entry & exit point
        //

        //
        // jump to an Alpha state (A0,B0,...)
        //
        (*alpha_State_Ptr)();
    }


} //END MAIN CODE


#if MPPT_DCDC_ISR1_RUNNING_ON == C28x_CORE
__attribute__((ramfunc))
interrupt void ISR1(void)
{
    MPPTDCDC_HAL_setDebugGPIO();

#if MPPT_DCDC_LAB == 1U
    MPPTDCDC_runISR1_lab1();

#elif  MPPT_DCDC_LAB == 2U // MPPT Current loop with open voltage loop
    MPPTDCDC_runISR1_lab2();

#elif  MPPT_DCDC_LAB == 3U // MPPT Voltage loop and Current loop closed
    MPPTDCDC_runISR1_lab3();

#endif

    MPPTDCDC_HAL_clearDebugGPIO();

    MPPTDCDC_HAL_clearISR1InterruptFlag();

}
#endif


__attribute__((ramfunc))
interrupt void ISR2(void)
{
    EINT;

    MPPTDCDC_runISR2();

}

//
//  STATE-MACHINE SEQUENCING AND SYNCRONIZATION FOR SLOW BACKGROUND TASKS
//
void A0(void)
{
    //
    // loop rate synchronizer for A-tasks
    //
    if(MPPTDCDC_HAL_GET_TASK_A_TIMER_OVERFLOW_STATUS == 1)
    {
        //
        // clear flag
        //
        MPPTDCDC_HAL_CLEAR_TASK_A_TIMER_OVERFLOW_FLAG;

        //
        // jump to an A Task
        //
        (*A_Task_Ptr)();

        //
        // virtual timer 0, instance 0 (spare)
        //
        vTimer0++;
    }

    //
    // Comment out to allow only A tasks
    //
    alpha_State_Ptr = &B0;
}

void B0(void)
{
    //
    // loop rate synchronizer for B-tasks
    //
    if(MPPTDCDC_HAL_GET_TASK_B_TIMER_OVERFLOW_STATUS == 1)
    {
        //
        // clear flag
        //
        MPPTDCDC_HAL_CLEAR_TASK_B_TIMER_OVERFLOW_FLAG;

        //
        // jump to a B Task
        //
        (*B_Task_Ptr)();

        //
        // virtual timer 1, instance 0 (spare)
        //
        vTimer1++;
    }

    //
    // Go Back to A state tasks
    //
    alpha_State_Ptr = &A0;
}


//
//  A - TASKS (executed in every 1 msec)
//

//
// SFRA Background task
//
void A1(void)
{

#if (MPPT_DCDC_SFRA_TYPE != MPPT_DCDC_SFRA_DISABLED)
    MPPTDCDC_runSFRABackGroundTasks();
#endif

    //
    // the next time CpuTimer0 'counter' reaches Period value go to A1
    //
    A_Task_Ptr = &A1;
}

//
//  B - TASKS (executed in every 10 msec)
//

//
// Board Diagnostics :
//
void B1(void)
{

#if (MPPT_DCDC_OVERVOLTAGE_DC_PROTECTION_ENABLED == 1U)
    //
    // Check for over-voltage condition
    //
    MPPTDCDC_boardFaultFlags.fault_vPanel_overVoltage =
            (MPPTDCDC_guiVpanel > MPPT_DCDC_VPANEL_MAX) ? true : false;

    MPPTDCDC_boardFaultFlags.fault_vBus_overVoltage =
            (MPPTDCDC_guiVbus > MPPT_DCDC_VBUS_MAX) ? true : false;

#endif

    //
    // If any of the above flags gets SET then force OST of PWMs
    //
    if (
        MPPTDCDC_boardFaultFlags.fault_vPanel_overVoltage ||
        MPPTDCDC_boardFaultFlags.fault_vBus_overVoltage)
    {
        if (MPPTDCDC_state == STATE_NO_FAULT)
            MPPTDCDC_HAL_forceOSTPWMs();     // Only trip if state is non-fault
    }

    //
    // the next time CpuTimer1 'counter' reaches Period value go to B2
    //
    B_Task_Ptr = &B2;
}

//
//  Board status and Fault Flags update task
//
void B2(void)
{
    //
    // Toggle heartbeat led
    //
      MPPTDCDC_HAL_toggleHBGPIO();

    //
    // Update Over-current and DSAT fault flags
    //
    MPPTDCDC_updateFaultStatus();

    //
    // Update Board status based on Fault flags and
    //
    if (
        MPPTDCDC_boardFaultFlags.fault_iL_overCurrent ||

        MPPTDCDC_boardFaultFlags.fault_vPanel_overVoltage ||
        MPPTDCDC_boardFaultFlags.fault_vBus_overVoltage)
    {
        MPPTDCDC_state = STATE_FAULT;
    }
    else
    {
        MPPTDCDC_state = STATE_NO_FAULT;
    }

    //
    // the next time CpuTimer1 'counter' reaches Period value go to B3
    //
    B_Task_Ptr = &B3;
}

//
//
//
void B3(void)
{
    //
    //
    // the next time CpuTimer1 'counter' reaches Period value go to B1
    //
    B_Task_Ptr = &B1;
}
