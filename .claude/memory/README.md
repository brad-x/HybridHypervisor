# Engine notes

Claude Code's project memory about this engine, copied here so it travels with the code. The working copies live in Claude Code's memory directory; these are refreshed from them (newest first in each file's "UPDATE"/"STATUS" blocks). `[[name]]` links point at other notes, some of which exist only in the working memory.

These notes name roles, not machines: **the test Mac** (Apple silicon, macOS 27, reached with `ssh $TEST_MAC`) and **the Intel Mac** (macOS 15, where Claude's shell runs). `$SRC` is where the repositories are checked out, `$BENCH` the engine test bench on the test Mac, `$GLTEST` the GL test directory and `$W11D_TOOLS` the Windows debugging tools. Keep your own host names, paths and addresses in your Claude memory or a `CLAUDE.local.md`.

- [hvdbt-qemu.md](hvdbt-qemu.md): this repo, the QEMU 11.1.4 patch series, the qemu-hvdbt MacPorts port and Homebrew formula, tags, gotchas.
- [windows-hvdbt-crash.md](windows-hvdbt-crash.md): Windows 11 under the engine: the AES round-key corruption (fixed in hvdbt-2026.12.06), the EFI-logo reset hang (fixed in qemu-hvdbt patch 0006), what's still open (a rare spontaneous bugcheck, an engine freeze), and the full investigation log.
- [hvdbt-cpuid-leaf15.md](hvdbt-cpuid-leaf15.md): CPUID leaves 0xE-0x15 alias leaf 0xD under the engine, so leaf 0x15 reported a ~99 kHz TSC. Fixed in qemu-hvdbt patch 0006 (port rev 15, #9); Windows still uses the ACPI PM timer for QPC.
- [hvdbt-eviction-hunt.md](hvdbt-eviction-hunt.md): the stale-translated-code faults (monitor and triple faults, the old "Welcome hang"): monitor-filled hash tables that flushes skipped; how the fault-capture build found it; fixed in #5 (hvdbt-2026.12.07).

Procedures are in the skills: [../skills/qemu-hvdbt](../skills/qemu-hvdbt/SKILL.md) (packaging, patch series, engine bumps) and [../skills/hvdbt-windows-test](../skills/hvdbt-windows-test/SKILL.md) (the Windows test harness on the Apple-silicon test Mac).
