#include "vtsh.h"

#include <stdio.h>
#include <stdlib.h>

#include "executor.h"
#include "parser.h"
#include "process.h"

const char* vtsh_prompt(void) {
  return "vtsh> ";
}
void vtsh_loop(void) {
  char** tokens = NULL;
  for (;;) {
    vtsh_wait_job();
    printf("%s", vtsh_prompt());

    char* line = vtsh_read_line();
    if (line == NULL) {
      break;
    }

    size_t tokens_size = 0;
    tokens = vtsh_tokenize_line(line, &tokens_size);
    struct command* cmd = vtsh_build_command(tokens, tokens_size);
    if (cmd == NULL) {
      continue;
    }
    vtsh_wait_job();
    vtsh_execute_command(cmd);
  }
}
