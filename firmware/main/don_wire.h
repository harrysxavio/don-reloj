#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
typedef bool (*don_wire_cancel_t)(void);
enum { DON_WIRE_CONNECT=-1, DON_WIRE_TIMEOUT=-2, DON_WIRE_INVALID=-3,
       DON_WIRE_CANCEL=-4, DON_WIRE_CLOSED=-5, DON_WIRE_UPLOAD=-6 };
/* address is in network byte order. Only called on the private hotspot by the app. */
int don_wire_exchange(uint32_t address,uint16_t port,bool post,const char *path,
                      const char *token,const void *data,size_t data_size,
                      char *out,size_t capacity,int timeout,don_wire_cancel_t cancelled);
