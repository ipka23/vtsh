#include "printer.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

void vtsh_alloc_error_print(void) {
  fprintf(stderr, "vtsh: allocation error\n");
}

bool vtsh_too_many_bg_print(void) {
  fprintf(stderr, "too many background processes");
  return EXIT_FAILURE;
}

void vtsh_job_start_print(struct job job) {
  printf("[%ld] %d\n", job.jid, job.pid);
}

void vtsh_job_finish_print(struct job job) {
  printf("[%ld] - done\t", job.jid);
  for (size_t i = 0; i < job.instruction.args_count; i++) {
    printf("%s ", job.instruction.args[i]);
  }
  puts("");
}

void vtsh_job_terminate_print(struct job job) {
  printf("[%ld] + terminated \t", job.jid);
  for (size_t i = 0; i < job.instruction.args_count; i++) {
    printf("%s ", job.instruction.args[i]);
  }
  puts("");
}

void vtsh_jobs_print(struct job* jobs) {
  for (size_t i = 0; i < g_jobs_count; i++) {
    struct job job = jobs[i];
    printf("[%ld] %d\t", job.jid, job.pid);
    if (job.instruction.args_count == 0 || job.instruction.args == NULL) {
      printf("NULL_JOB");
      continue;
    }
    for (size_t j = 0; j < job.instruction.args_count; j++) {
      printf("%s ", job.instruction.args[j]);
    }
    puts("");
  }
}
