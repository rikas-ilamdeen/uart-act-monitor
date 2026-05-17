#define _DEFAULT_SOURCE

#include "uart.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/select.h>
#include <termios.h>
#include <unistd.h>
    
// Minimal baud mapping for common rates
// Convert common integer baud rates to termios speed_t
static speed_t baud_to_speed(int baud)
{
	switch (baud) {
	case 9600:
		return B9600;
	case 19200:
		return B19200;
	case 38400:
		return B38400;
	case 57600:
		return B57600;
	case 115200:
		return B115200;
	default:
		return (speed_t)0;
	}
}

// Apply a focused configuration: set baud, data bits, parity, stop bits
// `parity` is 0=none,1=even,2=odd (matches uart_parity_t)
static int uart_apply_settings(int fd, int baudrate, int parity)
{
	struct termios tty;
	speed_t sp;

	if (tcgetattr(fd, &tty) != 0) {
		fprintf(stderr, "uart: tcgetattr: %s\n", strerror(errno));
		return -1;
	}

	sp = baud_to_speed(baudrate);
	if (sp == (speed_t)0) {
		errno = EINVAL;
		fprintf(stderr, "uart: unsupported baud %d\n", baudrate);
		return -1;
	}

	// Raw mode: disable canonical processing, echo and signal handling
	cfmakeraw(&tty);

	// 8 data bits, set parity and 1 stop bit
	tty.c_cflag &= ~CSIZE;
	tty.c_cflag |= CS8;
	if (parity == PARITY_NONE) {
		tty.c_cflag &= ~PARENB;
	} else if (parity == PARITY_EVEN) {
		tty.c_cflag |= PARENB;
		tty.c_cflag &= ~PARODD;
	} else if (parity == PARITY_ODD) {
		tty.c_cflag |= PARENB;
		tty.c_cflag |= PARODD;
	} else {
		/* unknown parity */
		errno = EINVAL;
		fprintf(stderr, "uart: invalid parity %d\n", parity);
		return -1;
	}
	tty.c_cflag &= ~CSTOPB;

	// Enable receiver and ignore modem control lines
	tty.c_cflag |= (CLOCAL | CREAD);

	// Disable software flow control and output processing
	tty.c_iflag &= ~(IXON | IXOFF | IXANY);
	tty.c_oflag &= ~OPOST;

	tty.c_cc[VMIN] = 0;
	tty.c_cc[VTIME] = 0;

	if (cfsetispeed(&tty, sp) != 0 || cfsetospeed(&tty, sp) != 0) {
		// Failed to assign baud rate to the termios structure
		fprintf(stderr, "uart: cfset speed: %s\n", strerror(errno));
		return -1;
	}

	if (tcsetattr(fd, TCSANOW, &tty) != 0) {
		fprintf(stderr, "uart: tcsetattr: %s\n", strerror(errno));
		return -1;
	}

	return 0;
}

int uart_open(const char *device, int baudrate, uart_parity_t parity)
{
	int fd;

	if (device == NULL || device[0] == '\0') {
		errno = EINVAL;
		fprintf(stderr, "uart: device path required\n");
		return -1;
	}

	// Open device for read/write, do not become controlling terminal
	fd = open(device, O_RDWR | O_NOCTTY);
	if (fd < 0) {
		fprintf(stderr, "uart: open(%s): %s\n", device, strerror(errno));
		return -1;
	}

	if (uart_apply_settings(fd, baudrate, (int)parity) != 0) {
		close(fd);
		return -1;
	}

	return fd;
}

int uart_send(int fd, const char *data, size_t len)
{
	size_t written_total = 0;

	if (fd < 0 || data == NULL) {
		errno = EINVAL;
		fprintf(stderr, "uart: invalid args to send\n");
		return -1;
	}

	// Loop until all bytes are written or an error occurs
	while (written_total < len) {
		ssize_t w = write(fd, data + written_total, len - written_total);
		if (w < 0) {
			if (errno == EINTR)
				continue;
			fprintf(stderr, "uart: write: %s\n", strerror(errno));
			return -1;
		}
		if (w == 0) {
			errno = EIO;
			fprintf(stderr, "uart: write returned 0\n");
			return -1;
		}
		written_total += (size_t)w;
	}

	return (int)written_total;
}

int uart_receive_timeout(int fd, char *buf, size_t len, int timeout_ms)
{
	fd_set rfds;
	struct timeval timeout;
	int sel;

	if (fd < 0 || buf == NULL || len == 0 || timeout_ms < 0) {
		errno = EINVAL;
		fprintf(stderr, "uart: invalid args to receive\n");
		return -1;
	}

	// Wait using select() until the fd is readable or timeout expires
	FD_ZERO(&rfds);
	FD_SET(fd, &rfds);

	timeout.tv_sec = timeout_ms / 1000;
	timeout.tv_usec = (timeout_ms % 1000) * 1000;

	sel = select(fd + 1, &rfds, NULL, NULL, &timeout);
	if (sel < 0) {
		// Interrupted by signal; caller will handle retry or exit
		if (errno == EINTR)
			return 0;
		fprintf(stderr, "uart: select: %s\n", strerror(errno));
		return -1;
	}
	if (sel == 0)
		return 0;

	// Single read attempt after select indicates data is available
	ssize_t r = read(fd, buf, len);
	if (r < 0) {
		if (errno == EINTR)
			return 0;
		fprintf(stderr, "uart: read: %s\n", strerror(errno));
		return -1;
	}

	return (int)r;
}

void uart_close(int fd)
{
	if (fd >= 0)
		(void)close(fd);
}

/* minor: comment added during history rewrite */
