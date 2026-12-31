#!/usr/bin/env python3
"""Making room in the reverse map, with functions taken from monitor.c as they are and the rest of the monitor replaced by stubs.
- A view can be evicted while a vCPU enters the engine for the first time, when its rs_top is still 0: nothing may be written there.
- Views held only for shared tables that are gone are released before everything is dropped."""
import os
import re
import subprocess
import sys
import tempfile

source = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Monitor", "monitor.c")).read()


def function(name):
    return re.search(r"^static [^\n;]*\b%s\([^\n;]*\) \{\n.*?^\}\n" % name, source, re.M | re.S).group(0)


program = """
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
typedef uint32_t u32; typedef uint64_t u64; typedef uint8_t u8;
enum { R_FS = 28, R_RS = 27, MAX_VIEWS = 4, KILL_RECLAIM = 1, STOP_SHADOW_FULL = 9 };
#define RMAP_LOW 4096u
#define RMAP_HIGH 65536u
#define LOCK_REQUIRED()
static struct { _Alignas(16) u64 x[32]; u64 rs_top; u64 stat_rmap_reclaim; u8 room[65536]; } ctx, *c = &ctx;
static struct { u64 ring_tx_epoch; u64 rs_saved[MAX_VIEWS]; } cpu, *me = &cpu;
static u64 stacks[MAX_VIEWS];
static u32 view_count = MAX_VIEWS, zap_why, nodes_free, evictable, stale_keepers, dropped_all;
static u64 view_rs_top(u32 i) { return (u64)&stacks[i]; }
static u32 rmap_node_limit(void) { return 1u << 20; }
static u32 rmap_nodes_free(void) { return nodes_free; }
static void rmap_drain_all_slabs(void) {}
static u32 view_evict(void) { if (!evictable) return MAX_VIEWS; evictable--; nodes_free += 40000; return 0; }
static bool keepers_release_stale(void) { if (!stale_keepers) return false; stale_keepers--; evictable++; return true; }
static void shadow_drop_all(void) { dropped_all++; nodes_free = 1u << 20; }
static void stop(u32 a, u64 b, u64 d, u64 e, u64 f) { assert(!"stopped"); }
""" + function("reset_my_return_stacks") + function("rmap_reclaim") + """
static void reclaim(u32 views, u32 keepers) { nodes_free = 0; dropped_all = 0; evictable = views; stale_keepers = keepers; rmap_reclaim(); }
int main(void) {
    me->rs_saved[1] = 1;
    c->x[R_RS] = 0x1234;
    reset_my_return_stacks();                   // a new vCPU: rs_top is 0
    assert(c->x[R_RS] == 0x1234 && stacks[1] == ~0ULL && me->rs_saved[1] == view_rs_top(1));
    c->rs_top = view_rs_top(0);
    reset_my_return_stacks();
    assert(c->x[R_RS] == c->rs_top && stacks[0] == ~0ULL);

    reclaim(2, 0); assert(!dropped_all && nodes_free == 80000);
    reclaim(1, 1); assert(!dropped_all && nodes_free == 80000 && !stale_keepers);
    reclaim(0, 0); assert(dropped_all == 1);
    puts("ok");
}
"""
with tempfile.TemporaryDirectory() as folder:
    path = os.path.join(folder, "t")
    open(path + ".c", "w").write(program)
    subprocess.run(["cc", "-O1", "-w", "-o", path, path + ".c"], check=True)
    sys.exit(subprocess.run([path]).returncode != 0)
