#pragma once

#include "config_parser.h"
#include "dbc_parser.h"
#include "log_parser.h"
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

// Everything that will be sent, in two parts:
//
//   ChannelList: the signals the config allows AND the DBC defines, in config
//                order. Describes what a value means. Sent once.
//   Sample *:    every decoded value, in log order, like data_list. Each one
//                names its channel by index instead of by string, so it stays
//                small. Look the rest up with channels.channels[s.channel].
//
// None of these structs hold pointers, so a copy carries everything with it.
// To serialize, write the fields one at a time in a fixed order: don't
// fwrite/memcpy whole structs, because the compiler adds padding between
// fields and that differs between machines.

#define TELEMETRY_MAX_CHANNELS 64

// One signal that can be sent
typedef struct channel_t {
  uint16_t index;               // position in ChannelList.channels
  uint32_t message_id;          // CAN ID of the message carrying it
  char message[64];             // message name from the DBC
  char section[64];             // config section, e.g. "Shutdown Nodes"
  char processing_function[64]; // from the config, "" if none
  Signal signal; // name, unit, bit position, factor, offset from the DBC
} Channel;

// One decoded value
typedef struct sample_t {
  double time;      // seconds since 1970, from the log
  uint16_t channel; // index into ChannelList.channels
  int64_t raw;      // the integer in the frame, sign-extended
  double value;     // raw * factor + offset
} Sample;

typedef struct channel_list_t {
  Channel channels[TELEMETRY_MAX_CHANNELS];
  size_t channel_count;
} ChannelList;

// Fill out->channels from the config entries that verify_config found.
// Groups (messages) are not channels; their nested signals are.
// Returns 0 if there are more than TELEMETRY_MAX_CHANNELS.
int build_channels(ChannelList *out, const Config *cfg, const DBC *dbc);

// Decode every frame into a malloc'd array of samples, one per channel value.
// Sets *sample_count. Returns NULL if memory runs out. Free it with free().
Sample *decode_samples(const ChannelList *channels, const Data *frames,
                       size_t frame_count, size_t *sample_count);

// Print the channel list
void print_channels(FILE *out, const ChannelList *channels);

// Print the first count samples as an aligned table
void print_samples(FILE *out, const ChannelList *channels,
                   const Sample *samples, size_t count);

// Write samples as CSV. Returns 0 if the file can't be opened.
int write_samples_csv(const char *path, const ChannelList *channels,
                      const Sample *samples, size_t count);
