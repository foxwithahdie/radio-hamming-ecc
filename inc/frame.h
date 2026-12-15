#pragma once

#include "hamming.h"
#include <stdint.h>

#define SYNC_BYTE_1 0xAA
#define SYNC_BYTE_2 0xD5
#define SYNC_SIZE 2
#define FRAME_SIZE (SYNC_SIZE + ENCODED_SIZE)

typedef uint8_t FrameBytes[FRAME_SIZE];

void build_frame(const uint8_t *encoded, uint8_t *out);
