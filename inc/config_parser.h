#pragma once

#include "dbc_parser.h"
#include <stddef.h>
#include <stdint.h>

#define CONFIG_MAX_ENTRIES 128
#define CONFIG_MAX_SECTIONS 8

typedef struct config_entry_t {
  char name[64];
  char message[64];             // parent group for nested entries, else ""
  char processing_function[64]; // "" if none
  uint8_t is_group;             // a message with signals nested under it
  size_t section;               // index into Config.sections
  size_t line;                  // line in config.yml, for error messages

  // filled in by verify_config
  uint8_t found;       // exists in the DBC (and in its group, if nested)
  uint32_t message_id; // the DBC message that carries it
} ConfigEntry;

typedef struct config_t {
  ConfigEntry entries[CONFIG_MAX_ENTRIES];
  size_t entry_count;
  char sections[CONFIG_MAX_SECTIONS][64]; // from the comment after each ---
  size_t section_count;
} Config;

// Read config.yml into out. Returns 1 on success, 0 if the file can't be read
// or has more entries or sections than the limits above.
int parse_config(const char *path, Config *out);

// Look up every entry in dbc and set found and message_id.
// Prints each problem to stderr. Returns how many entries are missing.
size_t verify_config(Config *cfg, const DBC *dbc);
