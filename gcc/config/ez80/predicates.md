;; Predicate definitions for the eZ80 backend.
;; Copyright (C) 2026 Free Software Foundation, Inc.

(define_predicate "ez80_general_operand"
  (match_operand 0 "general_operand"))

(define_predicate "ez80_nonimmediate_operand"
  (match_operand 0 "nonimmediate_operand"))

(define_predicate "ez80_s8_operand"
  (and (match_code "const_int")
       (match_test "IN_RANGE (INTVAL (op), -128, 127)")))
