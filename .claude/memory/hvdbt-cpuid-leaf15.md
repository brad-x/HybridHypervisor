---
name: hvdbt-cpuid-leaf15
description: "Under the hvdbt engine CPUID leaves 0xE-0x15 alias leaf 0xD (XSAVE data), so leaf 0x15 says the TSC runs at ~99 kHz (really 1 GHz); Windows uses the ACPI PM timer for QPC; fix from netsflex e05b644c not yet ported or tested"
metadata:
  node_type: memory
  type: project
  originSessionId: 31faf3ab-665c-4d99-93da-81d2a2b7fa33
  modified: 2026-12-06T17:36:44.210Z
---

**Bug (measured 2026-12-06, run cpuid1 on w11eng, installed qemu-hvdbt):** patch 0006's `hvdbt_cpuid` raises the max basic leaf to 0x15, but Haswell-noTSX's `cpuid_level` is 0xD. QEMU's `cpu_x86_cpuid` answers any leaf above `cpuid_level` with the top leaf's data (Intel behaviour). So leaves 0xE–0x15 all return leaf 0xD.0: `eax 7 ebx 0x340 ecx 0x340 edx 0`. The glue's 1 GHz fallback for 0x15 only fires when EAX or EBX is 0, so it never fires. Leaf 0x15 claims crystal 832 Hz, TSC = 832*832/7 ≈ 98,889 Hz. The measured TSC rate is 999,980,653 Hz.

**Effect:**
- 0xE–0x14: none in practice. Software reads them only behind feature bits (RDT, SGX, PT), all off on Haswell-noTSX.
- Linux: none. 832 Hz → crystal 0 kHz, so it ignores the leaf and calibrates.
- Windows: `QueryPerformanceFrequency` = 3,579,545 Hz, the ACPI PM timer. So QPC is a port read that exits the engine to QEMU on every call, instead of an in-guest TSC read.
- Not proven: that the bogus 0x15 is why Windows rejects the TSC. Invariant-TSC and hypervisor signals also matter.

**Fix:** netsflex/Virtualx86onAppleSilicon e05b644c. In `hvdbt_cpuid`, zero leaves above `env->cpuid_level` up to 0x15 before the fix-ups; the existing 0x15 fallback then reports 1 GHz (eax 1, ebx 1, ecx 1e9). It also sets edx 0 for 0x15.

**Test plan, offered, not run:**
1. Build a w11gl debug binary with the fix.
2. Rerun `NOHASH=1 PROG=cpuid15 PROGTIME=10 engrun.sh LABEL`. The probe is `~/w11d-tools/cpuid15.c/.exe`; it prints leaves 0, 0xD, 0xE–0x15, the measured TSC rate and QPF.
3. If QPF changes to 10 MHz (TSC-based QPC), make a qemu-hvdbt patch 0006 PR (port and formula revisions) and measure QPC call cost before and after.
4. If it doesn't change, the fix is still correct but cosmetic.

Related: [[hvdbt-qemu]], [[windows-hvdbt-crash]]. The netsflex fork is summarised in [[hvdbt-qemu]].
