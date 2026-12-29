/**
 * @file driver_freestanding.h
 * @brief تطبيق عقد freestanding-v0 (docs/FREESTANDING_V0.md) في المشغّل.
 *
 * كل دالة تعيد true مباشرة إذا لم يكن الهدف x86_64-none.
 */

#ifndef BAA_DRIVER_FREESTANDING_H
#define BAA_DRIVER_FREESTANDING_H

#include <stdbool.h>

#include "driver.h"
#include "../backend/isel.h"
#include "../frontend/ast.h"

/** @brief يرفض الخيارات التي لا يغطيها العقد (القسم 1)، ومنها الربط. */
bool driver_freestanding_options_ok(const CompilerConfig *config,
                                    char **input_files,
                                    int input_count);

/** @brief يرفض البنى والأسماء غير المسموحة بعد التحليل الدلالي (القسمان 4 و5). */
bool driver_freestanding_source_ok(const CompilerConfig *config, const char *input,
                                   const Node *program);

/** @brief يفحص الوحدة بعد تخصيص السجلات وقبل كتابة الخرج (القواعد O4 وC1 وC7). */
bool driver_freestanding_module_ok(const CompilerConfig *config, const char *input,
                                   const MachineModule *module);

#endif // BAA_DRIVER_FREESTANDING_H
