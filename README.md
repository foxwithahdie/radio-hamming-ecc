# radio-hamming-ecc

Sends CAN telemetry from the car to a ground station over a pair of serial
telemetry radios, protected with a Hamming(7,4) error-correcting code.

```
TRANSMIT (Pi, main-ecc)                    RECEIVE (laptop, ground-station-*)
CAN log -> decode signals (DBC)            read bytes from the radio
        -> pack into 30-byte packets       -> find the sync bytes AA D5
        -> Hamming(7,4): 60 bytes          -> Hamming decode (fixes 1 bit/codeword)
        -> frame: AA D5 + 60 bytes         -> unpack the packet
        -> radio                 ~~air~~>  -> show / log the signals
```

## Programs

| Program | Runs on | What it does |
|---|---|---|
| `main-ecc` | Pi (transmitter) | Reads `data/mk7_17.log`, decodes it with `data/mkvi.dbc` and `data/config.yml`, and sends every packet over the radio |
| `ground-station-gui` | Laptop (receiver) | Terminal dashboard: error rates, the last frame's Hamming codewords, and the last packet's CAN signals |
| `ground-station-ecc` | Laptop (receiver) | Same receiver, printing plain text and logging to `build/received.csv` |
| `radio_set` | Either | Test: opens the radio and sends `hi` |

All of them are Linux programs. On Windows they run in **WSL**, never in
PowerShell or by double-clicking (Windows will ask "select an app", because it
can't run them).

## Which terminal for what

| Prompt looks like | It is | Use it for |
|---|---|---|
| `PS C:\...>` | PowerShell (Windows) | `git`, `usbipd` |
| `user@...:/mnt/c/...$` | WSL (Linux) | building and running the programs |

Type `wsl` in PowerShell to get a WSL prompt. Do git from PowerShell: Windows
git keeps line endings right, WSL git doesn't.

## Building

In WSL, from the project folder:

```bash
cd /mnt/c/Users/<you>/Documents/radio-hamming-ecc
cmake -S . -B build
cmake --build build
```

After changing code, `cmake --build build` on its own is enough. The programs
end up in `build/src/` (and `radio_set` in `build/tools/`).

You need `gcc`, `cmake` and, for the dashboard, ncurses:

```bash
sudo apt install build-essential cmake libncurses-dev
```

Without ncurses everything except `ground-station-gui` still builds.

Run the programs **from the project folder**: they read `data/...` and write
`build/...` relative to it.

## Connecting a radio to WSL (Windows only)

WSL can't see USB devices on its own. `usbipd` passes them through. This is
not needed on the Pi, which runs Linux directly.

In **PowerShell**:

```powershell
usbipd list
```

The radios show up as `0403:6015  USB Serial Converter` (the FTDI chip inside
the radio). Note the BUSID of the one you want, e.g. `2-7`.

First time only, in an **admin** PowerShell:

```powershell
usbipd bind --force --busid 2-7
```

Every time the radio is plugged in or WSL restarts (normal PowerShell, with WSL
open):

```powershell
usbipd attach --wsl --busid 2-7
```

Then in WSL, `ls /dev/ttyUSB*` shows it, usually as `/dev/ttyUSB0`. With two
radios attached the second is `/dev/ttyUSB1`.

While a radio is attached to WSL, Windows can't use it (its COM port
disappears). Give it back with `usbipd detach --busid 2-7`.

If opening the port says `Permission denied`, run this once in WSL, then
`wsl --shutdown` in PowerShell and reopen WSL:

```bash
sudo usermod -aG dialout $USER
```

## Transmitting

On the **Pi**, with the transmitting radio plugged into its USB port:

```bash
cmake -S . -B build && cmake --build build
./build/src/main-ecc
```

It decodes the whole log, prints a summary, and sends all ~3100 packets to
`/dev/ttyUSB0`, ending with `sent N of N packets`. At 57600 baud that takes
about 35 seconds. Start the ground station first so it catches everything.

Settings are at the top of `src/main.c`:

| Setting | Default | Meaning |
|---|---|---|
| `SERIAL_PORT` | `/dev/ttyUSB0` | the transmitting radio |
| `BIT_ERROR_RATE` | `0.01` | **flips 1% of bits on purpose** before sending, to show Hamming fixing them. Set to `0` to measure the real radio link |
| `RANDOM_SEED` | `42` | makes the injected errors the same every run |

The baud rate (57600) is `BAUDRATE` in `src/serial_port.c`. Both radios must
be set to the same rate and paired (same frequency / network ID). Radios bought
as a set usually already are.

You can also transmit from the laptop instead of the Pi: attach the radio to
WSL and run the same command.

## Receiving

On the **laptop**: attach the receiving radio to WSL (see above), then in WSL:

```bash
./build/src/ground-station-gui /dev/ttyUSB0
```

Use whichever `/dev/ttyUSB*` is the receiving radio. Make the terminal at least
80 x 40 so every panel fits.

| Key | Does |
|---|---|
| space | pause / resume the frame and packet panels (stats keep counting) |
| q | quit and print a summary |

The panels:

- **Link**: frames received, bad frames, sequence jumps, and the share of
  codewords and bits that arrived damaged.
- **Last frame**: every packet byte as its two received 7-bit codewords, the
  4-bit nibbles they decode to, and the rebuilt byte. A bit that was flipped on
  the way and fixed is highlighted red.
- **Last packet**: the decoded signals with their CAN ID, message, raw value,
  scaled value and unit.

For plain text and a CSV log instead:

```bash
./build/src/ground-station-ecc /dev/ttyUSB0
```

Stop it with Ctrl+C. Every received sample is in `build/received.csv`, with the
same columns as the `build/decoded.csv` that `main-ecc` writes, so the two can
be compared.

Times in the ground station are seconds since the start of the Pi's log.

## Testing both ends on one laptop

With both radios plugged into the laptop:

1. Attach **both** to WSL with `usbipd attach` (two BUSIDs).
2. `ls /dev/ttyUSB*` should show `ttyUSB0` and `ttyUSB1`. Which is which
   depends on attach order; try one, and if nothing arrives, swap.
3. Terminal 1 (WSL): `./build/src/ground-station-gui /dev/ttyUSB1`
4. Terminal 2 (WSL): `./build/src/main-ecc` (sends on `/dev/ttyUSB0`)

To just check bytes are getting through, `radio_set` sends `hi`:

```bash
./build/tools/radio_set
```

## Reading the numbers

With `BIT_ERROR_RATE 0.01` the ground station should show about **1% bit
errors** and **~7% of codewords damaged**: those are the injected errors, and
most are fixed. With `BIT_ERROR_RATE 0` any errors shown came from the radio.

Hamming(7,4) fixes **one** flipped bit per 7-bit codeword. With two, it
"fixes" the wrong bit and can't tell, so:

- some packets come through with wrong values and no warning
- **bad** only counts packets that are obviously broken (impossible sample
  count)
- **sequence jumps** count packets whose sequence number didn't go up by 1:
  either packets were lost, or the sequence byte itself was miscorrected

At 1% injected errors, about 12% of packets have a codeword with two errors.

## Packet format

| Bytes | Field |
|---|---|
| 0 | sequence number (wraps after 255) |
| 1-4 | milliseconds since the start of the log, low byte first |
| 5 | number of samples used (0-8) |
| 6-29 | 8 samples x 3 bytes: channel index, raw value low byte, high byte |

Each of the 30 bytes becomes two Hamming(7,4) codewords (high nibble first),
so 60 bytes, sent as one frame behind the sync bytes `AA D5`. Codewords always
have their top bit clear and both sync bytes have it set, so data can't be
mistaken for a sync pair.

Samples carry a channel **index**, not a name, so the ground station must use
the same `data/config.yml` and `data/mkvi.dbc` as the Pi.

## Troubleshooting

| Problem | Fix |
|---|---|
| `not recognized as the name of a cmdlet` | You're in PowerShell. Type `wsl` first |
| Windows asks "select an app" | Cancel; run it from a WSL terminal instead |
| `/dev/ttyUSB0: No such file or directory` | Radio not attached to WSL: `usbipd attach --wsl --busid <id>` |
| `Permission denied` on the port | `sudo usermod -aG dialout $USER`, then `wsl --shutdown` and reopen |
| Radio missing from `usbipd list` | Different USB port or cable (some cables only carry power) |
| Ground station shows nothing | Wrong `ttyUSB` (try the other), radios not paired, or another program (a serial monitor) has the port open |
| Serial monitor shows garbage with `??` | Normal: the data is binary codewords, and `??` is the `AA D5` sync. Use the ground station to decode it |
| `parsed 0 lines` | The log has Windows line endings and the code is old; current `main.c` handles both |
| `git push` asks for a password | Push from PowerShell, not WSL: Windows git signs in through the browser |
