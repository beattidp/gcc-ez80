/* Function prototypes for the eZ80 backend.
   Copyright (C) 2026 Free Software Foundation, Inc.  */

#ifndef GCC_EZ80_PROTOS_H
#define GCC_EZ80_PROTOS_H

extern void ez80_expand_prologue (void);
extern void ez80_expand_epilogue (void);
extern bool ez80_can_use_return_insn_p (void);
extern HOST_WIDE_INT ez80_initial_elimination_offset (int from, int to);
extern poly_int64 ez80_push_rounding (poly_int64 npushed);
extern const char *ez80_output_cbranch (enum rtx_code code, rtx label);
extern const char *ez80_output_push_qi (rtx op);
extern const char *ez80_output_add_sp (rtx imm);
extern const char *ez80_output_psi_bitwise (const char *op_mnemonic);
extern const char *ez80_output_movhi (rtx dst, rtx src);
extern const char *ez80_output_movsi (rtx *operands);
extern const char *ez80_output_movdi (rtx *operands);
extern const char *ez80_output_push_si (rtx op);
extern const char *ez80_output_push_di (rtx op);
extern const char *ez80_output_si_bitwise (const char *op_mnemonic);
extern const char *ez80_output_addpsi_xy_imm (rtx *operands);

#endif /* GCC_EZ80_PROTOS_H */
