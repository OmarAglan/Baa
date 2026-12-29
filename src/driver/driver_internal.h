/**
 * @file driver_internal.h
 * @brief ????? ?????? ????? ?????? ?????? (Driver).
 */

#ifndef BAA_DRIVER_INTERNAL_H
#define BAA_DRIVER_INTERNAL_H

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <stdarg.h>

#include "driver.h"
#include "driver_cli.h"
#include "driver_pipeline.h"
#include "driver_build.h"
#include "driver_time.h"
#include "driver_toolchain.h"
#include "driver_nazm.h"
#include "driver_freestanding.h"
#include "driver_startup.h"
#include "driver_symbols.h"
#include "driver_tokens.h"
#include "driver_structure.h"
#include "driver_completion.h"
#include "driver_format.h"
#include "driver_semantic.h"
#include "driver_sdk.h"
#include "process.h"
#include "../support/version.h"
#include "../support/file_io.h"
#include "../support/read_file.h"
#include "../support/diagnostics.h"
#include "../support/updater.h"
#include "../frontend/lexer.h"
#include "../frontend/parser.h"
#include "../frontend/analysis.h"
#include "../frontend/freestanding_check.h"
#include "../backend/emit.h"
#include "../backend/emit_nazm.h"
#include "../backend/freestanding.h"
#include "../backend/isel.h"
#include "../backend/regalloc.h"
#include "../middleend/ir_arena.h"
#include "../middleend/ir_lower.h"
#include "../middleend/ir_optimizer.h"
#include "../middleend/ir_outssa.h"
#include "../middleend/ir_unroll.h"
#include "../middleend/ir_verify_ir.h"
#include "../middleend/ir_verify_ssa.h"

#endif
