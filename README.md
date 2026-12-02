# HybridHypervisor

The x86 engine from [nfzerox/VirtualIntelMacOnAppleSilicon](https://github.com/nfzerox/VirtualIntelMacOnAppleSilicon)
(`Source/HybridHypervisor`), split out with its history so QEMU can be built
against it without fetching the whole app.

`main` follows upstream. The `hvdbt` branch carries the changes used by the
`qemu-hvdbt` Homebrew formula and MacPorts port.

Build the static library QEMU links against:

    ./build.sh release --library-only

then configure QEMU (with the hvdbt patch series) using
`-Dhvdbt_engine=/path/to/this/checkout`.
