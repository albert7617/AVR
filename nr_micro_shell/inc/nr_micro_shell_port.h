#ifndef __NR_MICRO_SHELL_PORT_H__
#define __NR_MICRO_SHELL_PORT_H__

#include <stdint.h>

#define NR_SHELL_HISTORY_CMD_SUPPORT
#define NR_SHELL_AUTO_COMPLETE_SUPPORT
#define NR_SHELL_CMD_RD
#define NR_SHELL_CMD_WR

// #define shell_putc(x) CDC_Transmit_FS(&(x), 1)
// #define shell_printf(...) printf(__VA_ARGS__)

#endif /* __NR_MICRO_SHELL_PORT_H__ */