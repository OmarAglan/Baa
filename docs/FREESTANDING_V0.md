# Baa Freestanding v0 (`freestanding-v0`)

> **Status:** implemented 2026-12-29 | **Not admitted yet:** test 4 in section 9 is open

This contract says what a Baa object must look like, and what it must never
contain, so that a kernel written in C++ can link it and call it. Its first
consumer is PyramidOS, which runs on x86-64.

It covers one thing: **a pure Baa module, compiled to one ELF object, called
from C++ kernel code.** It does not cover:

- Baa programs that run in user space on PyramidOS. They need bindings for its
  native interface, and get their own contract.
- Drivers, interrupt handlers, device memory, or anything that starts the
  kernel. Baa has no volatile access, atomics or packed structs yet.
- 32-bit x86. PyramidOS is x86-64 now, so the planned `i386-elf` and
  `i386-pyramidos` targets have no consumer.

---

## 1. Target and command line

| Property | Value |
|---|---|
| Target name | `x86_64-none` |
| Environment | `freestanding` |
| Object format | ELF64, relocatable |
| Calling convention | System V AMD64, with the rules in section 3 |
| Pointer width, byte order | 64 bits, little |
| Stack alignment at a call | 16 bytes |
| libc, Baa runtime, standard library | none |

```bash
baa --target=x86_64-none -O2 -c module.baa -o module.o
```

- **The target is the only switch.** There is no `--freestanding`,
  `--no-stdlib` or `--kernel` option, so no combination can be half
  freestanding.
- `--check`, `--check-header`, `-S`, `--emit-nazm` and `-c` work. Linking is
  refused: the consumer links with its own linker script.
- Objects come from Nazm. `--assembler=gas` works with `-S` only.
- These options are refused with this target: `-fPIC`, `-fPIE`,
  `-fstack-protector`, `-fstack-protector-all`, `-fruntime-checks`,
  `--startup=custom` and `--debug-info`, whose sections rule O1 does not allow.
- Nazm source files (`.نظم`) are refused as inputs: Baa cannot check these rules
  inside them.
- There is no entry function. Defining `الرئيسية` is an error.
- `--target-info=json` lists the target with `object` true, and with `link`,
  `libc`, `stdlib`, `pic`, `pie` and `stack_protector` false.

---

## 2. What the object may contain

| ID | Rule |
|---|---|
| O1 | Sections with content are only `.text`, `.rodata`, `.data` and `.bss`. No start-up arrays, thread-local storage or unwind tables. |
| O2 | Everything declared `ثابت` with static storage, and every literal, is in `.rodata`. |
| O3 | Every object in a data section has its natural alignment: 8 bytes for `ص٦٤`, 4 for `ص٣٢`, and so on. |
| O4 | The only undefined symbols are the ones the source declares with a prototype or `خارجي`, and uses. |
| O5 | Relocations are only `R_X86_64_PC32`, `R_X86_64_PLT32` and `R_X86_64_64`. The object links at any address where code and data are within 2 GiB of each other, including the top 2 GiB. |
| O6 | The same source, options and compiler give the same bytes in every folder. |

O4 is what proves that nothing hosted is hidden inside: a consumer can list the
undefined symbols and compare them with the module's header.

---

## 3. What the code may do

| ID | Rule |
|---|---|
| C1 | No x87, MMX, SSE or AVX instruction or register. |
| C2 | No red zone: nothing is read or written below `RSP`. An interrupt may use that memory at any moment. |
| C3 | No use of the `FS` or `GS` segment, no system call, no privileged instruction. The direction flag stays clear. |
| C4 | `RBX`, `RBP`, `RSP` and `R12` to `R15` have their old values on return. `RBP` is the frame pointer in every function, so a kernel can walk the stack. |
| C5 | When Baa passes or returns an integer or `منطقي` narrower than 32 bits, it extends it to 32 bits: with the sign for `ص٨` and `ص١٦`, with zeros for `ط٨`, `ط١٦` and `منطقي`. |
| C6 | When Baa receives such a value, it does not trust the bits above the type. |
| C7 | A function's stack frame is at most 4096 bytes. A larger one is a compile error. |

- **C5** is stricter than the written System V ABI. Clang relies on it, and
  PyramidOS is built with Clang.
- **C7** makes a stack overflow safe to detect. A kernel stack usually has one
  unmapped page below it, and a larger frame could step over that page.

---

## 4. What the language allows

Allowed:

- all integer types, `منطقي`, enumerations, pointers and arrays;
- structs and unions inside the module;
- constants, `ساكن` and global data, `خارجي` declarations;
- control flow, function pointers inside the module;
- `حرف` and `نص` inside the module, with operations that need no call, such as
  `طول_نص`;
- `لا_تفعل()` and `اقرأ_عداد_الزمن()`.

Refused:

| Feature | Why |
|---|---|
| `عشري`, `عشري٣٢` | needs SSE registers, which belong to user programs |
| `اطبع`, `اقرأ` and formatted text | needs libc |
| memory, file, process, environment, time and maths functions, and the containers and path functions of the standard library | needs libc or the Baa runtime |
| functions with a variable number of arguments | no use in v0 |

**The general rule:** if the hosted compiler would lower a construct to a call
the source did not write, this target refuses it. The error is in Arabic, has a
stable code, and names the construct and its line. It comes from the semantic
pass, so `--check` and the editor show it too. A second check before the object
is written (rule O4) stops anything the first one missed.

---

## 5. The boundary with C++

Only these types cross in v0:

| Baa | C++ |
|---|---|
| `ص٨`, `ص١٦`, `ص٣٢`, `ص٦٤`, `صحيح` | `int8_t`, `int16_t`, `int32_t`, `int64_t`, `int64_t` |
| `ط٨`, `ط١٦`, `ط٣٢`, `ط٦٤` | `uint8_t`, `uint16_t`, `uint32_t`, `uint64_t` |
| `منطقي` | `bool` |
| `عدم` as a result | `void` |
| pointer to one of the integers above | pointer to the matching type |

- Structs do not cross. Baa cannot read a field through a struct pointer yet,
  so the caller passes the fields one by one.
- `نص` and `حرف` do not cross: a `حرف` is 8 bytes and is not a C character.
- Names are the Arabic names in UTF-8, unchanged. C++ uses an assembler label:

```cpp
extern "C" uint32_t crc32(const uint8_t* bytes, uint64_t count) asm("بصمة");
```

- Nazm keeps some names for itself: register names such as `عداد`, `بيانات` and
  `مكدس`, names that start with `سجل_`, `مؤشر_` or `فهرس_`, and a few prefixes
  that the compiler generates. A function or a visible global with such a name is
  a compile error, because the object would hold a different name. A `ساكن`
  variable may use it.
- The module's `.baahd` header is the only source for its interface. The C++
  declaration is written by hand in v0, and a test calls every function.

---

## 6. Failure

A module has no way to stop the kernel, and Baa adds no hidden one.

| Event | Result |
|---|---|
| Integer overflow in `+`, `-`, `*` | wraps, two's complement |
| Division or remainder by zero | the processor raises `#DE`; the kernel panics |
| `INT64_MIN / -1` | wraps to `INT64_MIN`; the remainder is 0 |
| Shift by 64 or more, or by a negative amount | no promise; the module must not do it |
| Bad pointer or index | no check; the processor may raise a page fault |

A function that can fail says so in its result.

---

## 7. What the consumer does

- Links the object with its own linker script and libraries. The Baa runtime is
  never linked in.
- Builds and boots without the module by turning one build option off. With it
  off, the kernel is byte for byte what it was before.
- Calls a module that has `ساكن` or global data from one thread at a time. v0
  has no locks or atomics.
- Keeps modules away from start-up, interrupts, paging, scheduling, memory
  allocation and drivers.
- Follows its own rules for a new language in its kernel. This contract does
  not grant that permission.

---

## 8. Where Baa stands today

Every rule above is implemented, and `tests/test_freestanding.py` checks it on
Windows and Linux in Baa's CI.

| Rule | How Baa keeps it |
|---|---|
| Section 4 | The semantic pass refuses the construct with `B1200`, and a reserved name with `B1201`. |
| O2, O3 | Constants go to `.rodata`. Every datum starts on an 8-byte boundary, the largest alignment any Baa type needs. |
| O4 | Only symbols that the code uses are listed. Before writing the object, `B4002` stops any symbol that the source did not declare. |
| C1 | `عشري` is refused, and `B4002` stops any SSE register. |
| C5 | Each small argument and result is extended just before the call or the return. |
| C7 | `B4001` gives the frame size and the limit. The size counts the saved registers and the largest set of outgoing arguments. |

What is still open is test 4: no kernel links a Baa module yet.

---

## 9. Tests that admit the contract

1. **Objects.** A test reads each object and checks O1 to O6, C1 to C3 and C7,
   at `-O0`, `-O1` and `-O2`.
2. **Refusals.** One negative test for each row of the "Refused" table, for
   `الرئيسية`, and for each refused option.
   `tests/conformance/targets/freestanding_rejects_file_io.baa` moves to
   `x86_64-none`.
3. **Boundary.** C++ built with Clang and kernel options calls Baa, and Baa
   calls C++, with garbage above every small value. It covers every type in
   section 5 and more than six arguments, and checks C4 to C6 by running.
4. **Kernel.** PyramidOS links one module, boots in QEMU, and its self-test
   compares the module's results with known values. The build without the module
   gives the same kernel as before.

Tests 1 to 3 run in Baa's CI and make the contract **implemented**. Test 4 runs
in PyramidOS and makes it **admitted**. The suggested first module is CRC-32:
pure, small, and with a published check value.

---

## 10. Changes to this contract

While it is v0, a change needs an entry here and a passing test 4. New types at
the boundary, runtime checks with a kernel-owned failure function, volatile
access and atomics are the likely next steps. Each comes when a module needs it.

| Date | Change |
|---|---|
| 2026-12-26 | First draft |
| 2026-12-29 | Approved. The `INT64_MIN / -1` gap is closed: Baa now wraps it on every target. |
| 2026-12-29 | Implemented as `x86_64-none`. Added to the refused list, because the other rules require it: `--debug-info`, `.نظم` inputs, and visible names that Nazm reserves. |
