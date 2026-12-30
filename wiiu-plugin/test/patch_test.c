/* PC test of src/c2w_patch.c on a decrypted c2w.img (mbedtls/: stand-ins, no encryption):
 * patch_test <c2w.dec.img> <out> <1: out of Nintendont, 2: the Wii VC's file, 3: that, out of Nintendont> [slots ProMote stays out of] */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "c2w_patch.h"
unsigned char fake_sum[20];
int main(int c, char **v){ static uint8_t b[1<<20]; FILE*f=fopen(v[1],"rb"); size_t n=fread(b,1,sizeof b,f); fclose(f); uint8_t key[16]={0};
 memcpy(fake_sum,b+0x1B0,20); uint32_t own[8]={0}; int vc=c>3&&atoi(v[3])>=2, nn=c>3&&(atoi(v[3])&1); for(int i=4;i<c;i++) own[atoi(v[i])>>5]|=1u<<(atoi(v[i])&31);
 int r=c2w_patch(vc,b,n,key,fake_sum, own, nn); printf("patch %d, %zu bytes\n",r,n); if(r) return 1; r=c2w_patch(vc,b,n,key,fake_sum, own, nn); printf("a second time refused: %d\n",r); f=fopen(v[2],"wb"); fwrite(b,1,n,f); fclose(f); return 0; }
