#pragma once
#ifndef DIMA_ALLOCATOR_H
#define DIMA_ALLOCATOR_H
#include <stddef.h>
#include <stdio.h>

// a C and C++ compatible implementation of a debug allocator
// catches you being stupid while doing memory allocations.
// can allocate a heap buffer by itself or use an existing buffer
// requires a minimum size to function, has significant overhead,
// bad for performance due to several checks
// very good for debugging memory issues, identifying leaks, overflow and underflow errors
// double free
// use after free is solved by using the free_d macro(see below)

typedef struct Allocator Allocator_t;

Allocator_t* AllocatorInitOnHeap(size_t size, FILE* log_file_output);
Allocator_t* AllocatorInitInBuffer(void* buffer, size_t size, FILE* log_file_output);
int AllocatorDestroy(Allocator_t* aloc);

// can be used to defrag freed blocks, but allocator merges blocks automatically while attempting to allocate.
int AllocatorDefrag(Allocator_t* aloc);

// don't - use macros instead
void* _malloc_d(Allocator_t* aloc, size_t size, size_t line, const char* file);
int _free_d(void* mem, size_t line, const char* file);
int _free_d_safe(Allocator_t* aloc, void* mem, size_t line, const char* file);

// testing. is used by AllocatorDestroy
int AllocatorVerify(Allocator_t* aloc, char test_leaks);

enum ALLOCATOR_ERROR_e
{
	ALE_OK, ALE_FREE_NULL, ALE_ALLOCATOR_NULL, ALE_NOT_OWNER, ALE_NOT_ALLOCATED, ALE_MAGIC_WORD_CORRUPTED, ALE_MEMORY_OVERFLOW
};

#ifndef KiloByte
#define KiloByte 1024
#endif//KiloByte

#ifndef MegaByte
#define MegaByte (KiloByte * KiloByte)
#endif//MegaByte

#ifndef GigaByte
#define GigaByte (KiloByte * KiloByte * KiloByte)
#endif//GigaByte


#ifndef FALSE
#define FALSE 0
#endif//FALSE

#ifndef TRUE
#define TRUE !(FALSE)
#endif//TRUE

#ifndef ALOC_IMPLE // not in implementation
#define ALOC_IMPLE
// used when calling _malloc_d, to automatically include code location
#define malloc_d(x, y) _malloc_d(x, y, __LINE__, __FILE__)

// used when calling _free_d, to automatically include code location, not reccommended use free_d and free_d_safe instead
#define __free_d(x) _free_d(x,__LINE__, __FILE__)
#define __free_d_safe(aloc, x) _free_d_safe(aloc, x,__LINE__, __FILE__)

// used when calling _free_d, to automatically include code location AND set pointer to NULL afterwards - how to use free properly
#define ReleaseFunc(func, x) {func(x); x = NULL;}
#define free(x) {free(x); x = NULL;}
#define free_d(x) {__free_d(x); x = NULL;}
#define free_d_safe(aloc, x) {__free_d_safe(aloc, x); x = NULL;}

// C compatible default value for leak detection while verifying allocator integrity, because you don't normally test for leaks while the allocator is still in use.
#define AllocatorVerify(x) AllocatorVerify(x, 0) 
#endif//ALOC_IMPLE

#endif//!DIMA_ALLOCATOR_H