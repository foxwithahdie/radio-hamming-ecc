#include "config_parser.h"
#include "dbc_parser.h"
#include "frame.h"
#include "hamming.h"
#include "packet.h"
#include "serial_port.h"
#include "telemetry.h"
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define SERIAL_PORT "/dev/ttyUSB0"
#define LOG_PATH "build/received.csv"
#define BUFFER_SIZE (FRAME_SIZE * 4)

// Cleared by Ctrl+C, so the receive loop can stop and clean up
static volatile sig_atomic_t running = 1;

static void stop(int signal_number)
{
  (void)signal_number;
  running = 0;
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

// How many of the ENCODED_SIZE codewords in encoded arrived damaged: decoding
// then re-encoding a clean codeword gives it back unchanged. One flipped bit
// gets fixed; two get "fixed" to the wrong value, so this can't tell those
// apart.
static size_t count_damaged(const uint8_t *encoded)
{
  size_t damaged = 0;
  for (size_t i = 0; i < ENCODED_SIZE; i++)
  {
    damaged += hamming_encode(hamming_decode(encoded[i])) != encoded[i];
  }
  return damaged;
}

// Print one packet's samples and append them to the CSV log
static void show_samples(FILE *log, const ChannelList *channels,
                         const Packet *packet, const Sample *samples,
                         size_t count)
{
  printf("packet %3u  t=%.3f s  %zu samples\n", packet->sequence,
         packet->time_ms / 1000.0, count);
  for (size_t i = 0; i < count; i++)
  {
    const Sample *s = &samples[i];
    const Channel *ch = &channels->channels[s->channel];
    printf("  %-26s  %14.6g  %s\n", ch->signal.name, s->value,
           ch->signal.unit);
    // same columns as write_samples_csv
    fprintf(log, "%.6f,%u,0x%03X,%s,%s,%lld,%.10g,\"%s\"\n", s->time,
            s->channel, ch->message_id, ch->message, ch->signal.name,
            (long long)s->raw, s->value, ch->signal.unit);
  }
  fflush(log); // so the log is up to date even if the program is killed
}

int main(int argc, char *argv[])
{
  // optional: a different port, e.g. ./ground-station-ecc /dev/ttyUSB1
  const char *port = argc > 1 ? argv[1] : SERIAL_PORT;

  DBC dbc;
  Config config;
  if (!parse_dbc("data/mkvi.dbc", &dbc) ||
      !parse_config("data/config.yml", &config))
  {
    return 1;
  }
  verify_config(&config, &dbc);

  // Samples only carry a channel index, so this must be the same list the Pi
  // built: same config, same DBC
  ChannelList channels;
  if (!build_channels(&channels, &config, &dbc))
  {
    return 1;
  }
  printf("%zu channels\n", channels.channel_count);

  FILE *log = fopen(LOG_PATH, "w");
  if (log == NULL)
  {
    perror(LOG_PATH);
    return 1;
  }
  fprintf(log, "time,channel,id,message,signal,raw,value,unit\n");

  int fd = serial_open(port);
  if (fd == -1)
  {
    fclose(log);
    return 1;
  }
  signal(SIGINT, stop);
  printf("listening on %s, Ctrl+C to stop\n\n", port);

  // Bytes come in whatever pieces the radio delivers them, so collect them
  // here until a whole frame has arrived
  uint8_t buffer[BUFFER_SIZE];
  size_t have = 0;

  size_t frames = 0;
  size_t jumps = 0;   // times the sequence number didn't go up by exactly 1
  size_t damaged = 0; // codewords that arrived with bit errors
  size_t bad = 0;     // frames whose packet didn't make sense after decoding
  int last_sequence = -1;

  while (running)
  {
    ssize_t n = serial_read(fd, buffer + have, BUFFER_SIZE - have);
    if (n == -1)
    {
      break;
    }
    have += n;

    // Handle every whole frame in the buffer
    while (1)
    {
      size_t start = find_sync(buffer, have);
      if (start == have)
      {
        // No sync pair. Drop it all, but keep a last SYNC_BYTE_1: its
        // SYNC_BYTE_2 may come in the next read
        size_t keep = have > 0 && buffer[have - 1] == SYNC_BYTE_1;
        memmove(buffer, buffer + have - keep, keep);
        have = keep;
        break;
      }

      // Drop anything before the sync pair: it's part of a frame we missed
      memmove(buffer, buffer + start, have - start);
      have -= start;
      if (have < FRAME_SIZE)
      {
        break; // wait for the rest of the frame
      }

      const uint8_t *encoded = buffer + SYNC_SIZE;
      damaged += count_damaged(encoded);

      PacketBytes decoded;
      decode_packet(encoded, decoded);

      Packet packet;
      if (unpack_packet(decoded, &packet))
      {
        // A jump means packets went missing, or the sequence byte itself had
        // two bit errors, which Hamming(7,4) can't fix. There's no way to
        // tell which, so count jumps rather than guess at lost packets.
        // uint8_t math, so 255 -> 0 is not a jump.
        if (last_sequence != -1 &&
            packet.sequence != (uint8_t)(last_sequence + 1))
        {
          jumps++;
        }
        last_sequence = packet.sequence;

        // start_time 0: times are seconds since the start of the Pi's log
        Sample received[PACKET_SAMPLES];
        size_t count = unpack_samples(&packet, &channels, 0, received);
        show_samples(log, &channels, &packet, received, count);
      }
      else
      {
        bad++;
      }
      frames++;

      memmove(buffer, buffer + FRAME_SIZE, have - FRAME_SIZE);
      have -= FRAME_SIZE;
    }
  }

  serial_close(fd);
  fclose(log);

  printf("\n%zu frames received, %zu bad, %zu sequence jumps\n", frames, bad,
         jumps);
  printf("%zu codewords arrived with bit errors\n", damaged);
  printf("samples logged to %s\n", LOG_PATH);
  return 0;
}
