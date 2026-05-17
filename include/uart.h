#ifndef UART_H
#define UART_H

#include <stddef.h>

// Parity selection for UART configuration
typedef enum { PARITY_NONE = 0, PARITY_EVEN = 1, PARITY_ODD = 2 } uart_parity_t;

// Open the UART device at the given baud rate and parity. Returns file descriptor or -1
int uart_open(const char *device, int baudrate, uart_parity_t parity);

// Send exactly `len` bytes, handling partial writes. Returns bytes written or -1
int uart_send(int fd, const char *data, size_t len);

// Wait up to timeout_ms for data and read up to len bytes. Returns bytes read, 0 on timeout, -1 on error.
int uart_receive_timeout(int fd, char *buf, size_t len, int timeout_ms);

// Close the UART file descriptor. Safe to call with negative fd
void uart_close(int fd);

#endif

/* final polish: tidy header comments */
