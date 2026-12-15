	.att_syntax
	.file	"Function"
	.text
	.globl	__init_Function
	.prefalign	4, .Lfunc_end0, nop
	.type	__init_Function,@function
__init_Function:
	.cfi_startproc
	subq	$72, %rsp
	.cfi_def_cfa_offset 80
	testb	$1, __init_Function_guard(%rip)
	jne	.LBB0_2
	movb	$1, __init_Function_guard(%rip)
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
	addq	$72, %rsp
	.cfi_def_cfa_offset 8
	retq
.LBB0_2:
	.cfi_def_cfa_offset 80
	addq	$72, %rsp
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end0:
	.size	__init_Function, .Lfunc_end0-__init_Function
	.cfi_endproc

	.prefalign	4, .Lfunc_end1, nop
	.type	"function-test-inc",@function
"function-test-inc":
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
	je	.LBB1_2
	leaq	.Lprofile_name(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB1_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	movq	(%rax), %rax
	addq	$1, %rax
	movq	%rax, -16(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB1_4
	callq	rt_profile_call_exit@PLT
.LBB1_4:
	movq	-16(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end1:
	.size	"function-test-inc", .Lfunc_end1-"function-test-inc"
	.cfi_endproc

	.prefalign	4, .Lfunc_end2, nop
	.type	"function-test-add2",@function
"function-test-add2":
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
	je	.LBB2_2
	leaq	.Lprofile_name.9(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB2_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	movq	(%rax), %rax
	addq	$2, %rax
	movq	%rax, -16(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB2_4
	callq	rt_profile_call_exit@PLT
.LBB2_4:
	movq	-16(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end2:
	.size	"function-test-add2", .Lfunc_end2-"function-test-add2"
	.cfi_endproc

	.prefalign	4, .Lfunc_end3, nop
	.type	"function-test-double",@function
"function-test-double":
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
	je	.LBB3_2
	leaq	.Lprofile_name.10(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB3_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	movq	(%rax), %rax
	shlq	%rax
	movq	%rax, -16(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB3_4
	callq	rt_profile_call_exit@PLT
.LBB3_4:
	movq	-16(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end3:
	.size	"function-test-double", .Lfunc_end3-"function-test-double"
	.cfi_endproc

	.prefalign	4, .Lfunc_end4, nop
	.type	"function-test-sub",@function
"function-test-sub":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$32, %rsp
	movq	%rdi, -16(%rbp)
	movq	%rsi, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB4_2
	leaq	.Lprofile_name.11(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB4_2:
	callq	__monad_live_checkpoint@PLT
	movq	-16(%rbp), %rsi
	movq	-8(%rbp), %rdx
	movq	%rsp, %rcx
	movq	%rcx, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rsi, -16(%rcx)
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, %rsp
	movq	%rdx, (%rcx)
	movq	(%rax), %rax
	subq	(%rcx), %rax
	movq	%rax, -24(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB4_4
	callq	rt_profile_call_exit@PLT
.LBB4_4:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end4:
	.size	"function-test-sub", .Lfunc_end4-"function-test-sub"
	.cfi_endproc

	.prefalign	4, .Lfunc_end5, nop
	.type	"function-test-at-least-10?",@function
"function-test-at-least-10?":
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
	je	.LBB5_2
	leaq	.Lprofile_name.12(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB5_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	cmpq	$10, (%rax)
	setge	%al
	movb	%al, -9(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB5_4
	callq	rt_profile_call_exit@PLT
.LBB5_4:
	movb	-9(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end5:
	.size	"function-test-at-least-10?", .Lfunc_end5-"function-test-at-least-10?"
	.cfi_endproc

	.globl	Function__identity
	.prefalign	4, .Lfunc_end6, nop
	.type	Function__identity,@function
Function__identity:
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
	je	.LBB6_2
	leaq	.Lprofile_name.13(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB6_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	movq	(%rax), %rax
	movq	%rax, -16(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB6_4
	callq	rt_profile_call_exit@PLT
.LBB6_4:
	movq	-16(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end6:
	.size	Function__identity, .Lfunc_end6-Function__identity
	.cfi_endproc

	.globl	Function__const
	.prefalign	4, .Lfunc_end7, nop
	.type	Function__const,@function
Function__const:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$32, %rsp
	movq	%rdi, -16(%rbp)
	movq	%rsi, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB7_2
	leaq	.Lprofile_name.14(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB7_2:
	callq	__monad_live_checkpoint@PLT
	movq	-16(%rbp), %rsi
	movq	-8(%rbp), %rdx
	movq	%rsp, %rcx
	movq	%rcx, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rsi, -16(%rcx)
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, %rsp
	movq	%rdx, (%rcx)
	movq	(%rax), %rax
	movq	%rax, -24(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB7_4
	callq	rt_profile_call_exit@PLT
.LBB7_4:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end7:
	.size	Function__const, .Lfunc_end7-Function__const
	.cfi_endproc

	.globl	Function__always
	.prefalign	4, .Lfunc_end8, nop
	.type	Function__always,@function
Function__always:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$32, %rsp
	movq	%rdi, -16(%rbp)
	movq	%rsi, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB8_2
	leaq	.Lprofile_name.15(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB8_2:
	callq	__monad_live_checkpoint@PLT
	movq	-16(%rbp), %rsi
	movq	-8(%rbp), %rdx
	movq	%rsp, %rax
	movq	%rax, %rcx
	addq	$-16, %rcx
	movq	%rcx, %rsp
	movq	%rsi, -16(%rax)
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rdx, (%rax)
	movq	(%rcx), %rdi
	movq	(%rax), %rsi
	callq	Function__const@PLT
	movq	%rax, -24(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB8_4
	callq	rt_profile_call_exit@PLT
.LBB8_4:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end8:
	.size	Function__always, .Lfunc_end8-Function__always
	.cfi_endproc

	.globl	Function__flip
	.prefalign	4, .Lfunc_end9, nop
	.type	Function__flip,@function
Function__flip:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$32, %rsp
	movq	%rdi, -24(%rbp)
	movq	%rsi, -16(%rbp)
	movq	%rdx, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB9_2
	leaq	.Lprofile_name.16(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB9_2:
	callq	__monad_live_checkpoint@PLT
	movq	-24(%rbp), %rax
	movq	-16(%rbp), %rsi
	movq	-8(%rbp), %rdi
	movq	%rsp, %rdx
	movq	%rdx, %rcx
	addq	$-16, %rcx
	movq	%rcx, %rsp
	movq	%rax, -16(%rdx)
	movq	%rsp, %rcx
	movq	%rcx, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rsi, -16(%rcx)
	movq	%rsp, %rsi
	movq	%rsi, %rcx
	addq	$-16, %rcx
	movq	%rcx, %rsp
	movq	%rdi, -16(%rsi)
	movq	-16(%rdx), %rdi
	movq	%rsp, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movq	(%rcx), %rcx
	movq	%rcx, (%rdx)
	movq	(%rax), %rax
	movq	%rax, 8(%rdx)
	movl	$2, %esi
	callq	rt_closure_calln@PLT
	movq	%rax, -32(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB9_4
	callq	rt_profile_call_exit@PLT
.LBB9_4:
	movq	-32(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end9:
	.size	Function__flip, .Lfunc_end9-Function__flip
	.cfi_endproc

	.globl	Function__compose
	.prefalign	4, .Lfunc_end10, nop
	.type	Function__compose,@function
Function__compose:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$48, %rsp
	movq	%rdi, -24(%rbp)
	movq	%rsi, -16(%rbp)
	movq	%rdx, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB10_2
	leaq	.Lprofile_name.17(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB10_2:
	callq	__monad_live_checkpoint@PLT
	movq	-24(%rbp), %rcx
	movq	-16(%rbp), %rax
	movq	-8(%rbp), %rdi
	movq	%rsp, %rdx
	movq	%rdx, %rsi
	addq	$-16, %rsi
	movq	%rsi, %rsp
	movq	%rcx, -16(%rdx)
	movq	%rsp, %rcx
	movq	%rcx, %rsi
	addq	$-16, %rsi
	movq	%rsi, %rsp
	movq	%rax, -16(%rcx)
	movq	%rsp, %rsi
	movq	%rsi, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rdi, -16(%rsi)
	movq	-16(%rdx), %rdx
	movq	%rdx, -48(%rbp)
	movq	%rsp, %rdx
	addq	$-16, %rdx
	movq	%rdx, -40(%rbp)
	movq	%rdx, %rsp
	movq	-16(%rcx), %rdi
	movq	%rsp, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movq	(%rax), %rax
	movq	%rax, (%rdx)
	movl	$1, %esi
	callq	rt_closure_calln@PLT
	movq	-48(%rbp), %rdi
	movq	-40(%rbp), %rdx
	movq	%rax, (%rdx)
	movl	$1, %esi
	callq	rt_closure_calln@PLT
	movq	%rax, -32(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB10_4
	callq	rt_profile_call_exit@PLT
.LBB10_4:
	movq	-32(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end10:
	.size	Function__compose, .Lfunc_end10-Function__compose
	.cfi_endproc

	.globl	Function__pipe
	.prefalign	4, .Lfunc_end11, nop
	.type	Function__pipe,@function
Function__pipe:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$48, %rsp
	movq	%rdi, -24(%rbp)
	movq	%rsi, -16(%rbp)
	movq	%rdx, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB11_2
	leaq	.Lprofile_name.18(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB11_2:
	callq	__monad_live_checkpoint@PLT
	movq	-24(%rbp), %rdx
	movq	-16(%rbp), %rax
	movq	-8(%rbp), %rdi
	movq	%rsp, %rcx
	movq	%rcx, %rsi
	addq	$-16, %rsi
	movq	%rsi, %rsp
	movq	%rdx, -16(%rcx)
	movq	%rsp, %rdx
	movq	%rdx, %rsi
	addq	$-16, %rsi
	movq	%rsi, %rsp
	movq	%rax, -16(%rdx)
	movq	%rsp, %rsi
	movq	%rsi, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rdi, -16(%rsi)
	movq	-16(%rdx), %rdx
	movq	%rdx, -48(%rbp)
	movq	%rsp, %rdx
	addq	$-16, %rdx
	movq	%rdx, -40(%rbp)
	movq	%rdx, %rsp
	movq	-16(%rcx), %rdi
	movq	%rsp, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movq	(%rax), %rax
	movq	%rax, (%rdx)
	movl	$1, %esi
	callq	rt_closure_calln@PLT
	movq	-48(%rbp), %rdi
	movq	-40(%rbp), %rdx
	movq	%rax, (%rdx)
	movl	$1, %esi
	callq	rt_closure_calln@PLT
	movq	%rax, -32(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB11_4
	callq	rt_profile_call_exit@PLT
.LBB11_4:
	movq	-32(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end11:
	.size	Function__pipe, .Lfunc_end11-Function__pipe
	.cfi_endproc

	.globl	Function__apply
	.prefalign	4, .Lfunc_end12, nop
	.type	Function__apply,@function
Function__apply:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$32, %rsp
	movq	%rdi, -16(%rbp)
	movq	%rsi, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB12_2
	leaq	.Lprofile_name.19(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB12_2:
	callq	__monad_live_checkpoint@PLT
	movq	-16(%rbp), %rax
	movq	-8(%rbp), %rsi
	movq	%rsp, %rcx
	movq	%rcx, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movq	%rax, -16(%rcx)
	movq	%rsp, %rdx
	movq	%rdx, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rsi, -16(%rdx)
	movq	-16(%rcx), %rdi
	movq	%rsp, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movq	(%rax), %rax
	movq	%rax, (%rdx)
	movl	$1, %esi
	callq	rt_closure_calln@PLT
	movq	%rax, -24(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB12_4
	callq	rt_profile_call_exit@PLT
.LBB12_4:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end12:
	.size	Function__apply, .Lfunc_end12-Function__apply
	.cfi_endproc

	.globl	"Function__|>"
	.prefalign	4, .Lfunc_end13, nop
	.type	"Function__|>",@function
"Function__|>":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$32, %rsp
	movq	%rdi, -16(%rbp)
	movq	%rsi, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB13_2
	leaq	.Lprofile_name.20(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB13_2:
	callq	__monad_live_checkpoint@PLT
	movq	-16(%rbp), %rsi
	movq	-8(%rbp), %rdx
	movq	%rsp, %rcx
	movq	%rcx, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rsi, -16(%rcx)
	movq	%rsp, %rcx
	movq	%rcx, %rsi
	addq	$-16, %rsi
	movq	%rsi, %rsp
	movq	%rdx, -16(%rcx)
	movq	-16(%rcx), %rdi
	movq	%rsp, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movq	(%rax), %rax
	movq	%rax, (%rdx)
	movl	$1, %esi
	callq	rt_closure_calln@PLT
	movq	%rax, -24(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB13_4
	callq	rt_profile_call_exit@PLT
.LBB13_4:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end13:
	.size	"Function__|>", .Lfunc_end13-"Function__|>"
	.cfi_endproc

	.globl	Function__$
	.prefalign	4, .Lfunc_end14, nop
	.type	Function__$,@function
Function__$:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$32, %rsp
	movq	%rdi, -16(%rbp)
	movq	%rsi, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB14_2
	leaq	.Lprofile_name.21(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB14_2:
	callq	__monad_live_checkpoint@PLT
	movq	-16(%rbp), %rax
	movq	-8(%rbp), %rsi
	movq	%rsp, %rcx
	movq	%rcx, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movq	%rax, -16(%rcx)
	movq	%rsp, %rdx
	movq	%rdx, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rsi, -16(%rdx)
	movq	-16(%rcx), %rdi
	movq	%rsp, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movq	(%rax), %rax
	movq	%rax, (%rdx)
	movl	$1, %esi
	callq	rt_closure_calln@PLT
	movq	%rax, -24(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB14_4
	callq	rt_profile_call_exit@PLT
.LBB14_4:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end14:
	.size	Function__$, .Lfunc_end14-Function__$
	.cfi_endproc

	.globl	Function__before
	.prefalign	4, .Lfunc_end15, nop
	.type	Function__before,@function
Function__before:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$32, %rsp
	movq	%rdi, -24(%rbp)
	movq	%rsi, -16(%rbp)
	movq	%rdx, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB15_2
	leaq	.Lprofile_name.22(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB15_2:
	callq	__monad_live_checkpoint@PLT
	movq	-24(%rbp), %rcx
	movq	-16(%rbp), %rdi
	movq	-8(%rbp), %rsi
	movq	%rsp, %rax
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movq	%rcx, -16(%rax)
	movq	%rsp, %rax
	movq	%rax, %rcx
	addq	$-16, %rcx
	movq	%rcx, %rsp
	movq	%rdi, -16(%rax)
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rsi, (%rax)
	movq	(%rdx), %rdi
	movq	(%rcx), %rsi
	movq	(%rax), %rdx
	callq	Function__pipe@PLT
	movq	%rax, -32(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB15_4
	callq	rt_profile_call_exit@PLT
.LBB15_4:
	movq	-32(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end15:
	.size	Function__before, .Lfunc_end15-Function__before
	.cfi_endproc

	.globl	Function__after
	.prefalign	4, .Lfunc_end16, nop
	.type	Function__after,@function
Function__after:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$32, %rsp
	movq	%rdi, -24(%rbp)
	movq	%rsi, -16(%rbp)
	movq	%rdx, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB16_2
	leaq	.Lprofile_name.23(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB16_2:
	callq	__monad_live_checkpoint@PLT
	movq	-24(%rbp), %rcx
	movq	-16(%rbp), %rdi
	movq	-8(%rbp), %rsi
	movq	%rsp, %rax
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movq	%rcx, -16(%rax)
	movq	%rsp, %rax
	movq	%rax, %rcx
	addq	$-16, %rcx
	movq	%rcx, %rsp
	movq	%rdi, -16(%rax)
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rsi, (%rax)
	movq	(%rdx), %rdi
	movq	(%rcx), %rsi
	movq	(%rax), %rdx
	callq	Function__compose@PLT
	movq	%rax, -32(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB16_4
	callq	rt_profile_call_exit@PLT
.LBB16_4:
	movq	-32(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end16:
	.size	Function__after, .Lfunc_end16-Function__after
	.cfi_endproc

	.globl	Function__on
	.prefalign	4, .Lfunc_end17, nop
	.type	Function__on,@function
Function__on:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$80, %rsp
	movq	%rdi, -32(%rbp)
	movq	%rsi, -24(%rbp)
	movq	%rdx, -16(%rbp)
	movq	%rcx, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB17_2
	leaq	.Lprofile_name.24(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB17_2:
	callq	__monad_live_checkpoint@PLT
	movq	-32(%rbp), %rax
	movq	-24(%rbp), %rcx
	movq	-16(%rbp), %rsi
	movq	-8(%rbp), %rdi
	movq	%rsp, %rdx
	movq	%rdx, %r8
	addq	$-16, %r8
	movq	%r8, %rsp
	movq	%rax, -16(%rdx)
	movq	%rsp, %rax
	movq	%rax, -72(%rbp)
	movq	%rax, %r8
	addq	$-16, %r8
	movq	%r8, %rsp
	movq	%rcx, -16(%rax)
	movq	%rsp, %rcx
	movq	%rcx, %r8
	addq	$-16, %r8
	movq	%r8, %rsp
	movq	%rsi, -16(%rcx)
	movq	%rsp, %rsi
	movq	%rsi, %r8
	addq	$-16, %r8
	movq	%r8, -64(%rbp)
	movq	%r8, %rsp
	movq	%rdi, -16(%rsi)
	movq	-16(%rdx), %rdx
	movq	%rdx, -56(%rbp)
	movq	%rsp, %rdx
	movq	%rdx, -80(%rbp)
	addq	$-16, %rdx
	movq	%rdx, -48(%rbp)
	movq	%rdx, %rsp
	movq	-16(%rax), %rdi
	movq	%rsp, %rax
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movq	-16(%rcx), %rcx
	movq	%rcx, -16(%rax)
	movl	$1, %esi
	callq	rt_closure_calln@PLT
	movq	-80(%rbp), %rdx
	movq	-72(%rbp), %rcx
	movq	%rax, %rsi
	movq	-64(%rbp), %rax
	movq	%rsi, -16(%rdx)
	movq	-16(%rcx), %rdi
	movq	%rsp, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movq	(%rax), %rax
	movq	%rax, (%rdx)
	movl	$1, %esi
	callq	rt_closure_calln@PLT
	movq	-56(%rbp), %rdi
	movq	-48(%rbp), %rdx
	movq	%rax, 8(%rdx)
	movl	$2, %esi
	callq	rt_closure_calln@PLT
	movq	%rax, -40(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB17_4
	callq	rt_profile_call_exit@PLT
.LBB17_4:
	movq	-40(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end17:
	.size	Function__on, .Lfunc_end17-Function__on
	.cfi_endproc

	.globl	Function__argument
	.prefalign	4, .Lfunc_end18, nop
	.type	Function__argument,@function
Function__argument:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$48, %rsp
	movq	%rdi, -24(%rbp)
	movq	%rsi, -16(%rbp)
	movq	%rdx, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB18_2
	leaq	.Lprofile_name.25(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB18_2:
	callq	__monad_live_checkpoint@PLT
	movq	-24(%rbp), %rcx
	movq	-16(%rbp), %rax
	movq	-8(%rbp), %rdi
	movq	%rsp, %rdx
	movq	%rdx, %rsi
	addq	$-16, %rsi
	movq	%rsi, %rsp
	movq	%rcx, -16(%rdx)
	movq	%rsp, %rcx
	movq	%rcx, %rsi
	addq	$-16, %rsi
	movq	%rsi, %rsp
	movq	%rax, -16(%rcx)
	movq	%rsp, %rsi
	movq	%rsi, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rdi, -16(%rsi)
	movq	-16(%rdx), %rdx
	movq	%rdx, -48(%rbp)
	movq	%rsp, %rdx
	addq	$-16, %rdx
	movq	%rdx, -40(%rbp)
	movq	%rdx, %rsp
	movq	-16(%rcx), %rdi
	movq	%rsp, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movq	(%rax), %rax
	movq	%rax, (%rdx)
	movl	$1, %esi
	callq	rt_closure_calln@PLT
	movq	-48(%rbp), %rdi
	movq	-40(%rbp), %rdx
	movq	%rax, (%rdx)
	movl	$1, %esi
	callq	rt_closure_calln@PLT
	movq	%rax, -32(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB18_4
	callq	rt_profile_call_exit@PLT
.LBB18_4:
	movq	-32(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end18:
	.size	Function__argument, .Lfunc_end18-Function__argument
	.cfi_endproc

	.globl	Function__result
	.prefalign	4, .Lfunc_end19, nop
	.type	Function__result,@function
Function__result:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$48, %rsp
	movq	%rdi, -24(%rbp)
	movq	%rsi, -16(%rbp)
	movq	%rdx, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB19_2
	leaq	.Lprofile_name.26(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB19_2:
	callq	__monad_live_checkpoint@PLT
	movq	-24(%rbp), %rcx
	movq	-16(%rbp), %rax
	movq	-8(%rbp), %rdi
	movq	%rsp, %rdx
	movq	%rdx, %rsi
	addq	$-16, %rsi
	movq	%rsi, %rsp
	movq	%rcx, -16(%rdx)
	movq	%rsp, %rcx
	movq	%rcx, %rsi
	addq	$-16, %rsi
	movq	%rsi, %rsp
	movq	%rax, -16(%rcx)
	movq	%rsp, %rsi
	movq	%rsi, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rdi, -16(%rsi)
	movq	-16(%rdx), %rdx
	movq	%rdx, -48(%rbp)
	movq	%rsp, %rdx
	addq	$-16, %rdx
	movq	%rdx, -40(%rbp)
	movq	%rdx, %rsp
	movq	-16(%rcx), %rdi
	movq	%rsp, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movq	(%rax), %rax
	movq	%rax, (%rdx)
	movl	$1, %esi
	callq	rt_closure_calln@PLT
	movq	-48(%rbp), %rdi
	movq	-40(%rbp), %rdx
	movq	%rax, (%rdx)
	movl	$1, %esi
	callq	rt_closure_calln@PLT
	movq	%rax, -32(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB19_4
	callq	rt_profile_call_exit@PLT
.LBB19_4:
	movq	-32(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end19:
	.size	Function__result, .Lfunc_end19-Function__result
	.cfi_endproc

	.globl	Function__bothPredicates
	.prefalign	4, .Lfunc_end20, nop
	.type	Function__bothPredicates,@function
Function__bothPredicates:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$32, %rsp
	movq	%rdi, -16(%rbp)
	movq	%rsi, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB20_2
	leaq	.Lprofile_name.27(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB20_2:
	callq	__monad_live_checkpoint@PLT
	movq	-16(%rbp), %rdx
	movq	-8(%rbp), %rsi
	movq	%rsp, %rax
	movq	%rax, %rcx
	addq	$-16, %rcx
	movq	%rcx, %rsp
	movq	%rdx, -16(%rax)
	movq	%rsp, %rdx
	movq	%rdx, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rsi, -16(%rdx)
	movq	%rsp, %rdx
	movq	%rdx, %rsi
	addq	$-16, %rsi
	movq	%rsi, -32(%rbp)
	movq	%rsi, %rsp
	movq	$0, -16(%rdx)
	movq	%rsp, %rsi
	addq	$-16, %rsi
	movq	%rsi, %rsp
	movq	(%rcx), %rcx
	movq	%rcx, (%rsi)
	movq	(%rax), %rax
	movq	%rax, 8(%rsi)
	leaq	__anon_val_32(%rip), %rdi
	movl	$2, %edx
	movl	$1, %ecx
	callq	rt_value_closure@PLT
	movq	%rax, %rcx
	movq	-32(%rbp), %rax
	movq	%rcx, -24(%rbp)
	movq	%rcx, (%rax)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB20_4
	callq	rt_profile_call_exit@PLT
.LBB20_4:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end20:
	.size	Function__bothPredicates, .Lfunc_end20-Function__bothPredicates
	.cfi_endproc

	.globl	Function__twice
	.prefalign	4, .Lfunc_end21, nop
	.type	Function__twice,@function
Function__twice:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$48, %rsp
	movq	%rdi, -16(%rbp)
	movq	%rsi, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB21_2
	leaq	.Lprofile_name.29(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB21_2:
	callq	__monad_live_checkpoint@PLT
	movq	-16(%rbp), %rax
	movq	-8(%rbp), %rsi
	movq	%rsp, %rcx
	movq	%rcx, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movq	%rax, -16(%rcx)
	movq	%rsp, %rdx
	movq	%rdx, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rsi, -16(%rdx)
	movq	-16(%rcx), %rdx
	movq	%rdx, -40(%rbp)
	movq	%rsp, %rdx
	addq	$-16, %rdx
	movq	%rdx, -32(%rbp)
	movq	%rdx, %rsp
	movq	-16(%rcx), %rdi
	movq	%rsp, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movq	(%rax), %rax
	movq	%rax, (%rdx)
	movl	$1, %esi
	callq	rt_closure_calln@PLT
	movq	-40(%rbp), %rdi
	movq	-32(%rbp), %rdx
	movq	%rax, (%rdx)
	movl	$1, %esi
	callq	rt_closure_calln@PLT
	movq	%rax, -24(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB21_4
	callq	rt_profile_call_exit@PLT
.LBB21_4:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end21:
	.size	Function__twice, .Lfunc_end21-Function__twice
	.cfi_endproc

	.globl	Function__thrice
	.prefalign	4, .Lfunc_end22, nop
	.type	Function__thrice,@function
Function__thrice:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$64, %rsp
	movq	%rdi, -16(%rbp)
	movq	%rsi, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB22_2
	leaq	.Lprofile_name.30(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB22_2:
	callq	__monad_live_checkpoint@PLT
	movq	-16(%rbp), %rax
	movq	-8(%rbp), %rsi
	movq	%rsp, %rcx
	movq	%rcx, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movq	%rax, -16(%rcx)
	movq	%rsp, %rdx
	movq	%rdx, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rsi, -16(%rdx)
	movq	-16(%rcx), %rdx
	movq	%rdx, -40(%rbp)
	movq	%rsp, %rdx
	addq	$-16, %rdx
	movq	%rdx, -32(%rbp)
	movq	%rdx, %rsp
	movq	-16(%rcx), %rdx
	movq	%rdx, -56(%rbp)
	movq	%rsp, %rdx
	addq	$-16, %rdx
	movq	%rdx, -48(%rbp)
	movq	%rdx, %rsp
	movq	-16(%rcx), %rdi
	movq	%rsp, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movq	(%rax), %rax
	movq	%rax, (%rdx)
	movl	$1, %esi
	callq	rt_closure_calln@PLT
	movq	-56(%rbp), %rdi
	movq	-48(%rbp), %rdx
	movq	%rax, (%rdx)
	movl	$1, %esi
	callq	rt_closure_calln@PLT
	movq	-40(%rbp), %rdi
	movq	-32(%rbp), %rdx
	movq	%rax, (%rdx)
	movl	$1, %esi
	callq	rt_closure_calln@PLT
	movq	%rax, -24(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB22_4
	callq	rt_profile_call_exit@PLT
.LBB22_4:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end22:
	.size	Function__thrice, .Lfunc_end22-Function__thrice
	.cfi_endproc

	.globl	Function__repeatApply
	.prefalign	4, .Lfunc_end23, nop
	.type	Function__repeatApply,@function
Function__repeatApply:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$96, %rsp
	movq	%rdi, -24(%rbp)
	movq	%rsi, -16(%rbp)
	movq	%rdx, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB23_2
	leaq	.Lprofile_name.31(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB23_2:
	callq	__monad_live_checkpoint@PLT
	movq	-24(%rbp), %rdi
	movq	-16(%rbp), %rsi
	movq	-8(%rbp), %rdx
	movq	%rsp, %rcx
	movq	%rcx, %rax
	addq	$-16, %rax
	movq	%rax, -48(%rbp)
	movq	%rax, %rsp
	movq	%rdi, -16(%rcx)
	movq	%rsp, %rcx
	movq	%rcx, %rdi
	addq	$-16, %rdi
	movq	%rdi, -40(%rbp)
	movq	%rdi, %rsp
	movq	%rsi, -16(%rcx)
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -32(%rbp)
	movq	%rcx, %rsp
	movq	%rdx, (%rcx)
	cmpq	$0, (%rax)
	jg	.LBB23_4
	movq	-32(%rbp), %rax
	movq	(%rax), %rax
	movq	%rax, -56(%rbp)
	jmp	.LBB23_5
.LBB23_4:
	movb	$1, %al
	testb	$1, %al
	jne	.LBB23_6
	jmp	.LBB23_7
.LBB23_5:
	movq	-56(%rbp), %rax
	movq	%rax, -64(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB23_9
	jmp	.LBB23_10
.LBB23_6:
	movq	-32(%rbp), %rax
	movq	-40(%rbp), %rcx
	movq	-48(%rbp), %rdx
	movq	(%rdx), %rdx
	decq	%rdx
	movq	%rdx, -88(%rbp)
	movq	(%rcx), %rdi
	movq	%rdi, %rcx
	movq	%rcx, -80(%rbp)
	movq	%rsp, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movq	(%rax), %rax
	movq	%rax, (%rdx)
	movl	$1, %esi
	callq	rt_closure_calln@PLT
	movq	-88(%rbp), %rdi
	movq	-80(%rbp), %rsi
	movq	%rax, %rdx
	callq	Function__repeatApply@PLT
	movq	%rax, -72(%rbp)
	jmp	.LBB23_8
.LBB23_7:
	leaq	.Lerr_file(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB23_8:
	movq	-72(%rbp), %rax
	movq	%rax, -56(%rbp)
	jmp	.LBB23_5
.LBB23_9:
	callq	rt_profile_call_exit@PLT
.LBB23_10:
	movq	-64(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end23:
	.size	Function__repeatApply, .Lfunc_end23-Function__repeatApply
	.cfi_endproc

	.globl	Function__until
	.prefalign	4, .Lfunc_end24, nop
	.type	Function__until,@function
Function__until:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$96, %rsp
	movq	%rdi, -24(%rbp)
	movq	%rsi, -16(%rbp)
	movq	%rdx, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB24_2
	leaq	.Lprofile_name.32(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB24_2:
	callq	__monad_live_checkpoint@PLT
	movq	-24(%rbp), %rax
	movq	-16(%rbp), %rdx
	movq	-8(%rbp), %rsi
	movq	%rsp, %rcx
	movq	%rcx, %rdi
	addq	$-16, %rdi
	movq	%rdi, -48(%rbp)
	movq	%rdi, %rsp
	movq	%rax, -16(%rcx)
	movq	%rsp, %rax
	movq	%rax, %rdi
	addq	$-16, %rdi
	movq	%rdi, -40(%rbp)
	movq	%rdi, %rsp
	movq	%rdx, -16(%rax)
	movq	%rsp, %rdx
	movq	%rdx, %rax
	addq	$-16, %rax
	movq	%rax, -32(%rbp)
	movq	%rax, %rsp
	movq	%rsi, -16(%rdx)
	movq	-16(%rcx), %rdi
	movq	%rsp, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movq	(%rax), %rax
	movq	%rax, (%rdx)
	movl	$1, %esi
	callq	rt_closure_calln@PLT
	movq	%rax, %rdi
	callq	rt_unbox_int@PLT
	testq	$1, %rax
	je	.LBB24_4
	movq	-32(%rbp), %rax
	movq	(%rax), %rax
	movq	%rax, -56(%rbp)
	jmp	.LBB24_5
.LBB24_4:
	movb	$1, %al
	testb	$1, %al
	jne	.LBB24_6
	jmp	.LBB24_7
.LBB24_5:
	movq	-56(%rbp), %rax
	movq	%rax, -64(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB24_9
	jmp	.LBB24_10
.LBB24_6:
	movq	-32(%rbp), %rax
	movq	-40(%rbp), %rcx
	movq	-48(%rbp), %rdx
	movq	(%rdx), %rdx
	movq	%rdx, -88(%rbp)
	movq	(%rcx), %rdi
	movq	%rdi, %rcx
	movq	%rcx, -80(%rbp)
	movq	%rsp, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movq	(%rax), %rax
	movq	%rax, (%rdx)
	movl	$1, %esi
	callq	rt_closure_calln@PLT
	movq	-88(%rbp), %rdi
	movq	-80(%rbp), %rsi
	movq	%rax, %rdx
	callq	Function__until@PLT
	movq	%rax, -72(%rbp)
	jmp	.LBB24_8
.LBB24_7:
	leaq	.Lerr_file.34(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.33(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB24_8:
	movq	-72(%rbp), %rax
	movq	%rax, -56(%rbp)
	jmp	.LBB24_5
.LBB24_9:
	callq	rt_profile_call_exit@PLT
.LBB24_10:
	movq	-64(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end24:
	.size	Function__until, .Lfunc_end24-Function__until
	.cfi_endproc

	.prefalign	4, .Lfunc_end25, nop
	.type	__anon_val_32,@function
__anon_val_32:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$64, %rsp
	movq	%rdi, -16(%rbp)
	movq	%rdx, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB25_2
	leaq	.Lprofile_name.28(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB25_2:
	callq	__monad_live_checkpoint@PLT
	movq	-16(%rbp), %rsi
	leaq	__anon_val_32(%rip), %rdi
	movl	$2, %edx
	movl	$1, %ecx
	callq	rt_value_closure@PLT
	movq	-16(%rbp), %rsi
	movq	%rax, %rdx
	movq	-8(%rbp), %rax
	movq	%rsp, %rcx
	movq	%rcx, %rdi
	addq	$-16, %rdi
	movq	%rdi, %rsp
	movq	%rdx, -16(%rcx)
	movq	(%rax), %rdi
	movq	%rsp, %rdx
	movq	%rdx, %rcx
	addq	$-16, %rcx
	movq	%rcx, -56(%rbp)
	movq	%rcx, %rsp
	movq	%rdi, -16(%rdx)
	movq	(%rsi), %r8
	movq	%rsp, %rdi
	movq	%rdi, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movq	%r8, -16(%rdi)
	movq	8(%rsi), %rdi
	movq	%rsp, %rsi
	addq	$-16, %rsi
	movq	%rsi, -48(%rbp)
	movq	%rsi, %rsp
	movq	%rdi, (%rsi)
	movq	(%rdx), %rdi
	movq	%rdi, -40(%rbp)
	movq	(%rcx), %rcx
	movq	%rcx, (%rax)
	callq	rt_closure_get_env@PLT
	movq	-40(%rbp), %rdi
	movq	%rax, -32(%rbp)
	callq	rt_closure_get_fn_ptr@PLT
	movq	%rax, -24(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB25_4
	jmp	.LBB25_5
.LBB25_3:
	movb	-57(%rbp), %al
	andb	$1, %al
	movzbl	%al, %edi
	callq	rt_value_bool@PLT
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.LBB25_4:
	.cfi_def_cfa %rbp, 16
	callq	rt_profile_call_exit@PLT
.LBB25_5:
	movq	-24(%rbp), %rax
	movq	-8(%rbp), %rdx
	movq	-32(%rbp), %rdi
	movl	$1, %esi
	callq	*%rax
	movq	%rax, %rdi
	callq	rt_value_truthy@PLT
	movl	%eax, %ecx
	xorl	%eax, %eax
	cmpl	$0, %ecx
	movb	%al, -57(%rbp)
	je	.LBB25_3
	movq	-56(%rbp), %rax
	movq	-48(%rbp), %rcx
	movq	(%rcx), %rdi
	movq	%rsp, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movq	(%rax), %rax
	movq	%rax, (%rdx)
	movl	$1, %esi
	callq	rt_closure_calln@PLT
	movq	%rax, %rdi
	callq	rt_unbox_int@PLT
	movb	%al, -57(%rbp)
	jmp	.LBB25_3
.Lfunc_end25:
	.size	__anon_val_32, .Lfunc_end25-__anon_val_32
	.cfi_endproc

	.type	__init_Function_guard,@object
	.local	__init_Function_guard
	.comm	__init_Function_guard,1,1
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
	.type	.Lprofile_name,@object
.Lprofile_name:
	.asciz	"function-test-inc"
	.size	.Lprofile_name, 18

	.type	.Lprofile_name.9,@object
.Lprofile_name.9:
	.asciz	"function-test-add2"
	.size	.Lprofile_name.9, 19

	.type	.Lprofile_name.10,@object
.Lprofile_name.10:
	.asciz	"function-test-double"
	.size	.Lprofile_name.10, 21

	.type	.Lprofile_name.11,@object
.Lprofile_name.11:
	.asciz	"function-test-sub"
	.size	.Lprofile_name.11, 18

	.type	.Lprofile_name.12,@object
.Lprofile_name.12:
	.asciz	"function-test-at-least-10?"
	.size	.Lprofile_name.12, 27

	.type	.Lprofile_name.13,@object
.Lprofile_name.13:
	.asciz	"id"
	.size	.Lprofile_name.13, 3

	.type	.Lprofile_name.14,@object
.Lprofile_name.14:
	.asciz	"const"
	.size	.Lprofile_name.14, 6

	.type	.Lprofile_name.15,@object
.Lprofile_name.15:
	.asciz	"always"
	.size	.Lprofile_name.15, 7

	.type	.Lprofile_name.16,@object
.Lprofile_name.16:
	.asciz	"flip"
	.size	.Lprofile_name.16, 5

	.type	.Lprofile_name.17,@object
.Lprofile_name.17:
	.asciz	"compose"
	.size	.Lprofile_name.17, 8

	.type	.Lprofile_name.18,@object
.Lprofile_name.18:
	.asciz	"pipe"
	.size	.Lprofile_name.18, 5

	.type	.Lprofile_name.19,@object
.Lprofile_name.19:
	.asciz	"apply"
	.size	.Lprofile_name.19, 6

	.type	.Lprofile_name.20,@object
.Lprofile_name.20:
	.asciz	"applyTo"
	.size	.Lprofile_name.20, 8

	.type	.Lprofile_name.21,@object
.Lprofile_name.21:
	.asciz	"dollar"
	.size	.Lprofile_name.21, 7

	.type	.Lprofile_name.22,@object
.Lprofile_name.22:
	.asciz	"before"
	.size	.Lprofile_name.22, 7

	.type	.Lprofile_name.23,@object
.Lprofile_name.23:
	.asciz	"after"
	.size	.Lprofile_name.23, 6

	.type	.Lprofile_name.24,@object
.Lprofile_name.24:
	.asciz	"on"
	.size	.Lprofile_name.24, 3

	.type	.Lprofile_name.25,@object
.Lprofile_name.25:
	.asciz	"argument"
	.size	.Lprofile_name.25, 9

	.type	.Lprofile_name.26,@object
.Lprofile_name.26:
	.asciz	"result"
	.size	.Lprofile_name.26, 7

	.type	.Lprofile_name.27,@object
.Lprofile_name.27:
	.asciz	"bothPredicates"
	.size	.Lprofile_name.27, 15

	.type	.Lprofile_name.28,@object
.Lprofile_name.28:
	.asciz	"__anon_val_32"
	.size	.Lprofile_name.28, 14

	.type	.Lprofile_name.29,@object
.Lprofile_name.29:
	.asciz	"twice"
	.size	.Lprofile_name.29, 6

	.type	.Lprofile_name.30,@object
.Lprofile_name.30:
	.asciz	"thrice"
	.size	.Lprofile_name.30, 7

	.type	.Lprofile_name.31,@object
.Lprofile_name.31:
	.asciz	"repeatApply"
	.size	.Lprofile_name.31, 12

	.type	.Lerr_msg,@object
.Lerr_msg:
	.asciz	"called undefined function 'repeatApply'"
	.size	.Lerr_msg, 40

	.type	.Lerr_file,@object
.Lerr_file:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Function.mon"
	.size	.Lerr_file, 56

	.type	.Lprofile_name.32,@object
.Lprofile_name.32:
	.asciz	"until"
	.size	.Lprofile_name.32, 6

	.type	.Lerr_msg.33,@object
.Lerr_msg.33:
	.asciz	"called undefined function 'until'"
	.size	.Lerr_msg.33, 34

	.type	.Lerr_file.34,@object
.Lerr_file.34:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Function.mon"
	.size	.Lerr_file.34, 56

	.globl	__alias_7c3e
	.type	__alias_7c3e,@function
__alias_7c3e = "Function__|>"
	.globl	__alias_24
	.type	__alias_24,@function
__alias_24 = Function__$
	.section	".note.GNU-stack","",@progbits
