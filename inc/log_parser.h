#pragma once

#include "string_methods.h"

// Fill out from one log line already split on spaces (NULL-terminated).
// Returns 1 on success, 0 if the line is malformed.
int parse_fields(char *fields[], Data *out);
