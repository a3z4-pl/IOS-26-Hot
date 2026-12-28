#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "skrot.h"
int main(void){ unsigned W=1125*4,H=2436; unsigned long R=1128*4; unsigned char *b=malloc(R*H); for(unsigned long i=0;i<R*H;i++) b[i]=rand(); u64 c[4],f=skrot(b,R*H); for(int k=0;k<4;k++) c[k]=skrot4(b,R,H,W,k);
 int zle=0,wiele=0; for(int t=0;t<1500;t++){ unsigned x=rand()%W,y=rand()%H; b[y*R+x]^=1; int z=0; for(int k=0;k<4;k++) z+=skrot4(b,R,H,W,k)!=c[k]; if(z!=1) zle++; if(t<200&&skrot(b,R*H)==f) wiele++; b[y*R+x]^=1; }
 int pion=0; for(int t=0;t<300;t++){ unsigned x=rand()%(W-8),y=rand()%(H-4); for(int k=0;k<4;k++) b[(y+k)*R+x]^=1; for(int k=0;k<4;k++) pion+=skrot4(b,R,H,W,k)==c[k]; for(int k=0;k<4;k++) b[(y+k)*R+x]^=1; }
 struct timespec a,e; clock_gettime(1,&a); u64 s=0; for(int i=0;i<40;i++) s^=skrot4(b,R,H,W,i&3); clock_gettime(1,&e); printf("bajt zmieniony: zle %d, pelny przeoczyl %d, pasek 4 wiersze przeoczone %d; cwiartka %.2f ms\n",zle,wiele,pion,((e.tv_sec-a.tv_sec)*1e3+(e.tv_nsec-a.tv_nsec)/1e6)/40); return s==3; }
