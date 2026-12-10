#include "dbc_parser.h"
#include <stdio.h>
#include <string.h>

// How a DBC is read, for example:
//
//   BO_ 256 Measurement: 8 Vector__XXX
//    SG_ Voltage : 39|32@0- (1.5258789063e-05,0) [0|0] "V" Vector__XXX
//
// BO_ <id> <name>: <length> <sender> starts a message. Every SG_ line after it
// belongs to that message, until the next BO_.
//
// SG_ <name> : <start>|<size>@<order><sign> (<factor>,<offset>) [<min>|<max>]
//     "<unit>" <receivers>
//   order: 1 little-endian, 0 big-endian. sign: + unsigned, - signed.
//
// sscanf does the work: the punctuation in the format string must match the
// line, and the return value says how many fields were read.

static int add_message(DBC *dbc, const char *line) {
  Message msg = {0};
  if (sscanf(line, "BO_ %u %63[^:]: %u", &msg.id, msg.name, &msg.length) != 3) {
    fprintf(stderr, "dbc: bad message line: %s\n", line);
    return 1; // skip it, keep going
  }
  if (dbc->message_count >= DBC_MAX_MESSAGES) {
    fprintf(stderr, "dbc: more than %d messages\n", DBC_MAX_MESSAGES);
    return 0;
  }

  msg.first_signal = dbc->signal_count;
  dbc->messages[dbc->message_count++] = msg;
  return 1;
}

static int add_signal(DBC *dbc, const char *line) {
  if (dbc->message_count == 0) {
    fprintf(stderr, "dbc: signal before any message: %s\n", line);
    return 1;
  }
  Message *msg = &dbc->messages[dbc->message_count - 1];

  Signal sig = {0};
  char order, sign;
  // An empty unit ("") stops %[ from matching, so 10 fields is also fine
  int read = sscanf(line, " SG_ %63s : %u|%u@%c%c (%lf,%lf) [%lf|%lf] \"%31[^\"]",
                    sig.name, &sig.start_bit, &sig.size, &order, &sign,
                    &sig.factor, &sig.offset, &sig.min, &sig.max, sig.unit);
  if (read < 9 || (order != '0' && order != '1') ||
      (sign != '+' && sign != '-')) {
    fprintf(stderr, "dbc: bad signal line: %s\n", line);
    return 1;
  }
  sig.little_endian = order == '1';
  sig.is_signed = sign == '-';
  if (dbc->signal_count >= DBC_MAX_SIGNALS) {
    fprintf(stderr, "dbc: more than %d signals\n", DBC_MAX_SIGNALS);
    return 0;
  }

  // signals arrive right after their message, so they stay contiguous
  dbc->signals[dbc->signal_count++] = sig;
  msg->signal_count++;
  return 1;
}

int parse_dbc(const char *path, DBC *out) {
  out->message_count = 0;
  out->signal_count = 0;

  FILE *file = fopen(path, "r");
  if (file == NULL) {
    perror(path);
    return 0;
  }

  char line[1024];
  int ok = 1;
  while (ok && fgets(line, sizeof(line), file) != NULL) {
    line[strcspn(line, "\r\n")] = '\0'; // the file uses CRLF line endings

    if (strncmp(line, "BO_ ", 4) == 0) {
      ok = add_message(out, line);
    } else if (strncmp(line, " SG_ ", 5) == 0) {
      ok = add_signal(out, line);
    }
  }

  fclose(file);
  return ok;
}

const Message *find_message(const DBC *dbc, uint32_t id) {
  for (size_t i = 0; i < dbc->message_count; i++) {
    if (dbc->messages[i].id == id) {
      return &dbc->messages[i];
    }
  }
  return NULL;
}
