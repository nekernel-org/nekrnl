<!-- Read Me of Ne.app Kernel -->

# NeANT NeKernel 🏗️

![License](https://img.shields.io/badge/LICENSE-Apache--2.0-blue.svg?style=for-the-badge)

The Modular Operating System Kernel for the NeANT PDK.

## Getting Started:

### **Requirements**

- [MinGW](https://www.mingw-w64.org/)
- [Clang](https://clang.llvm.org/)
- [NASM](https://nasm.us/)
- [NeBuild](https://github.com/nekernel-org/bld)
- [CoreUtils](https://www.gnu.org/software/coreutils)
- [Git](https://git-scm.com/)
- [NCC](https://github.com/nekernel-org/ncc)

### **Building & Running**

Please fork, and clone the repository. Then follow those steps:

```sh
git clone -j8 https://github.com/nekernel-org/krnl.git
cd krnl
./scripts/setup_x64_project.sh
./scripts/modules_ahci_x64.sh
./scripts/debug_ahci_x64.sh   # For debug generic AHCI target (QEMU, UDF)
```

---

## User Group

Join the Ne.app's [User Group](https://discord.gg/uD76Qweght) to and chat with users contributors, and staff.

## Documentation

The [Documentation](https://docs.src.nekernel.org/) is available, alongside with primers and wiki entries.

## Licensing

Ne.app Kernel is licensed under the [Apache-2.0 License](LICENSE.txt).

---

<div align="center">
  <sub>
    &copy; 2022-2027 Ne.app. Licensed under the Apache 2.0 license.
  </sub>
</div>

