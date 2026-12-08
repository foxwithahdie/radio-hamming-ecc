#include "log_parser.h"
#include "string_methods.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(void) {

  size_t lines = 0;

  FILE *file_ptr;
  WITH(file_ptr, "data/mk7_17.log", "r", {
    char line[512];

    while (fgets(line, sizeof(line), file_ptr)) {
      lines++;
    }
  });

  Data *data_list = malloc(sizeof(*data_list) * lines);
  if (data_list == NULL && lines > 0) {
    perror("malloc");
    return 1;
  }
  size_t count_parsed = 0; // entries filled in data_list
  size_t count_skipped = 0;

  WITH(file_ptr, "data/mk7_17.log", "r", {
    char line[512];
    for (size_t i = 0; i < lines; i++) {
      if (fgets(line, sizeof(line), file_ptr) == NULL) {
        break;
      }
      line[strcspn(line, "\n")] = '\0';

      size_t alloc_size = split_alloc_size(line, " ");
      char **strings = malloc(sizeof(*strings) * alloc_size);
      if (strings == NULL) {
        perror("malloc");
        break;
      }
      split(line, strings, " ");

      if (parse_fields(strings, &data_list[count_parsed])) {
        count_parsed++;
      } else {
        count_skipped++;
      }

      for (size_t j = 0; strings[j] != NULL; j++) {
        free(strings[j]);
      }
      free(strings);
    }
  });

  printf("parsed %zu lines, skipped %zu\n", count_parsed, count_skipped);

  // deal with info here

  free(data_list);
  return 0;
}