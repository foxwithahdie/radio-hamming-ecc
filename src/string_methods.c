#include "string_methods.h"
#include <stdlib.h>

#include <stdio.h>
#include <string.h>

int startswith(const char *str, const char *substr) {
  for (size_t i = 0; i < strlen(substr); i++) {
    if (str[i] != substr[i]) {
      return 0;
    }
  }
  return 1;
}

int endswith(const char *str, const char *substr) {
  size_t string_length = strlen(str);
  size_t substr_length = strlen(substr);

  if (substr_length > string_length) {
    return 0;
  }

  for (size_t i = (string_length - substr_length), j = 0;
       i < string_length && j < substr_length; i++, j++) {
    if (str[i] != substr[j]) {
      return 0;
    }
  }
  return 1;
}

size_t count(const char *str, const char *substr) {
  size_t string_length = strlen(str);
  size_t substr_length = strlen(substr);

  size_t total_count = 0;

  if (substr_length == 0) {
    return string_length + 1;
  }
  if (substr_length > string_length) {
    return (size_t)0;
  }

  int match = 0; // 0 hasnt happened, 1 false, 2 true

  for (size_t i = 0; i < (string_length - substr_length) + 1;
       i = i + (match > 1 ? substr_length : 1)) {
    size_t window_end = i + substr_length;
    if (window_end > string_length) {
      break;
    }
    match = 0;
    for (size_t j = 0, k = i; j < substr_length && k < window_end; j++, k++) {
      if (str[k] != substr[j]) {
        match = 1;
      }
    }

    if (match != 1) {
      match = 2;
    }

    if (match == 2) {
      total_count++;
    }
  }

  return total_count;
}

int find(const char *str, char character) {
  char *remaining_str = strchr(str, character);
  if (remaining_str != NULL) {
    return (int)(strlen(str) - strlen(remaining_str));
  }

  return -1;
}

int rfind(const char *str, char character) {
  char *remaining_str = strrchr(str, character);
  if (remaining_str != NULL) {
    return (int)(strlen(str) - strlen(remaining_str));
  }

  return -1;
}

void strip(const char *src, char *dst, const char *chars) {
  if (strlen(src) < 1) {
    strcpy(dst, "");
    return;
  }

  if (chars == NULL) {
    strip(src, dst, WHITESPACE);
    return;
  }

  if (strlen(chars) < 1) {
    strcpy(dst, src);
    return;
  }

  size_t start = 0;
  size_t end = strlen(src); // one past the last character kept

  while (start < end && strchr(chars, src[start]) != NULL) {
    start++;
  }
  while (end > start && strchr(chars, src[end - 1]) != NULL) {
    end--;
  }

  memcpy(dst, src + start, end - start);
  dst[end - start] = '\0';
}

void empty_string(char *str, size_t size) {
  for (size_t i = 0; i < size; i++) {
    str[i] = '\0';
  }
}

// Number of slots split() needs in dst: one per field plus the NULL
size_t split_alloc_size(const char *src, const char *sep) {
  size_t sep_len = strlen(sep);
  if (sep_len == 0) {
    return 1;
  }

  size_t slots = 2; // one field and the NULL
  while ((src = strstr(src, sep)) != NULL) {
    slots++;
    src += sep_len;
  }
  return slots;
}

// Like Python's src.split(sep): empty fields are kept. dst is NULL-terminated,
// so it needs room for every field plus one. The caller frees each field.
void split(const char *src, char *dst[], const char *sep) {
  size_t sep_len = strlen(sep);
  size_t n = 0;

  // Python rejects an empty separator; here it yields no fields
  while (sep_len > 0) {
    const char *end = strstr(src, sep);
    size_t len = end ? (size_t)(end - src) : strlen(src);

    dst[n] = malloc(len + 1);
    if (dst[n] == NULL) {
      perror("malloc");
      break;
    }
    memcpy(dst[n], src, len);
    dst[n][len] = '\0';
    n++;

    if (end == NULL) {
      break;
    }
    src = end + sep_len;
  }

  dst[n] = NULL;
}