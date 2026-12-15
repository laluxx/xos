	.att_syntax
	.file	"Control.Strict"
	.text
	.globl	__init_Control_Strict
	.prefalign	4, .Lfunc_end0, nop
	.type	__init_Control_Strict,@function
__init_Control_Strict:
	.cfi_startproc
	subq	$72, %rsp
	.cfi_def_cfa_offset 80
	testb	$1, __init_Control_Strict_guard(%rip)
	jne	.LBB0_2
	movb	$1, __init_Control_Strict_guard(%rip)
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
	callq	__init_Control_Evaluation@PLT
	callq	__init_Control_Applicative@PLT
	movq	__dict_Functor_Strict@GOTPCREL(%rip), %rax
	movq	__impl_Functor_Strict_map@GOTPCREL(%rip), %rcx
	movq	%rcx, (%rax)
	movq	__dict_Applicative_Strict@GOTPCREL(%rip), %rax
	movq	__impl_Applicative_Strict_pure@GOTPCREL(%rip), %rcx
	movq	%rcx, (%rax)
	movq	__dict_Applicative_Strict@GOTPCREL(%rip), %rax
	movq	__impl_Applicative_Strict_applyA@GOTPCREL(%rip), %rcx
	movq	%rcx, 8(%rax)
	movq	__dict_Applicative_Strict@GOTPCREL(%rip), %rax
	movq	__impl_Applicative_Strict_liftA@GOTPCREL(%rip), %rcx
	movq	%rcx, 16(%rax)
	movq	__dict_Applicative_Strict@GOTPCREL(%rip), %rax
	movq	__impl_Applicative_Strict_liftA2@GOTPCREL(%rip), %rcx
	movq	%rcx, 24(%rax)
	movq	__dict_Applicative_Strict@GOTPCREL(%rip), %rax
	movq	__impl_Applicative_Strict_liftA3@GOTPCREL(%rip), %rcx
	movq	%rcx, 32(%rax)
	movq	__dict_Evaluation_Strict@GOTPCREL(%rip), %rax
	movq	__impl_Evaluation_Strict_defer@GOTPCREL(%rip), %rcx
	movq	%rcx, (%rax)
	movq	__dict_Evaluation_Strict@GOTPCREL(%rip), %rax
	movq	__impl_Evaluation_Strict_demand@GOTPCREL(%rip), %rcx
	movq	%rcx, 8(%rax)
	addq	$72, %rsp
	.cfi_def_cfa_offset 8
	retq
.LBB0_2:
	.cfi_def_cfa_offset 80
	addq	$72, %rsp
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end0:
	.size	__init_Control_Strict, .Lfunc_end0-__init_Control_Strict
	.cfi_endproc

	.globl	Control_Strict__strict
	.prefalign	4, .Lfunc_end1, nop
	.type	Control_Strict__strict,@function
Control_Strict__strict:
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
	movq	(%rax), %rdi
	callq	Control_Strict__StrictValue@PLT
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
	.size	Control_Strict__strict, .Lfunc_end1-Control_Strict__strict
	.cfi_endproc

	.globl	"Control_Strict__run-strict"
	.prefalign	4, .Lfunc_end2, nop
	.type	"Control_Strict__run-strict",@function
"Control_Strict__run-strict":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$32, %rsp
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
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, -16(%rbp)
	movq	%rdx, %rsp
	movq	%rcx, -16(%rax)
	movq	-16(%rax), %rax
	movl	(%rax), %eax
	testl	%eax, %eax
	je	.LBB2_5
	jmp	.LBB2_3
.LBB2_3:
	leaq	.Lerr_file(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB2_4:
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB2_6
	jmp	.LBB2_7
.LBB2_5:
	movq	-16(%rbp), %rax
	movq	(%rax), %rdi
	callq	Control_Strict____field_StrictValue_0@PLT
	movq	%rax, -24(%rbp)
	jmp	.LBB2_4
.LBB2_6:
	callq	rt_profile_call_exit@PLT
.LBB2_7:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end2:
	.size	"Control_Strict__run-strict", .Lfunc_end2-"Control_Strict__run-strict"
	.cfi_endproc

	.globl	"Control_Strict__total-strict"
	.prefalign	4, .Lfunc_end3, nop
	.type	"Control_Strict__total-strict",@function
"Control_Strict__total-strict":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$32, %rsp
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
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, -16(%rbp)
	movq	%rdx, %rsp
	movq	%rcx, -16(%rax)
	movq	-16(%rax), %rax
	movl	(%rax), %eax
	testl	%eax, %eax
	je	.LBB3_5
	jmp	.LBB3_3
.LBB3_3:
	leaq	.Lerr_file.12(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.11(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB3_4:
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB3_6
	jmp	.LBB3_7
.LBB3_5:
	movq	-16(%rbp), %rax
	movq	(%rax), %rdi
	callq	Control_Strict____field_StrictValue_0@PLT
	movq	%rax, %rdi
	callq	"Control_Evaluation__total-pure"@PLT
	movq	%rax, -24(%rbp)
	jmp	.LBB3_4
.LBB3_6:
	callq	rt_profile_call_exit@PLT
.LBB3_7:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end3:
	.size	"Control_Strict__total-strict", .Lfunc_end3-"Control_Strict__total-strict"
	.cfi_endproc

	.globl	Control_Strict__StrictValue
	.prefalign	4, .Lfunc_end4, nop
	.type	Control_Strict__StrictValue,@function
Control_Strict__StrictValue:
	.cfi_startproc
	pushq	%rax
	.cfi_def_cfa_offset 16
	movq	%rdi, (%rsp)
	xorl	%eax, %eax
	movl	%eax, %edi
	addq	$16, %rdi
	callq	malloc@PLT
	movq	(%rsp), %rdi
	movl	$0, (%rax)
	movq	%rdi, 8(%rax)
	popq	%rcx
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end4:
	.size	Control_Strict__StrictValue, .Lfunc_end4-Control_Strict__StrictValue
	.cfi_endproc

	.weak	Control_Strict____field_StrictValue_0
	.prefalign	4, .Lfunc_end5, nop
	.type	Control_Strict____field_StrictValue_0,@function
Control_Strict____field_StrictValue_0:
	.cfi_startproc
	movq	8(%rdi), %rax
	retq
.Lfunc_end5:
	.size	Control_Strict____field_StrictValue_0, .Lfunc_end5-Control_Strict____field_StrictValue_0
	.cfi_endproc

	.globl	__impl_Functor_Strict_map
	.prefalign	4, .Lfunc_end6, nop
	.type	__impl_Functor_Strict_map,@function
__impl_Functor_Strict_map:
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
	je	.LBB6_2
	leaq	.Lprofile_name.13(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB6_2:
	callq	__monad_live_checkpoint@PLT
	movq	-16(%rbp), %rdx
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	movq	%rax, %rsi
	addq	$-16, %rsi
	movq	%rsi, -32(%rbp)
	movq	%rsi, %rsp
	movq	%rdx, -16(%rax)
	movq	%rsp, %rax
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, -24(%rbp)
	movq	%rdx, %rsp
	movq	%rcx, -16(%rax)
	movq	-16(%rax), %rax
	movl	(%rax), %eax
	testl	%eax, %eax
	je	.LBB6_5
	jmp	.LBB6_3
.LBB6_3:
	leaq	.Lerr_file.15(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.14(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB6_4:
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB6_6
	jmp	.LBB6_7
.LBB6_5:
	movq	-24(%rbp), %rax
	movq	-32(%rbp), %rcx
	movq	(%rcx), %rcx
	movq	%rcx, -56(%rbp)
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -48(%rbp)
	movq	%rcx, %rsp
	movq	(%rax), %rdi
	callq	Control_Strict____field_StrictValue_0@PLT
	movq	-56(%rbp), %rdi
	movq	-48(%rbp), %rdx
	movq	%rax, (%rdx)
	movl	$1, %esi
	callq	rt_closure_calln@PLT
	movq	%rax, %rdi
	callq	Control_Strict__StrictValue@PLT
	movq	%rax, -40(%rbp)
	jmp	.LBB6_4
.LBB6_6:
	callq	rt_profile_call_exit@PLT
.LBB6_7:
	movq	-40(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end6:
	.size	__impl_Functor_Strict_map, .Lfunc_end6-__impl_Functor_Strict_map
	.cfi_endproc

	.globl	__impl_Applicative_Strict_pure
	.prefalign	4, .Lfunc_end7, nop
	.type	__impl_Applicative_Strict_pure,@function
__impl_Applicative_Strict_pure:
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
	leaq	.Lprofile_name.16(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB7_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	movq	(%rax), %rdi
	callq	Control_Strict__StrictValue@PLT
	movq	%rax, -16(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB7_4
	callq	rt_profile_call_exit@PLT
.LBB7_4:
	movq	-16(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end7:
	.size	__impl_Applicative_Strict_pure, .Lfunc_end7-__impl_Applicative_Strict_pure
	.cfi_endproc

	.globl	__impl_Applicative_Strict_applyA
	.prefalign	4, .Lfunc_end8, nop
	.type	__impl_Applicative_Strict_applyA,@function
__impl_Applicative_Strict_applyA:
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
	je	.LBB8_2
	leaq	.Lprofile_name.17(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB8_2:
	callq	__monad_live_checkpoint@PLT
	movq	-16(%rbp), %rsi
	movq	-8(%rbp), %rdx
	movq	%rsp, %rcx
	movq	%rcx, %rax
	addq	$-16, %rax
	movq	%rax, -40(%rbp)
	movq	%rax, %rsp
	movq	%rsi, -16(%rcx)
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -32(%rbp)
	movq	%rcx, %rsp
	movq	%rdx, (%rcx)
	movq	(%rax), %rax
	movslq	(%rax), %rcx
	xorl	%eax, %eax
	cmpq	$0, %rcx
	movb	%al, -17(%rbp)
	je	.LBB8_4
.LBB8_3:
	movb	-17(%rbp), %al
	testb	$1, %al
	jne	.LBB8_5
	jmp	.LBB8_6
.LBB8_4:
	movq	-32(%rbp), %rax
	movq	(%rax), %rax
	movslq	(%rax), %rax
	cmpq	$0, %rax
	sete	%al
	movb	%al, -17(%rbp)
	jmp	.LBB8_3
.LBB8_5:
	movq	-40(%rbp), %rax
	movq	(%rax), %rdi
	callq	Control_Strict____field_StrictValue_0@PLT
	movq	%rax, %rcx
	movq	-32(%rbp), %rax
	movq	%rcx, -64(%rbp)
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -56(%rbp)
	movq	%rcx, %rsp
	movq	(%rax), %rdi
	callq	Control_Strict____field_StrictValue_0@PLT
	movq	-64(%rbp), %rdi
	movq	-56(%rbp), %rdx
	movq	%rax, (%rdx)
	movl	$1, %esi
	callq	rt_closure_calln@PLT
	movq	%rax, %rdi
	callq	Control_Strict__StrictValue@PLT
	movq	%rax, -48(%rbp)
	jmp	.LBB8_7
.LBB8_6:
	leaq	.Lerr_file.19(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.18(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB8_7:
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB8_9
	callq	rt_profile_call_exit@PLT
.LBB8_9:
	movq	-48(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end8:
	.size	__impl_Applicative_Strict_applyA, .Lfunc_end8-__impl_Applicative_Strict_applyA
	.cfi_endproc

	.globl	__impl_Applicative_Strict_liftA
	.prefalign	4, .Lfunc_end9, nop
	.type	__impl_Applicative_Strict_liftA,@function
__impl_Applicative_Strict_liftA:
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
	je	.LBB9_2
	leaq	.Lprofile_name.20(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB9_2:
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
	movq	%rcx, -32(%rbp)
	movq	%rcx, %rsp
	movq	%rdx, (%rcx)
	movq	(%rax), %rdi
	callq	__impl_Applicative_Strict_pure@PLT
	movq	%rax, %rdi
	movq	-32(%rbp), %rax
	movq	(%rax), %rsi
	callq	__impl_Applicative_Strict_applyA@PLT
	movq	%rax, -24(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB9_4
	callq	rt_profile_call_exit@PLT
.LBB9_4:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end9:
	.size	__impl_Applicative_Strict_liftA, .Lfunc_end9-__impl_Applicative_Strict_liftA
	.cfi_endproc

	.globl	__impl_Applicative_Strict_liftA2
	.prefalign	4, .Lfunc_end10, nop
	.type	__impl_Applicative_Strict_liftA2,@function
__impl_Applicative_Strict_liftA2:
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
	leaq	.Lprofile_name.21(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB10_2:
	callq	__monad_live_checkpoint@PLT
	movq	-24(%rbp), %rdi
	movq	-16(%rbp), %rsi
	movq	-8(%rbp), %rdx
	movq	%rsp, %rcx
	movq	%rcx, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rdi, -16(%rcx)
	movq	%rsp, %rcx
	movq	%rcx, %rdi
	addq	$-16, %rdi
	movq	%rdi, -48(%rbp)
	movq	%rdi, %rsp
	movq	%rsi, -16(%rcx)
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -40(%rbp)
	movq	%rcx, %rsp
	movq	%rdx, (%rcx)
	movq	(%rax), %rdi
	callq	__impl_Applicative_Strict_pure@PLT
	movq	%rax, %rdi
	movq	-48(%rbp), %rax
	movq	(%rax), %rsi
	callq	__impl_Applicative_Strict_applyA@PLT
	movq	%rax, %rdi
	movq	-40(%rbp), %rax
	movq	(%rax), %rsi
	callq	__impl_Applicative_Strict_applyA@PLT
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
	.size	__impl_Applicative_Strict_liftA2, .Lfunc_end10-__impl_Applicative_Strict_liftA2
	.cfi_endproc

	.globl	__impl_Applicative_Strict_liftA3
	.prefalign	4, .Lfunc_end11, nop
	.type	__impl_Applicative_Strict_liftA3,@function
__impl_Applicative_Strict_liftA3:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$64, %rsp
	movq	%rdi, -32(%rbp)
	movq	%rsi, -24(%rbp)
	movq	%rdx, -16(%rbp)
	movq	%rcx, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB11_2
	leaq	.Lprofile_name.22(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB11_2:
	callq	__monad_live_checkpoint@PLT
	movq	-32(%rbp), %r8
	movq	-24(%rbp), %rdi
	movq	-16(%rbp), %rsi
	movq	-8(%rbp), %rdx
	movq	%rsp, %rcx
	movq	%rcx, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%r8, -16(%rcx)
	movq	%rsp, %rcx
	movq	%rcx, %r8
	addq	$-16, %r8
	movq	%r8, -64(%rbp)
	movq	%r8, %rsp
	movq	%rdi, -16(%rcx)
	movq	%rsp, %rcx
	movq	%rcx, %rdi
	addq	$-16, %rdi
	movq	%rdi, -56(%rbp)
	movq	%rdi, %rsp
	movq	%rsi, -16(%rcx)
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -48(%rbp)
	movq	%rcx, %rsp
	movq	%rdx, (%rcx)
	movq	(%rax), %rdi
	callq	__impl_Applicative_Strict_pure@PLT
	movq	%rax, %rdi
	movq	-64(%rbp), %rax
	movq	(%rax), %rsi
	callq	__impl_Applicative_Strict_applyA@PLT
	movq	%rax, %rdi
	movq	-56(%rbp), %rax
	movq	(%rax), %rsi
	callq	__impl_Applicative_Strict_applyA@PLT
	movq	%rax, %rdi
	movq	-48(%rbp), %rax
	movq	(%rax), %rsi
	callq	__impl_Applicative_Strict_applyA@PLT
	movq	%rax, -40(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB11_4
	callq	rt_profile_call_exit@PLT
.LBB11_4:
	movq	-40(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end11:
	.size	__impl_Applicative_Strict_liftA3, .Lfunc_end11-__impl_Applicative_Strict_liftA3
	.cfi_endproc

	.globl	__impl_Evaluation_Strict_defer
	.prefalign	4, .Lfunc_end12, nop
	.type	__impl_Evaluation_Strict_defer,@function
__impl_Evaluation_Strict_defer:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$32, %rsp
	movq	%rdi, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB12_2
	leaq	.Lprofile_name.23(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB12_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movq	%rcx, -16(%rax)
	movq	-16(%rax), %rax
	movq	%rax, -32(%rbp)
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, -24(%rbp)
	movq	%rax, %rsp
	xorl	%eax, %eax
	movl	%eax, %edi
	callq	rt_value_int@PLT
	movq	-32(%rbp), %rdi
	movq	-24(%rbp), %rdx
	movq	%rax, (%rdx)
	movl	$1, %esi
	callq	rt_closure_calln@PLT
	movq	%rax, %rdi
	callq	Control_Strict__StrictValue@PLT
	movq	%rax, -16(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB12_4
	callq	rt_profile_call_exit@PLT
.LBB12_4:
	movq	-16(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end12:
	.size	__impl_Evaluation_Strict_defer, .Lfunc_end12-__impl_Evaluation_Strict_defer
	.cfi_endproc

	.globl	__impl_Evaluation_Strict_demand
	.prefalign	4, .Lfunc_end13, nop
	.type	__impl_Evaluation_Strict_demand,@function
__impl_Evaluation_Strict_demand:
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
	je	.LBB13_2
	leaq	.Lprofile_name.24(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB13_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	movq	(%rax), %rdi
	callq	"Control_Strict__run-strict"@PLT
	movq	%rax, -16(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB13_4
	callq	rt_profile_call_exit@PLT
.LBB13_4:
	movq	-16(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end13:
	.size	__impl_Evaluation_Strict_demand, .Lfunc_end13-__impl_Evaluation_Strict_demand
	.cfi_endproc

	.type	__init_Control_Strict_guard,@object
	.local	__init_Control_Strict_guard
	.comm	__init_Control_Strict_guard,1,1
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
	.asciz	"strict"
	.size	.Lprofile_name, 7

	.type	.Lprofile_name.9,@object
.Lprofile_name.9:
	.asciz	"run-strict"
	.size	.Lprofile_name.9, 11

	.type	.Lerr_msg,@object
.Lerr_msg:
	.asciz	"called undefined function 'run-strict'"
	.size	.Lerr_msg, 39

	.type	.Lerr_file,@object
.Lerr_file:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Control/Strict.mon"
	.size	.Lerr_file, 62

	.type	.Lprofile_name.10,@object
.Lprofile_name.10:
	.asciz	"total-strict"
	.size	.Lprofile_name.10, 13

	.type	.Lerr_msg.11,@object
.Lerr_msg.11:
	.asciz	"called undefined function 'total-strict'"
	.size	.Lerr_msg.11, 41

	.type	.Lerr_file.12,@object
.Lerr_file.12:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Control/Strict.mon"
	.size	.Lerr_file.12, 62

	.type	.Lprofile_name.13,@object
.Lprofile_name.13:
	.asciz	"__impl_Functor_Strict_map"
	.size	.Lprofile_name.13, 26

	.type	.Lerr_msg.14,@object
.Lerr_msg.14:
	.asciz	"called undefined function '__impl_Functor_Strict_map'"
	.size	.Lerr_msg.14, 54

	.type	.Lerr_file.15,@object
.Lerr_file.15:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Control/Strict.mon"
	.size	.Lerr_file.15, 62

	.type	__dict_Functor_Strict,@object
	.bss
	.globl	__dict_Functor_Strict
	.p2align	3, 0x0
__dict_Functor_Strict:
	.zero	8
	.size	__dict_Functor_Strict, 8

	.type	.Lprofile_name.16,@object
	.section	.rodata.str1.1,"aMS",@progbits,1
.Lprofile_name.16:
	.asciz	"__impl_Applicative_Strict_pure"
	.size	.Lprofile_name.16, 31

	.type	.Lprofile_name.17,@object
.Lprofile_name.17:
	.asciz	"__impl_Applicative_Strict_applyA"
	.size	.Lprofile_name.17, 33

	.type	.Lerr_msg.18,@object
.Lerr_msg.18:
	.asciz	"called undefined function '__impl_Applicative_Strict_applyA'"
	.size	.Lerr_msg.18, 61

	.type	.Lerr_file.19,@object
.Lerr_file.19:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Control/Strict.mon"
	.size	.Lerr_file.19, 62

	.type	.Lprofile_name.20,@object
.Lprofile_name.20:
	.asciz	"__impl_Applicative_Strict_liftA"
	.size	.Lprofile_name.20, 32

	.type	.Lprofile_name.21,@object
.Lprofile_name.21:
	.asciz	"__impl_Applicative_Strict_liftA2"
	.size	.Lprofile_name.21, 33

	.type	.Lprofile_name.22,@object
.Lprofile_name.22:
	.asciz	"__impl_Applicative_Strict_liftA3"
	.size	.Lprofile_name.22, 33

	.type	__dict_Applicative_Strict,@object
	.bss
	.globl	__dict_Applicative_Strict
	.p2align	4, 0x0
__dict_Applicative_Strict:
	.zero	40
	.size	__dict_Applicative_Strict, 40

	.type	.Lprofile_name.23,@object
	.section	.rodata.str1.1,"aMS",@progbits,1
.Lprofile_name.23:
	.asciz	"__impl_Evaluation_Strict_defer"
	.size	.Lprofile_name.23, 31

	.type	.Lprofile_name.24,@object
.Lprofile_name.24:
	.asciz	"__impl_Evaluation_Strict_demand"
	.size	.Lprofile_name.24, 32

	.type	__dict_Evaluation_Strict,@object
	.bss
	.globl	__dict_Evaluation_Strict
	.p2align	3, 0x0
__dict_Evaluation_Strict:
	.zero	16
	.size	__dict_Evaluation_Strict, 16

	.section	".note.GNU-stack","",@progbits
