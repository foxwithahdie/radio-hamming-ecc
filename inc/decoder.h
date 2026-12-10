#pragma once

#include "dbc_parser.h"
#include <stddef.h>
#include <stdint.h>

// Read sig's bits out of data and sign-extend them if the signal is signed.
// Returns 0 if the signal doesn't fit in len bytes.
int extract_raw(const uint8_t *data, size_t len, const Signal *sig,
                int64_t *raw);
