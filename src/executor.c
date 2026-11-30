#include "executor.h"

#include <inttypes.h>
#include <parser.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/errno.h>
#include <sys/wait.h>
#include <unistd.h>

#define BUILTIN_STR_SIZE (sizeof(builtin_str) / sizeof(builtin_str[0]))
char* builtin_str[] = {"cd", "kys"};
int (*builtin_func[])(char**) = {&vtsh_cd, &vtsh_exit};

int vtsh_cd(char** args) {
  if (args[1] == NULL) {
    fprintf(stderr, "vtsh: expected argument to \"cd\"\n");
    return EXIT_FAILURE;
  } else {
    if (chdir(args[1]) != 0) {
      perror("vtsh");
      return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
  }
}
int vtsh_exit(char** args) {
  exit(EXIT_SUCCESS);
}
int vtsh_execute_builtin(char** args) {
  if (args[0] == NULL) {
    return EXIT_FAILURE;
  }
  for (size_t i = 0; i < BUILTIN_STR_SIZE; i++) {
    if (strcmp(builtin_str[i], args[0]) == 0) {
      return builtin_func[i](args);
    }
  }
  return EXIT_SUCCESS;
}

bool vtsh_handle_control_operation(
    char* control_operation, struct instruction* instr, bool status
) {
  static char* curr_c_op = NULL;

  if (control_operation != NULL) {
    if (strcmp(control_operation, control_operators_notation[AND]) == 0) {
      if (status == EXIT_SUCCESS) {
        status = vtsh_execute_instruction(instr->args);
      }
    }
    if (strcmp(control_operation, control_operators_notation[OR]) == 0) {
      if (status == EXIT_FAILURE) {
        status = vtsh_execute_instruction(instr->args);
      }
    }
    if (strcmp(control_operation, control_operators_notation[SEQ]) == 0) {
      status = vtsh_execute_instruction(instr->args);
    }
  }
  return status;
}
void vtsh_execute_command(struct command* cmd) {
  struct instruction** instructions = cmd->instructions;
  char** ctrl_operations = cmd->control_operators;
  size_t instructions_count = cmd->instructions_count;

  bool status = false;
  char* curr_ctrl_op = NULL;

  if (instructions_count == 0) {
    return;
  }
  if (instructions_count == 1) {
    vtsh_execute_instruction(instructions[0]->args);
    return;
  }
  for (size_t i = 0; i < instructions_count - 1; i++) {
    struct instruction* curr_inst = instructions[i];
    struct instruction* next_inst = instructions[i + 1];

    if (i == 0) {
      status = vtsh_execute_instruction(curr_inst->args);
    }
    curr_ctrl_op = ctrl_operations[i];

    status = vtsh_handle_control_operation(curr_ctrl_op, next_inst, status);
  }
}

bool vtsh_execute_instruction(char** args) {
  pid_t pid, wpid;
  int child_status;
  bool status = vtsh_execute_builtin(args);
  if (status == EXIT_FAILURE) {
    return EXIT_FAILURE;
  }
  pid = fork();
  if (pid == 0) {
    execvp(args[0], args);
    if (errno == ENOENT) {
      fprintf(stderr, "vtsh: command not found: %s\n", args[0]);
      exit(EXIT_FAILURE);
    }
    perror("vtsh");
    exit(EXIT_FAILURE);
  }
  if (pid == -1) {
    perror("vtsh");
    return EXIT_FAILURE;
  }
  do {
    wpid = waitpid(pid, &child_status, 0);
  } while (wpid == -1 && errno == EINTR);

  if (WIFEXITED(child_status) && WEXITSTATUS(child_status) == 0) {
    return EXIT_SUCCESS;
  }

  return EXIT_FAILURE;
}