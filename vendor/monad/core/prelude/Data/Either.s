	.att_syntax
	.file	"Data.Either"
	.text
	.globl	__init_Data_Either
	.prefalign	4, .Lfunc_end0, nop
	.type	__init_Data_Either,@function
__init_Data_Either:
	.cfi_startproc
	subq	$72, %rsp
	.cfi_def_cfa_offset 80
	testb	$1, __init_Data_Either_guard(%rip)
	jne	.LBB0_2
	movb	$1, __init_Data_Either_guard(%rip)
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
	callq	__init_Data_Eq@PLT
	callq	__init_Data_Functor@PLT
	callq	__init_Control_Applicative@PLT
	movq	__dict_Bifunctor_Either@GOTPCREL(%rip), %rax
	movq	__impl_Bifunctor_Either_bimap@GOTPCREL(%rip), %rcx
	movq	%rcx, (%rax)
	movq	__dict_Bifunctor_Either@GOTPCREL(%rip), %rax
	movq	__impl_Bifunctor_Either_first_x2dmap@GOTPCREL(%rip), %rcx
	movq	%rcx, 8(%rax)
	movq	__dict_Bifunctor_Either@GOTPCREL(%rip), %rax
	movq	__impl_Bifunctor_Either_second_x2dmap@GOTPCREL(%rip), %rcx
	movq	%rcx, 16(%rax)
	movq	__dict_Functor__x28Either_x20e_x29@GOTPCREL(%rip), %rax
	movq	__impl_Functor__x28Either_x20e_x29_map@GOTPCREL(%rip), %rcx
	movq	%rcx, (%rax)
	movq	__dict_Applicative__x28Either_x20e_x29@GOTPCREL(%rip), %rax
	movq	__impl_Applicative__x28Either_x20e_x29_pure@GOTPCREL(%rip), %rcx
	movq	%rcx, (%rax)
	movq	__dict_Applicative__x28Either_x20e_x29@GOTPCREL(%rip), %rax
	movq	__impl_Applicative__x28Either_x20e_x29_applyA@GOTPCREL(%rip), %rcx
	movq	%rcx, 8(%rax)
	movq	__dict_Applicative__x28Either_x20e_x29@GOTPCREL(%rip), %rax
	movq	__impl_Applicative__x28Either_x20e_x29_liftA@GOTPCREL(%rip), %rcx
	movq	%rcx, 16(%rax)
	movq	__dict_Applicative__x28Either_x20e_x29@GOTPCREL(%rip), %rax
	movq	__impl_Applicative__x28Either_x20e_x29_liftA2@GOTPCREL(%rip), %rcx
	movq	%rcx, 24(%rax)
	movq	__dict_Applicative__x28Either_x20e_x29@GOTPCREL(%rip), %rax
	movq	__impl_Applicative__x28Either_x20e_x29_liftA3@GOTPCREL(%rip), %rcx
	movq	%rcx, 32(%rax)
	addq	$72, %rsp
	.cfi_def_cfa_offset 8
	retq
.LBB0_2:
	.cfi_def_cfa_offset 80
	addq	$72, %rsp
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end0:
	.size	__init_Data_Either, .Lfunc_end0-__init_Data_Either
	.cfi_endproc

	.prefalign	4, .Lfunc_end1, nop
	.type	"bimap-either",@function
"bimap-either":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$112, %rsp
	movq	%rdi, -24(%rbp)
	movq	%rsi, -16(%rbp)
	movq	%rdx, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB1_2
	leaq	.Lprofile_name(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB1_2:
	callq	__monad_live_checkpoint@PLT
	movq	-24(%rbp), %rsi
	movq	-16(%rbp), %rdx
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	movq	%rax, %rdi
	addq	$-16, %rdi
	movq	%rdi, -56(%rbp)
	movq	%rdi, %rsp
	movq	%rsi, -16(%rax)
	movq	%rsp, %rax
	movq	%rax, %rsi
	addq	$-16, %rsi
	movq	%rsi, -48(%rbp)
	movq	%rsi, %rsp
	movq	%rdx, -16(%rax)
	movq	%rsp, %rax
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, -40(%rbp)
	movq	%rdx, %rsp
	movq	%rcx, -16(%rax)
	movq	-16(%rax), %rax
	movslq	(%rax), %rax
	movq	%rax, -32(%rbp)
	testq	%rax, %rax
	je	.LBB1_5
	jmp	.LBB1_9
.LBB1_9:
	movq	-32(%rbp), %rax
	subq	$1, %rax
	je	.LBB1_6
	jmp	.LBB1_3
.LBB1_3:
	leaq	.Lerr_file(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB1_4:
	movq	-72(%rbp), %rax
	movq	%rax, -64(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB1_7
	jmp	.LBB1_8
.LBB1_5:
	movq	-40(%rbp), %rax
	movq	-56(%rbp), %rcx
	movq	(%rcx), %rcx
	movq	%rcx, -88(%rbp)
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -80(%rbp)
	movq	%rcx, %rsp
	movq	(%rax), %rdi
	callq	Data_Either____field_Left_0@PLT
	movq	-88(%rbp), %rdi
	movq	-80(%rbp), %rdx
	movq	%rax, (%rdx)
	movl	$1, %esi
	callq	rt_closure_calln@PLT
	movq	%rax, %rdi
	callq	Data_Either__Left@PLT
	movq	%rax, -72(%rbp)
	jmp	.LBB1_4
.LBB1_6:
	movq	-40(%rbp), %rax
	movq	-48(%rbp), %rcx
	movq	(%rcx), %rcx
	movq	%rcx, -104(%rbp)
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -96(%rbp)
	movq	%rcx, %rsp
	movq	(%rax), %rdi
	callq	Data_Either____field_Right_0@PLT
	movq	-104(%rbp), %rdi
	movq	-96(%rbp), %rdx
	movq	%rax, (%rdx)
	movl	$1, %esi
	callq	rt_closure_calln@PLT
	movq	%rax, %rdi
	callq	Data_Either__Right@PLT
	movq	%rax, -72(%rbp)
	jmp	.LBB1_4
.LBB1_7:
	callq	rt_profile_call_exit@PLT
.LBB1_8:
	movq	-64(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end1:
	.size	"bimap-either", .Lfunc_end1-"bimap-either"
	.cfi_endproc

	.prefalign	4, .Lfunc_end2, nop
	.type	"apply-either",@function
"apply-either":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$96, %rsp
	movq	%rdi, -16(%rbp)
	movq	%rsi, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB2_2
	leaq	.Lprofile_name.14(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB2_2:
	callq	__monad_live_checkpoint@PLT
	movq	-16(%rbp), %rsi
	movq	-8(%rbp), %rdx
	movq	%rsp, %rcx
	movq	%rcx, %rax
	addq	$-16, %rax
	movq	%rax, -32(%rbp)
	movq	%rax, %rsp
	movq	%rsi, -16(%rcx)
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -24(%rbp)
	movq	%rcx, %rsp
	movq	%rdx, (%rcx)
	movq	(%rax), %rax
	movslq	(%rax), %rax
	cmpq	$0, %rax
	jne	.LBB2_4
	movq	-32(%rbp), %rax
	movq	(%rax), %rdi
	callq	Data_Either____field_Left_0@PLT
	movq	%rax, %rdi
	callq	Data_Either__Left@PLT
	movq	%rax, -40(%rbp)
	jmp	.LBB2_5
.LBB2_4:
	movq	-32(%rbp), %rax
	movq	(%rax), %rax
	movslq	(%rax), %rcx
	xorl	%eax, %eax
	cmpq	$1, %rcx
	movb	%al, -41(%rbp)
	je	.LBB2_7
	jmp	.LBB2_6
.LBB2_5:
	movq	-40(%rbp), %rax
	movq	%rax, -56(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB2_16
	jmp	.LBB2_17
.LBB2_6:
	movb	-41(%rbp), %al
	testb	$1, %al
	jne	.LBB2_8
	jmp	.LBB2_9
.LBB2_7:
	movq	-24(%rbp), %rax
	movq	(%rax), %rax
	movslq	(%rax), %rax
	cmpq	$0, %rax
	sete	%al
	movb	%al, -41(%rbp)
	jmp	.LBB2_6
.LBB2_8:
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	callq	Data_Either____field_Left_0@PLT
	movq	%rax, %rdi
	callq	Data_Either__Left@PLT
	movq	%rax, -64(%rbp)
	jmp	.LBB2_10
.LBB2_9:
	movq	-32(%rbp), %rax
	movq	(%rax), %rax
	movslq	(%rax), %rcx
	xorl	%eax, %eax
	cmpq	$1, %rcx
	movb	%al, -65(%rbp)
	je	.LBB2_12
	jmp	.LBB2_11
.LBB2_10:
	movq	-64(%rbp), %rax
	movq	%rax, -40(%rbp)
	jmp	.LBB2_5
.LBB2_11:
	movb	-65(%rbp), %al
	testb	$1, %al
	jne	.LBB2_13
	jmp	.LBB2_14
.LBB2_12:
	movq	-24(%rbp), %rax
	movq	(%rax), %rax
	movslq	(%rax), %rax
	cmpq	$1, %rax
	sete	%al
	movb	%al, -65(%rbp)
	jmp	.LBB2_11
.LBB2_13:
	movq	-32(%rbp), %rax
	movq	(%rax), %rdi
	callq	Data_Either____field_Right_0@PLT
	movq	%rax, %rcx
	movq	-24(%rbp), %rax
	movq	%rcx, -96(%rbp)
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -88(%rbp)
	movq	%rcx, %rsp
	movq	(%rax), %rdi
	callq	Data_Either____field_Right_0@PLT
	movq	-96(%rbp), %rdi
	movq	-88(%rbp), %rdx
	movq	%rax, (%rdx)
	movl	$1, %esi
	callq	rt_closure_calln@PLT
	movq	%rax, %rdi
	callq	Data_Either__Right@PLT
	movq	%rax, -80(%rbp)
	jmp	.LBB2_15
.LBB2_14:
	leaq	.Lerr_file.16(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.15(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB2_15:
	movq	-80(%rbp), %rax
	movq	%rax, -64(%rbp)
	jmp	.LBB2_10
.LBB2_16:
	callq	rt_profile_call_exit@PLT
.LBB2_17:
	movq	-56(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end2:
	.size	"apply-either", .Lfunc_end2-"apply-either"
	.cfi_endproc

	.globl	Data_Either__either
	.prefalign	4, .Lfunc_end3, nop
	.type	Data_Either__either,@function
Data_Either__either:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$112, %rsp
	movq	%rdi, -24(%rbp)
	movq	%rsi, -16(%rbp)
	movq	%rdx, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB3_2
	leaq	.Lprofile_name.24(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB3_2:
	callq	__monad_live_checkpoint@PLT
	movq	-24(%rbp), %rcx
	movq	-16(%rbp), %rsi
	movq	-8(%rbp), %rdx
	movq	%rsp, %rax
	movq	%rax, %rdi
	addq	$-16, %rdi
	movq	%rdi, -56(%rbp)
	movq	%rdi, %rsp
	movq	%rcx, -16(%rax)
	movq	%rsp, %rcx
	movq	%rcx, %rdi
	addq	$-16, %rdi
	movq	%rdi, -48(%rbp)
	movq	%rdi, %rsp
	movq	%rsi, -16(%rcx)
	movq	%rsp, %rcx
	movq	%rcx, %rsi
	addq	$-16, %rsi
	movq	%rsi, -40(%rbp)
	movq	%rsi, %rsp
	movq	%rdx, -16(%rcx)
	movq	-16(%rax), %rax
	movslq	(%rax), %rax
	movq	%rax, -32(%rbp)
	testq	%rax, %rax
	je	.LBB3_5
	jmp	.LBB3_9
.LBB3_9:
	movq	-32(%rbp), %rax
	subq	$1, %rax
	je	.LBB3_6
	jmp	.LBB3_3
.LBB3_3:
	leaq	.Lerr_file.26(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.25(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB3_4:
	movq	-72(%rbp), %rax
	movq	%rax, -64(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB3_7
	jmp	.LBB3_8
.LBB3_5:
	movq	-56(%rbp), %rax
	movq	-48(%rbp), %rcx
	movq	(%rcx), %rcx
	movq	%rcx, -88(%rbp)
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -80(%rbp)
	movq	%rcx, %rsp
	movq	(%rax), %rdi
	callq	Data_Either____field_Left_0@PLT
	movq	-88(%rbp), %rdi
	movq	-80(%rbp), %rdx
	movq	%rax, (%rdx)
	movl	$1, %esi
	callq	rt_closure_calln@PLT
	movq	%rax, -72(%rbp)
	jmp	.LBB3_4
.LBB3_6:
	movq	-56(%rbp), %rax
	movq	-40(%rbp), %rcx
	movq	(%rcx), %rcx
	movq	%rcx, -104(%rbp)
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -96(%rbp)
	movq	%rcx, %rsp
	movq	(%rax), %rdi
	callq	Data_Either____field_Right_0@PLT
	movq	-104(%rbp), %rdi
	movq	-96(%rbp), %rdx
	movq	%rax, (%rdx)
	movl	$1, %esi
	callq	rt_closure_calln@PLT
	movq	%rax, -72(%rbp)
	jmp	.LBB3_4
.LBB3_7:
	callq	rt_profile_call_exit@PLT
.LBB3_8:
	movq	-64(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end3:
	.size	Data_Either__either, .Lfunc_end3-Data_Either__either
	.cfi_endproc

	.globl	"Data_Either__left?"
	.prefalign	4, .Lfunc_end4, nop
	.type	"Data_Either__left?",@function
"Data_Either__left?":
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
	je	.LBB4_2
	leaq	.Lprofile_name.27(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB4_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movq	%rcx, -16(%rax)
	movq	-16(%rax), %rax
	movslq	(%rax), %rax
	movq	%rax, -16(%rbp)
	testq	%rax, %rax
	je	.LBB4_5
	jmp	.LBB4_9
.LBB4_9:
	movq	-16(%rbp), %rax
	subq	$1, %rax
	je	.LBB4_6
	jmp	.LBB4_3
.LBB4_3:
	leaq	.Lerr_file.29(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.28(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB4_4:
	movb	-18(%rbp), %al
	movb	%al, -17(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB4_7
	jmp	.LBB4_8
.LBB4_5:
	movb	$1, %al
	movb	%al, -18(%rbp)
	jmp	.LBB4_4
.LBB4_6:
	xorl	%eax, %eax
	movb	%al, -18(%rbp)
	jmp	.LBB4_4
.LBB4_7:
	callq	rt_profile_call_exit@PLT
.LBB4_8:
	movb	-17(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end4:
	.size	"Data_Either__left?", .Lfunc_end4-"Data_Either__left?"
	.cfi_endproc

	.globl	"Data_Either__right?"
	.prefalign	4, .Lfunc_end5, nop
	.type	"Data_Either__right?",@function
"Data_Either__right?":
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
	je	.LBB5_2
	leaq	.Lprofile_name.30(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB5_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movq	%rcx, -16(%rax)
	movq	-16(%rax), %rax
	movslq	(%rax), %rax
	movq	%rax, -16(%rbp)
	testq	%rax, %rax
	je	.LBB5_5
	jmp	.LBB5_9
.LBB5_9:
	movq	-16(%rbp), %rax
	subq	$1, %rax
	je	.LBB5_6
	jmp	.LBB5_3
.LBB5_3:
	leaq	.Lerr_file.32(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.31(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB5_4:
	movb	-18(%rbp), %al
	movb	%al, -17(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB5_7
	jmp	.LBB5_8
.LBB5_5:
	xorl	%eax, %eax
	movb	%al, -18(%rbp)
	jmp	.LBB5_4
.LBB5_6:
	movb	$1, %al
	movb	%al, -18(%rbp)
	jmp	.LBB5_4
.LBB5_7:
	callq	rt_profile_call_exit@PLT
.LBB5_8:
	movb	-17(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end5:
	.size	"Data_Either__right?", .Lfunc_end5-"Data_Either__right?"
	.cfi_endproc

	.globl	Data_Either__fromLeft
	.prefalign	4, .Lfunc_end6, nop
	.type	Data_Either__fromLeft,@function
Data_Either__fromLeft:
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
	leaq	.Lprofile_name.33(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB6_2:
	callq	__monad_live_checkpoint@PLT
	movq	-16(%rbp), %rcx
	movq	-8(%rbp), %rdx
	movq	%rsp, %rax
	movq	%rax, %rsi
	addq	$-16, %rsi
	movq	%rsi, -40(%rbp)
	movq	%rsi, %rsp
	movq	%rcx, -16(%rax)
	movq	%rsp, %rcx
	movq	%rcx, %rsi
	addq	$-16, %rsi
	movq	%rsi, -32(%rbp)
	movq	%rsi, %rsp
	movq	%rdx, -16(%rcx)
	movq	-16(%rax), %rax
	movslq	(%rax), %rax
	movq	%rax, -24(%rbp)
	testq	%rax, %rax
	je	.LBB6_5
	jmp	.LBB6_9
.LBB6_9:
	movq	-24(%rbp), %rax
	subq	$1, %rax
	je	.LBB6_6
	jmp	.LBB6_3
.LBB6_3:
	leaq	.Lerr_file.35(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.34(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB6_4:
	movq	-56(%rbp), %rax
	movq	%rax, -48(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB6_7
	jmp	.LBB6_8
.LBB6_5:
	movq	-40(%rbp), %rax
	movq	(%rax), %rdi
	callq	Data_Either____field_Left_0@PLT
	movq	%rax, -56(%rbp)
	jmp	.LBB6_4
.LBB6_6:
	movq	-32(%rbp), %rax
	movq	(%rax), %rax
	movq	%rax, -56(%rbp)
	jmp	.LBB6_4
.LBB6_7:
	callq	rt_profile_call_exit@PLT
.LBB6_8:
	movq	-48(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end6:
	.size	Data_Either__fromLeft, .Lfunc_end6-Data_Either__fromLeft
	.cfi_endproc

	.globl	Data_Either__fromRight
	.prefalign	4, .Lfunc_end7, nop
	.type	Data_Either__fromRight,@function
Data_Either__fromRight:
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
	je	.LBB7_2
	leaq	.Lprofile_name.36(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB7_2:
	callq	__monad_live_checkpoint@PLT
	movq	-16(%rbp), %rcx
	movq	-8(%rbp), %rdx
	movq	%rsp, %rax
	movq	%rax, %rsi
	addq	$-16, %rsi
	movq	%rsi, -40(%rbp)
	movq	%rsi, %rsp
	movq	%rcx, -16(%rax)
	movq	%rsp, %rcx
	movq	%rcx, %rsi
	addq	$-16, %rsi
	movq	%rsi, -32(%rbp)
	movq	%rsi, %rsp
	movq	%rdx, -16(%rcx)
	movq	-16(%rax), %rax
	movslq	(%rax), %rax
	movq	%rax, -24(%rbp)
	testq	%rax, %rax
	je	.LBB7_5
	jmp	.LBB7_9
.LBB7_9:
	movq	-24(%rbp), %rax
	subq	$1, %rax
	je	.LBB7_6
	jmp	.LBB7_3
.LBB7_3:
	leaq	.Lerr_file.38(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.37(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB7_4:
	movq	-56(%rbp), %rax
	movq	%rax, -48(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB7_7
	jmp	.LBB7_8
.LBB7_5:
	movq	-32(%rbp), %rax
	movq	(%rax), %rax
	movq	%rax, -56(%rbp)
	jmp	.LBB7_4
.LBB7_6:
	movq	-40(%rbp), %rax
	movq	(%rax), %rdi
	callq	Data_Either____field_Right_0@PLT
	movq	%rax, -56(%rbp)
	jmp	.LBB7_4
.LBB7_7:
	callq	rt_profile_call_exit@PLT
.LBB7_8:
	movq	-48(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end7:
	.size	Data_Either__fromRight, .Lfunc_end7-Data_Either__fromRight
	.cfi_endproc

	.globl	Data_Either__mapLeft
	.prefalign	4, .Lfunc_end8, nop
	.type	Data_Either__mapLeft,@function
Data_Either__mapLeft:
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
	leaq	.Lprofile_name.39(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB8_2:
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
	movq	(%rcx), %rdi
	movq	(%rax), %rsi
	callq	__impl_Bifunctor_Either_first_x2dmap@PLT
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
	.size	Data_Either__mapLeft, .Lfunc_end8-Data_Either__mapLeft
	.cfi_endproc

	.globl	Data_Either__mapRight
	.prefalign	4, .Lfunc_end9, nop
	.type	Data_Either__mapRight,@function
Data_Either__mapRight:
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
	leaq	.Lprofile_name.40(%rip), %rdi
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
	movq	%rcx, %rsp
	movq	%rdx, (%rcx)
	movq	(%rcx), %rdi
	movq	(%rax), %rsi
	callq	__impl_Bifunctor_Either_second_x2dmap@PLT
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
	.size	Data_Either__mapRight, .Lfunc_end9-Data_Either__mapRight
	.cfi_endproc

	.globl	Data_Either__flatMap
	.prefalign	4, .Lfunc_end10, nop
	.type	Data_Either__flatMap,@function
Data_Either__flatMap:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$80, %rsp
	movq	%rdi, -16(%rbp)
	movq	%rsi, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB10_2
	leaq	.Lprofile_name.41(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB10_2:
	callq	__monad_live_checkpoint@PLT
	movq	-16(%rbp), %rcx
	movq	-8(%rbp), %rdx
	movq	%rsp, %rax
	movq	%rax, %rsi
	addq	$-16, %rsi
	movq	%rsi, -40(%rbp)
	movq	%rsi, %rsp
	movq	%rcx, -16(%rax)
	movq	%rsp, %rcx
	movq	%rcx, %rsi
	addq	$-16, %rsi
	movq	%rsi, -32(%rbp)
	movq	%rsi, %rsp
	movq	%rdx, -16(%rcx)
	movq	-16(%rax), %rax
	movslq	(%rax), %rax
	movq	%rax, -24(%rbp)
	testq	%rax, %rax
	je	.LBB10_5
	jmp	.LBB10_9
.LBB10_9:
	movq	-24(%rbp), %rax
	subq	$1, %rax
	je	.LBB10_6
	jmp	.LBB10_3
.LBB10_3:
	leaq	.Lerr_file.43(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.42(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB10_4:
	movq	-56(%rbp), %rax
	movq	%rax, -48(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB10_7
	jmp	.LBB10_8
.LBB10_5:
	movq	-40(%rbp), %rax
	movq	(%rax), %rdi
	callq	Data_Either____field_Left_0@PLT
	movq	%rax, %rdi
	callq	Data_Either__Left@PLT
	movq	%rax, -56(%rbp)
	jmp	.LBB10_4
.LBB10_6:
	movq	-40(%rbp), %rax
	movq	-32(%rbp), %rcx
	movq	(%rcx), %rcx
	movq	%rcx, -72(%rbp)
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -64(%rbp)
	movq	%rcx, %rsp
	movq	(%rax), %rdi
	callq	Data_Either____field_Right_0@PLT
	movq	-72(%rbp), %rdi
	movq	-64(%rbp), %rdx
	movq	%rax, (%rdx)
	movl	$1, %esi
	callq	rt_closure_calln@PLT
	movq	%rax, -56(%rbp)
	jmp	.LBB10_4
.LBB10_7:
	callq	rt_profile_call_exit@PLT
.LBB10_8:
	movq	-48(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end10:
	.size	Data_Either__flatMap, .Lfunc_end10-Data_Either__flatMap
	.cfi_endproc

	.globl	Data_Either__mapBoth
	.prefalign	4, .Lfunc_end11, nop
	.type	Data_Either__mapBoth,@function
Data_Either__mapBoth:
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
	je	.LBB11_2
	leaq	.Lprofile_name.44(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB11_2:
	callq	__monad_live_checkpoint@PLT
	movq	-24(%rbp), %rdx
	movq	-16(%rbp), %rdi
	movq	-8(%rbp), %rsi
	movq	%rsp, %rcx
	movq	%rcx, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rdx, -16(%rcx)
	movq	%rsp, %rcx
	movq	%rcx, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movq	%rdi, -16(%rcx)
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, %rsp
	movq	%rsi, (%rcx)
	movq	(%rdx), %rdi
	movq	(%rcx), %rsi
	movq	(%rax), %rdx
	callq	__impl_Bifunctor_Either_bimap@PLT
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
	.size	Data_Either__mapBoth, .Lfunc_end11-Data_Either__mapBoth
	.cfi_endproc

	.prefalign	4, .Lfunc_end12, nop
	.type	"eq-either-kernel?",@function
"eq-either-kernel?":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$80, %rsp
	movq	%rdi, -16(%rbp)
	movq	%rsi, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB12_2
	leaq	.Lprofile_name.45(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB12_2:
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
	je	.LBB12_4
.LBB12_3:
	movb	-17(%rbp), %al
	testb	$1, %al
	jne	.LBB12_5
	jmp	.LBB12_6
.LBB12_4:
	movq	-32(%rbp), %rax
	movq	(%rax), %rax
	movslq	(%rax), %rax
	cmpq	$0, %rax
	sete	%al
	movb	%al, -17(%rbp)
	jmp	.LBB12_3
.LBB12_5:
	movq	-40(%rbp), %rax
	movq	(%rax), %rdi
	callq	Data_Either____field_Left_0@PLT
	movq	%rax, %rdi
	callq	rt_unbox_float@PLT
	movq	-32(%rbp), %rax
	movsd	%xmm0, -56(%rbp)
	movq	(%rax), %rdi
	callq	Data_Either____field_Left_0@PLT
	movq	%rax, %rdi
	callq	rt_unbox_float@PLT
	movaps	%xmm0, %xmm1
	movsd	-56(%rbp), %xmm0
	callq	__impl_Eq_Float_eq_x3f@PLT
	movb	%al, -41(%rbp)
	jmp	.LBB12_7
.LBB12_6:
	movq	-40(%rbp), %rax
	movq	(%rax), %rax
	movslq	(%rax), %rcx
	xorl	%eax, %eax
	cmpq	$1, %rcx
	movb	%al, -57(%rbp)
	je	.LBB12_9
	jmp	.LBB12_8
.LBB12_7:
	movb	-41(%rbp), %al
	movb	%al, -58(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB12_13
	jmp	.LBB12_14
.LBB12_8:
	movb	-57(%rbp), %al
	testb	$1, %al
	jne	.LBB12_10
	jmp	.LBB12_11
.LBB12_9:
	movq	-32(%rbp), %rax
	movq	(%rax), %rax
	movslq	(%rax), %rax
	cmpq	$1, %rax
	sete	%al
	movb	%al, -57(%rbp)
	jmp	.LBB12_8
.LBB12_10:
	movq	-40(%rbp), %rax
	movq	(%rax), %rdi
	callq	Data_Either____field_Right_0@PLT
	movq	%rax, %rdi
	callq	rt_unbox_float@PLT
	movq	-32(%rbp), %rax
	movsd	%xmm0, -72(%rbp)
	movq	(%rax), %rdi
	callq	Data_Either____field_Right_0@PLT
	movq	%rax, %rdi
	callq	rt_unbox_float@PLT
	movaps	%xmm0, %xmm1
	movsd	-72(%rbp), %xmm0
	callq	__impl_Eq_Float_eq_x3f@PLT
	movb	%al, -59(%rbp)
	jmp	.LBB12_12
.LBB12_11:
	xorl	%eax, %eax
	movb	%al, -59(%rbp)
	jmp	.LBB12_12
.LBB12_12:
	movb	-59(%rbp), %al
	movb	%al, -41(%rbp)
	jmp	.LBB12_7
.LBB12_13:
	callq	rt_profile_call_exit@PLT
.LBB12_14:
	movb	-58(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end12:
	.size	"eq-either-kernel?", .Lfunc_end12-"eq-either-kernel?"
	.cfi_endproc

	.prefalign	4, .Lfunc_end13, nop
	.type	"eq-either?",@function
"eq-either?":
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
	leaq	.Lprofile_name.46(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB13_2:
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
	callq	"eq-either-kernel?"
	movb	%al, -17(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB13_4
	callq	rt_profile_call_exit@PLT
.LBB13_4:
	movb	-17(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end13:
	.size	"eq-either?", .Lfunc_end13-"eq-either?"
	.cfi_endproc

	.prefalign	4, .Lfunc_end14, nop
	.type	"test-left-int",@function
"test-left-int":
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
	je	.LBB14_2
	leaq	.Lprofile_name.47(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB14_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	movq	(%rax), %rdi
	callq	rt_value_int@PLT
	movq	%rax, %rdi
	callq	Data_Either__Left@PLT
	movq	%rax, -16(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB14_4
	callq	rt_profile_call_exit@PLT
.LBB14_4:
	movq	-16(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end14:
	.size	"test-left-int", .Lfunc_end14-"test-left-int"
	.cfi_endproc

	.prefalign	4, .Lfunc_end15, nop
	.type	"test-right-int",@function
"test-right-int":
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
	je	.LBB15_2
	leaq	.Lprofile_name.48(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB15_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	movq	(%rax), %rdi
	callq	rt_value_int@PLT
	movq	%rax, %rdi
	callq	Data_Either__Right@PLT
	movq	%rax, -16(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB15_4
	callq	rt_profile_call_exit@PLT
.LBB15_4:
	movq	-16(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end15:
	.size	"test-right-int", .Lfunc_end15-"test-right-int"
	.cfi_endproc

	.globl	Data_Either__Left
	.prefalign	4, .Lfunc_end16, nop
	.type	Data_Either__Left,@function
Data_Either__Left:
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
.Lfunc_end16:
	.size	Data_Either__Left, .Lfunc_end16-Data_Either__Left
	.cfi_endproc

	.weak	Data_Either____field_Left_0
	.prefalign	4, .Lfunc_end17, nop
	.type	Data_Either____field_Left_0,@function
Data_Either____field_Left_0:
	.cfi_startproc
	movq	8(%rdi), %rax
	retq
.Lfunc_end17:
	.size	Data_Either____field_Left_0, .Lfunc_end17-Data_Either____field_Left_0
	.cfi_endproc

	.globl	Data_Either__Right
	.prefalign	4, .Lfunc_end18, nop
	.type	Data_Either__Right,@function
Data_Either__Right:
	.cfi_startproc
	pushq	%rax
	.cfi_def_cfa_offset 16
	movq	%rdi, (%rsp)
	xorl	%eax, %eax
	movl	%eax, %edi
	addq	$16, %rdi
	callq	malloc@PLT
	movq	(%rsp), %rdi
	movl	$1, (%rax)
	movq	%rdi, 8(%rax)
	popq	%rcx
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end18:
	.size	Data_Either__Right, .Lfunc_end18-Data_Either__Right
	.cfi_endproc

	.weak	Data_Either____field_Right_0
	.prefalign	4, .Lfunc_end19, nop
	.type	Data_Either____field_Right_0,@function
Data_Either____field_Right_0:
	.cfi_startproc
	movq	8(%rdi), %rax
	retq
.Lfunc_end19:
	.size	Data_Either____field_Right_0, .Lfunc_end19-Data_Either____field_Right_0
	.cfi_endproc

	.globl	__impl_Bifunctor_Either_bimap
	.prefalign	4, .Lfunc_end20, nop
	.type	__impl_Bifunctor_Either_bimap,@function
__impl_Bifunctor_Either_bimap:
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
	je	.LBB20_2
	leaq	.Lprofile_name.9(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB20_2:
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
	callq	"bimap-either"
	movq	%rax, -32(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB20_4
	callq	rt_profile_call_exit@PLT
.LBB20_4:
	movq	-32(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end20:
	.size	__impl_Bifunctor_Either_bimap, .Lfunc_end20-__impl_Bifunctor_Either_bimap
	.cfi_endproc

	.globl	__impl_Bifunctor_Either_first_x2dmap
	.prefalign	4, .Lfunc_end21, nop
	.type	__impl_Bifunctor_Either_first_x2dmap,@function
__impl_Bifunctor_Either_first_x2dmap:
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
	leaq	.Lprofile_name.10(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB21_2:
	callq	__monad_live_checkpoint@PLT
	movq	-16(%rbp), %rcx
	movq	-8(%rbp), %rdx
	movq	%rsp, %rax
	movq	%rax, %rsi
	addq	$-16, %rsi
	movq	%rsi, %rsp
	movq	%rcx, -16(%rax)
	movq	%rsp, %rcx
	movq	%rcx, %rsi
	addq	$-16, %rsi
	movq	%rsi, -32(%rbp)
	movq	%rsi, %rsp
	movq	%rdx, -16(%rcx)
	movq	-16(%rax), %rax
	movq	%rax, -40(%rbp)
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, -48(%rbp)
	movq	%rax, %rsp
	movq	$0, (%rax)
	leaq	__anon_val_29(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %esi
	xorl	%edx, %edx
	movl	$1, %ecx
	callq	rt_value_closure@PLT
	movq	-48(%rbp), %rcx
	movq	-40(%rbp), %rdi
	movq	%rax, %rsi
	movq	-32(%rbp), %rax
	movq	%rsi, (%rcx)
	movq	(%rax), %rdx
	callq	__impl_Bifunctor_Either_bimap@PLT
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
	.size	__impl_Bifunctor_Either_first_x2dmap, .Lfunc_end21-__impl_Bifunctor_Either_first_x2dmap
	.cfi_endproc

	.prefalign	4, .Lfunc_end22, nop
	.type	__anon_val_29,@function
__anon_val_29:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$32, %rsp
	movq	%rdi, -16(%rbp)
	movq	%rdx, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB22_2
	leaq	.Lprofile_name.11(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB22_2:
	callq	__monad_live_checkpoint@PLT
	movq	-16(%rbp), %rsi
	leaq	__anon_val_29(%rip), %rdi
	xorl	%edx, %edx
	movl	$1, %ecx
	callq	rt_value_closure@PLT
	movq	%rax, %rdx
	movq	-8(%rbp), %rax
	movq	%rsp, %rcx
	movq	%rcx, %rsi
	addq	$-16, %rsi
	movq	%rsi, %rsp
	movq	%rdx, -16(%rcx)
	movq	(%rax), %rcx
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	movq	(%rax), %rax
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
	.size	__anon_val_29, .Lfunc_end22-__anon_val_29
	.cfi_endproc

	.globl	__impl_Bifunctor_Either_second_x2dmap
	.prefalign	4, .Lfunc_end23, nop
	.type	__impl_Bifunctor_Either_second_x2dmap,@function
__impl_Bifunctor_Either_second_x2dmap:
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
	je	.LBB23_2
	leaq	.Lprofile_name.12(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB23_2:
	callq	__monad_live_checkpoint@PLT
	movq	-16(%rbp), %rdx
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	movq	%rax, %rsi
	addq	$-16, %rsi
	movq	%rsi, -40(%rbp)
	movq	%rsi, %rsp
	movq	%rdx, -16(%rax)
	movq	%rsp, %rax
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, -32(%rbp)
	movq	%rdx, %rsp
	movq	%rcx, -16(%rax)
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, -48(%rbp)
	movq	%rax, %rsp
	movq	$0, (%rax)
	leaq	__anon_val_30(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %esi
	xorl	%edx, %edx
	movl	$1, %ecx
	callq	rt_value_closure@PLT
	movq	-48(%rbp), %rdx
	movq	-40(%rbp), %rcx
	movq	%rax, %rdi
	movq	-32(%rbp), %rax
	movq	%rdi, (%rdx)
	movq	(%rcx), %rsi
	movq	(%rax), %rdx
	callq	__impl_Bifunctor_Either_bimap@PLT
	movq	%rax, -24(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB23_4
	callq	rt_profile_call_exit@PLT
.LBB23_4:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end23:
	.size	__impl_Bifunctor_Either_second_x2dmap, .Lfunc_end23-__impl_Bifunctor_Either_second_x2dmap
	.cfi_endproc

	.prefalign	4, .Lfunc_end24, nop
	.type	__anon_val_30,@function
__anon_val_30:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$32, %rsp
	movq	%rdi, -16(%rbp)
	movq	%rdx, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB24_2
	leaq	.Lprofile_name.13(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB24_2:
	callq	__monad_live_checkpoint@PLT
	movq	-16(%rbp), %rsi
	leaq	__anon_val_30(%rip), %rdi
	xorl	%edx, %edx
	movl	$1, %ecx
	callq	rt_value_closure@PLT
	movq	%rax, %rdx
	movq	-8(%rbp), %rax
	movq	%rsp, %rcx
	movq	%rcx, %rsi
	addq	$-16, %rsi
	movq	%rsi, %rsp
	movq	%rdx, -16(%rcx)
	movq	(%rax), %rcx
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	movq	(%rax), %rax
	movq	%rax, -24(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB24_4
	callq	rt_profile_call_exit@PLT
.LBB24_4:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end24:
	.size	__anon_val_30, .Lfunc_end24-__anon_val_30
	.cfi_endproc

	.globl	__impl_Functor__x28Either_x20e_x29_map
	.prefalign	4, .Lfunc_end25, nop
	.type	__impl_Functor__x28Either_x20e_x29_map,@function
__impl_Functor__x28Either_x20e_x29_map:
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
	je	.LBB25_2
	leaq	.Lprofile_name.17(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB25_2:
	callq	__monad_live_checkpoint@PLT
	movq	-16(%rbp), %rdx
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	movq	%rax, %rsi
	addq	$-16, %rsi
	movq	%rsi, -40(%rbp)
	movq	%rsi, %rsp
	movq	%rdx, -16(%rax)
	movq	%rsp, %rax
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, -32(%rbp)
	movq	%rdx, %rsp
	movq	%rcx, -16(%rax)
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, -48(%rbp)
	movq	%rax, %rsp
	movq	$0, (%rax)
	leaq	__anon_val_31(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %esi
	xorl	%edx, %edx
	movl	$1, %ecx
	callq	rt_value_closure@PLT
	movq	-48(%rbp), %rdx
	movq	-40(%rbp), %rcx
	movq	%rax, %rdi
	movq	-32(%rbp), %rax
	movq	%rdi, (%rdx)
	movq	(%rcx), %rsi
	movq	(%rax), %rdx
	callq	"bimap-either"
	movq	%rax, -24(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB25_4
	callq	rt_profile_call_exit@PLT
.LBB25_4:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end25:
	.size	__impl_Functor__x28Either_x20e_x29_map, .Lfunc_end25-__impl_Functor__x28Either_x20e_x29_map
	.cfi_endproc

	.prefalign	4, .Lfunc_end26, nop
	.type	__anon_val_31,@function
__anon_val_31:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$32, %rsp
	movq	%rdi, -16(%rbp)
	movq	%rdx, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB26_2
	leaq	.Lprofile_name.18(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB26_2:
	callq	__monad_live_checkpoint@PLT
	movq	-16(%rbp), %rsi
	leaq	__anon_val_31(%rip), %rdi
	xorl	%edx, %edx
	movl	$1, %ecx
	callq	rt_value_closure@PLT
	movq	%rax, %rdx
	movq	-8(%rbp), %rax
	movq	%rsp, %rcx
	movq	%rcx, %rsi
	addq	$-16, %rsi
	movq	%rsi, %rsp
	movq	%rdx, -16(%rcx)
	movq	(%rax), %rcx
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	movq	(%rax), %rax
	movq	%rax, -24(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB26_4
	callq	rt_profile_call_exit@PLT
.LBB26_4:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end26:
	.size	__anon_val_31, .Lfunc_end26-__anon_val_31
	.cfi_endproc

	.globl	__impl_Applicative__x28Either_x20e_x29_pure
	.prefalign	4, .Lfunc_end27, nop
	.type	__impl_Applicative__x28Either_x20e_x29_pure,@function
__impl_Applicative__x28Either_x20e_x29_pure:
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
	je	.LBB27_2
	leaq	.Lprofile_name.19(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB27_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	movq	(%rax), %rdi
	callq	Data_Either__Right@PLT
	movq	%rax, -16(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB27_4
	callq	rt_profile_call_exit@PLT
.LBB27_4:
	movq	-16(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end27:
	.size	__impl_Applicative__x28Either_x20e_x29_pure, .Lfunc_end27-__impl_Applicative__x28Either_x20e_x29_pure
	.cfi_endproc

	.globl	__impl_Applicative__x28Either_x20e_x29_applyA
	.prefalign	4, .Lfunc_end28, nop
	.type	__impl_Applicative__x28Either_x20e_x29_applyA,@function
__impl_Applicative__x28Either_x20e_x29_applyA:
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
	je	.LBB28_2
	leaq	.Lprofile_name.20(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB28_2:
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
	callq	"apply-either"
	movq	%rax, -24(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB28_4
	callq	rt_profile_call_exit@PLT
.LBB28_4:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end28:
	.size	__impl_Applicative__x28Either_x20e_x29_applyA, .Lfunc_end28-__impl_Applicative__x28Either_x20e_x29_applyA
	.cfi_endproc

	.globl	__impl_Applicative__x28Either_x20e_x29_liftA
	.prefalign	4, .Lfunc_end29, nop
	.type	__impl_Applicative__x28Either_x20e_x29_liftA,@function
__impl_Applicative__x28Either_x20e_x29_liftA:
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
	je	.LBB29_2
	leaq	.Lprofile_name.21(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB29_2:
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
	callq	__impl_Applicative__x28Either_x20e_x29_pure@PLT
	movq	%rax, %rdi
	movq	-32(%rbp), %rax
	movq	(%rax), %rsi
	callq	__impl_Applicative__x28Either_x20e_x29_applyA@PLT
	movq	%rax, -24(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB29_4
	callq	rt_profile_call_exit@PLT
.LBB29_4:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end29:
	.size	__impl_Applicative__x28Either_x20e_x29_liftA, .Lfunc_end29-__impl_Applicative__x28Either_x20e_x29_liftA
	.cfi_endproc

	.globl	__impl_Applicative__x28Either_x20e_x29_liftA2
	.prefalign	4, .Lfunc_end30, nop
	.type	__impl_Applicative__x28Either_x20e_x29_liftA2,@function
__impl_Applicative__x28Either_x20e_x29_liftA2:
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
	je	.LBB30_2
	leaq	.Lprofile_name.22(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB30_2:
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
	callq	__impl_Applicative__x28Either_x20e_x29_pure@PLT
	movq	%rax, %rdi
	movq	-48(%rbp), %rax
	movq	(%rax), %rsi
	callq	__impl_Applicative__x28Either_x20e_x29_applyA@PLT
	movq	%rax, %rdi
	movq	-40(%rbp), %rax
	movq	(%rax), %rsi
	callq	__impl_Applicative__x28Either_x20e_x29_applyA@PLT
	movq	%rax, -32(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB30_4
	callq	rt_profile_call_exit@PLT
.LBB30_4:
	movq	-32(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end30:
	.size	__impl_Applicative__x28Either_x20e_x29_liftA2, .Lfunc_end30-__impl_Applicative__x28Either_x20e_x29_liftA2
	.cfi_endproc

	.globl	__impl_Applicative__x28Either_x20e_x29_liftA3
	.prefalign	4, .Lfunc_end31, nop
	.type	__impl_Applicative__x28Either_x20e_x29_liftA3,@function
__impl_Applicative__x28Either_x20e_x29_liftA3:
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
	je	.LBB31_2
	leaq	.Lprofile_name.23(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB31_2:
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
	callq	__impl_Applicative__x28Either_x20e_x29_pure@PLT
	movq	%rax, %rdi
	movq	-64(%rbp), %rax
	movq	(%rax), %rsi
	callq	__impl_Applicative__x28Either_x20e_x29_applyA@PLT
	movq	%rax, %rdi
	movq	-56(%rbp), %rax
	movq	(%rax), %rsi
	callq	__impl_Applicative__x28Either_x20e_x29_applyA@PLT
	movq	%rax, %rdi
	movq	-48(%rbp), %rax
	movq	(%rax), %rsi
	callq	__impl_Applicative__x28Either_x20e_x29_applyA@PLT
	movq	%rax, -40(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB31_4
	callq	rt_profile_call_exit@PLT
.LBB31_4:
	movq	-40(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end31:
	.size	__impl_Applicative__x28Either_x20e_x29_liftA3, .Lfunc_end31-__impl_Applicative__x28Either_x20e_x29_liftA3
	.cfi_endproc

	.type	__init_Data_Either_guard,@object
	.local	__init_Data_Either_guard
	.comm	__init_Data_Either_guard,1,1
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
	.asciz	"bimap-either"
	.size	.Lprofile_name, 13

	.type	.Lerr_msg,@object
.Lerr_msg:
	.asciz	"called undefined function 'bimap-either'"
	.size	.Lerr_msg, 41

	.type	.Lerr_file,@object
.Lerr_file:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Either.mon"
	.size	.Lerr_file, 59

	.type	.Lprofile_name.9,@object
.Lprofile_name.9:
	.asciz	"__impl_Bifunctor_Either_bimap"
	.size	.Lprofile_name.9, 30

	.type	.Lprofile_name.10,@object
.Lprofile_name.10:
	.asciz	"__impl_Bifunctor_Either_first_x2dmap"
	.size	.Lprofile_name.10, 37

	.type	.Lprofile_name.11,@object
.Lprofile_name.11:
	.asciz	"__anon_val_29"
	.size	.Lprofile_name.11, 14

	.type	.Lprofile_name.12,@object
.Lprofile_name.12:
	.asciz	"__impl_Bifunctor_Either_second_x2dmap"
	.size	.Lprofile_name.12, 38

	.type	.Lprofile_name.13,@object
.Lprofile_name.13:
	.asciz	"__anon_val_30"
	.size	.Lprofile_name.13, 14

	.type	__dict_Bifunctor_Either,@object
	.bss
	.globl	__dict_Bifunctor_Either
	.p2align	4, 0x0
__dict_Bifunctor_Either:
	.zero	24
	.size	__dict_Bifunctor_Either, 24

	.type	.Lprofile_name.14,@object
	.section	.rodata.str1.1,"aMS",@progbits,1
.Lprofile_name.14:
	.asciz	"apply-either"
	.size	.Lprofile_name.14, 13

	.type	.Lerr_msg.15,@object
.Lerr_msg.15:
	.asciz	"called undefined function 'apply-either'"
	.size	.Lerr_msg.15, 41

	.type	.Lerr_file.16,@object
.Lerr_file.16:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Either.mon"
	.size	.Lerr_file.16, 59

	.type	.Lprofile_name.17,@object
.Lprofile_name.17:
	.asciz	"__impl_Functor__x28Either_x20e_x29_map"
	.size	.Lprofile_name.17, 39

	.type	.Lprofile_name.18,@object
.Lprofile_name.18:
	.asciz	"__anon_val_31"
	.size	.Lprofile_name.18, 14

	.type	__dict_Functor__x28Either_x20e_x29,@object
	.bss
	.globl	__dict_Functor__x28Either_x20e_x29
	.p2align	3, 0x0
__dict_Functor__x28Either_x20e_x29:
	.zero	8
	.size	__dict_Functor__x28Either_x20e_x29, 8

	.type	.Lprofile_name.19,@object
	.section	.rodata.str1.1,"aMS",@progbits,1
.Lprofile_name.19:
	.asciz	"__impl_Applicative__x28Either_x20e_x29_pure"
	.size	.Lprofile_name.19, 44

	.type	.Lprofile_name.20,@object
.Lprofile_name.20:
	.asciz	"__impl_Applicative__x28Either_x20e_x29_applyA"
	.size	.Lprofile_name.20, 46

	.type	.Lprofile_name.21,@object
.Lprofile_name.21:
	.asciz	"__impl_Applicative__x28Either_x20e_x29_liftA"
	.size	.Lprofile_name.21, 45

	.type	.Lprofile_name.22,@object
.Lprofile_name.22:
	.asciz	"__impl_Applicative__x28Either_x20e_x29_liftA2"
	.size	.Lprofile_name.22, 46

	.type	.Lprofile_name.23,@object
.Lprofile_name.23:
	.asciz	"__impl_Applicative__x28Either_x20e_x29_liftA3"
	.size	.Lprofile_name.23, 46

	.type	__dict_Applicative__x28Either_x20e_x29,@object
	.bss
	.globl	__dict_Applicative__x28Either_x20e_x29
	.p2align	4, 0x0
__dict_Applicative__x28Either_x20e_x29:
	.zero	40
	.size	__dict_Applicative__x28Either_x20e_x29, 40

	.type	.Lprofile_name.24,@object
	.section	.rodata.str1.1,"aMS",@progbits,1
.Lprofile_name.24:
	.asciz	"Either.either"
	.size	.Lprofile_name.24, 14

	.type	.Lerr_msg.25,@object
.Lerr_msg.25:
	.asciz	"called undefined function 'Either.either'"
	.size	.Lerr_msg.25, 42

	.type	.Lerr_file.26,@object
.Lerr_file.26:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Either.mon"
	.size	.Lerr_file.26, 59

	.type	.Lprofile_name.27,@object
.Lprofile_name.27:
	.asciz	"Either.left?"
	.size	.Lprofile_name.27, 13

	.type	.Lerr_msg.28,@object
.Lerr_msg.28:
	.asciz	"called undefined function 'Either.left?'"
	.size	.Lerr_msg.28, 41

	.type	.Lerr_file.29,@object
.Lerr_file.29:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Either.mon"
	.size	.Lerr_file.29, 59

	.type	.Lprofile_name.30,@object
.Lprofile_name.30:
	.asciz	"Either.right?"
	.size	.Lprofile_name.30, 14

	.type	.Lerr_msg.31,@object
.Lerr_msg.31:
	.asciz	"called undefined function 'Either.right?'"
	.size	.Lerr_msg.31, 42

	.type	.Lerr_file.32,@object
.Lerr_file.32:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Either.mon"
	.size	.Lerr_file.32, 59

	.type	.Lprofile_name.33,@object
.Lprofile_name.33:
	.asciz	"Either.fromLeft"
	.size	.Lprofile_name.33, 16

	.type	.Lerr_msg.34,@object
.Lerr_msg.34:
	.asciz	"called undefined function 'Either.fromLeft'"
	.size	.Lerr_msg.34, 44

	.type	.Lerr_file.35,@object
.Lerr_file.35:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Either.mon"
	.size	.Lerr_file.35, 59

	.type	.Lprofile_name.36,@object
.Lprofile_name.36:
	.asciz	"Either.fromRight"
	.size	.Lprofile_name.36, 17

	.type	.Lerr_msg.37,@object
.Lerr_msg.37:
	.asciz	"called undefined function 'Either.fromRight'"
	.size	.Lerr_msg.37, 45

	.type	.Lerr_file.38,@object
.Lerr_file.38:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Either.mon"
	.size	.Lerr_file.38, 59

	.type	.Lprofile_name.39,@object
.Lprofile_name.39:
	.asciz	"Either.mapLeft"
	.size	.Lprofile_name.39, 15

	.type	.Lprofile_name.40,@object
.Lprofile_name.40:
	.asciz	"Either.mapRight"
	.size	.Lprofile_name.40, 16

	.type	.Lprofile_name.41,@object
.Lprofile_name.41:
	.asciz	"Either.flatMap"
	.size	.Lprofile_name.41, 15

	.type	.Lerr_msg.42,@object
.Lerr_msg.42:
	.asciz	"called undefined function 'Either.flatMap'"
	.size	.Lerr_msg.42, 43

	.type	.Lerr_file.43,@object
.Lerr_file.43:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Either.mon"
	.size	.Lerr_file.43, 59

	.type	.Lprofile_name.44,@object
.Lprofile_name.44:
	.asciz	"Either.mapBoth"
	.size	.Lprofile_name.44, 15

	.type	.Lprofile_name.45,@object
.Lprofile_name.45:
	.asciz	"eq-either-kernel?"
	.size	.Lprofile_name.45, 18

	.type	.Lprofile_name.46,@object
.Lprofile_name.46:
	.asciz	"eq-either?"
	.size	.Lprofile_name.46, 11

	.type	.Lprofile_name.47,@object
.Lprofile_name.47:
	.asciz	"test-left-int"
	.size	.Lprofile_name.47, 14

	.type	.Lprofile_name.48,@object
.Lprofile_name.48:
	.asciz	"test-right-int"
	.size	.Lprofile_name.48, 15

	.section	".note.GNU-stack","",@progbits
