#include "don_mando_retry.h"
#include <assert.h>
#include <stdio.h>
int main(void)
{
    don_mando_retry_t r={0};
    int64_t t=1000;
    for(unsigned i=0;i<5;i++){
        assert(don_mando_retry_due(&r,t));
        don_mando_retry_fail(&r,t);
        assert(!don_mando_retry_due(&r,t));
        t=r.next;
    }
    assert(don_mando_retry_paused(&r)&&!don_mando_retry_due(&r,t+60000));
    don_mando_retry_reset(&r,t);
    assert(don_mando_retry_due(&r,t)&&!don_mando_retry_paused(&r));
    don_mando_retry_fail(&r,t);
    assert(!don_mando_retry_due(&r,t+349)&&don_mando_retry_due(&r,t+350));
    don_mando_retry_reset(&r,t+350);
    assert(!r.count&&don_mando_retry_due(&r,t+350));
    puts("Mando advertising retry, bounded cooldown, and user recovery PASS");
}
