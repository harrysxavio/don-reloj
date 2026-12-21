#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#define DON_BOOK_DIR "/Don/Cuentos/v376"
enum { DON_BOOK_RICITOS=1, DON_BOOK_LIEBRE, DON_BOOK_CERDITOS, DON_BOOK_W=288, DON_BOOK_H=170,
       DON_BOOK_IMAGE_BYTES=DON_BOOK_W*DON_BOOK_H*2, DON_BOOK_FX_A=0, DON_BOOK_FX_B, DON_BOOK_FX_C };
typedef enum { DON_BOOK_OK,DON_BOOK_NO_FILES,DON_BOOK_CORRUPT,DON_BOOK_NO_RAM } don_book_status_t;
typedef struct {int16_t x,y;} don_book_target_t;
typedef struct {
    const char *title,*line;
    const char *prompt[3];
    uint8_t variants;
    bool independent;
    don_book_target_t targets[3];
} don_book_recipe_t;
static const don_book_recipe_t don_book_ricitos[]={
    {0}, /* Chapters are indexed from 1. */
    {"Una puerta pequenita","Ricitos llega a una casa. Habra alguien?",{"Toca la puerta"},1,false,{{203,87}}},
    {"Tres tazones","Sopla, tirita y prueba hasta encontrar el tazon justo.",{"Caliente","Frio","Justo"},3,true,{{68,123},{143,128},{222,133}}},
    {"Una cama blandita","A Ricitos ya se le cierran los ojos.",{"Toca la cama"},1,false,{{190,110}}},
    {"Volvieron los osos","Los tres osos se asoman. Hola, Ricitos!",{"Saluda a los osos"},1,false,{{140,103}}},
};
static const don_book_recipe_t don_book_liebre[]={
    {0}, /* Chapters are indexed from 1. */
    {"La gran carrera","Una liebre veloz y una tortuga paciente.",{"Toca la bandera"},1,false,{{145,68}}},
    {"Shhh, que no despierte","Ayuda a la tortuga a pasar junto a la liebre.",{"Toca el caparazon","Otro pasito","Ya puedes salir"},3,false,{{56,127},{99,127},{139,127}}},
    {"La cinta de llegada","Queda poquito. La tortuga ya ve la meta.",{"Toca la cinta"},1,false,{{207,109}}},
    {"Llegaron las dos","La liebre se alegra por su amiga.",{"Toca a los amigos"},1,false,{{145,111}}},
};
static const don_book_recipe_t don_book_cerditos[]={
    {0}, /* Chapters are indexed from 1. */
    {"Tres hermanitos","Los tres cerditos se preparan para construir.",{"Saluda a los cerditos"},1,false,{{141,96}}},
    {"La casita de paja","Se acerca el lobo con ganas de soplar.",{"Toca la casita"},1,false,{{106,98}}},
    {"La casita de madera","El lobo vuelve a tocar la puerta.",{"Toca la puerta"},1,false,{{95,117}}},
    {"La casita de ladrillo","Esta casa es fuerte. Se movera?",{"Toca la casita"},1,false,{{106,98}}},
    {"Todos a salvo","Los cerditos se juntan en un gran abrazo.",{"Junta a los cerditos"},1,false,{{143,111}}},
};
static inline unsigned don_book_chapters(unsigned book)
{
    return book==DON_BOOK_CERDITOS?5u:(book==DON_BOOK_RICITOS||book==DON_BOOK_LIEBRE?4u:0u);
}
static inline const don_book_recipe_t *don_book_recipe(unsigned book,unsigned chapter)
{
    if(!chapter)return NULL;
    switch(book){
    case DON_BOOK_RICITOS: return chapter<5?&don_book_ricitos[chapter]:NULL;
    case DON_BOOK_LIEBRE: return chapter<5?&don_book_liebre[chapter]:NULL;
    case DON_BOOK_CERDITOS: return chapter<6?&don_book_cerditos[chapter]:NULL;
    default: return NULL;
    }
}
static inline bool don_book_path(char *buf,size_t cap,const char *mount,unsigned book,unsigned chapter,const char *ext)
{
    if(!don_book_recipe(book,chapter))return false;
    int n=snprintf(buf,cap,"%s" DON_BOOK_DIR "/%s/%02u%s",mount,
              book==DON_BOOK_RICITOS?"ricitos":book==DON_BOOK_LIEBRE?"liebre":"cerditos",chapter,ext);
    return n>0&&(size_t)n<cap;
}
static inline bool don_book_audio_path(char *buf,size_t cap,const char *mount,unsigned book,unsigned chapter,unsigned variant)
{
    static const char *const suffix[]={"a.wav","b.wav","c.wav"};
    const don_book_recipe_t *const scene=don_book_recipe(book,chapter);
    return scene&&variant<scene->variants&&don_book_path(buf,cap,mount,book,chapter,suffix[variant]);
}
/* Pixel buffers are supplied by the PSRAM-owning caller. Do not expose partial images. */
static inline don_book_status_t don_book_read(const char *mount,unsigned book,unsigned chapter,
                                               unsigned pose,uint8_t pixels[DON_BOOK_IMAGE_BYTES])
{
    static const char *const suffix[]={".rgb","a.rgb","b.rgb","c.rgb"};
    char path[120];
    const don_book_recipe_t *const scene=don_book_recipe(book,chapter);
    if(!scene||pose>scene->variants||!pixels||!don_book_path(path,sizeof(path),mount,book,chapter,suffix[pose]))
        return DON_BOOK_CORRUPT;
    FILE *f=fopen(path,"rb");
    if(!f)return DON_BOOK_NO_FILES;
    const bool ok=fread(pixels,1,DON_BOOK_IMAGE_BYTES,f)==DON_BOOK_IMAGE_BYTES&&fgetc(f)==EOF&&!ferror(f);
    fclose(f);
    if(!ok)return DON_BOOK_CORRUPT;
    if(!pose)return DON_BOOK_OK;
    if(!don_book_audio_path(path,sizeof(path),mount,book,chapter,pose-1))return DON_BOOK_CORRUPT;
    f=fopen(path,"rb");if(!f)return DON_BOOK_NO_FILES;
    fclose(f);
    return DON_BOOK_OK;
}
