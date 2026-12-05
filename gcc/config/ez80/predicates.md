;; Predicate definitions for the eZ80 backend.
;; Copyright (C) 2026 Free Software Foundation, Inc.

(define_predicate "ez80_general_operand"
  (match_operand 0 "general_operand"))

(define_predicate "ez80_nonimmediate_operand"
  (match_operand 0 "nonimmediate_operand"))

(define_predicate "ez80_s8_operand"
  (and (match_code "const_int")
       (match_test "IN_RANGE (INTVAL (op), -128, 127)")))

(define_predicate "ez80_call_operand"
  (ior (match_code "symbol_ref")
       (match_operand 0 "register_operand")))

(define_predicate "ez80_comparison_operator"
  (match_code "eq,ne,lt,le,gt,ge,ltu,leu,gtu,geu"))
