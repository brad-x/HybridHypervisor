// Conversions to integers of NaNs, infinities and values out of range give the integer indefinite, in every flag mode.
#include "flatlibc.h"
static int failures;
static const uint64_t D[] = {0x7FF8000000000000,0xFFF8000000000000,0x7FF0000000000000,0xFFF0000000000000,0x41E0000000000000,0x41F0000000000000,0xC1E0000000200000,0x43E0000000000000,0x4415AF1D78B58C40,0xC415AF1D78B58C40,0x4059000000000000,0xC059000000000000,0x41DFFFFFFFC00000};
static const uint32_t F[] = {0x7FC00000,0xFFC00000,0x7F800000,0xFF800000,0x4F000000,0x4F800000,0xCF800000,0x5F000000,0x60AD78EC,0xE0AD78EC,0x42C80000,0xC2C80000,0x4EFFFFFF};
static double d_of(uint64_t q){double d;memcpy(&d,&q,8);return d;}
static float f_of(uint32_t q){float d;memcpy(&d,&q,4);return d;}
static int32_t w32(double d){return d>-2147483649.0&&d<2147483648.0?(int32_t)d:(int32_t)0x80000000;}
static int64_t w64(double d){return d>=-9223372036854775808.0&&d<9223372036854775808.0?(int64_t)d:(int64_t)0x8000000000000000;}
static void ck(const char*n,int i,uint64_t g,uint64_t w){ if(g!=w){failures++;printf("FAIL %s[%d] got %lx want %lx\n",n,i,g,w);} }
int flat_main(unsigned long a0, unsigned long a1){
  (void)a0, (void)a1;
  for(int i=0;i<13;i++){
    double d=d_of(D[i]); float f=f_of(F[i]); int32_t a; int64_t b; uint32_t v[4]; int n=(D[i]<<1)>0xFFE0000000000000u, m=(F[i]<<1)>0xFF000000u;
    uint32_t ed=n?0x80000000u:(uint32_t)w32(d), ef=m?0x80000000u:(uint32_t)w32(f); uint64_t qd=n?0x8000000000000000u:(uint64_t)w64(d), qf=m?0x8000000000000000u:(uint64_t)w64(f);
    __asm__ volatile("cvttsd2si %1,%0":"=r"(a):"x"(d)); ck("cvttsd2si32",i,(uint32_t)a,ed);
    __asm__ volatile("cvttsd2si %1,%0":"=r"(b):"x"(d)); ck("cvttsd2si64",i,b,qd);
    __asm__ volatile("cvtsd2si %1,%0":"=r"(a):"x"(d)); ck("cvtsd2si32",i,(uint32_t)a,ed);
    __asm__ volatile("cvttss2si %1,%0":"=r"(a):"x"(f)); ck("cvttss2si32",i,(uint32_t)a,ef);
    __asm__ volatile("cvttss2si %1,%0":"=r"(b):"x"(f)); ck("cvttss2si64",i,b,qf);
    __asm__ volatile("movss %1,%%xmm0; shufps $0,%%xmm0,%%xmm0; cvttps2dq %%xmm0,%%xmm0; movdqu %%xmm0,%0":"=m"(v):"m"(f):"xmm0"); ck("cvttps2dq",i,v[1],ef);
    __asm__ volatile("movsd %1,%%xmm0; unpcklpd %%xmm0,%%xmm0; cvttpd2dq %%xmm0,%%xmm0; movdqu %%xmm0,%0":"=m"(v):"m"(d):"xmm0"); ck("cvttpd2dq",i,v[1],ed);
    __asm__ volatile("vmovss %1,%%xmm0; vshufps $0,%%xmm0,%%xmm0,%%xmm0; vcvttps2dq %%xmm0,%%xmm0; vmovdqu %%xmm0,%0":"=m"(v):"m"(f):"xmm0"); ck("vcvttps2dq",i,v[1],ef);
    __asm__ volatile("vcvttsd2si %1,%0":"=r"(a):"x"(d)); ck("vcvttsd2si32",i,(uint32_t)a,ed);
  }
  printf("conversions: %d wrong of 117\n",failures); return failures!=0;
}
