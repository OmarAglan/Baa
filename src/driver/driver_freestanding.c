/**
 * @file driver_freestanding.c
 * @brief تطبيق عقد freestanding-v0 على خيارات المترجم ومراحله.
 */

#include "driver_internal.h"

static bool any_input_is_nazm(char **input_files, int input_count)
{
    for (int i = 0; i < input_count; ++i)
    {
        if (driver_nazm_is_source_path(input_files[i])) return true;
    }
    return false;
}

bool driver_freestanding_options_ok(const CompilerConfig *config,
                                    char **input_files,
                                    int input_count)
{
    if (!baa_target_is_freestanding(config->target)) return true;

    const bool stops_before_object = config->assembly_only || config->emit_nazm ||
                                     config->check_only || config->header_check;
    const char *refused = NULL;
    const char *reason = "لا يدعمه عقد freestanding-v0";

    if (config->codegen_opts.pie) refused = "-fPIE";
    else if (config->codegen_opts.pic) refused = "-fPIC";
    else if (config->codegen_opts.stack_protector == BAA_STACKPROT_ALL)
        refused = "-fstack-protector-all";
    else if (config->codegen_opts.stack_protector != BAA_STACKPROT_OFF)
        refused = "-fstack-protector";
    else if (config->runtime_checks) refused = "-fruntime-checks";
    else if (config->custom_startup) refused = "--startup=custom";
    else if (config->debug_info)
    {
        refused = "--debug-info";
        reason = "أقسام التنقيح ليست من أقسام الكائن المسموحة";
    }
    else if (any_input_is_nazm(input_files, input_count))
    {
        refused = "ملف مصدر '.نظم'";
        reason = "لا يستطيع باء فحص قواعد العقد فيه؛ جمّعه بنظم مباشرة";
    }
    else if (!stops_before_object && !config->compile_only)
    {
        refused = "الربط";
        reason = "النواة تربط الكائن بسكربت الربط الخاص بها؛ استخدم -c";
    }
    else if (!stops_before_object && config->assembler != BAA_ASSEMBLER_NAZM)
    {
        refused = "--assembler=gas";
        reason = "الكائن يأتي من نظم فقط، وGAS متاح مع -S";
    }

    if (!refused) return true;
    fprintf(stderr, "غير مدعوم: %s مع الهدف %s: %s.\n",
            refused, config->target->name, reason);
    return false;
}

static bool report_refused_module(const CompilerConfig *config, const char *input)
{
    fprintf(stderr, "Aborting %s: not allowed in %s.\n", input, config->target->name);
    return false;
}

bool driver_freestanding_source_ok(const CompilerConfig *config, const char *input,
                                   const Node *program)
{
    if (!baa_target_is_freestanding(config->target)) return true;

    // أوضاع المحرر التي تستعلم عن البرنامج لا ترفضه؛ --check هو الذي يبلّغ.
    if (config->dump_symbols_json || config->semantic_query_json ||
        config->semantic_index_json || config->inlay_hints_json)
        return true;

    return freestanding_check_program(program, emit_nazm_renames_symbol) ||
           report_refused_module(config, input);
}

bool driver_freestanding_module_ok(const CompilerConfig *config, const char *input,
                                   const MachineModule *module)
{
    return !baa_target_is_freestanding(config->target) ||
           baa_freestanding_check_module(module, config->target) ||
           report_refused_module(config, input);
}
