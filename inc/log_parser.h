#pragma once

#include <stdint.h>

// One CAN frame from the log, "ID#DATA", kept as hex text
typedef struct frame_t {
  char id[9];       // up to 8 hex digits
  char bytes[8][3]; // two hex digits per data byte
  uint8_t len;      // number of data bytes
} Frame;

// One line of the log: (time) interface ID#DATA [R]
typedef struct data_t {
  double u_time;       // seconds since 1970
  char operation[8];   // interface, e.g. "can0"
  uint8_t is_received; // 1 if the line ends in R
  Frame frame;
} Data;

// Fill out from one log line already split on spaces (NULL-terminated).
// Returns 1 on success, 0 if the line is malformed.
int parse_fields(char *fields[], Data *out);
