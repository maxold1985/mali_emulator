# Mali Valhall Emulator v0.1
Interpretador funcional experimental. A linguagem textual e sua representação interna são próprias, não são binários nativos Valhall. Não executa libGLES_mali.so. Não implementa MMIO, FAU, TMU, rasterização, divergência ou precisão exata da GPU. Memória plana de 64 KiB, sem MMU real. BZ usa índice absoluto de instrução. LOAD/STORE transferem 32 bits little-endian com offset unsigned. MOV recebe bits brutos.

## Build
```
cmake -S . -B build
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```
Windows Visual Studio: `build\Release\maliemu.exe examples\arithmetic.asm`
Linux/Ninja: `./build/maliemu examples/arithmetic.asm`
Esperado: R3 e R6 = 14.0, R4 = 0.5.

## v0.2 — driver inspection
Run `mali_driver_inspect GLESlibMali.txt` (or `.so`). Lists ELF PT_LOAD ranges, dependencies, relocation metadata and selected API symbols. Does not execute ARM64, apply relocations, emulate Bionic or implement kernel ioctls. No proprietary driver is bundled. Existing shader interpreter remains experimental.

## v0.3 — ARM64 integration
CMake fetches Unicorn 2.1.4 by default, requiring internet and Git. Alternatively clone it into third_party/unicorn. Build with `cmake -S . -B build` and `cmake --build build --config Release`. Run `build/Release/mali_arm64.exe` on Windows (Visual Studio generator). Expected X0 = 8. To build the original tools without Unicorn use `-DMALI_ARM64=OFF`. The new runner only executes a two-instruction smoke test; it does not yet map or execute the Mali ELF. Unicorn integration was not compiled in the packaging environment because network access was unavailable.

## v0.4: ELF mapping
`mali_driver_run libGLES_mali.so --probe` maps PT_LOAD segments, zero-filled BSS, page permissions and an ARM64 stack. The optional probe executes synthetic ARM64 code, not the driver. No relocations, constructors, imports or Android syscalls are resolved yet. Overlapping page-aligned segments are rejected by Unicorn. Unicorn is fetched at configure time. This new target has not been compiled in the offline build environment.

## v0.5
Experimental dynamic relocator: RELA, RELR, Android APS2, PLT RELA, defined symbols and unresolved import reporting. Guest mappings temporarily RWX; do not execute untrusted drivers. No Android symbol provider, TLS, constructors or SVC implementation. No actual driver execution. Run `mali_driver_run libGLES_mali.so` to inspect relocation results when Unicorn is available. `-DMALI_ARM64=OFF` builds independent tests.

## v0.6 — experimental Bionic HLE
Known imports are relocated to ARM64 RET trampolines with Unicorn code hooks. Guest heap is 16 MiB, bump allocated; free does not reclaim space. Anonymous mmap is a limited heap-backed approximation, not a full Linux mapping. Virtual Mali open/close uses fd 100; ioctl logs and fails, never reports fake success. No TLS, SVC, constructors, errno or actual GPU jobs yet. Do not run real driver entry points until unresolved imports and relocations are handled. Unicorn build requires network or local third_party/unicorn. 

## v0.7
Single-thread TLS storage and TPIDR_EL0, experimental SVC hook, Linux AArch64 openat/close/ioctl/mmap/getpid/gettid/exit dispatch, multiple virtual Mali descriptors, ioctl field logging. Unknown ioctl returns ENOTTY; no fabricated GPU properties or KBase version. TLS is not a complete Bionic layout. SVC PC convention and Unicorn build remain unverified. HLE libc wrappers do not yet set errno. No driver constructors or real GPU jobs executed.

## v0.8 — internal GPU memory
Internal GPU VA allocator with per-context ownership, reserved/committed pages, query, release and bounded read/write. KBase ioctl decoding includes direction. The proprietary ioctl ABI is NOT implemented: requests still return ENOTTY. GPU properties/version/context flags are not fabricated. CPU mmap is not shared with GPU memory yet. Run `mali_kbase_test` or CTest. Unicorn integration remains untested.
