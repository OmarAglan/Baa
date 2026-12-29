// جانب سي++ من اختبار الحدود، يُبنى بخيارات نواة. كل CHECK يسجل سطره والقيمتين،
// ويقرؤها tests/test_freestanding.py.
#include <stdint.h>

#define NAME(n) asm(n)

#ifdef HOST_WINDOWS
#define HOST_ABI __attribute__((ms_abi))
#else
#define HOST_ABI
#endif

static uint64_t* g_out;
static void check(int line, uint64_t got, uint64_t want)
{
    uint64_t* row = g_out + 1 + g_out[0] * 3;
    row[0] = (uint64_t)line;
    row[1] = got;
    row[2] = want;
    g_out[0] += 1;
}
#define CHECK(got, want) check(__LINE__, (uint64_t)(got), (uint64_t)(want))

extern "C" {

uint32_t crc(const uint8_t*, uint64_t) NAME("بصمة");

// نصرح بالمعاملات الضيقة كأنها ٦٤ بتاً، فتصل البتات العليا غير نظيفة.
int64_t w_u8(uint64_t) NAME("وسع_ط٨");
int64_t w_s8(uint64_t) NAME("وسع_ص٨");
int64_t w_u16(uint64_t) NAME("وسع_ط١٦");
int64_t w_s16(uint64_t) NAME("وسع_ص١٦");
int64_t w_u32(uint64_t) NAME("وسع_ط٣٢");
int64_t w_s32(uint64_t) NAME("وسع_ص٣٢");
int64_t w_bool(uint64_t) NAME("وسع_منطقي");
int64_t w_u64(uint64_t) NAME("وسع_ط٦٤");
int64_t eight(int64_t, int64_t, int64_t, int64_t, int64_t, int64_t, uint64_t, uint64_t) NAME("ثمانية");

// نصرح بالنتيجة الضيقة كأنها ٣٢ بتاً، فنرى البتات التي كتبها باء.
uint32_t id_u8(uint64_t) NAME("هوية_ط٨");
uint32_t id_s8(uint64_t) NAME("هوية_ص٨");
uint32_t id_u16(uint64_t) NAME("هوية_ط١٦");
uint32_t id_s16(uint64_t) NAME("هوية_ص١٦");
uint32_t id_bool(uint64_t) NAME("هوية_منطقي");
uint32_t nar_u8(int64_t) NAME("ضيق_ط٨");
uint32_t nar_s8(int64_t) NAME("ضيق_ص٨");
uint32_t lit_u8() NAME("حرفي_ط٨");
uint32_t lit_s8() NAME("حرفي_ص٨");
uint32_t lit_bool() NAME("حرفي_منطقي");
uint32_t greater(int64_t, int64_t) NAME("أكبر");
uint32_t ret_u8() NAME("رد_ط٨");
uint32_t ret_s16() NAME("رد_ص١٦");

int64_t pass_values(int64_t) NAME("مرر_قيما");
int64_t pass_literals() NAME("مرر_حروفا");
int64_t pass_to_cpp(int64_t) NAME("مرر_لسي");
int64_t pass_through(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t) NAME("مرر_كما_وصل");
int64_t host_results() NAME("نتائج_المضيف");

int64_t read_pointers(const uint8_t*, const int8_t*, const uint16_t*, const int16_t*,
                      const uint32_t*, const int32_t*, const uint64_t*, const int64_t*) NAME("اقرأ_مؤشرات");
void write_values(uint8_t*, int16_t*, uint32_t*, int64_t*, int64_t) NAME("اكتب_قيما");

int64_t pressure(int64_t, int64_t) NAME("ضغط");
int64_t divide(int64_t, int64_t) NAME("أصغر_عدد");
int64_t remain(int64_t, int64_t) NAME("باقي_أصغر");

// يسجل المعاملات كما وصلت في السجلات وعلى المكدس، بلا أي تنظيف.
uint64_t raw[9];
__attribute__((naked, used)) void capture() NAME("التقط");
void capture()
{
    asm("movq %rdi, raw(%rip)\n"
        "movq %rsi, raw+8(%rip)\n"
        "movq %rdx, raw+16(%rip)\n"
        "movq %rcx, raw+24(%rip)\n"
        "movq %r8, raw+32(%rip)\n"
        "movq %r9, raw+40(%rip)\n"
        "movq 8(%rsp), %rax\n"
        "movq %rax, raw+48(%rip)\n"
        "movq 16(%rsp), %rax\n"
        "movq %rax, raw+56(%rip)\n"
        "movq %rsp, raw+64(%rip)\n"
        "movl $77, %eax\n"
        "ret");
}

// دالة سي++ عادية: Clang هنا يثق بالامتداد الذي يعد به باء.
int64_t receive(uint8_t, int8_t, uint16_t, int16_t, bool, int32_t, uint8_t, int8_t) NAME("استقبل");
int64_t receive(uint8_t a, int8_t b, uint16_t c, int16_t d, bool e, int32_t f, uint8_t g, int8_t h)
{
    return (int64_t)a + b + c + d + (e ? 1000000 : 0) + f + g + h;
}

// نتائج ضيقة فوقها بتات عشوائية.
#define DIRTY(fn, name, imm)                    \
    __attribute__((naked, used)) void fn() NAME(name); \
    void fn() { asm("movabsq $" imm ", %rax\nret"); }
DIRTY(dirty_u8, "مضيف_ط٨", "0xdeadbeefcafe55fe")
DIRTY(dirty_s8, "مضيف_ص٨", "0xdeadbeefcafe55fe")
DIRTY(dirty_u16, "مضيف_ط١٦", "0xdeadbeefcafefffe")
DIRTY(dirty_s16, "مضيف_ص١٦", "0xdeadbeefcafefffe")
DIRTY(dirty_s32, "مضيف_ص٣٢", "0xdeadbeeffffffffe")
DIRTY(dirty_bool, "مضيف_منطقي", "0xdeadbeefcafe5500")

// إطار باء يشير إلى إطار من ناداه، فتستطيع النواة تتبع المكدس.
static void* g_caller_frame;
static int g_frame_calls;
__attribute__((noinline)) void frame_probe() NAME("إطار_المضيف");
void frame_probe()
{
    void** baa_frame = ((void***)__builtin_frame_address(0))[0];
    CHECK(baa_frame[0], g_caller_frame);
    g_frame_calls += 1;
}
__attribute__((noinline)) int64_t call_pressure()
{
    g_caller_frame = __builtin_frame_address(0);
    int64_t r = pressure(1000, 77);
    asm volatile("");
    return r;
}

// ينادي fn(a, b) بقيم معروفة في السجلات المحفوظة، ويعيد عدد ما تغيّر منها.
uint64_t call_checked(void* fn, int64_t a, int64_t b);
asm(".text\n"
    ".globl call_checked\n"
    "call_checked:\n"
    "pushq %rbx\npushq %rbp\npushq %r12\npushq %r13\npushq %r14\npushq %r15\n"
    "subq $8, %rsp\n"
    "movq %rdi, %rax\nmovq %rsi, %rdi\nmovq %rdx, %rsi\n"
    "movq $0x1111, %rbx\nmovq $0x2222, %r12\nmovq $0x3333, %r13\n"
    "movq $0x4444, %r14\nmovq $0x5555, %r15\nmovq %rsp, %rbp\n"
    "callq *%rax\n"
    "xorl %eax, %eax\n"
    "cmpq $0x1111, %rbx\nje 1f\nincl %eax\n1:\n"
    "cmpq $0x2222, %r12\nje 1f\nincl %eax\n1:\n"
    "cmpq $0x3333, %r13\nje 1f\nincl %eax\n1:\n"
    "cmpq $0x4444, %r14\nje 1f\nincl %eax\n1:\n"
    "cmpq $0x5555, %r15\nje 1f\nincl %eax\n1:\n"
    "cmpq %rsp, %rbp\nje 1f\nincl %eax\n1:\n"
    "addq $8, %rsp\n"
    "popq %r15\npopq %r14\npopq %r13\npopq %r12\npopq %rbp\npopq %rbx\n"
    "ret\n");

static void check_raw(int line, uint32_t u8, uint32_t s8, uint32_t u16, uint32_t s16, uint32_t u32)
{
    check(line, (uint32_t)raw[0], u8);
    check(line, (uint32_t)raw[1], s8);
    check(line, (uint32_t)raw[2], u16);
    check(line, (uint32_t)raw[3], s16);
    check(line, (uint32_t)raw[4], 1);
    check(line, (uint32_t)raw[5], u32);
    check(line, (uint32_t)raw[6], u8);
    check(line, (uint32_t)raw[7], s16);
    check(line, raw[8] & 15, 8);
}

HOST_ABI void kernel_entry(uint64_t* out)
{
    g_out = out;
    const uint64_t G = 0xdeadbeefcafe0000ull;

    static const uint8_t digits[] = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};
    CHECK(crc(digits, 9), 0xCBF43926u);

    CHECK(w_u8(G | 0xABFE), 0xFE);
    CHECK(w_s8(G | 0xABFE), -2);
    CHECK(w_u16(G | 0xFFFE), 0xFFFE);
    CHECK(w_s16(G | 0xFFFE), -2);
    CHECK(w_u32(0xdeadbeeffffffffeull), 0xFFFFFFFEu);
    CHECK(w_s32(0xdeadbeeffffffffeull), -2);
    CHECK(w_bool(G | 0xAB00), 0);
    CHECK(w_bool(G | 0xAB01), 1);
    CHECK(w_u64(0xF000000000000000ull), 15);
    CHECK(eight(1, 2, 3, 4, 5, 6, G | 0xAB07, G | 0xFFFE), 7654321ll - 2000000000ll);

    CHECK(id_u8(G | 0xABFE), 0xFE);
    CHECK(id_s8(G | 0xABFE), (uint32_t)-2);
    CHECK(id_u16(G | 0xFFFE), 0xFFFE);
    CHECK(id_s16(G | 0xFFFE), (uint32_t)-2);
    CHECK(id_bool(G | 0xAB00), 0);
    CHECK(id_bool(G | 0xAB01), 1);
    CHECK(nar_u8(0x1FE), 0xFE);
    CHECK(nar_s8(0x1FE), (uint32_t)-2);
    CHECK(lit_u8(), 0xFE);
    CHECK(lit_s8(), (uint32_t)-2);
    CHECK(lit_bool(), 1);
    CHECK(greater(2, 1), 1);
    CHECK(greater(1, 2), 0);
    CHECK(ret_u8(), 0xFE);
    CHECK(ret_s16(), (uint32_t)-2);

    CHECK(pass_values(0x12345FFFEll), 77);
    check_raw(__LINE__, 0xFE, (uint32_t)-2, 0xFFFE, (uint32_t)-2, 0x2345FFFEu);
    CHECK(pass_literals(), 77);
    check_raw(__LINE__, 0xFE, (uint32_t)-2, 0xFFFE, (uint32_t)-2, 0xFFFFFFFEu);
    CHECK(pass_through(G | 0xABFE, G | 0xABFE, G | 0xFFFE, G | 0xFFFE, G | 0xAB01,
                       0xdeadbeeffffffffeull, G | 0xABFE, G | 0xFFFE), 77);
    check_raw(__LINE__, 0xFE, (uint32_t)-2, 0xFFFE, (uint32_t)-2, 0xFFFFFFFEu);
    CHECK(pass_to_cpp(0x1FE), 0xFE - 2 + 0x1FE + 0x1FE + 1000000 + 0x1FE + 0xFE - 2);

    int64_t results = 0xFE;
    results = results * 1000 - 2;
    results = results * 100000 + 0xFFFE;
    results = results * 100000 - 2;
    results = results * 100 - 2;
    CHECK(host_results(), results);

    const uint8_t a[2] = {0, 200};
    const int8_t b[2] = {0, -100};
    const uint16_t c[2] = {0, 60000};
    const int16_t d[2] = {0, -30000};
    const uint32_t e[2] = {0, 4000000000u};
    const int32_t f[2] = {0, -2000000000};
    const uint64_t g[2] = {0, 1ull << 40};
    const int64_t h[2] = {0, -5};
    CHECK(read_pointers(a, b, c, d, e, f, g, h),
          200 - 100 + 60000 - 30000 + 4000000000ll - 2000000000ll + (1ll << 40) - 5);

    uint8_t wa[3] = {9, 9, 9};
    int16_t wb[3] = {9, 9, 9};
    uint32_t wc[3] = {9, 9, 9};
    int64_t wd[3] = {9, 9, 9};
    write_values(wa, wb, wc, wd, -2);
    CHECK(wa[0] == 9 && wa[1] == 0xFE && wa[2] == 9, 1);
    CHECK(wb[0] == 9 && wb[1] == -2 && wb[2] == 9, 1);
    CHECK(wc[0] == 9 && wc[1] == 0xFFFFFFFEu && wc[2] == 9, 1);
    CHECK(wd[0] == 9 && wd[1] == -2 && wd[2] == 9, 1);

    const int64_t pa = 1000, pb = 77;
    const int64_t sum = pa + pb + (pa * 3 + pb * 5) + pb * 5 + ((pa ^ pb) + (pa - pb)) +
                        (pa - pb) + (pa + 9) + (pb + 11);
    CHECK(call_pressure(), sum);
    CHECK(g_frame_calls, 2);
    CHECK(divide(-9223372036854775807ll - 1, -1), -9223372036854775807ll - 1);
    CHECK(remain(-9223372036854775807ll - 1, -1), 0);
}

HOST_ABI void registers_entry(uint64_t* out)
{
    g_out = out;
    CHECK(call_checked((void*)divide, 100, 7), 0);
    CHECK(call_checked((void*)eight, 100, 7), 0);
    CHECK(call_checked((void*)pass_values, 0x1FE, 0), 0);
    CHECK(call_checked((void*)host_results, 0, 0), 0);
    CHECK(call_checked((void*)crc, (int64_t)"123", 3), 0);
}

}
