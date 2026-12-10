#pragma once
#include <stdbool.h>

#include "process.h"
void vtsh_alloc_error_print(void);
bool vtsh_too_many_bg_print(void);
void vtsh_job_start_print(struct job job);
void vtsh_job_finish_print(struct job job);
void vtsh_job_terminate_print(struct job job);
void vtsh_jobs_print(struct job* jobs);
void vtsh_job_not_found_print(struct job job);
void vtsh_array_print(void* arr, size_t size);
