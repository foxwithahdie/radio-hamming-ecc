#include "config_parser.h"
#include "dbc_parser.h"
#include "error_injector.h"
#include "frame.h"
#include "hamming.h"
#include "log_parser.h"
#include "packet.h"
#include "serial_port.h"
#include "telemetry.h"
#include "string_methods.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SERIAL_PORT "/dev/ttyUSB0"
#define BIT_ERROR_RATE 0.01
#define RANDOM_SEED 42

int main(void)
{

  size_t lines = 0;

  FILE *file_ptr;
  WITH(file_ptr, "data/mk7_17.log", "r", {
    char line[512];

    while (fgets(line, sizeof(line), file_ptr))
    {
      lines++;
    }
  });

  Data *data_list = malloc(sizeof(*data_list) * lines);
  if (data_list == NULL && lines > 0)
  {
    perror("malloc");
    return 1;
  }
  size_t count_parsed = 0; // entries filled in data_list
  size_t count_skipped = 0;

  WITH(file_ptr, "data/mk7_17.log", "r", {
    char line[512];
    for (size_t i = 0; i < lines; i++)
    {
      if (fgets(line, sizeof(line), file_ptr) == NULL)
      {
        break;
      }
      line[strcspn(line, "\r\n")] = '\0'; // works with LF or CRLF endings

      size_t alloc_size = split_alloc_size(line, " ");
      char **strings = malloc(sizeof(*strings) * alloc_size);
      if (strings == NULL)
      {
        perror("malloc");
        break;
      }
      split(line, strings, " ");

      if (parse_fields(strings, &data_list[count_parsed]))
      {
        count_parsed++;
      }
      else
      {
        count_skipped++;
      }

      for (size_t j = 0; strings[j] != NULL; j++)
      {
        free(strings[j]);
      }
      free(strings);
    }
  });

  printf("parsed %zu lines, skipped %zu\n", count_parsed, count_skipped);

  DBC dbc;
  Config config;
  if (!parse_dbc("data/mkvi.dbc", &dbc) ||
      !parse_config("data/config.yml", &config))
  {
    free(data_list);
    return 1;
  }
  size_t missing = verify_config(&config, &dbc);
  printf("config: %zu entries, %zu found in the DBC, %zu missing\n",
         config.entry_count, config.entry_count - missing, missing);

  // What can be sent: one Channel per configured signal
  ChannelList channels;
  if (!build_channels(&channels, &config, &dbc))
  {
    free(data_list);
    return 1;
  }

  // The decoded values: one Sample per value, like data_list has one Data per
  // line. sample_list[i].channel says which channel it belongs to.
  size_t sample_count = 0;
  Sample *sample_list =
      decode_samples(&channels, data_list, count_parsed, &sample_count);
  free(data_list); // everything needed is in channels and sample_list now
  if (sample_list == NULL)
  {
    return 1;
  }

  printf("%zu channels, %zu samples\n\n", channels.channel_count,
         sample_count);
  print_channels(stdout, &channels);
  printf("\n");
  print_samples(stdout, &channels, sample_list,
                sample_count < 10 ? sample_count : 10);
  if (write_samples_csv("build/decoded.csv", &channels, sample_list,
                        sample_count))
  {
    printf("\nall samples written to build/decoded.csv\n");
  }

  // packets[i] is the PACKET_SIZE bytes of packet i
  size_t packet_count = 0;
  PacketBytes *packets =
      pack_samples(sample_list, sample_count, &packet_count);
  double start_time = sample_count > 0 ? sample_list[0].time : 0;
  free(sample_list);
  if (packets == NULL)
  {
    return 1;
  }
  printf("\n%zu packets of %d bytes\n", packet_count, PACKET_SIZE);

  // encoded[i] is the ENCODED_SIZE bytes of packets[i]
  EncodedBytes *encoded = calloc(packet_count, sizeof(*encoded));
  if (encoded == NULL && packet_count > 0)
  {
    perror("calloc");
    free(packets);
    return 1;
  }
  for (size_t i = 0; i < packet_count; i++)
  {
    encode_packet(packets[i], encoded[i]);
  }

  printf("first packet encoded:");
  for (size_t i = 0; packet_count > 0 && i < ENCODED_SIZE; i++)
  {
    printf(" %02X", encoded[0][i]);
  }
  printf("\n");

  srand(RANDOM_SEED);
  size_t flipped = 0;
  size_t damaged_packets = 0;
  size_t wrong_packets = 0;
  for (size_t i = 0; i < packet_count; i++)
  {
    size_t packet_flips =
        inject_errors(encoded[i], ENCODED_SIZE, BIT_ERROR_RATE);
    flipped += packet_flips;
    damaged_packets += packet_flips > 0;

    PacketBytes decoded;
    decode_packet(encoded[i], decoded);
    wrong_packets += memcmp(decoded, packets[i], PACKET_SIZE) != 0;
  }
  free(packets);

  printf("\nbit error rate %g: flipped %zu bits\n", BIT_ERROR_RATE, flipped);
  printf("%zu of %zu packets damaged, %zu fully repaired, %zu still wrong\n",
         damaged_packets, packet_count, damaged_packets - wrong_packets,
         wrong_packets);

  if (packet_count > 0)
  {
    PacketBytes decoded;
    Packet packet;
    Sample received[PACKET_SAMPLES];
    decode_packet(encoded[0], decoded);
    if (unpack_packet(decoded, &packet))
    {
      size_t received_count =
          unpack_samples(&packet, &channels, start_time, received);
      printf("\nfirst packet decoded:\n");
      print_samples(stdout, &channels, received, received_count);
      printf("\n");
    }
  }

  int fd = serial_open(SERIAL_PORT);
  if (fd == -1)
  {
    free(encoded);
    return 1;
  }
  size_t sent = 0;
  for (; sent < packet_count; sent++)
  {
    FrameBytes frame;
    build_frame(encoded[sent], frame);
    if (serial_write(fd, frame, FRAME_SIZE) == -1)
    {
      break;
    }
  }
  serial_close(fd);
  printf("sent %zu of %zu packets to %s\n", sent, packet_count, SERIAL_PORT);

  free(encoded);
  return sent == packet_count ? 0 : 1;
}