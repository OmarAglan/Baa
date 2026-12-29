/**
 * @file target.h
 * @brief تجريد الهدف (Target Abstraction) — v0.3.2.8.1
 *
 * الهدف من هذا الملف هو فصل افتراضات:
 * - نظام التشغيل/صيغة الكائنات (PE/COFF مقابل ELF)
 * - اتفاقية الاستدعاء (Windows x64 مقابل SystemV AMD64)
 * - تخطيط البيانات (أحجام ومحاذاة)
 *
 * عن بقية الخلفية (isel/regalloc/emit) حتى نتمكن من دعم أهداف متعددة.
 */

#ifndef BAA_TARGET_H
#define BAA_TARGET_H

#include <stdbool.h>

#include "../support/target_contract.h"
#include "../middleend/ir_data_layout.h"

#ifdef __cplusplus
extern "C" {
#endif

// ============================================================================
// أنواع الهدف (Target Kinds)
// ============================================================================

typedef enum {
    BAA_OBJFORMAT_COFF = 0,
    BAA_OBJFORMAT_ELF  = 1,
} BaaObjectFormat;

// حجم صفحة المكدس على Windows: إطار أكبر منها يُحجز صفحة صفحة مع لمس كل صفحة.
#define BAA_COFF_STACK_PAGE_BYTES 4096

// أكبر إطار مكدس لدالة في x86_64-none (القاعدة C7): إطار أكبر قد يقفز فوق صفحة
// الحراسة التي تلي مكدس النواة.
#define BAA_FREESTANDING_MAX_FRAME_BYTES 4096

// محاذاة كل كائن بيانات في x86_64-none (القاعدة O3). الهياكل تصل إلى الخلفية
// كمصفوفات بايتات بلا محاذاتها، فنستخدم أكبر محاذاة طبيعية في اللغة للجميع.
#define BAA_FREESTANDING_DATA_ALIGN 8

// ============================================================================
// اتفاقية الاستدعاء (Calling Convention)
// ============================================================================

/**
 * @struct BaaCallingConv
 * @brief وصف اتفاقية الاستدعاء للهدف.
 */
typedef struct BaaCallingConv {
    int int_arg_reg_count;            // عدد سجلات معاملات الأعداد الصحيحة
    int int_arg_phys_regs[8];         // PhysReg values (from regalloc.h)

    int ret_phys_reg;                 // PhysReg (عادةً RAX)

    unsigned int callee_saved_mask;   // bitmask over PhysReg
    unsigned int caller_saved_mask;   // bitmask over PhysReg

    int stack_align_bytes;            // محاذاة المكدس عند نقاط الاستدعاء (عادة 16)

    // تمثيل سجلات معاملات ABI داخل Machine IR كسجلات افتراضية سالبة
    // arg i -> (abi_arg_vreg0 - i)
    int abi_arg_vreg0;                // افتراضي: -10
    int abi_ret_vreg;                 // افتراضي: -2 (RAX)

    int shadow_space_bytes;           // Windows: 32, SysV: 0
    bool home_reg_args_on_call;       // Windows varargs: true, SysV: false
    bool sysv_set_al_zero_on_call;    // SysV varargs rule: true
} BaaCallingConv;

// ============================================================================
// وصف الهدف (Target Descriptor)
// ============================================================================

/**
 * @struct BaaTarget
 * @brief وصف هدف محدد (OS + ABI + object format).
 */
typedef struct BaaTarget {
    BaaTargetKind kind;
    const char* name;                 // short name: x86_64-windows, x86_64-linux
    const char* triple;               // future: full triple

    BaaObjectFormat obj_format;
    const IRDataLayout* data_layout;
    const BaaCallingConv* cc;

    const char* default_exe_ext;      // ".exe" on Windows, "" on Linux
} BaaTarget;

// ============================================================================
// أهداف مدمجة (Built-in Targets)
// ============================================================================

const BaaTarget* baa_target_builtin_windows_x86_64(void);
const BaaTarget* baa_target_builtin_linux_x86_64(void);
const BaaTarget* baa_target_builtin_none_x86_64(void);

/**
 * @brief الهدف الافتراضي حسب نظام بناء المترجم (host).
 */
const BaaTarget* baa_target_host_default(void);

/**
 * @brief تحليل نص الهدف.
 *
 * يدعم:
 * - "x86_64-windows"
 * - "x86_64-linux"
 * - "x86_64-none" (بلا نظام تشغيل: docs/FREESTANDING_V0.md)
 */
const BaaTarget* baa_target_parse(const char* s);

#ifdef __cplusplus
}
#endif

#endif // BAA_TARGET_H
