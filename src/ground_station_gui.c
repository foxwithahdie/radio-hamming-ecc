// Terminal dashboard for the ground station: link error rates, the last
// frame's Hamming codewords and what they decode to, and the last packet's CAN
// signals. Keys: space pauses the frame and packet panels, q quits.
#include "config_parser.h"
#include "dbc_parser.h"
#include "hamming.h"
#include "packet.h"
#include "receiver.h"
#include "serial_port.h"
#include "telemetry.h"
#include <curses.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#define SERIAL_PORT "/dev/ttyUSB0"
#define REDRAW_MS 100                   // frames come ~90 a second: too fast to read
#define HAMMING_ROWS (PACKET_SIZE / 2) // packet bytes per column

enum
{
  PAIR_TITLE = 1,
  PAIR_FIXED,
  PAIR_GOOD,
  PAIR_WARN,
};

// Cleared by Ctrl+C, so the loop can stop and put the terminal back
static volatile sig_atomic_t running = 1;

static void stop(int signal_number)
{
  (void)signal_number;
  running = 0;
}

static double now_ms(void)
{
  struct timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return ts.tv_sec * 1000.0 + ts.tv_nsec / 1e6;
}

static double percent(size_t part, size_t whole)
{
  return whole > 0 ? 100.0 * part / whole : 0;
}

// A line across the screen with a title in it
static void draw_title(int row, const char *title)
{
  attron(COLOR_PAIR(PAIR_TITLE) | A_BOLD);
  mvhline(row, 0, ACS_HLINE, COLS);
  mvprintw(row, 2, " %s ", title);
  attroff(COLOR_PAIR(PAIR_TITLE) | A_BOLD);
}

static void draw_header(const char *port, int paused)
{
  attron(A_BOLD);
  mvprintw(0, 1, "GROUND STATION");
  attroff(A_BOLD);
  printw("   %s   space: %s   q: quit", port, paused ? "resume" : "pause");
  if (paused)
  {
    attron(COLOR_PAIR(PAIR_WARN) | A_BOLD);
    printw("   PAUSED");
    attroff(COLOR_PAIR(PAIR_WARN) | A_BOLD);
  }
}

static void draw_link(int row, const ReceiverStats *stats)
{
  draw_title(row, "Link");
  mvprintw(row + 1, 2, "frames %-9zu bad %-7zu sequence jumps %-7zu",
           stats->frames, stats->bad, stats->jumps);
  if (stats->last_sequence != -1)
  {
    printw("last sequence %d", stats->last_sequence);
  }

  double codeword_rate = percent(stats->damaged, stats->codewords);
  int pair = codeword_rate == 0 ? PAIR_GOOD : PAIR_WARN;
  mvprintw(row + 2, 2, "codewords with errors   ");
  attron(COLOR_PAIR(pair) | A_BOLD);
  printw("%7.3f %%", codeword_rate);
  attroff(COLOR_PAIR(pair) | A_BOLD);
  printw("   (%zu of %zu)", stats->damaged, stats->codewords);

  // each damaged codeword had at least one flipped bit, out of 7
  mvprintw(row + 3, 2, "bit error rate          ");
  attron(COLOR_PAIR(pair) | A_BOLD);
  printw("%7.3f %%", percent(stats->damaged, stats->codewords * 7));
  attroff(COLOR_PAIR(pair) | A_BOLD);
  printw("   (at least: double errors look like single ones)");
}

// One codeword as its 7 bits, with the bit decoding fixed highlighted
static void draw_codeword(int row, int col, uint8_t codeword)
{
  uint8_t fixed = codeword_fixed_bits(codeword);
  for (int bit = 6; bit >= 0; bit--)
  {
    int hit = (fixed >> bit) & 1;
    if (hit)
    {
      attron(COLOR_PAIR(PAIR_FIXED) | A_BOLD);
    }
    mvaddch(row, col + 6 - bit, (codeword >> bit) & 1 ? '1' : '0');
    if (hit)
    {
      attroff(COLOR_PAIR(PAIR_FIXED) | A_BOLD);
    }
  }
}

// Each packet byte went out as two codewords, high nibble first
static void draw_hamming(int row, const uint8_t *encoded, int have_frame)
{
  draw_title(row, "Last frame: received codewords -> data");
  if (!have_frame)
  {
    mvprintw(row + 1, 2, "waiting for a frame...");
    return;
  }

  for (int column = 0; column < 2; column++)
  {
    int x = 2 + column * 40;
    attron(A_BOLD);
    mvprintw(row + 1, x, "byte hi      lo        nibbles  byte");
    attroff(A_BOLD);

    for (int r = 0; r < HAMMING_ROWS; r++)
    {
      int i = column * HAMMING_ROWS + r;
      uint8_t hi = encoded[2 * i];
      uint8_t lo = encoded[2 * i + 1];
      uint8_t nibble_hi = hamming_decode(hi);
      uint8_t nibble_lo = hamming_decode(lo);
      int y = row + 2 + r;

      mvprintw(y, x, "%4d", i);
      draw_codeword(y, x + 5, hi);
      draw_codeword(y, x + 13, lo);
      mvprintw(y, x + 21, "-> %X  %X    %02X", nibble_hi, nibble_lo,
               (nibble_hi << 4) | nibble_lo);
    }
  }
  mvprintw(row + 2 + HAMMING_ROWS, 2, "highlighted bit = flipped on the way, ");
  attron(COLOR_PAIR(PAIR_FIXED) | A_BOLD);
  printw("fixed");
  attroff(COLOR_PAIR(PAIR_FIXED) | A_BOLD);
  printw(" by Hamming(7,4)");
}

static void draw_can(int row, const ChannelList *channels,
                     const Packet *packet, const Sample *samples,
                     size_t count, int have_packet)
{
  draw_title(row, "Last packet: CAN signals");
  if (!have_packet)
  {
    mvprintw(row + 1, 2, "waiting for a packet...");
    return;
  }

  mvprintw(row + 1, 2, "sequence %u   t = %.3f s   %zu samples",
           packet->sequence, packet->time_ms / 1000.0, count);
  attron(A_BOLD);
  mvprintw(row + 2, 2, "%-6s  %-18s  %-24s  %7s  %12s  %s", "CAN ID",
           "message", "signal", "raw", "value", "unit");
  attroff(A_BOLD);
  for (size_t i = 0; i < count; i++)
  {
    const Sample *s = &samples[i];
    const Channel *ch = &channels->channels[s->channel];
    mvprintw(row + 3 + (int)i, 2, "0x%03X   %-18.18s  %-24.24s  %7lld  %12.6g  %s",
             ch->message_id, ch->message, ch->signal.name, (long long)s->raw,
             s->value, ch->signal.unit);
  }
}

int main(int argc, char *argv[])
{
  // optional: a different port, e.g. ./ground-station-gui /dev/ttyUSB1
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

  int fd = serial_open(port);
  if (fd == -1)
  {
    return 1;
  }
  Receiver rx;
  receiver_init(&rx, fd);
  ReceiverStats stats;
  receiver_stats_init(&stats);
  signal(SIGINT, stop);

  initscr();
  cbreak();
  noecho();
  curs_set(0);
  nodelay(stdscr, TRUE); // getch doesn't wait for a key
  if (has_colors())
  {
    start_color();
    use_default_colors();
    init_pair(PAIR_TITLE, COLOR_CYAN, -1);
    init_pair(PAIR_FIXED, COLOR_WHITE, COLOR_RED);
    init_pair(PAIR_GOOD, COLOR_GREEN, -1);
    init_pair(PAIR_WARN, COLOR_YELLOW, -1);
  }

  // What the frame and packet panels show: the latest, unless paused
  uint8_t shown_frame[ENCODED_SIZE];
  int have_frame = 0;
  Packet shown_packet;
  Sample shown_samples[PACKET_SAMPLES];
  size_t shown_count = 0;
  int have_packet = 0;

  int paused = 0;
  double last_draw = 0;
  while (running)
  {
    int key = getch();
    if (key == 'q' || key == 'Q')
    {
      break;
    }
    if (key == ' ')
    {
      paused = !paused;
    }

    // Draw before reading: the read can wait up to 1 s when nothing is
    // coming, and a key press should show straight away. Stats keep counting
    // every frame; the screen only redraws ~10 times a second.
    if (key != ERR || now_ms() - last_draw >= REDRAW_MS)
    {
      erase();
      draw_header(port, paused);
      draw_link(2, &stats);
      draw_hamming(7, shown_frame, have_frame);
      draw_can(8 + 2 + HAMMING_ROWS + 1, &channels, &shown_packet,
               shown_samples, shown_count, have_packet);
      refresh();
      last_draw = now_ms();
    }

    uint8_t encoded[ENCODED_SIZE];
    int got = receiver_next(&rx, encoded);
    if (got == -1)
    {
      break;
    }
    if (got == 1)
    {
      Packet packet;
      int good = receiver_decode(encoded, &packet, &stats);
      if (!paused)
      {
        memcpy(shown_frame, encoded, ENCODED_SIZE);
        have_frame = 1;
        if (good)
        {
          shown_packet = packet;
          // start_time 0: times are seconds since the start of the Pi's log
          shown_count =
              unpack_samples(&packet, &channels, 0, shown_samples);
          have_packet = 1;
        }
      }
    }

  }

  endwin();
  serial_close(fd);

  printf("%zu frames received, %zu bad, %zu sequence jumps\n", stats.frames,
         stats.bad, stats.jumps);
  printf("%zu of %zu codewords arrived with bit errors (%.3f %%)\n",
         stats.damaged, stats.codewords,
         percent(stats.damaged, stats.codewords));
  return 0;
}
