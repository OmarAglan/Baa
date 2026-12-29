# Baa User Guide

> **Version:** 0.6.0 | [← README](../README.md) | [Language Spec →](LANGUAGE.md)

Welcome to Baa (باء)! This guide will help you write your first Arabic computer program and use the Baa compiler toolchain.

---

## Table of Contents

- [1. Installation](#1-installation)
- [2. Your First Program](#2-your-first-program)
- [3. Command Line Interface](#3-command-line-interface)
- [4. Linux Packaging (TGZ + DEB)](#4-linux-packaging-tgz--deb)
- [5. File Types](#5-file-types)
- [6. Deployment Notes](#6-deployment-notes)
- [7. Organizing Code (Multi-File Projects)](#7-organizing-code-multi-file-projects)
- [8. Common Patterns](#8-common-patterns)
- [9. Testing and QA](#9-testing-and-qa)
- [10. Troubleshooting](#10-troubleshooting)

---

## 1. Installation

### Platform Support

- **Supported:** Windows (x86-64) and Linux (x86-64)
- **macOS:** Not supported yet

### Installation Methods

#### Windows: Standalone Installer (Recommended)

1. Install the standalone [Nazm](https://github.com/OmarAglan/Nazm) package and
   open a new terminal so `نظم.exe` is visible on `PATH`.
2. Download `baa-setup-0.6.0-x64.exe` from the
   [releases page](https://github.com/OmarAglan/Baa/releases).
3. Run the installer. Its default is an all-users installation under
   `Program Files\Baa`; pass `/CURRENTUSER` for a per-user installation.

The installer:

- installs `baa.exe`, the runtime, standard library, targets, examples, and
  documentation;
- adds only the Baa installation directory to the selected `PATH`;
- manages `BAA_HOME` and `BAA_STDLIB` without overwriting unrelated custom
  values;
- keeps its version-locked GCC/LD linker private under `Baa\gcc`, never on
  `PATH`; and
- resolves the separately installed Nazm assembler from `PATH`.

After installation, open a new terminal and verify:

```powershell
نظم --إصدار
baa --version
```

#### Windows: Build from Source

If you prefer to build from source:

**Prerequisites:**
- **CMake** 3.10 or higher
- **MinGW-w64** (GCC compiler)
- **PowerShell**

**Build Steps:**

```powershell
# Clone the repository
git clone https://github.com/OmarAglan/Baa.git
cd Baa

# Build
cmake -B build -G "MinGW Makefiles"
cmake --build build
```

After building, you will have `baa.exe` in your `build` directory.

#### Linux: Build from Source

**Prerequisites:**
- **CMake** 3.10 or higher
- **GCC/Clang** toolchain

**Build Steps:**

```bash
git clone https://github.com/OmarAglan/Baa.git
cd Baa

cmake -B build-linux -DCMAKE_BUILD_TYPE=Release
cmake --build build-linux -j
./build-linux/baa --version
```

After building, you will have `baa` in your `build-linux` directory.

### Optional: Add `baa` to PATH

**Windows (PowerShell - current user):**

```powershell
$baaDir = (Resolve-Path .\build).Path
$current = [Environment]::GetEnvironmentVariable("Path", "User")
[Environment]::SetEnvironmentVariable("Path", "$current;$baaDir", "User")
```

**Linux:**

```bash
sudo cp ./build-linux/baa /usr/local/bin/
```

Open a new terminal and verify:

```bash
baa --version
```

---

## 2. Your First Program

Create a file named `hello.baa` using any text editor. **Important:** Save the file as **UTF-8** encoding.

```baa
// هذا برنامجي الأول
صحيح الرئيسية() {
    اطبع "مرحباً بالعالم!".
    إرجع ٠.
}
```

### Understanding the Code

| Code | Meaning |
|------|---------|
| `//` | Single-line comment |
| `صحيح` | Integer type (like `int` in C) |
| `ثابت` | Constant modifier (immutable variable) |
| `الرئيسية` | Main function (program entry point) |
| `اطبع` | Print statement |
| `إرجع` | Return statement |
| `٠` | Arabic numeral zero |
| `.` | Statement terminator (like `;` in C) |

### Compile and Run

**Windows:**

```powershell
# Using default output (out.exe)
.\build\baa.exe hello.baa
.\out.exe

# Or specify output name
.\build\baa.exe hello.baa -o hello.exe
.\hello.exe
```

**Linux:**

```bash
# Using default output (out)
./build-linux/baa hello.baa
./out

# Or specify output name
./build-linux/baa hello.baa -o hello
./hello
```

---

## 3. Command Line Interface

The Baa compiler is a full-featured command-line tool (since v0.2.0):

- Windows: `baa.exe`
- Linux: `baa`
- In examples below, use `baa`/`baa.exe` if it's on `PATH`; otherwise use `build\baa.exe` (Windows) or `./build-linux/baa` (Linux).

### Basic Usage

```bash
baa [options] <source.baa> [-o <output>]
```

### Command-Line Flags

| Flag | Description | Example |
|------|-------------|---------|
| `<input.baa>` / `<input.نظم>` | Baa implementation roots compile normally; direct Arabic Nazm roots are assembled by Nazm and their objects join the same link. | `.\baa.exe main.baa helper.نظم -o app.exe` |
| `update` | **Self Update.** Windows-only currently. | `.\baa.exe update` |
| `-o <file>` | Specify the output filename (e.g., `myapp.exe`, `mylib.o`, `output.s`). | `.\baa.exe main.baa -o myapp.exe` |
| `-I <dir>` / `-I<dir>` | Add include search directory for `#تضمين` (can be repeated; order preserved). | `.\baa.exe -I include -I third_party\hdr main.baa` |
| `-S`, `-s` | **Compile only to Assembly.** Produces `.نظم` through the default Nazm dialect, or `.s` with explicit `--assembler=gas`; does not invoke assembler/linker. | `.\baa.exe -S main.baa` (creates `main.نظم`) |
| `--emit-nazm` | Emit canonical Arabic Nazm source plus its `baa-nazm-source-map-v1` sidecar. | `.\baa.exe --emit-nazm main.baa -o main.نظم` |
| `--assembler=gas\|nazm` | Select the normal assembler. Nazm is the production default; GAS is an explicit rollback. Nazm emits canonical Arabic source, assembles it (in-process in release builds, otherwise through `نظم`), and passes the object to the normal linker. | `.\baa.exe --assembler=gas main.baa -o main.exe` |
| `--nazm-path=<path>` | Explicit Nazm executable for `--assembler=nazm` or direct `.نظم` roots. Without it, Baa uses `BAA_NAZM`, then the Nazm linked into a release build; a build without a linked default resolves the primary Arabic command `نظم` from `PATH`. | `.\baa.exe --nazm-path=C:\tools\نظم.exe main.baa helper.نظم` |
| `--نظم-داخل-العملية` | Assemble with the Nazm linked into `baa` instead of a Nazm executable. Release builds link it (`baa --version` prints an `Embedded Nazm <version> (<revision>), <mode>` line); a build without it rejects the flag. Release builds report `default` and already assemble this way; the flag matters in an `opt-in` build, where the external Nazm process stays the default, and to override `BAA_NAZM`. | `.\baa.exe --نظم-داخل-العملية -c main.baa` |
| `--nazm-shadow=<path>` | Select an explicit GAS comparison leg and also assemble/link a Nazm shadow. Nazm failures are visible, never fall back to GAS, and assembler locations are mapped back to the original Baa source. | `.\baa.exe main.baa -o main.exe --nazm-shadow=C:\tools\nazm.exe` |
| `-c` | **Compile and Assemble.** Produces object file (`.o`), does not link. | `.\baa.exe -c main.baa` (creates `main.o`) |
| `-v` | Enable verbose output (shows all compilation steps with timing). | `.\baa.exe -v main.baa` |
| `--time-phases` | Print per-phase timing and memory statistics. | `.\baa.exe --time-phases -O2 main.baa` |
| `--emit-build-manifest <file>` | Write a deterministic JSON dependency/build manifest. | `.\baa.exe --emit-build-manifest build.json main.baa` |
| `--incremental` | Reuse cached object files when source/header content hashes and flags match. | `.\baa.exe --incremental main.baa lib.baa` |
| `--cache-dir <dir>` | Override the incremental cache directory (default: `.baa_build/cache`). | `.\baa.exe --incremental --cache-dir .cache/baa main.baa` |
| `--debug-info` | Emit debug line info and pass `-g` to toolchain. | `.\baa.exe --debug-info main.baa` |
| `--asm-comments` | Emit explanatory comments in generated assembly (`-S`). | `.\baa.exe -S --asm-comments main.baa` |
| `-fruntime-checks` | Enable optional runtime safety checks such as dynamic array/text bounds guards, null-pointer dereference traps, integer divide/modulo-by-zero traps, and invalid shift-count traps. | `.\baa.exe -fruntime-checks main.baa` |
| `-fruntime-checks=<list>` | Enable selected runtime safety checks. Use comma or plus between `all`, `bounds`, `null`, `div-zero`/`div0`/`div`, `shift`, and `none`. | `.\baa.exe -fruntime-checks=bounds,null main.baa` |
| `-fno-runtime-checks` | Disable optional runtime safety checks (default). | `.\baa.exe -fno-runtime-checks main.baa` |
| `--help`, `-h` | Display help message and usage. | `.\baa.exe --help` |
| `--version` | Display compiler version and, when Nazm is linked in, its version, source revision and mode. | `.\baa.exe --version` |
| `--explain <CODE>` | Print an Arabic explanation for a stable diagnostic code. | `.\baa.exe --explain B1000` |
| `-O0` / `-O1` / `-O2` | Optimization levels (default: `-O1`). | `.\baa.exe -O2 main.baa` |
| `--target=<t>` | Select backend target (`x86_64-windows`, `x86_64-linux`, or `x86_64-none` for kernel objects). `-c --assembler=nazm` may write the other target's object format; final cross-linking remains deferred. | `.\baa.exe --target=x86_64-linux main.baa` |
| `--startup=custom` | Append the default Arabic startup symbol `الرئيسية_بدء` to explicit `-S` output; final hosted links already use it. | `.\baa.exe -S --startup=custom main.baa -o app.s` |
| `--dump-ir` | Print Baa IR (Arabic) after semantic analysis. | `.\baa.exe --dump-ir main.baa` |
| `--emit-ir` | Write Baa IR (Arabic) to `<input>.ir` after semantic analysis. | `.\baa.exe --emit-ir main.baa` |
| `--dump-ir-opt` | Print optimized Baa IR (Arabic) after the optimizer. | `.\baa.exe --dump-ir-opt -O2 main.baa` |
| `--verify` | Run all verifiers (`--verify-ir` + `--verify-ssa`; **requires `-O1`/`-O2`**). | `.\baa.exe --verify -O2 main.baa` |
| `--verify-ir` | Verify IR well-formedness (operands/types/terminators/phi/calls). | `.\baa.exe --verify-ir -O2 main.baa` |
| `--verify-ssa` | Verify SSA invariants after Mem2Reg and before Out-of-SSA (**requires `-O1`/`-O2`**). | `.\baa.exe --verify-ssa -O2 main.baa` |
| `--verify-gate` | Debug: run `--verify-ir`/`--verify-ssa` after each optimizer iteration (**requires `-O1`/`-O2`**). | `.\baa.exe --verify-gate -O2 main.baa` |
| `-funroll-loops` | Unroll small constant-count loops (conservative). | `.\baa.exe -funroll-loops -O2 main.baa` |
| `-fPIC` | PIC-friendly emission (Linux/ELF). | `./baa -fPIC main.baa` |
| `-fPIE` | PIE build (Linux/ELF; adds `-pie` at link). | `./baa -fPIE main.baa` |
| `-fno-pic` / `-fno-pie` | Disable PIC/PIE modes. | `./baa -fno-pie main.baa` |
| `-mcmodel=small` | Select code model (only `small` is supported). | `./baa -mcmodel=small main.baa` |
| `-fstack-protector` | Enable stack canary (Linux/ELF). | `./baa -fstack-protector main.baa` |
| `-fstack-protector-all` | Enable canary for all functions (Linux/ELF). | `./baa -fstack-protector-all main.baa` |
| `-fno-stack-protector` | Disable stack canary. | `./baa -fno-stack-protector main.baa` |

> **Note on Inlining:** At `-O2`, small internal functions with a single call site may be inlined automatically for better performance.

### Warning Flags (v0.2.8+)

| Flag | Description | Example |
|------|-------------|---------|
| `-Wall` | Enable all warnings. | `.\baa.exe -Wall main.baa` |
| `-Werror` | Treat warnings as errors (compilation fails). | `.\baa.exe -Wall -Werror main.baa` |
| `-Wunused-variable` | Warn about unused variables. | `.\baa.exe -Wunused-variable main.baa` |
| `-Wno-unused-variable` | Disable unused variable warnings. | `.\baa.exe -Wall -Wno-unused-variable main.baa` |
| `-Wdead-code` | Warn about unreachable code after `إرجع`/`توقف`. | `.\baa.exe -Wdead-code main.baa` |
| `-Wno-dead-code` | Disable dead code warnings. | `.\baa.exe -Wall -Wno-dead-code main.baa` |
| `-Wimplicit-narrowing` | Warn on potentially lossy implicit numeric conversions. | `.\baa.exe -Wimplicit-narrowing main.baa` |
| `-Wno-implicit-narrowing` | Disable implicit narrowing warnings. | `.\baa.exe -Wall -Wno-implicit-narrowing main.baa` |
| `-Wsigned-unsigned-compare` | Warn on mixed signed/unsigned comparisons. | `.\baa.exe -Wsigned-unsigned-compare main.baa` |
| `-Wno-signed-unsigned-compare` | Disable signed/unsigned comparison warnings. | `.\baa.exe -Wall -Wno-signed-unsigned-compare main.baa` |
| `-Wcolor` | Force colored output. | `.\baa.exe -Wall -Wcolor main.baa` |
| `-Wno-color` | Disable colored output. | `.\baa.exe -Wall -Wno-color main.baa` |

**Note:** Dedicated flags are available for `unused-variable`, `dead-code`, `implicit-narrowing`, and `signed-unsigned-compare`. `shadow-variable` is available through `-Wall` (no dedicated `-Wshadow-variable` switch yet).

### Output Naming Rules

- Default output executable is `out.exe` on Windows, and `out` on Linux (when linking).
- With `-S` or `-c`, output defaults to `<input>.s` / `<input>.o`.
- `-o <file>` is only applied for `-S` / `-c` when compiling a single input file.
- `update` must be used alone: `.\baa.exe update`

### Build Manifests and Incremental Builds (v0.5.3)

- `--emit-build-manifest <file>` writes JSON with compiler version, target, output mode, selected assembler policy, exact `assembler_fingerprint`, each unit's `baa`/`nazm` source kind and actual assembler, canonical dependencies, content hashes, and cache status.
- `--incremental` is opt-in and only affects object-producing builds (`-c` and normal link mode).
- Cache hits are disabled for observable compiler/debug modes: IR dumps, `--emit-ir`, and verifier flags.
- Header invalidation is content-hash based: changing a `#تضمين` file rebuilds only source units that depended on it.
- Nazm-generated and direct `.نظم` objects are reusable only after Baa obtains the exact `nazm-api-v1;version=...;capabilities=nazm-capabilities-v1:<sha256>` fingerprint. It is part of the object-cache slot and is empty for GAS builds. When the embedded assembler is used, the Nazm revision printed by `baa --version` is part of the slot too.

Release installers and packages link Nazm into `baa` and assemble with it by
default; a source build does the same with
`-DBAA_ENABLE_EMBEDDED_NAZM=ON -DBAA_EMBEDDED_NAZM_DEFAULT=ON -DBAA_NAZM_SOURCE_DIR=<Nazm source tree>`.
`baa --version` then prints one extra line:

```text
Embedded Nazm 1.0.0 (f58faf061278a610720881bde015f6e70bcbd0c7), default
```

It names the linked Nazm version, the exact Nazm source revision, and the
mode. In `default` mode Baa assembles in-process and needs no Nazm executable;
a Nazm executable named by `--nazm-path` or `BAA_NAZM` still wins and is the
per-invocation rollback to the independent Nazm process, a missing one is an
exit-4 error rather than a fallback, a `نظم` found only on `PATH` is not
consulted, and `--assembler=gas` and `--nazm-shadow` are unchanged. A build
configured without `-DBAA_EMBEDDED_NAZM_DEFAULT=ON` reports `opt-in`: there
the embedded assembler runs only after `--نظم-داخل-العملية`, and omitting the
flag assembles through `نظم` from `PATH`. Both modes preserve the same canonical Arabic `.نظم` text and
produce byte-identical ELF64/COFF objects in the parity gate. The embedded
assembler writes no listing, so listing work keeps using the `نظم` command.

### CMake Build Profiles (v0.5.3)

Preset-capable CMake versions can use:

```powershell
cmake --preset windows-dev
cmake --build --preset windows-dev
cmake --preset windows-verify
cmake --build --preset windows-verify
```

```bash
cmake --preset linux-dev
cmake --build --preset linux-dev
cmake --preset linux-verify
cmake --build --preset linux-verify
```

`verify` presets enable warnings as errors and release/verify presets set a reproducible build date.

### Cross-Target Notes (v0.3.2.8.4+)

- If the selected `--target` does not match the host toolchain/object format, the compiler currently supports **assembly-only** mode (`-S`) only. Cross-target `-c` and linking are deferred.

### Current Limitations (v0.3.10.6)

- SIMD and non-`عشري` floating types are not supported yet.
- The complete current release-candidate inventory is maintained in
  [KNOWN_LIMITATIONS.md](KNOWN_LIMITATIONS.md).

---

## 4. Linux Packaging (TGZ + DEB) (v0.3.6)

You can generate Linux installer artifacts from a Linux build:

```bash
cmake -B build-linux -DCMAKE_BUILD_TYPE=Release
cmake --build build-linux -j

# Generate TGZ + DEB in build-linux/
(cd build-linux && cpack -G TGZ)
(cd build-linux && cpack -G DEB)
```

Or run the helper script, which also writes a `.sha256` file beside each package:

```bash
BAA_NAZM_SOURCE_DIR=/path/to/Nazm bash scripts/package_linux.sh
```

The script links Nazm into the packaged `baa`, so it needs the Nazm source
tree: `BAA_NAZM_SOURCE_DIR`, else `./Nazm`, else `../Nazm`.

The `.deb` depends on `gcc` and `libc6-dev`, because Baa links through the host
toolchain. The packaged default assembles with the linked Nazm, so no separate
`نظم` is needed; `--nazm-path` or `BAA_NAZM` selects a separately installed
Nazm instead, and `BAA_EMBEDDED_NAZM_DEFAULT=OFF bash scripts/package_linux.sh`
builds the opt-in variant. An installed Baa
finds its standard library under `share/baa` beside its `bin` directory, so
neither package needs `BAA_HOME`.

CI verifies both packages in a fresh `ubuntu:24.04` container that has no C
toolchain: digest, install, compile and run with no Nazm executable reachable
(including a standard-library program and the explicit `--nazm-path` and GAS
rollbacks), removal with nothing left behind, and
the relocated `.tar.gz` from an Arabic path. To repeat it as root on a clean
machine:

```bash
bash scripts/test_linux_package.sh \
  --deb build-linux/baa-0.6.0-Linux-x86_64.deb \
  --tgz build-linux/baa-0.6.0-Linux-x86_64.tar.gz \
  --nazm-dir /path/to/nazm-bin
```

Build with strict warnings (quality gate):

```bash
cmake -B build-linux -DCMAKE_BUILD_TYPE=Release -DBAA_WARNINGS_AS_ERRORS=ON
cmake --build build-linux -j
```

Install (DEB). `apt` resolves the `gcc` and `libc6-dev` dependencies, which
`dpkg -i` alone does not:

```bash
sudo apt install ./build-linux/baa-0.6.0-Linux-x86_64.deb
```

Install (TGZ). The archive unpacks to `baa-<version>-Linux-x86_64/usr/`; it can
be used in place from any directory, or copied into `/usr`:

```bash
tar -xzf build-linux/baa-0.6.0-Linux-x86_64.tar.gz
./baa-0.6.0-Linux-x86_64/usr/bin/baa --version
sudo cp -a baa-0.6.0-Linux-x86_64/usr/* /usr/
```

---

## 5. File Types

| Extension | Type | Description | Example |
|-----------|------|-------------|---------|
| `.baa` | Source File | Main Baa source code | `main.baa`, `lib.baa` |
| `.baahd` | Header File | Function prototypes and declarations | `math.baahd` |
| `.s` | Assembly | Generated assembly code (with `-S`) | `main.s` |
| `.o` | Object File | Compiled binary object (with `-c`) | `main.o` |
| `.exe` | Executable | Final linked program (Windows) | `out.exe` |
| *(no ext)* | Executable | Final linked program (Linux) | `out` |

**Note:** Header files (`.baahd`) are included using `#تضمين` directive and contain only declarations (prototypes), not implementations.

---

## 6. Deployment Notes

On Windows, the standalone installer is enough: Baa assembles with the Nazm
linked into `baa.exe`, then links the produced object through its private,
version-locked GCC/LD payload. That private payload is not exposed to other
shells or projects. A separately installed Nazm is needed only for the `نظم`
command itself (listings, direct assembly) or for `--nazm-path`/`BAA_NAZM`.

On Linux, the packaged `baa` and the hosted GCC/Clang linker toolchain must be
available on the target development machine; a `baa` built from source without
the embedded default also needs `نظم`.

---

## 7. Organizing Code (Multi-File Projects)

As your program grows, you should split it into multiple files.

### Using Headers (`.baahd`)

Use header files for function prototypes and shared declarations.

**math.baahd** (Header):

```baa
// Function prototype (declaration only)
صحيح جمع(صحيح أ، صحيح ب).
```

**math.baa** (Implementation):

```baa
// Actual function implementation
صحيح جمع(صحيح أ، صحيح ب) {
    إرجع أ + ب.
}
```

**main.baa** (Main Program):

```baa
// Include the header
#تضمين "math.baahd"

صحيح الرئيسية() {
    اطبع جمع(١٠، ٢٠).
    إرجع ٠.
}
```

**Compilation:**

```powershell
.\baa.exe main.baa math.baa -o myapp.exe
```

> **Note:** `#تضمين` search order is: (1) current source-file directory, (2) exact path, (3) `{BAA_HOME}/<path>` for relative paths, (4) CLI `-I` paths in order; and for bare names (e.g. `baalib.baahd`) it also tries `<source_dir>/stdlib/`, `stdlib/`, `BAA_STDLIB`, then `{BAA_HOME}/stdlib`. When `BAA_HOME` is not set, an installed compiler uses its own installation root (its directory, or `../share/baa` beside it); a build directory mirrors that layout, so a compiler run from it needs neither variable. Successful include paths are normalized before activation, so equivalent forms like `a.baahd` and `./a.baahd` collapse to one identity, and include cycles now produce an Arabic include-chain diagnostic.

**Visibility rules for multi-file code:**

- Top-level functions are externally visible by default and should be exposed through prototypes in `.baahd`.
- A header prototype is a declaration only; it does not create a second function body.
- Top-level `ساكن` variables and arrays are file-local and do not collide across files.
- `خارجي` declares functions, scalar globals, and fixed-size global arrays whose single matching
  definition is supplied by another source file. It is top-level only, emits no storage, accepts
  no initializer/body, and cannot be combined with `ساكن`.

### Compilation Workflow

The compiler can handle multiple source files and produce a single executable.

#### 1. Simple Build (Recommended)

Compile multiple files and link them automatically:

```powershell
.\baa.exe main.baa utils.baa math.baa -o myapp.exe
.\myapp.exe
```

#### 2. Manual Steps (`-o`, `-S`, `-c`)

You can control the compilation stages if needed:

1. **Source to Assembly**:

    ```powershell
    .\baa.exe -S program.baa -o program.s
    # This will create 'program.s'
    ```

2. **Assembly to Object File (via GCC)**:

    ```powershell
    # Requires 'gcc' in PATH
    gcc -c program.s -o program.o
    ```

3. **Link Object Files to Executable (via GCC)**:

    ```powershell
    # Requires 'gcc' in PATH
    gcc program.o -o program.exe
    ```

4. **Full Pipeline (default)**:

    ```powershell
    .\baa.exe program.baa -o program.exe
    # This is equivalent to steps 1-3 if gcc is installed
    ```

---

## 8. Common Patterns

### Variables and Constants

```baa
صحيح الرئيسية() {
    // Regular variable (can be changed)
    صحيح س = ١٠.
    س = ٢٠.  // ✓ OK
    
    // Constant (cannot be changed)
    ثابت صحيح ص = ٣٠.
    // ص = ٤٠.  // ✗ Error: Cannot reassign constant
    
    صحيح مجموع = س + ص.
    اطبع مجموع.  // يطبع ٥٠
    
    إرجع ٠.
}
```

### Control Flow

```baa
صحيح الرئيسية() {
    // If/Else
    صحيح عمر = ٢٥.
    إذا (عمر >= ١٨) {
        اطبع "بالغ".
    } وإلا {
        اطبع "قاصر".
    }
    
    // While loop
    صحيح عداد = ٠.
    طالما (عداد < ٥) {
        اطبع عداد.
        عداد = عداد + ١.
    }
    
    // For loop
    لكل (صحيح س = ٠؛ س < ٣؛ س = س + ١) {
        اطبع س.
    }
    
    // Switch
    صحيح خيار = ٢.
    اختر (خيار) {
        حالة ١:
            اطبع "واحد".
            توقف.
        حالة ٢:
            اطبع "اثنان".
            توقف.
        افتراضي:
            اطبع "آخر".
    }
    
    إرجع ٠.
}
```

### Arrays

```baa
صحيح الرئيسية() {
    // 1D array
    صحيح أرقام[٥] = {١، ٢، ٣، ٤، ٥}.
    اطبع أرقام[٢].  // يطبع ٣
    
    // 2D array
    صحيح مصفوفة[٢][٣] = {
        {١، ٢، ٣}،
        {٤، ٥، ٦}
    }.
    اطبع مصفوفة[١][٢].  // يطبع ٦
    
    // Calculate array length
    صحيح الطول = حجم(أرقام) / حجم(صحيح).
    اطبع الطول.  // يطبع ٥
    
    إرجع ٠.
}
```

### Strings and Standard Library

To manipulate dynamically allocated strings, include the standard library header. Remember to free memory allocated by `دمج_نص` or `نسخ_نص`.
`حرف` is one packed Unicode scalar value, not a raw UTF-8 byte or a full grapheme cluster. `نص[i]` returns the `i`th packed `حرف`, so indexing Arabic text is scalar-based and does not perform Unicode normalization or user-perceived grapheme segmentation.
With `-fruntime-checks` or `-fruntime-checks=bounds`, direct `نص[i]` indexing and inner character indexing of `نص[]` arrays get optional bounds guards.
`طول_نص` counts packed `حرف` elements, `قارن_نص` promises only the comparison sign (`٠`/negative/positive), and heap strings returned by `نسخ_نص` or `دمج_نص` are independent owned copies. Check allocation results against `عدم` before measuring or comparing them.

```baa
#تضمين "stdlib/baalib.baahd"

صحيح الرئيسية() {
    نص جزء١ = "مرحباً ".
    نص جزء٢ = "باء!".
    
    // Concatenate strings (allocates memory)
    نص رسالة = دمج_نص(جزء١، جزء٢).
    اطبع رسالة.
    
    // Get string length
    صحيح الطول = طول_نص(رسالة).
    اطبع الطول. // يطبع ١١
    
    // Free allocated memory
حرر_نص(رسالة).
    
    إرجع ٠.
}
```

### Formatted Console I/O (الإخراج/الإدخال المنسّق) (v0.4.0.0)

Baa v0.4.0.0 adds formatted I/O builtins using **Arabic format specifiers** (مثل `%ص/%ن/%ع`) مع دعم `width` و `precision` على نمط C.

> ملاحظة: تسلسلات الهروب في باء عربية، استخدم `\س` للسطر الجديد بدلاً من `\n`.

```baa
#تضمين "stdlib/baalib.baahd"

صحيح الرئيسية() {
    نص اسم = "علي".
    صحيح عمر = ٢٥.

    اطبع_منسق("الاسم: %ن، العمر: %ص\س", اسم, عمر).

    نص رسالة = نسق("x=%س f=%.2ع", كـ<ط٦٤>(42), 3.5).
    اطبع رسالة.
    حرر_نص(رسالة).

    صحيح رقم = اقرأ_رقم().
    نص سطر = اقرأ_سطر().
    إذا (سطر != عدم) { حرر_نص(سطر). }

    إرجع ٠.
}
```

### Dynamic Memory (الذاكرة الديناميكية)

Use the v0.3.11 memory APIs for heap allocation and raw memory operations:

- `حجز_ذاكرة` / `تحرير_ذاكرة`
- `إعادة_حجز` (realloc)
- `نسخ_ذاكرة` / `تعيين_ذاكرة`

```baa
#تضمين "stdlib/baalib.baahd"

صحيح الرئيسية() {
    صحيح عدد = ٤.
    صحيح* أرقام = حجز_ذاكرة(عدد * حجم(صحيح)).
    إذا (أرقام == عدم) { إرجع ١. }

    تعيين_ذاكرة(أرقام، ٠، عدد * حجم(صحيح)).
    *(أرقام + ٠) = ١٠.
    *(أرقام + ١) = ٢٠.

    // نمط إعادة_حجز الآمن: لا تفقد المؤشر الأصلي إذا فشلت العملية.
    صحيح* مؤقت = إعادة_حجز(أرقام، ٨ * حجم(صحيح)).
    إذا (مؤقت != عدم) {
        أرقام = مؤقت.
    }

    تحرير_ذاكرة(أرقام).
    إرجع ٠.
}
```

### File I/O (إدخال/إخراج الملفات)

يدعم باء (v0.3.12) عمليات الملفات عبر واجهات رقيقة فوق `stdio` في C.

**ملاحظات:**

- نوع مقبض الملف هو `عدم*` (يمثل `FILE*` بشكل معتم).
- `فتح_ملف` يعيد `عدم` عند الفشل.
- `اقرأ_سطر` يعيد `عدم` عند EOF قبل قراءة أي بايت.
- السطر المعاد من `اقرأ_سطر` يجب تحريره عبر `حرر_نص`.

```baa
#تضمين "stdlib/baalib.baahd"

صحيح الرئيسية() {
    عدم* ف = فتح_ملف("بيانات.txt", "قراءة").
    إذا (ف == عدم) { إرجع ١. }

    طالما (صواب) {
        نص س = اقرأ_سطر(ف).
        إذا (س == عدم) { توقف. }
        اطبع س.
        حرر_نص(س).
    }

    اغلق_ملف(ف).
    إرجع ٠.
}
```

### Compound Types (Structs, Enums, Unions)

Group related data using `هيكل` (structs), `تعداد` (enums), and `اتحاد` (unions). Use `:` to access members.

```baa
تعداد حالة_النظام {
    مغلق،
    يعمل
}

اتحاد قيمة {
    صحيح رقم.
    نص نص_قيمة.
}

هيكل خادم {
    صحيح رقم.
    تعداد حالة_النظام وضع.
}

صحيح الرئيسية() {
    هيكل خادم خ = { رقم: ١٠٤، وضع: حالة_النظام:يعمل }.
    
    إذا (خ:وضع == حالة_النظام:يعمل) {
        اطبع "الخادم يعمل!".
        اطبع خ:رقم.
    }
    
    إرجع ٠.
}
```

Local `هيكل` values can be initialized with named fields using `{ field: value }`.
Fields omitted from the initializer are zeroed. Static/global struct field initializers are
still deferred. Copying an entire struct/union with assignment is intentionally rejected for now;
assign individual fields with `:`.

### Static Variables

Use `ساكن` to declare variables that persist between function calls.

```baa
صحيح عداد() {
    ساكن صحيح ع = ٠.
    ع = ع + ١.
    إرجع ع.
}

صحيح الرئيسية() {
    اطبع عداد(). // ١
    اطبع عداد(). // ٢
    إرجع ٠.
}
```

### Pointers and References

Use `&` to get the address of a variable, and `*` to dereference it. `عدم` represents a null pointer.
Directly dereferencing `عدم` (`*عدم`) is rejected with a semantic diagnostic; check pointer
variables against `عدم` before dereferencing them.
With `-fruntime-checks` or `-fruntime-checks=null`, lowered pointer dereferences also get an optional null guard that prints
`فشل_مؤشر_فارغ` and exits with status `1` when the pointer value is null.

```baa
صحيح الرئيسية() {
    صحيح س = ٤٢.
    صحيح* مؤشر = &س.
    
    إذا (مؤشر != عدم) {
        *مؤشر = ١٠٠. // يغير قيمة س إلى ١٠٠
    }
    
    // Pointer arithmetic
    صحيح مصفوفة[٥] = {١٠، ٢٠، ٣٠، ٤٠، ٥٠}.
    صحيح* م = &مصفوفة[٠].
    م = م + ٢.  // Points to مصفوفة[٢]
    اطبع *م.    // يطبع ٣٠
    
    اطبع س. // يطبع ١٠٠
    إرجع ٠.
}
```

`ثابت T*` makes the pointer variable itself immutable; it does not make `*pointer`
read-only. Baa does not yet have pointer-to-const types, so taking the address of a `ثابت`
object as a mutable pointer is rejected.

### Type Casting

Use `كـ<النوع>(...)` for explicit conversions between numeric types or pointers.

```baa
صحيح الرئيسية() {
    // Convert integer to character
    صحيح رقم = ٦٥.
    حرف ح = كـ<حرف>(رقم).
    اطبع ح. // يطبع 'A'
    
    // Pointer arithmetic using casts
    صحيح* م = عدم.
    ط٦٤ عنوان = كـ<ط٦٤>(م).
    عنوان = عنوان + ٨.
    
    // Cast pointer to different type
    صحيح* مؤشر_صحيح = &رقم.
    ط٨* مؤشر_بايت = كـ<ط٨*>(مؤشر_صحيح).
    
    إرجع ٠.
}
```

### Function Pointers (v0.3.10.6)

Pass functions as values or store them in variables using the `دالة(...) -> ...` type syntax.

```baa
صحيح جمع(صحيح أ، صحيح ب) {
    إرجع أ + ب.
}

صحيح ضرب(صحيح أ، صحيح ب) {
    إرجع أ * ب.
}

// Function that takes a function pointer as parameter
صحيح طبق(دالة(صحيح، صحيح) -> صحيح ف، صحيح أ، صحيح ب) {
    إرجع ف(أ، ب).
}

صحيح الرئيسية() {
    // Declare a function pointer variable
    دالة(صحيح، صحيح) -> صحيح عملية = جمع.
    
    // Call through the pointer
    صحيح نتيجة = عملية(٥، ٤).
    اطبع نتيجة. // يطبع ٩
    
    // Assign different function
    عملية = ضرب.
    نتيجة = عملية(٥، ٤).
    اطبع نتيجة. // يطبع ٢٠
    
    // Pass function pointer as argument
    نتيجة = طبق(جمع، ١٠، ٢٠).
    اطبع نتيجة. // يطبع ٣٠
    
    // Null function pointer
    عملية = عدم.
    إذا (عملية == عدم) {
        اطبع "المؤشر فارغ".
    }
    
    إرجع ٠.
}
```

### Boolean Logic

```baa
صحيح الرئيسية() {
    منطقي جاهز = صواب.
    منطقي مغلق = خطأ.
    
    إذا (جاهز && !مغلق) {
        اطبع "النظام جاهز!".
    }
    
    إرجع ٠.
}
```

### Low-Level Operations

Bitwise operators, shifts, `حجم(...)`, and `عدم` are available for systems-level code.

```baa
عدم اطبع_رسالة() {
    اطبع "مرحباً".
    إرجع.
}

صحيح الرئيسية() {
    صحيح أ = ٥ & ٣.      // Bitwise AND: ١
    صحيح ب = ١ << ٤.     // Left shift: ١٦
    صحيح ج = ~٠.         // Bitwise NOT: -١
    صحيح د = ٥ | ٣.      // Bitwise OR: ٧
    صحيح هـ = ٥ ^ ٣.      // Bitwise XOR: ٦
    صحيح و = ١٦ >> ٢.    // Right shift: ٤
    صحيح ح = حجم(صحيح).  // Size of integer
    اطبع_رسالة().
    إرجع أ + ب + ح.
}
```

### Integer Types with Specific Sizes

Baa supports fixed-width integer types:

```baa
صحيح الرئيسية() {
    // Signed integers
    ص٨  صغير = ١٢٧.        // 8-bit signed
    ص١٦ متوسط = ١٠٠٠٠.    // 16-bit signed
    ص٣٢ كبير = ١٠٠٠٠٠٠.   // 32-bit signed
    ص٦٤ ضخم = ١٠٠٠٠٠٠٠٠٠٠٠٠٠. // 64-bit signed
    
    // Unsigned integers
    ط٨  طبيعي_صغير = ٢٥٥.       // 8-bit unsigned
    ط١٦ طبيعي_متوسط = ٦٥٥٣٥.   // 16-bit unsigned
    ط٣٢ طبيعي_كبير = ٤٠٠٠٠٠٠٠٠٠. // 32-bit unsigned
    ط٦٤ طبيعي_ضخم = ١٠٠٠٠٠٠٠٠٠٠٠٠٠. // 64-bit unsigned
    
    // Regular صحيح is always 64-bit (int64_t)
    صحيح عادي = ١٠٠.
    
    إرجع ٠.
}
```

### Reading User Input

Use `اقرأ` to read integers from the user:

```baa
صحيح الرئيسية() {
    اطبع "أدخل عمرك: ".
    صحيح عمر = ٠.
    اقرأ عمر.
    اطبع "عمرك هو:".
    اطبع عمر.
    إرجع ٠.
}
```

---

## 9. Testing and QA

Baa includes a comprehensive test suite to ensure compiler correctness.

### Running Tests

From the repo root:

```powershell
# Recommended quick path (integration tests only)
python .\scripts\qa_run.py --mode quick

# Recommended full QA gate (includes regression + negative tests)
python .\scripts\qa_run.py --mode full

# Stress testing (full + stress suite + fuzz-lite)
python .\scripts\qa_run.py --mode stress

# Release gate (full + stress + fuzz-lite + determinism checks)
python .\scripts\qa_run.py --mode release

# Direct integration test runner
python tests/test.py

# Regression test runner
python tests/regress.py
```

Use `--summary-json <path>` for CI or release evidence. If no compiler binary can be found in the
normal build locations (or through `BAA`), the command returns failure and records a
`compiler-preflight` result in that summary instead of printing a Python traceback.

### Test Organization

```
tests/
├── integration/
│   ├── backend/   # Integration tests that compile and run
│   └── ir/        # IR-specific integration tests
├── neg/           # Negative tests (expect compiler to fail)
├── stress/        # Stress tests for performance
├── fixtures/      # Helper files for tests
├── test.py        # Integration test runner
└── regress.py     # Regression test runner
```

### Running a Single Test (Manual)

**Integration test:**

```powershell
# Windows
build\baa.exe -O2 --verify tests\integration\backend\backend_test.baa -o build\backend_test.exe
build\backend_test.exe

# Linux
./build-linux/baa -O2 --verify tests/integration/backend/backend_test.baa -o build-linux/backend_test
./build-linux/backend_test
```

**Compile-only integration test:**

```bash
# Linux
./build-linux/baa -O2 --verify tests/integration/ir/ir_test.baa -o build-linux/ir_test

# Windows
build\baa.exe -O2 --verify tests\integration\ir\ir_test.baa -o build\ir_test.exe
```

**Negative test (expect compiler failure):**

```powershell
# Windows
build\baa.exe -O1 tests\neg\semantic_deref_non_pointer.baa -o build\neg_tmp.exe
# Should produce error about dereferencing non-pointer
# Confirm stderr includes the test // EXPECT: marker text

# Linux
./build-linux/baa -O1 tests/neg/semantic_deref_non_pointer.baa -o build-linux/neg_tmp
# Confirm stderr includes the test // EXPECT: marker text
```

### Test Metadata Conventions

Test files can include special comments:

- `// RUN:` - Test contract: `expect-pass`, `expect-fail`, `runtime`, `compile-only`, `skip`
- `// EXPECT:` - Required diagnostic substring(s) for negative tests
- `// EXPECT-NOT:` - Forbidden diagnostic substring(s) for negative tests
- `// EXPECT-DIAG-COUNT:` - Required number of emitted `[Error]`/`[Warning]` diagnostics
- `// FLAGS:` - Extra compiler flags for that specific test file
- `// ARGS:` - Runtime executable arguments
- `// STDIN:` - Runtime stdin line(s); repeated markers are joined with newlines
- `// EXPECT-EXIT:` - Expected runtime exit status
- `// EXPECT-OUT:` / `// EXPECT-ERR:` - Required runtime stdout/stderr substring(s)
- `// EXPECT-ASM:` / `// EXPECT-NOT-ASM:` - Required/forbidden assembly substring(s) for `-S` tests

---

## 10. Troubleshooting

### Common Errors

| Error | Cause | Solution |
|-------|-------|----------|
| `خطأ لفظي: ...` | Unsupported byte, malformed UTF-8, or malformed literal | Ensure the file is UTF-8 and literals are closed correctly |
| `خطأ نحوي: ...` | Missing token (`.`/`}`/`)`), or malformed statement/declaration | Fix the reported token location; `مساعدة:` lines may suggest the common fix |
| `[Error] [B0001] [syntax] <file>:<line>:<col>: ...` | Syntax-family error | Check for missing `.` at statement end, missing `}`, or malformed declarations |
| `[Error] [B1000] [semantic] ... خطأ دلالي: ... متغير غير معرّف ...` | Semantic-family error | Declare variables before using them or correct the name |
| `[Error] [B1000] [semantic] ... عدم تطابق أنواع ...` | Assigning wrong type | Keep assignment/call/return types compatible; assignment mismatches may include an Arabic `مساعدة:` hint |
| `[Error] [B1000] [semantic] ... خطأ دلالي: ... ثابت ...` | Modifying a constant | Constants declared with `ثابت` cannot be changed after initialization |
| `Aborting <file> due to syntax errors.` | Parser reported one or more errors | Fix reported `[Error]` diagnostics and recompile |
| `Aborting <file> due to semantic errors.` | Analyzer reported one or more errors | Fix reported semantic `[Error]` messages and recompile |

### Common Warnings (v0.2.8+)

| Warning | Cause | Solution |
|---------|-------|----------|
| `[-Wunused-variable] Variable 'x' is declared but never used.` | Unused variable | Remove the variable or use it |
| `[-Wunused-variable] Global variable 'x' is declared but never used.` | Unused global | Remove it or reference it |
| `[-Wdead-code] Unreachable code after 'return/break' statement.` | Dead code after terminator | Remove code after `إرجع`/`توقف`/`استمر` |
| `[-Wshadow-variable] Local variable 'x' shadows global variable.` | Variable shadowing | Rename the local variable |

**Note:** Text diagnostics include stable family codes: `B0001` for syntax/parser errors,
`B1000` for semantic/type/scope errors, and `B110x` for warnings. Headers also include
a derived category label such as `[syntax]`, `[semantic]`, or `[warning]`.
Semantic analysis generates precise line and column numbers, and selected expression
diagnostics can underline ranges that cross multiple source lines.

> **Note:** Warnings are non-fatal by default. Use `-Werror` to treat them as errors.

### Getting Help

- Check the [Language Specification](LANGUAGE.md) for complete syntax reference
- See [Compiler Internals](INTERNALS.md) for technical details
- Open an issue on GitHub for bugs

---

*[← README](../README.md) | [Language Specification →](LANGUAGE.md)*
