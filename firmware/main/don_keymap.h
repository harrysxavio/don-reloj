#pragma once
#include <stdbool.h>

enum { DON_KEYS_SLOTS=16, DON_KEYS_PAGES=5, DON_KEYS_NUMBERS=2 };
static inline char don_key_at(unsigned page,unsigned slot,bool upper)
{
    static const char keys[DON_KEYS_PAGES][DON_KEYS_SLOTS+1]={
        "abcdefghijklmnop",
        "qrstuvwxyz.,-?!@",
        "1234567890.,-@_",
        "!\"#$%&'()*+/:;=",
        "<>?[\\]^`{|}~",
    };
    if(page>=DON_KEYS_PAGES||slot>=DON_KEYS_SLOTS)return 0;
    char c=keys[page][slot];
    return upper&&c>='a'&&c<='z'?(char)(c-'a'+'A'):c;
}
static inline unsigned don_key_slide(unsigned page,int direction)
{
    unsigned low=page<DON_KEYS_NUMBERS?0:DON_KEYS_NUMBERS;
    unsigned high=page<DON_KEYS_NUMBERS?DON_KEYS_NUMBERS-1:DON_KEYS_PAGES-1;
    if(page>high)return 0;
    if(direction<0&&page>low)return page-1;
    if(direction>0&&page<high)return page+1;
    return page;
}
static inline unsigned don_key_mode(unsigned page)
{
    return page<DON_KEYS_NUMBERS?DON_KEYS_NUMBERS:0;
}
