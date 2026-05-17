# UART ACT Monitor

This project provides a simple Linux UART monitor for embedded system validation. It uses the termios API to configure a serial port, sends a test message, and then waits for incoming bytes using select() with a timeout.

## Build

```bash
make
```

The project builds with gcc and the default warnings enabled by the Makefile.

## Run

Default device, baud rate, and timeout:

```bash
./uart-act-monitor
```

Custom device, baud rate, and timeout:

```bash
./uart-act-monitor --device /dev/ttyUSB0 --baud 115200 --timeout 1000 --parity none
```
(If permission denied: ```sudo chmod 666 /dev/ttyUSB0``` then retry.)

## UART Configuration

The program configures the serial port in raw mode and applies these settings:

- 8 data bits using CS8
- 1 stop bit by default
- parity disabled by default
- CLOCAL and CREAD enabled so the port is usable without modem control lines and can receive data
- ICANON disabled so input is delivered immediately instead of line-buffered
- ECHO disabled so input is not echoed back by the terminal driver

The implementation accepts common baud rates from 9600 through 115200. The default is 115200.

Parity can be selected with the environment variable UART_PARITY:

- none
- even
- odd

Example:

```bash
UART_PARITY=even ./uart-act-monitor --device /dev/ttyS0
```

## Error Handling

The program prints clear error messages using strerror(errno) for open, read, write, select, and configuration failures. If permission is denied on a device node, it suggests a permissive chmod command for quick local testing.

## Virtual Testing With socat

Create a virtual serial pair:

```bash
socat -d -d pty,raw,echo=0,link=/tmp/ttyV0 pty,raw,echo=0,link=/tmp/ttyV1
```

Terminal 1 (run the monitor on one end):

```bash
./uart-act-monitor --device /tmp/ttyV0 --baud 115200 --timeout 1000 --parity none
```

Terminal 2 (send test data into the paired end):

```bash
echo "HELLO_FROM_TEST" > /tmp/ttyV1
```

You should see the incoming bytes printed by the monitor ("HELLO_FROM_TEST" printed in Terminal 1).
