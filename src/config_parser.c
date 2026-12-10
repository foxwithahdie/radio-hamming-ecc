#include "config_parser.h"
#include <stdio.h>
#include <string.h>

// How config.yml is read
//
// It uses a small part of YAML, so it is read line by line:
//
//   ---                    starts a new section; the comment after it names it
//   # Vehicle Values
//   pack_voltage:          a signal to send
//   max_temperature:
//     processing_function: convertVtoT   attaches to the entry above
//   internal_die_temp: convert_internal_die_temp   same, written inline
//   bms_core:              a message (group) when indented keys follow
//     bms_state:           a signal that must be in that message
//
// Blank lines and lines starting with # (other than a section name) are
// skipped, so "#pack_current:" is turned off.

static void trim_end(char *str) {
  size_t len = strlen(str);
  while (len > 0 && (str[len - 1] == ' ' || str[len - 1] == '\t' ||
                     str[len - 1] == '\r' || str[len - 1] == '\n')) {
    str[--len] = '\0';
  }
}

// Copy src into a dst of size bytes, cutting it short if needed
static void copy_str(char *dst, const char *src, size_t size) {
  snprintf(dst, size, "%s", src);
}

static ConfigEntry *find_entry(Config *cfg, const char *name,
                               const char *message) {
  for (size_t i = 0; i < cfg->entry_count; i++) {
    if (strcmp(cfg->entries[i].name, name) == 0 &&
        strcmp(cfg->entries[i].message, message) == 0) {
      return &cfg->entries[i];
    }
  }
  return NULL;
}

int parse_config(const char *path, Config *out) {
  out->entry_count = 0;
  out->section_count = 0;

  FILE *file = fopen(path, "r");
  if (file == NULL) {
    perror(path);
    return 0;
  }

  char line[256];
  size_t line_no = 0;
  int ok = 1;
  int want_section_name = 0;
  ConfigEntry *current = NULL; // entry that processing_function attaches to
  ConfigEntry *group = NULL;   // last top-level entry, parent of nested keys

  while (ok && fgets(line, sizeof(line), file) != NULL) {
    line_no++;
    trim_end(line);

    size_t indent = strspn(line, " ");
    char *text = line + indent;

    if (strncmp(line, "---", 3) == 0) {
      if (out->section_count >= CONFIG_MAX_SECTIONS) {
        fprintf(stderr, "config: more than %d sections\n", CONFIG_MAX_SECTIONS);
        ok = 0;
        break;
      }
      out->sections[out->section_count][0] = '\0';
      out->section_count++;
      want_section_name = 1;
      current = group = NULL;
      continue;
    }
    if (*text == '\0') {
      continue;
    }
    if (*text == '#') {
      if (want_section_name && out->section_count > 0) {
        char *name = text + 1 + strspn(text + 1, " ");
        copy_str(out->sections[out->section_count - 1], name, 64);
      }
      want_section_name = 0;
      continue;
    }
    want_section_name = 0;

    char *colon = strchr(text, ':');
    if (colon == NULL) {
      fprintf(stderr, "config:%zu: expected 'key:'\n", line_no);
      continue;
    }
    *colon = '\0';
    char *key = text;
    trim_end(key);
    char *value = colon + 1 + strspn(colon + 1, " ");

    if (indent > 0 && strcmp(key, "processing_function") == 0) {
      if (current != NULL) {
        copy_str(current->processing_function, value, 64);
      }
      continue;
    }

    const char *parent = "";
    if (indent > 0) {
      if (group == NULL) {
        fprintf(stderr, "config:%zu: '%s' is indented but has no parent\n",
                line_no, key);
        continue;
      }
      group->is_group = 1;
      parent = group->name;
    }

    if (find_entry(out, key, parent) != NULL) {
      fprintf(stderr, "config:%zu: '%s' is listed twice, ignoring this one\n",
              line_no, key);
      current = NULL; // so its processing_function isn't applied
      continue;
    }
    if (out->entry_count >= CONFIG_MAX_ENTRIES) {
      fprintf(stderr, "config: more than %d entries\n", CONFIG_MAX_ENTRIES);
      ok = 0;
      break;
    }

    ConfigEntry *entry = &out->entries[out->entry_count++];
    memset(entry, 0, sizeof(*entry));
    copy_str(entry->name, key, sizeof(entry->name));
    copy_str(entry->message, parent, sizeof(entry->message));
    copy_str(entry->processing_function, value, // inline form, may be ""
             sizeof(entry->processing_function));
    entry->section = out->section_count > 0 ? out->section_count - 1 : 0;
    entry->line = line_no;

    current = entry;
    if (indent == 0) {
      group = entry;
    }
  }

  fclose(file);
  return ok;
}

static const Message *find_message_by_name(const DBC *dbc, const char *name) {
  for (size_t i = 0; i < dbc->message_count; i++) {
    if (strcmp(dbc->messages[i].name, name) == 0) {
      return &dbc->messages[i];
    }
  }
  return NULL;
}

// Message carrying a signal with this name. If message is not "", only that
// message is searched.
static const Message *find_signal(const DBC *dbc, const char *signal,
                                  const char *message) {
  for (size_t i = 0; i < dbc->message_count; i++) {
    const Message *msg = &dbc->messages[i];
    if (message[0] != '\0' && strcmp(msg->name, message) != 0) {
      continue;
    }
    for (size_t j = 0; j < msg->signal_count; j++) {
      if (strcmp(dbc->signals[msg->first_signal + j].name, signal) == 0) {
        return msg;
      }
    }
  }
  return NULL;
}

size_t verify_config(Config *cfg, const DBC *dbc) {
  size_t missing = 0;

  for (size_t i = 0; i < cfg->entry_count; i++) {
    ConfigEntry *entry = &cfg->entries[i];
    const Message *msg = entry->is_group
                             ? find_message_by_name(dbc, entry->name)
                             : find_signal(dbc, entry->name, entry->message);

    entry->found = msg != NULL;
    if (msg != NULL) {
      entry->message_id = msg->id;
      continue;
    }

    missing++;
    if (entry->is_group) {
      fprintf(stderr, "config:%zu: message '%s' is not in the DBC\n",
              entry->line, entry->name);
    } else if (entry->message[0] != '\0') {
      fprintf(stderr, "config:%zu: signal '%s' is not in message '%s'\n",
              entry->line, entry->name, entry->message);
    } else {
      fprintf(stderr, "config:%zu: signal '%s' is not in the DBC\n",
              entry->line, entry->name);
    }
  }
  return missing;
}
