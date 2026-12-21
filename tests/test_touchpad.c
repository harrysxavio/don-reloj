#include "don_touchpad.h"
#include <assert.h>
#include <stdio.h>
int main(void)
{
    int x=0,y=0;
    don_touchpad_t s={0};
    assert(!don_touchpad_move(&s,150,200,&x,&y));
    don_touchpad_begin(&s,90,90,100);
    assert(!don_touchpad_move(&s,92,88,&x,&y));
    assert(don_touchpad_release(&s,220));
    assert(!don_touchpad_release(&s,221));
    don_touchpad_begin(&s,90,90,300);
    assert(don_touchpad_move(&s,101,89,&x,&y)&&x==22&&y==-2);
    assert(don_touchpad_move(&s,102,91,&x,&y)&&x==1&&y==3);
    assert(don_touchpad_move(&s,400,50,&x,&y)&&x==96&&y==-96);
    assert(!don_touchpad_release(&s,320));
    don_touchpad_begin(&s,90,90,400);don_touchpad_cancel(&s);
    assert(!don_touchpad_release(&s,401));
    don_touchpad_begin(&s,90,90,500);
    assert(!don_touchpad_release(&s,901));
    puts("Touchpad: relative movement, jitter, gain, tap, cancellation PASS");
}
