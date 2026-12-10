#include "telemetry.h"
#include "decoder.h"
#include <stdlib.h>
#include <string.h>

static const Signal *find_signal_in(const DBC *dbc, uint32_t message_id,
                                    const char *name, const Message **msg_out) {
  const Message *msg = find_message(dbc, message_id);
  if (msg == NULL) {
    return NULL;
  }
  for (size_t i = 0; i < msg->signal_count; i++) {
    const Signal *sig = &dbc->signals[msg->first_signal + i];
    if (strcmp(sig->name, name) == 0) {
      *msg_out = msg;
      return sig;
    }
  }
  return NULL;
}

int build_channels(ChannelList *out, const Config *cfg, const DBC *dbc) {
  out->channel_count = 0;

  for (size_t i = 0; i < cfg->entry_count; i++) {
    const ConfigEntry *entry = &cfg->entries[i];
    if (!entry->found || entry->is_group) {
      continue;
    }

    const Message *msg;
    const Signal *sig = find_signal_in(dbc, entry->message_id, entry->name, &msg);
    if (sig == NULL) {
      continue; // verify_config already reported it
    }
    if (out->channel_count >= TELEMETRY_MAX_CHANNELS) {
      fprintf(stderr, "telemetry: more than %d channels\n",
              TELEMETRY_MAX_CHANNELS);
      return 0;
    }

    Channel *ch = &out->channels[out->channel_count];
    memset(ch, 0, sizeof(*ch));
    ch->index = (uint16_t)out->channel_count;
    ch->message_id = msg->id;
    snprintf(ch->message, sizeof(ch->message), "%s", msg->name);
    snprintf(ch->section, sizeof(ch->section), "%s",
             entry->section < cfg->section_count ? cfg->sections[entry->section]
                                                 : "");
    snprintf(ch->processing_function, sizeof(ch->processing_function), "%s",
             entry->processing_function);
    ch->signal = *sig;
    out->channel_count++;
  }
  return 1;
}

// Turn the frame's hex strings into bytes
static size_t frame_bytes(const Frame *frame, uint8_t out[8]) {
  for (size_t i = 0; i < frame->len; i++) {
    out[i] = (uint8_t)strtoul(frame->bytes[i], NULL, 16);
  }
  return frame->len;
}

// Decode into samples, or only count when samples is NULL
static size_t decode_into(const ChannelList *tel, const Data *frames,
                          size_t frame_count, Sample *samples) {
  size_t count = 0;
  for (size_t f = 0; f < frame_count; f++) {
    uint32_t id = (uint32_t)strtoul(frames[f].frame.id, NULL, 16);
    uint8_t data[8];
    size_t len = frame_bytes(&frames[f].frame, data);

    for (size_t c = 0; c < tel->channel_count; c++) {
      const Channel *ch = &tel->channels[c];
      int64_t raw;
      if (ch->message_id != id || !extract_raw(data, len, &ch->signal, &raw)) {
        continue;
      }
      if (samples != NULL) {
        samples[count] = (Sample){
            .time = frames[f].u_time,
            .channel = ch->index,
            .raw = raw,
            .value = (double)raw * ch->signal.factor + ch->signal.offset,
        };
      }
      count++;
    }
  }
  return count;
}

Sample *decode_samples(const ChannelList *channels, const Data *frames,
                       size_t frame_count, size_t *sample_count) {
  // count first, so the array can be allocated at its exact size
  size_t count = decode_into(channels, frames, frame_count, NULL);
  Sample *samples = malloc(sizeof(*samples) * (count > 0 ? count : 1));
  if (samples == NULL) {
    perror("malloc");
    *sample_count = 0;
    return NULL;
  }
  *sample_count = decode_into(channels, frames, frame_count, samples);
  return samples;
}

void print_channels(FILE *out, const ChannelList *tel) {
  fprintf(out, "%-3s  %-5s  %-22s  %-26s  %-6s  %-26s  %s\n", "#", "id",
          "message", "signal", "unit", "processing", "section");
  for (size_t i = 0; i < tel->channel_count; i++) {
    const Channel *ch = &tel->channels[i];
    fprintf(out, "%-3u  %03X    %-22s  %-26s  %-6s  %-26s  %s\n", ch->index,
            ch->message_id, ch->message, ch->signal.name, ch->signal.unit,
            ch->processing_function, ch->section);
  }
}

void print_samples(FILE *out, const ChannelList *tel, const Sample *samples,
                   size_t count) {
  fprintf(out, "%-18s  %-3s  %-26s  %12s  %14s  %s\n", "time", "ch", "signal",
          "raw", "value", "unit");
  for (size_t i = 0; i < count; i++) {
    const Sample *s = &samples[i];
    const Channel *ch = &tel->channels[s->channel];
    fprintf(out, "%-18.6f  %-3u  %-26s  %12lld  %14.6g  %s\n", s->time,
            s->channel, ch->signal.name, (long long)s->raw, s->value,
            ch->signal.unit);
  }
}

int write_samples_csv(const char *path, const ChannelList *tel,
                      const Sample *samples, size_t count) {
  FILE *file = fopen(path, "w");
  if (file == NULL) {
    perror(path);
    return 0;
  }
  fprintf(file, "time,channel,id,message,signal,raw,value,unit\n");
  for (size_t i = 0; i < count; i++) {
    const Sample *s = &samples[i];
    const Channel *ch = &tel->channels[s->channel];
    fprintf(file, "%.6f,%u,0x%03X,%s,%s,%lld,%.10g,\"%s\"\n", s->time,
            s->channel, ch->message_id, ch->message, ch->signal.name,
            (long long)s->raw, s->value, ch->signal.unit);
  }
  fclose(file);
  return 1;
}
