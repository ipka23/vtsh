#pragma once
#include <stdbool.h>

#include "parser.h"

int vtsh_cd(char** args);
int vtsh_exit(char** args);
void vtsh_execute_command(struct command* cmd);
int vtsh_execute_builtin(char** args);
bool vtsh_handle_control_operation(char* control_operation, struct instruction* instr, bool status);
bool vtsh_execute_instruction(char** args);
