/**
 * @file freestanding_check.c
 * @brief تنفيذ رفض البنى المستضافة في هدف x86_64-none.
 *
 * القاعدة: إذا كان المترجم يخفض بنية إلى نداء لم يكتبه المصدر، أو إلى سجلات
 * عشرية، فهي مرفوضة هنا.
 */

#include "freestanding_check.h"

#include <stdio.h>
#include <string.h>

#include "../support/diagnostics.h"
#include "analysis.h"

static bool g_ok;

static DiagnosticSpan node_span(const Node* node)
{
    const int length = node->length > 0 ? node->length : 1;
    const DiagnosticSpan span = {node->filename, node->line, node->col,
                                 node->line, node->col + length};
    return span;
}

static void refuse(const Node* node, const char* construct, const char* reason)
{
    g_ok = false;
    const DiagnosticSpan span = node_span(node);
    error_report_span_code("B1200", span,
                           "%s لا يعمل في الهدف x86_64-none: %s.", construct, reason);
}

// الدوال المدمجة التي تُخفض إلى تعليمات فقط، بلا أي نداء.
static bool builtin_needs_no_call(const char* name)
{
    static const char* const inline_builtins[] = {
        "طول_نص", "لا_تفعل", "اقرأ_عداد_الزمن",
    };
    for (size_t i = 0; i < sizeof(inline_builtins) / sizeof(inline_builtins[0]); ++i)
    {
        if (strcmp(name, inline_builtins[i]) == 0) return true;
    }
    return false;
}

static bool is_builtin(const char* name)
{
    size_t count = 0;
    const BaaBuiltinDescriptor* builtins = baa_builtin_descriptors(&count);
    for (size_t i = 0; i < count; ++i)
    {
        if (strcmp(builtins[i].name, name) == 0) return true;
    }
    return false;
}

static void check_call(const Node* node)
{
    const char* name = node->data.call.name;
    // التحليل الدلالي يربط نداء دالة المصدر بتصريحها، ويترك الدالة المدمجة بلا ربط.
    if (!name || node->resolved_decl || !is_builtin(name) || builtin_needs_no_call(name))
        return;

    char construct[256];
    (void)snprintf(construct, sizeof(construct), "نداء '%s'", name);
    refuse(node, construct, "يحتاج مكتبة سي أو وقت تشغيل باء");
}

static bool signature_uses_decimal(const FuncPtrSig* sig)
{
    if (!sig) return false;
    if (sig->return_type == TYPE_FLOAT ||
        (sig->return_type == TYPE_POINTER && sig->return_ptr_base_type == TYPE_FLOAT))
        return true;
    for (int i = 0; i < sig->param_count; ++i)
    {
        if (sig->param_types[i] == TYPE_FLOAT ||
            (sig->param_types[i] == TYPE_POINTER && sig->param_ptr_base_types &&
             sig->param_ptr_base_types[i] == TYPE_FLOAT))
            return true;
    }
    return false;
}

static void check_type(const Node* node, DataType type, DataType pointer_base,
                       const FuncPtrSig* sig)
{
    if (type == TYPE_FLOAT ||
        (type == TYPE_POINTER && pointer_base == TYPE_FLOAT) ||
        (type == TYPE_FUNC_PTR && signature_uses_decimal(sig)))
        refuse(node, "النوع 'عشري'", "يحتاج السجلات العشرية، وهي لبرامج المستخدم");
    if (type == TYPE_FUNC_PTR && sig && sig->is_variadic)
        refuse(node, "مؤشر دالة بمعاملات متغيرة", "المعاملات المتغيرة غير مدعومة");
}

static void check_node(const Node* node);

static void check_list(const Node* node)
{
    for (; node; node = node->next) check_node(node);
}

static void check_function(const Node* node)
{
    if (node->data.func_def.name && strcmp(node->data.func_def.name, "الرئيسية") == 0)
        refuse(node, "تعريف 'الرئيسية'", "الوحدة بلا نقطة دخول، والنواة هي التي تنادي دوالها");
    if (node->data.func_def.is_variadic)
        refuse(node, "دالة بمعاملات متغيرة", "المعاملات المتغيرة غير مدعومة");
    check_type(node, node->data.func_def.return_type,
               node->data.func_def.return_ptr_base_type,
               node->data.func_def.return_func_sig);
    check_list(node->data.func_def.params);
    check_node(node->data.func_def.body);
}

static void check_node(const Node* node)
{
    if (!node) return;

    switch (node->type)
    {
        case NODE_PROGRAM:
            check_list(node->data.program.declarations);
            break;
        case NODE_FUNC_DEF:
            check_function(node);
            break;
        case NODE_VAR_DECL:
            check_type(node, node->data.var_decl.type,
                       node->data.var_decl.ptr_base_type,
                       node->data.var_decl.func_sig);
            check_node(node->data.var_decl.expression);
            check_list(node->data.var_decl.struct_init_values);
            break;
        case NODE_ARRAY_DECL:
            check_type(node, node->data.array_decl.element_type,
                       node->data.array_decl.element_ptr_base_type, NULL);
            check_list(node->data.array_decl.init_values);
            break;
        case NODE_TYPE_ALIAS:
            check_type(node, node->data.type_alias.target_type,
                       node->data.type_alias.target_ptr_base_type,
                       node->data.type_alias.target_func_sig);
            break;
        case NODE_STRUCT_DECL:
            check_list(node->data.struct_decl.fields);
            break;
        case NODE_UNION_DECL:
            check_list(node->data.union_decl.fields);
            break;
        case NODE_BLOCK:
            check_list(node->data.block.statements);
            break;
        case NODE_RETURN:
            check_node(node->data.return_stmt.expression);
            break;
        case NODE_PRINT:
            refuse(node, "'اطبع'", "يحتاج مكتبة سي");
            break;
        case NODE_READ:
            refuse(node, "'اقرأ'", "يحتاج مكتبة سي");
            break;
        case NODE_IF:
            check_node(node->data.if_stmt.condition);
            check_node(node->data.if_stmt.then_branch);
            check_node(node->data.if_stmt.else_branch);
            break;
        case NODE_WHILE:
            check_node(node->data.while_stmt.condition);
            check_node(node->data.while_stmt.body);
            break;
        case NODE_FOR:
            check_node(node->data.for_stmt.init);
            check_node(node->data.for_stmt.condition);
            check_node(node->data.for_stmt.increment);
            check_node(node->data.for_stmt.body);
            break;
        case NODE_SWITCH:
            check_node(node->data.switch_stmt.expression);
            check_list(node->data.switch_stmt.cases);
            break;
        case NODE_CASE:
            check_node(node->data.case_stmt.value);
            check_list(node->data.case_stmt.body);
            break;
        case NODE_ASSIGN:
            check_node(node->data.assign_stmt.expression);
            break;
        case NODE_CALL_STMT:
        case NODE_CALL_EXPR:
            check_call(node);
            check_list(node->data.call.args);
            break;
        case NODE_ARRAY_ASSIGN:
        case NODE_ARRAY_ACCESS:
            check_list(node->data.array_op.indices);
            check_node(node->data.array_op.value);
            break;
        case NODE_MEMBER_ACCESS:
            check_node(node->data.member_access.base);
            break;
        case NODE_MEMBER_ASSIGN:
            check_node(node->data.member_assign.target);
            check_node(node->data.member_assign.value);
            break;
        case NODE_STRUCT_FIELD_INIT:
            check_node(node->data.struct_field_init.value);
            break;
        case NODE_DEREF_ASSIGN:
            check_node(node->data.deref_assign.target);
            check_node(node->data.deref_assign.value);
            break;
        case NODE_BIN_OP:
            check_node(node->data.bin_op.left);
            check_node(node->data.bin_op.right);
            break;
        case NODE_UNARY_OP:
        case NODE_POSTFIX_OP:
            check_node(node->data.unary_op.operand);
            break;
        case NODE_FLOAT:
            refuse(node, "العدد العشري", "يحتاج السجلات العشرية، وهي لبرامج المستخدم");
            break;
        case NODE_CAST:
            check_type(node, node->data.cast_expr.target_type,
                       node->data.cast_expr.target_ptr_base_type, NULL);
            check_node(node->data.cast_expr.expression);
            break;
        case NODE_SIZEOF:
            check_type(node, node->data.sizeof_expr.target_type, TYPE_INT, NULL);
            check_node(node->data.sizeof_expr.expression);
            break;
        default:
            break; // عقد بلا أبناء ولا نوع: ثوابت، أسماء، تعدادات، توقف، استمر.
    }
}

// اسم الرمز الظاهر في الكائن، أو NULL إذا كان التصريح لا يظهر خارج الوحدة.
static const char* visible_name(const Node* declaration)
{
    switch (declaration->type)
    {
        case NODE_FUNC_DEF:
            return declaration->data.func_def.name;
        case NODE_VAR_DECL:
            return declaration->data.var_decl.is_static ? NULL : declaration->data.var_decl.name;
        case NODE_ARRAY_DECL:
            return declaration->data.array_decl.is_static ? NULL : declaration->data.array_decl.name;
        default:
            return NULL;
    }
}

bool freestanding_check_program(const Node* program,
                                bool (*name_is_reserved)(const char* name))
{
    g_ok = true;
    check_node(program);
    for (const Node* declaration = program->data.program.declarations;
         declaration; declaration = declaration->next)
    {
        const char* name = visible_name(declaration);
        if (!name || !name_is_reserved(name)) continue;
        g_ok = false;
        const DiagnosticSpan span = node_span(declaration);
        error_report_span_code("B1201", span,
                               "الاسم '%s' محجوز في نظم، فلا يصل إلى الكائن كما كُتب؛ "
                               "اختر اسماً آخر له، أو اجعله 'ساكن' إن كان متغيراً.",
                               name);
    }
    return g_ok;
}
