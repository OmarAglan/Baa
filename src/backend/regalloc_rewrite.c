// ============================================================================
// تحليل السجلات الخاصة (Special VReg Resolution)
// ============================================================================

/**
 * @brief تحويل السجلات الخاصة (السالبة) إلى سجلات فيزيائية.
 *
 * الاتفاقيات:
 *   vreg -1  → RBP (مؤشر الإطار)
 *   vreg -2  → (افتراضي) سجل الإرجاع (عادة RAX)
 *   vreg -4  → R11 (سجل خدش محجوز لتصحيح تسريب قاعدة الذاكرة)
 *   vreg -5  → RDX (سجل الباقي/المعامل الثاني لبعض التعليمات)
 *   vreg -6  → RCX (عدد الإزاحة المتغير عبر CL)
 *   vreg -10.. → سجلات معاملات ABI حسب الهدف (يُحل عبر calling convention)
 */
static PhysReg resolve_special_vreg(int vreg)
{
    switch (vreg)
    {
    case -1:
        return PHYS_RBP;
    case -3:
        return PHYS_RSP;
    case -4:
        return PHYS_R11;
    case -5:
        return PHYS_RDX;
    case -6:
        return PHYS_RCX;
    default:
        return PHYS_NONE;
    }
}

static PhysReg resolve_special_vreg_with_cc(int vreg, const BaaCallingConv* cc)
{
    PhysReg fixed = resolve_special_vreg(vreg);
    if (fixed != PHYS_NONE)
        return fixed;

    // سجل الإرجاع (عادة vreg -2)
    if (cc && vreg == cc->abi_ret_vreg)
    {
        if (cc->ret_phys_reg >= 0 && cc->ret_phys_reg < PHYS_REG_COUNT)
            return (PhysReg)cc->ret_phys_reg;
    }

    // توافق خلفي: -2 -> RAX
    if (vreg == -2)
        return PHYS_RAX;

    // معاملات ABI: arg i -> (abi_arg_vreg0 - i)
    if (cc)
    {
        int base = cc->abi_arg_vreg0;
        // نطاق حماية بسيط لتفادي أرقام سالبة بعيدة
        if (vreg <= base && vreg >= base - 32)
        {
            int i = base - vreg;
            if (i >= 0 && i < cc->int_arg_reg_count)
            {
                int pr = cc->int_arg_phys_regs[i];
                if (pr >= 0 && pr < PHYS_REG_COUNT)
                    return (PhysReg)pr;
            }
        }
    }
    return PHYS_NONE;
}

// ============================================================================
// إعادة كتابة المعاملات (Operand Rewrite)
// ============================================================================

/**
 * @brief إعادة كتابة معامل واحد بسجل فيزيائي.
 *
 * يحوّل MACH_OP_VREG إلى سجل فيزيائي، أو إذا كان مسرّباً
 * يحوّله إلى معامل ذاكرة [RBP + offset].
 */
static void rewrite_operand(RegAllocCtx *ctx, MachineOperand *op)
{
    if (!op)
        return;

    if (op->kind == MACH_OP_VREG)
    {
        int vreg = op->data.vreg;

        // السجلات الخاصة (السالبة)
        if (vreg < 0)
        {
            PhysReg phys = resolve_special_vreg_with_cc(vreg, ctx ? ctx->cc : NULL);
            if (phys != PHYS_NONE)
            {
                op->data.vreg = phys;
                // نبقي kind كـ MACH_OP_VREG لكن الرقم الآن هو السجل الفيزيائي
                // سيتم تفسيره كسجل فيزيائي في مرحلة إصدار الكود
            }
            return;
        }

        // السجلات العادية
        if (vreg >= 0 && vreg < ctx->max_vreg)
        {
            if (ctx->vreg_spilled[vreg])
            {
                // السجل مسرّب: تحويل إلى معامل ذاكرة
                op->kind = MACH_OP_MEM;
                op->data.mem.base_vreg = PHYS_RBP;
                op->data.mem.offset = ctx->vreg_spill_offset[vreg];
            }
            else if (ctx->vreg_to_phys[vreg] != PHYS_NONE)
            {
                // السجل مخصص: استبدال الرقم
                op->data.vreg = ctx->vreg_to_phys[vreg];
            }
        }
    }
    else if (op->kind == MACH_OP_MEM)
    {
        // إعادة كتابة سجل القاعدة في معاملات الذاكرة
        int base = op->data.mem.base_vreg;
        if (base < 0)
        {
            PhysReg phys = resolve_special_vreg_with_cc(base, ctx ? ctx->cc : NULL);
            if (phys != PHYS_NONE)
            {
                op->data.mem.base_vreg = phys;
            }
        }
        else if (base >= 0 && base < ctx->max_vreg)
        {
            if (ctx->vreg_to_phys[base] != PHYS_NONE)
            {
                op->data.mem.base_vreg = ctx->vreg_to_phys[base];
            }
        }
    }
}

void regalloc_rewrite(RegAllocCtx *ctx)
{
    if (!ctx || !ctx->func)
        return;

    for (MachineBlock *block = ctx->func->blocks; block; block = block->next)
    {
        for (MachineInst *inst = block->first; inst; inst = inst->next)
        {
            rewrite_operand(ctx, &inst->dst);
            rewrite_operand(ctx, &inst->src1);
            rewrite_operand(ctx, &inst->src2);
        }
    }
}

// ============================================================================
// إدراج كود التسريب (Spill Code Insertion)
// ============================================================================

static void mach_block_insert_before_local(MachineBlock* block, MachineInst* pos, MachineInst* inst)
{
    if (!block || !pos || !inst) return;

    inst->next = pos;
    inst->prev = pos->prev;

    if (pos->prev) pos->prev->next = inst;
    else block->first = inst;

    pos->prev = inst;
    block->inst_count++;
}

static void regalloc_fix_mem_base_operand(RegAllocCtx* ctx,
                                          MachineBlock* block,
                                          MachineInst* pos,
                                          MachineOperand* op,
                                          int* io_used_scratch)
{
    if (!ctx || !block || !pos || !op) return;
    if (op->kind != MACH_OP_MEM) return;

    int base = op->data.mem.base_vreg;
    if (base < 0) return;
    if (base >= ctx->max_vreg) return;
    if (!ctx->vreg_spilled[base]) return;

    // إذا استخدمنا سجل الخدش مسبقاً في نفس التعليمة، لا يمكننا معالجة قاعدة ثانية.
    if (io_used_scratch && *io_used_scratch) return;

    int32_t spill_off = (int32_t)ctx->vreg_spill_offset[base];

    // reload: %r11 = [rbp + spill_off]
    MachineOperand dst = mach_op_vreg(REGALLOC_VREG_SCRATCH_BASE, 64);
    MachineOperand src = mach_op_mem(-1, spill_off, 64);
    MachineInst* reload = mach_inst_new(MACH_LOAD, dst, src, mach_op_none());
    if (!reload) return;
    reload->comment = "// إعادة تحميل مؤشر مسرّب";

    mach_block_insert_before_local(block, pos, reload);
    op->data.mem.base_vreg = REGALLOC_VREG_SCRATCH_BASE;

    if (io_used_scratch) *io_used_scratch = 1;
}

void regalloc_insert_spill_code(RegAllocCtx *ctx)
{
    if (!ctx || !ctx->func || ctx->spill_count == 0)
        return;

    // للسجلات المسرّبة، نحتاج لإدراج:
    // - store بعد كل تعريف (def)
    // - load قبل كل استخدام (use)
    //
    // ملاحظة: في التنفيذ الحالي، إعادة الكتابة (rewrite) تحوّل
    // معاملات السجلات المسرّبة إلى معاملات ذاكرة مباشرة [RBP + offset].
    // هذا يعمل لمعظم التعليمات في x86-64 لأنها تقبل معامل ذاكرة واحد.
    //
    // الحالات التي تحتاج معالجة خاصة (معاملان ذاكرة) ستُعالج
    // في مرحلة إصدار الكود (v0.3.2.3) بإدراج سجل مؤقت.

    for (MachineBlock *block = ctx->func->blocks; block; block = block->next)
    {
        for (MachineInst *inst = block->first; inst; inst = inst->next)
        {
            int used_scratch = 0;
            regalloc_fix_mem_base_operand(ctx, block, inst, &inst->dst, &used_scratch);
            regalloc_fix_mem_base_operand(ctx, block, inst, &inst->src1, &used_scratch);
            regalloc_fix_mem_base_operand(ctx, block, inst, &inst->src2, &used_scratch);
        }
    }
}

// ============================================================================
// تقنين ما بعد إعادة الكتابة (Post-Rewrite Legalization)
// ============================================================================

static void mach_block_insert_after_local(MachineBlock* block, MachineInst* pos, MachineInst* inst)
{
    if (!block || !pos || !inst) return;

    inst->prev = pos;
    inst->next = pos->next;

    if (pos->next) pos->next->prev = inst;
    else block->last = inst;

    pos->next = inst;
    block->inst_count++;
}

static bool regalloc_operand_uses_r11(const MachineOperand* op)
{
    if (!op) return false;
    if (op->kind == MACH_OP_VREG) return op->data.vreg == PHYS_R11;
    if (op->kind == MACH_OP_MEM) return op->data.mem.base_vreg == PHYS_R11;
    return false;
}

static bool regalloc_imm_fits_imm32(int64_t v)
{
    return v >= INT32_MIN && v <= INT32_MAX;
}

/**
 * @brief imul لا يقبل وجهة في الذاكرة ولا ثابتاً أوسع من ٣٢ بت؛ نمرر الحساب عبر R11.
 *
 *   imul src, [m]    →  mov [m], r11 ; imul src, r11 ; mov r11, [m]
 *   imul $imm64, reg →  mov $imm64, r11 ; imul r11, reg
 *   imul $imm64, [m] →  mov $imm64, r11 ; imul [m], r11 ; mov r11, [m]
 *
 * يُطبّق هنا مرة واحدة ليشمل مُصدِّري GAS ونظم معاً.
 */
static void regalloc_legalize_imul(MachineBlock* block, MachineInst* inst)
{
    if (inst->op != MACH_IMUL) return;

    bool mem_dst = inst->dst.kind == MACH_OP_MEM;
    bool wide_imm = inst->src2.kind == MACH_OP_IMM && !regalloc_imm_fits_imm32(inst->src2.data.imm);
    if (!mem_dst && !wide_imm) return;
    if (regalloc_operand_uses_r11(&inst->dst) || regalloc_operand_uses_r11(&inst->src2)) return;

    int bits = inst->dst.size_bits > 0 ? inst->dst.size_bits : 64;
    MachineOperand dst = inst->dst;
    MachineOperand scratch = mach_op_vreg(PHYS_R11, bits);

    if (wide_imm) {
        // الضرب تبديلي: نحمّل الثابت في R11 ونضربه بالوجهة.
        MachineOperand imm = inst->src2;
        imm.size_bits = 64;
        MachineInst* load = mach_inst_new(MACH_MOV, mach_op_vreg(PHYS_R11, 64), imm,
                                          mach_op_none());
        if (!load) return;
        mach_block_insert_before_local(block, inst, load);
        if (!mem_dst) {
            inst->src2 = scratch;
            return;
        }
        MachineInst* store = mach_inst_new(MACH_MOV, dst, scratch, mach_op_none());
        if (!store) return;
        mach_block_insert_after_local(block, inst, store);
        inst->dst = scratch;
        inst->src1 = scratch;
        inst->src2 = dst;
        return;
    }

    MachineInst* load = mach_inst_new(MACH_MOV, scratch, dst, mach_op_none());
    MachineInst* store = mach_inst_new(MACH_MOV, dst, scratch, mach_op_none());
    if (!load || !store) {
        if (load) mach_inst_free(load);
        if (store) mach_inst_free(store);
        return;
    }

    mach_block_insert_before_local(block, inst, load);
    mach_block_insert_after_local(block, inst, store);
    inst->dst = scratch;
    if (inst->src1.kind == MACH_OP_MEM) inst->src1 = scratch;
}

/**
 * @brief تحويلات الصحيح/العشري تتطلب سجلاً عاماً في طرفها الصحيح؛ نمرر المسرّب عبر R11.
 *
 *   cvtsi2sd [m], xmm   →  mov [m], r11 ; cvtsi2sd r11, xmm
 *   cvttsd2si xmm, [m]  →  cvttsd2si xmm, r11 ; mov r11, [m]
 *
 * معامل الذاكرة هنا لا يحمل لاحقة حجم صريحة في GAS، ومُصدِّر نظم يرفضه.
 */
static void regalloc_legalize_int_float_cvt(MachineBlock* block, MachineInst* inst)
{
    if (inst->op == MACH_CVTSI2SD && inst->src1.kind == MACH_OP_MEM) {
        if (regalloc_operand_uses_r11(&inst->src1)) return;
        int bits = inst->src1.size_bits > 0 ? inst->src1.size_bits : 64;
        MachineOperand scratch = mach_op_vreg(PHYS_R11, bits);
        MachineInst* load = mach_inst_new(MACH_MOV, scratch, inst->src1, mach_op_none());
        if (!load) return;
        mach_block_insert_before_local(block, inst, load);
        inst->src1 = scratch;
        return;
    }

    if (inst->op == MACH_CVTTSD2SI && inst->dst.kind == MACH_OP_MEM) {
        if (regalloc_operand_uses_r11(&inst->dst)) return;
        int bits = inst->dst.size_bits > 0 ? inst->dst.size_bits : 64;
        MachineOperand scratch = mach_op_vreg(PHYS_R11, bits);
        MachineInst* store = mach_inst_new(MACH_MOV, inst->dst, scratch, mach_op_none());
        if (!store) return;
        mach_block_insert_after_local(block, inst, store);
        inst->dst = scratch;
    }
}

/**
 * @brief setcc على قيمة مسرّبة يكتب في R11B ثم يخزنها.
 *
 *   setcc [m]  →  setcc r11b ; mov r11b, [m]
 *
 * قيم i1 العابرة للكتل (نتيجة && و|| المختصرين) قد تُسرّب. لنظم شاهد قبول من باء
 * لـ sete على الذاكرة وحده، فيبقى كما هو وتمر بقية الشروط عبر R11B.
 */
static void regalloc_legalize_setcc(MachineBlock* block, MachineInst* inst)
{
    switch (inst->op) {
        case MACH_SETNE:
        case MACH_SETG: case MACH_SETL:
        case MACH_SETGE: case MACH_SETLE:
        case MACH_SETA: case MACH_SETB:
        case MACH_SETAE: case MACH_SETBE:
        case MACH_SETP: case MACH_SETNP:
            break;
        default:
            return;
    }
    if (inst->dst.kind != MACH_OP_MEM) return;
    if (regalloc_operand_uses_r11(&inst->dst)) return;

    MachineOperand scratch = mach_op_vreg(PHYS_R11, 8);
    MachineInst* store = mach_inst_new(MACH_MOV, inst->dst, scratch, mach_op_none());
    if (!store) return;
    mach_block_insert_after_local(block, inst, store);
    inst->dst = scratch;
}

/**
 * @brief المقسوم عليه المسرّب يُحمَّل في R11 قبل القسمة.
 *
 *   idiv [m]  →  mov [m], r11 ; idiv r11
 *   div  [m]  →  mov [m], r11 ; div  r11
 *
 * مُصدِّر نظم يقبل القسمة على سجل فقط. RAX وRDX محجوزان للمقسوم فلا يصلحان هنا.
 */
static void regalloc_legalize_div(MachineBlock* block, MachineInst* inst)
{
    if (inst->op != MACH_IDIV && inst->op != MACH_DIV) return;
    if (inst->src1.kind != MACH_OP_MEM) return;

    int bits = inst->src1.size_bits > 0 ? inst->src1.size_bits : 64;
    MachineOperand scratch = mach_op_vreg(PHYS_R11, bits);
    MachineInst* load = mach_inst_new(MACH_MOV, scratch, inst->src1, mach_op_none());
    if (!load) return;
    mach_block_insert_before_local(block, inst, load);
    inst->src1 = scratch;
}

void regalloc_legalize(RegAllocCtx *ctx)
{
    if (!ctx || !ctx->func)
        return;

    for (MachineBlock *block = ctx->func->blocks; block; block = block->next)
    {
        for (MachineInst *inst = block->first; inst; inst = inst->next)
        {
            regalloc_legalize_imul(block, inst);
            regalloc_legalize_div(block, inst);
            regalloc_legalize_int_float_cvt(block, inst);
            regalloc_legalize_setcc(block, inst);
        }
    }
}

