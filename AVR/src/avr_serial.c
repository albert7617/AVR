#include <string.h>

#include "avr_serial.h"

// Configuration - adjust based on your needs
#define RX_BUFFER_SIZE  1024  // Total buffer size in bytes
#define MAX_PACKET_SIZE 512   // Maximum expected packet size

// Buffer structure
typedef struct {
    uint8_t buffer[RX_BUFFER_SIZE];
    volatile uint32_t head;    // Write position
    volatile uint32_t tail;    // Read position
    volatile uint32_t count;   // Number of bytes in buffer
    bool overflow;            // Overflow flag
} usb_rx_buffer_t;

// Static buffer instance
static usb_rx_buffer_t rx_buffer = {0};

// Private helper functions
static bool buffer_write(const uint8_t* data, uint32_t len);
static uint32_t buffer_read(uint8_t* dest, uint32_t max_len, bool remove);

// Main Rx Handler
void USB_CDC_RxHandler(uint8_t* buf, uint32_t len)
{
    // Safety check
    if (buf == NULL || len == 0 || len > MAX_PACKET_SIZE) {
        return;
    }

    // Store data in circular buffer
    buffer_write(buf, len);

    // Optional: Signal that data is available (if using RTOS or interrupts)
    // osSignalSet(thread_id, DATA_AVAILABLE_SIGNAL);
}

// Write data to circular buffer
static bool buffer_write(const uint8_t* data, uint32_t len)
{
    if (data == NULL || len == 0 || len > RX_BUFFER_SIZE) {
        return false;
    }

    // Check if we have enough space
    if (len > (RX_BUFFER_SIZE - rx_buffer.count)) {
        rx_buffer.overflow = true;
        return false;  // Not enough space
    }

    // Write data in two parts if it wraps around
    if (rx_buffer.head + len <= RX_BUFFER_SIZE) {
        // Single contiguous write
        memcpy(&rx_buffer.buffer[rx_buffer.head], data, len);
        rx_buffer.head = (rx_buffer.head + len) % RX_BUFFER_SIZE;
    } else {
        // Two-part write (wraps around)
        uint32_t first_part = RX_BUFFER_SIZE - rx_buffer.head;
        uint32_t second_part = len - first_part;

        memcpy(&rx_buffer.buffer[rx_buffer.head], data, first_part);
        memcpy(rx_buffer.buffer, data + first_part, second_part);

        rx_buffer.head = second_part;
    }

    rx_buffer.count += len;
    return true;
}

// Read data from buffer (optionally remove it)
static uint32_t buffer_read(uint8_t* dest, uint32_t max_len, bool remove)
{
    if (dest == NULL || max_len == 0 || rx_buffer.count == 0) {
        return 0;
    }

    // Determine how much to read
    uint32_t bytes_to_read = (max_len < rx_buffer.count) ? max_len : rx_buffer.count;

    if (bytes_to_read == 0) {
        return 0;
    }

    // Read data in two parts if it wraps around
    if (rx_buffer.tail + bytes_to_read <= RX_BUFFER_SIZE) {
        // Single contiguous read
        memcpy(dest, &rx_buffer.buffer[rx_buffer.tail], bytes_to_read);
        if (remove) {
            rx_buffer.tail = (rx_buffer.tail + bytes_to_read) % RX_BUFFER_SIZE;
        }
    } else {
        // Two-part read (wraps around)
        uint32_t first_part = RX_BUFFER_SIZE - rx_buffer.tail;
        uint32_t second_part = bytes_to_read - first_part;

        memcpy(dest, &rx_buffer.buffer[rx_buffer.tail], first_part);
        memcpy(dest + first_part, rx_buffer.buffer, second_part);

        if (remove) {
            rx_buffer.tail = second_part;
        }
    }

    if (remove) {
        rx_buffer.count -= bytes_to_read;
    }

    return bytes_to_read;
}

// ================= PUBLIC API =================

// Get number of bytes available
uint32_t USB_CDC_Available(void)
{
    return rx_buffer.count;
}

// Peek at data without removing it
uint32_t USB_CDC_Peek(uint8_t* dest, uint32_t max_len)
{
    return buffer_read(dest, max_len, false);
}

// Read and remove data from buffer
uint32_t USB_CDC_Read(uint8_t* dest, uint32_t max_len)
{
    return buffer_read(dest, max_len, true);
}

// Read a single byte (returns -1 if buffer empty)
int16_t USB_CDC_ReadByte(void)
{
    uint8_t byte;
    if (buffer_read(&byte, 1, true) == 1) {
        return (int16_t)byte;
    }
    return -1;
}

// Clear the buffer
void USB_CDC_ClearBuffer(void)
{
    rx_buffer.head = 0;
    rx_buffer.tail = 0;
    rx_buffer.count = 0;
    rx_buffer.overflow = false;
}

// Check for overflow condition (and clear flag)
bool USB_CDC_HadOverflow(void)
{
    bool overflow = rx_buffer.overflow;
    rx_buffer.overflow = false;
    return overflow;
}

// Get free space in buffer
uint32_t USB_CDC_FreeSpace(void)
{
    return RX_BUFFER_SIZE - rx_buffer.count;
}

// Search for a specific byte pattern (returns position or -1)
int32_t USB_CDC_Find(uint8_t value)
{
    if (rx_buffer.count == 0) {
        return -1;
    }

    uint32_t pos = rx_buffer.tail;
    for (uint32_t i = 0; i < rx_buffer.count; i++) {
        if (rx_buffer.buffer[pos] == value) {
            return i;  // Return offset from tail
        }
        pos = (pos + 1) % RX_BUFFER_SIZE;
    }

    return -1;
}

// Read until delimiter (like readline)
uint32_t USB_CDC_ReadUntil(uint8_t *dest, uint32_t max_len, uint8_t delimiter,
						   bool include_delimiter)
{
	if (dest == NULL || max_len == 0 || rx_buffer.count == 0) {
        return 0;
    }

    // Find delimiter
    int32_t delim_pos = USB_CDC_Find(delimiter);
    if (delim_pos < 0) {
        return 0;  // Delimiter not found
    }

    // Adjust length to include/exclude delimiter
    uint32_t bytes_to_read = delim_pos + 1;
    if (!include_delimiter) {
        bytes_to_read--;
    }

    // Cap at max_len
    if (bytes_to_read > max_len) {
        bytes_to_read = max_len;
    }

    // Read the data
    return USB_CDC_Read(dest, bytes_to_read);
}

void shell_putc(uint8_t x)
{
    CDC_Transmit_FS((uint8_t*)&x, 1);
}
