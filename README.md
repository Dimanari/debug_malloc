# debug_malloc
A Debug Allocator written in C for finding and solving *all** your memory related issues.\
it detects overflow and underflow write errors, memory leaks, double-free, use after free(when used correctly), and all that while outputting the line of code the error was detected and the source of it.\
*to detect overflow/underflow READ errors you need to use more invasive features or kernel space modules. can be done in C++ overriding the ``[], &`` and ``*`` operators from the returned pointer type.

when adding to a new project add ``code/allocator.h`` and ``code/allocator.c`` to your project, the test file ``code/test_memory.c`` should be removed when using in a project.

## usage

create the allocator in a global or local scope depending on use case, local scoping is advised

create the allocator using:\
``Allocator_t* my_allocator = AllocatorInitOnHeap(BUFFER_SIZE, LOG_FILE_PTR);``\
or\
``Allocator_t* my_allocator = AllocatorInitInBuffer(buffer ,BUFFER_SIZE, LOG_FILE_PTR);``\
``LOG_FILE_PTR`` can be ``NULL`` and will default to ``stderr`` in that case.

destroy the allocator when done using it, automatically does integrity and leak test:\
``AllocatorDestroy(my_allocator);``\
or with the provided macro which would also ``NULL`` the pointer:\
``ReleaseFunc(AllocatorDestroy, my_allocator);``

when requesting memory from the allocator:\
``void* my_data = malloc_d(my_allocator, SIZE_OF_DATA);``

when releasing:
``free_d(my_data);`` will release ``my_data`` and ``NULL`` the pointer\
``free_safe_d(my_allocator, my_data);`` will release ``my_data`` and ``NULL`` the pointer but will gurantee logs are in ``LOG_FILE_PTR`` even in the case of block corruption.\
you can also use those when you have additional logic:\
``__free_d(my_data);``\
``__free_safe_d(my_allocator, my_data);``\
those will release ``my_data`` but NOT ``NULL`` the pointer - not recommended unless you will also ``NULL`` it manually.

when manually verifying integrity you can use:\
``AllocatorVerify(my_allocator);`` will do an integrity check without a leak test - useful to detecting overflow and underflow WRITE errors.
