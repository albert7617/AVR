#ifndef __AVR_SERIAL_H__
#define __AVR_SERIAL_H__

#include <stdint.h>
#include <stdbool.h>

uint32_t USB_CDC_Available(void);
uint32_t USB_CDC_Peek(uint8_t* dest, uint32_t max_len);
uint32_t USB_CDC_Read(uint8_t* dest, uint32_t max_len);
int16_t USB_CDC_ReadByte(void);
void USB_CDC_ClearBuffer(void);
bool USB_CDC_HadOverflow(void);
uint32_t USB_CDC_FreeSpace(void);
int32_t USB_CDC_Find(uint8_t value);
uint32_t USB_CDC_ReadUntil(uint8_t* dest, uint32_t max_len, uint8_t delimiter, bool include_delimiter);
void USB_CDC_RxHandler(uint8_t* buf, uint32_t len);

#endif /* __AVR_SERIAL_H__ */