/* uart_main.c

Coding Challenge - RISC-V ACT Framework Enablement and M-Mode Firmware Validation on Hardware Board

Initializes and configures a UART interface on Linux using the termios API.

Build: gcc -Wall -o uart_main uart_main.c

Run: sudo ./uart_main /dev/ttyUSB0 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <termios.h>
#include <sys/select.h>

#define BAUD_RATE       B115200
#define TEST_MESSAGE    "George\r\n"
#define READ_TIMEOUT_S  5

int main(int argc, char *argv[])
{
    // Check usage
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <uart_device>  e.g. /dev/ttyUSB0\n", argv[0]);
        return EXIT_FAILURE;
    }

    const char *device = argv[1];

    /* Open the UART device 
      O_RDWR   : open for reading and writing
      O_NOCTTY : don't make this the process's controlling terminal
      O_NONBLOCK : don't block waiting for a signal on open */
    int fd = open(device, O_RDWR | O_NOCTTY | O_NONBLOCK);

    if (fd < 0) {
        fprintf(stderr, "Error: could not open '%s': %s\n", device, strerror(errno));
        return EXIT_FAILURE;
    }
    printf("Opened: %s\n", device);

    // Configure UART parameters 
    struct termios tty;

    // Read current settings
    if (tcgetattr(fd, &tty) < 0) {
        fprintf(stderr, "Error: tcgetattr failed: %s\n", strerror(errno));
        close(fd);
        return EXIT_FAILURE;
    }

    // Set baud rate to 115200 for both input and output
    cfsetispeed(&tty, BAUD_RATE);
    cfsetospeed(&tty, BAUD_RATE);

    // Put the UART into raw mode. This disable all line processing so data is passed exactly as sent.
    cfmakeraw(&tty);

    // 8 data bits
    tty.c_cflag &= ~CSIZE;
    tty.c_cflag |=  CS8;

    // No parity
    tty.c_cflag &= ~PARENB;

    // 1 stop bit 
    tty.c_cflag &= ~CSTOPB;

    // Enable receiver
    tty.c_cflag |= CREAD;

    // Non-blocking read
    tty.c_cc[VMIN]  = 0;
    tty.c_cc[VTIME] = 0;

    // Apply settings immediately
    if (tcsetattr(fd, TCSANOW, &tty) < 0) {
        fprintf(stderr, "Error: tcsetattr failed: %s\n", strerror(errno));
        close(fd);
        return EXIT_FAILURE;
    }
    printf("UART configured: 115200 baud, 8N1\n");

    // Transmit a test message 
    const char *msg   = TEST_MESSAGE;
    size_t      total = strlen(msg);
    size_t      sent  = 0;

    // Loop until all bytes are written.
    while (sent < total) {
        ssize_t n = write(fd, msg + sent, total - sent);
        if (n < 0) {
            fprintf(stderr, "Error: write failed: %s\n", strerror(errno));
            close(fd);
            return EXIT_FAILURE;
        }
        sent += (size_t)n;
    }
    printf("Sent: %s", msg);

    // Receive incoming data using select() with a timeout 
    fd_set read_fds;
    struct timeval tv;

    FD_ZERO(&read_fds);
    FD_SET(fd, &read_fds);
    tv.tv_sec  = READ_TIMEOUT_S;   // wait up to 5 seconds
    tv.tv_usec = 0;

    printf("Waiting for incoming data (5s timeout)...\n");

    int ready = select(fd + 1, &read_fds, NULL, NULL, &tv);

    if (ready < 0) {
        // select() itself failed 
        fprintf(stderr, "Error: select failed: %s\n", strerror(errno));
        close(fd);
        return EXIT_FAILURE;
    } else if (ready == 0) {
        // Timeout no data arrived 
        printf("No data received within timeout.\n");
    } else {
        // Data available read it
        char buf[256];
        ssize_t n = read(fd, buf, sizeof(buf) - 1);
        if (n < 0) {
            fprintf(stderr, "Error: read failed: %s\n", strerror(errno));
            close(fd);
            return EXIT_FAILURE;
        }
        buf[n] = '\0';  // null-terminate for safe printing 
        printf("Received %zd byte(s):\n%s\n", n, buf);
    }

    //Close the device
    close(fd);
    printf("Done.\n");
    return EXIT_SUCCESS;
}
