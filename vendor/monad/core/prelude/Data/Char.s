	.att_syntax
	.file	"Data.Char"
	.text
	.globl	__init_Data_Char
	.prefalign	4, .Lfunc_end0, nop
	.type	__init_Data_Char,@function
__init_Data_Char:
	.cfi_startproc
	subq	$72, %rsp
	.cfi_def_cfa_offset 80
	testb	$1, __init_Data_Char_guard(%rip)
	jne	.LBB0_2
	movb	$1, __init_Data_Char_guard(%rip)
	callq	rt_list_empty@PLT
	movq	%rax, (%rsp)
	leaq	.Lfk(%rip), %rdi
	callq	rt_value_keyword@PLT
	movq	(%rsp), %rsi
	movq	%rax, %rdi
	callq	rt_list_cons@PLT
	movq	%rax, 8(%rsp)
	leaq	.Lfk.1(%rip), %rdi
	callq	rt_value_keyword@PLT
	movq	8(%rsp), %rsi
	movq	%rax, %rdi
	callq	rt_list_cons@PLT
	movq	%rax, 16(%rsp)
	leaq	.Lfk.2(%rip), %rdi
	callq	rt_value_keyword@PLT
	movq	16(%rsp), %rsi
	movq	%rax, %rdi
	callq	rt_list_cons@PLT
	movq	%rax, 24(%rsp)
	leaq	.Lfk.3(%rip), %rdi
	callq	rt_value_keyword@PLT
	movq	24(%rsp), %rsi
	movq	%rax, %rdi
	callq	rt_list_cons@PLT
	movq	%rax, 32(%rsp)
	leaq	.Lfk.4(%rip), %rdi
	callq	rt_value_keyword@PLT
	movq	32(%rsp), %rsi
	movq	%rax, %rdi
	callq	rt_list_cons@PLT
	movq	%rax, 40(%rsp)
	leaq	.Lfk.5(%rip), %rdi
	callq	rt_value_keyword@PLT
	movq	40(%rsp), %rsi
	movq	%rax, %rdi
	callq	rt_list_cons@PLT
	movq	%rax, 48(%rsp)
	leaq	.Lfk.6(%rip), %rdi
	callq	rt_value_keyword@PLT
	movq	48(%rsp), %rsi
	movq	%rax, %rdi
	callq	rt_list_cons@PLT
	movq	%rax, 56(%rsp)
	leaq	.Lfk.7(%rip), %rdi
	callq	rt_value_keyword@PLT
	movq	56(%rsp), %rsi
	movq	%rax, %rdi
	callq	rt_list_cons@PLT
	movq	%rax, 64(%rsp)
	leaq	.Lfk.8(%rip), %rdi
	callq	rt_value_keyword@PLT
	movq	64(%rsp), %rsi
	movq	%rax, %rdi
	callq	rt_list_cons@PLT
	movq	%rax, __features__(%rip)
	callq	__init_Data_Bool@PLT
	movq	Data_Char__nul@GOTPCREL(%rip), %rax
	movb	$0, (%rax)
	movq	Data_Char__soh@GOTPCREL(%rip), %rax
	movb	$1, (%rax)
	movq	Data_Char__stx@GOTPCREL(%rip), %rax
	movb	$2, (%rax)
	movq	Data_Char__etx@GOTPCREL(%rip), %rax
	movb	$3, (%rax)
	movq	Data_Char__eot@GOTPCREL(%rip), %rax
	movb	$4, (%rax)
	movq	Data_Char__enq@GOTPCREL(%rip), %rax
	movb	$5, (%rax)
	movq	Data_Char__ack@GOTPCREL(%rip), %rax
	movb	$6, (%rax)
	movq	Data_Char__bel@GOTPCREL(%rip), %rax
	movb	$7, (%rax)
	movq	Data_Char__bs@GOTPCREL(%rip), %rax
	movb	$8, (%rax)
	movq	Data_Char__tab@GOTPCREL(%rip), %rax
	movb	$9, (%rax)
	movq	Data_Char__lf@GOTPCREL(%rip), %rax
	movb	$10, (%rax)
	movq	Data_Char__vt@GOTPCREL(%rip), %rax
	movb	$11, (%rax)
	movq	Data_Char__ff@GOTPCREL(%rip), %rax
	movb	$12, (%rax)
	movq	Data_Char__cr@GOTPCREL(%rip), %rax
	movb	$13, (%rax)
	movq	Data_Char__so@GOTPCREL(%rip), %rax
	movb	$14, (%rax)
	movq	Data_Char__si@GOTPCREL(%rip), %rax
	movb	$15, (%rax)
	movq	Data_Char__dle@GOTPCREL(%rip), %rax
	movb	$16, (%rax)
	movq	Data_Char__dc1@GOTPCREL(%rip), %rax
	movb	$17, (%rax)
	movq	Data_Char__dc2@GOTPCREL(%rip), %rax
	movb	$18, (%rax)
	movq	Data_Char__dc3@GOTPCREL(%rip), %rax
	movb	$19, (%rax)
	movq	Data_Char__dc4@GOTPCREL(%rip), %rax
	movb	$20, (%rax)
	movq	Data_Char__nak@GOTPCREL(%rip), %rax
	movb	$21, (%rax)
	movq	Data_Char__syn@GOTPCREL(%rip), %rax
	movb	$22, (%rax)
	movq	Data_Char__etb@GOTPCREL(%rip), %rax
	movb	$23, (%rax)
	movq	Data_Char__can@GOTPCREL(%rip), %rax
	movb	$24, (%rax)
	movq	Data_Char__em@GOTPCREL(%rip), %rax
	movb	$25, (%rax)
	movq	Data_Char__sub@GOTPCREL(%rip), %rax
	movb	$26, (%rax)
	movq	Data_Char__esc@GOTPCREL(%rip), %rax
	movb	$27, (%rax)
	movq	Data_Char__fs@GOTPCREL(%rip), %rax
	movb	$28, (%rax)
	movq	Data_Char__gs@GOTPCREL(%rip), %rax
	movb	$29, (%rax)
	movq	Data_Char__rs@GOTPCREL(%rip), %rax
	movb	$30, (%rax)
	movq	Data_Char__us@GOTPCREL(%rip), %rax
	movb	$31, (%rax)
	movq	Data_Char__space@GOTPCREL(%rip), %rax
	movb	$32, (%rax)
	movq	Data_Char__del@GOTPCREL(%rip), %rax
	movb	$127, (%rax)
	movq	Data_Char__delta@GOTPCREL(%rip), %rax
	movq	$32, (%rax)
	addq	$72, %rsp
	.cfi_def_cfa_offset 8
	retq
.LBB0_2:
	.cfi_def_cfa_offset 80
	addq	$72, %rsp
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end0:
	.size	__init_Data_Char, .Lfunc_end0-__init_Data_Char
	.cfi_endproc

	.globl	"Data_Char__ascii?"
	.prefalign	4, .Lfunc_end1, nop
	.type	"Data_Char__ascii?",@function
"Data_Char__ascii?":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$32, %rsp
	movb	%dil, %al
	movb	%al, -1(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB1_2
	leaq	.Lprofile_name(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB1_2:
	callq	__monad_live_checkpoint@PLT
	movb	-1(%rbp), %cl
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, -16(%rbp)
	movq	%rax, %rsp
	movb	%cl, (%rax)
	movsbq	(%rax), %rcx
	xorl	%eax, %eax
	cmpq	$0, %rcx
	movb	%al, -2(%rbp)
	jge	.LBB1_4
.LBB1_3:
	movb	-2(%rbp), %al
	testb	$1, %al
	jne	.LBB1_5
	jmp	.LBB1_6
.LBB1_4:
	movq	-16(%rbp), %rax
	movsbq	(%rax), %rax
	cmpq	$127, %rax
	setle	%al
	movb	%al, -2(%rbp)
	jmp	.LBB1_3
.LBB1_5:
	movb	$1, %al
	movb	%al, -17(%rbp)
	jmp	.LBB1_7
.LBB1_6:
	xorl	%eax, %eax
	movb	%al, -17(%rbp)
	jmp	.LBB1_7
.LBB1_7:
	movb	-17(%rbp), %al
	movb	%al, -18(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB1_9
	callq	rt_profile_call_exit@PLT
.LBB1_9:
	movb	-18(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end1:
	.size	"Data_Char__ascii?", .Lfunc_end1-"Data_Char__ascii?"
	.cfi_endproc

	.globl	"Data_Char__non-ascii?"
	.prefalign	4, .Lfunc_end2, nop
	.type	"Data_Char__non-ascii?",@function
"Data_Char__non-ascii?":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$16, %rsp
	movb	%dil, %al
	movb	%al, -1(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB2_2
	leaq	.Lprofile_name.9(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB2_2:
	callq	__monad_live_checkpoint@PLT
	movb	-1(%rbp), %cl
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movb	%cl, (%rax)
	movzbl	(%rax), %edi
	callq	"Data_Char__ascii?"@PLT
	testb	$1, %al
	jne	.LBB2_3
	jmp	.LBB2_4
.LBB2_3:
	xorl	%eax, %eax
	movb	%al, -2(%rbp)
	jmp	.LBB2_5
.LBB2_4:
	movb	$1, %al
	movb	%al, -2(%rbp)
	jmp	.LBB2_5
.LBB2_5:
	movb	-2(%rbp), %al
	movb	%al, -3(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB2_7
	callq	rt_profile_call_exit@PLT
.LBB2_7:
	movb	-3(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end2:
	.size	"Data_Char__non-ascii?", .Lfunc_end2-"Data_Char__non-ascii?"
	.cfi_endproc

	.globl	"Data_Char__lower?"
	.prefalign	4, .Lfunc_end3, nop
	.type	"Data_Char__lower?",@function
"Data_Char__lower?":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$32, %rsp
	movb	%dil, %al
	movb	%al, -1(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB3_2
	leaq	.Lprofile_name.10(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB3_2:
	callq	__monad_live_checkpoint@PLT
	movb	-1(%rbp), %cl
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, -16(%rbp)
	movq	%rax, %rsp
	movb	%cl, (%rax)
	movsbq	(%rax), %rcx
	xorl	%eax, %eax
	cmpq	$97, %rcx
	movb	%al, -2(%rbp)
	jge	.LBB3_4
.LBB3_3:
	movb	-2(%rbp), %al
	testb	$1, %al
	jne	.LBB3_5
	jmp	.LBB3_6
.LBB3_4:
	movq	-16(%rbp), %rax
	movsbq	(%rax), %rax
	cmpq	$122, %rax
	setle	%al
	movb	%al, -2(%rbp)
	jmp	.LBB3_3
.LBB3_5:
	movb	$1, %al
	movb	%al, -17(%rbp)
	jmp	.LBB3_7
.LBB3_6:
	xorl	%eax, %eax
	movb	%al, -17(%rbp)
	jmp	.LBB3_7
.LBB3_7:
	movb	-17(%rbp), %al
	movb	%al, -18(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB3_9
	callq	rt_profile_call_exit@PLT
.LBB3_9:
	movb	-18(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end3:
	.size	"Data_Char__lower?", .Lfunc_end3-"Data_Char__lower?"
	.cfi_endproc

	.globl	"Data_Char__upper?"
	.prefalign	4, .Lfunc_end4, nop
	.type	"Data_Char__upper?",@function
"Data_Char__upper?":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$32, %rsp
	movb	%dil, %al
	movb	%al, -1(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB4_2
	leaq	.Lprofile_name.11(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB4_2:
	callq	__monad_live_checkpoint@PLT
	movb	-1(%rbp), %cl
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, -16(%rbp)
	movq	%rax, %rsp
	movb	%cl, (%rax)
	movsbq	(%rax), %rcx
	xorl	%eax, %eax
	cmpq	$65, %rcx
	movb	%al, -2(%rbp)
	jge	.LBB4_4
.LBB4_3:
	movb	-2(%rbp), %al
	testb	$1, %al
	jne	.LBB4_5
	jmp	.LBB4_6
.LBB4_4:
	movq	-16(%rbp), %rax
	movsbq	(%rax), %rax
	cmpq	$90, %rax
	setle	%al
	movb	%al, -2(%rbp)
	jmp	.LBB4_3
.LBB4_5:
	movb	$1, %al
	movb	%al, -17(%rbp)
	jmp	.LBB4_7
.LBB4_6:
	xorl	%eax, %eax
	movb	%al, -17(%rbp)
	jmp	.LBB4_7
.LBB4_7:
	movb	-17(%rbp), %al
	movb	%al, -18(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB4_9
	callq	rt_profile_call_exit@PLT
.LBB4_9:
	movb	-18(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end4:
	.size	"Data_Char__upper?", .Lfunc_end4-"Data_Char__upper?"
	.cfi_endproc

	.globl	"Data_Char__alpha?"
	.prefalign	4, .Lfunc_end5, nop
	.type	"Data_Char__alpha?",@function
"Data_Char__alpha?":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$32, %rsp
	movb	%dil, %al
	movb	%al, -1(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB5_2
	leaq	.Lprofile_name.12(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB5_2:
	callq	__monad_live_checkpoint@PLT
	movb	-1(%rbp), %cl
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, -16(%rbp)
	movq	%rax, %rsp
	movb	%cl, (%rax)
	movzbl	(%rax), %edi
	callq	"Data_Char__lower?"@PLT
	testb	$1, %al
	jne	.LBB5_3
	jmp	.LBB5_4
.LBB5_3:
	movb	$1, %al
	movb	%al, -17(%rbp)
	jmp	.LBB5_5
.LBB5_4:
	movq	-16(%rbp), %rax
	movzbl	(%rax), %edi
	callq	"Data_Char__upper?"@PLT
	testb	$1, %al
	jne	.LBB5_6
	jmp	.LBB5_7
.LBB5_5:
	movb	-17(%rbp), %al
	movb	%al, -18(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB5_9
	jmp	.LBB5_10
.LBB5_6:
	movb	$1, %al
	movb	%al, -19(%rbp)
	jmp	.LBB5_8
.LBB5_7:
	xorl	%eax, %eax
	movb	%al, -19(%rbp)
	jmp	.LBB5_8
.LBB5_8:
	movb	-19(%rbp), %al
	movb	%al, -17(%rbp)
	jmp	.LBB5_5
.LBB5_9:
	callq	rt_profile_call_exit@PLT
.LBB5_10:
	movb	-18(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end5:
	.size	"Data_Char__alpha?", .Lfunc_end5-"Data_Char__alpha?"
	.cfi_endproc

	.globl	"Data_Char__digit?"
	.prefalign	4, .Lfunc_end6, nop
	.type	"Data_Char__digit?",@function
"Data_Char__digit?":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$32, %rsp
	movb	%dil, %al
	movb	%al, -1(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB6_2
	leaq	.Lprofile_name.13(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB6_2:
	callq	__monad_live_checkpoint@PLT
	movb	-1(%rbp), %cl
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, -16(%rbp)
	movq	%rax, %rsp
	movb	%cl, (%rax)
	movsbq	(%rax), %rcx
	xorl	%eax, %eax
	cmpq	$48, %rcx
	movb	%al, -2(%rbp)
	jge	.LBB6_4
.LBB6_3:
	movb	-2(%rbp), %al
	testb	$1, %al
	jne	.LBB6_5
	jmp	.LBB6_6
.LBB6_4:
	movq	-16(%rbp), %rax
	movsbq	(%rax), %rax
	cmpq	$57, %rax
	setle	%al
	movb	%al, -2(%rbp)
	jmp	.LBB6_3
.LBB6_5:
	movb	$1, %al
	movb	%al, -17(%rbp)
	jmp	.LBB6_7
.LBB6_6:
	xorl	%eax, %eax
	movb	%al, -17(%rbp)
	jmp	.LBB6_7
.LBB6_7:
	movb	-17(%rbp), %al
	movb	%al, -18(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB6_9
	callq	rt_profile_call_exit@PLT
.LBB6_9:
	movb	-18(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end6:
	.size	"Data_Char__digit?", .Lfunc_end6-"Data_Char__digit?"
	.cfi_endproc

	.globl	"Data_Char__byte-digit?"
	.prefalign	4, .Lfunc_end7, nop
	.type	"Data_Char__byte-digit?",@function
"Data_Char__byte-digit?":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$16, %rsp
	movq	%rdi, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB7_2
	leaq	.Lprofile_name.14(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB7_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	movq	(%rax), %rdi
	callq	Data_Char__chr@PLT
	movzbl	%al, %edi
	callq	"Data_Char__digit?"@PLT
	movb	%al, -9(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB7_4
	callq	rt_profile_call_exit@PLT
.LBB7_4:
	movb	-9(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end7:
	.size	"Data_Char__byte-digit?", .Lfunc_end7-"Data_Char__byte-digit?"
	.cfi_endproc

	.globl	"Data_Char__decimal?"
	.prefalign	4, .Lfunc_end8, nop
	.type	"Data_Char__decimal?",@function
"Data_Char__decimal?":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$16, %rsp
	movb	%dil, %al
	movb	%al, -1(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB8_2
	leaq	.Lprofile_name.15(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB8_2:
	callq	__monad_live_checkpoint@PLT
	movb	-1(%rbp), %cl
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movb	%cl, (%rax)
	movzbl	(%rax), %edi
	callq	"Data_Char__digit?"@PLT
	testb	$1, %al
	jne	.LBB8_3
	jmp	.LBB8_4
.LBB8_3:
	movb	$1, %al
	movb	%al, -2(%rbp)
	jmp	.LBB8_5
.LBB8_4:
	xorl	%eax, %eax
	movb	%al, -2(%rbp)
	jmp	.LBB8_5
.LBB8_5:
	movb	-2(%rbp), %al
	movb	%al, -3(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB8_7
	callq	rt_profile_call_exit@PLT
.LBB8_7:
	movb	-3(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end8:
	.size	"Data_Char__decimal?", .Lfunc_end8-"Data_Char__decimal?"
	.cfi_endproc

	.globl	"Data_Char__alnum?"
	.prefalign	4, .Lfunc_end9, nop
	.type	"Data_Char__alnum?",@function
"Data_Char__alnum?":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$32, %rsp
	movb	%dil, %al
	movb	%al, -1(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB9_2
	leaq	.Lprofile_name.16(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB9_2:
	callq	__monad_live_checkpoint@PLT
	movb	-1(%rbp), %cl
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, -16(%rbp)
	movq	%rax, %rsp
	movb	%cl, (%rax)
	movzbl	(%rax), %edi
	callq	"Data_Char__alpha?"@PLT
	testb	$1, %al
	jne	.LBB9_3
	jmp	.LBB9_4
.LBB9_3:
	movb	$1, %al
	movb	%al, -17(%rbp)
	jmp	.LBB9_5
.LBB9_4:
	movq	-16(%rbp), %rax
	movzbl	(%rax), %edi
	callq	"Data_Char__digit?"@PLT
	testb	$1, %al
	jne	.LBB9_6
	jmp	.LBB9_7
.LBB9_5:
	movb	-17(%rbp), %al
	movb	%al, -18(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB9_9
	jmp	.LBB9_10
.LBB9_6:
	movb	$1, %al
	movb	%al, -19(%rbp)
	jmp	.LBB9_8
.LBB9_7:
	xorl	%eax, %eax
	movb	%al, -19(%rbp)
	jmp	.LBB9_8
.LBB9_8:
	movb	-19(%rbp), %al
	movb	%al, -17(%rbp)
	jmp	.LBB9_5
.LBB9_9:
	callq	rt_profile_call_exit@PLT
.LBB9_10:
	movb	-18(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end9:
	.size	"Data_Char__alnum?", .Lfunc_end9-"Data_Char__alnum?"
	.cfi_endproc

	.globl	"Data_Char__space?"
	.prefalign	4, .Lfunc_end10, nop
	.type	"Data_Char__space?",@function
"Data_Char__space?":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$32, %rsp
	movb	%dil, %al
	movb	%al, -1(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB10_2
	leaq	.Lprofile_name.17(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB10_2:
	callq	__monad_live_checkpoint@PLT
	movb	-1(%rbp), %cl
	movq	%rsp, %rax
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movb	%cl, -16(%rax)
	movb	-16(%rax), %al
	addb	$-9, %al
	movzbl	%al, %ecx
	movq	%rcx, -16(%rbp)
	subb	$23, %al
	ja	.LBB10_3
	movq	-16(%rbp), %rcx
	leaq	.LJTI10_0(%rip), %rax
	movslq	(%rax,%rcx,4), %rcx
	addq	%rcx, %rax
	jmpq	*%rax
.LBB10_3:
	xorl	%eax, %eax
	movb	%al, -17(%rbp)
	jmp	.LBB10_4
.LBB10_4:
	movb	-17(%rbp), %al
	movb	%al, -18(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB10_11
	jmp	.LBB10_12
.LBB10_5:
	movb	$1, %al
	movb	%al, -17(%rbp)
	jmp	.LBB10_4
.LBB10_6:
	movb	$1, %al
	movb	%al, -17(%rbp)
	jmp	.LBB10_4
.LBB10_7:
	movb	$1, %al
	movb	%al, -17(%rbp)
	jmp	.LBB10_4
.LBB10_8:
	movb	$1, %al
	movb	%al, -17(%rbp)
	jmp	.LBB10_4
.LBB10_9:
	movb	$1, %al
	movb	%al, -17(%rbp)
	jmp	.LBB10_4
.LBB10_10:
	movb	$1, %al
	movb	%al, -17(%rbp)
	jmp	.LBB10_4
.LBB10_11:
	callq	rt_profile_call_exit@PLT
.LBB10_12:
	movb	-18(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end10:
	.size	"Data_Char__space?", .Lfunc_end10-"Data_Char__space?"
	.cfi_endproc
	.section	.rodata,"a",@progbits
	.p2align	2, 0x0
.LJTI10_0:
	.long	.LBB10_5-.LJTI10_0
	.long	.LBB10_6-.LJTI10_0
	.long	.LBB10_7-.LJTI10_0
	.long	.LBB10_8-.LJTI10_0
	.long	.LBB10_9-.LJTI10_0
	.long	.LBB10_3-.LJTI10_0
	.long	.LBB10_3-.LJTI10_0
	.long	.LBB10_3-.LJTI10_0
	.long	.LBB10_3-.LJTI10_0
	.long	.LBB10_3-.LJTI10_0
	.long	.LBB10_3-.LJTI10_0
	.long	.LBB10_3-.LJTI10_0
	.long	.LBB10_3-.LJTI10_0
	.long	.LBB10_3-.LJTI10_0
	.long	.LBB10_3-.LJTI10_0
	.long	.LBB10_3-.LJTI10_0
	.long	.LBB10_3-.LJTI10_0
	.long	.LBB10_3-.LJTI10_0
	.long	.LBB10_3-.LJTI10_0
	.long	.LBB10_3-.LJTI10_0
	.long	.LBB10_3-.LJTI10_0
	.long	.LBB10_3-.LJTI10_0
	.long	.LBB10_3-.LJTI10_0
	.long	.LBB10_10-.LJTI10_0

	.text
	.globl	"Data_Char__whitespace?"
	.prefalign	4, .Lfunc_end11, nop
	.type	"Data_Char__whitespace?",@function
"Data_Char__whitespace?":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$16, %rsp
	movb	%dil, %al
	movb	%al, -1(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB11_2
	leaq	.Lprofile_name.18(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB11_2:
	callq	__monad_live_checkpoint@PLT
	movb	-1(%rbp), %cl
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movb	%cl, (%rax)
	movzbl	(%rax), %edi
	callq	"Data_Char__space?"@PLT
	testb	$1, %al
	jne	.LBB11_3
	jmp	.LBB11_4
.LBB11_3:
	movb	$1, %al
	movb	%al, -2(%rbp)
	jmp	.LBB11_5
.LBB11_4:
	xorl	%eax, %eax
	movb	%al, -2(%rbp)
	jmp	.LBB11_5
.LBB11_5:
	movb	-2(%rbp), %al
	movb	%al, -3(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB11_7
	callq	rt_profile_call_exit@PLT
.LBB11_7:
	movb	-3(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end11:
	.size	"Data_Char__whitespace?", .Lfunc_end11-"Data_Char__whitespace?"
	.cfi_endproc

	.globl	"Data_Char__blank?"
	.prefalign	4, .Lfunc_end12, nop
	.type	"Data_Char__blank?",@function
"Data_Char__blank?":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$16, %rsp
	movb	%dil, %al
	movb	%al, -1(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB12_2
	leaq	.Lprofile_name.19(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB12_2:
	callq	__monad_live_checkpoint@PLT
	movb	-1(%rbp), %cl
	movq	%rsp, %rax
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movb	%cl, -16(%rax)
	movb	-16(%rax), %al
	movb	%al, -2(%rbp)
	subb	$9, %al
	je	.LBB12_5
	jmp	.LBB12_9
.LBB12_9:
	movb	-2(%rbp), %al
	subb	$32, %al
	je	.LBB12_6
	jmp	.LBB12_3
.LBB12_3:
	xorl	%eax, %eax
	movb	%al, -3(%rbp)
	jmp	.LBB12_4
.LBB12_4:
	movb	-3(%rbp), %al
	movb	%al, -4(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB12_7
	jmp	.LBB12_8
.LBB12_5:
	movb	$1, %al
	movb	%al, -3(%rbp)
	jmp	.LBB12_4
.LBB12_6:
	movb	$1, %al
	movb	%al, -3(%rbp)
	jmp	.LBB12_4
.LBB12_7:
	callq	rt_profile_call_exit@PLT
.LBB12_8:
	movb	-4(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end12:
	.size	"Data_Char__blank?", .Lfunc_end12-"Data_Char__blank?"
	.cfi_endproc

	.globl	"Data_Char__newline?"
	.prefalign	4, .Lfunc_end13, nop
	.type	"Data_Char__newline?",@function
"Data_Char__newline?":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$16, %rsp
	movb	%dil, %al
	movb	%al, -1(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB13_2
	leaq	.Lprofile_name.20(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB13_2:
	callq	__monad_live_checkpoint@PLT
	movb	-1(%rbp), %cl
	movq	%rsp, %rax
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movb	%cl, -16(%rax)
	movb	-16(%rax), %al
	subb	$10, %al
	je	.LBB13_5
	jmp	.LBB13_3
.LBB13_3:
	xorl	%eax, %eax
	movb	%al, -2(%rbp)
	jmp	.LBB13_4
.LBB13_4:
	movb	-2(%rbp), %al
	movb	%al, -3(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB13_6
	jmp	.LBB13_7
.LBB13_5:
	movb	$1, %al
	movb	%al, -2(%rbp)
	jmp	.LBB13_4
.LBB13_6:
	callq	rt_profile_call_exit@PLT
.LBB13_7:
	movb	-3(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end13:
	.size	"Data_Char__newline?", .Lfunc_end13-"Data_Char__newline?"
	.cfi_endproc

	.globl	"Data_Char__linebreak?"
	.prefalign	4, .Lfunc_end14, nop
	.type	"Data_Char__linebreak?",@function
"Data_Char__linebreak?":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$16, %rsp
	movb	%dil, %al
	movb	%al, -1(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB14_2
	leaq	.Lprofile_name.21(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB14_2:
	callq	__monad_live_checkpoint@PLT
	movb	-1(%rbp), %cl
	movq	%rsp, %rax
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movb	%cl, -16(%rax)
	movb	-16(%rax), %al
	movb	%al, -2(%rbp)
	subb	$10, %al
	je	.LBB14_5
	jmp	.LBB14_9
.LBB14_9:
	movb	-2(%rbp), %al
	subb	$13, %al
	je	.LBB14_6
	jmp	.LBB14_3
.LBB14_3:
	xorl	%eax, %eax
	movb	%al, -3(%rbp)
	jmp	.LBB14_4
.LBB14_4:
	movb	-3(%rbp), %al
	movb	%al, -4(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB14_7
	jmp	.LBB14_8
.LBB14_5:
	movb	$1, %al
	movb	%al, -3(%rbp)
	jmp	.LBB14_4
.LBB14_6:
	movb	$1, %al
	movb	%al, -3(%rbp)
	jmp	.LBB14_4
.LBB14_7:
	callq	rt_profile_call_exit@PLT
.LBB14_8:
	movb	-4(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end14:
	.size	"Data_Char__linebreak?", .Lfunc_end14-"Data_Char__linebreak?"
	.cfi_endproc

	.globl	"Data_Char__control?"
	.prefalign	4, .Lfunc_end15, nop
	.type	"Data_Char__control?",@function
"Data_Char__control?":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$32, %rsp
	movb	%dil, %al
	movb	%al, -1(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB15_2
	leaq	.Lprofile_name.22(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB15_2:
	callq	__monad_live_checkpoint@PLT
	movb	-1(%rbp), %cl
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, -16(%rbp)
	movq	%rax, %rsp
	movb	%cl, (%rax)
	movsbq	(%rax), %rax
	cmpq	$32, %rax
	jge	.LBB15_4
	movb	$1, %al
	movb	%al, -17(%rbp)
	jmp	.LBB15_5
.LBB15_4:
	movq	-16(%rbp), %rax
	movb	(%rax), %al
	subb	$127, %al
	je	.LBB15_8
	jmp	.LBB15_6
.LBB15_5:
	movb	-17(%rbp), %al
	movb	%al, -18(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB15_9
	jmp	.LBB15_10
.LBB15_6:
	xorl	%eax, %eax
	movb	%al, -19(%rbp)
	jmp	.LBB15_7
.LBB15_7:
	movb	-19(%rbp), %al
	movb	%al, -17(%rbp)
	jmp	.LBB15_5
.LBB15_8:
	movb	$1, %al
	movb	%al, -19(%rbp)
	jmp	.LBB15_7
.LBB15_9:
	callq	rt_profile_call_exit@PLT
.LBB15_10:
	movb	-18(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end15:
	.size	"Data_Char__control?", .Lfunc_end15-"Data_Char__control?"
	.cfi_endproc

	.globl	"Data_Char__printable?"
	.prefalign	4, .Lfunc_end16, nop
	.type	"Data_Char__printable?",@function
"Data_Char__printable?":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$32, %rsp
	movb	%dil, %al
	movb	%al, -1(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB16_2
	leaq	.Lprofile_name.23(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB16_2:
	callq	__monad_live_checkpoint@PLT
	movb	-1(%rbp), %cl
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, -16(%rbp)
	movq	%rax, %rsp
	movb	%cl, (%rax)
	movsbq	(%rax), %rcx
	xorl	%eax, %eax
	cmpq	$32, %rcx
	movb	%al, -2(%rbp)
	jge	.LBB16_4
.LBB16_3:
	movb	-2(%rbp), %al
	testb	$1, %al
	jne	.LBB16_5
	jmp	.LBB16_6
.LBB16_4:
	movq	-16(%rbp), %rax
	movsbq	(%rax), %rax
	cmpq	$127, %rax
	setl	%al
	movb	%al, -2(%rbp)
	jmp	.LBB16_3
.LBB16_5:
	movb	$1, %al
	movb	%al, -17(%rbp)
	jmp	.LBB16_7
.LBB16_6:
	xorl	%eax, %eax
	movb	%al, -17(%rbp)
	jmp	.LBB16_7
.LBB16_7:
	movb	-17(%rbp), %al
	movb	%al, -18(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB16_9
	callq	rt_profile_call_exit@PLT
.LBB16_9:
	movb	-18(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end16:
	.size	"Data_Char__printable?", .Lfunc_end16-"Data_Char__printable?"
	.cfi_endproc

	.globl	"Data_Char__graph?"
	.prefalign	4, .Lfunc_end17, nop
	.type	"Data_Char__graph?",@function
"Data_Char__graph?":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$32, %rsp
	movb	%dil, %al
	movb	%al, -1(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB17_2
	leaq	.Lprofile_name.24(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB17_2:
	callq	__monad_live_checkpoint@PLT
	movb	-1(%rbp), %cl
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, -16(%rbp)
	movq	%rax, %rsp
	movb	%cl, (%rax)
	movsbq	(%rax), %rcx
	xorl	%eax, %eax
	cmpq	$32, %rcx
	movb	%al, -2(%rbp)
	jg	.LBB17_4
.LBB17_3:
	movb	-2(%rbp), %al
	testb	$1, %al
	jne	.LBB17_5
	jmp	.LBB17_6
.LBB17_4:
	movq	-16(%rbp), %rax
	movsbq	(%rax), %rax
	cmpq	$127, %rax
	setl	%al
	movb	%al, -2(%rbp)
	jmp	.LBB17_3
.LBB17_5:
	movb	$1, %al
	movb	%al, -17(%rbp)
	jmp	.LBB17_7
.LBB17_6:
	xorl	%eax, %eax
	movb	%al, -17(%rbp)
	jmp	.LBB17_7
.LBB17_7:
	movb	-17(%rbp), %al
	movb	%al, -18(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB17_9
	callq	rt_profile_call_exit@PLT
.LBB17_9:
	movb	-18(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end17:
	.size	"Data_Char__graph?", .Lfunc_end17-"Data_Char__graph?"
	.cfi_endproc

	.globl	"Data_Char__punct?"
	.prefalign	4, .Lfunc_end18, nop
	.type	"Data_Char__punct?",@function
"Data_Char__punct?":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$32, %rsp
	movb	%dil, %al
	movb	%al, -1(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB18_2
	leaq	.Lprofile_name.25(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB18_2:
	callq	__monad_live_checkpoint@PLT
	movb	-1(%rbp), %cl
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, -16(%rbp)
	movq	%rax, %rsp
	movb	%cl, (%rax)
	movsbq	(%rax), %rcx
	xorl	%eax, %eax
	cmpq	$33, %rcx
	movb	%al, -2(%rbp)
	jge	.LBB18_4
.LBB18_3:
	movb	-2(%rbp), %al
	testb	$1, %al
	jne	.LBB18_5
	jmp	.LBB18_6
.LBB18_4:
	movq	-16(%rbp), %rax
	movsbq	(%rax), %rax
	cmpq	$47, %rax
	setle	%al
	movb	%al, -2(%rbp)
	jmp	.LBB18_3
.LBB18_5:
	movb	$1, %al
	movb	%al, -17(%rbp)
	jmp	.LBB18_7
.LBB18_6:
	movq	-16(%rbp), %rax
	movsbq	(%rax), %rcx
	xorl	%eax, %eax
	cmpq	$58, %rcx
	movb	%al, -18(%rbp)
	jge	.LBB18_9
	jmp	.LBB18_8
.LBB18_7:
	movb	-17(%rbp), %al
	movb	%al, -19(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB18_23
	jmp	.LBB18_24
.LBB18_8:
	movb	-18(%rbp), %al
	testb	$1, %al
	jne	.LBB18_10
	jmp	.LBB18_11
.LBB18_9:
	movq	-16(%rbp), %rax
	movsbq	(%rax), %rax
	cmpq	$64, %rax
	setle	%al
	movb	%al, -18(%rbp)
	jmp	.LBB18_8
.LBB18_10:
	movb	$1, %al
	movb	%al, -20(%rbp)
	jmp	.LBB18_12
.LBB18_11:
	movq	-16(%rbp), %rax
	movsbq	(%rax), %rcx
	xorl	%eax, %eax
	cmpq	$91, %rcx
	movb	%al, -21(%rbp)
	jge	.LBB18_14
	jmp	.LBB18_13
.LBB18_12:
	movb	-20(%rbp), %al
	movb	%al, -17(%rbp)
	jmp	.LBB18_7
.LBB18_13:
	movb	-21(%rbp), %al
	testb	$1, %al
	jne	.LBB18_15
	jmp	.LBB18_16
.LBB18_14:
	movq	-16(%rbp), %rax
	movsbq	(%rax), %rax
	cmpq	$96, %rax
	setle	%al
	movb	%al, -21(%rbp)
	jmp	.LBB18_13
.LBB18_15:
	movb	$1, %al
	movb	%al, -22(%rbp)
	jmp	.LBB18_17
.LBB18_16:
	movq	-16(%rbp), %rax
	movsbq	(%rax), %rcx
	xorl	%eax, %eax
	cmpq	$123, %rcx
	movb	%al, -23(%rbp)
	jge	.LBB18_19
	jmp	.LBB18_18
.LBB18_17:
	movb	-22(%rbp), %al
	movb	%al, -20(%rbp)
	jmp	.LBB18_12
.LBB18_18:
	movb	-23(%rbp), %al
	testb	$1, %al
	jne	.LBB18_20
	jmp	.LBB18_21
.LBB18_19:
	movq	-16(%rbp), %rax
	movsbq	(%rax), %rax
	cmpq	$126, %rax
	setle	%al
	movb	%al, -23(%rbp)
	jmp	.LBB18_18
.LBB18_20:
	movb	$1, %al
	movb	%al, -24(%rbp)
	jmp	.LBB18_22
.LBB18_21:
	xorl	%eax, %eax
	movb	%al, -24(%rbp)
	jmp	.LBB18_22
.LBB18_22:
	movb	-24(%rbp), %al
	movb	%al, -22(%rbp)
	jmp	.LBB18_17
.LBB18_23:
	callq	rt_profile_call_exit@PLT
.LBB18_24:
	movb	-19(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end18:
	.size	"Data_Char__punct?", .Lfunc_end18-"Data_Char__punct?"
	.cfi_endproc

	.globl	"Data_Char__word?"
	.prefalign	4, .Lfunc_end19, nop
	.type	"Data_Char__word?",@function
"Data_Char__word?":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$32, %rsp
	movb	%dil, %al
	movb	%al, -1(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB19_2
	leaq	.Lprofile_name.26(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB19_2:
	callq	__monad_live_checkpoint@PLT
	movb	-1(%rbp), %cl
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, -16(%rbp)
	movq	%rax, %rsp
	movb	%cl, (%rax)
	movzbl	(%rax), %edi
	callq	"Data_Char__alnum?"@PLT
	testb	$1, %al
	jne	.LBB19_3
	jmp	.LBB19_4
.LBB19_3:
	movb	$1, %al
	movb	%al, -17(%rbp)
	jmp	.LBB19_5
.LBB19_4:
	movq	-16(%rbp), %rax
	movb	(%rax), %al
	subb	$95, %al
	je	.LBB19_8
	jmp	.LBB19_6
.LBB19_5:
	movb	-17(%rbp), %al
	movb	%al, -18(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB19_9
	jmp	.LBB19_10
.LBB19_6:
	xorl	%eax, %eax
	movb	%al, -19(%rbp)
	jmp	.LBB19_7
.LBB19_7:
	movb	-19(%rbp), %al
	movb	%al, -17(%rbp)
	jmp	.LBB19_5
.LBB19_8:
	movb	$1, %al
	movb	%al, -19(%rbp)
	jmp	.LBB19_7
.LBB19_9:
	callq	rt_profile_call_exit@PLT
.LBB19_10:
	movb	-18(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end19:
	.size	"Data_Char__word?", .Lfunc_end19-"Data_Char__word?"
	.cfi_endproc

	.globl	"Data_Char__hex?"
	.prefalign	4, .Lfunc_end20, nop
	.type	"Data_Char__hex?",@function
"Data_Char__hex?":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$32, %rsp
	movb	%dil, %al
	movb	%al, -1(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB20_2
	leaq	.Lprofile_name.27(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB20_2:
	callq	__monad_live_checkpoint@PLT
	movb	-1(%rbp), %cl
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, -16(%rbp)
	movq	%rax, %rsp
	movb	%cl, (%rax)
	movzbl	(%rax), %edi
	callq	"Data_Char__digit?"@PLT
	testb	$1, %al
	jne	.LBB20_3
	jmp	.LBB20_4
.LBB20_3:
	movb	$1, %al
	movb	%al, -17(%rbp)
	jmp	.LBB20_5
.LBB20_4:
	movq	-16(%rbp), %rax
	movsbq	(%rax), %rcx
	xorl	%eax, %eax
	cmpq	$97, %rcx
	movb	%al, -18(%rbp)
	jge	.LBB20_7
	jmp	.LBB20_6
.LBB20_5:
	movb	-17(%rbp), %al
	movb	%al, -19(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB20_16
	jmp	.LBB20_17
.LBB20_6:
	movb	-18(%rbp), %al
	testb	$1, %al
	jne	.LBB20_8
	jmp	.LBB20_9
.LBB20_7:
	movq	-16(%rbp), %rax
	movsbq	(%rax), %rax
	cmpq	$102, %rax
	setle	%al
	movb	%al, -18(%rbp)
	jmp	.LBB20_6
.LBB20_8:
	movb	$1, %al
	movb	%al, -20(%rbp)
	jmp	.LBB20_10
.LBB20_9:
	movq	-16(%rbp), %rax
	movsbq	(%rax), %rcx
	xorl	%eax, %eax
	cmpq	$65, %rcx
	movb	%al, -21(%rbp)
	jge	.LBB20_12
	jmp	.LBB20_11
.LBB20_10:
	movb	-20(%rbp), %al
	movb	%al, -17(%rbp)
	jmp	.LBB20_5
.LBB20_11:
	movb	-21(%rbp), %al
	testb	$1, %al
	jne	.LBB20_13
	jmp	.LBB20_14
.LBB20_12:
	movq	-16(%rbp), %rax
	movsbq	(%rax), %rax
	cmpq	$70, %rax
	setle	%al
	movb	%al, -21(%rbp)
	jmp	.LBB20_11
.LBB20_13:
	movb	$1, %al
	movb	%al, -22(%rbp)
	jmp	.LBB20_15
.LBB20_14:
	xorl	%eax, %eax
	movb	%al, -22(%rbp)
	jmp	.LBB20_15
.LBB20_15:
	movb	-22(%rbp), %al
	movb	%al, -20(%rbp)
	jmp	.LBB20_10
.LBB20_16:
	callq	rt_profile_call_exit@PLT
.LBB20_17:
	movb	-19(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end20:
	.size	"Data_Char__hex?", .Lfunc_end20-"Data_Char__hex?"
	.cfi_endproc

	.globl	"Data_Char__oct?"
	.prefalign	4, .Lfunc_end21, nop
	.type	"Data_Char__oct?",@function
"Data_Char__oct?":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$32, %rsp
	movb	%dil, %al
	movb	%al, -1(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB21_2
	leaq	.Lprofile_name.28(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB21_2:
	callq	__monad_live_checkpoint@PLT
	movb	-1(%rbp), %cl
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, -16(%rbp)
	movq	%rax, %rsp
	movb	%cl, (%rax)
	movsbq	(%rax), %rcx
	xorl	%eax, %eax
	cmpq	$48, %rcx
	movb	%al, -2(%rbp)
	jge	.LBB21_4
.LBB21_3:
	movb	-2(%rbp), %al
	testb	$1, %al
	jne	.LBB21_5
	jmp	.LBB21_6
.LBB21_4:
	movq	-16(%rbp), %rax
	movsbq	(%rax), %rax
	cmpq	$55, %rax
	setle	%al
	movb	%al, -2(%rbp)
	jmp	.LBB21_3
.LBB21_5:
	movb	$1, %al
	movb	%al, -17(%rbp)
	jmp	.LBB21_7
.LBB21_6:
	xorl	%eax, %eax
	movb	%al, -17(%rbp)
	jmp	.LBB21_7
.LBB21_7:
	movb	-17(%rbp), %al
	movb	%al, -18(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB21_9
	callq	rt_profile_call_exit@PLT
.LBB21_9:
	movb	-18(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end21:
	.size	"Data_Char__oct?", .Lfunc_end21-"Data_Char__oct?"
	.cfi_endproc

	.globl	"Data_Char__binary?"
	.prefalign	4, .Lfunc_end22, nop
	.type	"Data_Char__binary?",@function
"Data_Char__binary?":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$16, %rsp
	movb	%dil, %al
	movb	%al, -1(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB22_2
	leaq	.Lprofile_name.29(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB22_2:
	callq	__monad_live_checkpoint@PLT
	movb	-1(%rbp), %cl
	movq	%rsp, %rax
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movb	%cl, -16(%rax)
	movb	-16(%rax), %al
	movb	%al, -2(%rbp)
	subb	$48, %al
	je	.LBB22_5
	jmp	.LBB22_9
.LBB22_9:
	movb	-2(%rbp), %al
	subb	$49, %al
	je	.LBB22_6
	jmp	.LBB22_3
.LBB22_3:
	xorl	%eax, %eax
	movb	%al, -3(%rbp)
	jmp	.LBB22_4
.LBB22_4:
	movb	-3(%rbp), %al
	movb	%al, -4(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB22_7
	jmp	.LBB22_8
.LBB22_5:
	movb	$1, %al
	movb	%al, -3(%rbp)
	jmp	.LBB22_4
.LBB22_6:
	movb	$1, %al
	movb	%al, -3(%rbp)
	jmp	.LBB22_4
.LBB22_7:
	callq	rt_profile_call_exit@PLT
.LBB22_8:
	movb	-4(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end22:
	.size	"Data_Char__binary?", .Lfunc_end22-"Data_Char__binary?"
	.cfi_endproc

	.globl	"Data_Char__base36?"
	.prefalign	4, .Lfunc_end23, nop
	.type	"Data_Char__base36?",@function
"Data_Char__base36?":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$32, %rsp
	movb	%dil, %al
	movb	%al, -1(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB23_2
	leaq	.Lprofile_name.30(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB23_2:
	callq	__monad_live_checkpoint@PLT
	movb	-1(%rbp), %cl
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, -16(%rbp)
	movq	%rax, %rsp
	movb	%cl, (%rax)
	movzbl	(%rax), %edi
	callq	"Data_Char__digit?"@PLT
	testb	$1, %al
	jne	.LBB23_3
	jmp	.LBB23_4
.LBB23_3:
	movb	$1, %al
	movb	%al, -17(%rbp)
	jmp	.LBB23_5
.LBB23_4:
	movq	-16(%rbp), %rax
	movzbl	(%rax), %edi
	callq	"Data_Char__lower?"@PLT
	testb	$1, %al
	jne	.LBB23_6
	jmp	.LBB23_7
.LBB23_5:
	movb	-17(%rbp), %al
	movb	%al, -18(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB23_12
	jmp	.LBB23_13
.LBB23_6:
	movb	$1, %al
	movb	%al, -19(%rbp)
	jmp	.LBB23_8
.LBB23_7:
	movq	-16(%rbp), %rax
	movzbl	(%rax), %edi
	callq	"Data_Char__upper?"@PLT
	testb	$1, %al
	jne	.LBB23_9
	jmp	.LBB23_10
.LBB23_8:
	movb	-19(%rbp), %al
	movb	%al, -17(%rbp)
	jmp	.LBB23_5
.LBB23_9:
	movb	$1, %al
	movb	%al, -20(%rbp)
	jmp	.LBB23_11
.LBB23_10:
	xorl	%eax, %eax
	movb	%al, -20(%rbp)
	jmp	.LBB23_11
.LBB23_11:
	movb	-20(%rbp), %al
	movb	%al, -19(%rbp)
	jmp	.LBB23_8
.LBB23_12:
	callq	rt_profile_call_exit@PLT
.LBB23_13:
	movb	-18(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end23:
	.size	"Data_Char__base36?", .Lfunc_end23-"Data_Char__base36?"
	.cfi_endproc

	.globl	"Data_Char__quote?"
	.prefalign	4, .Lfunc_end24, nop
	.type	"Data_Char__quote?",@function
"Data_Char__quote?":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$16, %rsp
	movb	%dil, %al
	movb	%al, -1(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB24_2
	leaq	.Lprofile_name.31(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB24_2:
	callq	__monad_live_checkpoint@PLT
	movb	-1(%rbp), %cl
	movq	%rsp, %rax
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movb	%cl, -16(%rax)
	movb	-16(%rax), %al
	subb	$34, %al
	je	.LBB24_5
	jmp	.LBB24_3
.LBB24_3:
	xorl	%eax, %eax
	movb	%al, -2(%rbp)
	jmp	.LBB24_4
.LBB24_4:
	movb	-2(%rbp), %al
	movb	%al, -3(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB24_6
	jmp	.LBB24_7
.LBB24_5:
	movb	$1, %al
	movb	%al, -2(%rbp)
	jmp	.LBB24_4
.LBB24_6:
	callq	rt_profile_call_exit@PLT
.LBB24_7:
	movb	-3(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end24:
	.size	"Data_Char__quote?", .Lfunc_end24-"Data_Char__quote?"
	.cfi_endproc

	.globl	"Data_Char__apostrophe?"
	.prefalign	4, .Lfunc_end25, nop
	.type	"Data_Char__apostrophe?",@function
"Data_Char__apostrophe?":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$16, %rsp
	movb	%dil, %al
	movb	%al, -1(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB25_2
	leaq	.Lprofile_name.32(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB25_2:
	callq	__monad_live_checkpoint@PLT
	movb	-1(%rbp), %cl
	movq	%rsp, %rax
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movb	%cl, -16(%rax)
	movb	-16(%rax), %al
	subb	$39, %al
	je	.LBB25_5
	jmp	.LBB25_3
.LBB25_3:
	xorl	%eax, %eax
	movb	%al, -2(%rbp)
	jmp	.LBB25_4
.LBB25_4:
	movb	-2(%rbp), %al
	movb	%al, -3(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB25_6
	jmp	.LBB25_7
.LBB25_5:
	movb	$1, %al
	movb	%al, -2(%rbp)
	jmp	.LBB25_4
.LBB25_6:
	callq	rt_profile_call_exit@PLT
.LBB25_7:
	movb	-3(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end25:
	.size	"Data_Char__apostrophe?", .Lfunc_end25-"Data_Char__apostrophe?"
	.cfi_endproc

	.globl	"Data_Char__backslash?"
	.prefalign	4, .Lfunc_end26, nop
	.type	"Data_Char__backslash?",@function
"Data_Char__backslash?":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$16, %rsp
	movb	%dil, %al
	movb	%al, -1(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB26_2
	leaq	.Lprofile_name.33(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB26_2:
	callq	__monad_live_checkpoint@PLT
	movb	-1(%rbp), %cl
	movq	%rsp, %rax
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movb	%cl, -16(%rax)
	movb	-16(%rax), %al
	subb	$92, %al
	je	.LBB26_5
	jmp	.LBB26_3
.LBB26_3:
	xorl	%eax, %eax
	movb	%al, -2(%rbp)
	jmp	.LBB26_4
.LBB26_4:
	movb	-2(%rbp), %al
	movb	%al, -3(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB26_6
	jmp	.LBB26_7
.LBB26_5:
	movb	$1, %al
	movb	%al, -2(%rbp)
	jmp	.LBB26_4
.LBB26_6:
	callq	rt_profile_call_exit@PLT
.LBB26_7:
	movb	-3(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end26:
	.size	"Data_Char__backslash?", .Lfunc_end26-"Data_Char__backslash?"
	.cfi_endproc

	.globl	"Data_Char__underscore?"
	.prefalign	4, .Lfunc_end27, nop
	.type	"Data_Char__underscore?",@function
"Data_Char__underscore?":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$16, %rsp
	movb	%dil, %al
	movb	%al, -1(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB27_2
	leaq	.Lprofile_name.34(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB27_2:
	callq	__monad_live_checkpoint@PLT
	movb	-1(%rbp), %cl
	movq	%rsp, %rax
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movb	%cl, -16(%rax)
	movb	-16(%rax), %al
	subb	$95, %al
	je	.LBB27_5
	jmp	.LBB27_3
.LBB27_3:
	xorl	%eax, %eax
	movb	%al, -2(%rbp)
	jmp	.LBB27_4
.LBB27_4:
	movb	-2(%rbp), %al
	movb	%al, -3(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB27_6
	jmp	.LBB27_7
.LBB27_5:
	movb	$1, %al
	movb	%al, -2(%rbp)
	jmp	.LBB27_4
.LBB27_6:
	callq	rt_profile_call_exit@PLT
.LBB27_7:
	movb	-3(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end27:
	.size	"Data_Char__underscore?", .Lfunc_end27-"Data_Char__underscore?"
	.cfi_endproc

	.globl	"Data_Char__dash?"
	.prefalign	4, .Lfunc_end28, nop
	.type	"Data_Char__dash?",@function
"Data_Char__dash?":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$16, %rsp
	movb	%dil, %al
	movb	%al, -1(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB28_2
	leaq	.Lprofile_name.35(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB28_2:
	callq	__monad_live_checkpoint@PLT
	movb	-1(%rbp), %cl
	movq	%rsp, %rax
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movb	%cl, -16(%rax)
	movb	-16(%rax), %al
	subb	$45, %al
	je	.LBB28_5
	jmp	.LBB28_3
.LBB28_3:
	xorl	%eax, %eax
	movb	%al, -2(%rbp)
	jmp	.LBB28_4
.LBB28_4:
	movb	-2(%rbp), %al
	movb	%al, -3(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB28_6
	jmp	.LBB28_7
.LBB28_5:
	movb	$1, %al
	movb	%al, -2(%rbp)
	jmp	.LBB28_4
.LBB28_6:
	callq	rt_profile_call_exit@PLT
.LBB28_7:
	movb	-3(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end28:
	.size	"Data_Char__dash?", .Lfunc_end28-"Data_Char__dash?"
	.cfi_endproc

	.globl	"Data_Char__paren-open?"
	.prefalign	4, .Lfunc_end29, nop
	.type	"Data_Char__paren-open?",@function
"Data_Char__paren-open?":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$16, %rsp
	movb	%dil, %al
	movb	%al, -1(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB29_2
	leaq	.Lprofile_name.36(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB29_2:
	callq	__monad_live_checkpoint@PLT
	movb	-1(%rbp), %cl
	movq	%rsp, %rax
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movb	%cl, -16(%rax)
	movb	-16(%rax), %al
	subb	$40, %al
	je	.LBB29_5
	jmp	.LBB29_3
.LBB29_3:
	xorl	%eax, %eax
	movb	%al, -2(%rbp)
	jmp	.LBB29_4
.LBB29_4:
	movb	-2(%rbp), %al
	movb	%al, -3(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB29_6
	jmp	.LBB29_7
.LBB29_5:
	movb	$1, %al
	movb	%al, -2(%rbp)
	jmp	.LBB29_4
.LBB29_6:
	callq	rt_profile_call_exit@PLT
.LBB29_7:
	movb	-3(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end29:
	.size	"Data_Char__paren-open?", .Lfunc_end29-"Data_Char__paren-open?"
	.cfi_endproc

	.globl	"Data_Char__paren-close?"
	.prefalign	4, .Lfunc_end30, nop
	.type	"Data_Char__paren-close?",@function
"Data_Char__paren-close?":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$16, %rsp
	movb	%dil, %al
	movb	%al, -1(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB30_2
	leaq	.Lprofile_name.37(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB30_2:
	callq	__monad_live_checkpoint@PLT
	movb	-1(%rbp), %cl
	movq	%rsp, %rax
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movb	%cl, -16(%rax)
	movb	-16(%rax), %al
	subb	$41, %al
	je	.LBB30_5
	jmp	.LBB30_3
.LBB30_3:
	xorl	%eax, %eax
	movb	%al, -2(%rbp)
	jmp	.LBB30_4
.LBB30_4:
	movb	-2(%rbp), %al
	movb	%al, -3(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB30_6
	jmp	.LBB30_7
.LBB30_5:
	movb	$1, %al
	movb	%al, -2(%rbp)
	jmp	.LBB30_4
.LBB30_6:
	callq	rt_profile_call_exit@PLT
.LBB30_7:
	movb	-3(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end30:
	.size	"Data_Char__paren-close?", .Lfunc_end30-"Data_Char__paren-close?"
	.cfi_endproc

	.globl	"Data_Char__bracket-open?"
	.prefalign	4, .Lfunc_end31, nop
	.type	"Data_Char__bracket-open?",@function
"Data_Char__bracket-open?":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$16, %rsp
	movb	%dil, %al
	movb	%al, -1(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB31_2
	leaq	.Lprofile_name.38(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB31_2:
	callq	__monad_live_checkpoint@PLT
	movb	-1(%rbp), %cl
	movq	%rsp, %rax
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movb	%cl, -16(%rax)
	movb	-16(%rax), %al
	subb	$91, %al
	je	.LBB31_5
	jmp	.LBB31_3
.LBB31_3:
	xorl	%eax, %eax
	movb	%al, -2(%rbp)
	jmp	.LBB31_4
.LBB31_4:
	movb	-2(%rbp), %al
	movb	%al, -3(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB31_6
	jmp	.LBB31_7
.LBB31_5:
	movb	$1, %al
	movb	%al, -2(%rbp)
	jmp	.LBB31_4
.LBB31_6:
	callq	rt_profile_call_exit@PLT
.LBB31_7:
	movb	-3(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end31:
	.size	"Data_Char__bracket-open?", .Lfunc_end31-"Data_Char__bracket-open?"
	.cfi_endproc

	.globl	"Data_Char__bracket-close?"
	.prefalign	4, .Lfunc_end32, nop
	.type	"Data_Char__bracket-close?",@function
"Data_Char__bracket-close?":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$16, %rsp
	movb	%dil, %al
	movb	%al, -1(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB32_2
	leaq	.Lprofile_name.39(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB32_2:
	callq	__monad_live_checkpoint@PLT
	movb	-1(%rbp), %cl
	movq	%rsp, %rax
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movb	%cl, -16(%rax)
	movb	-16(%rax), %al
	subb	$93, %al
	je	.LBB32_5
	jmp	.LBB32_3
.LBB32_3:
	xorl	%eax, %eax
	movb	%al, -2(%rbp)
	jmp	.LBB32_4
.LBB32_4:
	movb	-2(%rbp), %al
	movb	%al, -3(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB32_6
	jmp	.LBB32_7
.LBB32_5:
	movb	$1, %al
	movb	%al, -2(%rbp)
	jmp	.LBB32_4
.LBB32_6:
	callq	rt_profile_call_exit@PLT
.LBB32_7:
	movb	-3(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end32:
	.size	"Data_Char__bracket-close?", .Lfunc_end32-"Data_Char__bracket-close?"
	.cfi_endproc

	.globl	"Data_Char__brace-open?"
	.prefalign	4, .Lfunc_end33, nop
	.type	"Data_Char__brace-open?",@function
"Data_Char__brace-open?":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$16, %rsp
	movb	%dil, %al
	movb	%al, -1(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB33_2
	leaq	.Lprofile_name.40(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB33_2:
	callq	__monad_live_checkpoint@PLT
	movb	-1(%rbp), %cl
	movq	%rsp, %rax
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movb	%cl, -16(%rax)
	movb	-16(%rax), %al
	subb	$123, %al
	je	.LBB33_5
	jmp	.LBB33_3
.LBB33_3:
	xorl	%eax, %eax
	movb	%al, -2(%rbp)
	jmp	.LBB33_4
.LBB33_4:
	movb	-2(%rbp), %al
	movb	%al, -3(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB33_6
	jmp	.LBB33_7
.LBB33_5:
	movb	$1, %al
	movb	%al, -2(%rbp)
	jmp	.LBB33_4
.LBB33_6:
	callq	rt_profile_call_exit@PLT
.LBB33_7:
	movb	-3(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end33:
	.size	"Data_Char__brace-open?", .Lfunc_end33-"Data_Char__brace-open?"
	.cfi_endproc

	.globl	"Data_Char__brace-close?"
	.prefalign	4, .Lfunc_end34, nop
	.type	"Data_Char__brace-close?",@function
"Data_Char__brace-close?":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$16, %rsp
	movb	%dil, %al
	movb	%al, -1(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB34_2
	leaq	.Lprofile_name.41(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB34_2:
	callq	__monad_live_checkpoint@PLT
	movb	-1(%rbp), %cl
	movq	%rsp, %rax
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movb	%cl, -16(%rax)
	movb	-16(%rax), %al
	subb	$125, %al
	je	.LBB34_5
	jmp	.LBB34_3
.LBB34_3:
	xorl	%eax, %eax
	movb	%al, -2(%rbp)
	jmp	.LBB34_4
.LBB34_4:
	movb	-2(%rbp), %al
	movb	%al, -3(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB34_6
	jmp	.LBB34_7
.LBB34_5:
	movb	$1, %al
	movb	%al, -2(%rbp)
	jmp	.LBB34_4
.LBB34_6:
	callq	rt_profile_call_exit@PLT
.LBB34_7:
	movb	-3(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end34:
	.size	"Data_Char__brace-close?", .Lfunc_end34-"Data_Char__brace-close?"
	.cfi_endproc

	.globl	Data_Char__upcase
	.prefalign	4, .Lfunc_end35, nop
	.type	Data_Char__upcase,@function
Data_Char__upcase:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$32, %rsp
	movb	%dil, %al
	movb	%al, -1(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB35_2
	leaq	.Lprofile_name.42(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB35_2:
	callq	__monad_live_checkpoint@PLT
	movb	-1(%rbp), %cl
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, -16(%rbp)
	movq	%rax, %rsp
	movb	%cl, (%rax)
	movsbq	(%rax), %rax
	cmpq	$97, %rax
	jge	.LBB35_4
	movq	-16(%rbp), %rax
	movb	(%rax), %al
	movb	%al, -17(%rbp)
	jmp	.LBB35_5
.LBB35_4:
	movq	-16(%rbp), %rax
	movsbq	(%rax), %rax
	cmpq	$122, %rax
	jg	.LBB35_6
	jmp	.LBB35_7
.LBB35_5:
	movb	-17(%rbp), %al
	movb	%al, -18(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB35_9
	jmp	.LBB35_10
.LBB35_6:
	movq	-16(%rbp), %rax
	movb	(%rax), %al
	movb	%al, -19(%rbp)
	jmp	.LBB35_8
.LBB35_7:
	movq	-16(%rbp), %rax
	movzbl	(%rax), %eax
	movq	Data_Char__delta@GOTPCREL(%rip), %rcx
	subq	(%rcx), %rax
	movb	%al, -19(%rbp)
.LBB35_8:
	movb	-19(%rbp), %al
	movb	%al, -17(%rbp)
	jmp	.LBB35_5
.LBB35_9:
	callq	rt_profile_call_exit@PLT
.LBB35_10:
	movb	-18(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end35:
	.size	Data_Char__upcase, .Lfunc_end35-Data_Char__upcase
	.cfi_endproc

	.globl	Data_Char__downcase
	.prefalign	4, .Lfunc_end36, nop
	.type	Data_Char__downcase,@function
Data_Char__downcase:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$32, %rsp
	movb	%dil, %al
	movb	%al, -1(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB36_2
	leaq	.Lprofile_name.43(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB36_2:
	callq	__monad_live_checkpoint@PLT
	movb	-1(%rbp), %cl
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, -16(%rbp)
	movq	%rax, %rsp
	movb	%cl, (%rax)
	movsbq	(%rax), %rax
	cmpq	$65, %rax
	jge	.LBB36_4
	movq	-16(%rbp), %rax
	movb	(%rax), %al
	movb	%al, -17(%rbp)
	jmp	.LBB36_5
.LBB36_4:
	movq	-16(%rbp), %rax
	movsbq	(%rax), %rax
	cmpq	$90, %rax
	jg	.LBB36_6
	jmp	.LBB36_7
.LBB36_5:
	movb	-17(%rbp), %al
	movb	%al, -18(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB36_9
	jmp	.LBB36_10
.LBB36_6:
	movq	-16(%rbp), %rax
	movb	(%rax), %al
	movb	%al, -19(%rbp)
	jmp	.LBB36_8
.LBB36_7:
	movq	-16(%rbp), %rax
	movzbl	(%rax), %eax
	movq	Data_Char__delta@GOTPCREL(%rip), %rcx
	addq	(%rcx), %rax
	movb	%al, -19(%rbp)
.LBB36_8:
	movb	-19(%rbp), %al
	movb	%al, -17(%rbp)
	jmp	.LBB36_5
.LBB36_9:
	callq	rt_profile_call_exit@PLT
.LBB36_10:
	movb	-18(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end36:
	.size	Data_Char__downcase, .Lfunc_end36-Data_Char__downcase
	.cfi_endproc

	.globl	"Data_Char__toggle-case"
	.prefalign	4, .Lfunc_end37, nop
	.type	"Data_Char__toggle-case",@function
"Data_Char__toggle-case":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$32, %rsp
	movb	%dil, %al
	movb	%al, -1(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB37_2
	leaq	.Lprofile_name.44(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB37_2:
	callq	__monad_live_checkpoint@PLT
	movb	-1(%rbp), %cl
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, -16(%rbp)
	movq	%rax, %rsp
	movb	%cl, (%rax)
	movsbq	(%rax), %rax
	cmpq	$65, %rax
	jge	.LBB37_4
	movq	-16(%rbp), %rax
	movb	(%rax), %al
	movb	%al, -17(%rbp)
	jmp	.LBB37_5
.LBB37_4:
	movq	-16(%rbp), %rax
	movsbq	(%rax), %rax
	cmpq	$90, %rax
	jle	.LBB37_6
	jmp	.LBB37_7
.LBB37_5:
	movb	-17(%rbp), %al
	movb	%al, -18(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB37_15
	jmp	.LBB37_16
.LBB37_6:
	movq	-16(%rbp), %rax
	movzbl	(%rax), %edi
	callq	Data_Char__downcase@PLT
	movb	%al, -19(%rbp)
	jmp	.LBB37_8
.LBB37_7:
	movq	-16(%rbp), %rax
	movsbq	(%rax), %rax
	cmpq	$97, %rax
	jl	.LBB37_9
	jmp	.LBB37_10
.LBB37_8:
	movb	-19(%rbp), %al
	movb	%al, -17(%rbp)
	jmp	.LBB37_5
.LBB37_9:
	movq	-16(%rbp), %rax
	movb	(%rax), %al
	movb	%al, -20(%rbp)
	jmp	.LBB37_11
.LBB37_10:
	movq	-16(%rbp), %rax
	movsbq	(%rax), %rax
	cmpq	$122, %rax
	jle	.LBB37_12
	jmp	.LBB37_13
.LBB37_11:
	movb	-20(%rbp), %al
	movb	%al, -19(%rbp)
	jmp	.LBB37_8
.LBB37_12:
	movq	-16(%rbp), %rax
	movzbl	(%rax), %edi
	callq	Data_Char__upcase@PLT
	movb	%al, -21(%rbp)
	jmp	.LBB37_14
.LBB37_13:
	movq	-16(%rbp), %rax
	movb	(%rax), %al
	movb	%al, -21(%rbp)
.LBB37_14:
	movb	-21(%rbp), %al
	movb	%al, -20(%rbp)
	jmp	.LBB37_11
.LBB37_15:
	callq	rt_profile_call_exit@PLT
.LBB37_16:
	movb	-18(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end37:
	.size	"Data_Char__toggle-case", .Lfunc_end37-"Data_Char__toggle-case"
	.cfi_endproc

	.globl	Data_Char__ord
	.prefalign	4, .Lfunc_end38, nop
	.type	Data_Char__ord,@function
Data_Char__ord:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$16, %rsp
	movb	%dil, %al
	movb	%al, -1(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB38_2
	leaq	.Lprofile_name.45(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB38_2:
	callq	__monad_live_checkpoint@PLT
	movb	-1(%rbp), %cl
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movb	%cl, (%rax)
	movzbl	(%rax), %eax
	movq	%rax, -16(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB38_4
	callq	rt_profile_call_exit@PLT
.LBB38_4:
	movq	-16(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end38:
	.size	Data_Char__ord, .Lfunc_end38-Data_Char__ord
	.cfi_endproc

	.globl	Data_Char__chr
	.prefalign	4, .Lfunc_end39, nop
	.type	Data_Char__chr,@function
Data_Char__chr:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$16, %rsp
	movq	%rdi, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB39_2
	leaq	.Lprofile_name.46(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB39_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	movq	(%rax), %rax
	movb	%al, -9(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB39_4
	callq	rt_profile_call_exit@PLT
.LBB39_4:
	movb	-9(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end39:
	.size	Data_Char__chr, .Lfunc_end39-Data_Char__chr
	.cfi_endproc

	.globl	"Data_Char__char->byte"
	.prefalign	4, .Lfunc_end40, nop
	.type	"Data_Char__char->byte",@function
"Data_Char__char->byte":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$16, %rsp
	movb	%dil, %al
	movb	%al, -1(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB40_2
	leaq	.Lprofile_name.47(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB40_2:
	callq	__monad_live_checkpoint@PLT
	movb	-1(%rbp), %cl
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movb	%cl, (%rax)
	movzbl	(%rax), %eax
	movq	%rax, -16(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB40_4
	callq	rt_profile_call_exit@PLT
.LBB40_4:
	movq	-16(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end40:
	.size	"Data_Char__char->byte", .Lfunc_end40-"Data_Char__char->byte"
	.cfi_endproc

	.globl	"Data_Char__byte->char"
	.prefalign	4, .Lfunc_end41, nop
	.type	"Data_Char__byte->char",@function
"Data_Char__byte->char":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$16, %rsp
	movq	%rdi, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB41_2
	leaq	.Lprofile_name.48(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB41_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	movq	(%rax), %rax
	movb	%al, -9(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB41_4
	callq	rt_profile_call_exit@PLT
.LBB41_4:
	movb	-9(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end41:
	.size	"Data_Char__byte->char", .Lfunc_end41-"Data_Char__byte->char"
	.cfi_endproc

	.globl	"Data_Char__digit->int"
	.prefalign	4, .Lfunc_end42, nop
	.type	"Data_Char__digit->int",@function
"Data_Char__digit->int":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$32, %rsp
	movb	%dil, %al
	movb	%al, -1(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB42_2
	leaq	.Lprofile_name.49(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB42_2:
	callq	__monad_live_checkpoint@PLT
	movb	-1(%rbp), %cl
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, -16(%rbp)
	movq	%rax, %rsp
	movb	%cl, (%rax)
	movzbl	(%rax), %edi
	callq	"Data_Char__digit?"@PLT
	testb	$1, %al
	jne	.LBB42_3
	jmp	.LBB42_4
.LBB42_3:
	movq	-16(%rbp), %rax
	movzbl	(%rax), %eax
	movl	%eax, %edi
	subq	$48, %rdi
	callq	rt_value_int@PLT
	movq	%rax, -24(%rbp)
	jmp	.LBB42_5
.LBB42_4:
	leaq	.Lerror_source(%rip), %rdi
	movl	$419, %esi
	movl	$104, %edx
	leaq	.L__monad_str_lit(%rip), %rcx
	callq	__monad_runtime_error@PLT
.LBB42_5:
	movq	-24(%rbp), %rdi
	callq	rt_unbox_int@PLT
	movq	%rax, -32(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB42_7
	callq	rt_profile_call_exit@PLT
.LBB42_7:
	movq	-32(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end42:
	.size	"Data_Char__digit->int", .Lfunc_end42-"Data_Char__digit->int"
	.cfi_endproc

	.globl	"Data_Char__int->digit"
	.prefalign	4, .Lfunc_end43, nop
	.type	"Data_Char__int->digit",@function
"Data_Char__int->digit":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$48, %rsp
	movq	%rdi, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB43_2
	leaq	.Lprofile_name.50(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB43_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rax
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -24(%rbp)
	movq	%rcx, %rsp
	movq	%rax, (%rcx)
	xorl	%eax, %eax
	cmpq	$0, (%rcx)
	movb	%al, -9(%rbp)
	jge	.LBB43_4
.LBB43_3:
	movb	-9(%rbp), %al
	testb	$1, %al
	jne	.LBB43_5
	jmp	.LBB43_6
.LBB43_4:
	movq	-24(%rbp), %rax
	cmpq	$9, (%rax)
	setle	%al
	movb	%al, -9(%rbp)
	jmp	.LBB43_3
.LBB43_5:
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	addq	$48, %rdi
	callq	rt_value_int@PLT
	movq	%rax, -32(%rbp)
	jmp	.LBB43_7
.LBB43_6:
	leaq	.Lerror_source.52(%rip), %rdi
	movl	$425, %esi
	movl	$117, %edx
	leaq	.L__monad_str_lit.51(%rip), %rcx
	callq	__monad_runtime_error@PLT
.LBB43_7:
	movq	-32(%rbp), %rdi
	callq	rt_unbox_int@PLT
	movb	%al, -33(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB43_9
	callq	rt_profile_call_exit@PLT
.LBB43_9:
	movb	-33(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end43:
	.size	"Data_Char__int->digit", .Lfunc_end43-"Data_Char__int->digit"
	.cfi_endproc

	.globl	"Data_Char__hex-digit->int"
	.prefalign	4, .Lfunc_end44, nop
	.type	"Data_Char__hex-digit->int",@function
"Data_Char__hex-digit->int":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$64, %rsp
	movb	%dil, %al
	movb	%al, -1(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB44_2
	leaq	.Lprofile_name.53(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB44_2:
	callq	__monad_live_checkpoint@PLT
	movb	-1(%rbp), %cl
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, -16(%rbp)
	movq	%rax, %rsp
	movb	%cl, (%rax)
	movsbq	(%rax), %rcx
	xorl	%eax, %eax
	cmpq	$48, %rcx
	movb	%al, -2(%rbp)
	jge	.LBB44_4
.LBB44_3:
	movb	-2(%rbp), %al
	testb	$1, %al
	jne	.LBB44_5
	jmp	.LBB44_6
.LBB44_4:
	movq	-16(%rbp), %rax
	movsbq	(%rax), %rax
	cmpq	$57, %rax
	setle	%al
	movb	%al, -2(%rbp)
	jmp	.LBB44_3
.LBB44_5:
	movq	-16(%rbp), %rax
	movzbl	(%rax), %eax
	movl	%eax, %edi
	subq	$48, %rdi
	callq	rt_value_int@PLT
	movq	%rax, -24(%rbp)
	jmp	.LBB44_7
.LBB44_6:
	movq	-16(%rbp), %rax
	movsbq	(%rax), %rcx
	xorl	%eax, %eax
	cmpq	$97, %rcx
	movb	%al, -25(%rbp)
	jge	.LBB44_9
	jmp	.LBB44_8
.LBB44_7:
	movq	-24(%rbp), %rdi
	callq	rt_unbox_int@PLT
	movq	%rax, -40(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB44_18
	jmp	.LBB44_19
.LBB44_8:
	movb	-25(%rbp), %al
	testb	$1, %al
	jne	.LBB44_10
	jmp	.LBB44_11
.LBB44_9:
	movq	-16(%rbp), %rax
	movsbq	(%rax), %rax
	cmpq	$102, %rax
	setle	%al
	movb	%al, -25(%rbp)
	jmp	.LBB44_8
.LBB44_10:
	movq	-16(%rbp), %rax
	movzbl	(%rax), %eax
	movl	%eax, %edi
	addq	$10, %rdi
	subq	$97, %rdi
	callq	rt_value_int@PLT
	movq	%rax, -48(%rbp)
	jmp	.LBB44_12
.LBB44_11:
	movq	-16(%rbp), %rax
	movsbq	(%rax), %rcx
	xorl	%eax, %eax
	cmpq	$65, %rcx
	movb	%al, -49(%rbp)
	jge	.LBB44_14
	jmp	.LBB44_13
.LBB44_12:
	movq	-48(%rbp), %rax
	movq	%rax, -24(%rbp)
	jmp	.LBB44_7
.LBB44_13:
	movb	-49(%rbp), %al
	testb	$1, %al
	jne	.LBB44_15
	jmp	.LBB44_16
.LBB44_14:
	movq	-16(%rbp), %rax
	movsbq	(%rax), %rax
	cmpq	$70, %rax
	setle	%al
	movb	%al, -49(%rbp)
	jmp	.LBB44_13
.LBB44_15:
	movq	-16(%rbp), %rax
	movzbl	(%rax), %eax
	movl	%eax, %edi
	addq	$10, %rdi
	subq	$65, %rdi
	callq	rt_value_int@PLT
	movq	%rax, -64(%rbp)
	jmp	.LBB44_17
.LBB44_16:
	leaq	.Lerror_source.55(%rip), %rdi
	movl	$433, %esi
	movl	$237, %edx
	leaq	.L__monad_str_lit.54(%rip), %rcx
	callq	__monad_runtime_error@PLT
.LBB44_17:
	movq	-64(%rbp), %rax
	movq	%rax, -48(%rbp)
	jmp	.LBB44_12
.LBB44_18:
	callq	rt_profile_call_exit@PLT
.LBB44_19:
	movq	-40(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end44:
	.size	"Data_Char__hex-digit->int", .Lfunc_end44-"Data_Char__hex-digit->int"
	.cfi_endproc

	.globl	"Data_Char__int->hex-digit"
	.prefalign	4, .Lfunc_end45, nop
	.type	"Data_Char__int->hex-digit",@function
"Data_Char__int->hex-digit":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$48, %rsp
	movq	%rdi, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB45_2
	leaq	.Lprofile_name.56(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB45_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rax
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -24(%rbp)
	movq	%rcx, %rsp
	movq	%rax, (%rcx)
	xorl	%eax, %eax
	cmpq	$0, (%rcx)
	movb	%al, -9(%rbp)
	jge	.LBB45_4
.LBB45_3:
	movb	-9(%rbp), %al
	testb	$1, %al
	jne	.LBB45_5
	jmp	.LBB45_6
.LBB45_4:
	movq	-24(%rbp), %rax
	cmpq	$9, (%rax)
	setle	%al
	movb	%al, -9(%rbp)
	jmp	.LBB45_3
.LBB45_5:
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	addq	$48, %rdi
	callq	rt_value_int@PLT
	movq	%rax, -32(%rbp)
	jmp	.LBB45_7
.LBB45_6:
	movq	-24(%rbp), %rcx
	xorl	%eax, %eax
	cmpq	$10, (%rcx)
	movb	%al, -33(%rbp)
	jge	.LBB45_9
	jmp	.LBB45_8
.LBB45_7:
	movq	-32(%rbp), %rdi
	callq	rt_unbox_int@PLT
	movb	%al, -34(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB45_13
	jmp	.LBB45_14
.LBB45_8:
	movb	-33(%rbp), %al
	testb	$1, %al
	jne	.LBB45_10
	jmp	.LBB45_11
.LBB45_9:
	movq	-24(%rbp), %rax
	cmpq	$15, (%rax)
	setle	%al
	movb	%al, -33(%rbp)
	jmp	.LBB45_8
.LBB45_10:
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	subq	$10, %rdi
	addq	$97, %rdi
	callq	rt_value_int@PLT
	movq	%rax, -48(%rbp)
	jmp	.LBB45_12
.LBB45_11:
	leaq	.Lerror_source.58(%rip), %rdi
	movl	$440, %esi
	movl	$172, %edx
	leaq	.L__monad_str_lit.57(%rip), %rcx
	callq	__monad_runtime_error@PLT
.LBB45_12:
	movq	-48(%rbp), %rax
	movq	%rax, -32(%rbp)
	jmp	.LBB45_7
.LBB45_13:
	callq	rt_profile_call_exit@PLT
.LBB45_14:
	movb	-34(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end45:
	.size	"Data_Char__int->hex-digit", .Lfunc_end45-"Data_Char__int->hex-digit"
	.cfi_endproc

	.globl	"Data_Char__base36-digit->int"
	.prefalign	4, .Lfunc_end46, nop
	.type	"Data_Char__base36-digit->int",@function
"Data_Char__base36-digit->int":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$48, %rsp
	movb	%dil, %al
	movb	%al, -1(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB46_2
	leaq	.Lprofile_name.59(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB46_2:
	callq	__monad_live_checkpoint@PLT
	movb	-1(%rbp), %cl
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, -16(%rbp)
	movq	%rax, %rsp
	movb	%cl, (%rax)
	movzbl	(%rax), %edi
	callq	"Data_Char__digit?"@PLT
	testb	$1, %al
	jne	.LBB46_3
	jmp	.LBB46_4
.LBB46_3:
	movq	-16(%rbp), %rax
	movzbl	(%rax), %eax
	movl	%eax, %edi
	subq	$48, %rdi
	callq	rt_value_int@PLT
	movq	%rax, -24(%rbp)
	jmp	.LBB46_5
.LBB46_4:
	movq	-16(%rbp), %rax
	movzbl	(%rax), %edi
	callq	"Data_Char__lower?"@PLT
	testb	$1, %al
	jne	.LBB46_6
	jmp	.LBB46_7
.LBB46_5:
	movq	-24(%rbp), %rdi
	callq	rt_unbox_int@PLT
	movq	%rax, -32(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB46_12
	jmp	.LBB46_13
.LBB46_6:
	movq	-16(%rbp), %rax
	movzbl	(%rax), %eax
	movl	%eax, %edi
	addq	$10, %rdi
	subq	$97, %rdi
	callq	rt_value_int@PLT
	movq	%rax, -40(%rbp)
	jmp	.LBB46_8
.LBB46_7:
	movq	-16(%rbp), %rax
	movzbl	(%rax), %edi
	callq	"Data_Char__upper?"@PLT
	testb	$1, %al
	jne	.LBB46_9
	jmp	.LBB46_10
.LBB46_8:
	movq	-40(%rbp), %rax
	movq	%rax, -24(%rbp)
	jmp	.LBB46_5
.LBB46_9:
	movq	-16(%rbp), %rax
	movzbl	(%rax), %eax
	movl	%eax, %edi
	addq	$10, %rdi
	subq	$65, %rdi
	callq	rt_value_int@PLT
	movq	%rax, -48(%rbp)
	jmp	.LBB46_11
.LBB46_10:
	leaq	.Lerror_source.61(%rip), %rdi
	movl	$448, %esi
	movl	$183, %edx
	leaq	.L__monad_str_lit.60(%rip), %rcx
	callq	__monad_runtime_error@PLT
.LBB46_11:
	movq	-48(%rbp), %rax
	movq	%rax, -40(%rbp)
	jmp	.LBB46_8
.LBB46_12:
	callq	rt_profile_call_exit@PLT
.LBB46_13:
	movq	-32(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end46:
	.size	"Data_Char__base36-digit->int", .Lfunc_end46-"Data_Char__base36-digit->int"
	.cfi_endproc

	.globl	"Data_Char__int->base36-digit"
	.prefalign	4, .Lfunc_end47, nop
	.type	"Data_Char__int->base36-digit",@function
"Data_Char__int->base36-digit":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$48, %rsp
	movq	%rdi, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB47_2
	leaq	.Lprofile_name.62(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB47_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rax
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -24(%rbp)
	movq	%rcx, %rsp
	movq	%rax, (%rcx)
	xorl	%eax, %eax
	cmpq	$0, (%rcx)
	movb	%al, -9(%rbp)
	jge	.LBB47_4
.LBB47_3:
	movb	-9(%rbp), %al
	testb	$1, %al
	jne	.LBB47_5
	jmp	.LBB47_6
.LBB47_4:
	movq	-24(%rbp), %rax
	cmpq	$9, (%rax)
	setle	%al
	movb	%al, -9(%rbp)
	jmp	.LBB47_3
.LBB47_5:
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	addq	$48, %rdi
	callq	rt_value_int@PLT
	movq	%rax, -32(%rbp)
	jmp	.LBB47_7
.LBB47_6:
	movq	-24(%rbp), %rcx
	xorl	%eax, %eax
	cmpq	$10, (%rcx)
	movb	%al, -33(%rbp)
	jge	.LBB47_9
	jmp	.LBB47_8
.LBB47_7:
	movq	-32(%rbp), %rdi
	callq	rt_unbox_int@PLT
	movb	%al, -34(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB47_13
	jmp	.LBB47_14
.LBB47_8:
	movb	-33(%rbp), %al
	testb	$1, %al
	jne	.LBB47_10
	jmp	.LBB47_11
.LBB47_9:
	movq	-24(%rbp), %rax
	cmpq	$35, (%rax)
	setle	%al
	movb	%al, -33(%rbp)
	jmp	.LBB47_8
.LBB47_10:
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	subq	$10, %rdi
	addq	$97, %rdi
	callq	rt_value_int@PLT
	movq	%rax, -48(%rbp)
	jmp	.LBB47_12
.LBB47_11:
	leaq	.Lerror_source.64(%rip), %rdi
	movl	$455, %esi
	movl	$175, %edx
	leaq	.L__monad_str_lit.63(%rip), %rcx
	callq	__monad_runtime_error@PLT
.LBB47_12:
	movq	-48(%rbp), %rax
	movq	%rax, -32(%rbp)
	jmp	.LBB47_7
.LBB47_13:
	callq	rt_profile_call_exit@PLT
.LBB47_14:
	movb	-34(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end47:
	.size	"Data_Char__int->base36-digit", .Lfunc_end47-"Data_Char__int->base36-digit"
	.cfi_endproc

	.globl	"Data_Char__lower-index"
	.prefalign	4, .Lfunc_end48, nop
	.type	"Data_Char__lower-index",@function
"Data_Char__lower-index":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$32, %rsp
	movb	%dil, %al
	movb	%al, -1(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB48_2
	leaq	.Lprofile_name.65(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB48_2:
	callq	__monad_live_checkpoint@PLT
	movb	-1(%rbp), %cl
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, -16(%rbp)
	movq	%rax, %rsp
	movb	%cl, (%rax)
	movzbl	(%rax), %edi
	callq	"Data_Char__lower?"@PLT
	testb	$1, %al
	jne	.LBB48_3
	jmp	.LBB48_4
.LBB48_3:
	movq	-16(%rbp), %rax
	movzbl	(%rax), %eax
	movl	%eax, %edi
	subq	$97, %rdi
	callq	rt_value_int@PLT
	movq	%rax, -24(%rbp)
	jmp	.LBB48_5
.LBB48_4:
	leaq	.Lerror_source.67(%rip), %rdi
	movl	$461, %esi
	movl	$105, %edx
	leaq	.L__monad_str_lit.66(%rip), %rcx
	callq	__monad_runtime_error@PLT
.LBB48_5:
	movq	-24(%rbp), %rdi
	callq	rt_unbox_int@PLT
	movq	%rax, -32(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB48_7
	callq	rt_profile_call_exit@PLT
.LBB48_7:
	movq	-32(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end48:
	.size	"Data_Char__lower-index", .Lfunc_end48-"Data_Char__lower-index"
	.cfi_endproc

	.globl	"Data_Char__upper-index"
	.prefalign	4, .Lfunc_end49, nop
	.type	"Data_Char__upper-index",@function
"Data_Char__upper-index":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$32, %rsp
	movb	%dil, %al
	movb	%al, -1(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB49_2
	leaq	.Lprofile_name.68(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB49_2:
	callq	__monad_live_checkpoint@PLT
	movb	-1(%rbp), %cl
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, -16(%rbp)
	movq	%rax, %rsp
	movb	%cl, (%rax)
	movzbl	(%rax), %edi
	callq	"Data_Char__upper?"@PLT
	testb	$1, %al
	jne	.LBB49_3
	jmp	.LBB49_4
.LBB49_3:
	movq	-16(%rbp), %rax
	movzbl	(%rax), %eax
	movl	%eax, %edi
	subq	$65, %rdi
	callq	rt_value_int@PLT
	movq	%rax, -24(%rbp)
	jmp	.LBB49_5
.LBB49_4:
	leaq	.Lerror_source.70(%rip), %rdi
	movl	$467, %esi
	movl	$105, %edx
	leaq	.L__monad_str_lit.69(%rip), %rcx
	callq	__monad_runtime_error@PLT
.LBB49_5:
	movq	-24(%rbp), %rdi
	callq	rt_unbox_int@PLT
	movq	%rax, -32(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB49_7
	callq	rt_profile_call_exit@PLT
.LBB49_7:
	movq	-32(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end49:
	.size	"Data_Char__upper-index", .Lfunc_end49-"Data_Char__upper-index"
	.cfi_endproc

	.globl	"Data_Char__letter-index"
	.prefalign	4, .Lfunc_end50, nop
	.type	"Data_Char__letter-index",@function
"Data_Char__letter-index":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$48, %rsp
	movb	%dil, %al
	movb	%al, -1(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB50_2
	leaq	.Lprofile_name.71(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB50_2:
	callq	__monad_live_checkpoint@PLT
	movb	-1(%rbp), %cl
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, -16(%rbp)
	movq	%rax, %rsp
	movb	%cl, (%rax)
	movzbl	(%rax), %edi
	callq	"Data_Char__lower?"@PLT
	testb	$1, %al
	jne	.LBB50_3
	jmp	.LBB50_4
.LBB50_3:
	movq	-16(%rbp), %rax
	movzbl	(%rax), %edi
	callq	"Data_Char__lower-index"@PLT
	movq	%rax, %rdi
	callq	rt_value_int@PLT
	movq	%rax, -24(%rbp)
	jmp	.LBB50_5
.LBB50_4:
	movq	-16(%rbp), %rax
	movzbl	(%rax), %edi
	callq	"Data_Char__upper?"@PLT
	testb	$1, %al
	jne	.LBB50_6
	jmp	.LBB50_7
.LBB50_5:
	movq	-24(%rbp), %rdi
	callq	rt_unbox_int@PLT
	movq	%rax, -32(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB50_9
	jmp	.LBB50_10
.LBB50_6:
	movq	-16(%rbp), %rax
	movzbl	(%rax), %edi
	callq	"Data_Char__upper-index"@PLT
	movq	%rax, %rdi
	callq	rt_value_int@PLT
	movq	%rax, -40(%rbp)
	jmp	.LBB50_8
.LBB50_7:
	leaq	.Lerror_source.73(%rip), %rdi
	movl	$474, %esi
	movl	$145, %edx
	leaq	.L__monad_str_lit.72(%rip), %rcx
	callq	__monad_runtime_error@PLT
.LBB50_8:
	movq	-40(%rbp), %rax
	movq	%rax, -24(%rbp)
	jmp	.LBB50_5
.LBB50_9:
	callq	rt_profile_call_exit@PLT
.LBB50_10:
	movq	-32(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end50:
	.size	"Data_Char__letter-index", .Lfunc_end50-"Data_Char__letter-index"
	.cfi_endproc

	.globl	"Data_Char__index->lower"
	.prefalign	4, .Lfunc_end51, nop
	.type	"Data_Char__index->lower",@function
"Data_Char__index->lower":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$48, %rsp
	movq	%rdi, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB51_2
	leaq	.Lprofile_name.74(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB51_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rax
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -24(%rbp)
	movq	%rcx, %rsp
	movq	%rax, (%rcx)
	xorl	%eax, %eax
	cmpq	$0, (%rcx)
	movb	%al, -9(%rbp)
	jge	.LBB51_4
.LBB51_3:
	movb	-9(%rbp), %al
	testb	$1, %al
	jne	.LBB51_5
	jmp	.LBB51_6
.LBB51_4:
	movq	-24(%rbp), %rax
	cmpq	$25, (%rax)
	setle	%al
	movb	%al, -9(%rbp)
	jmp	.LBB51_3
.LBB51_5:
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	addq	$97, %rdi
	callq	rt_value_int@PLT
	movq	%rax, -32(%rbp)
	jmp	.LBB51_7
.LBB51_6:
	leaq	.Lerror_source.76(%rip), %rdi
	movl	$480, %esi
	movl	$120, %edx
	leaq	.L__monad_str_lit.75(%rip), %rcx
	callq	__monad_runtime_error@PLT
.LBB51_7:
	movq	-32(%rbp), %rdi
	callq	rt_unbox_int@PLT
	movb	%al, -33(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB51_9
	callq	rt_profile_call_exit@PLT
.LBB51_9:
	movb	-33(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end51:
	.size	"Data_Char__index->lower", .Lfunc_end51-"Data_Char__index->lower"
	.cfi_endproc

	.globl	"Data_Char__index->upper"
	.prefalign	4, .Lfunc_end52, nop
	.type	"Data_Char__index->upper",@function
"Data_Char__index->upper":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$48, %rsp
	movq	%rdi, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB52_2
	leaq	.Lprofile_name.77(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB52_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rax
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -24(%rbp)
	movq	%rcx, %rsp
	movq	%rax, (%rcx)
	xorl	%eax, %eax
	cmpq	$0, (%rcx)
	movb	%al, -9(%rbp)
	jge	.LBB52_4
.LBB52_3:
	movb	-9(%rbp), %al
	testb	$1, %al
	jne	.LBB52_5
	jmp	.LBB52_6
.LBB52_4:
	movq	-24(%rbp), %rax
	cmpq	$25, (%rax)
	setle	%al
	movb	%al, -9(%rbp)
	jmp	.LBB52_3
.LBB52_5:
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	addq	$65, %rdi
	callq	rt_value_int@PLT
	movq	%rax, -32(%rbp)
	jmp	.LBB52_7
.LBB52_6:
	leaq	.Lerror_source.79(%rip), %rdi
	movl	$486, %esi
	movl	$120, %edx
	leaq	.L__monad_str_lit.78(%rip), %rcx
	callq	__monad_runtime_error@PLT
.LBB52_7:
	movq	-32(%rbp), %rdi
	callq	rt_unbox_int@PLT
	movb	%al, -33(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB52_9
	callq	rt_profile_call_exit@PLT
.LBB52_9:
	movb	-33(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end52:
	.size	"Data_Char__index->upper", .Lfunc_end52-"Data_Char__index->upper"
	.cfi_endproc

	.type	__init_Data_Char_guard,@object
	.local	__init_Data_Char_guard
	.comm	__init_Data_Char_guard,1,1
	.type	.Lfk,@object
	.section	.rodata.str1.1,"aMS",@progbits,1
.Lfk:
	.asciz	"DEBUG"
	.size	.Lfk, 6

	.type	.Lfk.1,@object
.Lfk.1:
	.asciz	"SSE2"
	.size	.Lfk.1, 5

	.type	.Lfk.2,@object
.Lfk.2:
	.asciz	"SSE"
	.size	.Lfk.2, 4

	.type	.Lfk.3,@object
.Lfk.3:
	.asciz	"ELF"
	.size	.Lfk.3, 4

	.type	.Lfk.4,@object
.Lfk.4:
	.asciz	"LITTLE-ENDIAN"
	.size	.Lfk.4, 14

	.type	.Lfk.5,@object
.Lfk.5:
	.asciz	"64BIT"
	.size	.Lfk.5, 6

	.type	.Lfk.6,@object
.Lfk.6:
	.asciz	"X86-64"
	.size	.Lfk.6, 7

	.type	.Lfk.7,@object
.Lfk.7:
	.asciz	"UNIX"
	.size	.Lfk.7, 5

	.type	.Lfk.8,@object
.Lfk.8:
	.asciz	"LINUX"
	.size	.Lfk.8, 6

	.type	__features__,@object
	.local	__features__
	.comm	__features__,8,8
	.type	Data_Char__nul,@object
	.bss
	.globl	Data_Char__nul
Data_Char__nul:
	.byte	0
	.size	Data_Char__nul, 1

	.type	Data_Char__soh,@object
	.globl	Data_Char__soh
Data_Char__soh:
	.byte	0
	.size	Data_Char__soh, 1

	.type	Data_Char__stx,@object
	.globl	Data_Char__stx
Data_Char__stx:
	.byte	0
	.size	Data_Char__stx, 1

	.type	Data_Char__etx,@object
	.globl	Data_Char__etx
Data_Char__etx:
	.byte	0
	.size	Data_Char__etx, 1

	.type	Data_Char__eot,@object
	.globl	Data_Char__eot
Data_Char__eot:
	.byte	0
	.size	Data_Char__eot, 1

	.type	Data_Char__enq,@object
	.globl	Data_Char__enq
Data_Char__enq:
	.byte	0
	.size	Data_Char__enq, 1

	.type	Data_Char__ack,@object
	.globl	Data_Char__ack
Data_Char__ack:
	.byte	0
	.size	Data_Char__ack, 1

	.type	Data_Char__bel,@object
	.globl	Data_Char__bel
Data_Char__bel:
	.byte	0
	.size	Data_Char__bel, 1

	.type	Data_Char__bs,@object
	.globl	Data_Char__bs
Data_Char__bs:
	.byte	0
	.size	Data_Char__bs, 1

	.type	Data_Char__tab,@object
	.globl	Data_Char__tab
Data_Char__tab:
	.byte	0
	.size	Data_Char__tab, 1

	.type	Data_Char__lf,@object
	.globl	Data_Char__lf
Data_Char__lf:
	.byte	0
	.size	Data_Char__lf, 1

	.type	Data_Char__vt,@object
	.globl	Data_Char__vt
Data_Char__vt:
	.byte	0
	.size	Data_Char__vt, 1

	.type	Data_Char__ff,@object
	.globl	Data_Char__ff
Data_Char__ff:
	.byte	0
	.size	Data_Char__ff, 1

	.type	Data_Char__cr,@object
	.globl	Data_Char__cr
Data_Char__cr:
	.byte	0
	.size	Data_Char__cr, 1

	.type	Data_Char__so,@object
	.globl	Data_Char__so
Data_Char__so:
	.byte	0
	.size	Data_Char__so, 1

	.type	Data_Char__si,@object
	.globl	Data_Char__si
Data_Char__si:
	.byte	0
	.size	Data_Char__si, 1

	.type	Data_Char__dle,@object
	.globl	Data_Char__dle
Data_Char__dle:
	.byte	0
	.size	Data_Char__dle, 1

	.type	Data_Char__dc1,@object
	.globl	Data_Char__dc1
Data_Char__dc1:
	.byte	0
	.size	Data_Char__dc1, 1

	.type	Data_Char__dc2,@object
	.globl	Data_Char__dc2
Data_Char__dc2:
	.byte	0
	.size	Data_Char__dc2, 1

	.type	Data_Char__dc3,@object
	.globl	Data_Char__dc3
Data_Char__dc3:
	.byte	0
	.size	Data_Char__dc3, 1

	.type	Data_Char__dc4,@object
	.globl	Data_Char__dc4
Data_Char__dc4:
	.byte	0
	.size	Data_Char__dc4, 1

	.type	Data_Char__nak,@object
	.globl	Data_Char__nak
Data_Char__nak:
	.byte	0
	.size	Data_Char__nak, 1

	.type	Data_Char__syn,@object
	.globl	Data_Char__syn
Data_Char__syn:
	.byte	0
	.size	Data_Char__syn, 1

	.type	Data_Char__etb,@object
	.globl	Data_Char__etb
Data_Char__etb:
	.byte	0
	.size	Data_Char__etb, 1

	.type	Data_Char__can,@object
	.globl	Data_Char__can
Data_Char__can:
	.byte	0
	.size	Data_Char__can, 1

	.type	Data_Char__em,@object
	.globl	Data_Char__em
Data_Char__em:
	.byte	0
	.size	Data_Char__em, 1

	.type	Data_Char__sub,@object
	.globl	Data_Char__sub
Data_Char__sub:
	.byte	0
	.size	Data_Char__sub, 1

	.type	Data_Char__esc,@object
	.globl	Data_Char__esc
Data_Char__esc:
	.byte	0
	.size	Data_Char__esc, 1

	.type	Data_Char__fs,@object
	.globl	Data_Char__fs
Data_Char__fs:
	.byte	0
	.size	Data_Char__fs, 1

	.type	Data_Char__gs,@object
	.globl	Data_Char__gs
Data_Char__gs:
	.byte	0
	.size	Data_Char__gs, 1

	.type	Data_Char__rs,@object
	.globl	Data_Char__rs
Data_Char__rs:
	.byte	0
	.size	Data_Char__rs, 1

	.type	Data_Char__us,@object
	.globl	Data_Char__us
Data_Char__us:
	.byte	0
	.size	Data_Char__us, 1

	.type	Data_Char__space,@object
	.globl	Data_Char__space
Data_Char__space:
	.byte	0
	.size	Data_Char__space, 1

	.type	Data_Char__del,@object
	.globl	Data_Char__del
Data_Char__del:
	.byte	0
	.size	Data_Char__del, 1

	.type	Data_Char__delta,@object
	.globl	Data_Char__delta
	.p2align	3, 0x0
Data_Char__delta:
	.quad	0
	.size	Data_Char__delta, 8

	.type	.Lprofile_name,@object
	.section	.rodata.str1.1,"aMS",@progbits,1
.Lprofile_name:
	.asciz	"Char.ascii?"
	.size	.Lprofile_name, 12

	.type	.Lprofile_name.9,@object
.Lprofile_name.9:
	.asciz	"Char.non-ascii?"
	.size	.Lprofile_name.9, 16

	.type	.Lprofile_name.10,@object
.Lprofile_name.10:
	.asciz	"Char.lower?"
	.size	.Lprofile_name.10, 12

	.type	.Lprofile_name.11,@object
.Lprofile_name.11:
	.asciz	"Char.upper?"
	.size	.Lprofile_name.11, 12

	.type	.Lprofile_name.12,@object
.Lprofile_name.12:
	.asciz	"Char.alpha?"
	.size	.Lprofile_name.12, 12

	.type	.Lprofile_name.13,@object
.Lprofile_name.13:
	.asciz	"Char.digit?"
	.size	.Lprofile_name.13, 12

	.type	.Lprofile_name.14,@object
.Lprofile_name.14:
	.asciz	"byte-digit?"
	.size	.Lprofile_name.14, 12

	.type	.Lprofile_name.15,@object
.Lprofile_name.15:
	.asciz	"Char.decimal?"
	.size	.Lprofile_name.15, 14

	.type	.Lprofile_name.16,@object
.Lprofile_name.16:
	.asciz	"Char.alnum?"
	.size	.Lprofile_name.16, 12

	.type	.Lprofile_name.17,@object
.Lprofile_name.17:
	.asciz	"Char.space?"
	.size	.Lprofile_name.17, 12

	.type	.Lprofile_name.18,@object
.Lprofile_name.18:
	.asciz	"Char.whitespace?"
	.size	.Lprofile_name.18, 17

	.type	.Lprofile_name.19,@object
.Lprofile_name.19:
	.asciz	"Char.blank?"
	.size	.Lprofile_name.19, 12

	.type	.Lprofile_name.20,@object
.Lprofile_name.20:
	.asciz	"Char.newline?"
	.size	.Lprofile_name.20, 14

	.type	.Lprofile_name.21,@object
.Lprofile_name.21:
	.asciz	"Char.linebreak?"
	.size	.Lprofile_name.21, 16

	.type	.Lprofile_name.22,@object
.Lprofile_name.22:
	.asciz	"Char.control?"
	.size	.Lprofile_name.22, 14

	.type	.Lprofile_name.23,@object
.Lprofile_name.23:
	.asciz	"Char.printable?"
	.size	.Lprofile_name.23, 16

	.type	.Lprofile_name.24,@object
.Lprofile_name.24:
	.asciz	"Char.graph?"
	.size	.Lprofile_name.24, 12

	.type	.Lprofile_name.25,@object
.Lprofile_name.25:
	.asciz	"Char.punct?"
	.size	.Lprofile_name.25, 12

	.type	.Lprofile_name.26,@object
.Lprofile_name.26:
	.asciz	"Char.word?"
	.size	.Lprofile_name.26, 11

	.type	.Lprofile_name.27,@object
.Lprofile_name.27:
	.asciz	"Char.hex?"
	.size	.Lprofile_name.27, 10

	.type	.Lprofile_name.28,@object
.Lprofile_name.28:
	.asciz	"Char.oct?"
	.size	.Lprofile_name.28, 10

	.type	.Lprofile_name.29,@object
.Lprofile_name.29:
	.asciz	"Char.binary?"
	.size	.Lprofile_name.29, 13

	.type	.Lprofile_name.30,@object
.Lprofile_name.30:
	.asciz	"Char.base36?"
	.size	.Lprofile_name.30, 13

	.type	.Lprofile_name.31,@object
.Lprofile_name.31:
	.asciz	"Char.quote?"
	.size	.Lprofile_name.31, 12

	.type	.Lprofile_name.32,@object
.Lprofile_name.32:
	.asciz	"Char.apostrophe?"
	.size	.Lprofile_name.32, 17

	.type	.Lprofile_name.33,@object
.Lprofile_name.33:
	.asciz	"Char.backslash?"
	.size	.Lprofile_name.33, 16

	.type	.Lprofile_name.34,@object
.Lprofile_name.34:
	.asciz	"Char.underscore?"
	.size	.Lprofile_name.34, 17

	.type	.Lprofile_name.35,@object
.Lprofile_name.35:
	.asciz	"Char.dash?"
	.size	.Lprofile_name.35, 11

	.type	.Lprofile_name.36,@object
.Lprofile_name.36:
	.asciz	"Char.paren-open?"
	.size	.Lprofile_name.36, 17

	.type	.Lprofile_name.37,@object
.Lprofile_name.37:
	.asciz	"Char.paren-close?"
	.size	.Lprofile_name.37, 18

	.type	.Lprofile_name.38,@object
.Lprofile_name.38:
	.asciz	"Char.bracket-open?"
	.size	.Lprofile_name.38, 19

	.type	.Lprofile_name.39,@object
.Lprofile_name.39:
	.asciz	"Char.bracket-close?"
	.size	.Lprofile_name.39, 20

	.type	.Lprofile_name.40,@object
.Lprofile_name.40:
	.asciz	"Char.brace-open?"
	.size	.Lprofile_name.40, 17

	.type	.Lprofile_name.41,@object
.Lprofile_name.41:
	.asciz	"Char.brace-close?"
	.size	.Lprofile_name.41, 18

	.type	.Lprofile_name.42,@object
.Lprofile_name.42:
	.asciz	"Char.upcase"
	.size	.Lprofile_name.42, 12

	.type	.Lprofile_name.43,@object
.Lprofile_name.43:
	.asciz	"Char.downcase"
	.size	.Lprofile_name.43, 14

	.type	.Lprofile_name.44,@object
.Lprofile_name.44:
	.asciz	"Char.toggle-case"
	.size	.Lprofile_name.44, 17

	.type	.Lprofile_name.45,@object
.Lprofile_name.45:
	.asciz	"Char.ord"
	.size	.Lprofile_name.45, 9

	.type	.Lprofile_name.46,@object
.Lprofile_name.46:
	.asciz	"Char.chr"
	.size	.Lprofile_name.46, 9

	.type	.Lprofile_name.47,@object
.Lprofile_name.47:
	.asciz	"Char.char->byte"
	.size	.Lprofile_name.47, 16

	.type	.Lprofile_name.48,@object
.Lprofile_name.48:
	.asciz	"Char.byte->char"
	.size	.Lprofile_name.48, 16

	.type	.Lprofile_name.49,@object
.Lprofile_name.49:
	.asciz	"Char.digit->int"
	.size	.Lprofile_name.49, 16

	.type	.L__monad_str_lit,@object
.L__monad_str_lit:
	.asciz	"digit->int: not a decimal digit"
	.size	.L__monad_str_lit, 32

	.type	.Lerror_source,@object
.Lerror_source:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Char.mon"
	.size	.Lerror_source, 57

	.type	.Lprofile_name.50,@object
.Lprofile_name.50:
	.asciz	"Char.int->digit"
	.size	.Lprofile_name.50, 16

	.type	.L__monad_str_lit.51,@object
.L__monad_str_lit.51:
	.asciz	"int->digit: outside 0..9"
	.size	.L__monad_str_lit.51, 25

	.type	.Lerror_source.52,@object
.Lerror_source.52:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Char.mon"
	.size	.Lerror_source.52, 57

	.type	.Lprofile_name.53,@object
.Lprofile_name.53:
	.asciz	"Char.hex-digit->int"
	.size	.Lprofile_name.53, 20

	.type	.L__monad_str_lit.54,@object
.L__monad_str_lit.54:
	.asciz	"hex-digit->int: not a hexadecimal digit"
	.size	.L__monad_str_lit.54, 40

	.type	.Lerror_source.55,@object
.Lerror_source.55:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Char.mon"
	.size	.Lerror_source.55, 57

	.type	.Lprofile_name.56,@object
.Lprofile_name.56:
	.asciz	"Char.int->hex-digit"
	.size	.Lprofile_name.56, 20

	.type	.L__monad_str_lit.57,@object
.L__monad_str_lit.57:
	.asciz	"int->hex-digit: outside 0..15"
	.size	.L__monad_str_lit.57, 30

	.type	.Lerror_source.58,@object
.Lerror_source.58:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Char.mon"
	.size	.Lerror_source.58, 57

	.type	.Lprofile_name.59,@object
.Lprofile_name.59:
	.asciz	"Char.base36-digit->int"
	.size	.Lprofile_name.59, 23

	.type	.L__monad_str_lit.60,@object
.L__monad_str_lit.60:
	.asciz	"base36-digit->int: not a base36 digit"
	.size	.L__monad_str_lit.60, 38

	.type	.Lerror_source.61,@object
.Lerror_source.61:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Char.mon"
	.size	.Lerror_source.61, 57

	.type	.Lprofile_name.62,@object
.Lprofile_name.62:
	.asciz	"Char.int->base36-digit"
	.size	.Lprofile_name.62, 23

	.type	.L__monad_str_lit.63,@object
.L__monad_str_lit.63:
	.asciz	"int->base36-digit: outside 0..35"
	.size	.L__monad_str_lit.63, 33

	.type	.Lerror_source.64,@object
.Lerror_source.64:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Char.mon"
	.size	.Lerror_source.64, 57

	.type	.Lprofile_name.65,@object
.Lprofile_name.65:
	.asciz	"Char.lower-index"
	.size	.Lprofile_name.65, 17

	.type	.L__monad_str_lit.66,@object
.L__monad_str_lit.66:
	.asciz	"lower-index: not an ASCII lowercase letter"
	.size	.L__monad_str_lit.66, 43

	.type	.Lerror_source.67,@object
.Lerror_source.67:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Char.mon"
	.size	.Lerror_source.67, 57

	.type	.Lprofile_name.68,@object
.Lprofile_name.68:
	.asciz	"Char.upper-index"
	.size	.Lprofile_name.68, 17

	.type	.L__monad_str_lit.69,@object
.L__monad_str_lit.69:
	.asciz	"upper-index: not an ASCII uppercase letter"
	.size	.L__monad_str_lit.69, 43

	.type	.Lerror_source.70,@object
.Lerror_source.70:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Char.mon"
	.size	.Lerror_source.70, 57

	.type	.Lprofile_name.71,@object
.Lprofile_name.71:
	.asciz	"Char.letter-index"
	.size	.Lprofile_name.71, 18

	.type	.L__monad_str_lit.72,@object
.L__monad_str_lit.72:
	.asciz	"letter-index: not an ASCII letter"
	.size	.L__monad_str_lit.72, 34

	.type	.Lerror_source.73,@object
.Lerror_source.73:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Char.mon"
	.size	.Lerror_source.73, 57

	.type	.Lprofile_name.74,@object
.Lprofile_name.74:
	.asciz	"Char.index->lower"
	.size	.Lprofile_name.74, 18

	.type	.L__monad_str_lit.75,@object
.L__monad_str_lit.75:
	.asciz	"index->lower: outside 0..25"
	.size	.L__monad_str_lit.75, 28

	.type	.Lerror_source.76,@object
.Lerror_source.76:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Char.mon"
	.size	.Lerror_source.76, 57

	.type	.Lprofile_name.77,@object
.Lprofile_name.77:
	.asciz	"Char.index->upper"
	.size	.Lprofile_name.77, 18

	.type	.L__monad_str_lit.78,@object
.L__monad_str_lit.78:
	.asciz	"index->upper: outside 0..25"
	.size	.L__monad_str_lit.78, 28

	.type	.Lerror_source.79,@object
.Lerror_source.79:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Char.mon"
	.size	.Lerror_source.79, 57

	.section	".note.GNU-stack","",@progbits
