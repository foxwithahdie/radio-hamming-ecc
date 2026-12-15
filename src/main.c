#include "config_parser.h"
#include "dbc_parser.h"
#include "hamming.h"
#include "log_parser.h"
#include "packet.h"
#include "telemetry.h"
#include "string_methods.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(void) {

  size_t lines = 0;

  FILE *file_ptr;
  WITH(file_ptr, "data/mk7_17.log", "r", {
    char line[512];

    while (fgets(line, sizeof(line), file_ptr)) {
      lines++;
    }
  });

  Data *data_list = malloc(sizeof(*data_list) * lines);
  if (data_list == NULL && lines > 0) {
    perror("malloc");
    return 1;
  }
  size_t count_parsed = 0; // entries filled in data_list
  size_t count_skipped = 0;

  WITH(file_ptr, "data/mk7_17.log", "r", {
    char line[512];
    for (size_t i = 0; i < lines; i++) {
      if (fgets(line, sizeof(line), file_ptr) == NULL) {
        break;
      }
      line[strcspn(line, "\n")] = '\0';

      size_t alloc_size = split_alloc_size(line, " ");
      char **strings = malloc(sizeof(*strings) * alloc_size);
      if (strings == NULL) {
        perror("malloc");
        break;
      }
      split(line, strings, " ");

      if (parse_fields(strings, &data_list[count_parsed])) {
        count_parsed++;
      } else {
        count_skipped++;
      }

      for (size_t j = 0; strings[j] != NULL; j++) {
        free(strings[j]);
      }
      free(strings);
    }
  });

  printf("parsed %zu lines, skipped %zu\n", count_parsed, count_skipped);

  DBC dbc;
  Config config;
  if (!parse_dbc("data/mkvi.dbc", &dbc) ||
      !parse_config("data/config.yml", &config)) {
    free(data_list);
    return 1;
  }
  size_t missing = verify_config(&config, &dbc);
  printf("config: %zu entries, %zu found in the DBC, %zu missing\n",
         config.entry_count, config.entry_count - missing, missing);

  // What can be sent: one Channel per configured signal
  ChannelList channels;
  if (!build_channels(&channels, &config, &dbc)) {
    free(data_list);
    return 1;
  }

  // The decoded values: one Sample per value, like data_list has one Data per
  // line. sample_list[i].channel says which channel it belongs to.
  size_t sample_count = 0;
  Sample *sample_list =
      decode_samples(&channels, data_list, count_parsed, &sample_count);
  free(data_list); // everything needed is in channels and sample_list now
  if (sample_list == NULL) {
    return 1;
  }

  printf("%zu channels, %zu samples\n\n", channels.channel_count,
         sample_count);
  print_channels(stdout, &channels);
  printf("\n");
  print_samples(stdout, &channels, sample_list,
                sample_count < 10 ? sample_count : 10);
  if (write_samples_csv("build/decoded.csv", &channels, sample_list,
                        sample_count)) {
    printf("\nall samples written to build/decoded.csv\n");
  }

  // packets[i] is the PACKET_SIZE bytes of packet i
  size_t packet_count = 0;
  PacketBytes *packets =
      pack_samples(sample_list, sample_count, &packet_count);
  free(sample_list);
  if (packets == NULL) {
    return 1;
  }
  printf("\n%zu packets of %d bytes\n", packet_count, PACKET_SIZE);

  // encoded[i] is the ENCODED_SIZE bytes of packets[i]
  EncodedBytes *encoded = calloc(packet_count, sizeof(*encoded));
  if (encoded == NULL && packet_count > 0) {
    perror("calloc");
    free(packets);
    return 1;
  }
  for (size_t i = 0; i < packet_count; i++) {
    encode_packet(packets[i], encoded[i]);
  }
  free(packets);

  printf("first packet encoded:");
  for (size_t i = 0; packet_count > 0 && i < ENCODED_SIZE; i++) {
    printf(" %02X", encoded[0][i]);
  }
  printf("\n");

  // send encoded here

  free(encoded);
  return 0;
}