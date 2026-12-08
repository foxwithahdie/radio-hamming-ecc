#pragma once

#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef struct frame_t {
  char id[9];       // up to 8 hex digits
  char bytes[8][3]; // two hex digits per data byte
  uint8_t len;      // number of data bytes
} Frame;

typedef struct data_t {
  double u_time;
  char operation[8];
  uint8_t is_received;
  Frame frame;
} Data;

#define WITH(file_ptr, file_name, mode, ...)                                   \
  do {                                                                         \
    file_ptr = fopen(file_name, mode);                                         \
    if (file_ptr == NULL) {                                                    \
      perror(file_name);                                                       \
    } else {                                                                   \
      __VA_ARGS__                                                              \
      fclose(file_ptr);                                                        \
    }                                                                          \
  } while (0)

size_t split_alloc_size(const char *src, const char *sep);

static const char WHITESPACE[] = " \f\n\r\t\v";

/**
 * Check if a string starts with a given substring.
 *
 * Given a string, check if the given string contains
 * the substring at the beginning of the string.
 *
 * @param str The string you are checking in.
 *              Null-terminated, Cannot be NULL.
 * @param substr The string you are checking for at
 *              the beginning of the string.
 *              Null-terminated, Cannot be NULL.
 *
 * @return 1 if the substring is at the beginning
 *         of the string, else 0.
 */
int startswith(const char *str, const char *substr);

/**
 * Check if a string ends with a given substring.
 *
 * Given a string, check if the given string contains
 * the substring at the end of the string.
 *
 * @param str The string you are checking in.
 *              Null-terminated, Cannot be NULL.
 * @param substr The string you are checking for at
 *              the end of the string.
 *              Null-terminated, Cannot be NULL.
 *
 * @return 1 if the substring is at the end of the
 *          string, else 0.
 */
int endswith(const char *str, const char *substr);

/**
 * The number of occurences of a substring inside of a string.
 *
 * Given a string and a substring, return the number
 * of non-overlapping occurences of the substring
 * inside the string.
 *
 * @param str The string you are checking for the
 *              substring in. Null-terminated, Cannot be NULL.
 * @param substr The substring you are counting in
 *               the main string. Null-terminated, Cannot be NULL.
 *
 * @return (unsigned long) The number of occurences of
 *           substring inside of string. Cannot be less
 *          than 0, so it is unsigned.
 */
size_t count(const char *str, const char *substr);

/**
 * Strip a set of characters from the start and end of a string.
 *
 * Given a source string, destination buffer, and set of characters to strip
 * from the start (left) and end (right) of the string, write a copy of the
 * source string with the appropriate characters removed into the destination
 * buffer. If the set of characters to strip is empty, the string is copied into
 * the destination buffer as is. If the set of characters to strip is the null
 * pointer, whitespace characters (i.e., those that would be considered by
 * isspace in strings.h) are stripped instead.
 *
 * Both the source string and destination buffer are assumed to be non-null
 * pointers, and the source string is assumed to be null-terminated. If
 * non-null, the set of characters to strip is also assumed to be
 * null-terminated. The destination buffer is assumed to be large enough to hold
 * the stripped copy of the source string, and is guaranteed to be a
 * null-terminated (but possibly empty) string after the function runs.
 *
 * @param src The string to strip (null-terminated, cannot be NULL).
 * @param dst A buffer to write the stripped copy of src to (cannot be NULL).
 * @param chars The characters to strip (null-terminated).
 */
void strip(const char *src, char *dst, const char *chars);

/**
 * Split a string into substrings based on a given delimiter.
 *
 * Given a source string, destination array, and string representing a
 * delimiter, "split" the source string by the delimiter and copy the resulting
 * substrings into the destination array, in order. The delimiter must be a
 * nonempty string, or NULL. In the latter case, split the source string using
 * any consecutive whitespace (with whitespace determined by isspace in
 * strings.h).
 *
 * The source string is assumed to be a non-null pointer, and the destination
 * array is assumed to be large enough to hold all substrings (in both
 * dimensions), plus a terminating null pointer to indicate the end of the
 * array. After the function runs, the destination array is guaranteed to end
 * with a null pointer, and each entry in the array is guaranteed to be a
 * null-terminated string (with the exception of the terminating null pointer).
 *
 * @param src The string to split (null-terminated, non-NULL).
 * @param dst An array of strings to write the split strings into (non-NULL).
 * @param sep The split delimiter (non-empty and null-terminated, or NULL).
 */
void split(const char *src, char *dst[], const char *sep);

// Helpers

/**
 * Find a character in a string and return it's index.
 *
 * Given a string, find the character that you are looking for's
 * first occurence in the given string. If the character is not
 * in the string, find will return -1, otherwise it will return the index
 * at which the first occurence of the character is in the string.
 *
 * @param str The string you are checking for the character in.
 * @param character The character you are looking for in the string.
 *
 * @return The index of the character in the string, otherwise -1.
 */
int find(const char *str, char character);

/**
 * Find a character in a string from the end and return it's index.
 *
 * Given a string, find the character that you are looking for's
 * last occurence in the given string. If the character is not
 * in the string, find will return -1, otherwise it will return the index
 * at which the last occurence of the character is in the string.
 *
 * @param str The string you are checking for the character in.
 * @param character The character you are looking for at the end of the string.
 *
 * @return The index of the character at the end of the string, otherwise -1.
 */
int rfind(const char *str, char character);

/**
 * Clear a string's contents.
 *
 * Given a string, clear all the contents by replacing it with \0.
 *
 * @param str The string to clear.
 * @param size The size of the string.
 */
void empty_string(char *str, size_t size);