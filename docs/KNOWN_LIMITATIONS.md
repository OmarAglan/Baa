# Baa Known Limitations

> **Baseline:** v0.7.3 development (Compiler Testing II) after the frozen v0.5.9 reference-compiler RC.
> Every statement on this page was checked against the compiler built from this tree.

This page describes unsupported or intentionally deferred behavior in the current C reference
compiler. Draft roadmap and tooling documents describe future contracts; they do not imply that
those features are implemented today.

## Platforms and Toolchain

- Supported targets are `x86_64-windows` (COFF/Windows x64 ABI) and `x86_64-linux`
  (ELF/SystemV AMD64 ABI).
- Cross-target compilation is supported for assembly output (`-S`), and `-c` through Nazm can
  write the other target's object format. Final cross-linking is not supported.
- The default assembler is the external [Nazm](https://github.com/OmarAglan/Nazm) `نظم`
  executable; GAS is an explicit rollback (`--assembler=gas`). A Nazm failure is reported and
  never falls back to GAS silently.
- Linking always uses a GCC/LD toolchain (the private one bundled with the Windows installer, or
  the host toolchain). Baa does not ship its own linker.
- macOS, 32-bit targets, ARM and WebAssembly are not supported.
- `x86_64-none` compiles pure modules to objects only. It has no volatile access, atomics,
  packed structs, `عشري`, variadic functions or standard library, and structs do not cross to
  C++. No kernel has admitted it yet: see [freestanding-v0](FREESTANDING_V0.md).
- The `baa update` command is implemented on Windows only.
- Building the reference compiler requires a C toolchain. It never requires a Baa-built compiler.

## Language and Type System

### Aggregates

- Named-field initialization (`هيكل نقطة ن = { س: ١، ص: ٢ }.`) is supported for automatic local
  structs only; positional lists (`{ ١، ٢ }`), `=` instead of `:`, static/global struct field
  initializers and union field initializers are not supported.
- Whole-aggregate copy assignment is explicitly rejected for aggregate variables, aggregate
  members, aggregate array elements, and dereferenced aggregate pointers; update individual fields
  through member access.
- Using aggregate values or aggregate array elements as first-class values is not supported.
- Aggregate array initializer lists are not supported by the IR path.
- Array fields inside structs/unions and recursive/cyclic aggregate definitions are not supported.
- User-defined aggregate types are not supported as function parameter or return types.

These restrictions are scheduled for ABI/data-layout work rather than being silently treated as
C-compatible behavior.

### Function pointers

- Higher-order function-pointer signatures (function pointers taking or returning function
  pointers) are not supported.
- Variadic calls through function pointers are not supported.
- Explicit casts to or from function-pointer types are not supported.
- Arrays of function pointers are not supported.
- Indirect calls use a function-pointer identifier as the callee; arbitrary callee expressions
  are not supported. To call a function-pointer field, copy it to a local first:
  `دالة(صحيح) -> صحيح ف = س:ف.` then `ف(٢١)`. Direct `س:ف(...)` is rejected.

### Pointers and const

- Pointer-to-const types are not supported yet. `ثابت T*` means the pointer variable itself is
  immutable, while the pointed-to storage remains mutable if it was not declared `ثابت`.
- Taking the address of a `ثابت` object as a mutable pointer is rejected to preserve immutability
  until pointer-to-const metadata exists.
- Null-pointer analysis is not flow-sensitive yet; the semantic pass rejects direct `*عدم`
  dereferences explicitly, and `-fruntime-checks` can trap emitted pointer dereferences at runtime,
  but Baa does not currently prove whether pointer variables may be null.

### Numeric and text behavior

- `عشري٣٢` is currently a source-level alias of `عشري`; both use the current f64
  representation. SIMD/vector types are not supported.
- Floating-point remainder and floating-point increment/decrement are not supported.
- `نص` elements cannot be modified through indexing.
- `حرف` is a packed Unicode scalar value, not a raw byte and not a grapheme cluster. A visually
  single character made from combining marks or ZWJ emoji may contain multiple `حرف` elements.
- `نص[i]` indexes packed `حرف` elements (Unicode scalar values). It does not index raw UTF-8
  bytes and does not promise user-perceived grapheme-cluster behavior.
- Text storage is UTF-8, but the current string helpers do not promise Unicode normalization.
  Decomposed and precomposed spellings that look similar remain distinct sequences unless user
  code normalizes them externally.
- Runtime checks are optional and currently cover selected array/text-bounds paths, emitted
  null-pointer dereferences, integer divide/modulo-by-zero traps, and invalid shift-count traps.
  Baa is not a memory-safe language; raw pointers and inline assembly remain unsafe operations.

### Standard library containers

- `متجه` is an opaque fixed-element-size byte-copy container, not a generic typed collection.
  Callers pass element addresses explicitly and cast `بيانات_متجه` to the intended element
  pointer type when they need direct access.
- `بيانات_متجه` returns borrowed internal storage that may change after `ادفع_متجه`; callers
  must not free it separately.
- `مخزن_بايتات` is byte-specialized (`ط٨`) storage. It currently supports single-byte append;
  bulk byte append remains a separate roadmap item.
- `باني_نص` stores UTF-8 bytes and reports byte length via `طول_باني_نص`; it does not provide
  grapheme-aware length or indexing.
- Path helpers (`ضم_مسار`, `مجلد_مسار`, `اسم_ملف_مسار`, `امتداد_مسار`, `طبع_مسار`) are lexical
  string helpers. They do not query the filesystem, resolve symlinks, or currently fold `.` / `..`
  path segments.

### Syntax not supported

- Compound assignment (`+=`, `-=`, `*=`, `/=`, `%=`) and the ternary operator `?:` do not exist;
  write `س = س + ١.` and an `إذا` statement. `س++.`/`س--.` work as statements.
- An automatic scalar or pointer local must be initialized: `صحيح س.` inside a function is a
  syntax error. Static, global, array and aggregate declarations may omit the initializer.
- Arrays do not decay to pointers. Pass `&م[٠]` where a `T*` parameter is expected.
- A global/static pointer can only be initialized with `عدم`; initializing it with `&global` is
  rejected as non-constant. Assign the address inside a function.
- Struct types are named with their keyword: `حجم(هيكل س)`, not `حجم(س)` (a bare name is read
  as an expression).
- `حالة` (case) and other keywords cannot be used as field or variable names.

### Preprocessor

- The only directives are `#تضمين`, `#تعريف`, `#إذا_عرف`, `#وإلا`, `#نهاية`, `#الغاء_تعريف`.
  There is no `#خطأ` and no expression condition (`#إذا (...)`).
- A `#تعريف` value is substituted as one token and must be a non-negative number (ASCII or
  Arabic-Indic digits), a string literal, or an identifier name. Negative numbers, expressions,
  keywords (`صواب`) and character literals are not expanded correctly; use `ثابت` instead.
- Macros take no parameters.

### Other syntax and runtime limits

- `ساكن` cannot qualify a function definition.
- Through the Nazm assembler, a global or function whose name is a Nazm register spelling
  (`سجل_المركم`, `مؤشر_التعليمة`, ...), a removed register alias (`بيانات`, `مصدر`, `قاعدة`,
  `عداد`, `ر1`, ...), starts with a prefix Nazm reserves for register names (`سجل_`,
  `مؤشر_`, `فهرس_`), or starts with a compiler label prefix (`كتلة_`, `سلسلة_باء_`,
  `سلسلة_سي_`, `تخزين_ساكن_`, `رمز_باء_`) is emitted as `رمز_باء_<name>` in the object file.
  Baa modules link with each other unchanged; foreign objects must use the escaped name.
- Inline assembly supports only the documented `a`, `c`, and `d` input constraints and `=a`,
  `=c`, and `=d` output constraints.
- Formatted input does not support `%ح`, `%م`, or dynamic `*` precision.

## Tooling Contracts Not Yet Implemented

The following discovery surfaces remain planning concepts and are not accepted
by the current driver:

- `--print-targets`
- `--print-target-spec`

The files under `tests/conformance/` are a seed layout. Cases that mention the remaining future
flags do not yet form an executable release gate.

Implemented machine-facing surfaces currently include deterministic build
manifests, incremental-cache metadata, `--check` fast source validation,
`--diagnostics=json`, `--dump-tokens=json`, `--dump-symbols=json`,
`--completion-data=json`, `--format=json`, semantic query/index JSON, IR dumps,
verifier flags, phase timing, and target discovery/selection for the two hosted
x86-64 targets.

## Release Status

- v0.5.8 establishes the C reference compiler policy; it is not a self-hosting milestone.
- v0.6.0 Windows and Linux RC signoffs are recorded in
  [RELEASE_CANDIDATE_STATUS.md](RELEASE_CANDIDATE_STATUS.md); all four QA modes and the
  determinism gate are green on both hosts, and the Windows installer and Linux packages pass
  their clean-machine contracts.
- The language, diagnostics, ABI, standard library, and external tooling contracts are not
  stable-beta frozen until the v0.9 gates are completed.

When a limitation is removed, the implementation, focused tests, language/tooling documentation,
this page, the compatibility matrix, roadmap, and changelog must be updated together.
