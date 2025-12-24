#include <stdint.h>

#include "avr_main.h"
#include "avr_serial.h"
#include "stm32f4xx_hal.h"
#include "usbd_cdc_if.h"
#include "nr_micro_shell.h"

uint8_t g_isAdcReady = 0;
uint16_t g_adcValues[11] = {0};
extern ADC_HandleTypeDef hadc1;

static uint8_t usbCdcRxReady = 0;

int _write(int file, char *ptr, int len) {
    CDC_Transmit_FS((uint8_t*) ptr, len); 
    return len;
}
long map(long x, long in_min, long in_max, long out_min, long out_max) {
    return (x - in_min) * (out_max - out_min + 1) / (in_max - in_min + 1) + out_min;
}
void HAL_ADC_ConvCpltCallback(ADC_HandleTypeDef* hadc) {
    // This function is called when ADC conversion is complete
    // You can add your code here to handle the completed conversion
    g_isAdcReady = 1;
}

void avr_main(void)
{
    uint8_t temp_buffer[256];
    uint32_t bytes_read;

    HAL_Delay(1500); // Delay for USB CDC initialization

    shell_init();

    HAL_ADC_Start_DMA(&hadc1, (uint32_t*)g_adcValues, 11);

    while(1) {
        // Check if data is available
        if (USB_CDC_Available() > 0) {
            // Peek at data without removing
            bytes_read = USB_CDC_Peek(temp_buffer, sizeof(temp_buffer));

            // Process data...
            for (uint32_t i = 0; i < bytes_read; i++) {
                // Example processing: just print the data
                shell(temp_buffer[i]);
            }

            // Remove processed data
            USB_CDC_Read(temp_buffer, bytes_read);
        }

    }

    while (1) {
        if (g_isAdcReady) {
            g_isAdcReady = 0;
            if (g_adcValues[10] == 0) {
                g_adcValues[10] = 1; // prevent division by zero
            }
            uint16_t vdda = (3300 * (*VREFINT_CAL_ADDR)) / g_adcValues[10];
            // uint16_t vrefint_cal = *(uint16_t*)VREFINT_CAL_ADDR;
            printf("V_DDA: %d mV\r\n", vdda);
            printf("ADC~~: ");
            for (int i = 0; i < 10; i++) {
                printf("%d ", map(g_adcValues[i], 0, 4095, 0, vdda));
            }
            printf("\r\n");
            HAL_ADC_Start_DMA(&hadc1, (uint32_t*)g_adcValues, 11);
        }
        HAL_Delay(500);
    }
}

static void _show_voltages(void) {
    int counter;
    uint16_t vdda;

    if (g_isAdcReady == 0) {
        HAL_ADC_Start_DMA(&hadc1, (uint32_t*)g_adcValues, 11);
        while(g_isAdcReady == 0) {
            HAL_Delay(1000);
            counter++;
            if (counter > 50) {
                printf("ADC Timeout!\r\n");
                return;
            }
        }
    }
    g_isAdcReady = 0;
    if (g_adcValues[10] == 0) {
        g_adcValues[10] = 1; // prevent division by zero
    }
    vdda = (3300 * (*VREFINT_CAL_ADDR)) / g_adcValues[10];
    // printf("V_DDA: %d mV\r\n", vdda);
    for (int i = 0; i < 10; i++) {
        printf(" A%02d ", i);
    }
    printf("\r\n");
    for (int i = 0; i < 10; i++) {
        printf("%04d ", map(g_adcValues[i], 0, 4095, 0, vdda));
    }
    printf("mV\r\n");
    HAL_ADC_Start_DMA(&hadc1, (uint32_t*)g_adcValues, 11);
}

void show_voltages(void)
{
    _show_voltages();
}

void show_voltages_continous(void)
{
    uint8_t temp_buffer[128] = {0};
    uint32_t i;
    while(1) {
        _show_voltages();
        HAL_Delay(1000);
        if (USB_CDC_Available() > 0) {
            // Peek at data without removing
            USB_CDC_Peek(temp_buffer, sizeof(temp_buffer));
            for (i = 0; i < sizeof(temp_buffer); i++) {
                if (temp_buffer[i] == '\0') {
                    // Remove processed data
                    USB_CDC_Read(temp_buffer, 1);
                    break;
                }
                if (temp_buffer[i] == 'q') {
                    // Remove processed data
                    USB_CDC_Read(temp_buffer, 1);
                    return;
                }
            }
        }
    }
}
