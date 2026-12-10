/* Build-side shim, found before extern/rpmalloc on the include path by mayhem/build.sh.
 * code/src/memory/orxMemory.c does `#include "rpmalloc.c"`; routing rpmalloc to the libc
 * allocator (as upstream itself does for __orxWEB__) lets ASan see orx heap blocks.
 * No upstream file is modified. */
#include <stdlib.h>
#include <malloc.h>
#define rpmalloc(SIZE)                  malloc(SIZE)
#define rprealloc(MEM, SIZE)            realloc(MEM, SIZE)
#define rpfree(MEM)                     free(MEM)
#define rpmalloc_initialize()           0
#define rpmalloc_finalize()
#define rpmalloc_thread_initialize()
#define rpmalloc_thread_finalize(RELEASE)
#define rpmalloc_usable_size(MEM)       malloc_usable_size(MEM)
