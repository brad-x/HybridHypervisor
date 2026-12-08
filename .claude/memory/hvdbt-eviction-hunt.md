---
name: hvdbt-eviction-hunt
description: "SOLVED 2026-12-07: hvdbt stale-translated-code faults (monitor/triple faults, old 'Welcome hang') = monitor-filled hash tables skipped by flushes; HybridHypervisor #5, engine hvdbt-2026.12.07; how it was found, tools kept"
metadata:
  node_type: memory
  type: project
  originSessionId: a578fd33-008a-45df-a7b3-867da506eac0
  modified: 2026-12-08T07:31:30.650Z
---

**Bug:** Windows 11 (4 vCPUs) under the engine hit a monitor fault ("re-fetching translated code after a stale Unknown instruction" → "monitor fault: esr 0x2000000") or a triple fault about 1 boot in 6, right after a code-cache flush. Old runs with it: ahci4, fix8 (the "logon Welcome hang"), imD16, imH2, imH5, tlbiB1, watch5, d2_6, d2_9, d3_2.

**Cause:** monitor.c `view_insert_here` fills a view's hash table from the block index without a host call, in views the host never translated in (above the host's `view_high`). Every host loop over views (`v <= view_high`: ring-eviction hash clear, full-flush hash clear, PIC epoch bump, block-kill full scan) skipped them, so stale entries survived flushes and kills.

**How it was found:**
- d4 loop (ring off, `LC_HVDBT_NO_P0_RING=1`): faults persisted, so the ring was a red herring.
- e1 loop: `~/hvdbt-test/forensic_patch.py` build (`-fz`) printed `[fz]` lines at the fault. e1_7: lookup result x22 = faulting pc, stale value in view 246's hash (entry 0x2633 = x17).
- f1 loop with the fix (`viewfix_patch.py`, build `-fx`): 30 boots, 0 faults.

**Fix (merged):** HybridHypervisor PR #5, two commits: picfix (a ring eviction bumps every view's PIC epoch) + `HVSHARE_VIEW_HIGH` (u32 at OFF_HVSHARE+32 raised by the monitor; host `views_high()` = max, used in the 4 loops). Tag `hvdbt-2026.12.07` (8f2d9b4, lightweight by mistake). Packaged as qemu-hvdbt port rev 14 / formula rev 5 (macports-custom #28, homebrew-custom #13); later rev 15 / 6 added the #9/#10 fixes ([[hvdbt-qemu]]).

**Still open in HybridHypervisor:** #6 EOI hang (vector 0x2f stuck in ISR+IRR; cases d1_6, d4_5, f1_9, pkg14_h1, user's VM), #7 spontaneous bugcheck/reset (~1 in 40; 0xD1 heap corruption in hvmsr1; might partly have been the kill-loop half of this bug), #8 engine freeze (vCPU ignores stop kicks in hv_vcpu_run). Closed: #9, #10 (fixed, rev 15), #11 (model 0x97 kept by user decision). New, not filed yet: lost reboot and NTFS deadlock, see [[windows-11-vm-incidents]].

**Debug tree** (Air, `~/hvdbt-test/w11gl`): builds `-fix`, `-fz`, `-fx`, `-t910`, `-pkg14`; patch scripts in `~/hvdbt-test/*_patch.py` with `.pre-<name>` originals. Loop scripts `w11test/{d4,e1,f1}loop.sh`, results in `w11test/runs/`. Test VM `w11eng` has no QEMU_CUSTOM_BINARY now (uses the installed qemu-hvdbt); old one in vm.yml.bak-t910.

Related: [[windows-hvdbt-crash]], [[hvdbt-qemu]], [[feedback-quiet-test-loops]].
