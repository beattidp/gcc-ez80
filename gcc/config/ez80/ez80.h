/* Target definitions for the eZ80 (ADL 24-bit) GCC backend.
   Copyright (C) 2026 Free Software Foundation, Inc.

   This file is part of GCC.

   GCC is free software; you can redistribute it and/or modify it under
   the terms of the GNU General Public License as published by the Free
   Software Foundation; either version 3, or (at your option) any later
   version.  */

#ifndef GCC_EZ80_H
#define GCC_EZ80_H

#include "config/ez80/ez80-opts.h"

/* Run-time Target Specification.  */

#define TARGET_CPU_CPP_BUILTINS()			\
  do							\
    {							\
      builtin_define ("__EZ80__");			\
      if (!TARGET_Z80_MODE)				\
	builtin_define ("__EZ80_ADL__");		\
      else						\
	builtin_define ("__EZ80_Z80__");		\
      switch (ez80_cpu_option)				\
	{						\
	case EZ80_CPU_F91:				\
	  builtin_define ("__EZ80F91__");		\
	  break;					\
	case EZ80_CPU_F92:				\
	  builtin_define ("__EZ80F92__");		\
	  break;					\
	case EZ80_CPU_F93:				\
	  builtin_define ("__EZ80F93__");		\
	  break;					\
	case EZ80_CPU_L92:				\
	  builtin_define ("__EZ80L92__");		\
	  break;					\
	case EZ80_CPU_190:				\
	  builtin_define ("__EZ80190__");		\
	  break;					\
	}						\
    }							\
  while (0)

/* Storage Layout.  */

#define BITS_BIG_ENDIAN  0
#define BYTES_BIG_ENDIAN 0
#define WORDS_BIG_ENDIAN 0

#ifdef IN_LIBGCC2
#define UNITS_PER_WORD 4
#else
#define UNITS_PER_WORD 1
#endif

#define CHAR_TYPE_SIZE        8
#define SHORT_TYPE_SIZE       16
#define INT_TYPE_SIZE         24
#define LONG_TYPE_SIZE        32
#define LONG_LONG_TYPE_SIZE   64

#define FLOAT_TYPE_SIZE       32
#define DOUBLE_TYPE_SIZE      64
#define LONG_DOUBLE_TYPE_SIZE 64

#define DEFAULT_SIGNED_CHAR   1

#define POINTER_SIZE          24
#define Pmode                 PSImode
#define FUNCTION_MODE         QImode
#define CASE_VECTOR_MODE      PSImode

#undef  SIZE_TYPE
#define SIZE_TYPE "unsigned int"

#undef  PTRDIFF_TYPE
#define PTRDIFF_TYPE "int"

#undef  WCHAR_TYPE
#define WCHAR_TYPE "long int"

#undef  WCHAR_TYPE_SIZE
#define WCHAR_TYPE_SIZE 32

/* Natural 1-byte alignment (power-of-two boundaries for GCC internals);
   3-byte ADL stack argument slots are enforced via PUSH_ROUNDING.  */
#define PARM_BOUNDARY           8
#define STACK_BOUNDARY          8
#define FUNCTION_BOUNDARY       8
#define BIGGEST_ALIGNMENT       8
#define EMPTY_FIELD_BOUNDARY    8
#define STRUCTURE_SIZE_BOUNDARY 8
#define STRICT_ALIGNMENT        0
#undef  PCC_BITFIELD_TYPE_MATTERS
#define PCC_BITFIELD_TYPE_MATTERS 0
#define MAX_FIXED_MODE_SIZE     32
#define MOVE_MAX                3
#define SLOW_BYTE_ACCESS        0
#define SHIFT_COUNT_TRUNCATED   0
#define STORE_FLAG_VALUE        1

#define PUSH_ROUNDING(NPUSHED)  ez80_push_rounding (NPUSHED)

#define TRAMPOLINE_SIZE         12
#define TRAMPOLINE_ALIGNMENT    8

/* Register Basics.  */

#define REG_HL     0
#define REG_DE     3
#define REG_BC     6
#define REG_A      9
#define REG_IX     10
#define REG_IY     13
#define REG_SP     16
#define REG_FP     19
#define REG_AP     22
#define REG_FLAGS  25

#define FIRST_PSEUDO_REGISTER 26

#define STACK_POINTER_REGNUM      REG_SP
#define HARD_FRAME_POINTER_REGNUM REG_IX
#define FRAME_POINTER_REGNUM      REG_FP
#define ARG_POINTER_REGNUM        REG_AP
#define FLAGS_REGNUM              REG_FLAGS

#define REGISTER_NAMES						\
  { "l", "h", "hlu",						\
    "e", "d", "deu",						\
    "c", "b", "bcu",						\
    "a",							\
    "ixl", "ixh", "ixu",					\
    "iyl", "iyh", "iyu",					\
    "spl", "sph", "spu",					\
    "fpl", "fph", "fpu",					\
    "apl", "aph", "apu",					\
    "flags" }

/* Note: upper byte slots (hlu, deu, bcu, ixu, iyu) MUST NOT be fixed
   so that 3-byte PSImode values can be allocated to HL/DE/BC/IX/IY.
   Standalone QImode allocation to those slots is forbidden in
   TARGET_HARD_REGNO_MODE_OK.  */
#define FIXED_REGISTERS						\
  { 0, 0, 0,							\
    0, 0, 0,							\
    0, 0, 0,							\
    0,								\
    0, 0, 0,							\
    0, 0, 0,							\
    1, 1, 1,							\
    1, 1, 1,							\
    1, 1, 1,							\
    1 }

/* ZDS II / AgDev / CE Toolchain ADL calling convention:
   Caller-saved: A, HL, DE, BC, IY.
   Callee-saved: IX (hard frame pointer).  */
#define CALL_USED_REGISTERS					\
  { 1, 1, 1,							\
    1, 1, 1,							\
    1, 1, 1,							\
    1,								\
    0, 0, 0,							\
    1, 1, 1,							\
    1, 1, 1,							\
    1, 1, 1,							\
    1, 1, 1,							\
    1 }

#define REG_ALLOC_ORDER						\
  { 0, 1, 2,    /* HL */					\
    3, 4, 5,    /* DE */					\
    6, 7, 8,    /* BC */					\
    9,          /* A  */					\
    13, 14, 15, /* IY */					\
    10, 11, 12, /* IX */					\
    16, 17, 18, /* SP */					\
    19, 20, 21, /* FP */					\
    22, 23, 24, /* AP */					\
    25 }        /* FLAGS */

#define AVOID_CCMODE_COPIES 1

/* Register Classes.  */

enum reg_class
{
  NO_REGS,
  A_REGS,
  HL_REGS,
  DE_REGS,
  BC_REGS,
  EHL_REGS,
  ABC_REGS,
  SI_REGS,
  QI_REGS,
  PAIR_REGS,
  IX_REGS,
  IY_REGS,
  INDEX_REGS,
  WXY_REGS,
  SP_REGS,
  ADDR_REGS,
  GENERAL_REGS,
  CC_REGS,
  ALL_REGS,
  LIM_REG_CLASSES
};

#define N_REG_CLASSES ((int) LIM_REG_CLASSES)

#define REG_CLASS_NAMES						\
  { "NO_REGS",							\
    "A_REGS",							\
    "HL_REGS",							\
    "DE_REGS",							\
    "BC_REGS",							\
    "EHL_REGS",							\
    "ABC_REGS",							\
    "SI_REGS",							\
    "QI_REGS",							\
    "PAIR_REGS",						\
    "IX_REGS",							\
    "IY_REGS",							\
    "INDEX_REGS",						\
    "WXY_REGS",							\
    "SP_REGS",							\
    "ADDR_REGS",						\
    "GENERAL_REGS",						\
    "CC_REGS",							\
    "ALL_REGS" }

#define REG_CLASS_CONTENTS					\
  { { 0x00000000 }, /* NO_REGS      */				\
    { 0x00000200 }, /* A_REGS       */				\
    { 0x00000007 }, /* HL_REGS      */				\
    { 0x00000038 }, /* DE_REGS      */				\
    { 0x000001c0 }, /* BC_REGS      */				\
    { 0x0000000f }, /* EHL_REGS     */				\
    { 0x000003c0 }, /* ABC_REGS     */				\
    { 0x000003cf }, /* SI_REGS      */				\
    { 0x000002db }, /* QI_REGS      */				\
    { 0x000001ff }, /* PAIR_REGS    */				\
    { 0x00001c00 }, /* IX_REGS      */				\
    { 0x0000e000 }, /* IY_REGS      */				\
    { 0x0000fc00 }, /* INDEX_REGS   */				\
    { 0x0000fdff }, /* WXY_REGS     */				\
    { 0x00070000 }, /* SP_REGS      */				\
    { 0x0000fc07 }, /* ADDR_REGS    */				\
    { 0x01ffffff }, /* GENERAL_REGS */				\
    { 0x02000000 }, /* CC_REGS      */				\
    { 0x03ffffff }  /* ALL_REGS     */				\
  }

#define REGNO_REG_CLASS(REGNO)					\
  ((REGNO) == REG_A ? A_REGS					\
   : (REGNO) <= 2 ? HL_REGS					\
   : (REGNO) >= 3 && (REGNO) <= 5 ? DE_REGS			\
   : (REGNO) >= 6 && (REGNO) <= 8 ? BC_REGS			\
   : (REGNO) >= 10 && (REGNO) <= 12 ? IX_REGS			\
   : (REGNO) >= 13 && (REGNO) <= 15 ? IY_REGS			\
   : (REGNO) >= 16 && (REGNO) <= 18 ? SP_REGS			\
   : (REGNO) == FLAGS_REGNUM ? CC_REGS				\
   : GENERAL_REGS)

#define BASE_REG_CLASS  ADDR_REGS
#define MODE_CODE_BASE_REG_CLASS(MODE, AS, OUTER_CODE, INDEX_CODE) \
  ((OUTER_CODE) == PLUS ? INDEX_REGS : ADDR_REGS)
#define INDEX_REG_CLASS NO_REGS

#define HARD_REGNO_OK_FOR_BASE_P(NUM)				\
  ((NUM) == REG_HL || (NUM) == REG_IX || (NUM) == REG_IY	\
   || (NUM) == FRAME_POINTER_REGNUM || (NUM) == ARG_POINTER_REGNUM)

#ifdef REG_OK_STRICT
#define REGNO_OK_FOR_BASE_P(NUM)				\
  (HARD_REGNO_OK_FOR_BASE_P (NUM)				\
   || ((NUM) >= FIRST_PSEUDO_REGISTER && reg_renumber != NULL	\
       && HARD_REGNO_OK_FOR_BASE_P (reg_renumber[(NUM)])))
#else
#define REGNO_OK_FOR_BASE_P(NUM)				\
  ((NUM) >= FIRST_PSEUDO_REGISTER || HARD_REGNO_OK_FOR_BASE_P (NUM))
#endif

#define REGNO_OK_FOR_INDEX_P(NUM) 0
#define MAX_REGS_PER_ADDRESS 1

/* Stack Layout and Calling Conventions.  */

#define STACK_GROWS_DOWNWARD     1
#define FRAME_GROWS_DOWNWARD     1
#define FIRST_PARM_OFFSET(F)     0
#define ACCUMULATE_OUTGOING_ARGS 0
#define EXIT_IGNORE_STACK        0

#define INCOMING_RETURN_ADDR_RTX \
  gen_rtx_MEM (Pmode, stack_pointer_rtx)

#define RETURN_ADDR_RTX(COUNT, FRAMEADDR)			\
  ((COUNT) == 0							\
   ? gen_rtx_MEM (Pmode, plus_constant (Pmode, arg_pointer_rtx, -3)) \
   : NULL_RTX)

#define ELIMINABLE_REGS						\
  { { ARG_POINTER_REGNUM,   STACK_POINTER_REGNUM },		\
    { ARG_POINTER_REGNUM,   HARD_FRAME_POINTER_REGNUM },	\
    { FRAME_POINTER_REGNUM, STACK_POINTER_REGNUM },		\
    { FRAME_POINTER_REGNUM, HARD_FRAME_POINTER_REGNUM } }

#define INITIAL_ELIMINATION_OFFSET(FROM, TO, OFFSET)		\
  ((OFFSET) = ez80_initial_elimination_offset ((FROM), (TO)))

#define CUMULATIVE_ARGS int
#define INIT_CUMULATIVE_ARGS(CUM, FNTYPE, LIBNAME, INDIRECT, N_NAMED) \
  ((CUM) = 0)

#define FUNCTION_ARG_REGNO_P(N) 0

/* Profiling (unsupported).  */
#define FUNCTION_PROFILER(FILE, LABELNO) (abort (), 0)

/* Assembler & ELF Formatting (overriding elfos.h).  */

#undef  USER_LABEL_PREFIX
#define USER_LABEL_PREFIX "_"

#undef  LOCAL_LABEL_PREFIX
#define LOCAL_LABEL_PREFIX "."

#undef  ASM_COMMENT_START
#define ASM_COMMENT_START ";"

#undef  ASM_APP_ON
#define ASM_APP_ON "#APP\n"

#undef  ASM_APP_OFF
#define ASM_APP_OFF "#NO_APP\n"

#define TEXT_SECTION_ASM_OP "\t.text"
#define DATA_SECTION_ASM_OP "\t.data"

#define GLOBAL_ASM_OP "\t.globl\t"

#undef  ASM_OUTPUT_ALIGN
#define ASM_OUTPUT_ALIGN(STREAM, LOG)				\
  do								\
    {								\
      if ((LOG) != 0)						\
	fprintf ((STREAM), "\t.p2align\t%d\n", (LOG));		\
    }								\
  while (0)

#define ASM_OUTPUT_ADDR_VEC_ELT(FILE, VALUE)			\
  fprintf ((FILE), "\t.dw24\t.L%d\n", (VALUE))

#define NO_FUNCTION_CSE 1

#define DWARF2_ADDR_SIZE 4

#endif /* GCC_EZ80_H */
