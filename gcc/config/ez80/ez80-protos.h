/* Function prototypes for the eZ80 backend.
   Copyright (C) 2026 Free Software Foundation, Inc.  */

#ifndef GCC_EZ80_PROTOS_H
#define GCC_EZ80_PROTOS_H

extern void ez80_expand_prologue (void);
extern void ez80_expand_epilogue (void);
extern bool ez80_can_use_return_insn_p (void);
extern HOST_WIDE_INT ez80_initial_elimination_offset (int from, int to);
extern poly_int64 ez80_push_rounding (poly_int64 npushed);

#endif /* GCC_EZ80_PROTOS_H */
