# Engine notes

Claude Code's project memory about this engine, copied here so it travels with the code. The working copies live in Claude Code's memory directory; these are refreshed from them (newest first in each file's "UPDATE"/"STATUS" blocks). `[[name]]` links point at other notes, some of which exist only in the working memory.

- [hvdbt-qemu.md](hvdbt-qemu.md): this repo, the QEMU 11.1.4 patch series, the qemu-hvdbt MacPorts port and Homebrew formula, tags, gotchas.
- [windows-hvdbt-crash.md](windows-hvdbt-crash.md): Windows 11 under the engine: the AES round-key corruption (fixed in hvdbt-2026.12.06), the EFI-logo reset hang (fixed in qemu-hvdbt patch 0006), what's still open (a rare spontaneous bugcheck, an engine freeze), and the full investigation log.
- [hvdbt-cpuid-leaf15.md](hvdbt-cpuid-leaf15.md): CPUID leaves 0xE-0x15 alias leaf 0xD under the engine, so leaf 0x15 reports a ~99 kHz TSC; Windows uses the ACPI PM timer for QPC. Fix identified, not yet tested.

Procedures are in the skills: [../skills/qemu-hvdbt](../skills/qemu-hvdbt/SKILL.md) (packaging, patch series, engine bumps) and [../skills/hvdbt-windows-test](../skills/hvdbt-windows-test/SKILL.md) (the Windows test harness on the MacBook Air).
