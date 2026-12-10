#include "parser.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "printer.h"

const char* const CONTROL_OPERATORS_NOTATION[CONTROL_OPERATORS_COUNT] = {
    [AND] = "&&",
    [OR] = "||",
    [SEQ] = ";",
    [BG] = "&",
    [PIPE] = "|",
};

#define SPECIAL_SYMBOLS " \t\n\r\v\f\a"
#define VTSH_BUF_SIZE 1024
char* vtsh_l_strip(char* line) {
  size_t len = strlen(line);
  if (len == 0) {
    return NULL;
  }
  while (isspace(*line)) {
    line++;
  }
  return line;
}

char* vtsh_r_strip(char* line) {
  size_t len = strlen(line);
  while (len > 0 && isspace(line[len - 1])) {
    line[len - 1] = '\0';
    len--;
  }
  return line;
}

char* vtsh_strip(char* line) {
  line = vtsh_r_strip(line);
  return vtsh_l_strip(line);
}

char** vtsh_tokenize_line(char str[], size_t* tokens_size) {
  size_t size = 0;
  char** tokens = malloc(sizeof(char*));
  if (tokens == NULL) {
    return NULL;
  }
  char* curr_token = strtok(str, SPECIAL_SYMBOLS);
  if (curr_token == NULL) {
    tokens[0] = NULL;
    return tokens;
  }
  while (curr_token != NULL) {
    size++;
    char** tmp = realloc(tokens, size * sizeof(char*));
    if (tmp == NULL) {
      free(tokens);
      return NULL;
    }
    tokens = tmp;
    tokens[size - 1] = curr_token;
    curr_token = strtok(NULL, SPECIAL_SYMBOLS);
  }
  tokens = realloc(tokens, (size + 1) * sizeof(char*));
  tokens[size] = NULL;
  *tokens_size = size;
  return tokens;
}

static char* ctrl_operator;

struct instruction* vtsh_build_instruction(
    char* tokens_array[], size_t tokens_size
) {
  static char** tokens = NULL;
  static size_t tokens_ind = 0;
  // если NULL, то продолжаем разбор той же строки,
  // иначе сбрасываем массив токенов и индекс
  if (tokens_array != NULL) {
    tokens = tokens_array;
    tokens_ind = 0;
  }
  size_t i = tokens_ind;

  struct instruction* instr = malloc(sizeof(struct instruction));
  instr->args = NULL;
  instr->args_count = 0;

  if (instr == NULL) {
    vtsh_alloc_error_print();
    return NULL;
  }

  char** tmp = malloc(sizeof(char*));
  if (tmp == NULL) {
    free(instr);
    vtsh_alloc_error_print();
    return NULL;
  }

  instr->args = tmp;
  size_t args_size = 0;
  for (i; i <= tokens_size; i++) {
    if (i == tokens_size) {
      ctrl_operator = NULL;
      break;
    }

    tokens_ind++;
    args_size++;

    char* token = tokens[i];
    if (strcmp(token, CONTROL_OPERATORS_NOTATION[AND]) == 0 ||
        strcmp(token, CONTROL_OPERATORS_NOTATION[OR]) == 0 ||
        strcmp(token, CONTROL_OPERATORS_NOTATION[SEQ]) == 0 ||
        strcmp(token, CONTROL_OPERATORS_NOTATION[BG]) == 0 ||
        strcmp(token, CONTROL_OPERATORS_NOTATION[PIPE]) == 0) {
      ctrl_operator = token;
      instr->args[instr->args_count] = NULL;
      return instr;
    }
    tmp = realloc(instr->args, (args_size + 1) * sizeof(char*));
    if (tmp == NULL) {
      vtsh_alloc_error_print();
      free(instr);
      return NULL;
    }
    tmp[args_size - 1] = token;
    instr->args = tmp;
    instr->args_count++;
  }
  instr->args[args_size] = NULL;
  instr->args_count++;
  return instr;
}

struct command* vtsh_build_command(char* tokens[], size_t tokens_size) {
  struct command* cmd = malloc(sizeof(struct command));
  if (cmd == NULL) {
    vtsh_alloc_error_print();
    return NULL;
  }
  struct instruction* instruction = NULL;
  struct instruction** instructions = malloc(sizeof(struct instruction*));
  if (instructions == NULL) {
    free(cmd);
    return NULL;
  }
  cmd->instructions = instructions;

  char** ctrl_operators = malloc(sizeof(char*));
  if (ctrl_operators == NULL) {
    free(cmd);
    free(instructions);
    return NULL;
  }

  cmd->control_operators = ctrl_operators;
  instruction = vtsh_build_instruction(tokens, tokens_size);

  if (instruction->args_count == 0) {
    free(cmd);
    return NULL;
  }

  size_t instructions_size = 1;
  cmd->instructions[0] = instruction;
  cmd->instructions_count = 1;
  cmd->control_operators[0] = ctrl_operator;
  cmd->control_operators_count = ctrl_operator != NULL ? 1 : 0;
  while (ctrl_operator != NULL) {
    instructions_size++;
    struct instruction** tmp_instr = realloc(
        cmd->instructions, instructions_size * sizeof(struct instruction*)
    );
    if (tmp_instr == NULL) {
      free(cmd);
      free(instruction);
      vtsh_alloc_error_print();
      return NULL;
    }
    cmd->instructions = tmp_instr;
    instruction = vtsh_build_instruction(NULL, tokens_size);
    if (instruction == NULL) {
      free(cmd);
      vtsh_alloc_error_print();
      return NULL;
    }

    cmd->instructions_count++;
    cmd->instructions[cmd->instructions_count - 1] = instruction;

    if (ctrl_operator != NULL) {
      char** tmp_ctrl_operators = realloc(
          cmd->control_operators,
          (cmd->control_operators_count + 1) * sizeof(*tmp_ctrl_operators)
      );
      if (tmp_ctrl_operators == NULL) {
        free(cmd);
        free(instruction);
        vtsh_alloc_error_print();
        return NULL;
      }
      cmd->control_operators = tmp_ctrl_operators;
      cmd->control_operators[cmd->control_operators_count] = ctrl_operator;
      cmd->control_operators_count++;
    }
  }
  return cmd;
}

char* vtsh_read_line(void) {
  char* line = malloc(VTSH_BUF_SIZE * sizeof(char));
  if (line == NULL) {
    vtsh_alloc_error_print();
    exit(EXIT_FAILURE);
  }
  if (fgets(line, VTSH_BUF_SIZE, stdin) == NULL) {
    if (ferror(stdin)) {
      perror("vtsh");
      free(line);
      exit(EXIT_FAILURE);
    }
    free(line);
    return NULL;
  }
  return line;
}