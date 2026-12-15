	.att_syntax
	.file	"Data.Tuple"
	.text
	.globl	__init_Data_Tuple
	.prefalign	4, .Lfunc_end0, nop
	.type	__init_Data_Tuple,@function
__init_Data_Tuple:
	.cfi_startproc
	subq	$72, %rsp
	.cfi_def_cfa_offset 80
	testb	$1, __init_Data_Tuple_guard(%rip)
	jne	.LBB0_2
	movb	$1, __init_Data_Tuple_guard(%rip)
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
	callq	__init_Data_Eq@PLT
	addq	$72, %rsp
	.cfi_def_cfa_offset 8
	retq
.LBB0_2:
	.cfi_def_cfa_offset 80
	addq	$72, %rsp
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end0:
	.size	__init_Data_Tuple, .Lfunc_end0-__init_Data_Tuple
	.cfi_endproc

	.globl	Data_Tuple__fst
	.prefalign	4, .Lfunc_end1, nop
	.type	Data_Tuple__fst,@function
Data_Tuple__fst:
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
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	xorl	%eax, %eax
	movl	%eax, %esi
	callq	rt_list_nth@PLT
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
	.size	Data_Tuple__fst, .Lfunc_end1-Data_Tuple__fst
	.cfi_endproc

	.globl	Data_Tuple__snd
	.prefalign	4, .Lfunc_end2, nop
	.type	Data_Tuple__snd,@function
Data_Tuple__snd:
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
	movq	(%rax), %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	movl	$1, %esi
	callq	rt_list_nth@PLT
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
	.size	Data_Tuple__snd, .Lfunc_end2-Data_Tuple__snd
	.cfi_endproc

	.globl	Data_Tuple__pair
	.prefalign	4, .Lfunc_end3, nop
	.type	Data_Tuple__pair,@function
Data_Tuple__pair:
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
	je	.LBB3_2
	leaq	.Lprofile_name.10(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB3_2:
	callq	__monad_live_checkpoint@PLT
	movq	-16(%rbp), %rdx
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	movq	%rax, %rsi
	addq	$-16, %rsi
	movq	%rsi, -48(%rbp)
	movq	%rsi, %rsp
	movq	%rdx, -16(%rax)
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, -40(%rbp)
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	callq	rt_list_new@PLT
	movq	%rax, %rdi
	movq	-48(%rbp), %rax
	movq	%rdi, -32(%rbp)
	movq	(%rax), %rsi
	callq	rt_list_append@PLT
	movq	-40(%rbp), %rax
	movq	-32(%rbp), %rdi
	movq	(%rax), %rsi
	callq	rt_list_append@PLT
	movq	-32(%rbp), %rdi
	callq	rt_value_list@PLT
	movq	%rax, -24(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB3_4
	callq	rt_profile_call_exit@PLT
.LBB3_4:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end3:
	.size	Data_Tuple__pair, .Lfunc_end3-Data_Tuple__pair
	.cfi_endproc

	.globl	Data_Tuple__swap
	.prefalign	4, .Lfunc_end4, nop
	.type	Data_Tuple__swap,@function
Data_Tuple__swap:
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
	leaq	.Lprofile_name.11(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB4_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, -32(%rbp)
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	callq	rt_list_new@PLT
	movq	%rax, %rcx
	movq	-32(%rbp), %rax
	movq	%rcx, -24(%rbp)
	movq	(%rax), %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	movl	$1, %esi
	callq	rt_list_nth@PLT
	movq	-24(%rbp), %rdi
	movq	%rax, %rsi
	callq	rt_list_append@PLT
	movq	-32(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	xorl	%eax, %eax
	movl	%eax, %esi
	callq	rt_list_nth@PLT
	movq	-24(%rbp), %rdi
	movq	%rax, %rsi
	callq	rt_list_append@PLT
	movq	-24(%rbp), %rdi
	callq	rt_value_list@PLT
	movq	%rax, -16(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB4_4
	callq	rt_profile_call_exit@PLT
.LBB4_4:
	movq	-16(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end4:
	.size	Data_Tuple__swap, .Lfunc_end4-Data_Tuple__swap
	.cfi_endproc

	.globl	"Data_Tuple__map-fst"
	.prefalign	4, .Lfunc_end5, nop
	.type	"Data_Tuple__map-fst",@function
"Data_Tuple__map-fst":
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
	je	.LBB5_2
	leaq	.Lprofile_name.12(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB5_2:
	callq	__monad_live_checkpoint@PLT
	movq	-16(%rbp), %rdx
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	movq	%rax, -64(%rbp)
	movq	%rax, %rsi
	addq	$-16, %rsi
	movq	%rsi, %rsp
	movq	%rdx, -16(%rax)
	movq	%rsp, %rax
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, -40(%rbp)
	movq	%rdx, %rsp
	movq	%rcx, -16(%rax)
	callq	rt_list_new@PLT
	movq	-64(%rbp), %rcx
	movq	%rax, %rdx
	movq	-40(%rbp), %rax
	movq	%rdx, -32(%rbp)
	movq	-16(%rcx), %rcx
	movq	%rcx, -56(%rbp)
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -48(%rbp)
	movq	%rcx, %rsp
	movq	(%rax), %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	xorl	%eax, %eax
	movl	%eax, %esi
	callq	rt_list_nth@PLT
	movq	-56(%rbp), %rdi
	movq	-48(%rbp), %rdx
	movq	%rax, (%rdx)
	movl	$1, %esi
	callq	rt_closure_calln@PLT
	movq	-32(%rbp), %rdi
	movq	%rax, %rsi
	callq	rt_list_append@PLT
	movq	-40(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	movl	$1, %esi
	callq	rt_list_nth@PLT
	movq	-32(%rbp), %rdi
	movq	%rax, %rsi
	callq	rt_list_append@PLT
	movq	-32(%rbp), %rdi
	callq	rt_value_list@PLT
	movq	%rax, -24(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB5_4
	callq	rt_profile_call_exit@PLT
.LBB5_4:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end5:
	.size	"Data_Tuple__map-fst", .Lfunc_end5-"Data_Tuple__map-fst"
	.cfi_endproc

	.globl	"Data_Tuple__map-snd"
	.prefalign	4, .Lfunc_end6, nop
	.type	"Data_Tuple__map-snd",@function
"Data_Tuple__map-snd":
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
	je	.LBB6_2
	leaq	.Lprofile_name.13(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB6_2:
	callq	__monad_live_checkpoint@PLT
	movq	-16(%rbp), %rdx
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	movq	%rax, -64(%rbp)
	movq	%rax, %rsi
	addq	$-16, %rsi
	movq	%rsi, %rsp
	movq	%rdx, -16(%rax)
	movq	%rsp, %rax
	movq	%rax, -80(%rbp)
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, -56(%rbp)
	movq	%rdx, %rsp
	movq	%rcx, -16(%rax)
	callq	rt_list_new@PLT
	movq	%rax, %rcx
	movq	-80(%rbp), %rax
	movq	%rcx, -72(%rbp)
	movq	%rcx, -32(%rbp)
	movq	-16(%rax), %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	xorl	%eax, %eax
	movl	%eax, %esi
	callq	rt_list_nth@PLT
	movq	-72(%rbp), %rdi
	movq	%rax, %rsi
	callq	rt_list_append@PLT
	movq	-64(%rbp), %rcx
	movq	-56(%rbp), %rax
	movq	-16(%rcx), %rcx
	movq	%rcx, -48(%rbp)
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -40(%rbp)
	movq	%rcx, %rsp
	movq	(%rax), %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	movl	$1, %esi
	callq	rt_list_nth@PLT
	movq	-48(%rbp), %rdi
	movq	-40(%rbp), %rdx
	movq	%rax, (%rdx)
	movl	$1, %esi
	callq	rt_closure_calln@PLT
	movq	-32(%rbp), %rdi
	movq	%rax, %rsi
	callq	rt_list_append@PLT
	movq	-32(%rbp), %rdi
	callq	rt_value_list@PLT
	movq	%rax, -24(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB6_4
	callq	rt_profile_call_exit@PLT
.LBB6_4:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end6:
	.size	"Data_Tuple__map-snd", .Lfunc_end6-"Data_Tuple__map-snd"
	.cfi_endproc

	.globl	"Data_Tuple__map-pair"
	.prefalign	4, .Lfunc_end7, nop
	.type	"Data_Tuple__map-pair",@function
"Data_Tuple__map-pair":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$128, %rsp
	movq	%rdi, -24(%rbp)
	movq	%rsi, -16(%rbp)
	movq	%rdx, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB7_2
	leaq	.Lprofile_name.14(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB7_2:
	callq	__monad_live_checkpoint@PLT
	movq	-24(%rbp), %rsi
	movq	-16(%rbp), %rdx
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	movq	%rax, -120(%rbp)
	movq	%rax, %rdi
	addq	$-16, %rdi
	movq	%rdi, %rsp
	movq	%rsi, -16(%rax)
	movq	%rsp, %rax
	movq	%rax, -72(%rbp)
	movq	%rax, %rsi
	addq	$-16, %rsi
	movq	%rsi, %rsp
	movq	%rdx, -16(%rax)
	movq	%rsp, %rax
	movq	%rax, -112(%rbp)
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, -64(%rbp)
	movq	%rdx, %rsp
	movq	%rcx, -16(%rax)
	callq	rt_list_new@PLT
	movq	-120(%rbp), %rcx
	movq	%rax, %rdx
	movq	-112(%rbp), %rax
	movq	%rdx, -80(%rbp)
	movq	%rdx, -40(%rbp)
	movq	-16(%rcx), %rcx
	movq	%rcx, -104(%rbp)
	movq	%rsp, %rcx
	movq	%rcx, -88(%rbp)
	addq	$-16, %rcx
	movq	%rcx, -96(%rbp)
	movq	%rcx, %rsp
	movq	-16(%rax), %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	xorl	%eax, %eax
	movl	%eax, %esi
	callq	rt_list_nth@PLT
	movq	-104(%rbp), %rdi
	movq	-96(%rbp), %rdx
	movq	%rax, %rcx
	movq	-88(%rbp), %rax
	movq	%rcx, -16(%rax)
	movl	$1, %esi
	callq	rt_closure_calln@PLT
	movq	-80(%rbp), %rdi
	movq	%rax, %rsi
	callq	rt_list_append@PLT
	movq	-72(%rbp), %rcx
	movq	-64(%rbp), %rax
	movq	-16(%rcx), %rcx
	movq	%rcx, -56(%rbp)
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -48(%rbp)
	movq	%rcx, %rsp
	movq	(%rax), %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	movl	$1, %esi
	callq	rt_list_nth@PLT
	movq	-56(%rbp), %rdi
	movq	-48(%rbp), %rdx
	movq	%rax, (%rdx)
	movl	$1, %esi
	callq	rt_closure_calln@PLT
	movq	-40(%rbp), %rdi
	movq	%rax, %rsi
	callq	rt_list_append@PLT
	movq	-40(%rbp), %rdi
	callq	rt_value_list@PLT
	movq	%rax, -32(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB7_4
	callq	rt_profile_call_exit@PLT
.LBB7_4:
	movq	-32(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end7:
	.size	"Data_Tuple__map-pair", .Lfunc_end7-"Data_Tuple__map-pair"
	.cfi_endproc

	.globl	Data_Tuple__curry
	.prefalign	4, .Lfunc_end8, nop
	.type	Data_Tuple__curry,@function
Data_Tuple__curry:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$80, %rsp
	movq	%rdi, -24(%rbp)
	movq	%rsi, -16(%rbp)
	movq	%rdx, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB8_2
	leaq	.Lprofile_name.15(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB8_2:
	callq	__monad_live_checkpoint@PLT
	movq	-24(%rbp), %rcx
	movq	-16(%rbp), %rsi
	movq	-8(%rbp), %rdx
	movq	%rsp, %rax
	movq	%rax, %rdi
	addq	$-16, %rdi
	movq	%rdi, %rsp
	movq	%rcx, -16(%rax)
	movq	%rsp, %rcx
	movq	%rcx, %rdi
	addq	$-16, %rdi
	movq	%rdi, -72(%rbp)
	movq	%rdi, %rsp
	movq	%rsi, -16(%rcx)
	movq	%rsp, %rcx
	movq	%rcx, %rsi
	addq	$-16, %rsi
	movq	%rsi, -64(%rbp)
	movq	%rsi, %rsp
	movq	%rdx, -16(%rcx)
	movq	-16(%rax), %rax
	movq	%rax, -48(%rbp)
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, -40(%rbp)
	movq	%rax, %rsp
	callq	rt_list_new@PLT
	movq	%rax, %rdi
	movq	-72(%rbp), %rax
	movq	%rdi, -56(%rbp)
	movq	(%rax), %rsi
	callq	rt_list_append@PLT
	movq	-64(%rbp), %rax
	movq	-56(%rbp), %rdi
	movq	(%rax), %rsi
	callq	rt_list_append@PLT
	movq	-56(%rbp), %rdi
	callq	rt_value_list@PLT
	movq	-48(%rbp), %rdi
	movq	-40(%rbp), %rdx
	movq	%rax, (%rdx)
	movl	$1, %esi
	callq	rt_closure_calln@PLT
	movq	%rax, -32(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB8_4
	callq	rt_profile_call_exit@PLT
.LBB8_4:
	movq	-32(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end8:
	.size	Data_Tuple__curry, .Lfunc_end8-Data_Tuple__curry
	.cfi_endproc

	.globl	Data_Tuple__uncurry
	.prefalign	4, .Lfunc_end9, nop
	.type	Data_Tuple__uncurry,@function
Data_Tuple__uncurry:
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
	je	.LBB9_2
	leaq	.Lprofile_name.16(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB9_2:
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
	movq	%rax, -48(%rbp)
	movq	%rax, %rsp
	movq	%rsi, -16(%rdx)
	movq	-16(%rcx), %rcx
	movq	%rcx, -40(%rbp)
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -32(%rbp)
	movq	%rcx, %rsp
	movq	(%rax), %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	xorl	%eax, %eax
	movl	%eax, %esi
	callq	rt_list_nth@PLT
	movq	-32(%rbp), %rcx
	movq	%rax, %rdx
	movq	-48(%rbp), %rax
	movq	%rdx, (%rcx)
	movq	(%rax), %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	movl	$1, %esi
	callq	rt_list_nth@PLT
	movq	-40(%rbp), %rdi
	movq	-32(%rbp), %rdx
	movq	%rax, 8(%rdx)
	movl	$2, %esi
	callq	rt_closure_calln@PLT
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
	.size	Data_Tuple__uncurry, .Lfunc_end9-Data_Tuple__uncurry
	.cfi_endproc

	.globl	"Data_Tuple__reassociate-left"
	.prefalign	4, .Lfunc_end10, nop
	.type	"Data_Tuple__reassociate-left",@function
"Data_Tuple__reassociate-left":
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
	je	.LBB10_2
	leaq	.Lprofile_name.17(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB10_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, -32(%rbp)
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	callq	rt_list_new@PLT
	movq	%rax, -24(%rbp)
	callq	rt_list_new@PLT
	movq	%rax, %rcx
	movq	-32(%rbp), %rax
	movq	%rcx, -40(%rbp)
	movq	(%rax), %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	xorl	%eax, %eax
	movl	%eax, %esi
	callq	rt_list_nth@PLT
	movq	-40(%rbp), %rdi
	movq	%rax, %rsi
	callq	rt_list_append@PLT
	movq	-32(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	movl	$1, %esi
	callq	rt_list_nth@PLT
	movq	%rax, %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	xorl	%eax, %eax
	movl	%eax, %esi
	callq	rt_list_nth@PLT
	movq	-40(%rbp), %rdi
	movq	%rax, %rsi
	callq	rt_list_append@PLT
	movq	-40(%rbp), %rdi
	callq	rt_value_list@PLT
	movq	-24(%rbp), %rdi
	movq	%rax, %rsi
	callq	rt_list_append@PLT
	movq	-32(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	movl	$1, %esi
	callq	rt_list_nth@PLT
	movq	%rax, %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	movl	$1, %esi
	callq	rt_list_nth@PLT
	movq	-24(%rbp), %rdi
	movq	%rax, %rsi
	callq	rt_list_append@PLT
	movq	-24(%rbp), %rdi
	callq	rt_value_list@PLT
	movq	%rax, -16(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB10_4
	callq	rt_profile_call_exit@PLT
.LBB10_4:
	movq	-16(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end10:
	.size	"Data_Tuple__reassociate-left", .Lfunc_end10-"Data_Tuple__reassociate-left"
	.cfi_endproc

	.globl	"Data_Tuple__reassociate-right"
	.prefalign	4, .Lfunc_end11, nop
	.type	"Data_Tuple__reassociate-right",@function
"Data_Tuple__reassociate-right":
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
	je	.LBB11_2
	leaq	.Lprofile_name.18(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB11_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, -40(%rbp)
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	callq	rt_list_new@PLT
	movq	%rax, %rcx
	movq	-40(%rbp), %rax
	movq	%rcx, -24(%rbp)
	movq	(%rax), %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	xorl	%eax, %eax
	movl	%eax, %esi
	callq	rt_list_nth@PLT
	movq	%rax, %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	xorl	%eax, %eax
	movl	%eax, %esi
	callq	rt_list_nth@PLT
	movq	-24(%rbp), %rdi
	movq	%rax, %rsi
	callq	rt_list_append@PLT
	callq	rt_list_new@PLT
	movq	%rax, %rcx
	movq	-40(%rbp), %rax
	movq	%rcx, -32(%rbp)
	movq	(%rax), %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	xorl	%eax, %eax
	movl	%eax, %esi
	callq	rt_list_nth@PLT
	movq	%rax, %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	movl	$1, %esi
	callq	rt_list_nth@PLT
	movq	-32(%rbp), %rdi
	movq	%rax, %rsi
	callq	rt_list_append@PLT
	movq	-40(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	movl	$1, %esi
	callq	rt_list_nth@PLT
	movq	-32(%rbp), %rdi
	movq	%rax, %rsi
	callq	rt_list_append@PLT
	movq	-32(%rbp), %rdi
	callq	rt_value_list@PLT
	movq	-24(%rbp), %rdi
	movq	%rax, %rsi
	callq	rt_list_append@PLT
	movq	-24(%rbp), %rdi
	callq	rt_value_list@PLT
	movq	%rax, -16(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB11_4
	callq	rt_profile_call_exit@PLT
.LBB11_4:
	movq	-16(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end11:
	.size	"Data_Tuple__reassociate-right", .Lfunc_end11-"Data_Tuple__reassociate-right"
	.cfi_endproc

	.prefalign	4, .Lfunc_end12, nop
	.type	"add-pair",@function
"add-pair":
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
	leaq	.Lprofile_name.19(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB12_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, -32(%rbp)
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	movq	(%rax), %rdi
	callq	fst_Int_Int@PLT
	movq	%rax, %rcx
	movq	-32(%rbp), %rax
	movq	%rcx, -24(%rbp)
	movq	(%rax), %rdi
	callq	snd_Int_Int@PLT
	movq	%rax, %rcx
	movq	-24(%rbp), %rax
	addq	%rcx, %rax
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
	.size	"add-pair", .Lfunc_end12-"add-pair"
	.cfi_endproc

	.weak	fst_Int_Int
	.prefalign	4, .Lfunc_end13, nop
	.type	fst_Int_Int,@function
fst_Int_Int:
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
	leaq	.Lprofile_name.20(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB13_2:
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	movq	(%rax), %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	xorl	%eax, %eax
	movl	%eax, %esi
	callq	rt_list_nth@PLT
	movq	%rax, %rdi
	callq	rt_unbox_int@PLT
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
	.size	fst_Int_Int, .Lfunc_end13-fst_Int_Int
	.cfi_endproc

	.weak	snd_Int_Int
	.prefalign	4, .Lfunc_end14, nop
	.type	snd_Int_Int,@function
snd_Int_Int:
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
	leaq	.Lprofile_name.21(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB14_2:
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	movq	(%rax), %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	movl	$1, %esi
	callq	rt_list_nth@PLT
	movq	%rax, %rdi
	callq	rt_unbox_int@PLT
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
	.size	snd_Int_Int, .Lfunc_end14-snd_Int_Int
	.cfi_endproc

	.type	__init_Data_Tuple_guard,@object
	.local	__init_Data_Tuple_guard
	.comm	__init_Data_Tuple_guard,1,1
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
	.asciz	"fst"
	.size	.Lprofile_name, 4

	.type	.Lprofile_name.9,@object
.Lprofile_name.9:
	.asciz	"snd"
	.size	.Lprofile_name.9, 4

	.type	.Lprofile_name.10,@object
.Lprofile_name.10:
	.asciz	"pair"
	.size	.Lprofile_name.10, 5

	.type	.Lprofile_name.11,@object
.Lprofile_name.11:
	.asciz	"swap"
	.size	.Lprofile_name.11, 5

	.type	.Lprofile_name.12,@object
.Lprofile_name.12:
	.asciz	"map-fst"
	.size	.Lprofile_name.12, 8

	.type	.Lprofile_name.13,@object
.Lprofile_name.13:
	.asciz	"map-snd"
	.size	.Lprofile_name.13, 8

	.type	.Lprofile_name.14,@object
.Lprofile_name.14:
	.asciz	"map-pair"
	.size	.Lprofile_name.14, 9

	.type	.Lprofile_name.15,@object
.Lprofile_name.15:
	.asciz	"curry"
	.size	.Lprofile_name.15, 6

	.type	.Lprofile_name.16,@object
.Lprofile_name.16:
	.asciz	"uncurry"
	.size	.Lprofile_name.16, 8

	.type	.Lprofile_name.17,@object
.Lprofile_name.17:
	.asciz	"reassociate-left"
	.size	.Lprofile_name.17, 17

	.type	.Lprofile_name.18,@object
.Lprofile_name.18:
	.asciz	"reassociate-right"
	.size	.Lprofile_name.18, 18

	.type	.Lprofile_name.19,@object
.Lprofile_name.19:
	.asciz	"add-pair"
	.size	.Lprofile_name.19, 9

	.type	.Lprofile_name.20,@object
.Lprofile_name.20:
	.asciz	"fst_Int_Int"
	.size	.Lprofile_name.20, 12

	.type	.Lprofile_name.21,@object
.Lprofile_name.21:
	.asciz	"snd_Int_Int"
	.size	.Lprofile_name.21, 12

	.section	".note.GNU-stack","",@progbits
