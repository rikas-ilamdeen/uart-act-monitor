#define _POSIX_C_SOURCE 200809L

#include "uart.h"

#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
	DEFAULT_BAUD = 115200,
	DEFAULT_TIMEOUT_MS = 1000,
	RX_BUF_SZ = 256,
};

// Running flag updated by SIGINT handler for graceful shutdown
static volatile sig_atomic_t running = 1;

static void sigint_handler(int _)
{
	(void) _; // silence unused parameter
	running = 0;
}

// Install SIGINT handler to allow clean exit on Ctrl+C
static int setup_sigint(void)
{
	struct sigaction sa;
	memset(&sa, 0, sizeof(sa));
	sa.sa_handler = sigint_handler;
	if (sigaction(SIGINT, &sa, NULL) != 0) {
		fprintf(stderr, "main: sigaction: %s\n", strerror(errno));
		return -1;
	}
	return 0;
}

// Print brief usage information.
static void usage(const char *p)
{
	fprintf(stderr, "Usage: %s [--device PATH] [--baud RATE] [--timeout MS]\n", p);
}

int main(int argc, char *argv[])
{
	const char *device = "/dev/ttyUSB0";
	int baud = DEFAULT_BAUD;
	int timeout_ms = DEFAULT_TIMEOUT_MS;
	uart_parity_t parity = PARITY_NONE;
	int fd = -1;
	char rx[RX_BUF_SZ];
	const char *msg = "UART test message from ACT monitor";

	if (setup_sigint() != 0)
		return EXIT_FAILURE;

	for (int i = 1; i < argc; ++i) {
		if (strcmp(argv[i], "--device") == 0) {
			if (i + 1 >= argc) { usage(argv[0]); return EXIT_FAILURE; }
			device = argv[++i];
		} else if (strcmp(argv[i], "--baud") == 0) {
			if (i + 1 >= argc) { usage(argv[0]); return EXIT_FAILURE; }
			{
				char *end;
				errno = 0;
				long v = strtol(argv[++i], &end, 10);
				if (errno != 0 || end == argv[i] || *end != '\0' || v <= 0 || v > 4000000L) {
					fprintf(stderr, "main: invalid baud value\n");
					return EXIT_FAILURE;
				}
				baud = (int)v;
			}
		} else if (strcmp(argv[i], "--timeout") == 0) {
			if (i + 1 >= argc) { usage(argv[0]); return EXIT_FAILURE; }
			{
				char *end;
				errno = 0;
				long v = strtol(argv[++i], &end, 10);
				if (errno != 0 || end == argv[i] || *end != '\0' || v < 0 || v > 600000) {
					fprintf(stderr, "main: invalid timeout value\n");
					return EXIT_FAILURE;
				}
				timeout_ms = (int)v;
			}
		} else if (strcmp(argv[i], "--parity") == 0) {
			if (i + 1 >= argc) { usage(argv[0]); return EXIT_FAILURE; }
			const char *p = argv[++i];
			if (strcmp(p, "none") == 0) {
				parity = PARITY_NONE;
			} else if (strcmp(p, "even") == 0) {
				parity = PARITY_EVEN;
			} else if (strcmp(p, "odd") == 0) {
				parity = PARITY_ODD;
			} else {
				fprintf(stderr, "main: invalid parity '%s' (none|even|odd)\n", p);
				return EXIT_FAILURE;
			}
		} else {
			usage(argv[0]);
			return EXIT_FAILURE;
		}
	}

	// Open UART and send a single test message
	fd = uart_open(device, baud, parity);
	if (fd < 0)
		return EXIT_FAILURE;

	printf("Opened %s @ %d\n", device, baud);

	if (uart_send(fd, msg, strlen(msg)) < 0) {
		uart_close(fd);
		return EXIT_FAILURE;
	}
	uart_send(fd, "\n", 1);

	// Read loop: use select()-based timeout and print bytes to stdout
	while (running) {
		int n = uart_receive_timeout(fd, rx, sizeof(rx), timeout_ms);
		if (n < 0)
			break;
		if (n == 0)
			continue; /* timeout */

		if (fwrite(rx, 1, (size_t)n, stdout) != (size_t)n) {
			fprintf(stderr, "main: fwrite error\n");
			break;
		}
		fflush(stdout);
	}

	printf("\nShutting down\n");
	uart_close(fd);
	return EXIT_SUCCESS;
}
