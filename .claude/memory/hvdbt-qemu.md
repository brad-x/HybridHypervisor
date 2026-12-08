---
name: hvdbt-qemu
description: "HybridHypervisor x86 engine + QEMU 11.1.4 hvdbt patch series, packaged as qemu-hvdbt (MacPorts/Homebrew); repos, PRs, test setup, gotchas (2026-12-01)"
metadata:
  node_type: memory
  type: project
  originSessionId: a003198d-fe81-4400-9c83-a4505afc5bb8
  modified: 2026-12-06T17:26:41.554Z
---

Work of 2026-12-01: running x86 guests fast on Apple silicon with the HybridHypervisor engine from nfzerox/VirtualIntelMacOnAppleSilicon (`Source/HybridHypervisor`), linked into stock QEMU instead of the fork's vendored QEMU.

**Where things live**
- Engine: git.brad-x.com/brad/HybridHypervisor. This is `Source/HybridHypervisor` split out with `git subtree split`, history kept. The full fork would be a 669 MB tarball; this one is about 1 MB.
  - `main` is upstream 17b07cb8 plus LICENSE/README.
  - `hvdbt` adds 10 commits (Linux fixes, AotianNeo fold, monitor rmap/O(1), cpuid via monitor, exact x87, FSGSBASE/rdrand/xsetbv in the engine, AOT cache on by default).
  - Tag `hvdbt-2026.12.01`; the archive sha256 is 2bebf269…9e99. PR #1 is open (asked for a merge commit, not a squash, so the tag stays on main).
- QEMU series: 7 patches against v11.1.4.
  1. bitmap_count_and_clear_atomic
  2. system helpers
  3. TCG hand-off interface
  4. x86/apic hooks
  5. meson `hvdbt_engine` option (`--hvdbt-engine=`)
  6. hvdbt.c glue
  7. PCID under TCG
  - They have Co-Authored-By lines but no Signed-off-by (left for the user).
  - The source of truth is now the patch files in the tap/port repos. The git branch `hvdbt-v11.1.4` was only in a /private/tmp scratchpad. To rebase, `git am` them onto a tag.
- Packaging (see the [[qemu-hvdbt]] skill):
  - macports-custom `emulators/qemu-hvdbt`: merged (PR #4). As of 2026-12-02 (PR #5, merged) it and qemu-utm follow the upstream qemu port's layout: --disable-* baseline plus variants, +target_* variants. Defaults are cocoa/curses/sdl2/usb/spice/vnc/vde/ssh plus targets i386, x86_64, arm, ppc and m68k (the classic Mac OS VMs need ppc and m68k). qemu-hvdbt is now revision 1.
  - Lint gotcha: lint a port copy whose parent dir is its category (`…/emulators/qemu-hvdbt`). Lint UTM subports in place with `port lint subport=qemu-utm7`, because a bare subport name reads the synced index.
  - homebrew-custom `Formula/qemu-hvdbt.rb` + `patches/qemu-hvdbt/`: merged to main. It has not been built (the Air's Homebrew is empty).
  - The Air's MacPorts syncs macports-custom master from /opt/local/var/macports/sources/macports-custom (a git clone owned by brad), so `port sync` pulls merges.
- The engine is enabled at run time with `LC_HVDBT=1`. Without it, the binary is plain TCG.

**Results** (Air, Alpine, `-cpu Haswell-noTSX`): with the engine, boot takes 5.3s (1 vCPU) or 5.1s (4 vCPUs), the loop 1.9s and sha256 1.34s. Plain TCG boots in 18s, with the loop at 17s and sha256 at 6.1s. Debian 13 boots in 22s, and all its hashes are correct. The fork's own build gives the same numbers.

**Gotchas**
- hvdbt reports CPUID family 6 model 0x97 (Alder Lake), so Linux prints "Incomplete global flushes, disabling PCID" under the engine. Under plain TCG the guest uses PCID.
- Under the engine, guest `time` shows user/sys as 0.00. Not investigated.
- The fork adds only PCID, not TSC-deadline or INVPCID; stock TCG warns about all three.
- Building QEMU 11 needs bison >= 3 (target/hexagon), and macOS 27 needs `--disable-pvg`.

**Open/offered, not done:** make hvdbt report a non-Alder-Lake model; clean up checkpatch (hvdbt.c has about 158 long lines); Homebrew build test; upstream submission.

**Idea raised 2026-12-03 (user asked "is it worth exploring"):** carry the hvdbt series as a `+hvdbt` variant of qemu-utm10 (QEMU 10.0.12 + UTM patch) instead of porting UTM's virgl/EGL init forward to 11.1.4 — UTM's QEMU already has Cocoa/SDL GL, Metal scanout, Venus. Risks: the series targets 11.1.4 (TCG/accel refactors since 10.0), UTM's patch touches TCG too, rebases follow UTM's schedule, results need re-measuring. Proposed first step: dry-run the 7 patches against the extracted 10.0.12-utm source and count rejects; also check which QEMU version the fork's vendored copy is. Dry run done 2026-12-03 on Excelsior (UTM 10.0.12 tarball + all qemu-utm10 +gl patches, then `git apply --reject`): 38 of 87 hunks rejected. 0001, 0006 and 0007 apply cleanly. 0002: 3/8 rejected, and include/system/physmem.h doesn't exist in 10.0. 0003 (TCG hand-off): 25/40 rejected (cpu-exec, translator, translate-all, cputlb, tcg.c, translation-block.h). 0004: 6/19 rejected (apic headers, seg_helper, helper.c). 0005 (meson): 4/6 rejected. Almost all of this is upstream 10.0→11.1 drift: UTM's .diff touches only meson.build among the rejected files. In effect it's a backport of the TCG hand-off core. Fork's vendored QEMU version still unchecked. User agreed 2026-12-03: don't carry hvdbt on utm10; bring GL to 11.1.4 instead (see [[gl-venus-stack]]). qemu-hvdbt is at 11.1.4_3 (compressed-firmware patch) on the Air.

**2026-12-06:** engine `main` = ab52cd6 (PR #2 hybrid IRR read = tag hvdbt-2026.12.04; PR #3 AES round-key fix merged after it, NOT yet tagged or packaged).
- Tagged `hvdbt-2026.12.06` (sha256 292fb266…7e3a6f, 1114019 B). MERGED: engine bump (macports-custom #23 rev 11, homebrew-custom #6 rev 2) and the patch 0006 reset fix (#24 rev 12, #7 formula rev 3). Current state: port qemu-hvdbt 11.1.4_12, formula revision 3; HybridHypervisor `main` holds all our engine changes (hvdbt branch merged in; PRs go to main). See [[windows-hvdbt-crash]].
- Write-up for the user: Obsidian `Brad-X/Claude/Windows 11 under the hvdbt engine - corruption and reset hang.md` (2026-12-06).
- Regenerating a patch: worktree of ~/Workspace/brad-x/qemu at v11.1.4, `git am` the 7 patches, fixup + autosquash, then `git -c core.abbrev=8 format-patch --signature="2.39.5 (Apple Git-154)"` so untouched patches stay byte-identical; copy only the changed one.
- netsflex/Virtualx86onAppleSilicon (fork of AotianNeo): has its own IRR fix (1a1e8d98, mutating), CPUID-aliasing fix e05b644c (we lack it), WoW64 pinned views, big x87 rewrite; still has the AES bug.
- Engine repo `Tests/` mostly holds host-side emitter proofs. `Tests/aes-round-key-exit.c` is the first Windows guest test (mingw on the Air: /opt/local/bin/x86_64-w64-mingw32-gcc).
- Bugs from the AotianNeo fold go to AotianNeo/VirtualIntelMacOnAppleSilicon (issues disabled, so PRs from the brad-x fork); nfzerox main lacks those changes.

Related: [[macbook-air-odyssey]], [[git-changes-via-pr]]

**Debug knobs:** `ENGINE_WATCHDOG=<s>` stops the VM after s seconds and prints engine pc/far/exit count/irq stats (x16 often = guest x86 function); QEMU `info registers` shows only the last hand-off state, so a frozen RIP means "never left the engine". Windows 11 hybrid IRR fix: see [[vmctl-qemuctl-merge]] TODO 2.
**2026-12-04:** r8 = HVF ipa-granule-size (macports-custom #15); r9 = Secure Boot vars generated with virt-firmware (#17, py-virt-firmware port). Cocoa GL, UTM extras, retina=off merged (#12–#14). See [[vmctl-qemuctl-merge]], [[utm-hvdbt-merge-framework]].
**2026-12-04:** r8 = HVF ipa-granule-size (macports-custom #15); r9 = Secure Boot vars generated with virt-firmware (#17, py-virt-firmware port). Cocoa GL, UTM extras, retina=off merged (#12–#14). See [[vmctl-qemuctl-merge]], [[utm-hvdbt-merge-framework]].

**State 2026-12-08:** engine tag `hvdbt-2026.12.07` (HybridHypervisor #5); qemu-hvdbt port rev 15 / formula rev 6 (macports-custom #29, homebrew-custom #14, merged), installed on the Air as 11.1.4_15. Patch 0006 now also carries an `include/qemu/timer.h` hunk (`cpu_get_host_ticks` = `mach_absolute_time()*125/3` on arm64 macOS, so TCG's TSC matches the engine's and excludes host sleep) and zeroes CPUID leaves above `cpuid_level` up to 0x15. Windows still uses the PM timer for QPC. See [[hvdbt-eviction-hunt]], [[windows-11-vm-incidents]].
