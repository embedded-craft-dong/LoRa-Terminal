/* Full-size boot verification progress; independent test key, no hardware access. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "boot_ab.h"
#include "monocypher-ed25519.h"
uint8_t update_public_key[32];
static uint8_t secret[64], image[2][UPDATE_MAX_IMAGE], record[2][272];
static unsigned progress_calls;
static uint32_t offsets[2];
void Update_BootProgress(uint32_t base,uint32_t done,uint32_t total) {
 unsigned slot=base==UPDATE_APP_B_BASE;
 assert(base==BootAB_Base(slot));assert(total>=8 && total<=UPDATE_MAX_IMAGE);
 if(done<=4096)offsets[slot]=0;
 assert(done>offsets[slot] && done-offsets[slot]<=4096 && done<=total);
 offsets[slot]=done;++progress_calls;
}
static int word(uint32_t a,uint32_t n) { (void)a;(void)n;assert(0);return 0; }
static void refresh(void) { }
static void put(uint8_t *p,uint32_t n) { for(unsigned i=0;i<4;i++)p[i]=(uint8_t)(n>>(8*i)); }
static void package(unsigned slot,unsigned size) {
 uint8_t *h=record[slot];
 memset(h,0,256);memset(h+256,255,16);
 put(image[slot],0x20030000);put(image[slot]+4,BootAB_Base(slot)+7);
 memcpy(h,"LTOYUPD1",8);put(h+8,1);put(h+12,UPDATE_BOARD_ID);
 put(h+16,slot+1);put(h+20,size);put(h+24,BootAB_Base(slot));
 crypto_sha512(h+32,image[slot],size);crypto_ed25519_sign(h+96,secret,h,96);
 put(h+AB_COMMIT_OFFSET,UPDATE_COMMIT);put(h+AB_CONFIRMED_OFFSET,AB_CONFIRM_MAGIC);
}
int main(void) {
 uint8_t seed[32]={0};unsigned sizes[]={8,4096,4097,815828,UPDATE_MAX_IMAGE};
 BootAB s={{record[0],record[1]},{image[0],image[1]},word,refresh};
 crypto_ed25519_key_pair(secret,update_public_key,seed);
 for(unsigned j=0;j<sizeof(sizes)/sizeof(sizes[0]);j++) {
  unsigned n=sizes[j], expected=(n+4095)/4096;
  package(0,n);package(1,n);progress_calls=0;
  assert(BootAB_Select(&s)==1);assert(progress_calls==2*expected);
  image[1][n-1]^=1;progress_calls=0;
  assert(BootAB_Select(&s)==0);assert(progress_calls>=expected && progress_calls<=2*expected);
  image[1][n-1]^=1;
  record[1][96]^=1;progress_calls=0;
  assert(!Update_ImageValid(record[1],image[1]));assert(!progress_calls);
 }
 puts("PASS boot progress: both full-size signed slots, 8/4096/4097/815828/max lengths, bounded chunk progress, corrupt payload fallback, bad signature never feeds");
 return 0;
}
