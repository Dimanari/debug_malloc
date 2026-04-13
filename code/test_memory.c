
#include <string.h>

#include "allocator.h"

#define BUFFER_SIZE (20 * MegaByte)
char data[BUFFER_SIZE];
static int RunTest(void);

int main(int argc, char* argv[])
{
	(void)argc;
	(void)argv;

	RunTest();
	return 0;
}

int RunTest(void)
{
	Allocator_t* my_allocator;
	my_allocator = AllocatorInitOnHeap(BUFFER_SIZE, NULL);

	const char* string_test = "this string is for testing overflow\n\
Lorem ipsum dolor sit amet, consectetur adipiscing elit. In venenatis odio ante, iaculis blandit eros iaculis auctor. \
Duis consectetur, lacus ac efficitur venenatis, dolor orci ultricies dui, eu rhoncus elit eros vel augue.";

	char* new_string = malloc_d(my_allocator, 100);
	char* next_block = malloc_d(my_allocator, 200);

	strcpy(new_string, string_test); // memory overflow corrupting next_block

	free_d(next_block); // trying to free corrupted cell without provinding allocator

	AllocatorVerify(my_allocator); // should output data corrupted after cell
	// no one can fix it. I just terminate. solution is to re-init the allocator, completely invalidating all memory used.

	// new test
	Allocator_t* my_allocator2 = AllocatorInitInBuffer(data ,BUFFER_SIZE, NULL);

	char* new_string2 = malloc_d(my_allocator2, 50);
	char* new_string3 = malloc_d(my_allocator2, 32);
	new_string = malloc_d(my_allocator2,22); // not freed later

	__free_d_safe(my_allocator,new_string2); // warning trying to free with wrong allocator
	free_d(new_string2);

	__free_d_safe(my_allocator2, new_string3);
	free_d(new_string3); // warning double free
	free_d_safe(my_allocator2, new_string2); // warning trying to free NULL

	AllocatorVerify(my_allocator2); // should be OK
	
	ReleaseFunc(AllocatorDestroy, my_allocator2); // should output data not freed
	ReleaseFunc(AllocatorDestroy, my_allocator); // should output data not freed on cell

	return 0;
}