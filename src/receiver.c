#include "receiver.h"
#include "hamming.h"
#include "serial_port.h"
#include <string.h>

void receiver_init(Receiver *rx, int fd)
{
  rx->fd = fd;
  rx->have = 0;
}

// Index of the first SYNC_BYTE_1 SYNC_BYTE_2 pair in buf, or len if none.
// Encoded bytes always have their top bit clear and both sync bytes have it
// set, so data can't be mistaken for a sync pair.
static size_t find_sync(const uint8_t *buf, size_t len)
{
  for (size_t i = 0; i + 1 < len; i++)
  {
    if (buf[i] == SYNC_BYTE_1 && buf[i + 1] == SYNC_BYTE_2)
    {
      return i;
    }
  }
  return len;
}

// Move one whole frame out of the buffer, if there is one
static int take_frame(Receiver *rx, uint8_t *encoded)
{
  size_t start = find_sync(rx->buffer, rx->have);
  if (start == rx->have)
  {
    // No sync pair. Drop it all, but keep a last SYNC_BYTE_1: its SYNC_BYTE_2
    // may come in the next read
    size_t keep = rx->have > 0 && rx->buffer[rx->have - 1] == SYNC_BYTE_1;
    memmove(rx->buffer, rx->buffer + rx->have - keep, keep);
    rx->have = keep;
    return 0;
  }

  // Drop anything before the sync pair: it's part of a frame we missed
  memmove(rx->buffer, rx->buffer + start, rx->have - start);
  rx->have -= start;
  if (rx->have < FRAME_SIZE)
  {
    return 0; // the rest of the frame hasn't arrived yet
  }

  memcpy(encoded, rx->buffer + SYNC_SIZE, ENCODED_SIZE);
  memmove(rx->buffer, rx->buffer + FRAME_SIZE, rx->have - FRAME_SIZE);
  rx->have -= FRAME_SIZE;
  return 1;
}

int receiver_next(Receiver *rx, uint8_t *encoded)
{
  // A frame may already be waiting from an earlier read
  if (take_frame(rx, encoded))
  {
    return 1;
  }

  // take_frame leaves less than FRAME_SIZE behind, so there's always room
  ssize_t n = serial_read(rx->fd, rx->buffer + rx->have,
                          RECEIVER_BUFFER_SIZE - rx->have);
  if (n == -1)
  {
    return -1;
  }
  rx->have += n;
  return take_frame(rx, encoded);
}

uint8_t codeword_fixed_bits(uint8_t codeword)
{
  // re-encoding what it decodes to gives the codeword with the error fixed
  return codeword ^ hamming_encode(hamming_decode(codeword));
}

void receiver_stats_init(ReceiverStats *stats)
{
  *stats = (ReceiverStats){.last_sequence = -1};
}

int receiver_decode(const uint8_t *encoded, Packet *packet,
                    ReceiverStats *stats)
{
  stats->frames++;
  stats->codewords += ENCODED_SIZE;
  for (size_t i = 0; i < ENCODED_SIZE; i++)
  {
    stats->damaged += codeword_fixed_bits(encoded[i]) != 0;
  }

  PacketBytes decoded;
  decode_packet(encoded, decoded);
  if (!unpack_packet(decoded, packet))
  {
    stats->bad++;
    return 0;
  }

  // A jump means packets went missing, or the sequence byte itself had two bit
  // errors, which Hamming(7,4) can't fix. There's no way to tell which, so
  // count jumps rather than guess at lost packets.
  // uint8_t math, so 255 -> 0 is not a jump.
  if (stats->last_sequence != -1 &&
      packet->sequence != (uint8_t)(stats->last_sequence + 1))
  {
    stats->jumps++;
  }
  stats->last_sequence = packet->sequence;
  return 1;
}
