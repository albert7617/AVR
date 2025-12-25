#include <stdint.h>

#include "avr_main.h"
#include "avr_serial.h"
#include "stm32f4xx_hal.h"
#include "stm32f4xx_hal_i2c.h"
#include "usbd_cdc_if.h"
#include "nr_micro_shell.h"

uint8_t g_isAdcReady = 0;
uint8_t g_isAdcDmaTriggered = 0;
uint16_t g_adcValuesRaw[11] = {0};
uint16_t g_adcValues[11] = {0};
extern ADC_HandleTypeDef hadc1;
extern I2C_HandleTypeDef hi2c1;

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

    HAL_ADC_Start_DMA(&hadc1, (uint32_t*)g_adcValuesRaw, 11);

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
            if (g_adcValuesRaw[10] == 0) {
                g_adcValuesRaw[10] = 1; // prevent division by zero
            }
            uint16_t vdda = (3300 * (*VREFINT_CAL_ADDR)) / g_adcValuesRaw[10];
            // uint16_t vrefint_cal = *(uint16_t*)VREFINT_CAL_ADDR;
            printf("V_DDA: %d mV\r\n", vdda);
            printf("ADC~~: ");
            for (int i = 0; i < 10; i++) {
                printf("%d ", map(g_adcValuesRaw[i], 0, 4095, 0, vdda));
            }
            printf("\r\n");
            HAL_ADC_Start_DMA(&hadc1, (uint32_t*)g_adcValuesRaw, 11);
        }
        HAL_Delay(500);
    }
}

static void trigger_adc_dma(void)
{
    if (g_isAdcDmaTriggered) {
        return;
    }
    HAL_ADC_Start_DMA(&hadc1, (uint32_t*)g_adcValuesRaw, 11);
    g_isAdcDmaTriggered = 1;
    return;
}

static int trigger_adc_conversion(void)
{
    int counter = 0;
    uint16_t vdda;

    if (g_isAdcReady == 0) {
        trigger_adc_dma();
        while(g_isAdcReady == 0) {
            HAL_Delay(10);
            counter++;
            if (counter > 500) {
                printf("ADC Timeout!\r\n");
                return -1;
            }
        }
    }
    g_isAdcReady = 0;
    g_isAdcDmaTriggered = 0;
    if (g_adcValuesRaw[10] == 0) {
        printf("Vref_int is zero!\r\n");
        return -1;
    }
    vdda = (3300 * (*VREFINT_CAL_ADDR)) / g_adcValuesRaw[10];
    g_adcValues[10] = vdda;
    for (int i = 0; i < 10; i++) {
        g_adcValues[i] = map(g_adcValuesRaw[i], 0, 4095, 0, vdda);
    }
    trigger_adc_dma();
    return 0;
}

static void _show_voltages(void) {
    int ret;

    ret = trigger_adc_conversion();

    if (ret < 0) {
        return;
    }

    for (int i = 0; i < 10; i++) {
        printf(" A%02d ", i);
    }
    printf("Vdda");
    printf("\r\n");
    for (int i = 0; i < 11; i++) {
        printf("%04d ", g_adcValues[i]);
    }
    printf("mV\r\n");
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

#define ADDR_TPL_WRITE 0b10100000
#define ADDR_TPL_READ 0b10100001
#define BufferSize 17
void i2c_test(void)
{
    uint32_t i, j;
    uint8_t WriteBuffer[BufferSize] = {0};
    uint8_t ReadBuffer[BufferSize] = {0};
    int ret;

	/* wrinte date to EEPROM */
	// for (j = 0; j < 32; j++) {
	// 	if (HAL_I2C_Mem_Write(&hi2c1, ADDR_24LCxx_Write, 8 * j,
	// 						  I2C_MEMADD_SIZE_8BIT, WriteBuffer + 8 * j, 8,
	// 						  100) == HAL_OK) {
	// 		printf("\r\n EEPROM 24C02 Write Test OK \r\n");
	// 	} else {
	// 		printf("\r\n EEPROM 24C02 Write Test False \r\n");
	// 	}
	// }
	/* read date from EEPROM */
    WriteBuffer[0] = 0x1A;
    WriteBuffer[1] = 0x35;
	ret = HAL_I2C_Mem_Write(&hi2c1, ADDR_TPL_WRITE, 0x0, I2C_MEMADD_SIZE_8BIT, WriteBuffer, 2, 1000);
    printf("I2C write ret: %d\r\n", ret);
    HAL_Delay(1000);
	ret = HAL_I2C_Mem_Read(&hi2c1, ADDR_TPL_READ, 0x0, I2C_MEMADD_SIZE_8BIT, ReadBuffer, BufferSize, 1000);
    printf("I2C read ret: %d\r\n", ret);
	for (i = 0; i < BufferSize; i++) {
		printf("0x%02X  ", ReadBuffer[i]);
	}
    printf("\r\n");
}

const uint8_t tpl_slv_addr[5] = {
    0b10100000,
    0b10100010,
    0b10100100,
    0b10100110,
    0b10101000,
};

#define MIN_R_WL_POINT 0x3
#define ACR_ADDR 0x10

void set_voltage(int adc_idx, int voltage)
{
    int ret;
    uint8_t i;
    uint8_t slv_addr_wr, slv_addr_rd, reg_addr;
    uint8_t buf;

    if (adc_idx < 0 || adc_idx > 9) {
        printf("Invalid adc_idx %d\r\n", adc_idx);
        return;
    }

    slv_addr_wr = tpl_slv_addr[adc_idx / 2];
    slv_addr_rd = slv_addr_wr | 0x01;
    reg_addr    = adc_idx % 2;

    buf = 0b11000000; // switch to volatile registers (bit7 = 1)
    ret = HAL_I2C_Mem_Write(&hi2c1, slv_addr_wr, ACR_ADDR, I2C_MEMADD_SIZE_8BIT, &buf, 1, 1000);
    if (ret != HAL_OK) {
        printf("I2C write ret: %d\r\n", ret);
        return;
    }

    for (i = MIN_R_WL_POINT; i < 0xFF; i++) {
        buf = i;
        ret = HAL_I2C_Mem_Write(&hi2c1, slv_addr_wr, reg_addr, I2C_MEMADD_SIZE_8BIT, &buf, 1, 1000);
        if (ret != HAL_OK) {
            printf("I2C write ret: %d\r\n", ret);
            return;
        }

        g_isAdcDmaTriggered = 0;
        g_isAdcReady = 0;
        trigger_adc_conversion();
        printf("Set A%02d to 0x%02x, Measured Voltage: %d mV\r\n", adc_idx, i, g_adcValues[adc_idx]);
        if (g_adcValues[adc_idx] >= voltage) {
            printf("Final Set A%02d to 0x%02x, Measured Voltage: %d mV\r\n", adc_idx, i, g_adcValues[adc_idx]);
            break;
        }
    }
}
