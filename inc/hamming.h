#pragma once

#include "packet.h"
#include <stdint.h>

#define ENCODED_SIZE (PACKET_SIZE * 2) // one codeword per nibble

// The bytes of one Hamming(7,4) encoded packet
typedef uint8_t EncodedBytes[ENCODED_SIZE];

// Encode the low 4 bits of nibble into a 7-bit codeword. The top bit is 0.
uint8_t hamming_encode(uint8_t nibble);

// Encode the PACKET_SIZE bytes of in into the ENCODED_SIZE bytes of out,
// two codewords per byte.
void encode_packet(const uint8_t *in, uint8_t *out);

uint8_t hamming_decode(uint8_t encoded_value);

void decode_packet(const uint8_t *in, uint8_t *out);
