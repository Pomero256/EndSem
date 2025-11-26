//***************************
// ADC + H-Bridge Valve Control (Safe Pulse Mode)
//***************************

#ifndef PART_TM4C123GH6PM
#define PART_TM4C123GH6PM
#endif

#include <stdint.h>
#include <stdbool.h>

#include "inc/hw_memmap.h"
#include "inc/hw_types.h"
#include "driverlib/sysctl.h"
#include "driverlib/adc.h"
#include "driverlib/gpio.h"
#include "driverlib/pin_map.h"
#include "driverlib/uart.h"
#include "uart-init.h"

// ------------------------------------------------------------
// Minimal UART output (no uartstdio required)
// ------------------------------------------------------------
#define UART0_DR_R      (*((volatile uint32_t *)0x4000C000))
#define UART0_FR_R      (*((volatile uint32_t *)0x4000C018))
#define UART_FR_TXFF    0x20

void UART_PutChar(char c)
{
    while (UART0_FR_R & UART_FR_TXFF);
    UART0_DR_R = c;
}
a
void UART_PutString(const char *s)
{
    while (*s) UART_PutChar(*s++);
}

void UART_PutNumber(uint32_t n)
{
    char buf[12];
    char* p = buf + 11;
    *p = '\0';

    if (n == 0)
    {
        *--p = '0';
    }
    else
    {
        while (n > 0)
        {
            *--p = '0' + (n % 10);
            n /= 10;
        }
    }

    UART_PutString(p);
}

// ------------------------------------------------------------
// Valve control pins using H-bridge
// ------------------------------------------------------------
#define THRESHOLD       2048   // adjust based on your ADC readings

#define VALVE_PORT      GPIO_PORTF_BASE
#define PIN_OPEN        GPIO_PIN_1   // PF1
#define PIN_CLOSE       GPIO_PIN_3   // PF2

void Valve_AllOff()
{
    GPIOPinWrite(VALVE_PORT, PIN_OPEN | PIN_CLOSE, 0);  // Both LOW
}

void Valve_Open()
{
    // Pulse to OPEN
    GPIOPinWrite(VALVE_PORT, PIN_OPEN, PIN_OPEN);   // PF1 HIGH
    GPIOPinWrite(VALVE_PORT, PIN_CLOSE, 0);         // PF2 LOW
    ///SysCtlDelay(SysCtlClockGet() / 3);              // 1 second

    // Turn off both signals to save power
    Valve_AllOff();
}

void Valve_Close()
{
    // Pulse to CLOSE
    GPIOPinWrite(VALVE_PORT, PIN_OPEN, 0);          // PF1 LOW
    GPIOPinWrite(VALVE_PORT, PIN_CLOSE, PIN_CLOSE); // PF2 HIGH
    //SysCtlDelay(SysCtlClockGet() / 3);              // 1 second

    // Turn off both signals to save power
   Valve_AllOff();

}

// ------------------------------------------------------------
// Main Program
// ------------------------------------------------------------
int main(void)
{
    // 16 MHz main clock, no PLL
    SysCtlClockSet(SYSCTL_SYSDIV_1 |
                   SYSCTL_USE_OSC |
                   SYSCTL_OSC_MAIN |
                   SYSCTL_XTAL_16MHZ);

    // Initialize UART
    UART_Init();
    UART_PutString("System Started (Pulse Mode)...\r\n");

    // Enable ADC0 and GPIOE
    SysCtlPeripheralEnable(SYSCTL_PERIPH_ADC0); //turns on ADC0 hardware block
    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOE);

    // PE3 = AIN0
    GPIOPinTypeADC(GPIO_PORTE_BASE, GPIO_PIN_3);//sets PE3 as analog input

    // Configure ADC sequencer 3
    ADCSequenceConfigure(ADC0_BASE, 3, ADC_TRIGGER_PROCESSOR, 0);
    ADCSequenceStepConfigure(ADC0_BASE, 3, 0,
                             ADC_CTL_CH0 | ADC_CTL_IE | ADC_CTL_END);
    ADCSequenceEnable(ADC0_BASE, 3);
    ADCIntClear(ADC0_BASE, 3);

    // Enable GPIOF for H-bridge control (PF1, PF2)
    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOF);
    GPIOPinTypeGPIOOutput(GPIO_PORTF_BASE, PIN_OPEN | PIN_CLOSE);

    // Ensure valve is off at startup
    Valve_AllOff();

    // Buffer for ADC reading
    uint32_t adcValue[1];

    // Flag to avoid repeated commands
    // ------------------------------------------------------------
    bool valveIsOpen = false;  // false = closed, true = open

    // ------------------------------------------------------------
    // Infinite loop
    // ------------------------------------------------------------
    while (1)
    {
        ADCProcessorTrigger(ADC0_BASE, 3);//ADC reads sensor val

        while (!ADCIntStatus(ADC0_BASE, 3, false))
        {
        }

        ADCIntClear(ADC0_BASE, 3);
        ADCSequenceDataGet(ADC0_BASE, 3, adcValue);//get sensor data

        // Print ADC value
        UART_PutString("AIN0 = ");
        UART_PutNumber(adcValue[0]);
        UART_PutString("\r\n");

        // Compare with threshold and use flag
        if (adcValue[0] > THRESHOLD)
        {
            if (!valveIsOpen) // only open if not already open
            {
                UART_PutString("Command: OPEN Valve\r\n");
                Valve_Open();
                valveIsOpen = true;
            }
            UART_PutString("Command: Already open Valve\r\n");
        }
        else
        {
            if (valveIsOpen) // only close if not already closed
            {
                UART_PutString("Command: CLOSE Valve\r\n");
                Valve_Close();
                valveIsOpen = false;
            }
            UART_PutString("Command: Already closed Valve\r\n");
        }

        Valve_AllOff();

        // 250 ms delay
        SysCtlDelay(SysCtlClockGet() / 12);
    }
}

