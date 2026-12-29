#!/usr/bin/env python3
"""اختبارات القبول 1 إلى 3 في docs/FREESTANDING_V0.md لهدف x86_64-none.

يحتاج BAA وBAA_NAZM، وobjdump وclang++ وld.lld. الأداة الناقصة تتخطى الاختبار
محلياً، وتُفشله عند ضبط BAA_FREESTANDING_REQUIRE_TOOLS=1 كما يفعل CI.
"""

from __future__ import annotations

import ctypes
import json
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest
from dataclasses import dataclass
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
FIXTURES = ROOT / "tests" / "freestanding"
TARGET = "x86_64-none"
MODULES = ("crc", "data", "boundary")
LEVELS = ("-O0", "-O1", "-O2")
MAX_FRAME = 4096
EXIT_UNSUPPORTED = 3
LOW_BASE = 0x7000000
KERNEL_BASE = 0xFFFFFFFF80000000

KERNEL_CXX_FLAGS = [
    "--target=x86_64-unknown-none-elf", "-std=c++20", "-O2", "-ffreestanding",
    "-fno-exceptions", "-fno-rtti", "-fno-stack-protector",
    "-fno-omit-frame-pointer", "-mno-red-zone", "-mgeneral-regs-only",
    "-mcmodel=kernel", "-fno-pic", "-Wall", "-Wextra", "-Werror",
]


def _find_baa() -> Path:
    candidates = [Path(os.environ["BAA"])] if os.environ.get("BAA") else []
    candidates += [ROOT / "build" / "baa.exe", ROOT / "build-linux" / "baa"]
    for candidate in candidates:
        if candidate.is_file():
            return candidate
    raise FileNotFoundError("Could not find compiler binary; set BAA or build first")


def _find_tool(*names: str) -> str:
    for name in names:
        found = shutil.which(name)
        if found:
            return found
    llvm = Path(os.environ.get("ProgramFiles", "C:/Program Files")) / "LLVM" / "bin"
    for name in names:
        if (llvm / f"{name}.exe").is_file():
            return str(llvm / f"{name}.exe")
    message = f"missing tool: {' or '.join(names)}"
    if os.environ.get("BAA_FREESTANDING_REQUIRE_TOOLS") == "1":
        raise AssertionError(message)
    raise unittest.SkipTest(message)


def _run(args: list[str], cwd: Path = ROOT) -> subprocess.CompletedProcess[str]:
    return subprocess.run(args, cwd=str(cwd), text=True, encoding="utf-8",
                          errors="replace", capture_output=True, timeout=60)


@dataclass
class Section:
    name: str
    kind: int
    flags: int
    size: int


@dataclass
class Symbol:
    name: str
    binding: int
    section: str | None  # None: غير معرف
    value: int


class ElfObject:
    def __init__(self, data: bytes) -> None:
        if data[:6] != b"\x7fELF\x02\x01":
            raise AssertionError("not a little-endian ELF64 file")
        self.type, self.machine = struct.unpack_from("<HH", data, 16)
        table = struct.unpack_from("<Q", data, 40)[0]
        count, names_index = struct.unpack_from("<HH", data, 60)
        raw = [struct.unpack_from("<IIQQQQIIQQ", data, table + 64 * i) for i in range(count)]

        def text(section: int, offset: int) -> str:
            start = raw[section][4] + offset
            return data[start:data.index(b"\0", start)].decode("utf-8")

        self.sections = [Section(text(names_index, s[0]), s[1], s[2], s[5]) for s in raw]
        self.symbols: list[Symbol] = []
        self.relocations: list[tuple[int, str]] = []
        for section in raw:
            if section[1] == 2:
                for i in range(section[5] // 24):
                    name, info, _, index, value, _ = struct.unpack_from(
                        "<IBBHQQ", data, section[4] + 24 * i)
                    where = (None if index == 0 else
                             self.sections[index].name if index < count else "*")
                    self.symbols.append(Symbol(text(section[6], name), info >> 4, where, value))
        for section in raw:
            if section[1] == 4:
                for i in range(section[5] // 24):
                    info = struct.unpack_from("<Q", data, section[4] + 24 * i + 8)[0]
                    self.relocations.append((info & 0xFFFFFFFF, self.symbols[info >> 32].name))
            elif section[1] == 9:
                raise AssertionError("REL relocations are not expected on x86-64")

    def undefined(self) -> set[str]:
        return {s.name for s in self.symbols if s.section is None and s.name}

    def where(self, name: str) -> str | None:
        return next(s.section for s in self.symbols if s.name == name)


class FreestandingCase(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.baa = _find_baa()
        cls._temp = tempfile.TemporaryDirectory(prefix="baa-none-")
        cls.temp = Path(cls._temp.name)

    @classmethod
    def tearDownClass(cls) -> None:
        cls._temp.cleanup()

    def run_baa(self, *args: str, cwd: Path = ROOT) -> subprocess.CompletedProcess[str]:
        return _run([str(self.baa), f"--target={TARGET}", *args], cwd)

    def compile(self, source: Path, level: str, cwd: Path = ROOT) -> Path:
        output = self.temp / f"{source.stem}{level}.o"
        proc = self.run_baa(level, "-c", str(source), "-o", str(output), cwd=cwd)
        self.assertEqual(proc.returncode, 0, proc.stdout + proc.stderr)
        return output

    def write(self, name: str, text: str) -> Path:
        path = self.temp / name
        path.write_text(text, encoding="utf-8")
        return path


class ObjectTests(FreestandingCase):
    """الاختبار 1: القواعد O1 إلى O6 وC1 إلى C3 وC7."""

    def for_each_object(self, check) -> None:
        for module in MODULES:
            for level in LEVELS:
                with self.subTest(module=module, level=level):
                    path = self.compile(FIXTURES / f"{module}.baa", level)
                    check(module, path, ElfObject(path.read_bytes()))

    def test_o1_sections(self) -> None:
        def check(_module: str, _path: Path, elf: ElfObject) -> None:
            self.assertEqual((elf.type, elf.machine), (1, 62))
            loaded = {s.name for s in elf.sections if s.flags & 2 and s.size}
            self.assertLessEqual(loaded, {".text", ".rodata", ".data", ".bss"})
            # جداول الكائن نفسه لا محتوى فيها للبرنامج؛ أي قسم آخر يجب أن يكون فارغاً.
            other = {s.name for s in elf.sections
                     if s.size and not s.flags & 2 and s.kind not in (2, 3, 4)}
            self.assertEqual(other, set())

        self.for_each_object(check)

    def test_o2_constants_are_read_only(self) -> None:
        def check(module: str, path: Path, elf: ElfObject) -> None:
            if module != "data":
                return
            for name in ("ثوابت", "بايتات", "حد"):
                self.assertEqual(elf.where(name), ".rodata", name)
            for name in ("رصيد", "مفتاح", "بايت"):
                self.assertEqual(elf.where(name), ".data", name)
            data = path.read_bytes()
            # النص الحرفي ووحداته، والثابت الساكن المحلي {٥، ٦}، في قسم القراءة وحده.
            local = struct.pack("<qq", 5, 6)
            self.assertEqual(data.count(local), 1)
            self.assertIn(local, self.section_bytes(data, ".rodata"))
            self.assertNotIn(local, self.section_bytes(data, ".data"))

        self.for_each_object(check)

    @staticmethod
    def section_bytes(data: bytes, name: str) -> bytes:
        table = struct.unpack_from("<Q", data, 40)[0]
        for index, section in enumerate(ElfObject(data).sections):
            if section.name == name:
                offset, size = struct.unpack_from("<QQ", data, table + 64 * index + 24)
                return data[offset:offset + size]
        return b""

    def test_o3_alignment(self) -> None:
        def check(_module: str, path: Path, elf: ElfObject) -> None:
            data = path.read_bytes()
            table = struct.unpack_from("<Q", data, 40)[0]
            for index, section in enumerate(elf.sections):
                if section.name in (".rodata", ".data", ".bss") and section.size:
                    align = struct.unpack_from("<Q", data, table + 64 * index + 48)[0]
                    self.assertEqual(align % 8, 0, section.name)
            for symbol in elf.symbols:
                if symbol.name and not symbol.name.startswith(".") and \
                        symbol.section in (".rodata", ".data", ".bss"):
                    self.assertEqual(symbol.value % 8, 0, symbol.name)

        self.for_each_object(check)

    def test_o4_undefined_symbols(self) -> None:
        expected = {
            "crc": set(),
            "data": {"ذاكرة_النواة", "مضيف"},
            "boundary": {"التقط", "استقبل", "مضيف_ط٨", "مضيف_ص٨", "مضيف_ط١٦",
                         "مضيف_ص١٦", "مضيف_ص٣٢", "مضيف_منطقي", "إطار_المضيف"},
        }
        def check(module: str, _path: Path, elf: ElfObject) -> None:
            self.assertEqual(elf.undefined(), expected[module])

        self.for_each_object(check)

    def test_o5_relocations(self) -> None:
        def check(_module: str, _path: Path, elf: ElfObject) -> None:
            self.assertLessEqual({kind for kind, _ in elf.relocations}, {1, 2, 4})

        self.for_each_object(check)

    def test_o6_same_bytes_in_every_folder(self) -> None:
        for module in MODULES:
            for level in LEVELS:
                with self.subTest(module=module, level=level):
                    outputs = []
                    for folder in ("a", "مجلد آخر أطول"):
                        place = self.temp / folder
                        place.mkdir(exist_ok=True)
                        source = place / f"{module}.baa"
                        shutil.copyfile(FIXTURES / source.name, source)
                        relative = self.run_baa(level, "-c", source.name, "-o", "out.o", cwd=place)
                        self.assertEqual(relative.returncode, 0, relative.stderr)
                        outputs.append((place / "out.o").read_bytes())
                        absolute = self.run_baa(level, "-c", str(source), "-o", str(place / "abs.o"))
                        self.assertEqual(absolute.returncode, 0, absolute.stderr)
                        outputs.append((place / "abs.o").read_bytes())
                    self.assertEqual(len(set(outputs)), 1)

    def disassemble(self, path: Path) -> dict[str, list[str]]:
        objdump = _find_tool("objdump", "llvm-objdump")
        proc = _run([objdump, "-d", "--no-show-raw-insn", str(path)])
        self.assertEqual(proc.returncode, 0, proc.stderr)
        functions: dict[str, list[str]] = {}
        current: list[str] | None = None
        for line in proc.stdout.splitlines():
            if re.match(r"^[0-9a-f]+ <.*>:$", line):
                current = functions.setdefault(line, [])
            elif current is not None and (match := re.match(r"^\s*[0-9a-f]+:\s+(.*)$", line)):
                current.append(match.group(1).split("#")[0].strip())
        self.assertTrue(functions)
        return functions

    def test_c1_c2_c3_c4_instructions(self) -> None:
        forbidden_register = re.compile(r"%(?:[xyz]?mm\d|st\b|fs\b|gs\b)")
        red_zone = re.compile(r"-0x[0-9a-f]+\(%rsp")
        forbidden_op = re.compile(
            r"^(?:f[a-z]+|syscall|sysenter|sysret\w*|int\w*|hlt|cli|sti|std|in|out|ins\w*|outs\w*|"
            r"rdmsr|wrmsr|swapgs|l[gi]dt|iret\w*)\b")
        def check(_module: str, path: Path, _elf: ElfObject) -> None:
            for name, lines in self.disassemble(path).items():
                for line in lines:
                    self.assertNotRegex(line, forbidden_register, name)
                    self.assertNotRegex(line, red_zone, name)
                    self.assertNotRegex(line, forbidden_op, name)

        self.for_each_object(check)

    def test_c4_every_function_sets_a_frame_pointer(self) -> None:
        def check(_module: str, path: Path, elf: ElfObject) -> None:
            lines = [line for body in self.disassemble(path).values() for line in body]
            functions = [s for s in elf.symbols if s.binding == 1 and s.section == ".text"]
            prologues = sum(1 for first, second in zip(lines, lines[1:])
                            if re.match(r"push\w*\s+%rbp", first) and
                            re.match(r"mov\w*\s+%rsp,\s*%rbp", second))
            self.assertEqual(prologues, len(functions))

        self.for_each_object(check)

    def frame_source(self, count: int) -> Path:
        return self.write(f"frame{count}.baa",
                          f"صحيح دالة_إطار(صحيح أ) {{ صحيح م[{count}]. م[أ] = ٣. إرجع م[أ]. }}\n")

    def test_c7_frame_limit(self) -> None:
        for level in LEVELS:
            with self.subTest(level=level):
                largest = 0
                refused = None
                for count in range(490, 520):
                    source = self.frame_source(count)
                    proc = self.run_baa(level, "-S", str(source), "-o", str(self.temp / "f.s"))
                    if proc.returncode == 0:
                        self.assertIsNone(refused, "the limit must be one threshold")
                        largest = count
                    else:
                        self.assertIn("B4001", proc.stderr)
                        self.assertIn("دالة_إطار", proc.stderr)
                        refused = refused or count
                self.assertIsNotNone(refused)
                lines = [line for body in
                         self.disassemble(self.compile(self.frame_source(largest), level)).values()
                         for line in body]
                size = 8 + sum(int(match.group(1), 16) for line in lines
                               if (match := re.match(r"sub\w*\s+\$0x([0-9a-f]+),\s*%rsp", line)))
                self.assertLessEqual(size, MAX_FRAME)
                self.assertGreater(size, MAX_FRAME - 64)


STDLIB_HEADER = ROOT / "stdlib" / "المكتبة_القياسية.رأسباء"
ALLOWED_BUILTINS = {"طول_نص", "لا_تفعل", "اقرأ_عداد_الزمن"}


def _stdlib_calls() -> dict[str, str]:
    """نداء صحيح الأنواع لكل دالة في ترويسة المكتبة القياسية."""
    text = re.sub(r"//[^\n]*", "", STDLIB_HEADER.read_text(encoding="utf-8"))
    handles = set(re.findall(r"نوع\s+(\S+)\s*=\s*عدم\*\s*\.", text))
    values = {"نص": '"س"', "عشري": "١.٥", "منطقي": "صواب", "حرف": "'س'"}
    calls: dict[str, str] = {}
    for name, parameters in re.findall(r"([^\s(*]+)\(([^)]*)\)\s*\.", text):
        if name.endswith(("معاملات", "معامل_تالي")):
            continue  # أدوات المعاملات المتغيرة: يغطيها test_variadic_functions.
        arguments = []
        for parameter in filter(None, (part.strip() for part in parameters.split("،"))):
            kind = parameter.split()[0]
            if parameter == "...":
                continue
            arguments.append("عدم" if "*" in parameter or "[]" in kind or kind in handles
                             else values.get(kind, "١"))
        calls[name] = f"{name}({'، '.join(arguments)})"
    return calls


class RefusalTests(FreestandingCase):
    """الاختبار 2: كل صف مرفوض وكل خيار مرفوض."""

    def assert_refused(self, name: str, text: str, expected: str) -> None:
        source = self.write(f"{name}.baa", text + "\n")
        for mode in (["--check"], ["-S", "-o", str(self.temp / "r.s")],
                     ["-c", "-o", str(self.temp / "r.o")]):
            with self.subTest(case=name, mode=mode[0]):
                proc = self.run_baa(*mode, str(source))
                self.assertNotEqual(proc.returncode, 0)
                self.assertIn("B1200", proc.stderr)
                self.assertIn(expected, proc.stderr)
        self.assertFalse((self.temp / "r.o").exists())
        report = json.loads(self.run_baa("--check", "--diagnostics=json", str(source)).stdout)
        self.assertIn("B1200", json.dumps(report))

    def test_decimal_types(self) -> None:
        for name, text in {
            "local": "صحيح اختبر(صحيح أ) { عشري س = كـ<عشري>(أ). إرجع كـ<صحيح>(س). }",
            "param": "صحيح اختبر(عشري أ) { إرجع ١. }",
            "result": "عشري اختبر() { إرجع ١.٥. }",
            "short": "صحيح اختبر(عشري٣٢ أ) { إرجع ١. }",
            "pointer": "صحيح اختبر(عشري* أ) { إرجع ١. }",
            "field": "هيكل نقطة { عشري س. }",
            "array": "عشري قيم[٣].",
            "global": "عشري قيمة.",
            "prototype": "خارجي عشري اختبر(صحيح أ).",
            "alias": "نوع كسر = عشري.",
        }.items():
            self.assert_refused(name, text, "عشري")

    def test_print_and_read(self) -> None:
        self.assert_refused("print", "عدم اختبر() { اطبع ١. }", "اطبع")
        self.assert_refused("read", "عدم اختبر() { صحيح س = ٠. اقرأ س. }", "اقرأ")

    def test_every_standard_library_function(self) -> None:
        calls = _stdlib_calls()
        self.assertGreater(len(calls), 70)
        self.assertLess(ALLOWED_BUILTINS, set(calls) | {"لا_تفعل", "اقرأ_عداد_الزمن"})
        lines = [f"عدم اختبر{index}() {{ {call}. }}".translate(
                     str.maketrans("0123456789", "٠١٢٣٤٥٦٧٨٩"))
                 for index, call in enumerate(calls.values())]
        source = self.write("stdlib.baa", "\n".join(lines) + "\n")
        proc = self.run_baa("--check", str(source))
        self.assertNotEqual(proc.returncode, 0)
        refused = {int(line) for line in
                   re.findall(r"\[B1200\] \[semantic\] .*?stdlib\.baa:(\d+):", proc.stderr)}
        for number, name in enumerate(calls, start=1):
            with self.subTest(function=name):
                self.assertEqual(number in refused, name not in ALLOWED_BUILTINS,
                                 proc.stderr[:2000])

    def test_variadic_functions(self) -> None:
        self.assert_refused("variadic", "صحيح اختبر(صحيح أ، ...) { إرجع أ. }", "متغيرة")

    def test_entry_function(self) -> None:
        self.assert_refused("main", "صحيح الرئيسية() { إرجع ٠. }", "الرئيسية")

    def test_user_functions_may_reuse_a_hosted_name(self) -> None:
        source = self.write("own.baa",
                            "صحيح مطلق(صحيح أ) { إذا (أ < ٠) { إرجع -أ. } إرجع أ. }\n"
                            "صحيح اختبر(صحيح أ) { إرجع مطلق(أ). }\n")
        proc = self.run_baa("-c", str(source), "-o", str(self.temp / "own.o"))
        self.assertEqual(proc.returncode, 0, proc.stderr)

    def test_names_that_nazm_changes(self) -> None:
        for name, text in {
            "prefix": "صحيح سجل_أول(صحيح أ) { إرجع أ. }",
            "register": "صحيح عداد = ٧.",
            "array": "ثابت ص٣٢ فهرس_قيم[٢] = {١، ٢}.",
            "import": "خارجي صحيح مؤشر_أول(صحيح أ).",
        }.items():
            source = self.write(f"{name}.baa", text + "\n")
            for mode in (["--check"], ["-c", "-o", str(self.temp / "name.o")]):
                with self.subTest(case=name, mode=mode[0]):
                    proc = self.run_baa(*mode, str(source))
                    self.assertNotEqual(proc.returncode, 0)
                    self.assertIn("B1201", proc.stderr)
        self.assertFalse((self.temp / "name.o").exists())
        source = self.write("static.baa",
                            "ساكن صحيح عداد = ٧.\nصحيح اختبر() { عداد = عداد + ١. إرجع عداد. }\n")
        proc = self.run_baa("-c", str(source), "-o", str(self.temp / "static.o"))
        self.assertEqual(proc.returncode, 0, proc.stderr)
        self.assertEqual(ElfObject((self.temp / "static.o").read_bytes()).undefined(), set())

    def test_no_name_is_translated_to_libc(self) -> None:
        source = self.write("translate.baa",
                            "خارجي صحيح اطبع_صحيح(صحيح أ).\n"
                            "صحيح اختبر(صحيح أ) { إرجع اطبع_صحيح(أ). }\n")
        proc = self.run_baa("-c", str(source), "-o", str(self.temp / "translate.o"))
        self.assertEqual(proc.returncode, 0, proc.stderr)
        self.assertEqual(ElfObject((self.temp / "translate.o").read_bytes()).undefined(),
                         {"اطبع_صحيح"})

    def test_new_codes_are_explained(self) -> None:
        for code in ("B1200", "B1201", "B4001", "B4002"):
            with self.subTest(code=code):
                proc = _run([str(self.baa), f"--explain={code}"])
                self.assertEqual(proc.returncode, 0, proc.stderr)
                self.assertIn(code, proc.stdout)

    def test_options(self) -> None:
        source = str(FIXTURES / "crc.baa")
        output = self.temp / "option.o"
        for option in ("-fPIC", "-fPIE", "-fstack-protector", "-fstack-protector-all",
                       "-fruntime-checks", "--startup=custom", "--debug-info",
                       "--assembler=gas"):
            with self.subTest(option=option):
                proc = self.run_baa(option, "-c", source, "-o", str(output))
                self.assertEqual(proc.returncode, EXIT_UNSUPPORTED, proc.stderr)
                self.assertIn(option, proc.stderr)
                self.assertIn(TARGET, proc.stderr)
                self.assertFalse(output.exists())

    def test_linking_and_nazm_inputs(self) -> None:
        proc = self.run_baa(str(FIXTURES / "crc.baa"), "-o", str(self.temp / "program"))
        self.assertEqual(proc.returncode, EXIT_UNSUPPORTED, proc.stderr)
        self.assertIn("الربط", proc.stderr)
        nazm = self.write("ملف.نظم", ".نص\n")
        proc = self.run_baa("-c", str(nazm), "-o", str(self.temp / "nazm.o"))
        self.assertEqual(proc.returncode, EXIT_UNSUPPORTED, proc.stderr)

    def test_gas_text_follows_the_data_rules(self) -> None:
        output = self.temp / "rules.s"
        proc = self.run_baa("--assembler=gas", "-S", str(FIXTURES / "data.baa"), "-o", str(output))
        self.assertEqual(proc.returncode, 0, proc.stderr)
        text = output.read_text(encoding="utf-8")
        for hosted in ("fmt_", "printf", "scanf", "__baa_rt", "%xmm"):
            self.assertNotIn(hosted, text)
        section, previous, found = "", "", {}
        for line in filter(None, (raw.strip() for raw in text.splitlines())):
            if line in (".data", ".text", ".bss") or line.startswith(".section"):
                section = line.split()[-1].split(",")[0]
            elif match := re.match(r"^(ثوابت|بايتات|حد|رصيد):", line):
                found[match.group(1)] = (section, previous)
            elif line.startswith((".balign", ".p2align")):
                previous = line
        self.assertEqual(found, {"ثوابت": (".rodata", ".balign 8"), "بايتات": (".rodata", ".balign 8"),
                                 "حد": (".rodata", ".balign 8"), "رصيد": (".data", ".balign 8")})

    def test_conformance_case(self) -> None:
        case = ROOT / "tests/conformance/targets/freestanding_rejects_file_io.baa"
        text = case.read_text(encoding="utf-8")
        flags = re.search(r"// FLAGS: (.*)", text).group(1).split()
        self.assertIn(f"--target={TARGET}", flags)
        proc = _run([str(self.baa), *flags, str(case)])
        self.assertNotEqual(proc.returncode, 0)
        for expected in re.findall(r"// EXPECT: (.*)", text):
            self.assertIn(expected.strip(), proc.stderr)

    def test_modes_that_work(self) -> None:
        source = str(FIXTURES / "data.baa")
        for args in (["--check"], ["-S", "-o", str(self.temp / "ok.s")],
                     ["--assembler=gas", "-S", "-o", str(self.temp / "gas.s")],
                     ["--emit-nazm", "-o", str(self.temp / "ok.نظم")]):
            with self.subTest(args=args):
                proc = self.run_baa(*args, source)
                self.assertEqual(proc.returncode, 0, proc.stderr)
        header = self.write("وحدة.baahd", "خارجي ط٣٢ بصمة(ط٨* بايتات، ط٦٤ عدد).\n")
        proc = self.run_baa("--check-header", str(header))
        self.assertEqual(proc.returncode, 0, proc.stderr)
        bad = self.write("سيئة.baahd", "خارجي عشري نسبة(صحيح أ).\n")
        proc = self.run_baa("--check-header", str(bad))
        self.assertNotEqual(proc.returncode, 0)
        self.assertIn("B1200", proc.stderr)


class BoundaryTests(FreestandingCase):
    """الاختبار 3: باء وسي++ ينادي كل منهما الآخر، بالتشغيل على المضيف."""

    def link(self, objects: list[str], base: int, entry: str, output: Path) -> None:
        linker = _find_tool("ld.lld", *(f"ld.lld-{v}" for v in range(22, 13, -1)))
        proc = _run([linker, "-m", "elf_x86_64", "-static", "--no-dynamic-linker",
                     "-z", "norelro", f"--image-base={base:#x}", "-e", entry,
                     "-o", str(output), *objects])
        self.assertEqual(proc.returncode, 0, proc.stderr)

    @staticmethod
    def execute(image: bytes) -> list[tuple[int, int, int]]:
        entry, headers = struct.unpack_from("<QQ", image, 24)
        count = struct.unpack_from("<H", image, 56)[0]
        loads = [h for i in range(count)
                 if (h := struct.unpack_from("<IIQQQQQQ", image, headers + 56 * i))[0] == 1]
        low = min(h[3] for h in loads) & ~0xFFFF
        size = max(h[3] + h[6] for h in loads) - low
        if os.name == "nt":
            kernel32 = ctypes.windll.kernel32
            kernel32.VirtualAlloc.restype = ctypes.c_void_p
            kernel32.VirtualAlloc.argtypes = [ctypes.c_void_p, ctypes.c_size_t,
                                              ctypes.c_ulong, ctypes.c_ulong]
            base = kernel32.VirtualAlloc(low, size, 0x3000, 0x40)
        else:
            libc = ctypes.CDLL(None, use_errno=True)
            libc.mmap.restype = ctypes.c_void_p
            libc.mmap.argtypes = [ctypes.c_void_p, ctypes.c_size_t, ctypes.c_int,
                                  ctypes.c_int, ctypes.c_int, ctypes.c_long]
            # خاص | مجهول | ثابت بلا استبدال
            base = libc.mmap(low, size, 7, 0x100022, -1, 0)
        if base != low:
            raise RuntimeError(f"could not map the test image at {low:#x}: {base}")
        for header in loads:
            part = image[header[2]:header[2] + header[5]]
            ctypes.memmove(header[3], part, len(part))
        rows = (ctypes.c_uint64 * (1 + 3 * 512))()
        ctypes.CFUNCTYPE(None, ctypes.c_void_p)(entry)(ctypes.addressof(rows))
        return [(rows[1 + 3 * i], rows[2 + 3 * i], rows[3 + 3 * i]) for i in range(rows[0])]

    def test_boundary(self) -> None:
        clang = _find_tool("clang++", *(f"clang++-{v}" for v in range(22, 13, -1)))
        host = self.temp / "host.o"
        define = ["-DHOST_WINDOWS"] if os.name == "nt" else []
        proc = _run([clang, *KERNEL_CXX_FLAGS, *define, "-c", str(FIXTURES / "host.cpp"),
                     "-o", str(host)])
        self.assertEqual(proc.returncode, 0, proc.stderr)
        lines = (FIXTURES / "host.cpp").read_text(encoding="utf-8").splitlines()
        for level in LEVELS:
            objects = [str(host)] + [str(self.compile(FIXTURES / f"{m}.baa", level))
                                     for m in ("crc", "boundary")]
            # القاعدة O5: الكائنات نفسها تُربط أيضاً في أعلى ٢ غيغابايت.
            self.link(objects, KERNEL_BASE, "kernel_entry", self.temp / "high.elf")
            for entry, minimum in (("kernel_entry", 60), ("registers_entry", 5)):
                with self.subTest(level=level, entry=entry):
                    image = self.temp / f"{entry}{level}.elf"
                    self.link(objects, LOW_BASE, entry, image)
                    # عملية منفصلة: خطأ في الكود المولّد لا يُسقط مشغّل الاختبارات.
                    proc = _run([sys.executable, "-X", "utf8", str(Path(__file__).resolve()),
                                 "--run-image", str(image)])
                    self.assertEqual(proc.returncode, 0, proc.stdout + proc.stderr)
                    rows = json.loads(proc.stdout)
                    self.assertGreaterEqual(len(rows), minimum)
                    wrong = [f"host.cpp:{line}: {lines[line - 1].strip()} got {got:#x}, want {want:#x}"
                             for line, got, want in rows if got != want]
                    self.assertEqual(wrong, [], "\n".join(wrong))


if __name__ == "__main__":
    if len(sys.argv) == 3 and sys.argv[1] == "--run-image":
        print(json.dumps(BoundaryTests.execute(Path(sys.argv[2]).read_bytes())))
    else:
        unittest.main()
