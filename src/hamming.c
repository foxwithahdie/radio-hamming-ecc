#include "hamming.h"

uint8_t hamming_encode(uint8_t nibble)
{
  uint8_t d1 = (nibble >> 3) & 1;
  uint8_t d2 = (nibble >> 2) & 1;
  uint8_t d3 = (nibble >> 1) & 1;
  uint8_t d4 = nibble & 1;

  uint8_t p1 = d1 ^ d2 ^ d4;
  uint8_t p2 = d1 ^ d3 ^ d4;
  uint8_t p3 = d2 ^ d3 ^ d4;

  // create encoding by splitting up nibble and parity (parity 1 2 4)
  // organization -> to allow for p1, p2, p3 to have different combinations to
  // check all values p1 = d1, d2, d4 p2 = d1, d3, d4 p3 = d2, d3, d4 d1 d2 d3
  // d4
  // create val from encoded value
  // p1 p2 d1 p3 d2 d3 d4
  uint8_t encoded_val = (p1 << 6) | (p2 << 5) | (d1 << 4) | (p3 << 3) |
                        (d2 << 2) | (d3 << 1) | d4;

  return encoded_val;
}

uint8_t hamming_decode(uint8_t encoded_value)
{
  uint8_t temp = encoded_value;

  // check 1
  // s1 (first parity bit) checks 1 3 5 7
  uint8_t s1 =
      ((temp >> 6) & 1) ^ ((temp >> 4) & 1) ^ ((temp >> 2) & 1) ^ (temp & 1);
  uint8_t s2 =
      ((temp >> 5) & 1) ^ ((temp >> 4) & 1) ^ ((temp >> 1) & 1) ^ (temp & 1);
  uint8_t s3 =
      ((temp >> 3) & 1) ^ ((temp >> 2) & 1) ^ ((temp >> 1) & 1) ^ (temp & 1);

  uint8_t error_check_integer = (s3 << 2) | (s2 << 1) | s1;
  if (error_check_integer != 0)
  {
    temp ^=
        1 << (7 - error_check_integer); // idea is flip error_check_integer bit
  }

  uint8_t d1 = (temp >> 4) & 1;
  uint8_t d2 = (temp >> 2) & 1;
  uint8_t d3 = (temp >> 1) & 1;
  uint8_t d4 = temp & 1;
  uint8_t nibble = (d1 << 3) | (d2 << 2) | (d3 << 1) | d4;
  // s1 = 1 3 5 7
  // s2 = 2 3 6 7
  // s3 = 4 5 6 7
  // merge together as a number
  // read together, a position has failed.
  // flip position
  // set nibble to 3 5 6 7

  return nibble;
}

void encode_packet(const uint8_t *in, uint8_t *out)
{
  // loop
  for (uint8_t i = 0; i < PACKET_SIZE; i++)
  {
    uint8_t curr_byte = in[i];

    uint8_t nibble_hi = (curr_byte >> 4);
    uint8_t nibble_lo = (curr_byte & 0x0F);

    uint8_t hi_encoded = hamming_encode(nibble_hi);
    uint8_t lo_encoded = hamming_encode(nibble_lo);

    out[2 * i] = hi_encoded;
    out[2 * i + 1] = lo_encoded;
  }
  // for each byte in in (use PACKET_SIZE)
  // split into 2 nibbles
  // call hamming encode on both nibbles
  // put two bytes into out
  // TODO
}

void decode_packet(const uint8_t *in, uint8_t *out)
{
  for (uint8_t i = 0; i < ENCODED_SIZE; i += 2)
  {
    uint8_t encoded_hi = in[i];
    uint8_t encoded_lo = in[i + 1];

    uint8_t nibble_hi = hamming_decode(encoded_hi);
    uint8_t nibble_lo = hamming_decode(encoded_lo);

    uint8_t combined_byte = (nibble_hi << 4) | (nibble_lo);

    out[i / 2] = combined_byte;
  }
  // in is the encoded 7 bit values
  // loop (use ENCODED SIZE)
  // for each 2 bytes
  // call hamming decode on lo byte and hi byte
  // merge nibbles together into byte
  // drop byte in out (loop var / 2)
  // TODO
}
