#include "hamming.h"

uint8_t hamming_encode(uint8_t nibble) {
  uint8_t encoded_val = 0b0000000;
  // chose generator polynomial
  // create encoding by splitting up nibble and parity (parity 1 2 4)
  // p1 = d1, d2, d4
  // p2 = d1, d3, d4
  // p3 = d2, d3, d4

  // create val from encoded value
  // p1 p2 d1 p3 d2 d3 d4

  return encoded_val;
}

uint8_t hamming_decode(uint8_t encoded_value) {
  uint8_t nibble = 0b0000;

  // check 1
  // s1 (first parity bit) checks 1 3 5 7
  // s1 = 1 3 5 7
  // s2 = 2 3 6 7
  // s3 = 4 5 6 7
  // merge together as a number
  // read together, a position has failed.
  // flip position
  // set nibble to 3 5 6 7

  return nibble;
}

void encode_packet(const uint8_t *in, uint8_t *out) {
  // loop
  // for each byte in in (use PACKET_SIZE)
  // split into 2 nibbles
  // call hamming encode on both nibbles
  // put two bytes into out
  // TODO
}

void decode_packet(const uint8_t *in, uint8_t *out) {
  // in is the encoded 7 bit values
  // loop (use ENCODED SIZE)
  // for each 2 bytes
  // call hamming decode on lo byte and hi byte
  // merge nibbles together into byte
  // drop byte in out (loop var / 2)
  // TODO
}
