#pragma once
#include <stddef.h>
#define MAX_INSTRUCTIONS_COUNT 10
#define MAX_INSTRUCTIONS_COUNT 10
#define MAX_ARGUMENTS_COUNT 10
enum control_operation { AND, OR, SEQ, BG, PIPE, CONTROL_OPERATORS_COUNT };

extern const char* const CONTROL_OPERATORS_NOTATION[CONTROL_OPERATORS_COUNT];

struct instruction {
  // args[0] = instruction
  // args[i>0] = arg
  char** args;
  size_t args_count;
};

struct command {
  struct instruction** instructions;
  char** control_operators;
  size_t instructions_count;
  size_t control_operators_count;
};

char* vtsh_l_strip(char* line);
char* vtsh_r_strip(char* line);
char* vtsh_strip(char* line);
char** vtsh_tokenize_line(char* str, size_t* tokens_size);
char* vtsh_read_line(void);
struct instruction* vtsh_build_instruction(char* tokens[], size_t tokens_size);
struct command* vtsh_build_command(char* tokens[], size_t tokens_size);