/**
 * @file freestanding.c
 * @brief تنفيذ فحوص الخلفية لهدف x86_64-none.
 *
 * المرحلة الدلالية ترفض البنى المستضافة أولاً برسالة أوضح. هذا الفحص شبكة
 * الأمان الثانية: لا يصل إلى الكائن رمز لم يكتبه المصدر.
 */

#include "backend_internal.h"

#include <string.h>

#include "../support/diagnostics.h"
#include "freestanding.h"

static bool operand_references(const MachineOperand* op, const char* name)
{
    return (op->kind == MACH_OP_FUNC || op->kind == MACH_OP_GLOBAL) &&
           op->data.name && strcmp(op->data.name, name) == 0;
}

static bool value_references(const IRValue* value, const char* name)
{
    return value &&
           (value->kind == IR_VAL_FUNC || value->kind == IR_VAL_GLOBAL) &&
           value->data.global_name && strcmp(value->data.global_name, name) == 0;
}

bool baa_module_references_symbol(const MachineModule* module, const char* name)
{
    if (!module || !name) return false;

    for (const IRGlobal* g = module->globals; g; g = g->next)
    {
        if (value_references(g->init, name)) return true;
        for (int i = 0; g->init_elems && i < g->init_elem_count; ++i)
        {
            if (value_references(g->init_elems[i], name)) return true;
        }
    }
    for (const MachineFunc* func = module->funcs; func; func = func->next)
    {
        for (const MachineBlock* block = func->blocks; block; block = block->next)
        {
            for (const MachineInst* inst = block->first; inst; inst = inst->next)
            {
                if (operand_references(&inst->dst, name) ||
                    operand_references(&inst->src1, name) ||
                    operand_references(&inst->src2, name))
                    return true;
            }
        }
    }
    return false;
}

static bool is_string_label(const char* name)
{
    return strncmp(name, ".Lstr_", 6) == 0 || strncmp(name, ".Lbs_", 5) == 0;
}

static bool module_declares(const MachineModule* module, const char* name)
{
    for (const MachineFunc* func = module->funcs; func; func = func->next)
    {
        if (func->name && strcmp(func->name, name) == 0) return true;
    }
    for (const IRGlobal* g = module->globals; g; g = g->next)
    {
        if (g->name && strcmp(g->name, name) == 0) return true;
    }
    return false;
}

static bool check_operand(const MachineModule* module,
                          const MachineInst* inst,
                          const MachineOperand* op)
{
    if (op->kind == MACH_OP_XMM)
    {
        error_report_loc_code("B4002", inst->src_file, inst->src_line, inst->src_col,
                              "الهدف x86_64-none لا يستعمل السجلات العشرية.");
        return false;
    }
    if (op->kind != MACH_OP_FUNC && op->kind != MACH_OP_GLOBAL) return true;

    const char* name = op->data.name;
    if (name && (is_string_label(name) || module_declares(module, name))) return true;
    error_report_loc_code("B4002", inst->src_file, inst->src_line, inst->src_col,
                          "هذه الجملة تحتاج الرمز المستضاف '%s'، ولا يوجد في x86_64-none.",
                          name ? name : "؟");
    return false;
}

// أكبر مسافة ينزلها مؤشر المكدس تحت عنوان الرجوع: القاعدة المدفوعة، ثم الإطار
// والسجلات المحفوظة، ثم أكبر منطقة معاملات لنداء.
static int64_t function_frame_bytes(const MachineFunc* func, const BaaTarget* target)
{
    PhysReg saved[PHYS_REG_COUNT];
    int saved_count = machine_func_collect_callee_saved(func, target, saved, PHYS_REG_COUNT);
    if (saved_count < 0) saved_count = PHYS_REG_COUNT;

    const int64_t align = target->cc->stack_align_bytes;
    int64_t frame = (int64_t)func->stack_size + (int64_t)saved_count * 8;
    frame = (frame + align - 1) / align * align;

    int64_t outgoing = 0;
    for (const MachineBlock* block = func->blocks; block; block = block->next)
    {
        for (const MachineInst* inst = block->first; inst; inst = inst->next)
        {
            if (inst->op == MACH_SUB && inst->dst.kind == MACH_OP_VREG &&
                inst->dst.data.vreg == PHYS_RSP && inst->src2.kind == MACH_OP_IMM &&
                inst->src2.data.imm > outgoing)
                outgoing = inst->src2.data.imm;
        }
    }
    return 8 + frame + outgoing;
}

static const MachineInst* first_located_inst(const MachineFunc* func)
{
    for (const MachineBlock* block = func->blocks; block; block = block->next)
    {
        for (const MachineInst* inst = block->first; inst; inst = inst->next)
        {
            if (inst->src_file && inst->src_line > 0) return inst;
        }
    }
    return NULL;
}

bool baa_freestanding_check_module(const MachineModule* module, const BaaTarget* target)
{
    if (!module || !target || !target->cc) return false;
    bool ok = true;

    for (const MachineFunc* func = module->funcs; func; func = func->next)
    {
        if (func->is_prototype) continue;

        const MachineInst* where = first_located_inst(func);

        const int64_t frame = function_frame_bytes(func, target);
        if (frame > BAA_FREESTANDING_MAX_FRAME_BYTES)
        {
            error_report_loc_code("B4001",
                                  where ? where->src_file : module->name,
                                  where ? where->src_line : 1,
                                  where ? where->src_col : 1,
                                  "إطار الدالة '%s' حجمه %lld بايت، والحد في x86_64-none هو %d.",
                                  func->name ? func->name : "؟",
                                  (long long)frame,
                                  BAA_FREESTANDING_MAX_FRAME_BYTES);
            ok = false;
        }

        for (const MachineBlock* block = func->blocks; block; block = block->next)
        {
            for (const MachineInst* inst = block->first; inst; inst = inst->next)
            {
                if (!check_operand(module, inst, &inst->dst) ||
                    !check_operand(module, inst, &inst->src1) ||
                    !check_operand(module, inst, &inst->src2))
                    ok = false;
            }
        }
    }
    return ok;
}
