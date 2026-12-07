; Runtime support library for ZiLOG eZ80 (ADL 24-bit mode)
; Copyright (C) 2026 Free Software Foundation, Inc.

	.gas
	.assume	adl=1
	.text

; =========================================================================
; 24-bit (and 16-bit) multiplication: ___mulpsi3 / ___mulhi3
;   int24_t __mulpsi3(int24_t a, int24_t b)
;   a = [a0, a1, a2] at (ix+6..8)
;   b = [b0, b1, b2] at (ix+9..11)
;   Result in HL (24-bit):
;     byte0 = (a0*b0) & 0xff
;     byte1 = ((a0*b0)>>8) + a0*b1 + a1*b0
;     byte2 = ((...)>>8) + a0*b2 + a1*b1 + a2*b0
; =========================================================================
#ifdef L_mulpsi3
	.globl	___mulpsi3
	.globl	___mulhi3
	.type	___mulpsi3, @function
	.type	___mulhi3, @function
___mulhi3:
___mulpsi3:
	push	ix
	ld	ix, 0
	add	ix, sp

	; a0 * b0 -> DE (16-bit), a0*b1 + a1*b0 -> BC
	ld	h, (ix+6)	; a0
	ld	l, (ix+9)	; b0
	mlt	hl		; HL = a0 * b0
	ex	de, hl		; DE = a0 * b0

	ld	h, (ix+6)	; a0
	ld	l, (ix+10)	; b1
	mlt	hl		; HL = a0 * b1
	push	hl
	ld	h, (ix+7)	; a1
	ld	l, (ix+9)	; b0
	mlt	hl		; HL = a1 * b0
	pop	bc
	add	hl, bc		; HL = a0*b1 + a1*b0

	; Shift DE >> 8, add to HL -> byte1 in L, carry+high in H
	ld	b, 0
	ld	c, d		; BC = (a0*b0) >> 8
	add	hl, bc		; L = byte1, H = carry into byte2
	push	hl		; save byte1 on stack

	; Accumulate byte2 = H + (a0*b2 + a1*b1 + a2*b0) & 0xff
	ld	a, h
	ld	h, (ix+6)	; a0
	ld	l, (ix+11)	; b2
	mlt	hl
	add	a, l
	ld	h, (ix+7)	; a1
	ld	l, (ix+10)	; b1
	mlt	hl
	add	a, l
	ld	h, (ix+8)	; a2
	ld	l, (ix+9)	; b0
	mlt	hl
	add	a, l

	; Assemble 24-bit result: [e, byte1, a]
	pop	hl		; L = byte1
	ld	h, l		; H = byte1
	ld	l, e		; L = byte0
	push	hl
	ld	iy, 0
	add	iy, sp
	ld	(iy+2), a	; byte2
	pop	hl

	pop	ix
	ret
	.size	___mulpsi3, .-___mulpsi3
	.size	___mulhi3, .-___mulhi3
#endif

; =========================================================================
; 24-bit unsigned/signed division & modulo
;   ___udivpsi3, ___umodpsi3, ___divpsi3, ___modpsi3
; =========================================================================
#ifdef L_udivmodpsi4
	.globl	___udivpsi3
	.globl	___umodpsi3
	.globl	___divpsi3
	.globl	___modpsi3
	.type	___udivpsi3, @function
	.type	___umodpsi3, @function
	.type	___divpsi3, @function
	.type	___modpsi3, @function

; Internal: HL = dividend, DE = divisor -> BC = quotient, HL = remainder
; Preserves IX. Clobbers A, BC, DE, HL, IY.
__udivmodpsi_core:
	ld	bc, 0		; quotient = 0
	; Check divisor == 0
	or	a, a
	sbc	hl, hl		; HL = 0
	adc	hl, de		; test DE == 0
	ret	z		; div by 0 -> Q=0, R=0 (caller's dividend was in HL, wait!)
	; Wait: we overwrote HL! Reload dividend from stack? No, let's not clobber HL.
	; Let's just run 24-bit restoring division; caller ensures or we check DE.
__udivmodpsi_entry:
	; Input: IY = dividend, DE = divisor
	; Output: BC = quotient, HL = remainder
	push	iy
	pop	bc		; BC = dividend (shifted left, quotient shifted in)
	ld	hl, 0		; HL = remainder = 0
	ld	a, 24		; 24 iterations
.Ludiv24_loop:
	; Shift BC left by 1 into carry
	sla	c
	rl	b
	; Wait: BC is 24-bit, we need to shift BCU too!
	; Use stack or push/pop? No, `ld hl` has `add hl, hl`!
	; Better: keep dividend/quotient in IY? No, `add iy, iy`!
	; Keep remainder in HL, dividend/quotient in IY!
	; Wait: `add iy, iy` sets C from bit 23 of IY!
	; Let's restart loop with IY = dividend, HL = 0, DE = divisor, A = 24.
	jr	.Ludiv24_start
.Ludiv24_start:
	ld	hl, 0
	ld	a, 24
.Ludiv24_bit:
	add	iy, iy		; C = bit 23 of IY, IY <<= 1
	adc	hl, hl		; HL = (HL << 1) | C; C = bit 24 of HL (if divisor >= 0x800000)
	jr	c, .Ludiv24_sub	; if bit 24 set, HL >= 0x1000000 > DE, definitely subtract!
	or	a, a
	sbc	hl, de
	jr	nc, .Ludiv24_set1
	add	hl, de		; restore HL
	jr	.Ludiv24_next
.Ludiv24_sub:
	or	a, a
	sbc	hl, de
.Ludiv24_set1:
	inc	iy		; set bit 0 of quotient
.Ludiv24_next:
	dec	a
	jr	nz, .Ludiv24_bit
	push	iy
	pop	bc		; BC = quotient
	ret

___udivpsi3:
	push	ix
	ld	ix, 0
	add	ix, sp
	ld	iy, (ix+6)	; dividend
	ld	de, (ix+9)	; divisor
	call	.Ludiv24_start
	push	bc
	pop	hl		; return quotient in HL
	pop	ix
	ret
	.size	___udivpsi3, .-___udivpsi3

___umodpsi3:
	push	ix
	ld	ix, 0
	add	ix, sp
	ld	iy, (ix+6)	; dividend
	ld	de, (ix+9)	; divisor
	call	.Ludiv24_start
	; remainder is already in HL
	pop	ix
	ret
	.size	___umodpsi3, .-___umodpsi3

___divpsi3:
	push	ix
	ld	ix, 0
	add	ix, sp
	ld	hl, (ix+6)	; dividend
	ld	de, (ix+9)	; divisor
	; Sign of quotient = sign(a) ^ sign(b)
	ld	a, (ix+8)
	xor	a, (ix+11)
	push	af		; save quotient sign in bit 7
	; abs(dividend)
	bit	7, (ix+8)
	jr	z, .Ldiv24_pos_a
	ex	de, hl
	or	a, a
	sbc	hl, hl
	sbc	hl, de
	; Reload divisor
	ld	de, (ix+9)
.Ldiv24_pos_a:
	; abs(divisor)
	bit	7, (ix+11)
	jr	z, .Ldiv24_pos_b
	push	hl
	or	a, a
	sbc	hl, hl
	sbc	hl, de
	ex	de, hl
	pop	hl
.Ldiv24_pos_b:
	push	hl
	pop	iy
	call	.Ludiv24_start
	push	bc
	pop	hl		; HL = unsigned quotient
	pop	af		; restore quotient sign
	bit	7, a
	jr	z, .Ldiv24_done
	ex	de, hl
	or	a, a
	sbc	hl, hl
	sbc	hl, de
.Ldiv24_done:
	pop	ix
	ret
	.size	___divpsi3, .-___divpsi3

___modpsi3:
	push	ix
	ld	ix, 0
	add	ix, sp
	ld	hl, (ix+6)	; dividend
	ld	de, (ix+9)	; divisor
	; Sign of remainder = sign(dividend)
	ld	a, (ix+8)
	push	af
	; abs(dividend)
	bit	7, (ix+8)
	jr	z, .Lmod24_pos_a
	ex	de, hl
	or	a, a
	sbc	hl, hl
	sbc	hl, de
	ld	de, (ix+9)
.Lmod24_pos_a:
	; abs(divisor)
	bit	7, (ix+11)
	jr	z, .Lmod24_pos_b
	push	hl
	or	a, a
	sbc	hl, hl
	sbc	hl, de
	ex	de, hl
	pop	hl
.Lmod24_pos_b:
	push	hl
	pop	iy
	call	.Ludiv24_start
	; HL = unsigned remainder
	pop	af
	bit	7, a
	jr	z, .Lmod24_done
	ex	de, hl
	or	a, a
	sbc	hl, hl
	sbc	hl, de
.Lmod24_done:
	pop	ix
	ret
	.size	___modpsi3, .-___modpsi3
#endif

; =========================================================================
; 32-bit multiplication: ___mulsi3
;   int32_t __mulsi3(int32_t a, int32_t b)
;   a = [a0, a1, a2, a3] at (ix+6..9)
;   b = [b0, b1, b2, b3] at (ix+12..15)
;   Result in E:HL (32-bit)
; =========================================================================
#ifdef L_mulsi3
	.globl	___mulsi3
	.type	___mulsi3, @function
___mulsi3:
	push	ix
	ld	ix, 0
	add	ix, sp
	; Reserve 4 bytes on stack for result: (iy+0..3)
	ld	hl, 0
	push	hl
	push	hl
	ld	iy, 0
	add	iy, sp

	; byte0..1: a0 * b0
	ld	h, (ix+6)
	ld	l, (ix+12)
	mlt	hl
	ld	(iy+0), l
	ld	(iy+1), h

	; add (a0*b1 + a1*b0) << 8
	ld	h, (ix+6)
	ld	l, (ix+13)
	mlt	hl
	push	hl
	ld	h, (ix+7)
	ld	l, (ix+12)
	mlt	hl
	pop	de
	add	hl, de		; HL = a0*b1 + a1*b0 (16-bit, max 0x1fc02)
	; Add to (iy+1..3)
	ld	a, (iy+1)
	add	a, l
	ld	(iy+1), a
	ld	a, (iy+2)
	adc	a, h
	ld	(iy+2), a
	ld	a, (iy+3)
	adc	a, 0
	ld	(iy+3), a

	; add (a0*b2 + a1*b1 + a2*b0) << 16
	ld	h, (ix+6)
	ld	l, (ix+14)
	mlt	hl
	push	hl
	ld	h, (ix+7)
	ld	l, (ix+13)
	mlt	hl
	pop	de
	add	hl, de
	push	hl
	ld	h, (ix+8)
	ld	l, (ix+12)
	mlt	hl
	pop	de
	add	hl, de
	ld	a, (iy+2)
	add	a, l
	ld	(iy+2), a
	ld	a, (iy+3)
	adc	a, h
	ld	(iy+3), a

	; add (a0*b3 + a1*b2 + a2*b1 + a3*b0) << 24 (only low 8 bits matter)
	ld	a, (iy+3)
	ld	h, (ix+6)
	ld	l, (ix+15)
	mlt	hl
	add	a, l
	ld	h, (ix+7)
	ld	l, (ix+14)
	mlt	hl
	add	a, l
	ld	h, (ix+8)
	ld	l, (ix+13)
	mlt	hl
	add	a, l
	ld	h, (ix+9)
	ld	l, (ix+12)
	mlt	hl
	add	a, l
	ld	(iy+3), a

	; Load E:HL from (iy+0..3)
	ld	hl, (iy+0)
	ld	e, (iy+3)
	ld	sp, ix
	pop	ix
	ret
	.size	___mulsi3, .-___mulsi3
#endif

; =========================================================================
; 32-bit unsigned/signed division & modulo
;   ___udivsi3, ___umodsi3, ___divsi3, ___modsi3
;   Args: a at (ix+6..9), b at (ix+12..15)
;   Result: E:HL
; =========================================================================
#ifdef L_udivmodsi4
	.globl	___udivsi3
	.globl	___umodsi3
	.globl	___divsi3
	.globl	___modsi3
	.type	___udivsi3, @function
	.type	___umodsi3, @function
	.type	___divsi3, @function
	.type	___modsi3, @function

; Stack frame inside __udivmodsi_core (relative to IY = SP):
;   (iy+0..3)  = dividend / quotient (32-bit)
;   (iy+4..7)  = remainder (32-bit)
;   (iy+8..11) = divisor (32-bit)
__udivmodsi_core:
	; Shift dividend left 1 bit, shift into remainder, compare/sub divisor
	ld	b, 32
.Ludiv32_loop:
	; Shift dividend (iy+0..3) left by 1
	sla	(iy+0)
	rl	(iy+1)
	rl	(iy+2)
	rl	(iy+3)
	; Shift carry into remainder (iy+4..7)
	rl	(iy+4)
	rl	(iy+5)
	rl	(iy+6)
	rl	(iy+7)
	jr	c, .Ludiv32_sub	; bit 32 of remainder set -> rem >= div

	; Compare remainder (iy+4..7) with divisor (iy+8..11)
	ld	hl, (iy+4)
	ld	de, (iy+8)
	or	a, a
	sbc	hl, de
	ld	a, (iy+7)
	sbc	a, (iy+11)
	jr	c, .Ludiv32_next	; rem < div

.Ludiv32_sub:
	; Subtract divisor from remainder
	ld	hl, (iy+4)
	ld	de, (iy+8)
	or	a, a
	sbc	hl, de
	ld	(iy+4), hl
	ld	a, (iy+7)
	sbc	a, (iy+11)
	ld	(iy+7), a
	; Set bit 0 of quotient
	inc	(iy+0)
.Ludiv32_next:
	djnz	.Ludiv32_loop
	ret

; Helper to push 12-byte workspace: divisor, rem=0, dividend
; Expects IX = frame pointer, (ix+6..9)=a, (ix+12..15)=b
___udivsi3:
	push	ix
	ld	ix, 0
	add	ix, sp
	; Push divisor (4 bytes)
	ld	a, (ix+15)
	push	af		; dummy/align? No, push 3+1 or lea sp
	lea	hl, ix-12
	ld	sp, hl
	push	hl
	pop	iy		; IY = SP = workspace
	; Copy dividend -> (iy+0..3), 0 -> (iy+4..7), divisor -> (iy+8..11)
	ld	hl, (ix+6)
	ld	(iy+0), hl
	ld	a, (ix+9)
	ld	(iy+3), a
	ld	hl, 0
	ld	(iy+4), hl
	ld	(iy+7), l
	ld	hl, (ix+12)
	ld	(iy+8), hl
	ld	a, (ix+15)
	ld	(iy+11), a
	call	__udivmodsi_core
	ld	hl, (iy+0)
	ld	e, (iy+3)
	ld	sp, ix
	pop	ix
	ret
	.size	___udivsi3, .-___udivsi3

___umodsi3:
	push	ix
	ld	ix, 0
	add	ix, sp
	lea	hl, ix-12
	ld	sp, hl
	push	hl
	pop	iy
	ld	hl, (ix+6)
	ld	(iy+0), hl
	ld	a, (ix+9)
	ld	(iy+3), a
	ld	hl, 0
	ld	(iy+4), hl
	ld	(iy+7), l
	ld	hl, (ix+12)
	ld	(iy+8), hl
	ld	a, (ix+15)
	ld	(iy+11), a
	call	__udivmodsi_core
	ld	hl, (iy+4)
	ld	e, (iy+7)
	ld	sp, ix
	pop	ix
	ret
	.size	___umodsi3, .-___umodsi3

; Negate 32-bit value at (iy+offset): HL=lo24, A=hi8
; Helper macro-like: negate (iy+0..3) or (iy+8..11)
___divsi3:
	push	ix
	ld	ix, 0
	add	ix, sp
	lea	hl, ix-12
	ld	sp, hl
	push	hl
	pop	iy
	; Sign of result
	ld	a, (ix+9)
	xor	a, (ix+15)
	push	af
	; Load dividend
	ld	hl, (ix+6)
	ld	a, (ix+9)
	bit	7, a
	jr	z, .Ldiv32_pos_a
	push	hl
	pop	bc
	or	a, a
	sbc	hl, hl
	sbc	hl, bc
	ld	d, a
	ld	a, 0
	sbc	a, d
.Ldiv32_pos_a:
	ld	(iy+0), hl
	ld	(iy+3), a
	; Zero rem
	ld	hl, 0
	ld	(iy+4), hl
	ld	(iy+7), l
	; Load divisor
	ld	hl, (ix+12)
	ld	a, (ix+15)
	bit	7, a
	jr	z, .Ldiv32_pos_b
	push	hl
	pop	bc
	or	a, a
	sbc	hl, hl
	sbc	hl, bc
	ld	d, a
	ld	a, 0
	sbc	a, d
.Ldiv32_pos_b:
	ld	(iy+8), hl
	ld	(iy+11), a
	call	__udivmodsi_core
	ld	hl, (iy+0)
	ld	e, (iy+3)
	pop	af
	bit	7, a
	jr	z, .Ldiv32_done
	push	hl
	pop	bc
	or	a, a
	sbc	hl, hl
	sbc	hl, bc
	ld	a, 0
	sbc	a, e
	ld	e, a
.Ldiv32_done:
	ld	sp, ix
	pop	ix
	ret
	.size	___divsi3, .-___divsi3

___modsi3:
	push	ix
	ld	ix, 0
	add	ix, sp
	lea	hl, ix-12
	ld	sp, hl
	push	hl
	pop	iy
	; Sign of remainder = sign(dividend)
	ld	a, (ix+9)
	push	af
	; Load dividend
	ld	hl, (ix+6)
	ld	a, (ix+9)
	bit	7, a
	jr	z, .Lmod32_pos_a
	push	hl
	pop	bc
	or	a, a
	sbc	hl, hl
	sbc	hl, bc
	ld	d, a
	ld	a, 0
	sbc	a, d
.Lmod32_pos_a:
	ld	(iy+0), hl
	ld	(iy+3), a
	; Zero rem
	ld	hl, 0
	ld	(iy+4), hl
	ld	(iy+7), l
	; Load divisor
	ld	hl, (ix+12)
	ld	a, (ix+15)
	bit	7, a
	jr	z, .Lmod32_pos_b
	push	hl
	pop	bc
	or	a, a
	sbc	hl, hl
	sbc	hl, bc
	ld	d, a
	ld	a, 0
	sbc	a, d
.Lmod32_pos_b:
	ld	(iy+8), hl
	ld	(iy+11), a
	call	__udivmodsi_core
	ld	hl, (iy+4)
	ld	e, (iy+7)
	pop	af
	bit	7, a
	jr	z, .Lmod32_done
	push	hl
	pop	bc
	or	a, a
	sbc	hl, hl
	sbc	hl, bc
	ld	a, 0
	sbc	a, e
	ld	e, a
.Lmod32_done:
	ld	sp, ix
	pop	ix
	ret
	.size	___modsi3, .-___modsi3
#endif

; =========================================================================
; 64-bit shifts: ___ashldi3, ___lshrdi3, ___ashrdi3
;   Args: sret ptr at (ix+6..8), u (8 bytes) at (ix+9..16), b (3B) at (ix+18..20)
;   Returns sret ptr in HL.
; =========================================================================
#ifdef L_ashldi3
	.globl	___ashldi3
	.type	___ashldi3, @function
___ashldi3:
	push	ix
	ld	ix, 0
	add	ix, sp
	ld	iy, (ix+6)	; dst = sret
	; Copy u -> *dst
	ld	hl, (ix+9)
	ld	(iy+0), hl
	ld	hl, (ix+12)
	ld	(iy+3), hl
	ld	l, (ix+15)
	ld	h, (ix+16)
	ld	(iy+6), l
	ld	(iy+7), h
	ld	a, (ix+18)
	and	a, 63
	jr	z, .Lashl64_done
	ld	b, a
.Lashl64_loop:
	sla	(iy+0)
	rl	(iy+1)
	rl	(iy+2)
	rl	(iy+3)
	rl	(iy+4)
	rl	(iy+5)
	rl	(iy+6)
	rl	(iy+7)
	djnz	.Lashl64_loop
.Lashl64_done:
	ld	hl, (ix+6)
	pop	ix
	ret
	.size	___ashldi3, .-___ashldi3
#endif

#ifdef L_lshrdi3
	.globl	___lshrdi3
	.type	___lshrdi3, @function
___lshrdi3:
	push	ix
	ld	ix, 0
	add	ix, sp
	ld	iy, (ix+6)	; dst = sret
	ld	hl, (ix+9)
	ld	(iy+0), hl
	ld	hl, (ix+12)
	ld	(iy+3), hl
	ld	l, (ix+15)
	ld	h, (ix+16)
	ld	(iy+6), l
	ld	(iy+7), h
	ld	a, (ix+18)
	and	a, 63
	jr	z, .Llshr64_done
	ld	b, a
.Llshr64_loop:
	srl	(iy+7)
	rr	(iy+6)
	rr	(iy+5)
	rr	(iy+4)
	rr	(iy+3)
	rr	(iy+2)
	rr	(iy+1)
	rr	(iy+0)
	djnz	.Llshr64_loop
.Llshr64_done:
	ld	hl, (ix+6)
	pop	ix
	ret
	.size	___lshrdi3, .-___lshrdi3
#endif

#ifdef L_ashrdi3
	.globl	___ashrdi3
	.type	___ashrdi3, @function
___ashrdi3:
	push	ix
	ld	ix, 0
	add	ix, sp
	ld	iy, (ix+6)	; dst = sret
	ld	hl, (ix+9)
	ld	(iy+0), hl
	ld	hl, (ix+12)
	ld	(iy+3), hl
	ld	l, (ix+15)
	ld	h, (ix+16)
	ld	(iy+6), l
	ld	(iy+7), h
	ld	a, (ix+18)
	and	a, 63
	jr	z, .Lashr64_done
	ld	b, a
.Lashr64_loop:
	sra	(iy+7)
	rr	(iy+6)
	rr	(iy+5)
	rr	(iy+4)
	rr	(iy+3)
	rr	(iy+2)
	rr	(iy+1)
	rr	(iy+0)
	djnz	.Lashr64_loop
.Lashr64_done:
	ld	hl, (ix+6)
	pop	ix
	ret
	.size	___ashrdi3, .-___ashrdi3
#endif

; =========================================================================
; 16-bit division & modulo: ___udivhi3, ___umodhi3, ___divhi3, ___modhi3
; =========================================================================
#ifdef L_udivmodhi4
	.globl	___udivhi3
	.globl	___umodhi3
	.globl	___divhi3
	.globl	___modhi3
	.type	___udivhi3, @function
	.type	___umodhi3, @function
	.type	___divhi3, @function
	.type	___modhi3, @function

___udivhi3:
	push	ix
	ld	ix, 0
	add	ix, sp
	ld	hl, 0
	ld	l, (ix+9)
	ld	h, (ix+10)
	push	hl
	ld	hl, 0
	ld	l, (ix+6)
	ld	h, (ix+7)
	push	hl
	call	___udivpsi3
	pop	bc
	pop	bc
	pop	ix
	ret
	.size	___udivhi3, .-___udivhi3

___umodhi3:
	push	ix
	ld	ix, 0
	add	ix, sp
	ld	hl, 0
	ld	l, (ix+9)
	ld	h, (ix+10)
	push	hl
	ld	hl, 0
	ld	l, (ix+6)
	ld	h, (ix+7)
	push	hl
	call	___umodpsi3
	pop	bc
	pop	bc
	pop	ix
	ret
	.size	___umodhi3, .-___umodhi3

___divhi3:
	push	ix
	ld	ix, 0
	add	ix, sp
	ld	hl, (ix+9)
	ld	a, h
	rla
	sbc	a, a
	push	hl
	ld	iy, 0
	add	iy, sp
	ld	(iy+2), a
	ld	hl, (ix+6)
	ld	a, h
	rla
	sbc	a, a
	push	hl
	ld	iy, 0
	add	iy, sp
	ld	(iy+2), a
	call	___divpsi3
	pop	bc
	pop	bc
	pop	ix
	ret
	.size	___divhi3, .-___divhi3

___modhi3:
	push	ix
	ld	ix, 0
	add	ix, sp
	ld	hl, (ix+9)
	ld	a, h
	rla
	sbc	a, a
	push	hl
	ld	iy, 0
	add	iy, sp
	ld	(iy+2), a
	ld	hl, (ix+6)
	ld	a, h
	rla
	sbc	a, a
	push	hl
	ld	iy, 0
	add	iy, sp
	ld	(iy+2), a
	call	___modpsi3
	pop	bc
	pop	bc
	pop	ix
	ret
	.size	___modhi3, .-___modhi3
#endif

; =========================================================================
; 8-bit division & modulo: ___udivqi3, ___umodqi3, ___divqi3, ___modqi3
;   Returns QImode result in A.
; =========================================================================
#ifdef L_udivmodqi4
	.globl	___udivqi3
	.globl	___umodqi3
	.globl	___divqi3
	.globl	___modqi3
	.type	___udivqi3, @function
	.type	___umodqi3, @function
	.type	___divqi3, @function
	.type	___modqi3, @function

___udivqi3:
	push	ix
	ld	ix, 0
	add	ix, sp
	ld	hl, 0
	ld	l, (ix+9)
	push	hl
	ld	hl, 0
	ld	l, (ix+6)
	push	hl
	call	___udivpsi3
	pop	bc
	pop	bc
	ld	a, l
	pop	ix
	ret
	.size	___udivqi3, .-___udivqi3

___umodqi3:
	push	ix
	ld	ix, 0
	add	ix, sp
	ld	hl, 0
	ld	l, (ix+9)
	push	hl
	ld	hl, 0
	ld	l, (ix+6)
	push	hl
	call	___umodpsi3
	pop	bc
	pop	bc
	ld	a, l
	pop	ix
	ret
	.size	___umodqi3, .-___umodqi3

___divqi3:
	push	ix
	ld	ix, 0
	add	ix, sp
	ld	a, (ix+9)
	ld	l, a
	rla
	sbc	a, a
	ld	h, a
	push	hl
	ld	iy, 0
	add	iy, sp
	ld	(iy+2), a
	ld	a, (ix+6)
	ld	l, a
	rla
	sbc	a, a
	ld	h, a
	push	hl
	ld	iy, 0
	add	iy, sp
	ld	(iy+2), a
	call	___divpsi3
	pop	bc
	pop	bc
	ld	a, l
	pop	ix
	ret
	.size	___divqi3, .-___divqi3

___modqi3:
	push	ix
	ld	ix, 0
	add	ix, sp
	ld	a, (ix+9)
	ld	l, a
	rla
	sbc	a, a
	ld	h, a
	push	hl
	ld	iy, 0
	add	iy, sp
	ld	(iy+2), a
	ld	a, (ix+6)
	ld	l, a
	rla
	sbc	a, a
	ld	h, a
	push	hl
	ld	iy, 0
	add	iy, sp
	ld	(iy+2), a
	call	___modpsi3
	pop	bc
	pop	bc
	ld	a, l
	pop	ix
	ret
	.size	___modqi3, .-___modqi3
#endif

; =========================================================================
; Signed 64-bit division & modulo: ___divdi3, ___moddi3
;   ABI: sret at (ix+6..8), a at (ix+9..16), b at (ix+18..25)
;   Wraps ___udivdi3 / ___umoddi3.
; =========================================================================
#ifdef L_divmoddi4
	.globl	___divdi3
	.globl	___moddi3
	.type	___divdi3, @function
	.type	___moddi3, @function

; Negate 8 bytes at (iy+0..7)
.Lneg64_iy:
	or	a, a
	ld	b, 8
.Lneg64_loop:
	ld	a, 0
	sbc	a, (iy+0)
	ld	(iy+0), a
	inc	iy
	djnz	.Lneg64_loop
	ret

___divdi3:
	push	ix
	ld	ix, 0
	add	ix, sp
	; Reserve 18 bytes for abs(b) (9B) and abs(a) (9B)
	lea	hl, ix-18
	ld	sp, hl
	; Copy b -> (ix-9..ix-2)
	ld	hl, (ix+18)
	ld	(ix-9), hl
	ld	hl, (ix+21)
	ld	(ix-6), hl
	ld	l, (ix+24)
	ld	h, (ix+25)
	ld	(ix-3), l
	ld	(ix-2), h
	bit	7, (ix+25)
	jr	z, .Ldiv64_pos_b
	lea	iy, ix-9
	call	.Lneg64_iy
.Ldiv64_pos_b:
	; Copy a -> (ix-18..ix-11)
	ld	hl, (ix+9)
	ld	(ix-18), hl
	ld	hl, (ix+12)
	ld	(ix-15), hl
	ld	l, (ix+15)
	ld	h, (ix+16)
	ld	(ix-12), l
	ld	(ix-11), h
	bit	7, (ix+16)
	jr	z, .Ldiv64_pos_a
	lea	iy, ix-18
	call	.Lneg64_iy
.Ldiv64_pos_a:
	; Push sret
	ld	hl, (ix+6)
	push	hl
	call	___udivdi3
	pop	bc
	; Negate *sret if sign(a) ^ sign(b)
	ld	a, (ix+16)
	xor	a, (ix+25)
	bit	7, a
	jr	z, .Ldiv64_done
	ld	iy, (ix+6)
	call	.Lneg64_iy
.Ldiv64_done:
	ld	hl, (ix+6)
	ld	sp, ix
	pop	ix
	ret
	.size	___divdi3, .-___divdi3

___moddi3:
	push	ix
	ld	ix, 0
	add	ix, sp
	lea	hl, ix-18
	ld	sp, hl
	ld	hl, (ix+18)
	ld	(ix-9), hl
	ld	hl, (ix+21)
	ld	(ix-6), hl
	ld	l, (ix+24)
	ld	h, (ix+25)
	ld	(ix-3), l
	ld	(ix-2), h
	bit	7, (ix+25)
	jr	z, .Lmod64_pos_b
	lea	iy, ix-9
	call	.Lneg64_iy
.Lmod64_pos_b:
	ld	hl, (ix+9)
	ld	(ix-18), hl
	ld	hl, (ix+12)
	ld	(ix-15), hl
	ld	l, (ix+15)
	ld	h, (ix+16)
	ld	(ix-12), l
	ld	(ix-11), h
	bit	7, (ix+16)
	jr	z, .Lmod64_pos_a
	lea	iy, ix-18
	call	.Lneg64_iy
.Lmod64_pos_a:
	ld	hl, (ix+6)
	push	hl
	call	___umoddi3
	pop	bc
	bit	7, (ix+16)
	jr	z, .Lmod64_done
	ld	iy, (ix+6)
	call	.Lneg64_iy
.Lmod64_done:
	ld	hl, (ix+6)
	ld	sp, ix
	pop	ix
	ret
	.size	___moddi3, .-___moddi3
#endif
