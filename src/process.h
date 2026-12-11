#pragma once

#include <stdbool.h>
#include <unistd.h>

#include "parser.h"

struct job {
  size_t jid;
  pid_t pid;
  struct instruction instruction;
};

extern struct job* g_jobs_array;
extern size_t g_jobs_count;

bool vtsh_create_process(char** args);
void vtsh_job_start_print(struct job job);
void vtsh_jobs_print(struct job* jobs);
void vtsh_job_finish_print(struct job job);
bool vtsh_create_pipe_process(char*** commands, size_t n);
bool vtsh_create_background_process(struct instruction* instruction);
void vtsh_wait_job(void);
void vtsh_reload_jobs(void);
void vtsh_execute_child(char** args);