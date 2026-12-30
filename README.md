# HybridHypervisor

An engine that runs x86 guests on Apple silicon Macs. This is the version that our QEMU is built with, in the [vmctl](https://git.brad-x.com/brad/vmctl) app and in the `qemu-hvdbt` packages for Homebrew and MacPorts.

## Credits

- **[nfzerox](https://github.com/nfzerox)** created the engine for [VirtualIntelMacOnAppleSilicon](https://github.com/nfzerox/VirtualIntelMacOnAppleSilicon), where it's in `Source/HybridHypervisor`.
- **[AotianNeo](https://github.com/AotianNeo)** develops it further in [a fork of that project](https://github.com/AotianNeo/VirtualIntelMacOnAppleSilicon). This repository is based on that version.

We split the engine out so that QEMU can be built with it without fetching the whole app. `main` has their engine plus our fixes, and it takes over newer changes from both projects. We've sent several of our fixes back to AotianNeo's.

The engine contains parts of [box64](https://github.com/ptitSeb/box64) and [Zydis](https://github.com/zyantific/zydis), in `Sources/CEngine/third_party`.

## Build

On a Mac with Xcode, build the static library that QEMU links to:

```sh
./build.sh release --library-only
```

QEMU needs our changes to work with the engine. They're in [brad/qemu](https://git.brad-x.com/brad/qemu), and `HVDBT.md` there explains them. Configure it with the path of this checkout:

```sh
./configure --target-list=x86_64-softmmu --hvdbt-engine=/path/to/HybridHypervisor
```

The packages build from tags named `hvdbt-YYYY.MM.DD`.

## Licence

The engine is under the [MIT licence](LICENSE). box64 and Zydis have their own licence files in their folders.
