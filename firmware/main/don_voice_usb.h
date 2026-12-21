#pragma once
#include <stdbool.h>
typedef enum { DON_USB_IDLE, DON_USB_WAITING, DON_USB_COPYING, DON_USB_DONE, DON_USB_FAILED, DON_USB_STOPPED } don_usb_status_t;
bool don_usb_voice_start(void);
void don_usb_voice_cancel(void);
bool don_usb_voice_active(void);
don_usb_status_t don_usb_voice_status(void);
unsigned don_usb_voice_count(void);

/* Separate fixed manifest and handshake. The status/cancel API is shared. */
bool don_usb_books_start(void);
bool don_usb_books_selected(void);
unsigned don_usb_books_total(void);
