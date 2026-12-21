#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef struct { uint32_t at; bool seen; } don_boot_key_t;
/* A GPIO interrupt latches even short presses when the screen ticks slowly.
   Falling edges within the same mechanical bounce are treated as one tap. */
static inline bool don_boot_key_take(don_boot_key_t *key,bool fell,uint32_t now)
{
    if(!fell)return false;
    if(key->seen&&(uint32_t)(now-key->at)<350u)return false;
    key->at=now;key->seen=true;
    return true;
}
