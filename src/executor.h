#pragma once
#include <stdbool.h>
#include <stddef.h>

#include "parser.h"

int vtsh_cd(char** args);
int vtsh_exit(char** args);
int vtsh_exec(char** args);
int vtsh_jobs(char** args);
int vtsh_kill(char** args);
int vtsh_ulimit(char** args);

void vtsh_execute_command(struct command* cmd);
int vtsh_execute_builtin(char** args, bool* is_builtin);
bool vtsh_execute_instruction(char** args);
bool vtsh_execute_instruction_pipe(char*** cmds, size_t n);
bool vtsh_execute_instruction_bg(struct instruction* instruction);
size_t vtsh_last_pipeline_index(struct command* cmd, size_t first_pipeline_ind);
bool vtsh_run_pipeline(
    struct command* cmd, size_t first_pipeline_ind, size_t last_pipeline_ind
);
bool vtsh_should_run(char* operator, bool status);