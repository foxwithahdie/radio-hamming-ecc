#include "serial_port.h"
#include <fcntl.h>   // open, O_RDWR, O_NOCTTY
#include <stdio.h>   // perror
#include <termios.h> // tcgetattr, tcsetattr, cfmakeraw, tcdrain
#include <unistd.h>  // read, write, close

#define BAUDRATE B57600

int serial_open(const char *port)
{
    int fd = open(port, O_RDWR | O_NOCTTY); // read and write + not my terminal

    if (fd == -1)
    {                 // -1 == fail
        perror(port); // prints e.g. "/dev/ttyUSB0: No such file or directory"
        return -1;
    }

    struct termios tty;
    // gets settings

    if (tcgetattr(fd, &tty) < 0)
    {
        perror("couldn't read settings");
        close(fd);
        return -1;
    }
    // changes modify memory address, not actual port until tcsetattr

    cfmakeraw(&tty);

    cfsetispeed(&tty, BAUDRATE);
    cfsetospeed(&tty, BAUDRATE);

    tty.c_cflag |= CLOCAL | CREAD; // turn ON: ignore modem lines, enable receiver
    tty.c_cflag &= ~CRTSCTS;       // turn OFF: hardware flow control

    tty.c_cc[VMIN] = 0;   // don't wait for a minimum number of bytes
    tty.c_cc[VTIME] = 10; // wait up to 1.0 s (tenths of a second)

    if (tcsetattr(fd, TCSANOW, &tty) < 0)
    {
        perror("couldn't apply settings");
        close(fd);
        return -1;
    }

    return fd;
}

ssize_t serial_write(int fd, const void *buf, size_t len)
{
    const unsigned char *p = buf; // byte pointer, so we can do math on it
    size_t sent = 0;

    while (sent < len)
    {
        ssize_t n = write(fd, p + sent, len - sent);
        if (n == -1)
        {
            perror("write");
            return -1;
        }
        sent += n;
    }

    tcdrain(fd);
    return sent;
}

ssize_t serial_read(int fd, void *buf, size_t size)
{
    // no loop like serial_write: the caller can't know how many bytes are
    // coming, so hand back whatever has arrived
    ssize_t n = read(fd, buf, size);
    if (n == -1)
    {
        perror("read");
    }
    return n;
}

void serial_close(int fd)
{
    close(fd);
}
