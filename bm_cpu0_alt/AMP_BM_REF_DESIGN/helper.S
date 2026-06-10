
@@ double word one time addition neon operation 
@ r0 = operand1 input array pointer
@ r1 = operand2 input array pointer
@ r2 = output array pointer
@ r3 = length of data in each array, unit word
@ one vector = 2 words
.global neon_addd
.align	4
neon_addd:
	add r3, r3, #1
	lsr r3, r3, #1 			@ find the number of vectors 
loop1:
	subs r3, r3, #1 		@ decrement the loop counter,and set flags
	vld1.32 {d0}, [r0]!		@ load 2 elements from the operand1 array pointed to
							@ by r0 into d0, and update r0 to point to the
							@ next vector
	vld1.32 {d1}, [r1]!		@ same as the operand1 array		

	vadd.u32 d2, d0, d1 		@ count the sum
	vst1.32 {d2}, [r2]!		@ str result to output array
	bne loop1				@ if r3 is not equal to 0, back to loop
exit1:
	mov pc, lr				@ back to c caller



@@ quad word one time addition neon operation  	
@ r0 = operand1 input array pointer
@ r1 = operand2 input array pointer
@ r2 = output array pointer
@ r3 = length of data in each array, unit word
@ one vector = 4 words
.global neon_addq
.align	4
neon_addq:
	add r3, r3, #3
	lsr r3, r3, #2 			@ find the number of vectors 
loop2:
	subs r3, r3, #1 		@ decrement the loop counter,and set flags
	vld1.32 {q0}, [r0]!		@ load 4 elements from the operand1 array pointed to
							@ by r0 into q0, and update r0 to point to the
							@ next vector
	vld1.32 {q1}, [r1]!		@ same as the operand1 array		

	vadd.u32 q2, q0, q1 		@ count the sum
	vst1.32 {q2}, [r2]!		@ str result to output array
	bne loop2				@ if r3 is not equal to 0, back to loop
exit2:
	mov pc, lr				@ back to c caller



@@ one word one time addition without neon operation  	
@ r0 = operand1 input array pointer
@ r1 = operand2 input array pointer
@ r2 = output array pointer
@ r3 = length of data in each array, unit word
.global normal_addl
.align	4
normal_addl:	
	push {r4-r8}
loop3:
	subs r3, r3, #1			@ decrement the loop counter,and set flags
	ldr r4, [r0]			@ load 1 element from the operand1
	add r0, r0, #4
	ldr r5, [r1]			@ load 1 element from the operand2
	add r1, r1, #4
	add r6, r4, r5			@ count the sum
	str r6, [r2]			@ str result to output array
	add r2, r2, #4
	bne loop3				@ if r3 is not equal to 0, back to loop
exit3:
	pop {r4-r8}
	mov pc, lr 				@ back to c caller





@@ double word one time sub neon operation 
@ r0 = operand1 input array pointer
@ r1 = operand2 input array pointer
@ r2 = output array pointer
@ r3 = length of data in each array, unit word
@ one vector = 2 words
.global neon_subd
.align	4
neon_subd:
	add r3, r3, #1
	lsr r3, r3, #1 			@ find the number of vectors 
loop4:
	subs r3, r3, #1 		@ decrement the loop counter,and set flags
	vld1.32 {d0}, [r0]!		@ load 2 elements from the operand1 array pointed to
							@ by r0 into d0, and update r0 to point to the
							@ next vector
	vld1.32 {d1}, [r1]!		@ same as the operand1 array		

	vsub.u32 d2, d0, d1 	@ count the diff
	vst1.32 {d2}, [r2]!		@ str result to output array
	bne loop4				@ if r3 is not equal to 0, back to loop
exit4:
	mov pc, lr				@ back to c caller



@@ quad word one time sub neon operation  	
@ r0 = operand1 input array pointer
@ r1 = operand2 input array pointer
@ r2 = output array pointer
@ r3 = length of data in each array, unit word
@ one vector = 4 words
.global neon_subq
.align	4
neon_subq:
	add r3, r3, #3
	lsr r3, r3, #2 			@ find the number of vectors 
loop5:
	subs r3, r3, #1 		@ decrement the loop counter,and set flags
	vld1.32 {q0}, [r0]!		@ load 4 elements from the operand1 array pointed to
							@ by r0 into q0, and update r0 to point to the
							@ next vector
	vld1.32 {q1}, [r1]!		@ same as the operand1 array		

	vsub.u32 q2, q0, q1 	@ count the sub
	vst1.32 {q2}, [r2]!		@ str result to output array
	bne loop5				@ if r3 is not equal to 0, back to loop
exit5:
	mov pc, lr				@ back to c caller




@@ one word one time SUB without neon operation  	
@ r0 = operand1 input array pointer
@ r1 = operand2 input array pointer
@ r2 = output array pointer
@ r3 = length of data in each array, unit word
.global normal_subl
.align	4
normal_subl:	
	push {r4-r8}
loop6:
	subs r3, r3, #1			@ decrement the loop counter,and set flags
	ldr r4, [r0]			@ load 1 element from the operand1
	add r0, r0, #4
	ldr r5, [r1]			@ load 1 element from the operand2
	add r1, r1, #4
	sub r6, r4, r5			@ count the sub
	str r6, [r2]			@ str result to output array
	add r2, r2, #4
	bne loop6				@ if r3 is not equal to 0, back to loop
exit6:
	pop {r4-r8}
	mov pc, lr 				@ back to c caller



@ r0 = operand1 input array pointer
@ r1 = operand2 input array pointer
@ r2 = output array pointer
@ r3 = length of data in each array, unit word
.global vfp_float_mul
.align	4
vfp_float_mul:
loop7:
	subs r3, r3, #1 		@ decrement the loop counter,and set flags
	vldr s0, [r0]
	add r0, r0, #4
	vldr s1, [r1]
	add r1, r1, #4
	vmul.f32 s2, s0, s1
	vstr s2, [r2]
	add r2, r2, #4
	bne loop7				@ if r3 is not equal to 0, back to loop
exit7:
	mov pc, lr				@ back to c caller



.global vfp_float_div
.align	4
vfp_float_div:
loop8:
	subs r3, r3, #1 		@ decrement the loop counter,and set flags
	vldr s0, [r0]
	add r0, r0, #4
	vldr s1, [r1]
	add r1, r1, #4
	vdiv.f32 s2, s0, s1
	vstr s2, [r2]
	add r2, r2, #4
	bne loop8				@ if r3 is not equal to 0, back to loop
exit8:
	mov pc, lr				@ back to c caller



@ r0 = operand1 input array pointer
@ r1 = operand2 input array pointer
@ r2 = output array pointer
@ r3 = length of data in each array, unit word
.global vfp_mul_verify
.align	4
vfp_mul_verify:
	cmp r3, #0 
	beq exit9
loop9:
	vldr s0, [r0]
	add r0, r0, #4
	vldr s1, [r1]
	add r1, r1, #4
	vldr s2, [r2]
	add r2, r2, #4
	vmul.f32 s3, s0, s1
	vcmp.f32 s3, s2
	bne exit10
	subs r3, r3, #1 		@ decrement the loop counter,and set flags
	bne loop9
exit9:
	mov r0, #0				@ return 0 to c caller
	mov pc, lr				@ back to c caller
exit10:
	mov r0, #1				@ return 1 to c caller
	mov pc, lr



.global vfp_div_verify
.align	4
vfp_div_verify:
	cmp r3, #0 
	beq exit11
loop10:
	vldr s0, [r0]
	add r0, r0, #4
	vldr s1, [r1]
	add r0, r0, #4
	vldr s2, [r2]
	add r0, r0, #4
	vdiv.f32 s3, s0, s1
	vcmp.f32 s3, s2
	bne exit12
	subs r3, r3, #1 		@ decrement the loop counter,and set flags
	bne loop10
exit11:
	mov r0, #0				@ return 0 to c caller
	mov pc, lr				@ back to c caller
exit12:
	mov r0, #1				@ return 1 to c caller
	mov pc, lr




/* no verify operations */
.global neon_addd_noverify
.align 4
neon_addd_noverify:
	push {r4-r8}
	vmov.u32 d0[0], r0
	vmov.u32 d0[1], r0
	vmov.u32 d1[0], r1
	vmov.u32 d1[1], r1
1:
	subs r2, r2, #1
	vadd.u32 d2, d0, d1	
	bne 1b
2:		
	pop {r4-r8}
	mov pc, lr
	


.global neon_subd_noverify
.align 4
neon_subd_noverify:
	push {r4-r8}
	vmov.u32 d0[0], r0
	vmov.u32 d0[1], r0
	vmov.u32 d1[0], r1
	vmov.u32 d1[1], r1
1:
	subs r2, r2, #1
	vsub.u32 d2, d0, d1	
	bne 1b
2:		
	pop {r4-r8}
	mov pc, lr


.global neon_addq_noverify
.align 4
neon_addq_noverify:
	push {r4-r8}
	vmov.u32 d0[0], r0
	vmov.u32 d0[1], r0
	vmov.u32 d1[0], r0
	vmov.u32 d1[1], r0
	vmov.u32 d2[0], r1
	vmov.u32 d2[1], r1
	vmov.u32 d3[0], r1
	vmov.u32 d3[1], r1
1:
	subs r2, r2, #1
	vadd.u32 q2, q0, q1	
	bne 1b
2:		
	pop {r4-r8}
	mov pc, lr
	



.global neon_subq_noverify
.align 4
neon_subq_noverify:
	push {r4-r8}
	vmov.u32 d0[0], r0
	vmov.u32 d0[1], r0
	vmov.u32 d1[0], r0
	vmov.u32 d1[1], r0
	vmov.u32 d2[0], r1
	vmov.u32 d2[1], r1
	vmov.u32 d3[0], r1
	vmov.u32 d3[1], r1
1:
	subs r2, r2, #1
	vsub.u32 q2, q0, q1	
	bne 1b
2:		
	pop {r4-r8}
	mov pc, lr





.global vfp_mul_noverify
.align 4
vfp_mul_noverify:
	push {r4-r8}
	vmov.f32 s0, r0
	vmov.f32 s1, r1
1:
	subs r2, r2, #1
	vmul.f32 s2, s0, s1
	bne 1b
2:
	pop {r4-r8}
	mov pc, lr	



.global vfp_div_noverify
.align 4
vfp_div_noverify:
	push {r4-r8}
	vmov.f32 s0, r0
	vmov.f32 s1, r1
1:
	subs r2, r2, #1
	vdiv.f32 s2, s0, s1
	bne 1b
2:
	pop {r4-r8}
	mov pc, lr



@@ for mutex and semaphore 
.equ    locked,				0x0   
.equ    unlocked,			0x1
.equ	success,			0x0
.equ	fail,				0xffffffff
.equ	mutex_addr,			0x210ff000
.equ	mutex_flag_addr,	0x210ff004
.equ	sem_addr,			0x210ff0f0
.equ	sem_flag_addr,		0x210ff0f4

.global lock_mutex
.align 4
lock_mutex:
	ldr 	r1, =locked
1:
	ldrex 	r2, [r0]
	cmp 	r2, r1	
	beq		2f				@ if locked, wait for it to be released from 2
	strexne	r2, r1, [r0]	@ not locked, attempt to lock it 			
	cmpne	r2, #1			@ check if store-exclusive failed
	beq		1b				@ failed, retry immediately
	dmb						@ successed, required before accessing protected resource	
	bx		lr				@ going to access protected resource	
2:
	wfe						@ wait the lock owner to notify that it has released the mutex
	b		1b				@ wake and retry

.global lock_mutex_noblock
.align 4
lock_mutex_noblock:
	ldr 	r1, =locked
1:
	ldrex 	r2, [r0]
	cmp 	r2, r1	
	beq		2f				@ if locked, return fail immediately
	strexne	r2, r1, [r0]	@ not locked, attempt to lock it 			
	cmpne	r2, #1			@ check if store-exclusive failed
	beq		1b				@ failed, retry immediately
	ldr		r0, =success	@ successed,return success
	dmb						@ successed, required before accessing protected resource	
	bx		lr				@ going to access protected resource	
2:
	ldr		r0, =fail 		@ return fail 
	dmb
	bx		lr				@ 
	

.global unlock_mutex
.align 4
unlock_mutex:
	ldr		r1, =unlocked
	dmb						@ required before releasing protected resource	
	str		r1, [r0]		@ unlock mutex
	dsb	
	sev						@ notify other lock waiters that the mutex has been unlocked 
	bx		lr				@ complete accessing protected resource

	
.global unlock_mutex_noblock
.align 4
unlock_mutex_noblock:
	ldr		r1, =unlocked
	dmb						@ required before releasing protected resource	
	str		r1, [r0]		@ unlock mutex
	dsb	
	bx		lr				@ complete accessing protected resource

	
.global sem_dec
.align 4
sem_dec:
1:
	ldrex	r1, [r0]
	cmp		r1, #0			@ test if the semaphore holds the value 0
	beq		2f				@ if it does, block before retrying 
	sub		r1, r1, #1		@ if not, decrement temporary copy 
	strex	r2, r1, [r0]	@ attempt store-exclusive
	cmp		r2, #1			@ check if store-exclusive failed
	beq		1b				@ failed, retry immediately
	dmb						@ successed, required before accessing protected resource
	bx		lr				@ going to access protected resource
2:
	wfe						@ wait other semaphore owners to notify that it has released semaphore
	b		1b				@ wake and retry

	
.global sem_dec_noblock
.align 4
sem_dec_noblock:
1:
	ldrex	r1, [r0]
	cmp		r1, #0			@ test if the semaphore holds the value 0
	beq		2f				@ if it does, return fail immediately 
	sub		r1, r1, #1		@ if not, decrement temporary copy 
	strex	r2, r1, [r0]	@ attempt store-exclusive
	cmp		r2, #1			@ check if store-exclusive failed
	beq		1b				@ failed, retry immediately
	ldr		r0, =success	@ successed,return success
	dmb						@ successed, required before accessing protected resource
	bx		lr				@ going to access protected resource
2:
	ldr		r0, =fail		@ return fail
	dmb
	bx		lr				@ 		

	
.global sem_inc
.align 4
sem_inc:
1:
	ldrex	r1, [r0]
	add		r1, r1, #1		@ increment temporary copy
	strex	r2, r1, [r0]	@ attempt store-exclusive
	cmp		r2, #1			@ check if store-exclusive failed
	beq		1b				@ failed, retry immediately
	dsb						@ successed
	sev						@ notify other waiters that the semaphore has been decremented by 1 	
	bx		lr				@ complete accessing protected resource
	

.global sem_inc_noblock
.align 4
sem_inc_noblock:
1:
	ldrex	r1, [r0]
	add		r1, r1, #1		@ increment temporary copy
	strex	r2, r1, [r0]	@ attempt store-exclusive
	cmp		r2, #1			@ check if store-exclusive failed
	beq		1b				@ failed, retry immediately
	dsb						@ successed	
	bx		lr				@ complete accessing protected resource	

 

.global init_mutex
.align 4
init_mutex:
	ldr 	r0, =mutex_addr
	ldr		r1, =mutex_flag_addr
1:
	ldrex 	r2, [r1]
	cmp		r2, #0			@ test if the flag holds the value 0
	beq		2f				@ if it does, return mutex_addr immediately 
	sub		r2, r2, #1		@ if not, decrement temporary copy 
	strex	r3, r2, [r1]	@ attempt store-exclusive
	cmp		r3, #1			@ check if store-exclusive failed
	beq		1b				@ failed, retry immediately
	ldr		r1, =1
	str		r1, [r0]
	dmb
	bx		lr
2:
	dmb
	bx 		lr


.global init_semaphore
.align 4
init_semaphore:
	ldr		r1, =sem_flag_addr
1:
	ldrex	r2, [r1]
	cmp		r2, #0			@ test if the flag holds the value 0
	beq		2f				@ if it does, return semaphore addr immediately  
	sub		r2, r2, #1		@ if not, decrement temporary copy
	strex	r3, r2, [r1]	@ attempt store-exclusive
	cmp		r3, #1			@ check if store-exclusive failed
	beq		1b				@ failed, retry immediately
	cmp		r0, #0			@ successed, but need to test if the r0 holds the value 0
	beq		3f				@ if it does, return NULL immediately
	ldr		r1, =sem_addr	@ if not, set semaphore the value in r0
	str		r0, [r1]		@ set semaphore the value in r0
	ldr		r0, =sem_addr	@ return sem_addr
	dmb
	bx		lr
2:
	ldr		r0, =sem_addr	@ retrun semaphore
	dmb
	bx 		lr
3:
	ldr		r0, =0			@ return NULL
	dmb					
	bx		lr
