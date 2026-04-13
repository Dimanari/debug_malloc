#define ALOC_IMPLE
#include <stdint.h>
#include <stdlib.h> // malloc & free
#include "allocator.h"

#define MAGIC_WORD 0x2B00B1E2
#define CHUNK_SIZE 64 // 512-bit alignment
#define MAGIC_WORD_COUNT 4
#define AlignWordSize(a) (a + ((-a) & (WORD_SIZE - 1)))
#define AlignChunkSize(a) (a + ((-a) & (CHUNK_SIZE - 1)))
#define IS_FINAL 0x80808080
// defined for 64-bit
typedef struct DataCell
{
	uint64_t magic_word;
	size_t allocator_addr;
	size_t allocation_size;
	size_t line_source;
	const char* file_source;
	uint64_t is_allocated;
	size_t real_size;
	uint64_t magic_word_end;
}DataCell_t;

struct Allocator
{
	size_t allocator_addr;
	size_t allocator_size;
	FILE* log_file_output;
	char is_malloced;

	uint64_t magic_word[MAGIC_WORD_COUNT]; // test for memory underflow errors & aligned data to 64 bytes
	char data[1];
};

#define MEMORY_VAL 0
#define MINIMUM_SIZE_REQ (offsetof(Allocator_t, data) + 4 * sizeof(DataCell_t))

#ifndef MAX
#define MAX(a,b) (((a) > (b)) ? (a) : (b))
#endif
// static functions
static int AllocatorFreeCell(Allocator_t* aloc, DataCell_t* cell, size_t line, const char* file);
static void PrintBuffer(void* buffer, size_t size, FILE* file); // warning no sanity
static void InitDataCell(DataCell_t* cell, size_t size, size_t allocator_addr, size_t line_source, const char* file_source, size_t allocated);
static void SetMemory(void* data, int value, size_t size);
static char TestZero(void* data, int value, size_t size);
static DataCell_t* GetNextCell(DataCell_t* current);
static DataCell_t* SplitDataCell(DataCell_t* current, size_t size);
static DataCell_t* MergeCells(DataCell_t* current, DataCell_t* next);
static void ZeroTrail(DataCell_t* cell);
static int VerifyCell(Allocator_t* aloc, DataCell_t* cell, DataCell_t* previous);
static int VerifyAllocator(Allocator_t* aloc, size_t line_source, const char* file_source);

Allocator_t* AllocatorInitOnHeap(size_t size, FILE* log_file_output)
{
	size &= (0xffffffff - (CHUNK_SIZE - 1)); // align to chunk size
	void* buffer = malloc(size);
	Allocator_t* aloc = AllocatorInitInBuffer(buffer, size, log_file_output);

	if(NULL == aloc)
	{
		if(NULL == log_file_output)
		{
			log_file_output = stderr;
		}
		if(buffer)
		{
			fprintf(log_file_output, "call to AllocatorInitInBuffer failed, freeing allocation\n");
			free(buffer);
		}
		return NULL;
	}
	aloc->is_malloced = TRUE;
	return aloc;
}

Allocator_t* AllocatorInitInBuffer(void* buffer, size_t size, FILE* log_file_output)
{
	if(NULL == log_file_output)
	{
		log_file_output = stderr;
	}

	size &= (0xffffffff - (CHUNK_SIZE - 1)); // align to chunk size

	if(NULL == buffer)
	{
		fprintf(log_file_output, "Buffer provided is NULL\n");

		return NULL;
	}
	Allocator_t* aloc = (Allocator_t*)buffer;
	if(size < MINIMUM_SIZE_REQ)
	{
		fprintf(log_file_output, "Buffer size not meeting minimum required(%lu). provided only (%lu)\n"
				, MINIMUM_SIZE_REQ, size);
		return NULL; // not enough data
	}

	aloc->allocator_addr = (size_t)aloc;
	aloc->allocator_size = size - offsetof(Allocator_t, data);
	aloc->log_file_output = log_file_output;
	aloc->is_malloced = FALSE;

	for(int i=0;i<MAGIC_WORD_COUNT;++i)
		aloc->magic_word[i] = MAGIC_WORD;
	
	DataCell_t* initial_data = (DataCell_t*)aloc->data;
	InitDataCell(initial_data, aloc->allocator_size - 2 * sizeof(DataCell_t), aloc->allocator_addr, 
		__LINE__, __FILE__, FALSE);
	DataCell_t* final_data = (DataCell_t*)(aloc->data + aloc->allocator_size - sizeof(DataCell_t));
	InitDataCell(final_data, 0, aloc->allocator_addr, 
		__LINE__, __FILE__, IS_FINAL);

	return aloc;
}

int AllocatorDestroy(Allocator_t* aloc)
{
	int status = VerifyAllocator(aloc, __LINE__, __FILE__);
	if(ALE_OK != status)
	{
		return status;
	}
	FILE* log = aloc->log_file_output;
	fprintf(log, "<DESTROYING ALLOCATOR>\n");
	int value = AllocatorVerify(aloc, 1);
	if(aloc->is_malloced)
	{
		free(aloc);
	}

	fprintf(log, "<ALLOCATOR Destroyed>\n\n");
	return value;
}

int AllocatorDefrag(Allocator_t* aloc)
{
	int status = VerifyAllocator(aloc, __LINE__, __FILE__);
	if(ALE_OK != status)
	{
		return status;
	}
	DataCell_t* current = (DataCell_t*)aloc->data;
	DataCell_t* previous = NULL;
	while(current->is_allocated != IS_FINAL)
	{
		previous = current;
		current = GetNextCell(current);

		if(NULL != current && NULL != previous && !current->is_allocated && !previous->is_allocated)
		{
			current = MergeCells(previous, current);
			previous = NULL;
		}
	}

	return (int)ALE_OK;
}

void* _malloc_d(Allocator_t* aloc, size_t size, size_t line, const char* file)
{

	int status = VerifyAllocator(aloc, line, file);
	if(ALE_OK != status)
	{
		return NULL;
	}

	if(0 == size)
	{
		fprintf(aloc->log_file_output, 
			"attempted to allocate no bytes, no memory allocated\nCALLING FROM: %s (%lu)\n\n", 
					file, line);
		return NULL;
	}

	if(aloc->allocator_size < size)
	{
		fprintf(aloc->log_file_output, 
			"attempted to allocate more bytes than total allocator size, %lu requested, %lu total, no memory allocated\nCALLING FROM: %s (%lu)\n\n", 
					size , aloc->allocator_size,
					file, line);
		return NULL;
	}

	DataCell_t* current = (DataCell_t*)aloc->data;

	DataCell_t* previous = NULL;

	while(current->is_allocated != IS_FINAL)
	{
		int status = VerifyCell(aloc, current, previous);
		if((int)ALE_OK != status)
		{
			return NULL;
		}
		if(!current->is_allocated && current->allocation_size > size) // is free and have space
		{
			// fragment
			DataCell_t* test = SplitDataCell(current, size);
			if(NULL == test)
			{
				test = current;
				test->real_size = size;
			}
			ZeroTrail(test);


			int status = VerifyCell(aloc, current, NULL);

			if((int)ALE_OK != status)
			{
				return NULL;
			}

			test->is_allocated = TRUE;
			test->file_source = file;
			test->line_source = line;

			char* out = ((char*)test) + sizeof(DataCell_t);
			return out;
		}
		previous = current;
		current = GetNextCell(current);

		if(NULL != current && NULL != previous && !current->is_allocated && !previous->is_allocated)
		{
			current = MergeCells(previous, current);
			previous = NULL;
		}
	}

	fprintf(aloc->log_file_output, 
		"failed to allocate %lu bytes, no chunk of suitable size found\nCALLING FROM: %s (%lu)\n\n", size,
				file, line);
	return NULL;
}

int _free_d(void* mem, size_t line, const char* file)
{
	if(NULL == mem)
	{
		fprintf(stderr, 
			"attempted to free NULL, no Allocator provided, output defaulted to STDERR, no memory freed\nCALLING FROM: %s (%lu)\n\n",
					 file, line);
		return (int)ALE_FREE_NULL;
	}
	DataCell_t* cell = (DataCell_t*)mem;
	cell--; // go to managed cell
	if(MAGIC_WORD != cell->magic_word || MAGIC_WORD != cell->magic_word_end)
	{
		// can't use allocator derived from corrupted cell data
		fprintf(stderr, 
			"magic word test failed with no Allocator provided, possible data corruption, no memory freed\nCALLING FROM: %s (%lu)\nAllocated At: <REMOVED DUE TO MEMORY CORRUPTION>\n\n", 
					file, line);
		return (int)ALE_MAGIC_WORD_CORRUPTED;
	}

	return AllocatorFreeCell((Allocator_t*)cell->allocator_addr, cell, line, file);
}
int _free_d_safe(Allocator_t* aloc, void* mem, size_t line, const char* file)
{
	int status = VerifyAllocator(aloc, __LINE__, __FILE__);
	if(ALE_OK != status)
	{
		return status;
	}

	if(NULL == mem)
	{
		fprintf(aloc->log_file_output, 
			"attempted to free NULL, no memory freed\nCALLING FROM: %s (%lu)\n\n",
					 file, line);
		return (int)ALE_FREE_NULL;
	}
	DataCell_t* cell = (DataCell_t*)mem;
	cell--; // go to managed cell

	return AllocatorFreeCell(aloc, cell, line, file);
}

int AllocatorFreeCell(Allocator_t* aloc, DataCell_t* cell, size_t line, const char* file)
{
	int status = VerifyAllocator(aloc, line, file);
	if(ALE_OK != status)
	{
		return status;
	}
	FILE* out_err = aloc->log_file_output;

	if(MAGIC_WORD != cell->magic_word || MAGIC_WORD != cell->magic_word_end)
	{
		fprintf(out_err, 
			"magic word test failed, possible data corruption, no memory freed\nCALLING FROM: %s (%lu)\nAllocated At: <REMOVED DUE TO MEMORY CORRUPTION>\n\n", 
					file, line);
		return (int)ALE_MAGIC_WORD_CORRUPTED;
	}
	size_t addr = (size_t)cell;
	size_t addr_aloc = (size_t)aloc;

	if(addr < addr_aloc + offsetof(Allocator_t, data) || addr > addr_aloc + aloc->allocator_size)
	{
		fprintf(out_err, 
			"attempting to free memory not owned by allocator, no memory freed\nCALLING FROM: %s (%lu)\nAllocated At: %s (%lu)\n\n", 
					file, line, cell->file_source, cell->line_source);
		return (int)ALE_NOT_OWNER;
	}

	if(!cell->is_allocated)
	{
		fprintf(out_err, 
			"attempting to free memory already freed, no memory freed\nCALLING FROM: %s (%lu)\nAllocated At: %s (%lu)\n\n",
				file, line, cell->file_source, cell->line_source);
		return (int)ALE_NOT_ALLOCATED;
	}

	cell->is_allocated = FALSE;

	if(cell->real_size != cell->allocation_size)
	{
		char* cell_data = (char*)(cell) + sizeof(DataCell_t);
		if(FALSE == TestZero(cell_data + cell->real_size, MEMORY_VAL, cell->allocation_size - cell->real_size))
		{
			fprintf(out_err, "memory overflowed, possible corruption\nCALLING FROM: %s (%lu)\nAllocated At: %s (%lu)\n\n",
				file, line, cell->file_source, cell->line_source);	
			return (int)ALE_MEMORY_OVERFLOW;
		}			
	}

	return (int)ALE_OK;
}

void PrintBuffer(void* buffer, size_t size, FILE* file)
{
	char* stream = (char*)buffer;
	while(size--)
		putc(*stream++ , file);
}

int AllocatorVerify(Allocator_t* aloc, char test_leaks)
{
	int status = VerifyAllocator(aloc, __LINE__, __FILE__);
	if(ALE_OK == status)
	{
		return (int)status;
	}

	DataCell_t* current = (DataCell_t*)aloc->data;
	DataCell_t* previous = (DataCell_t*)NULL;

	const char *startmsg[] = {"STARTING Allocator Verify Test\n", "STARTING Allocator Verify and Leak Test\n"};
	const char *endmsg[] =  {"ENDING Allocator Verify Test\n", "ENDING Allocator Verify and Leak Test\n"};
	fprintf(aloc->log_file_output, "%s", startmsg[!!(int)test_leaks] );

	while(current->is_allocated != IS_FINAL)
	{
		int result = VerifyCell(aloc, current, previous);
		if(test_leaks) // memory leaks
		{
			if(current->is_allocated == TRUE) // memory wasn't freed
			{

				fprintf(aloc->log_file_output, 
					"Leak Found at Block\nAllocated At: %s (%lu)\nBLOCK DATA:\n", 
					current->file_source, current->line_source);
				PrintBuffer(((char*)current) + sizeof(DataCell_t), current->real_size, aloc->log_file_output);

				fprintf(aloc->log_file_output, 
					"\nEND OF BLOCK\n\n");
			}
		}

		// no idea how to proceed because memory is wrong, can't even test everything
		if(result == ALE_MAGIC_WORD_CORRUPTED ||  result == ALE_NOT_OWNER)
		{
			fprintf(aloc->log_file_output, 
				"Critical Error! Terminating test. %s\n", endmsg[!!(int)test_leaks]);
			return result;
		}
		previous = current;
		current = GetNextCell(current);

		status = MAX(result, status);
	}

	fprintf(aloc->log_file_output, "%s\n", endmsg[!!(int)test_leaks]);

	return status;
}

void InitDataCell(DataCell_t* cell, size_t size, size_t allocator_addr, size_t line_source, const char* file_source, size_t allocated)
{
	cell->magic_word = MAGIC_WORD;
	cell->allocator_addr = allocator_addr;
	cell->allocation_size = AlignChunkSize(size);
	cell->line_source = line_source;
	cell->file_source = file_source;
	cell->is_allocated = allocated;
	cell->real_size = size;
	cell->magic_word_end = MAGIC_WORD;

	ZeroTrail(cell);
}

void SetMemory(void* data, int value, size_t size)
{
	char* stream = (char*)data;
	while(size--)
		(*stream++) = value;
}

char TestZero(void* data, int value, size_t size)
{
	char* stream = (char*)data;
	while(size--)
		if(value != (*stream++))
			return FALSE;
	return TRUE;
}

DataCell_t* GetNextCell(DataCell_t* current)
{
	if(current->is_allocated == IS_FINAL)
		return NULL;
	
	size_t address = (size_t)current;
	address += sizeof(DataCell_t) + current->allocation_size;

	return (DataCell_t*)address;
}

DataCell_t* SplitDataCell(DataCell_t* current, size_t size)
{
	size_t alloc_size = AlignChunkSize(size);
	if(current->allocation_size < alloc_size + sizeof(DataCell_t) * 2)// doesn't have enough to split
		return NULL;
	
	size_t address = (size_t)current;
	address += sizeof(DataCell_t) + alloc_size;

	InitDataCell((DataCell_t*)address, current->allocation_size - alloc_size - sizeof(DataCell_t), 
		current->allocator_addr, __LINE__, __FILE__, FALSE);
	
	current->allocation_size = alloc_size;
	current->real_size = size;

	return current;
}

DataCell_t* MergeCells(DataCell_t* current, DataCell_t* next)
{
	size_t new_size = current->allocation_size + next->allocation_size + sizeof(DataCell_t);
	current->allocation_size = new_size;
	current->real_size = new_size;

	SetMemory(next, -1, sizeof(DataCell_t));

	return current;
}

void ZeroTrail(DataCell_t* cell)
{
	if(cell->real_size != cell->allocation_size)
	{
		char* cell_data = (char*)(cell) + sizeof(DataCell_t);
		SetMemory(cell_data + cell->real_size, MEMORY_VAL, cell->allocation_size - cell->real_size);
	}
}


int VerifyCell(Allocator_t* aloc, DataCell_t* cell, DataCell_t* previous)
{
	if(NULL == aloc)
	{
		fprintf(stderr, 
			"attempted to use NULL allocator, no Allocator provided, output defaulted to STDERR\nAllocated At: %s (%lu)\n\n", 
					cell->file_source, cell->line_source);
		return (int)ALE_ALLOCATOR_NULL;
	}

	FILE* out_err = aloc->log_file_output;

	if(MAGIC_WORD != cell->magic_word || MAGIC_WORD != cell->magic_word_end)
	{
		if(NULL != previous)
		{
			fprintf(aloc->log_file_output, 
				"magic word test failed, possible data corruption\nData corruption possibly caused by a block allocated At: %s (%lu)\n\n", 
					previous->file_source, previous->line_source);
		}
		else
			fprintf(out_err, 
				"magic word test failed, possible data corruption\n\n");
		
		return (int)ALE_MAGIC_WORD_CORRUPTED;
	}
	size_t addr = (size_t)cell;
	size_t addr_aloc = (size_t)aloc;

	if(addr < addr_aloc + offsetof(Allocator_t, data) || addr > addr_aloc + aloc->allocator_size)
	{
		fprintf(out_err, 
			"memory not owned by allocator\nAllocated At: %s (%lu)\n\n", 
					cell->file_source, cell->line_source);
		return (int)ALE_NOT_OWNER;
	}

	if(cell->real_size != cell->allocation_size)
	{
		char* cell_data = (char*)(cell) + sizeof(DataCell_t);
		if(FALSE == TestZero(cell_data + cell->real_size, MEMORY_VAL, cell->allocation_size - cell->real_size))
		{
			fprintf(out_err, "memory overflowed, possible corruption\nAllocated At: %s (%lu)\n\n",
					cell->file_source, cell->line_source);
		
			return (int)ALE_MEMORY_OVERFLOW;
		}
	}

	return (int)ALE_OK;
}

int VerifyAllocator(Allocator_t* aloc, size_t line_source, const char* file_source)
{
	if(NULL == aloc)
	{
		fprintf(stderr, 
			"attempted to use NULL allocator, no Allocator provided, output defaulted to STDERR\nSource: %s (%lu)\n\n", 
					file_source, line_source);
		return (int)ALE_ALLOCATOR_NULL;
	}

	if(aloc->allocator_addr != (size_t)aloc)
	{
		fprintf(stderr, 
			"Address of Allocator is not Allocator\nSource: %s (%lu)\n\n", 
					file_source, line_source);
		return (int)ALE_MAGIC_WORD_CORRUPTED;
	}

	for(int i = 0; i < MAGIC_WORD_COUNT; ++i)
	{
		if(MAGIC_WORD != aloc->magic_word[i])
		{
			fprintf(stderr, 
				"Allocator Magic Word Test Failed\nSource: %s (%lu)\n\n", 
						file_source, line_source);
			return (int)ALE_MAGIC_WORD_CORRUPTED;
		}
	}

	return (int)ALE_OK;
}