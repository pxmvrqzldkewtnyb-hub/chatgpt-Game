#include <gb/gb.h>
#include <gbdk/font.h>
#include <gbdk/console.h>
#include <stdint.h>
#include <stdio.h>

/* ExpLoRe v2.0: title menu, scrolling platform level, coins and score.
   Controls: Left/Right move, A/B jump, Start start/pause, Select title. */

#define WORLD_TILES 96u
#define WORLD_PX (WORLD_TILES * 8u)
#define COINS 8u

static const uint8_t bg_tiles[] = {
  /* blank */
  0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
  /* ground */
  0xFF,0,0x81,0,0xBD,0,0xA5,0,0xA5,0,0xBD,0,0x81,0,0xFF,0,
  /* platform */
  0xFF,0,0xFF,0,0x18,0,0x18,0,0x18,0,0x18,0,0x18,0,0x18,0
};

/* Sprite tiles 0-9 digits, 10 coin, 11 explorer. */
static const uint8_t spr_tiles[] = {
  0x3C,0,0x66,0,0x6E,0,0x76,0,0x66,0,0x66,0,0x3C,0,0,0,
  0x18,0,0x38,0,0x18,0,0x18,0,0x18,0,0x18,0,0x3C,0,0,0,
  0x3C,0,0x66,0,0x06,0,0x0C,0,0x30,0,0x60,0,0x7E,0,0,0,
  0x7C,0,0x06,0,0x06,0,0x3C,0,0x06,0,0x06,0,0x7C,0,0,0,
  0x0C,0,0x1C,0,0x2C,0,0x4C,0,0x7E,0,0x0C,0,0x0C,0,0,0,
  0x7E,0,0x60,0,0x60,0,0x7C,0,0x06,0,0x06,0,0x7C,0,0,0,
  0x1C,0,0x30,0,0x60,0,0x7C,0,0x66,0,0x66,0,0x3C,0,0,0,
  0x7E,0,0x06,0,0x0C,0,0x18,0,0x18,0,0x18,0,0x18,0,0,0,
  0x3C,0,0x66,0,0x66,0,0x3C,0,0x66,0,0x66,0,0x3C,0,0,0,
  0x3C,0,0x66,0,0x66,0,0x3E,0,0x06,0,0x0C,0,0x38,0,0,0,
  /* coin */
  0x18,0,0x3C,0,0x7E,0,0x7E,0,0x7E,0,0x7E,0,0x3C,0,0x18,0,
  /* explorer */
  0x3C,0,0x7E,0,0xDB,0,0xFF,0,0x3C,0,0x3C,0,0x66,0,0xC3,0
};

static const uint16_t coin_x[COINS] = {112,208,288,376,464,552,640,704};
static const uint8_t coin_y[COINS] = {104,88,112,80,104,88,112,96};
static uint8_t taken[COINS];

static uint16_t px, cam, score;
static uint8_t py, grounded, state, previous, loaded_to;
static int8_t vy;

static uint8_t platform(uint8_t x, uint8_t y) {
  return ((x>=10 && x<=14 && y==13) ||
          (x>=21 && x<=25 && y==11) ||
          (x>=34 && x<=38 && y==13) ||
          (x>=46 && x<=50 && y==10) ||
          (x>=59 && x<=63 && y==12) ||
          (x>=73 && x<=77 && y==10) ||
          (x>=84 && x<=88 && y==13));
}
static uint8_t tile_at(uint8_t x, uint8_t y) {
  if (y>=16) return 1;
  if (platform(x,y)) return 2;
  return 0;
}
static void load_col(uint8_t world_col) {
  uint8_t y, map_col=world_col & 31u;
  for (y=0;y<18;y++) set_bkg_tile_xy(map_col,y,tile_at(world_col,y));
}
static uint8_t solid(int16_t x, int16_t y) {
  if (x<0 || x>=WORLD_PX || y<0 || y>=144) return 0;
  return tile_at((uint8_t)(x>>3),(uint8_t)(y>>3)) != 0;
}
static void score_draw(void) {
  uint8_t d[4],i;
  uint16_t n=score;
  for(i=0;i<4;i++){ d[3-i]=(uint8_t)(n%10); n/=10; }
  for(i=0;i<4;i++){
    set_sprite_tile(9+i,d[i]);
    move_sprite(9+i,120+i*8,24);
  }
}
static void title(void) {
  DISPLAY_OFF;
  fill_bkg_rect(0,0,20,18,0);
  font_init();
  font_set(font_load(font_spect));
  printf("\n\n\n");
  printf("      EXPLORE\n\n");
  printf("  GAME BOY ADVENTURE\n\n\n");
  printf("    PRESS START\n\n");
  printf("  MOVE: LEFT / RIGHT\n");
  printf("  JUMP: A OR B\n");
  SHOW_BKG; SHOW_SPRITES;
  DISPLAY_ON;
  state=0;
}
static void begin_game(void) {
  uint8_t i,x;
  DISPLAY_OFF;
  BGP_REG=0xE4; OBP0_REG=0xE4;
  set_bkg_data(0,3,bg_tiles);
  set_sprite_data(0,12,spr_tiles);
  SPRITES_8x8;
  px=16; py=120; vy=0; grounded=0; cam=0; score=0;
  for(i=0;i<COINS;i++){
    taken[i]=0;
    set_sprite_tile(1+i,10);
    move_sprite(1+i,(uint8_t)(coin_x[i]+8),(uint8_t)(coin_y[i]+16));
  }
  set_sprite_tile(0,11);
  move_sprite(0,24,136);
  score_draw();
  loaded_to=32;
  for(x=0;x<32;x++) load_col(x);
  SCX_REG=0;
  SHOW_BKG; SHOW_SPRITES;
  DISPLAY_ON;
  state=1;
}
static void update_coins(void) {
  uint8_t i;
  for(i=0;i<COINS;i++) if(!taken[i]){
    int16_t dx=(int16_t)px-(int16_t)coin_x[i];
    int16_t dy=(int16_t)py-(int16_t)coin_y[i];
    int16_t sx=(int16_t)coin_x[i]-(int16_t)cam;
    if(dx<0) dx=-dx;
    if(dy<0) dy=-dy;
    if(dx<12 && dy<12){
      taken[i]=1; score+=10; move_sprite(1+i,0,0); score_draw();
    } else if(sx>=-8 && sx<160) {
      move_sprite(1+i,(uint8_t)(sx+8),(uint8_t)(coin_y[i]+16));
    } else move_sprite(1+i,0,0);
  }
}
static void win_screen(void) {
  DISPLAY_OFF;
  fill_bkg_rect(0,0,20,18,0);
  printf("\n\n\n\n     LEVEL CLEAR!\n\n");
  printf("      SCORE: %u\n\n",score);
  printf("   PRESS START AGAIN");
  DISPLAY_ON;
  state=3;
}
static void tick(void) {
  uint8_t keys=joypad();
  int16_t nx,ny;
  uint16_t sx;

  if((keys&J_SELECT) && !(previous&J_SELECT)){ title(); previous=keys; return; }
  if((keys&J_START) && !(previous&J_START)) state=(state==1)?2:1;
  if(state==2){ previous=keys; wait_vbl_done(); return; }

  nx=(int16_t)px;
  if(keys&J_LEFT) nx-=2;
  if(keys&J_RIGHT) nx+=2;
  if(nx<0) nx=0;
  if(nx>WORLD_PX-8) nx=WORLD_PX-8;
  if(!solid(nx,py+2) && !solid(nx+7,py+2) &&
     !solid(nx,py+7) && !solid(nx+7,py+7)) px=(uint16_t)nx;

  if(grounded && ((keys&J_A)||(keys&J_B)) &&
     !((previous&J_A)||(previous&J_B))){ vy=-6; grounded=0; }

  if(vy<4) vy++;
  ny=(int16_t)py+vy;
  if(vy>=0 && (solid(px+1,ny+7)||solid(px+7,ny+7))){
    py=(uint8_t)((((ny+7)>>3)<<3)-8); vy=0; grounded=1;
  } else if(vy<0 && (solid(px+1,ny)||solid(px+7,ny))){
    vy=0;
  } else { py=(uint8_t)ny; grounded=0; }

  if(py>136){ px=16; py=120; vy=0; grounded=0; cam=0; SCX_REG=0; }

  if(px-cam>80) cam=px-80;
  if(cam>WORLD_PX-160) cam=WORLD_PX-160;
  SCX_REG=(uint8_t)cam;
  while(loaded_to<WORLD_TILES && loaded_to<=(cam>>3)+21){
    load_col(loaded_to++);
  }
  sx=px-cam;
  move_sprite(0,(uint8_t)(sx+8),(uint8_t)(py+16));
  update_coins();

  if(px>=WORLD_PX-24) win_screen();
  previous=keys;
  wait_vbl_done();
}
void main(void) {
  DISPLAY_OFF;
  BGP_REG=0xE4; OBP0_REG=0xE4;
  SHOW_BKG; SHOW_SPRITES;
  title();
  while(1){
    uint8_t keys=joypad();
    if(state==0 || state==3){
      if(keys&J_START) begin_game();
      previous=keys;
      wait_vbl_done();
    } else tick();
  }
}
