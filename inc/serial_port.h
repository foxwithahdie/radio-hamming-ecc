#pragma once
#include <stddef.h>    //size_t
#include <sys/types.h> //ssize_t

// Open and configure a serial port (57600 8N1, raw). Returns fd, or -1 on error.
int serial_open(const char *port);

// Send all len bytes from buf, waiting until they've gone out. Returns len, or -1 on error.
ssize_t serial_write(int fd, const void *buf, size_t len);

// Read up to size bytes into buf. Returns how many arrived (possibly fewer
// than size), 0 if nothing came within the 1 s timeout, or -1 on error.
ssize_t serial_read(int fd, void *buf, size_t size);

// Close the port.
void serial_close(int fd);
