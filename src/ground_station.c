#include "config_parser.h"
#include "dbc_parser.h"
#include "packet.h"
#include "receiver.h"
#include "serial_port.h"
#include "telemetry.h"
#include <signal.h>
#include <stdint.h>
#include <stdio.h>

#define SERIAL_PORT "/dev/ttyUSB0"
#define LOG_PATH "build/received.csv"

// Cleared by Ctrl+C, so the receive loop can stop and clean up
static volatile sig_atomic_t running = 1;

static void stop(int signal_number)
{
  (void)signal_number;
  running = 0;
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

  Receiver rx;
  receiver_init(&rx, fd);
  ReceiverStats stats;
  receiver_stats_init(&stats);

  while (running)
  {
    uint8_t encoded[ENCODED_SIZE];
    int got = receiver_next(&rx, encoded);
    if (got == -1)
    {
      break;
    }
    if (got == 0)
    {
      continue; // nothing whole yet
    }

    Packet packet;
    if (receiver_decode(encoded, &packet, &stats))
    {
      // start_time 0: times are seconds since the start of the Pi's log
      Sample received[PACKET_SAMPLES];
      size_t count = unpack_samples(&packet, &channels, 0, received);
      show_samples(log, &channels, &packet, received, count);
    }
  }

  serial_close(fd);
  fclose(log);

  printf("\n%zu frames received, %zu bad, %zu sequence jumps\n", stats.frames,
         stats.bad, stats.jumps);
  printf("%zu codewords arrived with bit errors\n", stats.damaged);
  printf("samples logged to %s\n", LOG_PATH);
  return 0;
}
