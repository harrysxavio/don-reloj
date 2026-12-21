#pragma once

/* Small, original, flat illustrations drawn directly by LVGL. No decoding,
 * heap-sized bitmap, or SD read is needed to turn to the next page. */
#define STORY_SKY 0xA7DAE8
#define STORY_NIGHT 0x64679A
#define STORY_GROUND 0x83B684
#define STORY_EAR 0xF7A5B8
#define STORY_PINK 0xFFCBD1
#define STORY_NOSE 0xEF98AC
#define STORY_FACE 0x483044
#define STORY_CREAM 0xFFF3DA

static lv_obj_t *story_shape(lv_obj_t *p,int x,int y,int w,int h,uint32_t rgb,int r)
{
    return block(p,x,y,w,h,rgb,r);
}

static void story_pig(lv_obj_t *p,int x,int y,uint32_t shirt)
{
    story_shape(p,x+10,y+68,67,51,shirt,24);
    story_shape(p,x+24,y+101,15,21,shirt,8);
    story_shape(p,x+52,y+101,15,21,shirt,8);
    story_shape(p,x+7,y+5,29,38,STORY_EAR,13);
    story_shape(p,x+56,y+5,29,38,STORY_EAR,13);
    story_shape(p,x+5,y+19,82,66,STORY_PINK,34);
    story_shape(p,x+25,y+39,7,9,STORY_FACE,4);
    story_shape(p,x+59,y+39,7,9,STORY_FACE,4);
    story_shape(p,x+24,y+52,44,26,STORY_NOSE,14);
    story_shape(p,x+37,y+61,5,8,STORY_FACE,3);
    story_shape(p,x+49,y+61,5,8,STORY_FACE,3);
    story_shape(p,x+11,y+53,9,7,STORY_EAR,4);
    story_shape(p,x+72,y+53,9,7,STORY_EAR,4);
}

static void story_wolf(lv_obj_t *p,int x,int y)
{
    const uint32_t fur=0x655C76, light_fur=0xBEB2CB;
    story_shape(p,x+12,y+60,60,43,fur,24);
    story_shape(p,x+1,y+1,19,40,fur,9);
    story_shape(p,x+51,y+1,19,40,fur,9);
    story_shape(p,x+6,y+10,9,18,0xB68BAC,5);
    story_shape(p,x+56,y+10,9,18,0xB68BAC,5);
    story_shape(p,x+1,y+19,70,56,fur,21);
    story_shape(p,x+18,y+39,7,9,STORY_CREAM,4);
    story_shape(p,x+50,y+39,7,9,STORY_CREAM,4);
    story_shape(p,x+17,y+50,53,28,light_fur,13);
    story_shape(p,x+56,y+50,14,11,STORY_FACE,7);
}

static void story_cloud(lv_obj_t *p,int x,int y,uint32_t shade)
{
    story_shape(p,x,y+12,71,21,shade,11);
    story_shape(p,x+15,y,27,30,shade,14);
    story_shape(p,x+31,y+6,24,22,shade,12);
}

static void story_house(lv_obj_t *p,int x,int y,unsigned scene)
{
    uint32_t side=scene==1?0xEFC472:scene==2?0xC8835E:0xE9937F;
    uint32_t shade=scene==1?0xDC9F50:scene==2?0xA96144:0xC86A62;
    if(scene>=3)story_shape(p,x+107,y+3,21,56,shade,5);
    story_shape(p,x+8,y+41,147,103,side,10);
    /* Tiered gable with softened corners, legible at 410 px. */
    story_shape(p,x+39,y,88,22,shade,10);
    story_shape(p,x+22,y+13,123,23,shade,10);
    story_shape(p,x,y+26,166,25,shade,11);
    if(scene==1){
        for(unsigned i=0;i<5;i++)story_shape(p,x+15+(int)i*30,y+73,6,43,shade,3);
    }else if(scene==2){
        for(unsigned i=0;i<5;i++)story_shape(p,x+32+(int)i*24,y+51,3,86,shade,2);
    }else{
        for(unsigned i=0;i<4;i++)story_shape(p,x+11,y+58+(int)i*22,140,3,shade,1);
        story_shape(p,x+33,y+61,3,19,shade,1);
        story_shape(p,x+111,y+83,3,20,shade,1);
        story_shape(p,x+44,y+105,3,20,shade,1);
    }
    story_shape(p,x+66,y+86,41,58,0x8A5C55,12);
    story_shape(p,x+73,y+108,6,6,STORY_CREAM,3);
    story_shape(p,x+26,y+64,31,28,0xF7F7CA,6);
    story_shape(p,x+40,y+64,3,28,0xDDB275,1);
    story_shape(p,x+26,y+76,31,3,0xDDB275,1);
}

static void story_art(lv_obj_t *canvas,unsigned scene,bool tapped)
{
    const bool night=scene==5;
    story_shape(canvas,0,0,344,257,night?STORY_NIGHT:STORY_SKY,17);
    if(!night){
        story_shape(canvas,252,18,52,52,0xFFE19D,26);
        story_cloud(canvas,22,23,0xE6F5F2);
        story_cloud(canvas,117,49,0xE6F5F2);
    }else{
        story_shape(canvas,251,15,53,53,0xFFF2AD,27);
        story_shape(canvas,270,7,49,49,STORY_NIGHT,25);
        for(int i=0;i<7;i++)story_shape(canvas,18+i*40,20+(i%3)*20,7,7,0xFFF2AD,4);
    }
    story_shape(canvas,0,182,344,75,night?0x557D79:STORY_GROUND,15);
    if(scene==0){
        story_pig(canvas,28,93,0x2D7974);
        story_pig(canvas,126,76,0xC66F79);
        story_pig(canvas,223,93,0x9D7143);
    }else if(scene==5){
        story_pig(canvas,16,98,0x2D7974);
        story_pig(canvas,91,73,0xC66F79);
        story_pig(canvas,164,86,0x9D7143);
        story_wolf(canvas,254,100);
        story_shape(canvas,118,187,109,34,0xB16A4B,17);
        story_shape(canvas,131,184,83,11,0xFFE298,6);
        story_shape(canvas,155,150,8,25,STORY_CREAM,4);
        story_shape(canvas,177,145,8,26,STORY_CREAM,4);
    }else{
        story_house(canvas,151,61,scene);
        if(scene==3)story_pig(canvas,40,85,0x2D7974);
        else story_wolf(canvas,53,111);
        if((scene==1||scene==4)&&tapped){
            story_shape(canvas,120,148,49,6,STORY_CREAM,3);
            story_shape(canvas,111,164,61,6,STORY_CREAM,3);
            story_shape(canvas,120,179,42,6,STORY_CREAM,3);
        }
    }
    if(tapped&&(scene==0||scene==2||scene==3||scene==5)){
        story_shape(canvas,36,14,132,39,STORY_CREAM,18);
        const char *const reaction[]={"Oinc, oinc!", "", "Toc, toc!", "Clac!", "", "Ta-da!"};
        text(canvas,reaction[scene],&lv_font_montserrat_20,STORY_FACE,36,20,132);
    }
}
