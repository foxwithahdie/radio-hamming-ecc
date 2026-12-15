#include "frame.h"
#include <string.h>

void build_frame(const uint8_t *encoded, uint8_t *out) {
  out[0] = SYNC_BYTE_1;
  out[1] = SYNC_BYTE_2;
  memcpy(out + SYNC_SIZE, encoded, ENCODED_SIZE);
}
