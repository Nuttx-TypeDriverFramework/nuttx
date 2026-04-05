#include "EmbedLibrary.h"
void * pvPortMalloc( size_t xWantedSize );
void vPortFree( void * pv );
void *my_mbdtls_calloc(size_t _Count, size_t _Size)
{
    void *ptr = pvPortMalloc(_Count * _Size);
    El_Assert(ptr != 0);
    El_Memset(ptr, 0, _Count * _Size);
    return ptr;
}
void my_mbdtls_free(void *_Block)
{
    vPortFree(_Block);
}
