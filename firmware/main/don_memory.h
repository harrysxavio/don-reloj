#pragma once
#include <stdbool.h>
#include <stddef.h>

#ifdef ESP_PLATFORM
#include "esp_attr.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#define DON_PSRAM_BSS EXT_RAM_BSS_ATTR
static inline size_t don_internal_free(void)
{
    return heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
}
static inline bool don_tls_headroom(void)
{
    return don_internal_free()>=16u*1024u&&
           heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)>=4u*1024u;
}
static inline void don_mem_log(const char *phase)
{
    const unsigned internal=MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT;
    const unsigned dma=MALLOC_CAP_INTERNAL|MALLOC_CAP_DMA|MALLOC_CAP_8BIT;
    ESP_LOGI("don_mem","%s internal=%u largest=%u dma=%u largest_dma=%u",
        phase,(unsigned)heap_caps_get_free_size(internal),(unsigned)heap_caps_get_largest_free_block(internal),
        (unsigned)heap_caps_get_free_size(dma),(unsigned)heap_caps_get_largest_free_block(dma));
}
#else
#define DON_PSRAM_BSS
#endif
