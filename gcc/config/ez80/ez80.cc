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
#include "fold-const.h"
#include "gimple-expr.h"
#include "gimplify.h"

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
ez80_bitint_type_info (int n, struct bitint_info *info)
{
  if (n <= 8)
    info->limb_mode = QImode;
  else if (n <= 16)
    info->limb_mode = HImode;
  else if (n <= 24)
    info->limb_mode = PSImode;
  else if (n <= 32)
    info->limb_mode = SImode;
  else if (n <= 64)
    info->limb_mode = DImode;
  else
    info->limb_mode = SImode;

  info->abi_limb_mode = info->limb_mode;
  info->big_endian = false;
  info->extended = false;
  return true;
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
	      || regno == 0 || regno == 1
	      || regno == 3 || regno == 4
	      || regno == 6 || regno == 7);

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
      /* E:HL spans [0,1,2,3]; A:BC spans [6,7,8,9].  */
      return regno == REG_HL || regno == REG_BC;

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
  if ((from == PSImode
       && (to == SImode || to == DImode || to == SFmode || to == DFmode))
      || (to == PSImode
	  && (from == SImode || from == DImode || from == SFmode || from == DFmode)))
    return false;
  if (((from == DImode || from == DFmode) && (to == SImode || to == SFmode))
      || ((to == DImode || to == DFmode) && (from == SImode || from == SFmode)))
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
      int sz = (mode == VOIDmode || mode == BLKmode)
	       ? 4
	       : (int) GET_MODE_SIZE (mode);
      int max_off = 127 - (sz > 1 ? sz - 1 : 0);
      return IN_RANGE (off, -128, max_off);
    }

  if (CONSTANT_ADDRESS_P (x))
    return true;

  return false;
}

/* Calling convention hooks.  */

static bool
ez80_return_in_memory (const_tree type, const_tree fntype ATTRIBUTE_UNUSED)
{
  if (AGGREGATE_TYPE_P (type) || TREE_CODE (type) == COMPLEX_TYPE
      || VECTOR_TYPE_P (type))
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

static tree
ez80_gimplify_va_arg_expr (tree valist, tree type, gimple_seq *pre_p,
			   gimple_seq *post_p ATTRIBUTE_UNUSED)
{
  HOST_WIDE_INT size = int_size_in_bytes (type);
  if (size <= 0)
    return std_gimplify_va_arg_expr (valist, type, pre_p, post_p);

  HOST_WIDE_INT rsize = ((size + 2) / 3) * 3;
  tree addr = create_tmp_var (ptr_type_node, "va_addr");
  gimplify_assign (addr, valist, pre_p);
  tree next = fold_build_pointer_plus_hwi (addr, rsize);
  gimplify_assign (valist, next, pre_p);
  return build_va_arg_indirect_ref (fold_convert (build_pointer_type (type), addr));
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
  if (regno == REG_HL)
    return "push\thl";
  if (regno == REG_DE)
    return "push\tde";
  if (regno == REG_BC)
    return "push\tbc";
  return "push\thl\n\tld\tl, %0\n\tex\t(sp), hl";
}

const char *
ez80_output_add_sp (rtx imm)
{
  static char buf[128];
  HOST_WIDE_INT n = INTVAL (imm);
  if (n == 0)
    return "";
  if (n > 0 && n <= 12)
    {
      buf[0] = '\0';
      for (HOST_WIDE_INT i = 0; i < n; i++)
	strcat (buf, i == 0 ? "inc\tsp" : "\n\tinc\tsp");
      return buf;
    }
  if (n < 0 && n >= -12)
    {
      buf[0] = '\0';
      for (HOST_WIDE_INT i = 0; i < -n; i++)
	strcat (buf, i == 0 ? "dec\tsp" : "\n\tdec\tsp");
      return buf;
    }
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

static bool
ez80_mem_is_hl_p (rtx mem)
{
  rtx addr = XEXP (mem, 0);
  return REG_P (addr) && REGNO (addr) == REG_HL;
}

static bool
ez80_mem_is_indexed_p (rtx mem)
{
  rtx addr = XEXP (mem, 0);
  if (REG_P (addr))
    return REGNO (addr) == REG_IX || REGNO (addr) == REG_IY;
  if (GET_CODE (addr) == PLUS && REG_P (XEXP (addr, 0))
      && CONST_INT_P (XEXP (addr, 1)))
    {
      unsigned int r = REGNO (XEXP (addr, 0));
      return r == REG_IX || r == REG_IY;
    }
  return false;
}

const char *
ez80_output_movsi (rtx *operands)
{
  rtx dst = operands[0];
  rtx src = operands[1];

  if (REG_P (dst) && REG_P (src))
    {
      if (REGNO (dst) == REGNO (src))
	return "";
      if (REGNO (dst) == REG_BC && REGNO (src) == REG_HL)
	return "push\thl\n\tpop\tbc\n\tld\ta, e";
      return "push\tbc\n\tpop\thl\n\tld\te, a";
    }

  if (REG_P (dst) && (CONST_INT_P (src) || CONST_DOUBLE_P (src)))
    {
      unsigned HOST_WIDE_INT val;
      if (CONST_DOUBLE_P (src))
	{
	  long l;
	  REAL_VALUE_TO_TARGET_SINGLE (*CONST_DOUBLE_REAL_VALUE (src), l);
	  val = (unsigned HOST_WIDE_INT) (uint32_t) l;
	}
      else
	val = (unsigned HOST_WIDE_INT) INTVAL (src);
      rtx ops[3];
      ops[0] = dst;
      ops[1] = GEN_INT (val & 0xffffffu);
      ops[2] = GEN_INT ((val >> 24) & 0xffu);
      if (REGNO (dst) == REG_HL)
	output_asm_insn ("ld\thl, %1\n\tld\te, %2", ops);
      else
	output_asm_insn ("ld\tbc, %1\n\tld\ta, %2", ops);
      return "";
    }

  if (REG_P (dst) && MEM_P (src))
    {
      bool is_hl = (REGNO (dst) == REG_HL);
      if (ez80_mem_is_hl_p (src))
	{
	  if (is_hl)
	    return "inc\thl\n\tinc\thl\n\tinc\thl\n\t"
		   "ld\te, (hl)\n\t"
		   "dec\thl\n\tdec\thl\n\tdec\thl\n\t"
		   "ld\thl, (hl)";
	  return "ld\tbc, (hl)\n\t"
		 "inc\thl\n\tinc\thl\n\tinc\thl\n\t"
		 "ld\ta, (hl)\n\t"
		 "dec\thl\n\tdec\thl\n\tdec\thl";
	}
      rtx ops[2];
      ops[0] = adjust_address_nv (src, PSImode, 0);
      ops[1] = adjust_address_nv (src, QImode, 3);
      if (ez80_mem_is_indexed_p (src))
	{
	  if (is_hl)
	    output_asm_insn ("ld\thl, %0\n\tld\te, %1", ops);
	  else
	    output_asm_insn ("ld\tbc, %0\n\tld\ta, %1", ops);
	}
      else
	{
	  if (is_hl)
	    output_asm_insn ("push\taf\n\tld\ta, %1\n\tld\te, a\n\tpop\taf\n\tld\thl, %0", ops);
	  else
	    output_asm_insn ("ld\tbc, %0\n\tld\ta, %1", ops);
	}
      return "";
    }

  if (MEM_P (dst) && REG_P (src))
    {
      bool is_hl = (REGNO (src) == REG_HL);
      if (ez80_mem_is_hl_p (dst))
	{
	  if (is_hl)
	    return "ld\t(hl), hl\n\t"
		   "inc\thl\n\tinc\thl\n\tinc\thl\n\t"
		   "ld\t(hl), e\n\t"
		   "dec\thl\n\tdec\thl\n\tdec\thl";
	  return "ld\t(hl), bc\n\t"
		 "inc\thl\n\tinc\thl\n\tinc\thl\n\t"
		 "ld\t(hl), a\n\t"
		 "dec\thl\n\tdec\thl\n\tdec\thl";
	}
      rtx ops[2];
      ops[0] = adjust_address_nv (dst, PSImode, 0);
      ops[1] = adjust_address_nv (dst, QImode, 3);
      if (ez80_mem_is_indexed_p (dst))
	{
	  if (is_hl)
	    output_asm_insn ("ld\t%0, hl\n\tld\t%1, e", ops);
	  else
	    output_asm_insn ("ld\t%0, bc\n\tld\t%1, a", ops);
	}
      else
	{
	  if (is_hl)
	    output_asm_insn ("ld\t%0, hl\n\tpush\taf\n\tld\ta, e\n\tld\t%1, a\n\tpop\taf", ops);
	  else
	    output_asm_insn ("ld\t%0, bc\n\tld\t%1, a", ops);
	}
      return "";
    }

  gcc_unreachable ();
}

const char *
ez80_output_movdi (rtx *operands)
{
  rtx dst = operands[0];
  rtx src = operands[1];

  if (REG_P (dst) && REG_P (src))
    return "";

  if (REG_P (dst) && (CONST_INT_P (src) || CONST_DOUBLE_P (src)))
    {
      unsigned HOST_WIDE_INT val;
      if (CONST_DOUBLE_P (src))
	{
	  long l[2];
	  REAL_VALUE_TO_TARGET_DOUBLE (*CONST_DOUBLE_REAL_VALUE (src), l);
	  val = ((unsigned HOST_WIDE_INT) (uint32_t) l[0])
		| (((unsigned HOST_WIDE_INT) (uint32_t) l[1]) << 32);
	}
      else
	val = (unsigned HOST_WIDE_INT) INTVAL (src);
      rtx ops[3];
      ops[0] = GEN_INT (val & 0xffffffu);
      ops[1] = GEN_INT ((val >> 24) & 0xffffffu);
      ops[2] = GEN_INT ((val >> 48) & 0xffffu);
      output_asm_insn ("ld\thl, %0\n\tld\tde, %1\n\tld\tbc, %2", ops);
      return "";
    }

  if (REG_P (dst) && MEM_P (src))
    {
      if (ez80_mem_is_hl_p (src))
	return "push\tiy\n\tpush\thl\n\tpop\tiy\n\t"
	       "ld\thl, (iy+0)\n\tld\tde, (iy+3)\n\tld\tc, (iy+6)\n\tld\tb, (iy+7)\n\t"
	       "pop\tiy";
      rtx ops[3];
      ops[0] = adjust_address_nv (src, PSImode, 0);
      ops[1] = adjust_address_nv (src, PSImode, 3);
      ops[2] = adjust_address_nv (src, HImode, 6);
      output_asm_insn ("ld\thl, %0\n\tld\tde, %1", ops);
      return ez80_output_movhi (gen_rtx_REG (HImode, REG_BC), ops[2]);
    }

  if (MEM_P (dst) && REG_P (src))
    {
      if (ez80_mem_is_hl_p (dst))
	return "push\tiy\n\tpush\thl\n\tpop\tiy\n\t"
	       "ld\t(iy+0), hl\n\tld\t(iy+3), de\n\tld\t(iy+6), c\n\tld\t(iy+7), b\n\t"
	       "pop\tiy";
      rtx ops[3];
      ops[0] = adjust_address_nv (dst, PSImode, 0);
      ops[1] = adjust_address_nv (dst, PSImode, 3);
      ops[2] = adjust_address_nv (dst, HImode, 6);
      output_asm_insn ("ld\t%0, hl\n\tld\t%1, de", ops);
      return ez80_output_movhi (ops[2], gen_rtx_REG (HImode, REG_BC));
    }

  gcc_unreachable ();
}

const char *
ez80_output_movhi (rtx dst, rtx src)
{
  if (REG_P (dst) && MEM_P (src))
    {
      unsigned int regno = REGNO (dst);
      if (ez80_mem_is_hl_p (src))
	{
	  if (regno == REG_DE)
	    return "ld\te, (hl)\n\tinc\thl\n\tld\td, (hl)\n\tdec\thl";
	  if (regno == REG_BC)
	    return "ld\tc, (hl)\n\tinc\thl\n\tld\tb, (hl)\n\tdec\thl";
	  if (regno == REG_HL)
	    return "push\tde\n\tld\te, (hl)\n\tinc\thl\n\tld\td, (hl)\n\tex\tde, hl\n\tpop\tde";
	  if (regno == REG_IX)
	    return "push\tde\n\tld\te, (hl)\n\tinc\thl\n\tld\td, (hl)\n\tdec\thl\n\tpush\tde\n\tpop\tix\n\tpop\tde";
	  if (regno == REG_IY)
	    return "push\tde\n\tld\te, (hl)\n\tinc\thl\n\tld\td, (hl)\n\tdec\thl\n\tpush\tde\n\tpop\tiy\n\tpop\tde";
	  gcc_unreachable ();
	}

      rtx ops[2];
      ops[0] = adjust_address_nv (src, QImode, 0);
      ops[1] = adjust_address_nv (src, QImode, 1);

      if (CONSTANT_ADDRESS_P (XEXP (src, 0)))
	{
	  if (regno == REG_HL)
	    output_asm_insn ("push\taf\n\tld\ta, %0\n\tld\tl, a\n\tld\ta, %1\n\tld\th, a\n\tpop\taf", ops);
	  else if (regno == REG_DE)
	    output_asm_insn ("push\taf\n\tld\ta, %0\n\tld\te, a\n\tld\ta, %1\n\tld\td, a\n\tpop\taf", ops);
	  else if (regno == REG_BC)
	    output_asm_insn ("push\taf\n\tld\ta, %0\n\tld\tc, a\n\tld\ta, %1\n\tld\tb, a\n\tpop\taf", ops);
	  else if (regno == REG_IX)
	    output_asm_insn ("push\taf\n\tpush\thl\n\tld\ta, %0\n\tld\tl, a\n\tld\ta, %1\n\tld\th, a\n\tex\t(sp), hl\n\tpop\tix\n\tpop\taf", ops);
	  else if (regno == REG_IY)
	    output_asm_insn ("push\taf\n\tpush\thl\n\tld\ta, %0\n\tld\tl, a\n\tld\ta, %1\n\tld\th, a\n\tex\t(sp), hl\n\tpop\tiy\n\tpop\taf", ops);
	  else
	    gcc_unreachable ();
	  return "";
	}

      /* (IX+d) or (IY+d) */
      if (regno == REG_HL)
	output_asm_insn ("ld\tl, %0\n\tld\th, %1", ops);
      else if (regno == REG_DE)
	output_asm_insn ("ld\te, %0\n\tld\td, %1", ops);
      else if (regno == REG_BC)
	output_asm_insn ("ld\tc, %0\n\tld\tb, %1", ops);
      else if (regno == REG_IX)
	output_asm_insn ("push\thl\n\tld\tl, %0\n\tld\th, %1\n\tex\t(sp), hl\n\tpop\tix", ops);
      else if (regno == REG_IY)
	output_asm_insn ("push\thl\n\tld\tl, %0\n\tld\th, %1\n\tex\t(sp), hl\n\tpop\tiy", ops);
      else
	gcc_unreachable ();
      return "";
    }

  if (MEM_P (dst) && REG_P (src))
    {
      unsigned int regno = REGNO (src);
      if (ez80_mem_is_hl_p (dst))
	{
	  if (regno == REG_DE)
	    return "ld\t(hl), e\n\tinc\thl\n\tld\t(hl), d\n\tdec\thl";
	  if (regno == REG_BC)
	    return "ld\t(hl), c\n\tinc\thl\n\tld\t(hl), b\n\tdec\thl";
	  if (regno == REG_HL)
	    return "push\tde\n\tpush\thl\n\tpop\tde\n\tld\t(hl), e\n\tinc\thl\n\tld\t(hl), d\n\tdec\thl\n\tpop\tde";
	  if (regno == REG_IX)
	    return "push\tde\n\tpush\tix\n\tpop\tde\n\tld\t(hl), e\n\tinc\thl\n\tld\t(hl), d\n\tdec\thl\n\tpop\tde";
	  if (regno == REG_IY)
	    return "push\tde\n\tpush\tiy\n\tpop\tde\n\tld\t(hl), e\n\tinc\thl\n\tld\t(hl), d\n\tdec\thl\n\tpop\tde";
	  gcc_unreachable ();
	}

      rtx ops[2];
      ops[0] = adjust_address_nv (dst, QImode, 0);
      ops[1] = adjust_address_nv (dst, QImode, 1);

      if (CONSTANT_ADDRESS_P (XEXP (dst, 0)))
	{
	  if (regno == REG_HL)
	    output_asm_insn ("push\taf\n\tld\ta, l\n\tld\t%0, a\n\tld\ta, h\n\tld\t%1, a\n\tpop\taf", ops);
	  else if (regno == REG_DE)
	    output_asm_insn ("push\taf\n\tld\ta, e\n\tld\t%0, a\n\tld\ta, d\n\tld\t%1, a\n\tpop\taf", ops);
	  else if (regno == REG_BC)
	    output_asm_insn ("push\taf\n\tld\ta, c\n\tld\t%0, a\n\tld\ta, b\n\tld\t%1, a\n\tpop\taf", ops);
	  else if (regno == REG_IX)
	    output_asm_insn ("push\taf\n\tpush\tix\n\tex\t(sp), hl\n\tld\ta, l\n\tld\t%0, a\n\tld\ta, h\n\tld\t%1, a\n\tpop\thl\n\tpop\taf", ops);
	  else if (regno == REG_IY)
	    output_asm_insn ("push\taf\n\tpush\tiy\n\tex\t(sp), hl\n\tld\ta, l\n\tld\t%0, a\n\tld\ta, h\n\tld\t%1, a\n\tpop\thl\n\tpop\taf", ops);
	  else
	    gcc_unreachable ();
	  return "";
	}

      /* (IX+d) or (IY+d) */
      if (regno == REG_HL)
	output_asm_insn ("ld\t%0, l\n\tld\t%1, h", ops);
      else if (regno == REG_DE)
	output_asm_insn ("ld\t%0, e\n\tld\t%1, d", ops);
      else if (regno == REG_BC)
	output_asm_insn ("ld\t%0, c\n\tld\t%1, b", ops);
      else if (regno == REG_IX)
	output_asm_insn ("push\tix\n\tex\t(sp), hl\n\tld\t%0, l\n\tld\t%1, h\n\tpop\thl", ops);
      else if (regno == REG_IY)
	output_asm_insn ("push\tiy\n\tex\t(sp), hl\n\tld\t%0, l\n\tld\t%1, h\n\tpop\thl", ops);
      else
	gcc_unreachable ();
      return "";
    }

  gcc_unreachable ();
}

const char *
ez80_output_push_si (rtx op)
{
  if (REG_P (op))
    {
      if (REGNO (op) == REG_HL)
	return "push\tde\n\tpush\thl";
      return "push\thl\n\tld\tl, a\n\tex\t(sp), hl\n\tpush\tbc";
    }
  unsigned HOST_WIDE_INT val;
  if (CONST_DOUBLE_P (op))
    {
      long l;
      REAL_VALUE_TO_TARGET_SINGLE (*CONST_DOUBLE_REAL_VALUE (op), l);
      val = (unsigned HOST_WIDE_INT) (uint32_t) l;
    }
  else
    val = (unsigned HOST_WIDE_INT) INTVAL (op);
  rtx ops[2];
  ops[0] = GEN_INT ((val >> 24) & 0xffu);
  ops[1] = GEN_INT (val & 0xffffffu);
  output_asm_insn ("push\thl\n\tld\thl, %0\n\tex\t(sp), hl\n\t"
		   "push\thl\n\tld\thl, %1\n\tex\t(sp), hl", ops);
  return "";
}

const char *
ez80_output_push_di (rtx op)
{
  if (REG_P (op))
    return "push\tbc\n\tpush\tde\n\tpush\thl";
  unsigned HOST_WIDE_INT val;
  if (CONST_DOUBLE_P (op))
    {
      long l[2];
      REAL_VALUE_TO_TARGET_DOUBLE (*CONST_DOUBLE_REAL_VALUE (op), l);
      val = ((unsigned HOST_WIDE_INT) (uint32_t) l[0])
	    | (((unsigned HOST_WIDE_INT) (uint32_t) l[1]) << 32);
    }
  else
    val = (unsigned HOST_WIDE_INT) INTVAL (op);
  rtx ops[3];
  ops[0] = GEN_INT ((val >> 48) & 0xffffu);
  ops[1] = GEN_INT ((val >> 24) & 0xffffffu);
  ops[2] = GEN_INT (val & 0xffffffu);
  output_asm_insn ("push\thl\n\tld\thl, %0\n\tex\t(sp), hl\n\t"
		   "push\thl\n\tld\thl, %1\n\tex\t(sp), hl\n\t"
		   "push\thl\n\tld\thl, %2\n\tex\t(sp), hl", ops);
  return "";
}

const char *
ez80_output_si_bitwise (const char *op_mnemonic)
{
  static char buf[320];
  snprintf (buf, sizeof (buf),
	    "ld\td, a\n\t"
	    "push\thl\n\t"
	    "push\tbc\n\t"
	    "ld\tiy, 0\n\t"
	    "add\tiy, sp\n\t"
	    "ld\ta, (iy+3)\n\t%s\ta, (iy+0)\n\tld\t(iy+3), a\n\t"
	    "ld\ta, (iy+4)\n\t%s\ta, (iy+1)\n\tld\t(iy+4), a\n\t"
	    "ld\ta, (iy+5)\n\t%s\ta, (iy+2)\n\tld\t(iy+5), a\n\t"
	    "pop\tbc\n\t"
	    "pop\thl\n\t"
	    "ld\ta, e\n\t%s\ta, d\n\tld\te, a\n\t"
	    "ld\ta, d",
	    op_mnemonic, op_mnemonic, op_mnemonic, op_mnemonic);
  return buf;
}

const char *
ez80_output_addpsi_xy_imm (rtx *operands)
{
  unsigned int dst = REGNO (operands[0]);
  if (dst == REG_HL)
    return "push\tde\n\tld\tde, %2\n\tlea\thl, %1+0\n\tadd\thl, de\n\tpop\tde";
  if (dst == REG_DE)
    return "push\thl\n\tld\thl, %2\n\tlea\tde, %1+0\n\tadd\thl, de\n\tex\tde, hl\n\tpop\thl";
  if (dst == REG_BC)
    return "push\thl\n\tpush\tde\n\tld\thl, %2\n\tlea\tde, %1+0\n\tadd\thl, de\n\tpush\thl\n\tpop\tbc\n\tpop\tde\n\tpop\thl";
  if (dst == REG_IY)
    return "push\tde\n\tld\tiy, %2\n\tlea\tde, %1+0\n\tadd\tiy, de\n\tpop\tde";
  if (dst == REG_IX)
    return "push\tde\n\tld\tix, %2\n\tlea\tde, %1+0\n\tadd\tix, de\n\tpop\tde";
  gcc_unreachable ();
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

#undef  TARGET_C_BITINT_TYPE_INFO
#define TARGET_C_BITINT_TYPE_INFO ez80_bitint_type_info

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

#undef  TARGET_GIMPLIFY_VA_ARG_EXPR
#define TARGET_GIMPLIFY_VA_ARG_EXPR ez80_gimplify_va_arg_expr

#undef  TARGET_FRAME_POINTER_REQUIRED
#define TARGET_FRAME_POINTER_REQUIRED ez80_frame_pointer_required

#undef  TARGET_CAN_ELIMINATE
#define TARGET_CAN_ELIMINATE ez80_can_eliminate

struct gcc_target targetm = TARGET_INITIALIZER;

#include "gt-ez80.h"
