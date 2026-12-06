;; Constraint definitions for the eZ80 backend.
;; Copyright (C) 2026 Free Software Foundation, Inc.

;; Register constraints

(define_register_constraint "a" "A_REGS"
  "The 8-bit accumulator register @code{A}.")

(define_register_constraint "h" "HL_REGS"
  "The 24-bit register @code{HL}.")

(define_register_constraint "d" "DE_REGS"
  "The 24-bit register @code{DE}.")

(define_register_constraint "b" "BC_REGS"
  "The 24-bit register @code{BC}.")

(define_register_constraint "w" "PAIR_REGS"
  "Any 24-bit general register pair (@code{HL}, @code{DE}, @code{BC}).")

(define_register_constraint "v" "WXY_REGS"
  "Any 24-bit register pair or index register (@code{HL}, @code{DE}, @code{BC}, @code{IX}, @code{IY}).")

(define_register_constraint "x" "IX_REGS"
  "The 24-bit index register @code{IX}.")

(define_register_constraint "y" "IY_REGS"
  "The 24-bit index register @code{IY}.")

(define_register_constraint "q" "QI_REGS"
  "Any 8-bit register (@code{A}, @code{B}, @code{C}, @code{D}, @code{E}, @code{H}, @code{L}).")

(define_register_constraint "S" "SP_REGS"
  "The stack pointer register @code{SP}.")

(define_register_constraint "z" "ADDR_REGS"
  "Base address registers (@code{HL}, @code{IX}, @code{IY}).")

(define_register_constraint "j" "EHL_REGS"
  "The 32-bit register pair @code{E:HL}.")

(define_register_constraint "k" "ABC_REGS"
  "The 32-bit register pair @code{A:BC}.")

(define_register_constraint "t" "SI_REGS"
  "Any 32-bit register pair (@code{E:HL} or @code{A:BC}).")

;; Immediate constraints

(define_constraint "I"
  "A signed 8-bit displacement (-128..127)."
  (and (match_code "const_int")
       (match_test "IN_RANGE (ival, -128, 127)")))

;; Memory constraints

(define_memory_constraint "W"
  "Indirect memory through @code{HL}, i.e. @code{(hl)}."
  (and (match_code "mem")
       (match_test "REG_P (XEXP (op, 0)) && REGNO (XEXP (op, 0)) == REG_HL")))

(define_memory_constraint "U"
  "Indexed memory through @code{IX} or @code{IY} with signed 8-bit displacement."
  (and (match_code "mem")
       (ior (and (match_test "REG_P (XEXP (op, 0))")
		 (match_test "REGNO (XEXP (op, 0)) == REG_IX
			      || REGNO (XEXP (op, 0)) == REG_IY
			      || REGNO (XEXP (op, 0)) == FRAME_POINTER_REGNUM
			      || REGNO (XEXP (op, 0)) == ARG_POINTER_REGNUM"))
	    (match_test "GET_CODE (XEXP (op, 0)) == PLUS
			 && REG_P (XEXP (XEXP (op, 0), 0))
			 && (REGNO (XEXP (XEXP (op, 0), 0)) == REG_IX
			     || REGNO (XEXP (XEXP (op, 0), 0)) == REG_IY
			     || REGNO (XEXP (XEXP (op, 0), 0)) == FRAME_POINTER_REGNUM
			     || REGNO (XEXP (XEXP (op, 0), 0)) == ARG_POINTER_REGNUM)
			 && CONST_INT_P (XEXP (XEXP (op, 0), 1))
			 && IN_RANGE (INTVAL (XEXP (XEXP (op, 0), 1)), -128, 125)"))))

(define_memory_constraint "Q"
  "Direct 24-bit absolute memory address."
  (and (match_code "mem")
       (match_test "CONSTANT_ADDRESS_P (XEXP (op, 0))")))
