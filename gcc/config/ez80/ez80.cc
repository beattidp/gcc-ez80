/* Target code for the eZ80 (ADL 24-bit) GCC backend.
   Copyright (C) 2026 Free Software Foundation, Inc.

   This file is part of GCC.

   GCC is free software; you can redistribute it and/or modify it under
   the terms of the GNU General Public License as published by the Free
   Software Foundation; either version 3, or (at your option) any later
   version.  */

#define IN_TARGET_CODE 1

#include "config.h"
#include "system.h"
#include "coretypes.h"
#include "backend.h"
#include "target.h"
#include "rtl.h"
#include "tree.h"
#include "stringpool.h"
#include "attribs.h"
#include "df.h"
#include "memmodel.h"
#include "tm_p.h"
#include "regs.h"
#include "emit-rtl.h"
#include "diagnostic-core.h"
#include "output.h"
#include "stor-layout.h"
#include "varasm.h"
#include "calls.h"
#include "expr.h"
#include "builtins.h"
#include "opts.h"

/* This file should be included last.  */
#include "target-def.h"

/* Per-function machine state.  */

struct GTY(()) machine_function
{
  HOST_WIDE_INT frame_size;
};

static struct machine_function *
ez80_init_machine_status (void)
{
  return ggc_cleared_alloc<machine_function> ();
}

/* Option handling.  */

static void
ez80_option_override (void)
{
  init_machine_status = ez80_init_machine_status;

  if (TARGET_Z80_MODE)
    sorry ("16-bit Z80 mode (%<-mz80%>) is deferred to Phase 6");

  /* Omit IX frame pointer on stackless leaf functions when optimizing.  */
  if (!OPTION_SET_P (flag_omit_frame_pointer) && optimize > 0)
    flag_omit_frame_pointer = 1;
}

/* Mode & register legality hooks.  */

static bool
ez80_scalar_mode_supported_p (scalar_mode mode)
{
  if (mode == PSImode)
    return true;
  return default_scalar_mode_supported_p (mode);
}

static bool
ez80_valid_pointer_mode (scalar_int_mode mode)
{
  return mode == PSImode;
}

static unsigned int
ez80_hard_regno_nregs (unsigned int regno, machine_mode mode)
{
  if (regno == FLAGS_REGNUM)
    return 1;
  return GET_MODE_SIZE (mode);
}

static bool
ez80_hard_regno_mode_ok (unsigned int regno, machine_mode mode)
{
  if (GET_MODE_CLASS (mode) == MODE_CC)
    return regno == FLAGS_REGNUM;

  if (regno == FLAGS_REGNUM)
    return false;

  switch (mode)
    {
    case E_QImode:
      return (regno == REG_A
	      || regno == 1 || regno == 2
	      || regno == 4 || regno == 5
	      || regno == 7 || regno == 8);

    case E_HImode:
    case E_PSImode:
      return (regno == REG_HL
	      || regno == REG_DE
	      || regno == REG_BC
	      || regno == REG_IX
	      || regno == REG_IY
	      || regno == REG_SP
	      || regno == FRAME_POINTER_REGNUM
	      || regno == ARG_POINTER_REGNUM);

    case E_SImode:
    case E_SFmode:
      /* E:HL spans [1,2,3,4]; C:DE spans [4,5,6,7].  */
      return regno == REG_HL || regno == REG_DE;

    case E_DImode:
    case E_DFmode:
      return regno == REG_HL;

    default:
      return false;
    }
}

static bool
ez80_modes_tieable_p (machine_mode mode1, machine_mode mode2)
{
  if (mode1 == mode2)
    return true;
  if ((mode1 == HImode && mode2 == PSImode)
      || (mode1 == PSImode && mode2 == HImode))
    return true;
  return false;
}

static bool
ez80_can_change_mode_class (machine_mode from, machine_mode to,
			    reg_class_t rclass)
{
  if (from == to)
    return true;
  if ((from == QImode || to == QImode)
      && reg_classes_intersect_p (rclass, INDEX_REGS))
    return false;
  return true;
}

/* Assembler output hooks.  */

static const char *
ez80_cpu_asm_name (void)
{
  switch (ez80_cpu_option)
    {
    case EZ80_CPU_F91: return "eZ80F91";
    case EZ80_CPU_F92: return "eZ80F92";
    case EZ80_CPU_F93: return "eZ80F93";
    case EZ80_CPU_L92: return "eZ80L92";
    case EZ80_CPU_190: return "eZ80190";
    default:           return "eZ80F91";
    }
}

static void
ez80_asm_file_start (void)
{
  default_file_start ();
  fputs ("\t.gas\n", asm_out_file);
  fprintf (asm_out_file, "\t.cpu\t%s\n", ez80_cpu_asm_name ());
  fprintf (asm_out_file, "\t.assume\tadl=%d\n", TARGET_Z80_MODE ? 0 : 1);
}

static bool
ez80_assemble_integer (rtx x, unsigned int size, int aligned_p)
{
  if (size == 3)
    {
      fputs ("\t.dw24\t", asm_out_file);
      output_addr_const (asm_out_file, x);
      fputc ('\n', asm_out_file);
      return true;
    }
  return default_assemble_integer (x, size, aligned_p);
}

static const char *
ez80_pair_reg_name (unsigned int regno)
{
  switch (regno)
    {
    case REG_HL: return "hl";
    case REG_DE: return "de";
    case REG_BC: return "bc";
    case REG_IX: return "ix";
    case REG_IY: return "iy";
    case REG_SP: return "sp";
    default:     gcc_unreachable ();
    }
}

static void
ez80_print_operand_address (FILE *file, machine_mode, rtx x)
{
  fputc ('(', file);
  switch (GET_CODE (x))
    {
    case REG:
      if (REGNO (x) == REG_IX || REGNO (x) == REG_IY)
	fprintf (file, "%s+0", ez80_pair_reg_name (REGNO (x)));
      else
	fputs (ez80_pair_reg_name (REGNO (x)), file);
      break;

    case PLUS:
      if (REG_P (XEXP (x, 0)) && CONST_INT_P (XEXP (x, 1)))
	{
	  HOST_WIDE_INT off = INTVAL (XEXP (x, 1));
	  fputs (ez80_pair_reg_name (REGNO (XEXP (x, 0))), file);
	  if (off >= 0)
	    fprintf (file, "+%ld", (long) off);
	  else
	    fprintf (file, "%ld", (long) off);
	}
      else
	output_addr_const (file, x);
      break;

    default:
      output_addr_const (file, x);
      break;
    }
  fputc (')', file);
}

static void
ez80_print_operand (FILE *file, rtx x, int code)
{
  if (code == 'P')
    {
      output_addr_const (file, x);
      return;
    }

  if (code != 0)
    {
      output_operand_lossage ("invalid operand modifier '%c'", code);
      return;
    }

  switch (GET_CODE (x))
    {
    case REG:
      if (GET_MODE (x) == QImode)
	fputs (reg_names[REGNO (x)], file);
      else
	fputs (ez80_pair_reg_name (REGNO (x)), file);
      break;

    case MEM:
      output_address (GET_MODE (x), XEXP (x, 0));
      break;

    case CONST_INT:
      fprintf (file, "%ld", (long) INTVAL (x));
      break;

    default:
      output_addr_const (file, x);
      break;
    }
}

/* Addressing mode validation.  */

static bool
ez80_reg_ok_for_base_p (rtx r, bool strict)
{
  unsigned int regno = REGNO (r);
  if (strict)
    return (HARD_REGNO_OK_FOR_BASE_P (regno)
	    || (regno >= FIRST_PSEUDO_REGISTER && reg_renumber != NULL
		&& HARD_REGNO_OK_FOR_BASE_P (reg_renumber[regno])));
  return regno >= FIRST_PSEUDO_REGISTER || HARD_REGNO_OK_FOR_BASE_P (regno);
}

static bool
ez80_reg_ok_for_disp_p (rtx r, bool strict)
{
  unsigned int regno = REGNO (r);
  if (strict)
    {
      if (regno >= FIRST_PSEUDO_REGISTER && reg_renumber != NULL)
	regno = reg_renumber[regno];
      return regno == REG_IX || regno == REG_IY;
    }
  return (regno >= FIRST_PSEUDO_REGISTER
	  || regno == REG_IX
	  || regno == REG_IY
	  || regno == FRAME_POINTER_REGNUM
	  || regno == ARG_POINTER_REGNUM);
}

static bool
ez80_addr_space_legitimate_address_p (machine_mode mode ATTRIBUTE_UNUSED,
				      rtx x, bool strict,
				      addr_space_t as ATTRIBUTE_UNUSED,
				      code_helper = ERROR_MARK)
{
  if (REG_P (x))
    return ez80_reg_ok_for_base_p (x, strict);

  if (GET_CODE (x) == PLUS
      && REG_P (XEXP (x, 0))
      && CONST_INT_P (XEXP (x, 1))
      && ez80_reg_ok_for_disp_p (XEXP (x, 0), strict))
    {
      HOST_WIDE_INT off = INTVAL (XEXP (x, 1));
      return IN_RANGE (off, -128, 125);
    }

  if (CONSTANT_ADDRESS_P (x))
    return true;

  return false;
}

/* Calling convention hooks.  */

static bool
ez80_return_in_memory (const_tree type, const_tree fntype ATTRIBUTE_UNUSED)
{
  if (AGGREGATE_TYPE_P (type))
    return true;
  HOST_WIDE_INT size = int_size_in_bytes (type);
  return size == -1 || size > 4;
}

static rtx
ez80_function_value (const_tree valtype,
		     const_tree fn_decl_or_type ATTRIBUTE_UNUSED,
		     bool outgoing ATTRIBUTE_UNUSED)
{
  machine_mode mode = TYPE_MODE (valtype);
  if (mode == QImode)
    return gen_rtx_REG (QImode, REG_A);
  return gen_rtx_REG (mode, REG_HL);
}

static rtx
ez80_libcall_value (machine_mode mode, const_rtx fun ATTRIBUTE_UNUSED)
{
  if (mode == QImode)
    return gen_rtx_REG (QImode, REG_A);
  return gen_rtx_REG (mode, REG_HL);
}

static bool
ez80_function_value_regno_p (const unsigned int regno)
{
  return regno == REG_A || regno == REG_HL;
}

static rtx
ez80_function_arg (cumulative_args_t, const function_arg_info &)
{
  /* All arguments are passed on the stack (ZDS II / CE Toolchain ABI).  */
  return NULL_RTX;
}

static void
ez80_function_arg_advance (cumulative_args_t, const function_arg_info &)
{
}

/* Frame pointer, elimination, prologue & epilogue.  */

static bool
ez80_frame_pointer_required (void)
{
  if (!leaf_function_p ())
    return true;
  if (get_frame_size () > 0)
    return true;
  if (crtl->args.size > 0 || DECL_ARGUMENTS (cfun->decl) != NULL_TREE)
    return true;
  if (cfun->stdarg || cfun->calls_alloca)
    return true;
  return false;
}

static bool
ez80_can_eliminate (const int from ATTRIBUTE_UNUSED, const int to)
{
  if (to == HARD_FRAME_POINTER_REGNUM)
    return true;
  if (to == STACK_POINTER_REGNUM)
    return !frame_pointer_needed;
  return false;
}

poly_int64
ez80_push_rounding (poly_int64 npushed)
{
  HOST_WIDE_INT n = npushed.to_constant ();
  return ((n + 2) / 3) * 3;
}

HOST_WIDE_INT
ez80_initial_elimination_offset (int from, int to)
{
  if (from == ARG_POINTER_REGNUM && to == HARD_FRAME_POINTER_REGNUM)
    return 6; /* saved IX (3) + 24-bit return PC (3) */
  if (from == FRAME_POINTER_REGNUM && to == HARD_FRAME_POINTER_REGNUM)
    return 0;
  if (from == ARG_POINTER_REGNUM && to == STACK_POINTER_REGNUM)
    return 3; /* 24-bit return PC (3) */
  if (from == FRAME_POINTER_REGNUM && to == STACK_POINTER_REGNUM)
    return 0;
  gcc_unreachable ();
}

bool
ez80_can_use_return_insn_p (void)
{
  return reload_completed && !frame_pointer_needed;
}

void
ez80_expand_prologue (void)
{
  HOST_WIDE_INT size = get_frame_size ();
  cfun->machine->frame_size = size;

  if (!frame_pointer_needed)
    return;

  emit_insn (gen_ez80_push_ix ());
  emit_insn (gen_ez80_set_ix_sp ());

  if (size > 0)
    emit_insn (gen_ez80_alloc_frame (GEN_INT (size)));
}

void
ez80_expand_epilogue (void)
{
  HOST_WIDE_INT size = cfun->machine->frame_size;

  if (frame_pointer_needed)
    {
      if (size > 0 || cfun->calls_alloca)
	emit_insn (gen_ez80_restore_sp_ix ());
      emit_insn (gen_ez80_pop_ix ());
    }

  emit_jump_insn (gen_ez80_return_internal ());
}

const char *
ez80_output_push_qi (rtx op)
{
  unsigned int regno = REGNO (op);
  if (regno == 1)
    return "push\thl";
  if (regno == 4)
    return "push\tde";
  if (regno == 7)
    return "push\tbc";
  return "push\thl\n\tld\tl, %0\n\tex\t(sp), hl";
}

const char *
ez80_output_add_sp (rtx imm)
{
  HOST_WIDE_INT n = INTVAL (imm);
  if (n == 0)
    return "";
  if (n == 3)
    return "pop\tbc";
  if (n == 6)
    return "pop\tbc\n\tpop\tbc";
  if (n == 9)
    return "pop\tbc\n\tpop\tbc\n\tpop\tbc";
  return "ld\tiy, %2\n\tadd\tiy, sp\n\tld\tsp, iy";
}

const char *
ez80_output_psi_bitwise (const char *op_mnemonic)
{
  static char buf[256];
  snprintf (buf, sizeof (buf),
	    "push\thl\n\t"
	    "push\tde\n\t"
	    "ld\tiy, 0\n\t"
	    "add\tiy, sp\n\t"
	    "ld\ta, (iy+3)\n\t%s\ta, (iy+0)\n\tld\t(iy+3), a\n\t"
	    "ld\ta, (iy+4)\n\t%s\ta, (iy+1)\n\tld\t(iy+4), a\n\t"
	    "ld\ta, (iy+5)\n\t%s\ta, (iy+2)\n\tld\t(iy+5), a\n\t"
	    "pop\tde\n\t"
	    "pop\thl",
	    op_mnemonic, op_mnemonic, op_mnemonic);
  return buf;
}

const char *
ez80_output_cbranch (enum rtx_code code, rtx label ATTRIBUTE_UNUSED)
{
  switch (code)
    {
    case EQ:  return "jp\tz, %l1";
    case NE:  return "jp\tnz, %l1";
    case LTU: return "jp\tc, %l1";
    case GEU: return "jp\tnc, %l1";
    case LEU: return "jp\tz, %l1\n\tjp\tc, %l1";
    case GTU: return "jr\tz, .Lsb_end_%=\n\tjp\tnc, %l1\n.Lsb_end_%=:";
    case LT:
      return "jp\tpe, .Lsb_ovf_%=\n\tjp\tm, %l1\n\tjr\t.Lsb_end_%=\n"
	     ".Lsb_ovf_%=:\n\tjp\tp, %l1\n"
	     ".Lsb_end_%=:";
    case GE:
      return "jp\tpe, .Lsb_ovf_%=\n\tjp\tp, %l1\n\tjr\t.Lsb_end_%=\n"
	     ".Lsb_ovf_%=:\n\tjp\tm, %l1\n"
	     ".Lsb_end_%=:";
    case LE:
      return "jp\tz, %l1\n\t"
	     "jp\tpe, .Lsb_ovf_%=\n\tjp\tm, %l1\n\tjr\t.Lsb_end_%=\n"
	     ".Lsb_ovf_%=:\n\tjp\tp, %l1\n"
	     ".Lsb_end_%=:";
    case GT:
      return "jr\tz, .Lsb_end_%=\n\t"
	     "jp\tpe, .Lsb_ovf_%=\n\tjp\tp, %l1\n\tjr\t.Lsb_end_%=\n"
	     ".Lsb_ovf_%=:\n\tjp\tm, %l1\n"
	     ".Lsb_end_%=:";
    default:
      gcc_unreachable ();
    }
}

/* Target hook table.  */

#undef  TARGET_OPTION_OVERRIDE
#define TARGET_OPTION_OVERRIDE ez80_option_override

#undef  TARGET_SCALAR_MODE_SUPPORTED_P
#define TARGET_SCALAR_MODE_SUPPORTED_P ez80_scalar_mode_supported_p

#undef  TARGET_VALID_POINTER_MODE
#define TARGET_VALID_POINTER_MODE ez80_valid_pointer_mode

#undef  TARGET_HARD_REGNO_NREGS
#define TARGET_HARD_REGNO_NREGS ez80_hard_regno_nregs

#undef  TARGET_HARD_REGNO_MODE_OK
#define TARGET_HARD_REGNO_MODE_OK ez80_hard_regno_mode_ok

#undef  TARGET_MODES_TIEABLE_P
#define TARGET_MODES_TIEABLE_P ez80_modes_tieable_p

#undef  TARGET_CAN_CHANGE_MODE_CLASS
#define TARGET_CAN_CHANGE_MODE_CLASS ez80_can_change_mode_class

#undef  TARGET_ASM_FILE_START
#define TARGET_ASM_FILE_START ez80_asm_file_start

#undef  TARGET_ASM_INTEGER
#define TARGET_ASM_INTEGER ez80_assemble_integer

#undef  TARGET_PRINT_OPERAND
#define TARGET_PRINT_OPERAND ez80_print_operand

#undef  TARGET_PRINT_OPERAND_ADDRESS
#define TARGET_PRINT_OPERAND_ADDRESS ez80_print_operand_address

#undef  TARGET_ADDR_SPACE_LEGITIMATE_ADDRESS_P
#define TARGET_ADDR_SPACE_LEGITIMATE_ADDRESS_P \
  ez80_addr_space_legitimate_address_p

#undef  TARGET_RETURN_IN_MEMORY
#define TARGET_RETURN_IN_MEMORY ez80_return_in_memory

#undef  TARGET_FUNCTION_VALUE
#define TARGET_FUNCTION_VALUE ez80_function_value

#undef  TARGET_LIBCALL_VALUE
#define TARGET_LIBCALL_VALUE ez80_libcall_value

#undef  TARGET_FUNCTION_VALUE_REGNO_P
#define TARGET_FUNCTION_VALUE_REGNO_P ez80_function_value_regno_p

#undef  TARGET_FUNCTION_ARG
#define TARGET_FUNCTION_ARG ez80_function_arg

#undef  TARGET_FUNCTION_ARG_ADVANCE
#define TARGET_FUNCTION_ARG_ADVANCE ez80_function_arg_advance

#undef  TARGET_FRAME_POINTER_REQUIRED
#define TARGET_FRAME_POINTER_REQUIRED ez80_frame_pointer_required

#undef  TARGET_CAN_ELIMINATE
#define TARGET_CAN_ELIMINATE ez80_can_eliminate

struct gcc_target targetm = TARGET_INITIALIZER;

#include "gt-ez80.h"
