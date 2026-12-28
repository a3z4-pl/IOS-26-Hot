#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
typedef uintptr_t vm_offset_t; typedef uint64_t vm_size_t; typedef int kern_return_t; typedef int wait_result_t; typedef void*thread_t;
#define KERN_SUCCESS 0
#define NSEC_PER_USEC 1000ull
#define NSEC_PER_MSEC 1000000ull
#define EBUSY 16
#define __unused __attribute__((unused))
typedef void (*thread_continue_t)(void*,wait_result_t);
int printf(const char*,...) __attribute__((format(printf,1,2)));
void delay_for_interval(uint32_t,uint32_t); uint64_t mach_absolute_time(void); void nanoseconds_to_absolutetime(uint64_t,uint64_t*);
bool PE_parse_boot_argn(const char*,void*,int); thread_t current_thread(void); kern_return_t kernel_thread_start(thread_continue_t,void*,thread_t*); void thread_deallocate(thread_t);
