#include "log_parser.h"
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#include "string_methods.h"

// How to parse a log line, for example:
//
//   (1763428750.210275) can0 545#0038 R
//
// 1. Split on spaces into 3 or 4 fields. A 4th field must be "R" (received).
// 2. Field 0 is the timestamp: strip the parentheses, then convert with strtod.
// 3. Field 1 is the interface name (can0).
// 4. Field 2 is the frame, ID#DATA, both in hex:
//    - the ID is everything before '#' (545)
//    - every two characters after '#' are one data byte (00, 38)
// 5. IDs and bytes are stored as characters. To get numbers:
//      strtoul(frame.id, NULL, 16)
//      strtoul(frame.bytes[i], NULL, 16)
//
// Lines that don't match this format are rejected.

static int is_hex(const char *str, size_t len) {
  for (size_t i = 0; i < len; i++) {
    if (!isxdigit((unsigned char)str[i])) {
      return 0;
    }
  }
  return 1;
}

// Split "ID#DATA" into out. Returns 0 if it is malformed
static int parse_frame(const char *str, Frame *out) {
  const char *hash = strchr(str, '#');
  if (hash == NULL) {
    return 0;
  }

  size_t id_len = (size_t)(hash - str);
  const char *data = hash + 1;
  size_t data_len = strlen(data);
  if (id_len == 0 || id_len >= sizeof(out->id) || data_len % 2 != 0 ||
      data_len > 16 || !is_hex(str, id_len) || !is_hex(data, data_len)) {
    return 0;
  }

  memcpy(out->id, str, id_len);
  out->id[id_len] = '\0';

  out->len = (uint8_t)(data_len / 2);
  memset(out->bytes, 0, sizeof(out->bytes)); // unused bytes are ""
  for (size_t i = 0; i < out->len; i++) {
    memcpy(out->bytes[i], data + 2 * i, 2);
  }
  return 1;
}

int parse_fields(char *fields[], Data *out) {
  size_t n = 0;
  while (fields[n] != NULL) {
    n++;
  }
  if (n < 3 || n > 4 || (n == 4 && strcmp(fields[3], "R") != 0)) {
    return 0;
  }

  // timestamp must be a number wrapped in parentheses
  if (!startswith(fields[0], "(") || !endswith(fields[0], ")")) {
    return 0;
  }
  char timestamp[32];
  if (strlen(fields[0]) >= sizeof(timestamp)) {
    return 0;
  }
  strip(fields[0], timestamp, "()");
  char *rest;
  out->u_time = strtod(timestamp, &rest);
  if (rest == timestamp || *rest != '\0') {
    return 0;
  }

  if (strlen(fields[1]) >= sizeof(out->operation) ||
      !parse_frame(fields[2], &out->frame)) {
    return 0;
  }
  strcpy(out->operation, fields[1]);

  out->is_received = n == 4;
  return 1;
}
