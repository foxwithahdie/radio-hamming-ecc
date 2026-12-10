#pragma once

#include <stddef.h>
#include <stdint.h>

// The file has 42 messages and 214 signals
#define DBC_MAX_MESSAGES 64
#define DBC_MAX_SIGNALS 256

typedef struct signal_t {
  char name[64];
  uint32_t start_bit;
  uint32_t size;        // width in bits
  uint8_t little_endian; // 1 for @1 (Intel), 0 for @0 (Motorola)
  uint8_t is_signed;     // 1 for -, 0 for +
  double factor;        // physical = raw * factor + offset
  double offset;
  double min;
  double max;
  char unit[32];
} Signal;

typedef struct message_t {
  uint32_t id; // decimal in the DBC, hex in the log
  char name[64];
  uint32_t length; // bytes
  size_t first_signal; // index of its first signal in DBC.signals
  size_t signal_count;
} Message;

// A message's signals are dbc.signals[msg.first_signal] to
// dbc.signals[msg.first_signal + msg.signal_count - 1]
typedef struct dbc_t {
  Message messages[DBC_MAX_MESSAGES];
  size_t message_count;
  Signal signals[DBC_MAX_SIGNALS];
  size_t signal_count;
} DBC;

// Read the BO_ and SG_ lines of a DBC file into out. Other lines are ignored.
// Returns 1 on success, 0 if the file can't be read or has more messages or
// signals than the limits above.
int parse_dbc(const char *path, DBC *out);

// The message with this ID, or NULL
const Message *find_message(const DBC *dbc, uint32_t id);
