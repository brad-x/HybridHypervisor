---
name: hvdbt-windows-test
description: Test or debug a Windows 11 guest under the hvdbt engine on the test Mac - fresh-overlay boots via vmctl, the System32 hash check, guest programs, RAM dumps, the binary integrity monitor and its search tools. Use for any Windows-under-engine bug (corruption, BSOD, boot or logon hang) or to check an engine change against Windows.
---

# hvdbt Windows test

> **Machines and paths.** This names roles, not machines: **the test Mac** (Apple silicon, macOS 27, Xcode 27, reached with `ssh $TEST_MAC`) and **the Intel Mac** (macOS 26, Xcode 26.3, where Claude's shell runs). `$SRC` is where the repositories are checked out, `$BENCH` the engine test bench on the test Mac, `$GLTEST` the GL test directory (test disk images, `run*.sh`, `tools/winid`, a CGWindowList helper that prints window ids) and `$W11D_TOOLS` the Windows debugging tools. Keep your own host names, paths and addresses in your Claude memory or a `CLAUDE.local.md`, not in this repository.

Everything runs on the test Mac (`ssh $TEST_MAC`). Leave the test Mac to these runs: no other heavy work while a batch is going. Always run through vmctl, with the GUI (the user's real setup: cocoa gl=es, virtio-vga-gl Venus). Never headless, never a hand-rolled QEMU command line.

## VMs and base image

| VM | Use |
|---|---|
| `Windows/w11eng` | The engine. `QEMU_CUSTOM_BINARY` in its vm.yml (in the `VM:` section, e.g. after `HVDBT_ENGINE`) picks the build under test; with none set, the installed qemu-hvdbt is used (the normal state). |
| `Windows/w11eng2` | The integrity-monitor build (`qemu-system-x86_64-im`). |
| `Windows/w11test` | Plain TCG with 2 cores (no forcemulti). Use it for reference data and clean installs. |

- `$BENCH/w11test/base/` holds disk0 (qcow2), efi_vars.fd and tpm. It's an unattended install (`unattend/autounattend.xml`) made under TCG, with local admin `claude`; the password is in `w11test/README` only.
- Every run boots a fresh APFS-clone overlay of base, so runs never change base.
- `ref/system32-dll.sha256` has 3,389 reference hashes, made under TCG.
- `good/` holds verified clean copies of all those DLLs. If base ever changes, refresh both:
  1. `qemu-img convert -O raw` the disk;
  2. `hdiutil attach -readonly -nomount -imagekey diskimage-class=CRawDiskImage`;
  3. `diskutil mount readOnly` the Basic Data partition (macOS reads NTFS natively);
  4. copy the DLLs whose sha256 matches ref.

- The VMs are in `$BENCH/vms` (`QB=dir` picks another folder). The scripts run them with `$BENCH/bin/vmctl` (`VMCTL=path` picks another), a copy of our own, so that updating the installed one doesn't change a test.
- VMs have no monitor socket. `$W11D_TOOLS/hmp.py VM_DIR "info lapic" "nmi" …` runs monitor commands over QMP.

## One run: `engrun.sh`

`$BENCH/w11test/engrun.sh LABEL [VM]`, with results in `w11test/runs/LABEL/`: summary, hashes, mismatches, files/, and boot/end screenshots. It boots, waits up to 240 s for the guest agent, hashes every System32 DLL against ref, follows up on any mismatches (rehash, then dump the file), and shuts down through the agent, falling back to a hard stop.

Environment options:
- `PROG=name PROGARGS=… PROGTIME=s` uploads `$W11D_TOOLS/NAME.exe` and runs it in the guest first. The output goes to NAME.out.
- `GUESTCMD="powershell…"` runs a command, with output in guestcmd.out. `NOHASH=1` skips the hash check.
- `DUMPCORRUPT=1` dumps guest RAM to mem.elf (~13 GB) when 1–40 hashes differ. `HOSTCORE=1` also saves a full QEMU process core.
- Any `LC_HVDBT_*` variable goes through to QEMU (for example `LC_HVDBT_NO_T2=1`).
- The script finds the VM process by matching `qemu-system.*-name VM`, so a custom binary must be named `qemu-system-x86_64-SUFFIX`.

More options:
- `TALLY=1` writes `runs/LABEL/tally`. It also makes the stall reports show the vCPU's live ARM pc/lr at each kick ("at the last kick"); without a tally those read 0.
- `VIM_HYBRID_WATCHDOG=1` (passed through) prints a stall report to `start.out` after 5 s without engine progress: monitor state, QEMU's registers, APIC TPR/IRR/ISR. "Progress" counts translations and monitor events, not executed blocks, so a guest spinning in translated code (a bugcheck, for one) also shows as "no progress".
- `HANGDUMP=1`: when the agent never answers, saves `hang-regs.txt` (`info registers -a`, `info lapic`) and `mem.elf`.
- **Freeze capture** (automatic): if a stall report says "did not stop for a report", a vCPU is stuck inside the engine and the monitor's `stop` would block, so engrun takes a host `sample` (sample.txt) and symbolizes the stall reports (freeze-sym.txt) instead of dumping. A hard stop that fails is followed by `kill -9`.
- **Crash capture** (automatic, after the hash): System events 1001/41/6008 from the last 30 min go to `bugcheck.txt`, and this run's minidump to `minidump.dmp`. Every overlay is fresh, so any such event happened in this run. A summary line "reset during the run: …" carries the stop code.

How to read the summary:
- `0 differing lines` means a clean boot.
- `hash rc=1 … 0 hashes` with the desktop in `afterhash.png` usually means Windows bugchecked and reset during the hash (the agent loses the pending command). Read `bugcheck.txt`.
- `no agent after 240s` means a hang. Look at `end.png`: the TianoCore logo with "Start boot option" is the EFI-logo hang; the logon "Welcome" spinner is a different hang.

## Reboots and resets: `rebootrun.sh`

`$BENCH/w11test/rebootrun.sh LABEL [N] [VM]`: one session on a fresh overlay, then N guest reboots through the agent, waiting `BOOTWAIT` (default 240 s) for the agent each time. It checks the agent really went away, so a reboot that never happened can't pass. On a hang it saves `hangN.png` and registers, or a host sample if the vCPU is frozen in the engine. At the end it records any bugchecks from the session.
- `CRASH=1` bugchecks the guest instead of rebooting it: monitor `nmi` → 0x80 NMI_HARDWARE_FAILURE, and Windows resets at HIGH_LEVEL. It first runs `bcdedit … recoveryenabled no`, `bootstatuspolicy ignoreallfailures` and `reagentc /disable`; without all three, back-to-back crashes land in WinRE "Automatic Repair", which has no agent. Use `BOOTWAIT=300`+ (the crash dump takes time). Killing `wininit.exe` doesn't work: it is a protected process.
- `TALLY=1` and `VIM_HYBRID_WATCHDOG=1` as for engrun.
- Batch loops: `fzloop.sh FIRST LAST` (engrun boots `fzN` with TALLY, watchdog, HANGDUMP and a SysWOW64+drivers hash as extra load) and `rbfz.sh` (rebootrun sessions of 12).

## Known hang signatures

- **Reset hang (fixed 2026-12-06, qemu-hvdbt patch 0006 rev 12+):** after a guest reset, firmware stall report with cr3 `0x7bc01000`, `apic: … tpr 0xf0 … lvt-timer 0x20020 … timer pending` and IRR word 1 = `00000001` (vector 0x20). The engine's TPR/ISR survived the reset and masked the firmware's timer. Reproduce with `CRASH=1 rebootrun.sh`. Orderly reboots never hit it.
- **Engine freeze (open):** "vCPU N: no progress, and it did not stop for a report in 3 s. in_engine 1"; the host sample shows that vCPU's thread in `hv_vcpu_run` the whole time. Seen once in ~70 boots/reboots (during a shutdown). Read `freeze-sym.txt`: the kick pc is either a monitor function or translated code.
- **Spontaneous bugcheck (open, HybridHypervisor #7):** about 1 boot in 40 since the AES fix; stop code not captured yet. engrun keeps the overlay as `runs/LABEL/disk0.qcow2` after a hard stop, so the minidump and event log survive (Automatic Repair runs never let the agent fetch them).
- **Stale translated code (fixed 2026-12-07, HybridHypervisor #5, engine hvdbt-2026.12.07):** "re-fetching translated code after a stale Unknown instruction" then "monitor fault: esr 0x2000000", or a triple fault, right after a `[hvdbt-ring-evict]` or `[hvdbt-flush]` line. The monitor filled hash tables of views the host never translated in, and flushes skipped them. Was about 1 boot in 6.
- **EOI hang (open, #6):** one vCPU halted with vector 0x2f in ISR and IRR (sometimes 0x1f too), others idle or spinning in `KiInitiateGenericCallDpc`; the guest clock and UI freeze. The watchdog can stay silent when the other vCPUs keep taking timer interrupts. Check `info lapic` on every vCPU, or the guest clock (below).
- **Lost reboot (open, 2026-12-08, user's VM):** Windows' restart never resets the machine. All vCPUs have IF clear; two halted at `HalpPowerWriteResetCommand+0x122` (wrote the reset register, 0xCF9 on q35), one in `HalpNmiReboot`, one in a PM-timer delay loop. No new "engine takes over" line in the VM's start.log after the last boot. The screen still shows the TianoCore logo from boot. Next step: `TALLY=1 rebootrun.sh` (the tally logs 0xCF9 writes) to see whether the write reaches QEMU.
- **NTFS log-full checkpoint deadlock (2026-12-07, user's VM, during the 26H2 update):** 89 threads waiting on one unsignalled event in the C: volume's VCB; TiWorker held an NTFS ERESOURCE inside `NtfsCheckpointForLogFileFull` while System thread 3420 (`NtfsCheckpointVolume` → `LfsFlushToLsnPriv`) waited for it exclusively. Disk and virtio queues idle. Unclear whether Windows or the engine is at fault; if it recurs, rerun the update under plain TCG.

## Monitor symbols

`python3 -I $W11D_TOOLS/monsym.py MONITOR_MACHO ADDR…` (or `--report start.out`) names an address in the engine's private region: a monitor function from `nm -n`, or stubs / code cache (translated x86) / monitor data. Use the `monitor.macho` built from the same engine source as the binary under test (`$BENCH/w11gl/engine/.build/images/monitor.macho` matches tag hvdbt-2026.12.06; check with a byte search of the macho in the QEMU binary). The monitor text is linked at 0xF00000000000. SVC numbers in a stall report's ESR (low 16 bits) are the `SVC_*` enum in `engine_abi.h` (e.g. 0x23 = `SVC_MOV_CR_WRITE`).

## Guest tools (`$W11D_TOOLS`)

- `qga.py SOCK "ps"` and `qga_put.py SOCK LOCAL GUESTPATH` talk to the guest agent. `typetext.py` types into the console.
- Guest test programs are built with `/opt/local/bin/x86_64-w64-mingw32-gcc -O2` on the test Mac:
  - `aescheck` is the AES regression test, the same file as HybridHypervisor `Tests/aes-round-key-exit.c`.
  - `gprcheck`, `ymmcheck` and `xmmtag` check user-mode register preservation.
- Dump analysis:
  - `readva.py DUMP VA…` reads guest virtual memory through CR3.
  - `memsearch.py DUMP BAD GOOD` finds a corrupted file's bad and good blocks in guest RAM (gives the GPA).
  - `coresearch.py` does the same in a QEMU host core.
  - `bugcheck.py` decodes a BSOD.
- To name the module at a kernel RIP, walk back page by page with readva to the `MZ` header and read the PE export name.
- `findmod.py DUMP VA…` does that walk and prints the image base, the RVA and the CodeView record (`ntkrnlmp.pdb GUIDAGE`). It needs `readva_lib.py` (readva.py without its main part). Fetch the PDB with `curl -A "Microsoft-Symbol-Server/10.0.0.0" https://msdl.microsoft.com/download/symbols/NAME/GUIDAGE/NAME`, then name RVAs from `llvm-pdbutil-mp-22 dump --section-headers` plus `--publics` (on the Intel Mac; section VA + offset).
- Volatility 3 in a venv on the test Mac (`$BENCH/vol/venv/bin/vol -f mem.elf …`) reads QEMU ELF dumps and fetches symbols itself (`windows.pslist`, `windows.modules`, `windows.bigpools`). Our plugins are in `$BENCH/vol/volplug/waits.py` (`-p volplug`):
  - `waits.Waits [--pid …]`: every thread's state, wait reason, minutes since it last ran (ticks from KUSER_SHARED_DATA at 0xFFFFF78000000320, 64 Hz), and the type, address and SignalState of the object it waits on;
  - `waits.Stacks [--pid …]`: kernel-stack scan of waiting threads, naming qwords that point into modules (compare the low 48 bits: Volatility returns module bases without the top 16 bits);
  - `waits.Locks`: `!locks`, the ERESOURCEs on `ExpSystemResourcesList` with waiters and their owner PID/TID.
  To find what a waited-on object belongs to, look up its page in `windows.bigpools` (a `Devi` allocation is a device object; its DriverObject is at +8 of the DEVICE_OBJECT, which starts at +0x30).

## Looking into the user's own VM (`~/.vmctl/Windows/Windows-11`)

Read-only, through its QMP socket, with `hmp.py VM_DIR "command"`; never `stop`/`cont` it without asking (`dump-guest-memory` pauses it for ~2 min, 16 GB RAM → 21 GB ELF):
- Screen: `screendump` is black with virtio-vga-gl. Capture the QEMU window instead: `$GLTEST/tools/winid qemu` → `screencapture -x -o -l ID`.
- Guest clock and build from KUSER_SHARED_DATA, on a vCPU that maps it (`cpu 0` first): `x /1gx 0xfffff78000000008` (interrupt time, 100 ns since boot), `0x…14` (system time, UTC FILETIME), `0x…320` (tick count), `x /1wx 0xfffff78000000260` (build number). Interrupt time not advancing = frozen guest; going backwards = it rebooted.
- Disk: `info blockstats` (`idle_time_ns` of disk0); `info virtio-queue-status /machine/peripheral-anon/device[10]/virtio-backend N` against the guest's avail ring (`xp /1hx` at avail+2) and `used_event` (avail + 4 + 2×num) shows lost kicks or unconsumed completions.
- Network: `netstat -ib` byte counters of `bridge100` twice.
- A click through QMP (`qmp.sock`, usb-tablet): `input-send-event` with `abs` x/y scaled to 0–32767 over the window's content area, then `btn` down/up. Ask before clicking anything in the user's VM.
- The guest agent isn't installed there, so `qga.py` hangs: use `hmp.py`.
- Evidence folders so far: `$BENCH/freeze-2026-12-07-w11-eoi`, `freeze-2026-12-07-w11-update` (NTFS deadlock: mem.elf, stacks-all.txt, waits-all.txt, locks.txt), `freeze-2026-12-08-w11-fwhang` (lost reboot: hang-regs.txt, hang-sample.txt).

## Fault capture build

`$BENCH/forensic_patch.py ENGINE_DIR` adds `tr_fault_forensics()`: at a monitor fault it prints `[fz]` lines to start.out (the branch before x30, the blocks at pc and x30, every u64 in the private region within [pc−512, pc+4] by region, every b/bl aimed there, block-index and HostBlock entries). It found the stale-hash bug in one capture. Builds keep their scripts: `-fz` (forensics), `-fx` (+ view fix), `-t910` (+ TSC and CPUID fixes).

## Integrity monitor (debug build)

The patch scripts in `$BENCH` are applied to the debug tree `$BENCH/w11gl` (QEMU 11.1.4 + gl patches; the engine source is in `engine/` with `.orig` copies).

Building a variant:
1. Restore the `.orig` files.
2. Run `watch_patch.py`, the api_atomics sed for notes over 2 MB, then `im_patch.py`. For QEMU device reads, also `devread_patch.py` (`system/physmem.c`, with `.orig` kept).
3. `./build.sh release --library-only` in engine/, then `ninja qemu-system-x86_64` in build/.
4. Rename the binary, `xattr -cr` it, and codesign it with `engine/Engine.entitlements`.
5. Restore the `.orig` files. `-clean` is the unpatched build.

The monitor writes a binary log to `$LC_HVDBT_IMLOG`; engrun sets it to `runs/LABEL/im.bin`. Each record is `{u8 type, u8 phase, u16 line, u32 frame, u64 mach ticks}` plus a payload:

| Type | Record | Payload |
|---|---|---|
| 1 | line change | 128 B |
| 2 | DMA note | the 4096 B page |
| 3 | bulk note | none |
| 4 | first guest store | 32 B: rip, va, gpa, info |
| 5 | device read | 4096 B |
| 6 | copy destination found | 8 + 4096 B |
| 7 | copy-destination line change | 128 B |

To search a log:
- `imloop.sh PREFIX N` runs N boots on w11eng2 and searches each corrupted DLL automatically.
- `imsearch.py IM BAD GOOD` looks for the bad units and lines in every record.
- `imframe.py IM GPA [LINEHEX]` prints one frame's full history. Use it with the GPA memsearch gives from a `DUMPCORRUPT` dump.

**Disk safety. Logs reach 16–20 GB per boot.**
- The logger stops at 60 GB.
- Wait loops must kill the run if free space drops to MB, and pkill a surviving VM before the next boot. An unfiltered hook once filled the disk with a 305 GB log.
- Delete `im.bin` and `mem.elf` once a run has been analysed.
