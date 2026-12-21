#include "don_share_qr.h"
#include "don_spoken_chunk.h"
#include <assert.h>
int main(void){
    char v[280];
    assert(don_qr_link_ok("https://example.org/guia?x=1&y=2"));
    assert(!don_qr_link_ok("javascript:alert('x')"));
    assert(!don_qr_link_ok("https://"));
    assert(!don_qr_link_ok("https:///red"));
    assert(!don_qr_link_ok("https://example.org/salto\n"));
    assert(don_qr_vcard(v,sizeof(v),"Ana, Soto","+56 (9) 1122-3344"));
    assert(strstr(v,"FN:Ana\\, Soto\r\n")&&strstr(v,"TEL:+56911223344\r\n"));
    assert(!don_qr_vcard(v,sizeof(v),"Ana\nTEL:malicioso","+56911223344"));
    assert(!don_qr_vcard(v,sizeof(v),"Ana","+56+911223344"));
    assert(don_spoken_chunk("12345678óx",9)==8);
    assert(don_spoken_chunk("ABC. ¿sigue?",8)==4);
    assert(don_spoken_chunk("Hola, Continuar",10)==6);
    assert(don_spoken_chunk("Corto",10)==5);
    puts("QR escapes vCard; URL validation, UTF-8 and speech boundaries passed");
}
