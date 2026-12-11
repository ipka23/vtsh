#include "executor.h"

#include <errno.h>
#include <inttypes.h>
#include <parser.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>

#include "printer.h"
#include "process.h"

#define BUILTIN_STR_SIZE (sizeof(g_builtin_str) / sizeof(g_builtin_str[0]))

char* g_builtin_str[] = {
    "cd", "kys", "exit", "exec", "jobs", "bgs", "kill", "ulimit"
};
int (*g_builtin_func[])(char**) = {
    &vtsh_cd,
    &vtsh_exit,
    &vtsh_exit,
    &vtsh_exec,
    &vtsh_jobs,
    &vtsh_jobs,
    &vtsh_kill,
    &vtsh_ulimit
};

int vtsh_cd(char** args) {
  if (args[1] == NULL) {
    fprintf(stderr, "vtsh: expected argument to \"cd\"\n");
    return EXIT_FAILURE;
  }
  if (chdir(args[1]) != 0) {
    perror("vtsh");
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}

int vtsh_exit(char** args) {
  (void)args;
  if (g_jobs_count == 0 || g_jobs_array == NULL) {
    exit(EXIT_SUCCESS);
  }
  fprintf(stderr, "vtsh: you have running jobs\n");
  return EXIT_FAILURE;
}

int vtsh_exec(char** args) {
  if (args[1] == NULL) {
    fprintf(stderr, "vtsh: expected argument to \"exec\"\n");
    return EXIT_FAILURE;
  }
  execvp(args[1], args + 1);
  perror("vtsh");
  return EXIT_FAILURE;
}

int vtsh_jobs(char** args) {
  (void)args;
  if (g_jobs_array == NULL || g_jobs_count == 0) {
    return EXIT_SUCCESS;
  }
  vtsh_jobs_print(g_jobs_array);
  return EXIT_SUCCESS;
}

int vtsh_kill(char** args) {
  if (args[1] == NULL) {
    fprintf(stderr, "vtsh: expected argument to \"kill\"\n");
    return EXIT_FAILURE;
  }
  bool found_job = false;
  int id = atoi(args[1]);
  for (size_t i = 0; i < g_jobs_count; i++) {
    struct job job = g_jobs_array[i];
    if ((int)job.jid == id || job.pid == id) {
      kill(job.pid, SIGTERM);
      vtsh_job_terminate_print(g_jobs_array[i]);
      g_jobs_array[i].instruction.args_count = 0;
      vtsh_reload_jobs();
      found_job = true;
      break;
    }
  }
  if (!found_job) {
    fprintf(stderr, "kill: %d: no such job\n", id);
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}
// -f fsize, (Kb)
// -n nofile,
// -s stack,(Kb)
// -u nproc,
// -v as (Kb)
int vtsh_ulimit(char** args) {
  if (args[1] == NULL ||
      (strcmp(args[1], "-u") != 0 && strcmp(args[1], "-n") != 0 &&
       strcmp(args[1], "-f") != 0 && strcmp(args[1], "-s") != 0 &&
       strcmp(args[1], "-v") != 0)) {
    fprintf(stderr, "usage: ulimit -u|-n|-f|-s|-v [<value>|unlimited]\n");
    return EXIT_FAILURE;
  }

  int resource;
  rlim_t multiplier = 1;
  switch (args[1][1]) {
    case 'u':
      resource = RLIMIT_NPROC;
      break;
    case 'n':
      resource = RLIMIT_NOFILE;
      break;
    case 'f':
      resource = RLIMIT_FSIZE;
      multiplier = 1024;
      break;
    case 's':
      resource = RLIMIT_STACK;
      multiplier = 1024;
      break;
    case 'v':
      resource = RLIMIT_AS;
      multiplier = 1024;
      break;
    default:
      fprintf(stderr, "ulimit: bad option: %s\n", args[1]);
      return EXIT_FAILURE;
  }

  struct rlimit rl;
  if (getrlimit(resource, &rl) != 0) {
    perror("ulimit");
    return EXIT_FAILURE;
  }

  if (args[2] == NULL) {
    if (rl.rlim_cur == RLIM_INFINITY) {
      puts("unlimited");
    } else {
      printf("%llu\n", rl.rlim_cur / multiplier);
    }
    return EXIT_SUCCESS;
  }

  if (strcmp(args[2], "unlimited") == 0) {
    rl.rlim_cur = RLIM_INFINITY;
  } else {
    long v = atol(args[2]);
    if (v < 0 || (v == 0 && strcmp(args[2], "0") != 0)) {
      fprintf(stderr, "ulimit: invalid value: %s\n", args[2]);
      return EXIT_FAILURE;
    }
    if ((rlim_t)v > RLIM_INFINITY / multiplier) {
      fprintf(stderr, "ulimit: value too large\n");
      return EXIT_FAILURE;
    }
    rl.rlim_cur = (rlim_t)v * multiplier;
  }

  if (setrlimit(resource, &rl) != 0) {
    perror("ulimit");
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}

int vtsh_execute_builtin(char** args, bool* is_builtin) {
  *is_builtin = false;
  if (args == NULL || args[0] == NULL) {
    return EXIT_SUCCESS;
  }
  for (size_t i = 0; i < BUILTIN_STR_SIZE; i++) {
    if (strcmp(g_builtin_str[i], args[0]) == 0) {
      *is_builtin = true;
      return g_builtin_func[i](args);
    }
  }
  return EXIT_SUCCESS;
}

bool vtsh_execute_instruction(char** args) {
  if (args == NULL || args[0] == NULL) {
    return EXIT_SUCCESS;
  }

  bool handled = false;
  int status = vtsh_execute_builtin(args, &handled);
  if (handled) {
    return status;
  }
  return vtsh_create_process(args);
}

bool vtsh_execute_instruction_pipe(char*** cmds, size_t n) {
  return vtsh_create_pipe_process(cmds, n);
}

bool vtsh_execute_instruction_bg(struct instruction* instruction) {
  return vtsh_create_background_process(instruction);
}

size_t vtsh_last_pipeline_index(
    struct command* cmd, size_t first_pipeline_ind
) {
  size_t last_pipeline_ind = first_pipeline_ind;
  while (last_pipeline_ind + 1 < cmd->instructions_count &&
         strcmp(
             cmd->control_operators[last_pipeline_ind],
             CONTROL_OPERATORS_NOTATION[PIPE]
         ) == 0) {
    last_pipeline_ind++;
  }
  return last_pipeline_ind;
}

bool vtsh_run_pipeline(
    struct command* cmd, size_t first_pipeline_ind, size_t last_pipeline_ind
) {
  if (first_pipeline_ind == last_pipeline_ind) {
    bool is_bg = last_pipeline_ind < cmd->control_operators_count &&
                 cmd->control_operators[last_pipeline_ind] != NULL &&
                 strcmp(
                     cmd->control_operators[last_pipeline_ind],
                     CONTROL_OPERATORS_NOTATION[BG]
                 ) == 0;
    if (is_bg) {
      return vtsh_execute_instruction_bg(cmd->instructions[first_pipeline_ind]);
    }
    return vtsh_execute_instruction(
        cmd->instructions[first_pipeline_ind]->args
    );
  }
  size_t instr_count = last_pipeline_ind - first_pipeline_ind + 1;
  char** commands_args[instr_count];
  for (size_t i = 0; i < instr_count; i++) {
    commands_args[i] = cmd->instructions[first_pipeline_ind + i]->args;
  }
  return vtsh_create_pipe_process(commands_args, instr_count);
}

bool vtsh_should_run(char* operator, bool status) {
  if (strcmp(operator, CONTROL_OPERATORS_NOTATION[AND]) == 0) {
    return status == EXIT_SUCCESS;
  }
  if (strcmp(operator, CONTROL_OPERATORS_NOTATION[OR]) == 0) {
    return status == EXIT_FAILURE;
  }
  return true;
}

void vtsh_execute_command(struct command* cmd) {
  size_t instr_count = cmd->instructions_count;
  if (instr_count == 0) {
    return;
  }

  size_t last_pipeline_ind = vtsh_last_pipeline_index(cmd, 0);
  bool status = vtsh_run_pipeline(cmd, 0, last_pipeline_ind);

  while (last_pipeline_ind + 1 < instr_count) {
    char* operator = cmd->control_operators[last_pipeline_ind];
    size_t first_pipeline_ind = last_pipeline_ind + 1;
    last_pipeline_ind = vtsh_last_pipeline_index(cmd, first_pipeline_ind);

    if (vtsh_should_run(operator, status)) {
      status = vtsh_run_pipeline(cmd, first_pipeline_ind, last_pipeline_ind);
    }
  }
}