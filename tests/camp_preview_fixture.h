#pragma once
// Original synthetic art used by native-renderer host previews.
// Deliberately original geometric fixtures, not copies of licensed art.
// Face, ears, tunic, arms and weapon give a useful silhouette/readability
// check while actual device art remains in the private build boundary.
void figure(uint16_t *pixels,int width,int height,int idleH,int feet,int cx,
            bool cat,int motion,uint16_t tunic,bool leader=false) {
  std::fill_n(pixels,width*height,petTransparent);
  const uint16_t skin=cat?0x64ee:0x85c9, dark=0x21c5, edge=0x2946;
  auto plot=[&](int x,int y,uint16_t c){
    int px=cx+x*idleH/20, py=feet-y*idleH/20;
    if (px>=0 && px<width && py>=0 && py<height) pixels[py*width+px]=c;
  };
  for(int y=1;y<=19;++y) for(int x=-12;x<=12;++x) {
    int a=std::abs(x);
    if(y>=13 && y<=17 && a<=5) plot(x,y,skin);
    if(y>=15 && y<=16 && a>=5 && a<=8) plot(x,y,skin);
    if(y==17 && a<=3) plot(x,y,dark);
    if(y==15 && a==2) plot(x,y,0xffdf);
    if(y>=5 && y<=12 && a<=4) plot(x,y,tunic);
    if(y>=8 && y<=11 && a>=5 && a<=7) plot(x,y,skin);
    if(y>=1 && y<=5 && a>=1 && a<=3 && (motion%2==0 || x>0 || y>2)) plot(x,y,edge);
    if(cat || !leader) {
      if(y>=4 && y<=17 && x==9+motion%2) plot(x,y,0xc618);
      if(y==6 && x>=7 && x<=11) plot(x,y,0xdd40);
    } else {
      if((y>=6 && y<=15 && x==11) || ((y==5 || y==16) && x==9) ||
         ((y==6 || y==15) && x==10)) plot(x,y,0xdd40);
      if(y>=5 && y<=16 && x==9) plot(x,y,0xc618);
    }
    if(cat && leader && y>=17 && y<=19 && a<=4) plot(x,y,0x867d);
    if(!cat && leader && y>=18 && y<=19 && a<=3) plot(x,y,0x9225);
  }
}
void setupCamp() {
  using namespace life::art;
  auto tile=[](const Tile &t,uint16_t color,int shape){
    data[t.palette+2]=uint8_t(color); data[t.palette+3]=uint8_t(color>>8);
    for(int y=0;y<t.height;++y) for(int x=0;x<t.width;++x) {
      int u=x%t.height;
      bool on=shape==0 || (shape==1 && y>t.height/4 && y<t.height*3/4) ||
        (shape==2 && y>=t.height/5 && abs(u-t.height/2)<y/2) ||
        (shape==3 && abs(u-t.height/2)+abs(y-t.height/2)<t.height/3);
      data[t.pixels+y*t.width+x]=on?1:0;
    }
  };
  tile(spr_grass_188,0x4c68,0); tile(spr_grass_3,0x2d04,3);
  for(const Tile *t:{&spr_mud_1,&spr_mud_top,&spr_mud_bottom,&spr_mud_corner_tl,
                     &spr_mud_corner_tr,&spr_mud_corner_bl,&spr_mud_corner_br,
                     &spr_mud_down_l,&spr_mud_down_r}) tile(*t,0x9b89,0);
  tile(camp_fence,0x7a64,1);
  tile(Goblin_Tent_1,0xa4a4,2); tile(Goblin_Tent_3,0x9772,2); tile(Goblin_Tent_4,0x86f0,2);
  tile(goblin_banner_1,0xa2bb,1); tile(goblin_banner_2,0xc245,1);
  for(const Tile *t:{&barrel,&spr_rock,&wep_rack_1,&Meat_Drying_Rack,&War_Drum,&Totem,
                     &mushroom_basket,&cooking_pot_1_strip9}) tile(*t,0x72e5,3);
}
void ppm(const char *file,const std::vector<uint16_t> &image) {
  FILE *out=fopen(file,"wb"); assert(out);
  fprintf(out,"P6\n320 240\n255\n");
  for(uint16_t c:image) {
    unsigned char rgb[]={uint8_t((c>>11)*255/31),uint8_t(((c>>5)&63)*255/63),uint8_t((c&31)*255/31)};
    fwrite(rgb,1,3,out);
  }
  fclose(out);
}
