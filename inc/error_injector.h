#pragma once

#include <stddef.h>
#include <stdint.h>

size_t inject_errors(uint8_t *codewords, size_t len, double bit_error_rate);
