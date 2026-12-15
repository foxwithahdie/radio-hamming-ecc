#pragma once

#include "frame.h"
#include "packet.h"
#include <stddef.h>
#include <stdint.h>

#define RECEIVER_BUFFER_SIZE (FRAME_SIZE * 4)

// Collects bytes from the radio until whole frames have arrived. The radio
// hands bytes over in whatever pieces it likes: a frame can be split across
// reads, and one read can hold the end of one frame and the start of the next.
typedef struct receiver_t {
  int fd; // from serial_open
  uint8_t buffer[RECEIVER_BUFFER_SIZE];
  size_t have; // bytes in buffer
} Receiver;

// Running totals over every frame decoded so far
typedef struct receiver_stats_t {
  size_t frames;     // frames received
  size_t bad;        // frames whose packet made no sense after decoding
  size_t jumps;      // times the sequence number didn't go up by exactly 1
  size_t codewords;  // codewords received
  size_t damaged;    // codewords that arrived with bit errors
  int last_sequence; // -1 until the first good packet
} ReceiverStats;

// Start a receiver on a port opened with serial_open
void receiver_init(Receiver *rx, int fd);

// Get the next frame's ENCODED_SIZE encoded bytes (without the sync bytes)
// into encoded. Returns 1 for a frame, 0 if no whole frame arrived within the
// port's 1 s timeout, or -1 if reading failed.
int receiver_next(Receiver *rx, uint8_t *encoded);

// The bits that decoding changed in one received codeword: 0 if it arrived
// clean, otherwise the bit Hamming(7,4) fixed. With two or more flipped bits it
// "fixes" the wrong one and can't tell, so this can't either.
uint8_t codeword_fixed_bits(uint8_t codeword);

void receiver_stats_init(ReceiverStats *stats);

// Decode a frame's encoded bytes into packet and add the frame to stats.
// Returns 0 if the packet doesn't make sense (counted in stats->bad).
int receiver_decode(const uint8_t *encoded, Packet *packet,
                    ReceiverStats *stats);
