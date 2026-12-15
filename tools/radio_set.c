// Test program: open the radio, send "hi", close it.
// Build with CMake (see tools/CMakeLists.txt); run with ./build/tools/radio_set
#include "serial_port.h"
#include <stdio.h>

int main(void)
{
    const char *port = "/dev/ttyUSB0";

    int fd = serial_open(port);
    if (fd == -1)
    {
        return 1; // serial_open already printed why
    }
    printf("opened + configured %s, fd = %d\n", port, fd);

    ssize_t n = serial_write(fd, "hi", 2);
    if (n == -1)
    {
        serial_close(fd);
        return 1; // serial_write already printed why
    }
    printf("sent %zd bytes\n", n);

    serial_close(fd);
    return 0;
}
