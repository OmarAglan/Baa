/**
 * @file freestanding.h
 * @brief فحوص الخلفية لهدف x86_64-none (العقد في docs/FREESTANDING_V0.md).
 */

#ifndef BAA_FREESTANDING_H
#define BAA_FREESTANDING_H

#include <stdbool.h>

#include "isel.h"
#include "target.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief هل تستعمل الوحدة هذا الرمز في تعليمة أو في تهيئة متغير عام؟
 */
bool baa_module_references_symbol(const MachineModule* module, const char* name);

/**
 * @brief يفحص الوحدة بعد تخصيص السجلات وقبل كتابة أي خرج.
 *
 * يبلّغ عن كل مخالفة برمز تشخيص:
 * - B4001: إطار مكدس أكبر من BAA_FREESTANDING_MAX_FRAME_BYTES (القاعدة C7).
 * - B4002: نداء أو رمز لم يصرح به المصدر (القاعدة O4)، أو سجل عشري (C1).
 *
 * @return true إذا كانت الوحدة سليمة.
 */
bool baa_freestanding_check_module(const MachineModule* module, const BaaTarget* target);

#ifdef __cplusplus
}
#endif

#endif // BAA_FREESTANDING_H
