#include "error_injector.h"
#include <stdlib.h>

#define CODEWORD_BITS 7

size_t inject_errors(uint8_t *codewords, size_t len, double bit_error_rate) {
  size_t flipped = 0;
  for (size_t i = 0; i < len; i++) {
    for (int bit = 0; bit < CODEWORD_BITS; bit++) {
      if (rand() / (RAND_MAX + 1.0) < bit_error_rate) {
        codewords[i] ^= 1 << bit;
        flipped++;
      }
    }
  }
  return flipped;
}
