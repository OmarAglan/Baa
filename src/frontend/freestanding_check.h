/**
 * @file freestanding_check.h
 * @brief رفض البنى التي تحتاج نظام تشغيل في هدف x86_64-none.
 */

#ifndef BAA_FRONTEND_FREESTANDING_CHECK_H
#define BAA_FRONTEND_FREESTANDING_CHECK_H

#include <stdbool.h>

#include "ast.h"

/**
 * @brief يفحص برنامجاً نجح تحليله الدلالي حسب القسم 4 من docs/FREESTANDING_V0.md.
 *
 * يبلّغ عن كل بنية مرفوضة بالرمز B1200، وعن كل اسم ظاهر لا يصل إلى الكائن كما
 * كُتب (القسم 5) بالرمز B1201.
 *
 * @param name_is_reserved يجيب إن كان المجمّع يغيّر هذا الاسم.
 * @return true إذا كان البرنامج مقبولاً.
 */
bool freestanding_check_program(const Node* program,
                                bool (*name_is_reserved)(const char* name));

#endif // BAA_FRONTEND_FREESTANDING_CHECK_H
