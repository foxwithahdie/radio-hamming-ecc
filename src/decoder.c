#include "decoder.h"

// How a signal is pulled out of a frame
//
// Bits are numbered 0-7 in byte 0 (bit 0 is the lowest), 8-15 in byte 1, etc.
//
// Little-endian (@1, Intel): start_bit is the signal's lowest bit. The
// signal's bit i is frame bit start_bit + i.
//
// Big-endian (@0, Motorola): start_bit is the signal's highest bit. Read
// downwards inside a byte; after bit 0 of a byte, continue at bit 7 of the next
// byte (so +15 from the current bit number).
//
// Signed signals are then sign-extended: if the top bit is set, every bit above
// it is set too, so a 12-bit 0xFFF becomes -1.
//
// Finally: value = raw * factor + offset.

static int bit_at(const uint8_t *data, size_t bit) {
  return (data[bit / 8] >> (bit % 8)) & 1;
}

int extract_raw(const uint8_t *data, size_t len, const Signal *sig,
                int64_t *raw) {
  if (sig->size == 0 || sig->size > 64) {
    return 0;
  }

  size_t total_bits = len * 8;
  uint64_t bits = 0;

  if (sig->little_endian) {
    if (sig->start_bit + sig->size > total_bits) {
      return 0;
    }
    for (uint32_t i = 0; i < sig->size; i++) {
      bits |= (uint64_t)bit_at(data, sig->start_bit + i) << i;
    }
  } else {
    size_t bit = sig->start_bit;
    for (uint32_t i = 0; i < sig->size; i++) {
      if (bit >= total_bits) {
        return 0;
      }
      bits = (bits << 1) | (uint64_t)bit_at(data, bit); // highest bit first
      bit = (bit % 8 == 0) ? bit + 15 : bit - 1;
    }
  }

  if (sig->is_signed && sig->size < 64 && (bits >> (sig->size - 1)) & 1) {
    bits |= ~(uint64_t)0 << sig->size;
  }
  *raw = (int64_t)bits;
  return 1;
}
