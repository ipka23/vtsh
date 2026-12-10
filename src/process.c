#include "process.h"

#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/errno.h>
#include <sys/wait.h>
#include <unistd.h>

#include "executor.h"
#include "printer.h"

#define FILE_NOT_FOUND 127
#define FILE_IS_NOT_EXECUTABLE 126
size_t g_jobs_count = 0;
struct job* g_jobs_array = NULL;

bool vtsh_create_process(char** args) {
  pid_t pid, wpid;
  pid = fork();
  int child_status;
  if (pid == 0) {
    execvp(args[0], args);
    if (errno == ENOENT) {
      fprintf(stderr, "vtsh: command not found: %s\n", args[0]);
      exit(FILE_NOT_FOUND);
    }
    if (errno == EACCES) {
      fprintf(stderr, "vtsh: permission denied: %s\n", args[0]);
      exit(FILE_IS_NOT_EXECUTABLE);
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

void vtsh_execute_child(char** args) {
  bool is_builtin = false;
  int status = vtsh_execute_builtin(args, &is_builtin);
  if (is_builtin) {
    exit(status);
  }
  execvp(args[0], args);
  if (errno == ENOENT) {
    fprintf(stderr, "vtsh: command not found: %s\n", args[0]);
    exit(FILE_NOT_FOUND);
  }
  if (errno == EACCES) {
    fprintf(stderr, "vtsh: permission denied: %s\n", args[0]);
    exit(FILE_IS_NOT_EXECUTABLE);
  }
  perror("vtsh");
  exit(EXIT_FAILURE);
}

bool vtsh_create_pipe_process(char*** commands, size_t n) {
  pid_t pids[n];
  size_t started_proc_count = 0;
  int prev_read_fd = STDIN_FILENO;

  for (size_t i = 0; i < n; i++) {
    int fd[2] = {-1, -1};
    bool has_next = i + 1 < n;
    if (has_next && pipe(fd) != 0) {
      perror("vtsh");
      break;
    }
    int rd = fd[0];
    int wd = fd[1];
    pid_t pid = fork();
    if (pid == -1) {
      perror("vtsh");
      if (has_next) {
        close(rd);
        close(wd);
      }
      break;
    }
    if (pid == 0) {
      dup2(prev_read_fd, STDIN_FILENO);
      if (prev_read_fd != STDIN_FILENO) {
        close(prev_read_fd);
      }
      if (has_next) {
        dup2(wd, STDOUT_FILENO);
        close(rd);
        close(wd);
      }
      vtsh_execute_child(commands[i]);
    }
    pids[started_proc_count++] = pid;
    if (prev_read_fd != STDIN_FILENO) {
      close(prev_read_fd);
    }
    if (has_next) {
      close(wd);
      prev_read_fd = rd;
    }
  }
  if (prev_read_fd != STDIN_FILENO) {
    close(prev_read_fd);
  }

  int status = 0;
  for (size_t i = 0; i < started_proc_count; i++) {
    pid_t wpid;
    do {
      wpid = waitpid(pids[i], &status, 0);
    } while (wpid == -1 && errno == EINTR);

    if (wpid == -1) {
      perror("vtsh");
    }
  }
  if (started_proc_count != n) {
    return EXIT_FAILURE;
  }
  if (WIFEXITED(status) && WEXITSTATUS(status) == 0) {
    return EXIT_SUCCESS;
  }
  return EXIT_FAILURE;
}

bool vtsh_create_background_process(struct instruction* instruction) {
  pid_t pid = fork();

  if (pid == 0) {
    execvp(instruction->args[0], instruction->args);
    if (errno == ENOENT) {
      fprintf(stderr, "vtsh: command not found: %s\n", instruction->args[0]);
      exit(FILE_NOT_FOUND);
    }
    if (errno == EACCES) {
      fprintf(stderr, "vtsh: permission denied: %s\n", instruction->args[0]);
      exit(FILE_IS_NOT_EXECUTABLE);
    }
    perror("vtsh");
    exit(EXIT_FAILURE);
  }
  if (pid == -1) {
    perror("vtsh");
    return EXIT_FAILURE;
  }

  struct job bg_job;
  int bg_status;
  pid_t bg_pid;
  bg_job = (struct job){
      .jid = g_jobs_count + 1, .pid = pid, .instruction = *instruction
  };

  vtsh_job_start_print(bg_job);

  if (g_jobs_count == 0) {
    g_jobs_array = malloc(sizeof(struct job));
    if (g_jobs_array == NULL) {
      return vtsh_too_many_bg_print();
    }
    g_jobs_array[g_jobs_count] = bg_job;
    g_jobs_count++;
  } else {
    struct job* tmp =
        realloc(g_jobs_array, (g_jobs_count + 1) * sizeof(struct job));

    if (tmp == NULL) {
      free(g_jobs_array);
      return vtsh_too_many_bg_print();
    }
    g_jobs_array = tmp;
    g_jobs_array[g_jobs_count] = bg_job;
    g_jobs_count++;
  }
  return EXIT_SUCCESS;
}

void vtsh_reload_jobs(void) {
  size_t new_count = 0;
  for (size_t i = 0; i < g_jobs_count; i++) {
    if (g_jobs_array[i].instruction.args_count != 0) {
      g_jobs_array[new_count] = g_jobs_array[i];
      new_count++;
    }
  }
  g_jobs_count = new_count;
  if (g_jobs_count == 0) {
    free(g_jobs_array);
    g_jobs_array = NULL;
  }
}

void vtsh_wait_job(void) {
  int status;
  pid_t pid;
  while ((pid = waitpid(-1, &status, WNOHANG)) > 0) {
    if (WIFEXITED(status)) {
      for (size_t i = 0; i < g_jobs_count; i++) {
        struct job job = g_jobs_array[i];
        if (job.pid == pid) {
          vtsh_job_finish_print(job);
          g_jobs_array[i] = (struct job){
              .instruction.args_count = 0,
              .instruction.args = NULL,
          };
        }
      }
      vtsh_reload_jobs();
    }
  }
}
