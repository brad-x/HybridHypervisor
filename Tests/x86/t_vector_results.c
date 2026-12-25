// Vector instructions whose result once depended on the host or on which registers they used: MIN and MAX with NaNs and zeros, VCMPPS and
// VCMPPD into their own second source, 256-bit VMPSADBW, and dword gathers with qword indices. The expected values are computed here.
#include "flatlibc.h"

typedef union {
    uint8_t b[32];
    uint16_t w[16];
    uint32_t d[8];
    uint64_t q[4];
} V;

static int failures;
static unsigned long checks;

static void check(const char *what, const V *got, const V *want) {
    checks++;
    if (!memcmp(got, want, 32))
        return;
    if (failures++ < 20)
        printf("FAIL %s: %016lx %016lx %016lx %016lx, expected %016lx %016lx %016lx %016lx\n", what, got->q[3], got->q[2], got->q[1], got->q[0], want->q[3],
               want->q[2], want->q[1], want->q[0]);
}

static bool nan32(uint32_t x) { return (x << 1) > 0xFF000000u; }
static bool nan64(uint64_t x) { return (x << 1) > 0xFFE0000000000000u; }
static long key32(uint32_t x) { return x >> 31 ? -(long)(x & 0x7FFFFFFF) : (long)x; } // the two zeros compare equal
static long key64(uint64_t x) { return x >> 63 ? -(long)(x << 1 >> 1) : (long)x; }

// Runs an instruction on ymmD, ymmN and ymmS, any of which may be the same register.
#define RUN(text, D, N, S, out, a, b) \
    __asm__ volatile("vmovdqu %1, %%ymm" #N "\n\tvmovdqu %2, %%ymm" #S "\n\t" text "\n\tvmovdqu %%ymm" #D ", %0" \
                     : "=m"(out) : "m"(a), "m"(b) : "xmm0", "xmm1", "xmm2", "xmm3", "xmm4", "xmm5", "xmm6", "xmm7", "xmm8", "xmm9", "xmm10", "xmm11", \
                     "xmm12", "xmm13", "xmm14", "xmm15")
#define ALIASES(F, ...) \
    F(1, 2, 3, __VA_ARGS__) F(9, 10, 11, __VA_ARGS__) F(2, 9, 3, __VA_ARGS__) F(9, 2, 10, __VA_ARGS__) F(4, 4, 5, __VA_ARGS__) F(12, 12, 13, __VA_ARGS__) \
    F(5, 6, 5, __VA_ARGS__) F(13, 14, 13, __VA_ARGS__) F(6, 7, 7, __VA_ARGS__) F(14, 15, 15, __VA_ARGS__) F(8, 8, 8, __VA_ARGS__)

// Lanes: a NaN first, second and in both; the zeros both ways; ordinary values both ways; an infinity.
static const V ps_a = {.d = {0x7FC00000, 0x3F800000, 0x7FC00001, 0x80000000, 0x00000000, 0x40400000, 0xC0000000, 0xFF800000}};
static const V ps_b = {.d = {0x40000000, 0x7FC00002, 0xFFC00003, 0x00000000, 0x80000000, 0x40000000, 0x40000000, 0x3F800000}};
static const V pd_a[2] = {{.q = {0x7FF8000000000000, 0x3FF0000000000000, 0x8000000000000000, 0x0000000000000000}},
                          {.q = {0x4008000000000000, 0xC000000000000000, 0x7FF8000000000001, 0xFFF0000000000000}}};
static const V pd_b[2] = {{.q = {0x4000000000000000, 0x7FF8000000000002, 0x0000000000000000, 0x8000000000000000}},
                          {.q = {0x4000000000000000, 0x4000000000000000, 0xFFF8000000000003, 0x3FF0000000000000}}};

// form 0: legacy xmm, 1: VEX xmm, 2: ymm. Scalars take the other lanes from the first operand.
static V want_minmax(V a, V b, V old, bool dbl, bool scalar, bool max, int form) {
    V r = a;
    int lanes = scalar ? 1 : (form == 2 ? 32 : 16) / (dbl ? 8 : 4);
    for (int i = 0; i < lanes; i++) {
        if (dbl) {
            bool take = !nan64(a.q[i]) && !nan64(b.q[i]) && (max ? key64(a.q[i]) > key64(b.q[i]) : key64(a.q[i]) < key64(b.q[i]));
            r.q[i] = take ? a.q[i] : b.q[i];
        } else {
            bool take = !nan32(a.d[i]) && !nan32(b.d[i]) && (max ? key32(a.d[i]) > key32(b.d[i]) : key32(a.d[i]) < key32(b.d[i]));
            r.d[i] = take ? a.d[i] : b.d[i];
        }
    }
    if (form == 0)
        r.q[2] = old.q[2], r.q[3] = old.q[3];
    if (form == 1)
        r.q[2] = r.q[3] = 0;
    return r;
}

static V rotate(V v, int by, int size) { // so each lane pair also reaches the low lane, for the scalar forms
    V r;
    for (int i = 0; i < 32; i++)
        r.b[i] = v.b[(i + by * size) & 31];
    return r;
}

#define MINMAX_VEX(D, N, S, op, reg, dbl, scalar, max, form) \
    { \
        V x = N == S ? b : a, out, want = want_minmax(x, b, x, dbl, scalar, max, form); \
        RUN(#op " %%" reg #S ", %%" reg #N ", %%" reg #D, D, N, S, out, a, b); \
        check(#op " " reg #D "," #N "," #S, &out, &want); \
    }
#define MINMAX_LEGACY(op, D, S, dbl, scalar, max) \
    { \
        V out, want = want_minmax(a, b, a, dbl, scalar, max, 0); \
        RUN(#op " %%xmm" #S ", %%xmm" #D, D, D, S, out, a, b); \
        check(#op " xmm" #D "," #S, &out, &want); \
        V mem __attribute__((aligned(16))) = b; \
        __asm__ volatile("vmovdqu %1, %%ymm" #D "\n\t" #op " %2, %%xmm" #D "\n\tvmovdqu %%ymm" #D ", %0" : "=m"(out) : "m"(a), "m"(mem) : "xmm" #D); \
        check(#op " xmm" #D ",mem", &out, &want); \
    }
#define MINMAX(name, max) \
    static void name(V a, V b, bool dbl_input) { \
        if (dbl_input) { \
            MINMAX_LEGACY(name##pd, 1, 2, true, false, max) MINMAX_LEGACY(name##sd, 9, 3, true, true, max) \
            ALIASES(MINMAX_VEX, v##name##pd, "xmm", true, false, max, 1) ALIASES(MINMAX_VEX, v##name##pd, "ymm", true, false, max, 2) \
            ALIASES(MINMAX_VEX, v##name##sd, "xmm", true, true, max, 1) \
        } else { \
            MINMAX_LEGACY(name##ps, 1, 2, false, false, max) MINMAX_LEGACY(name##ss, 9, 3, false, true, max) \
            ALIASES(MINMAX_VEX, v##name##ps, "xmm", false, false, max, 1) ALIASES(MINMAX_VEX, v##name##ps, "ymm", false, false, max, 2) \
            ALIASES(MINMAX_VEX, v##name##ss, "xmm", false, true, max, 1) \
        } \
    }
MINMAX(min, false)
MINMAX(max, true)

static bool predicate(int p, bool unordered, bool lt, bool eq) {
    bool r;
    switch (p & 7) {
        case 0: r = eq; break;
        case 1: r = lt; break;
        case 2: r = lt || eq; break;
        case 3: r = unordered; break;
        case 4: r = !eq; break;
        case 5: r = !lt; break;
        case 6: r = !(lt || eq); break;
        default: r = !unordered; break;
    }
    if (!(p & 8)) // eq lt le unord neq nlt nle ord: false on a NaN for the first four but unord, true for the rest but ord
        return unordered ? (p & 7) == 3 || ((p & 7) >= 4 && (p & 7) != 7) : r;
    switch (p & 7) {
        case 0: return unordered || eq;            // eq_uq
        case 1: return unordered || lt;            // nge
        case 2: return unordered || lt || eq;      // ngt
        case 3: return false;
        case 4: return !unordered && !eq;          // neq_oq
        case 5: return !unordered && !lt;          // ge
        case 6: return !unordered && !lt && !eq;   // gt
        default: return true;
    }
}

static V want_cmp(V a, V b, bool dbl, int p, bool ymm) {
    V r = {{0}};
    for (int i = 0; i < (ymm ? 32 : 16) / (dbl ? 8 : 4); i++) {
        if (dbl) {
            bool u = nan64(a.q[i]) || nan64(b.q[i]);
            r.q[i] = predicate(p, u, !u && key64(a.q[i]) < key64(b.q[i]), !u && key64(a.q[i]) == key64(b.q[i])) ? ~0ULL : 0;
        } else {
            bool u = nan32(a.d[i]) || nan32(b.d[i]);
            r.d[i] = predicate(p, u, !u && key32(a.d[i]) < key32(b.d[i]), !u && key32(a.d[i]) == key32(b.d[i])) ? ~0u : 0;
        }
    }
    return r;
}

#define CMP(D, N, S, op, reg, dbl, imm, ymm) \
    { \
        V x = N == S ? b : a, out, want = want_cmp(x, b, dbl, imm, ymm); \
        RUN(#op " $" #imm ", %%" reg #S ", %%" reg #N ", %%" reg #D, D, N, S, out, a, b); \
        check(#op " " #imm " " reg #D "," #N "," #S, &out, &want); \
    }
#define CMP_ALL(imm) \
    static void __attribute__((noinline)) cmp_##imm(V a, V b, bool dbl_input) { \
        if (dbl_input) { ALIASES(CMP, vcmppd, "xmm", true, imm, false) ALIASES(CMP, vcmppd, "ymm", true, imm, true) } \
        else { ALIASES(CMP, vcmpps, "xmm", false, imm, false) ALIASES(CMP, vcmpps, "ymm", false, imm, true) } \
    }
#define EVERY_PREDICATE(F) F(0) F(1) F(2) F(3) F(4) F(5) F(6) F(7) F(8) F(9) F(10) F(11) F(12) F(13) F(14) F(15) F(16) F(24) F(28) F(31)
EVERY_PREDICATE(CMP_ALL)

static V want_mpsadbw(V a, V b, int imm) {
    V r;
    for (int half = 0; half < 2; half++) {
        int control = imm >> (3 * half) & 7;
        const uint8_t *x = a.b + 16 * half + (control & 4), *y = b.b + 16 * half + 4 * (control & 3);
        for (int i = 0; i < 8; i++) {
            int sum = 0;
            for (int k = 0; k < 4; k++)
                sum += x[i + k] > y[k] ? x[i + k] - y[k] : y[k] - x[i + k];
            r.w[8 * half + i] = (uint16_t)sum;
        }
    }
    return r;
}

#define MPSADBW(D, N, S, imm) \
    { \
        V x = N == S ? b : a, out, want = want_mpsadbw(x, b, imm); \
        RUN("vmpsadbw $" #imm ", %%ymm" #S ", %%ymm" #N ", %%ymm" #D, D, N, S, out, a, b); \
        check("vmpsadbw " #imm " " #D "," #N "," #S, &out, &want); \
    }
static void mpsadbw(V a, V b) {
    ALIASES(MPSADBW, 0) ALIASES(MPSADBW, 0x0d) ALIASES(MPSADBW, 0x1a) ALIASES(MPSADBW, 0x27) ALIASES(MPSADBW, 0x34) ALIASES(MPSADBW, 0x3f)
}

static const uint32_t table[8] = {0x11111111, 0x22222222, 0x33333333, 0x44444444, 0x55555555, 0x66666666, 0x77777777, 0x88888888};
// All four index lanes and all eight mask lanes are set, so an element too many shows in the result.
#define GATHER(op, ireg, D, M, I, count, bits) \
    { \
        V index = {.q = {6, 1, 3, 4}}, mask, old, out, left, want = {{0}}, zero = {{0}}; \
        memset(&old, 0xEE, 32); \
        for (int i = 0; i < 8; i++) \
            mask.d[i] = i >= 4 || (bits >> i & 1) ? 0x80000000u : 0x7FFFFFFFu; \
        for (int i = 0; i < count; i++) \
            want.d[i] = bits >> i & 1 ? table[index.q[i]] : 0xEEEEEEEEu; \
        __asm__ volatile("vmovdqu %2, %%ymm" #D "\n\tvmovdqu %3, %%ymm" #M "\n\tvmovdqu %4, %%ymm" #I "\n\t" #op " %%xmm" #M ", (%5,%%" ireg #I \
                         ",4), %%xmm" #D "\n\tvmovdqu %%ymm" #D ", %0\n\tvmovdqu %%ymm" #M ", %1" \
                         : "=m"(out), "=m"(left) : "m"(old), "m"(mask), "m"(index), "r"(table) : "xmm" #D, "xmm" #M, "xmm" #I); \
        check(#op " " ireg #I " mask " #bits, &out, &want); \
        check(#op " " ireg #I " mask cleared", &left, &zero); \
    }
#define GATHERS(op) \
    GATHER(op, "xmm", 1, 2, 3, 2, 15) GATHER(op, "xmm", 9, 10, 11, 2, 15) GATHER(op, "xmm", 2, 9, 12, 2, 14) GATHER(op, "xmm", 8, 1, 4, 2, 13) \
    GATHER(op, "ymm", 1, 2, 3, 4, 15) GATHER(op, "ymm", 9, 10, 11, 4, 15) GATHER(op, "ymm", 2, 9, 12, 4, 5) GATHER(op, "ymm", 8, 1, 4, 4, 10)

int flat_main(unsigned long a0, unsigned long a1) {
    (void)a0;
    (void)a1;
    for (int by = 0; by < 8; by++) {
        V a = rotate(ps_a, by, 4), b = rotate(ps_b, by, 4);
        min(a, b, false);
        max(a, b, false);
#define PS(imm) cmp_##imm(a, b, false);
        EVERY_PREDICATE(PS)
    }
    for (int by = 0; by < 8; by++) {
        V a = rotate(pd_a[by >> 2], by & 3, 8), b = rotate(pd_b[by >> 2], by & 3, 8);
        min(a, b, true);
        max(a, b, true);
#define PD(imm) cmp_##imm(a, b, true);
        EVERY_PREDICATE(PD)
    }
    V a, b;
    uint64_t x = 0x9E3779B97F4A7C15;
    for (int round = 0; round < 16; round++) {
        for (int i = 0; i < 8; i++) {
            x ^= x << 13, x ^= x >> 7, x ^= x << 17;
            (i < 4 ? a.q : b.q)[i & 3] = x;
        }
        mpsadbw(a, b);
    }
    GATHERS(vpgatherqd)
    GATHERS(vgatherqps)
    printf("Vector results: %lu checks, %d failures\n", checks, failures);
    return failures != 0;
}
