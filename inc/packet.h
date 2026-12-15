#pragma once

#include "telemetry.h"
#include <stddef.h>
#include <stdint.h>

#define PACKET_SAMPLES 8
#define PACKET_SIZE 30 // 1 sequence + 4 time + 1 count + 8 samples * 3 bytes

// The bytes of one packed packet
typedef uint8_t PacketBytes[PACKET_SIZE];

// One sample as it is sent: the channel and its raw value
typedef struct packet_sample_t {
  uint8_t channel; // index into ChannelList.channels
  uint16_t raw;    // low 16 bits of Sample.raw
} PacketSample;

typedef struct packet_t {
  uint8_t sequence; // goes up by 1 per packet, wraps after 255
  uint32_t time_ms; // milliseconds since the start of the log
  uint8_t count;    // how many of samples are used, 0 to PACKET_SAMPLES
  PacketSample samples[PACKET_SAMPLES];
} Packet;

// Write packet into out, which must have room for PACKET_SIZE bytes.
// Numbers are written low byte first. Unused samples are written as zeros.
//
//   byte 0      sequence
//   bytes 1-4   time_ms
//   byte 5      count
//   bytes 6-29  samples, 3 bytes each: channel, raw low, raw high
void pack_packet(const Packet *packet, uint8_t *out);

// Split samples into packets of PACKET_SAMPLES and pack each one.
// Returns a malloc'd array where packets[i] is the PACKET_SIZE bytes of packet
// i, and sets *packet_count. The last packet may be partly full. Each packet
// takes the time of its first sample. Returns NULL if memory runs out.
// Free it with free().
PacketBytes *pack_samples(const Sample *samples, size_t sample_count,
                          size_t *packet_count);

// Read the PACKET_SIZE bytes of in back into out, the reverse of pack_packet.
// Returns 0 if the count byte is more than PACKET_SAMPLES (a damaged packet).
int unpack_packet(const uint8_t *in, Packet *out);

// Turn the used samples of packet back into Samples, written to out, which
// must have room for PACKET_SAMPLES. Each one's time is start_time plus the
// packet's time_ms, and its value is worked out from the channel's signal.
// Samples naming a channel that isn't in channels are skipped.
// Returns how many samples were written.
size_t unpack_samples(const Packet *packet, const ChannelList *channels,
                      double start_time, Sample *out);
