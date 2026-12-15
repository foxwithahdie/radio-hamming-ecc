#include "packet.h"
#include <stdio.h>
#include <stdlib.h>

void pack_packet(const Packet *packet, uint8_t *out) {
  *out++ = packet->sequence;

  *out++ = packet->time_ms & 0xFF;
  *out++ = (packet->time_ms >> 8) & 0xFF;
  *out++ = (packet->time_ms >> 16) & 0xFF;
  *out++ = (packet->time_ms >> 24) & 0xFF;

  *out++ = packet->count;

  for (int i = 0; i < PACKET_SAMPLES; i++) {
    PacketSample sample = {0};
    if (i < packet->count) {
      sample = packet->samples[i];
    }
    *out++ = sample.channel;
    *out++ = sample.raw & 0xFF;
    *out++ = (sample.raw >> 8) & 0xFF;
  }
}

PacketBytes *pack_samples(const Sample *samples, size_t sample_count,
                          size_t *packet_count) {
  // round up, so leftover samples get a packet of their own
  size_t count = (sample_count + PACKET_SAMPLES - 1) / PACKET_SAMPLES;
  PacketBytes *packets = malloc(sizeof(*packets) * (count > 0 ? count : 1));
  if (packets == NULL) {
    perror("malloc");
    *packet_count = 0;
    return NULL;
  }

  for (size_t p = 0; p < count; p++) {
    const Sample *group = &samples[p * PACKET_SAMPLES];
    size_t left = sample_count - p * PACKET_SAMPLES;

    Packet packet = {0};
    packet.sequence = (uint8_t)p;
    packet.time_ms = (uint32_t)((group[0].time - samples[0].time) * 1000);
    packet.count = left < PACKET_SAMPLES ? left : PACKET_SAMPLES;
    for (size_t i = 0; i < packet.count; i++) {
      packet.samples[i].channel = (uint8_t)group[i].channel;
      packet.samples[i].raw = (uint16_t)group[i].raw;
    }
    pack_packet(&packet, packets[p]);
  }

  *packet_count = count;
  return packets;
}

int unpack_packet(const uint8_t *in, Packet *out) {
  out->sequence = in[0];
  out->time_ms = (uint32_t)in[1] | ((uint32_t)in[2] << 8) |
                 ((uint32_t)in[3] << 16) | ((uint32_t)in[4] << 24);
  out->count = in[5];

  const uint8_t *next = in + 6;
  for (int i = 0; i < PACKET_SAMPLES; i++) {
    out->samples[i].channel = next[0];
    out->samples[i].raw = (uint16_t)(next[1] | (next[2] << 8));
    next += 3;
  }

  return out->count <= PACKET_SAMPLES;
}

size_t unpack_samples(const Packet *packet, const ChannelList *channels,
                      double start_time, Sample *out) {
  size_t count = 0;
  for (size_t i = 0; i < packet->count && i < PACKET_SAMPLES; i++) {
    PacketSample sample = packet->samples[i];
    if (sample.channel >= channels->channel_count) {
      continue;
    }
    const Signal *sig = &channels->channels[sample.channel].signal;
    int64_t raw = sig->is_signed ? (int16_t)sample.raw : sample.raw;

    out[count++] = (Sample){
        .time = start_time + packet->time_ms / 1000.0,
        .channel = sample.channel,
        .raw = raw,
        .value = (double)raw * sig->factor + sig->offset,
    };
  }
  return count;
}
