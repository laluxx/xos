	.att_syntax
	.file	"Data.Sequence.Producer"
	.text
	.globl	__init_Data_Sequence_Producer
	.prefalign	4, .Lfunc_end0, nop
	.type	__init_Data_Sequence_Producer,@function
__init_Data_Sequence_Producer:
	.cfi_startproc
	subq	$72, %rsp
	.cfi_def_cfa_offset 80
	testb	$1, __init_Data_Sequence_Producer_guard(%rip)
	jne	.LBB0_2
	movb	$1, __init_Data_Sequence_Producer_guard(%rip)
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
	callq	__init_Data_Bool@PLT
	callq	__init_Data_Functor@PLT
	callq	__init_Data_Tuple@PLT
	addq	$72, %rsp
	.cfi_def_cfa_offset 8
	retq
.LBB0_2:
	.cfi_def_cfa_offset 80
	addq	$72, %rsp
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end0:
	.size	__init_Data_Sequence_Producer, .Lfunc_end0-__init_Data_Sequence_Producer
	.cfi_endproc

	.globl	Data_Sequence_Producer__producer
	.prefalign	4, .Lfunc_end1, nop
	.type	Data_Sequence_Producer__producer,@function
Data_Sequence_Producer__producer:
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
	je	.LBB1_2
	leaq	.Lprofile_name(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB1_2:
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
	callq	Data_Sequence_Producer__ProducerState@PLT
	movq	%rax, -24(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB1_4
	callq	rt_profile_call_exit@PLT
.LBB1_4:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end1:
	.size	Data_Sequence_Producer__producer, .Lfunc_end1-Data_Sequence_Producer__producer
	.cfi_endproc

	.prefalign	4, .Lfunc_end2, nop
	.type	"map-step-element",@function
"map-step-element":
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
	je	.LBB2_2
	leaq	.Lprofile_name.9(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB2_2:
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
	movq	-16(%rax), %rax
	movslq	(%rax), %rax
	movq	%rax, -24(%rbp)
	testq	%rax, %rax
	je	.LBB2_5
	jmp	.LBB2_10
.LBB2_10:
	movq	-24(%rbp), %rax
	subq	$1, %rax
	je	.LBB2_6
	jmp	.LBB2_11
.LBB2_11:
	movq	-24(%rbp), %rax
	subq	$2, %rax
	je	.LBB2_7
	jmp	.LBB2_3
.LBB2_3:
	leaq	.Lerr_file(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB2_4:
	movq	-56(%rbp), %rax
	movq	%rax, -48(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB2_8
	jmp	.LBB2_9
.LBB2_5:
	callq	Data_Sequence_Producer__Stop@PLT
	movq	%rax, -56(%rbp)
	jmp	.LBB2_4
.LBB2_6:
	movq	-32(%rbp), %rax
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_Skip_0@PLT
	movq	%rax, %rdi
	callq	Data_Sequence_Producer__Skip@PLT
	movq	%rax, -56(%rbp)
	jmp	.LBB2_4
.LBB2_7:
	movq	-32(%rbp), %rax
	movq	-40(%rbp), %rcx
	movq	(%rcx), %rcx
	movq	%rcx, -80(%rbp)
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -72(%rbp)
	movq	%rcx, %rsp
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_Yield_0@PLT
	movq	-80(%rbp), %rdi
	movq	-72(%rbp), %rdx
	movq	%rax, (%rdx)
	movl	$1, %esi
	callq	rt_closure_calln@PLT
	movq	%rax, %rcx
	movq	-32(%rbp), %rax
	movq	%rcx, -64(%rbp)
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_Yield_1@PLT
	movq	-64(%rbp), %rdi
	movq	%rax, %rsi
	callq	Data_Sequence_Producer__Yield@PLT
	movq	%rax, -56(%rbp)
	jmp	.LBB2_4
.LBB2_8:
	callq	rt_profile_call_exit@PLT
.LBB2_9:
	movq	-48(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end2:
	.size	"map-step-element", .Lfunc_end2-"map-step-element"
	.cfi_endproc

	.prefalign	4, .Lfunc_end3, nop
	.type	"map-step-state",@function
"map-step-state":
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
	movq	%rsi, -40(%rbp)
	movq	%rsi, %rsp
	movq	%rdx, -16(%rax)
	movq	%rsp, %rax
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, -32(%rbp)
	movq	%rdx, %rsp
	movq	%rcx, -16(%rax)
	movq	-16(%rax), %rax
	movslq	(%rax), %rax
	movq	%rax, -24(%rbp)
	testq	%rax, %rax
	je	.LBB3_5
	jmp	.LBB3_10
.LBB3_10:
	movq	-24(%rbp), %rax
	subq	$1, %rax
	je	.LBB3_6
	jmp	.LBB3_11
.LBB3_11:
	movq	-24(%rbp), %rax
	subq	$2, %rax
	je	.LBB3_7
	jmp	.LBB3_3
.LBB3_3:
	leaq	.Lerr_file.12(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.11(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB3_4:
	movq	-56(%rbp), %rax
	movq	%rax, -48(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB3_8
	jmp	.LBB3_9
.LBB3_5:
	callq	Data_Sequence_Producer__Stop@PLT
	movq	%rax, -56(%rbp)
	jmp	.LBB3_4
.LBB3_6:
	movq	-32(%rbp), %rax
	movq	-40(%rbp), %rcx
	movq	(%rcx), %rcx
	movq	%rcx, -64(%rbp)
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_Skip_0@PLT
	movq	-64(%rbp), %rdi
	movq	%rax, %rsi
	callq	__impl_Functor_Coll_map@PLT
	movq	%rax, %rdi
	callq	Data_Sequence_Producer__Skip@PLT
	movq	%rax, -56(%rbp)
	jmp	.LBB3_4
.LBB3_7:
	movq	-32(%rbp), %rax
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_Yield_0@PLT
	movq	-40(%rbp), %rcx
	movq	%rax, %rdx
	movq	-32(%rbp), %rax
	movq	%rdx, -72(%rbp)
	movq	(%rcx), %rcx
	movq	%rcx, -80(%rbp)
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_Yield_1@PLT
	movq	-80(%rbp), %rdi
	movq	%rax, %rsi
	callq	__impl_Functor_Coll_map@PLT
	movq	-72(%rbp), %rdi
	movq	%rax, %rsi
	callq	Data_Sequence_Producer__Yield@PLT
	movq	%rax, -56(%rbp)
	jmp	.LBB3_4
.LBB3_8:
	callq	rt_profile_call_exit@PLT
.LBB3_9:
	movq	-48(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end3:
	.size	"map-step-state", .Lfunc_end3-"map-step-state"
	.cfi_endproc

	.prefalign	4, .Lfunc_end4, nop
	.type	"map-producer-transition",@function
"map-producer-transition":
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
	je	.LBB4_2
	leaq	.Lprofile_name.13(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB4_2:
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
	movq	%rdx, -40(%rbp)
	movq	-16(%rcx), %rdi
	movq	%rsp, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movq	(%rax), %rax
	movq	%rax, (%rdx)
	movl	$1, %esi
	callq	rt_closure_calln@PLT
	movq	-40(%rbp), %rdi
	movq	%rax, %rsi
	callq	"map-step-element"
	movq	%rax, -32(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB4_4
	callq	rt_profile_call_exit@PLT
.LBB4_4:
	movq	-32(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end4:
	.size	"map-producer-transition", .Lfunc_end4-"map-producer-transition"
	.cfi_endproc

	.prefalign	4, .Lfunc_end5, nop
	.type	"advance-producer",@function
"advance-producer":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$64, %rsp
	movq	%rdi, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB5_2
	leaq	.Lprofile_name.14(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB5_2:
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
	je	.LBB5_5
	jmp	.LBB5_3
.LBB5_3:
	leaq	.Lerr_file.17(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.16(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB5_4:
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB5_6
	jmp	.LBB5_7
.LBB5_5:
	movq	-16(%rbp), %rcx
	movq	%rsp, %rax
	movq	%rax, -56(%rbp)
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movq	$0, -16(%rax)
	movq	%rsp, %rax
	movq	%rax, %rsi
	addq	$-16, %rsi
	movq	%rsi, %rsp
	movq	(%rcx), %rcx
	movq	%rcx, -16(%rax)
	leaq	__anon_val_1(%rip), %rdi
	movl	$1, %ecx
	movl	%ecx, %edx
	callq	rt_value_closure@PLT
	movq	-56(%rbp), %rcx
	movq	%rax, %rdx
	movq	-16(%rbp), %rax
	movq	%rdx, %rsi
	movq	%rsi, -32(%rbp)
	movq	%rdx, -16(%rcx)
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_ProducerState_0@PLT
	movq	%rax, %rcx
	movq	-16(%rbp), %rax
	movq	%rcx, -48(%rbp)
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -40(%rbp)
	movq	%rcx, %rsp
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_ProducerState_1@PLT
	movq	-48(%rbp), %rdi
	movq	-40(%rbp), %rdx
	movq	%rax, (%rdx)
	movl	$1, %esi
	callq	rt_closure_calln@PLT
	movq	-32(%rbp), %rdi
	movq	%rax, %rsi
	callq	"map-step-state"
	movq	%rax, -24(%rbp)
	jmp	.LBB5_4
.LBB5_6:
	callq	rt_profile_call_exit@PLT
.LBB5_7:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end5:
	.size	"advance-producer", .Lfunc_end5-"advance-producer"
	.cfi_endproc

	.prefalign	4, .Lfunc_end6, nop
	.type	"observation-result",@function
"observation-result":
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
	je	.LBB6_2
	leaq	.Lprofile_name.18(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB6_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, -24(%rbp)
	movq	%rdx, %rsp
	movq	%rcx, -16(%rax)
	movq	-16(%rax), %rax
	movslq	(%rax), %rax
	movq	%rax, -16(%rbp)
	testq	%rax, %rax
	je	.LBB6_5
	jmp	.LBB6_9
.LBB6_9:
	movq	-16(%rbp), %rax
	subq	$1, %rax
	je	.LBB6_6
	jmp	.LBB6_3
.LBB6_3:
	leaq	.Lerr_file.20(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.19(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB6_4:
	movq	-40(%rbp), %rax
	movq	%rax, -32(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB6_7
	jmp	.LBB6_8
.LBB6_5:
	xorl	%eax, %eax
	movq	%rax, -40(%rbp)
	jmp	.LBB6_4
.LBB6_6:
	callq	rt_list_new@PLT
	movq	%rax, %rcx
	movq	-24(%rbp), %rax
	movq	%rcx, -48(%rbp)
	movq	(%rax), %rdi
	callq	__field_Observed_0@PLT
	movq	-48(%rbp), %rdi
	movq	%rax, %rsi
	callq	rt_list_append@PLT
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	callq	__field_Observed_1@PLT
	movq	-48(%rbp), %rdi
	movq	%rax, %rsi
	callq	rt_list_append@PLT
	movq	-48(%rbp), %rdi
	callq	rt_value_list@PLT
	movq	%rax, -40(%rbp)
	jmp	.LBB6_4
.LBB6_7:
	callq	rt_profile_call_exit@PLT
.LBB6_8:
	movq	-32(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end6:
	.size	"observation-result", .Lfunc_end6-"observation-result"
	.cfi_endproc

	.prefalign	4, .Lfunc_end7, nop
	.type	"demand-producer",@function
"demand-producer":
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
	leaq	.Lprofile_name.21(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB7_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB7_4
	callq	rt_profile_call_exit@PLT
.LBB7_4:
	xorl	%eax, %eax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end7:
	.size	"demand-producer", .Lfunc_end7-"demand-producer"
	.cfi_endproc

	.prefalign	4, .Lfunc_end8, nop
	.type	"observe-machine-step",@function
"observe-machine-step":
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
	je	.LBB8_2
	leaq	.Lprofile_name.22(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB8_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, -24(%rbp)
	movq	%rdx, %rsp
	movq	%rcx, -16(%rax)
	movq	-16(%rax), %rax
	movslq	(%rax), %rax
	movq	%rax, -16(%rbp)
	subq	$1, %rax
	je	.LBB8_5
	jmp	.LBB8_9
.LBB8_9:
	movq	-16(%rbp), %rax
	subq	$2, %rax
	je	.LBB8_6
	jmp	.LBB8_3
.LBB8_3:
	xorl	%edi, %edi
	callq	NoObservation@PLT
	movq	%rax, -32(%rbp)
.LBB8_4:
	movq	-32(%rbp), %rax
	movq	%rax, -40(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB8_7
	jmp	.LBB8_8
.LBB8_5:
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_Skip_0@PLT
	movq	%rax, %rdi
	callq	"demand-producer"
	movq	%rax, %rdi
	callq	"observe-machine"
	movq	%rax, -32(%rbp)
	jmp	.LBB8_4
.LBB8_6:
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_Yield_0@PLT
	movq	%rax, %rcx
	movq	-24(%rbp), %rax
	movq	%rcx, -48(%rbp)
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_Yield_1@PLT
	movq	-48(%rbp), %rdi
	movq	%rax, %rsi
	callq	Observed@PLT
	movq	%rax, -32(%rbp)
	jmp	.LBB8_4
.LBB8_7:
	callq	rt_profile_call_exit@PLT
.LBB8_8:
	movq	-40(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end8:
	.size	"observe-machine-step", .Lfunc_end8-"observe-machine-step"
	.cfi_endproc

	.prefalign	4, .Lfunc_end9, nop
	.type	"observe-machine",@function
"observe-machine":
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
	je	.LBB9_2
	leaq	.Lprofile_name.23(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB9_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	movq	(%rax), %rdi
	callq	"advance-producer"
	movq	%rax, %rdi
	callq	"observe-machine-step"
	movq	%rax, -16(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB9_4
	callq	rt_profile_call_exit@PLT
.LBB9_4:
	movq	-16(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end9:
	.size	"observe-machine", .Lfunc_end9-"observe-machine"
	.cfi_endproc

	.globl	"Data_Sequence_Producer__observe-producer"
	.prefalign	4, .Lfunc_end10, nop
	.type	"Data_Sequence_Producer__observe-producer",@function
"Data_Sequence_Producer__observe-producer":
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
	je	.LBB10_2
	leaq	.Lprofile_name.24(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB10_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	movq	(%rax), %rdi
	callq	"observe-machine"
	movq	%rax, %rdi
	callq	"observation-result"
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
	.size	"Data_Sequence_Producer__observe-producer", .Lfunc_end10-"Data_Sequence_Producer__observe-producer"
	.cfi_endproc

	.prefalign	4, .Lfunc_end11, nop
	.type	"filter-step",@function
"filter-step":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$112, %rsp
	movq	%rdi, -16(%rbp)
	movq	%rsi, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB11_2
	leaq	.Lprofile_name.25(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB11_2:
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
	addq	$-16, %rax
	movq	%rax, -24(%rbp)
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	movq	(%rax), %rax
	movslq	(%rax), %rax
	cmpq	$0, %rax
	jne	.LBB11_4
	callq	Data_Sequence_Producer__Stop@PLT
	movq	%rax, -40(%rbp)
	jmp	.LBB11_5
.LBB11_4:
	movq	-24(%rbp), %rax
	movq	(%rax), %rax
	movslq	(%rax), %rax
	cmpq	$1, %rax
	je	.LBB11_6
	jmp	.LBB11_7
.LBB11_5:
	movq	-40(%rbp), %rax
	movq	%rax, -48(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB11_19
	jmp	.LBB11_20
.LBB11_6:
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_Skip_0@PLT
	movq	%rax, %rdi
	callq	Data_Sequence_Producer__Skip@PLT
	movq	%rax, -56(%rbp)
	jmp	.LBB11_8
.LBB11_7:
	movq	-24(%rbp), %rax
	movq	(%rax), %rax
	movslq	(%rax), %rcx
	xorl	%eax, %eax
	cmpq	$2, %rcx
	movb	%al, -57(%rbp)
	je	.LBB11_10
	jmp	.LBB11_9
.LBB11_8:
	movq	-56(%rbp), %rax
	movq	%rax, -40(%rbp)
	jmp	.LBB11_5
.LBB11_9:
	movb	-57(%rbp), %al
	testb	$1, %al
	jne	.LBB11_11
	jmp	.LBB11_12
.LBB11_10:
	movq	-24(%rbp), %rax
	movq	-32(%rbp), %rcx
	movq	(%rcx), %rcx
	movq	%rcx, -80(%rbp)
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -72(%rbp)
	movq	%rcx, %rsp
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_Yield_0@PLT
	movq	-80(%rbp), %rdi
	movq	-72(%rbp), %rdx
	movq	%rax, (%rdx)
	movl	$1, %esi
	callq	rt_closure_calln@PLT
	movq	%rax, %rdi
	callq	rt_unbox_int@PLT
	movb	%al, -57(%rbp)
	jmp	.LBB11_9
.LBB11_11:
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_Yield_0@PLT
	movq	%rax, %rcx
	movq	-24(%rbp), %rax
	movq	%rcx, -96(%rbp)
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_Yield_1@PLT
	movq	-96(%rbp), %rdi
	movq	%rax, %rsi
	callq	Data_Sequence_Producer__Yield@PLT
	movq	%rax, -88(%rbp)
	jmp	.LBB11_13
.LBB11_12:
	movq	-24(%rbp), %rax
	movq	(%rax), %rax
	movslq	(%rax), %rcx
	xorl	%eax, %eax
	cmpq	$2, %rcx
	movb	%al, -97(%rbp)
	je	.LBB11_15
	jmp	.LBB11_14
.LBB11_13:
	movq	-88(%rbp), %rax
	movq	%rax, -56(%rbp)
	jmp	.LBB11_8
.LBB11_14:
	movb	-97(%rbp), %al
	testb	$1, %al
	jne	.LBB11_16
	jmp	.LBB11_17
.LBB11_15:
	movb	$1, %al
	movb	%al, -97(%rbp)
	jmp	.LBB11_14
.LBB11_16:
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_Yield_1@PLT
	movq	%rax, %rdi
	callq	Data_Sequence_Producer__Skip@PLT
	movq	%rax, -112(%rbp)
	jmp	.LBB11_18
.LBB11_17:
	leaq	.Lerr_file.27(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.26(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB11_18:
	movq	-112(%rbp), %rax
	movq	%rax, -88(%rbp)
	jmp	.LBB11_13
.LBB11_19:
	callq	rt_profile_call_exit@PLT
.LBB11_20:
	movq	-48(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end11:
	.size	"filter-step", .Lfunc_end11-"filter-step"
	.cfi_endproc

	.prefalign	4, .Lfunc_end12, nop
	.type	"filter-transition",@function
"filter-transition":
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
	je	.LBB12_2
	leaq	.Lprofile_name.28(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB12_2:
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
	movq	%rdx, -40(%rbp)
	movq	-16(%rcx), %rdi
	movq	%rsp, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movq	(%rax), %rax
	movq	%rax, (%rdx)
	movl	$1, %esi
	callq	rt_closure_calln@PLT
	movq	-40(%rbp), %rdi
	movq	%rax, %rsi
	callq	"filter-step"
	movq	%rax, -32(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB12_4
	callq	rt_profile_call_exit@PLT
.LBB12_4:
	movq	-32(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end12:
	.size	"filter-transition", .Lfunc_end12-"filter-transition"
	.cfi_endproc

	.globl	"Data_Sequence_Producer__filter-producer"
	.prefalign	4, .Lfunc_end13, nop
	.type	"Data_Sequence_Producer__filter-producer",@function
"Data_Sequence_Producer__filter-producer":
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
	je	.LBB13_2
	leaq	.Lprofile_name.29(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB13_2:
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
	je	.LBB13_5
	jmp	.LBB13_3
.LBB13_3:
	leaq	.Lerr_file.31(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.30(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB13_4:
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB13_6
	jmp	.LBB13_7
.LBB13_5:
	movq	-24(%rbp), %rax
	movq	-32(%rbp), %rdx
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -56(%rbp)
	movq	%rcx, %rsp
	movq	(%rdx), %rdx
	movq	%rdx, (%rcx)
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_ProducerState_0@PLT
	movq	-56(%rbp), %rsi
	movq	%rax, 8(%rsi)
	movq	__curry_Data.Sequence.Producer_0@GOTPCREL(%rip), %rdi
	movl	$2, %edx
	movl	$1, %ecx
	callq	rt_value_closure@PLT
	movq	%rax, %rcx
	movq	-24(%rbp), %rax
	movq	%rcx, -48(%rbp)
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_ProducerState_1@PLT
	movq	-48(%rbp), %rdi
	movq	%rax, %rsi
	callq	Data_Sequence_Producer__ProducerState@PLT
	movq	%rax, -40(%rbp)
	jmp	.LBB13_4
.LBB13_6:
	callq	rt_profile_call_exit@PLT
.LBB13_7:
	movq	-40(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end13:
	.size	"Data_Sequence_Producer__filter-producer", .Lfunc_end13-"Data_Sequence_Producer__filter-producer"
	.cfi_endproc

	.prefalign	4, .Lfunc_end14, nop
	.type	"take-next",@function
"take-next":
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
	je	.LBB14_2
	leaq	.Lprofile_name.32(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB14_2:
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
	je	.LBB14_5
	jmp	.LBB14_10
.LBB14_10:
	movq	-32(%rbp), %rax
	subq	$1, %rax
	je	.LBB14_6
	jmp	.LBB14_11
.LBB14_11:
	movq	-32(%rbp), %rax
	subq	$2, %rax
	je	.LBB14_7
	jmp	.LBB14_3
.LBB14_3:
	leaq	.Lerr_file.36(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.35(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB14_4:
	movq	-72(%rbp), %rax
	movq	%rax, -64(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB14_8
	jmp	.LBB14_9
.LBB14_5:
	callq	Data_Sequence_Producer__Stop@PLT
	movq	%rax, -72(%rbp)
	jmp	.LBB14_4
.LBB14_6:
	movq	-56(%rbp), %rax
	movq	%rsp, %rcx
	movq	%rcx, %rdx
	addq	$-16, %rdx
	movq	%rdx, -88(%rbp)
	movq	%rdx, %rsp
	movq	$0, -16(%rcx)
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -96(%rbp)
	movq	%rcx, %rsp
	movq	(%rax), %rdi
	callq	rt_value_int@PLT
	movq	-96(%rbp), %rsi
	movq	%rax, %rcx
	movq	-48(%rbp), %rax
	movq	%rcx, (%rsi)
	movq	(%rax), %rax
	movq	%rax, 8(%rsi)
	leaq	__anon_val_2(%rip), %rdi
	movl	$2, %edx
	movl	$1, %ecx
	callq	rt_value_closure@PLT
	movq	-88(%rbp), %rcx
	movq	%rax, %rdx
	movq	-40(%rbp), %rax
	movq	%rdx, -80(%rbp)
	movq	%rdx, (%rcx)
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_Skip_0@PLT
	movq	-80(%rbp), %rdi
	movq	%rax, %rsi
	callq	__impl_Functor_Coll_map@PLT
	movq	%rax, %rdi
	callq	Data_Sequence_Producer__Skip@PLT
	movq	%rax, -72(%rbp)
	jmp	.LBB14_4
.LBB14_7:
	movq	-40(%rbp), %rax
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_Yield_0@PLT
	movq	%rax, %rcx
	movq	-56(%rbp), %rax
	movq	%rcx, -104(%rbp)
	movq	%rsp, %rcx
	movq	%rcx, %rdx
	addq	$-16, %rdx
	movq	%rdx, -120(%rbp)
	movq	%rdx, %rsp
	movq	$0, -16(%rcx)
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -128(%rbp)
	movq	%rcx, %rsp
	movq	(%rax), %rdi
	callq	rt_value_int@PLT
	movq	-128(%rbp), %rsi
	movq	%rax, %rcx
	movq	-48(%rbp), %rax
	movq	%rcx, (%rsi)
	movq	(%rax), %rax
	movq	%rax, 8(%rsi)
	leaq	__anon_val_3(%rip), %rdi
	movl	$2, %edx
	movl	$1, %ecx
	callq	rt_value_closure@PLT
	movq	-120(%rbp), %rcx
	movq	%rax, %rdx
	movq	-40(%rbp), %rax
	movq	%rdx, -112(%rbp)
	movq	%rdx, (%rcx)
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_Yield_1@PLT
	movq	-112(%rbp), %rdi
	movq	%rax, %rsi
	callq	__impl_Functor_Coll_map@PLT
	movq	-104(%rbp), %rdi
	movq	%rax, %rsi
	callq	Data_Sequence_Producer__Yield@PLT
	movq	%rax, -72(%rbp)
	jmp	.LBB14_4
.LBB14_8:
	callq	rt_profile_call_exit@PLT
.LBB14_9:
	movq	-64(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end14:
	.size	"take-next", .Lfunc_end14-"take-next"
	.cfi_endproc

	.prefalign	4, .Lfunc_end15, nop
	.type	"take-transition",@function
"take-transition":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$80, %rsp
	movq	%rdi, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB15_2
	leaq	.Lprofile_name.37(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB15_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, -24(%rbp)
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	movq	(%rax), %rax
	movslq	(%rax), %rcx
	xorl	%eax, %eax
	cmpq	$0, %rcx
	movb	%al, -9(%rbp)
	je	.LBB15_4
.LBB15_3:
	movb	-9(%rbp), %al
	testb	$1, %al
	jne	.LBB15_5
	jmp	.LBB15_6
.LBB15_4:
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	callq	__field_TakeState_0@PLT
	cmpq	$0, %rax
	setle	%al
	movb	%al, -9(%rbp)
	jmp	.LBB15_3
.LBB15_5:
	callq	Data_Sequence_Producer__Stop@PLT
	movq	%rax, -32(%rbp)
	jmp	.LBB15_7
.LBB15_6:
	movq	-24(%rbp), %rax
	movq	(%rax), %rax
	movl	(%rax), %eax
	testl	%eax, %eax
	je	.LBB15_10
	jmp	.LBB15_8
.LBB15_7:
	movq	-32(%rbp), %rax
	movq	%rax, -40(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB15_11
	jmp	.LBB15_12
.LBB15_8:
	leaq	.Lerr_file.39(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.38(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB15_9:
	movq	-48(%rbp), %rax
	movq	%rax, -32(%rbp)
	jmp	.LBB15_7
.LBB15_10:
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	callq	__field_TakeState_0@PLT
	movq	%rax, %rcx
	movq	-24(%rbp), %rax
	movq	%rcx, -64(%rbp)
	movq	(%rax), %rdi
	callq	__field_TakeState_1@PLT
	movq	%rax, %rcx
	movq	-24(%rbp), %rax
	movq	%rcx, -56(%rbp)
	movq	(%rax), %rdi
	callq	__field_TakeState_1@PLT
	movq	%rax, %rcx
	movq	-24(%rbp), %rax
	movq	%rcx, -80(%rbp)
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -72(%rbp)
	movq	%rcx, %rsp
	movq	(%rax), %rdi
	callq	__field_TakeState_2@PLT
	movq	-80(%rbp), %rdi
	movq	-72(%rbp), %rdx
	movq	%rax, (%rdx)
	movl	$1, %esi
	callq	rt_closure_calln@PLT
	movq	-64(%rbp), %rdi
	movq	-56(%rbp), %rsi
	movq	%rax, %rdx
	callq	"take-next"
	movq	%rax, -48(%rbp)
	jmp	.LBB15_9
.LBB15_11:
	callq	rt_profile_call_exit@PLT
.LBB15_12:
	movq	-40(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end15:
	.size	"take-transition", .Lfunc_end15-"take-transition"
	.cfi_endproc

	.globl	"Data_Sequence_Producer__take-producer"
	.prefalign	4, .Lfunc_end16, nop
	.type	"Data_Sequence_Producer__take-producer",@function
"Data_Sequence_Producer__take-producer":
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
	je	.LBB16_2
	leaq	.Lprofile_name.40(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB16_2:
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
	je	.LBB16_5
	jmp	.LBB16_3
.LBB16_3:
	leaq	.Lerr_file.42(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.41(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB16_4:
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB16_6
	jmp	.LBB16_7
.LBB16_5:
	leaq	__tramp_0(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %esi
	xorl	%edx, %edx
	movl	$1, %ecx
	leaq	.Lfn_name(%rip), %r8
	callq	rt_value_closure_named@PLT
	movq	-32(%rbp), %rcx
	movq	%rax, %rdx
	movq	-24(%rbp), %rax
	movq	%rdx, -48(%rbp)
	movq	(%rcx), %rcx
	movq	%rcx, -64(%rbp)
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_ProducerState_0@PLT
	movq	%rax, %rcx
	movq	-24(%rbp), %rax
	movq	%rcx, -56(%rbp)
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_ProducerState_1@PLT
	movq	-64(%rbp), %rdi
	movq	-56(%rbp), %rsi
	movq	%rax, %rdx
	callq	TakeState@PLT
	movq	-48(%rbp), %rdi
	movq	%rax, %rsi
	callq	Data_Sequence_Producer__ProducerState@PLT
	movq	%rax, -40(%rbp)
	jmp	.LBB16_4
.LBB16_6:
	callq	rt_profile_call_exit@PLT
.LBB16_7:
	movq	-40(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end16:
	.size	"Data_Sequence_Producer__take-producer", .Lfunc_end16-"Data_Sequence_Producer__take-producer"
	.cfi_endproc

	.prefalign	4, .Lfunc_end17, nop
	.type	"pass-drop-step",@function
"pass-drop-step":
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
	je	.LBB17_2
	leaq	.Lprofile_name.43(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB17_2:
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
	movq	%rsi, -32(%rbp)
	movq	%rsi, %rsp
	movq	%rdx, -16(%rcx)
	movq	%rsp, %rcx
	movq	%rcx, %rdx
	addq	$-16, %rdx
	movq	%rdx, -40(%rbp)
	movq	%rdx, %rsp
	movq	$0, -16(%rcx)
	movq	%rsp, %rsi
	addq	$-16, %rsi
	movq	%rsi, %rsp
	movq	(%rax), %rax
	movq	%rax, (%rsi)
	leaq	__anon_val_4(%rip), %rdi
	movl	$1, %ecx
	movl	%ecx, %edx
	callq	rt_value_closure@PLT
	movq	-40(%rbp), %rcx
	movq	%rax, %rdi
	movq	-32(%rbp), %rax
	movq	%rdi, (%rcx)
	movq	(%rax), %rsi
	callq	"map-step-state"
	movq	%rax, -24(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB17_4
	callq	rt_profile_call_exit@PLT
.LBB17_4:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end17:
	.size	"pass-drop-step", .Lfunc_end17-"pass-drop-step"
	.cfi_endproc

	.prefalign	4, .Lfunc_end18, nop
	.type	"drop-next",@function
"drop-next":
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
	je	.LBB18_2
	leaq	.Lprofile_name.45(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB18_2:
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
	je	.LBB18_5
	jmp	.LBB18_10
.LBB18_10:
	movq	-32(%rbp), %rax
	subq	$1, %rax
	je	.LBB18_6
	jmp	.LBB18_11
.LBB18_11:
	movq	-32(%rbp), %rax
	subq	$2, %rax
	je	.LBB18_7
	jmp	.LBB18_3
.LBB18_3:
	leaq	.Lerr_file.49(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.48(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB18_4:
	movq	-72(%rbp), %rax
	movq	%rax, -64(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB18_8
	jmp	.LBB18_9
.LBB18_5:
	callq	Data_Sequence_Producer__Stop@PLT
	movq	%rax, -72(%rbp)
	jmp	.LBB18_4
.LBB18_6:
	movq	-56(%rbp), %rax
	movq	%rsp, %rcx
	movq	%rcx, %rdx
	addq	$-16, %rdx
	movq	%rdx, -88(%rbp)
	movq	%rdx, %rsp
	movq	$0, -16(%rcx)
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -96(%rbp)
	movq	%rcx, %rsp
	movq	(%rax), %rdi
	callq	rt_value_int@PLT
	movq	-96(%rbp), %rsi
	movq	%rax, %rcx
	movq	-48(%rbp), %rax
	movq	%rcx, (%rsi)
	movq	(%rax), %rax
	movq	%rax, 8(%rsi)
	leaq	__anon_val_5(%rip), %rdi
	movl	$2, %edx
	movl	$1, %ecx
	callq	rt_value_closure@PLT
	movq	-88(%rbp), %rcx
	movq	%rax, %rdx
	movq	-40(%rbp), %rax
	movq	%rdx, -80(%rbp)
	movq	%rdx, (%rcx)
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_Skip_0@PLT
	movq	-80(%rbp), %rdi
	movq	%rax, %rsi
	callq	__impl_Functor_Coll_map@PLT
	movq	%rax, %rdi
	callq	Data_Sequence_Producer__Skip@PLT
	movq	%rax, -72(%rbp)
	jmp	.LBB18_4
.LBB18_7:
	movq	-56(%rbp), %rax
	movq	%rsp, %rcx
	movq	%rcx, %rdx
	addq	$-16, %rdx
	movq	%rdx, -112(%rbp)
	movq	%rdx, %rsp
	movq	$0, -16(%rcx)
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -120(%rbp)
	movq	%rcx, %rsp
	movq	(%rax), %rdi
	callq	rt_value_int@PLT
	movq	-120(%rbp), %rsi
	movq	%rax, %rcx
	movq	-48(%rbp), %rax
	movq	%rcx, (%rsi)
	movq	(%rax), %rax
	movq	%rax, 8(%rsi)
	leaq	__anon_val_6(%rip), %rdi
	movl	$2, %edx
	movl	$1, %ecx
	callq	rt_value_closure@PLT
	movq	-112(%rbp), %rcx
	movq	%rax, %rdx
	movq	-40(%rbp), %rax
	movq	%rdx, -104(%rbp)
	movq	%rdx, (%rcx)
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_Yield_1@PLT
	movq	-104(%rbp), %rdi
	movq	%rax, %rsi
	callq	__impl_Functor_Coll_map@PLT
	movq	%rax, %rdi
	callq	Data_Sequence_Producer__Skip@PLT
	movq	%rax, -72(%rbp)
	jmp	.LBB18_4
.LBB18_8:
	callq	rt_profile_call_exit@PLT
.LBB18_9:
	movq	-64(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end18:
	.size	"drop-next", .Lfunc_end18-"drop-next"
	.cfi_endproc

	.prefalign	4, .Lfunc_end19, nop
	.type	"drop-transition",@function
"drop-transition":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$112, %rsp
	movq	%rdi, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB19_2
	leaq	.Lprofile_name.50(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB19_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, -24(%rbp)
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	movq	(%rax), %rax
	movslq	(%rax), %rcx
	xorl	%eax, %eax
	cmpq	$0, %rcx
	movb	%al, -9(%rbp)
	je	.LBB19_4
.LBB19_3:
	movb	-9(%rbp), %al
	testb	$1, %al
	jne	.LBB19_5
	jmp	.LBB19_6
.LBB19_4:
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	callq	__field_DropState_0@PLT
	cmpq	$0, %rax
	setle	%al
	movb	%al, -9(%rbp)
	jmp	.LBB19_3
.LBB19_5:
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	callq	__field_DropState_1@PLT
	movq	%rax, %rcx
	movq	-24(%rbp), %rax
	movq	%rcx, -40(%rbp)
	movq	(%rax), %rdi
	callq	__field_DropState_1@PLT
	movq	%rax, %rcx
	movq	-24(%rbp), %rax
	movq	%rcx, -56(%rbp)
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -48(%rbp)
	movq	%rcx, %rsp
	movq	(%rax), %rdi
	callq	__field_DropState_2@PLT
	movq	-56(%rbp), %rdi
	movq	-48(%rbp), %rdx
	movq	%rax, (%rdx)
	movl	$1, %esi
	callq	rt_closure_calln@PLT
	movq	-40(%rbp), %rdi
	movq	%rax, %rsi
	callq	"pass-drop-step"
	movq	%rax, -32(%rbp)
	jmp	.LBB19_7
.LBB19_6:
	movq	-24(%rbp), %rax
	movq	(%rax), %rax
	movl	(%rax), %eax
	testl	%eax, %eax
	je	.LBB19_10
	jmp	.LBB19_8
.LBB19_7:
	movq	-32(%rbp), %rax
	movq	%rax, -64(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB19_11
	jmp	.LBB19_12
.LBB19_8:
	leaq	.Lerr_file.52(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.51(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB19_9:
	movq	-72(%rbp), %rax
	movq	%rax, -32(%rbp)
	jmp	.LBB19_7
.LBB19_10:
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	callq	__field_DropState_0@PLT
	movq	%rax, %rcx
	movq	-24(%rbp), %rax
	movq	%rcx, -88(%rbp)
	movq	(%rax), %rdi
	callq	__field_DropState_1@PLT
	movq	%rax, %rcx
	movq	-24(%rbp), %rax
	movq	%rcx, -80(%rbp)
	movq	(%rax), %rdi
	callq	__field_DropState_1@PLT
	movq	%rax, %rcx
	movq	-24(%rbp), %rax
	movq	%rcx, -104(%rbp)
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -96(%rbp)
	movq	%rcx, %rsp
	movq	(%rax), %rdi
	callq	__field_DropState_2@PLT
	movq	-104(%rbp), %rdi
	movq	-96(%rbp), %rdx
	movq	%rax, (%rdx)
	movl	$1, %esi
	callq	rt_closure_calln@PLT
	movq	-88(%rbp), %rdi
	movq	-80(%rbp), %rsi
	movq	%rax, %rdx
	callq	"drop-next"
	movq	%rax, -72(%rbp)
	jmp	.LBB19_9
.LBB19_11:
	callq	rt_profile_call_exit@PLT
.LBB19_12:
	movq	-64(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end19:
	.size	"drop-transition", .Lfunc_end19-"drop-transition"
	.cfi_endproc

	.globl	"Data_Sequence_Producer__drop-producer"
	.prefalign	4, .Lfunc_end20, nop
	.type	"Data_Sequence_Producer__drop-producer",@function
"Data_Sequence_Producer__drop-producer":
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
	je	.LBB20_2
	leaq	.Lprofile_name.53(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB20_2:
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
	je	.LBB20_5
	jmp	.LBB20_3
.LBB20_3:
	leaq	.Lerr_file.56(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.55(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB20_4:
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB20_6
	jmp	.LBB20_7
.LBB20_5:
	leaq	__tramp_1(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %esi
	xorl	%edx, %edx
	movl	$1, %ecx
	leaq	.Lfn_name.54(%rip), %r8
	callq	rt_value_closure_named@PLT
	movq	-32(%rbp), %rcx
	movq	%rax, %rdx
	movq	-24(%rbp), %rax
	movq	%rdx, -48(%rbp)
	movq	(%rcx), %rcx
	movq	%rcx, -64(%rbp)
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_ProducerState_0@PLT
	movq	%rax, %rcx
	movq	-24(%rbp), %rax
	movq	%rcx, -56(%rbp)
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_ProducerState_1@PLT
	movq	-64(%rbp), %rdi
	movq	-56(%rbp), %rsi
	movq	%rax, %rdx
	callq	DropState@PLT
	movq	-48(%rbp), %rdi
	movq	%rax, %rsi
	callq	Data_Sequence_Producer__ProducerState@PLT
	movq	%rax, -40(%rbp)
	jmp	.LBB20_4
.LBB20_6:
	callq	rt_profile_call_exit@PLT
.LBB20_7:
	movq	-40(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end20:
	.size	"Data_Sequence_Producer__drop-producer", .Lfunc_end20-"Data_Sequence_Producer__drop-producer"
	.cfi_endproc

	.prefalign	4, .Lfunc_end21, nop
	.type	"take-while-next",@function
"take-while-next":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$160, %rsp
	movq	%rdi, -24(%rbp)
	movq	%rsi, -16(%rbp)
	movq	%rdx, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB21_2
	leaq	.Lprofile_name.57(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB21_2:
	callq	__monad_live_checkpoint@PLT
	movq	-24(%rbp), %rsi
	movq	-16(%rbp), %rdx
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	movq	%rax, %rdi
	addq	$-16, %rdi
	movq	%rdi, -48(%rbp)
	movq	%rdi, %rsp
	movq	%rsi, -16(%rax)
	movq	%rsp, %rax
	movq	%rax, %rsi
	addq	$-16, %rsi
	movq	%rsi, -40(%rbp)
	movq	%rsi, %rsp
	movq	%rdx, -16(%rax)
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, -32(%rbp)
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	movq	(%rax), %rax
	movslq	(%rax), %rax
	cmpq	$0, %rax
	jne	.LBB21_4
	callq	Data_Sequence_Producer__Stop@PLT
	movq	%rax, -56(%rbp)
	jmp	.LBB21_5
.LBB21_4:
	movq	-32(%rbp), %rax
	movq	(%rax), %rax
	movslq	(%rax), %rax
	cmpq	$1, %rax
	je	.LBB21_6
	jmp	.LBB21_7
.LBB21_5:
	movq	-56(%rbp), %rax
	movq	%rax, -64(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB21_19
	jmp	.LBB21_20
.LBB21_6:
	movq	-40(%rbp), %rax
	movq	-48(%rbp), %rcx
	movq	%rsp, %rdx
	movq	%rdx, %rsi
	addq	$-16, %rsi
	movq	%rsi, -88(%rbp)
	movq	%rsi, %rsp
	movq	$0, -16(%rdx)
	movq	%rsp, %rsi
	addq	$-16, %rsi
	movq	%rsi, %rsp
	movq	(%rcx), %rcx
	movq	%rcx, (%rsi)
	movq	(%rax), %rax
	movq	%rax, 8(%rsi)
	leaq	__anon_val_7(%rip), %rdi
	movl	$2, %edx
	movl	$1, %ecx
	callq	rt_value_closure@PLT
	movq	-88(%rbp), %rcx
	movq	%rax, %rdx
	movq	-32(%rbp), %rax
	movq	%rdx, -80(%rbp)
	movq	%rdx, (%rcx)
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_Skip_0@PLT
	movq	-80(%rbp), %rdi
	movq	%rax, %rsi
	callq	__impl_Functor_Coll_map@PLT
	movq	%rax, %rdi
	callq	Data_Sequence_Producer__Skip@PLT
	movq	%rax, -72(%rbp)
	jmp	.LBB21_8
.LBB21_7:
	movq	-32(%rbp), %rax
	movq	(%rax), %rax
	movslq	(%rax), %rcx
	xorl	%eax, %eax
	cmpq	$2, %rcx
	movb	%al, -89(%rbp)
	je	.LBB21_10
	jmp	.LBB21_9
.LBB21_8:
	movq	-72(%rbp), %rax
	movq	%rax, -56(%rbp)
	jmp	.LBB21_5
.LBB21_9:
	movb	-89(%rbp), %al
	testb	$1, %al
	jne	.LBB21_11
	jmp	.LBB21_12
.LBB21_10:
	movq	-32(%rbp), %rax
	movq	-48(%rbp), %rcx
	movq	(%rcx), %rcx
	movq	%rcx, -112(%rbp)
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -104(%rbp)
	movq	%rcx, %rsp
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_Yield_0@PLT
	movq	-112(%rbp), %rdi
	movq	-104(%rbp), %rdx
	movq	%rax, (%rdx)
	movl	$1, %esi
	callq	rt_closure_calln@PLT
	movq	%rax, %rdi
	callq	rt_unbox_int@PLT
	movb	%al, -89(%rbp)
	jmp	.LBB21_9
.LBB21_11:
	movq	-32(%rbp), %rax
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_Yield_0@PLT
	movq	-48(%rbp), %rcx
	movq	%rax, %rdx
	movq	-40(%rbp), %rax
	movq	%rdx, -128(%rbp)
	movq	%rsp, %rdx
	movq	%rdx, %rsi
	addq	$-16, %rsi
	movq	%rsi, -144(%rbp)
	movq	%rsi, %rsp
	movq	$0, -16(%rdx)
	movq	%rsp, %rsi
	addq	$-16, %rsi
	movq	%rsi, %rsp
	movq	(%rcx), %rcx
	movq	%rcx, (%rsi)
	movq	(%rax), %rax
	movq	%rax, 8(%rsi)
	leaq	__anon_val_8(%rip), %rdi
	movl	$2, %edx
	movl	$1, %ecx
	callq	rt_value_closure@PLT
	movq	-144(%rbp), %rcx
	movq	%rax, %rdx
	movq	-32(%rbp), %rax
	movq	%rdx, -136(%rbp)
	movq	%rdx, (%rcx)
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_Yield_1@PLT
	movq	-136(%rbp), %rdi
	movq	%rax, %rsi
	callq	__impl_Functor_Coll_map@PLT
	movq	-128(%rbp), %rdi
	movq	%rax, %rsi
	callq	Data_Sequence_Producer__Yield@PLT
	movq	%rax, -120(%rbp)
	jmp	.LBB21_13
.LBB21_12:
	movq	-32(%rbp), %rax
	movq	(%rax), %rax
	movslq	(%rax), %rcx
	xorl	%eax, %eax
	cmpq	$2, %rcx
	movb	%al, -145(%rbp)
	je	.LBB21_15
	jmp	.LBB21_14
.LBB21_13:
	movq	-120(%rbp), %rax
	movq	%rax, -72(%rbp)
	jmp	.LBB21_8
.LBB21_14:
	movb	-145(%rbp), %al
	testb	$1, %al
	jne	.LBB21_16
	jmp	.LBB21_17
.LBB21_15:
	movb	$1, %al
	movb	%al, -145(%rbp)
	jmp	.LBB21_14
.LBB21_16:
	callq	Data_Sequence_Producer__Stop@PLT
	movq	%rax, -160(%rbp)
	jmp	.LBB21_18
.LBB21_17:
	leaq	.Lerr_file.61(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.60(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB21_18:
	movq	-160(%rbp), %rax
	movq	%rax, -120(%rbp)
	jmp	.LBB21_13
.LBB21_19:
	callq	rt_profile_call_exit@PLT
.LBB21_20:
	movq	-64(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end21:
	.size	"take-while-next", .Lfunc_end21-"take-while-next"
	.cfi_endproc

	.prefalign	4, .Lfunc_end22, nop
	.type	"take-while-transition",@function
"take-while-transition":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$64, %rsp
	movq	%rdi, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB22_2
	leaq	.Lprofile_name.62(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB22_2:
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
	je	.LBB22_5
	jmp	.LBB22_3
.LBB22_3:
	leaq	.Lerr_file.64(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.63(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB22_4:
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB22_6
	jmp	.LBB22_7
.LBB22_5:
	movq	-16(%rbp), %rax
	movq	(%rax), %rdi
	callq	__field_TakeWhileState_0@PLT
	movq	%rax, %rcx
	movq	-16(%rbp), %rax
	movq	%rcx, -40(%rbp)
	movq	(%rax), %rdi
	callq	__field_TakeWhileState_1@PLT
	movq	%rax, %rcx
	movq	-16(%rbp), %rax
	movq	%rcx, -32(%rbp)
	movq	(%rax), %rdi
	callq	__field_TakeWhileState_1@PLT
	movq	%rax, %rcx
	movq	-16(%rbp), %rax
	movq	%rcx, -56(%rbp)
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -48(%rbp)
	movq	%rcx, %rsp
	movq	(%rax), %rdi
	callq	__field_TakeWhileState_2@PLT
	movq	-56(%rbp), %rdi
	movq	-48(%rbp), %rdx
	movq	%rax, (%rdx)
	movl	$1, %esi
	callq	rt_closure_calln@PLT
	movq	-40(%rbp), %rdi
	movq	-32(%rbp), %rsi
	movq	%rax, %rdx
	callq	"take-while-next"
	movq	%rax, -24(%rbp)
	jmp	.LBB22_4
.LBB22_6:
	callq	rt_profile_call_exit@PLT
.LBB22_7:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end22:
	.size	"take-while-transition", .Lfunc_end22-"take-while-transition"
	.cfi_endproc

	.globl	"Data_Sequence_Producer__take-while-producer"
	.prefalign	4, .Lfunc_end23, nop
	.type	"Data_Sequence_Producer__take-while-producer",@function
"Data_Sequence_Producer__take-while-producer":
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
	je	.LBB23_2
	leaq	.Lprofile_name.65(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB23_2:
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
	je	.LBB23_5
	jmp	.LBB23_3
.LBB23_3:
	leaq	.Lerr_file.68(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.67(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB23_4:
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB23_6
	jmp	.LBB23_7
.LBB23_5:
	leaq	__tramp_2(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %esi
	xorl	%edx, %edx
	movl	$1, %ecx
	leaq	.Lfn_name.66(%rip), %r8
	callq	rt_value_closure_named@PLT
	movq	-32(%rbp), %rcx
	movq	%rax, %rdx
	movq	-24(%rbp), %rax
	movq	%rdx, -48(%rbp)
	movq	(%rcx), %rcx
	movq	%rcx, -64(%rbp)
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_ProducerState_0@PLT
	movq	%rax, %rcx
	movq	-24(%rbp), %rax
	movq	%rcx, -56(%rbp)
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_ProducerState_1@PLT
	movq	-64(%rbp), %rdi
	movq	-56(%rbp), %rsi
	movq	%rax, %rdx
	callq	TakeWhileState@PLT
	movq	-48(%rbp), %rdi
	movq	%rax, %rsi
	callq	Data_Sequence_Producer__ProducerState@PLT
	movq	%rax, -40(%rbp)
	jmp	.LBB23_4
.LBB23_6:
	callq	rt_profile_call_exit@PLT
.LBB23_7:
	movq	-40(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end23:
	.size	"Data_Sequence_Producer__take-while-producer", .Lfunc_end23-"Data_Sequence_Producer__take-while-producer"
	.cfi_endproc

	.prefalign	4, .Lfunc_end24, nop
	.type	"passing-next",@function
"passing-next":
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
	je	.LBB24_2
	leaq	.Lprofile_name.69(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB24_2:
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
	movq	%rsi, -32(%rbp)
	movq	%rsi, %rsp
	movq	%rdx, -16(%rcx)
	movq	%rsp, %rcx
	movq	%rcx, %rdx
	addq	$-16, %rdx
	movq	%rdx, -40(%rbp)
	movq	%rdx, %rsp
	movq	$0, -16(%rcx)
	movq	%rsp, %rsi
	addq	$-16, %rsi
	movq	%rsi, %rsp
	movq	(%rax), %rax
	movq	%rax, (%rsi)
	leaq	__anon_val_9(%rip), %rdi
	movl	$1, %ecx
	movl	%ecx, %edx
	callq	rt_value_closure@PLT
	movq	-40(%rbp), %rcx
	movq	%rax, %rdi
	movq	-32(%rbp), %rax
	movq	%rdi, (%rcx)
	movq	(%rax), %rsi
	callq	"map-step-state"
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
	.size	"passing-next", .Lfunc_end24-"passing-next"
	.cfi_endproc

	.prefalign	4, .Lfunc_end25, nop
	.type	"dropping-next",@function
"dropping-next":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$176, %rsp
	movq	%rdi, -24(%rbp)
	movq	%rsi, -16(%rbp)
	movq	%rdx, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB25_2
	leaq	.Lprofile_name.71(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB25_2:
	callq	__monad_live_checkpoint@PLT
	movq	-24(%rbp), %rsi
	movq	-16(%rbp), %rdx
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	movq	%rax, %rdi
	addq	$-16, %rdi
	movq	%rdi, -48(%rbp)
	movq	%rdi, %rsp
	movq	%rsi, -16(%rax)
	movq	%rsp, %rax
	movq	%rax, %rsi
	addq	$-16, %rsi
	movq	%rsi, -40(%rbp)
	movq	%rsi, %rsp
	movq	%rdx, -16(%rax)
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, -32(%rbp)
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	movq	(%rax), %rax
	movslq	(%rax), %rax
	cmpq	$0, %rax
	jne	.LBB25_4
	callq	Data_Sequence_Producer__Stop@PLT
	movq	%rax, -56(%rbp)
	jmp	.LBB25_5
.LBB25_4:
	movq	-32(%rbp), %rax
	movq	(%rax), %rax
	movslq	(%rax), %rax
	cmpq	$1, %rax
	je	.LBB25_6
	jmp	.LBB25_7
.LBB25_5:
	movq	-56(%rbp), %rax
	movq	%rax, -64(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB25_19
	jmp	.LBB25_20
.LBB25_6:
	movq	-40(%rbp), %rax
	movq	-48(%rbp), %rcx
	movq	%rsp, %rdx
	movq	%rdx, %rsi
	addq	$-16, %rsi
	movq	%rsi, -88(%rbp)
	movq	%rsi, %rsp
	movq	$0, -16(%rdx)
	movq	%rsp, %rsi
	addq	$-16, %rsi
	movq	%rsi, %rsp
	movq	(%rcx), %rcx
	movq	%rcx, (%rsi)
	movq	(%rax), %rax
	movq	%rax, 8(%rsi)
	leaq	__anon_val_10(%rip), %rdi
	movl	$2, %edx
	movl	$1, %ecx
	callq	rt_value_closure@PLT
	movq	-88(%rbp), %rcx
	movq	%rax, %rdx
	movq	-32(%rbp), %rax
	movq	%rdx, -80(%rbp)
	movq	%rdx, (%rcx)
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_Skip_0@PLT
	movq	-80(%rbp), %rdi
	movq	%rax, %rsi
	callq	__impl_Functor_Coll_map@PLT
	movq	%rax, %rdi
	callq	Data_Sequence_Producer__Skip@PLT
	movq	%rax, -72(%rbp)
	jmp	.LBB25_8
.LBB25_7:
	movq	-32(%rbp), %rax
	movq	(%rax), %rax
	movslq	(%rax), %rcx
	xorl	%eax, %eax
	cmpq	$2, %rcx
	movb	%al, -89(%rbp)
	je	.LBB25_10
	jmp	.LBB25_9
.LBB25_8:
	movq	-72(%rbp), %rax
	movq	%rax, -56(%rbp)
	jmp	.LBB25_5
.LBB25_9:
	movb	-89(%rbp), %al
	testb	$1, %al
	jne	.LBB25_11
	jmp	.LBB25_12
.LBB25_10:
	movq	-32(%rbp), %rax
	movq	-48(%rbp), %rcx
	movq	(%rcx), %rcx
	movq	%rcx, -112(%rbp)
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -104(%rbp)
	movq	%rcx, %rsp
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_Yield_0@PLT
	movq	-112(%rbp), %rdi
	movq	-104(%rbp), %rdx
	movq	%rax, (%rdx)
	movl	$1, %esi
	callq	rt_closure_calln@PLT
	movq	%rax, %rdi
	callq	rt_unbox_int@PLT
	movb	%al, -89(%rbp)
	jmp	.LBB25_9
.LBB25_11:
	movq	-40(%rbp), %rax
	movq	-48(%rbp), %rcx
	movq	%rsp, %rdx
	movq	%rdx, %rsi
	addq	$-16, %rsi
	movq	%rsi, -136(%rbp)
	movq	%rsi, %rsp
	movq	$0, -16(%rdx)
	movq	%rsp, %rsi
	addq	$-16, %rsi
	movq	%rsi, %rsp
	movq	(%rcx), %rcx
	movq	%rcx, (%rsi)
	movq	(%rax), %rax
	movq	%rax, 8(%rsi)
	leaq	__anon_val_11(%rip), %rdi
	movl	$2, %edx
	movl	$1, %ecx
	callq	rt_value_closure@PLT
	movq	-136(%rbp), %rcx
	movq	%rax, %rdx
	movq	-32(%rbp), %rax
	movq	%rdx, -128(%rbp)
	movq	%rdx, (%rcx)
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_Yield_1@PLT
	movq	-128(%rbp), %rdi
	movq	%rax, %rsi
	callq	__impl_Functor_Coll_map@PLT
	movq	%rax, %rdi
	callq	Data_Sequence_Producer__Skip@PLT
	movq	%rax, -120(%rbp)
	jmp	.LBB25_13
.LBB25_12:
	movq	-32(%rbp), %rax
	movq	(%rax), %rax
	movslq	(%rax), %rcx
	xorl	%eax, %eax
	cmpq	$2, %rcx
	movb	%al, -137(%rbp)
	je	.LBB25_15
	jmp	.LBB25_14
.LBB25_13:
	movq	-120(%rbp), %rax
	movq	%rax, -72(%rbp)
	jmp	.LBB25_8
.LBB25_14:
	movb	-137(%rbp), %al
	testb	$1, %al
	jne	.LBB25_16
	jmp	.LBB25_17
.LBB25_15:
	movb	$1, %al
	movb	%al, -137(%rbp)
	jmp	.LBB25_14
.LBB25_16:
	movq	-32(%rbp), %rax
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_Yield_0@PLT
	movq	%rax, %rcx
	movq	-40(%rbp), %rax
	movq	%rcx, -160(%rbp)
	movq	%rsp, %rcx
	movq	%rcx, %rdx
	addq	$-16, %rdx
	movq	%rdx, -176(%rbp)
	movq	%rdx, %rsp
	movq	$0, -16(%rcx)
	movq	%rsp, %rsi
	addq	$-16, %rsi
	movq	%rsi, %rsp
	movq	(%rax), %rax
	movq	%rax, (%rsi)
	leaq	__anon_val_12(%rip), %rdi
	movl	$1, %ecx
	movl	%ecx, %edx
	callq	rt_value_closure@PLT
	movq	-176(%rbp), %rcx
	movq	%rax, %rdx
	movq	-32(%rbp), %rax
	movq	%rdx, -168(%rbp)
	movq	%rdx, (%rcx)
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_Yield_1@PLT
	movq	-168(%rbp), %rdi
	movq	%rax, %rsi
	callq	__impl_Functor_Coll_map@PLT
	movq	-160(%rbp), %rdi
	movq	%rax, %rsi
	callq	Data_Sequence_Producer__Yield@PLT
	movq	%rax, -152(%rbp)
	jmp	.LBB25_18
.LBB25_17:
	leaq	.Lerr_file.76(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.75(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB25_18:
	movq	-152(%rbp), %rax
	movq	%rax, -120(%rbp)
	jmp	.LBB25_13
.LBB25_19:
	callq	rt_profile_call_exit@PLT
.LBB25_20:
	movq	-64(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end25:
	.size	"dropping-next", .Lfunc_end25-"dropping-next"
	.cfi_endproc

	.prefalign	4, .Lfunc_end26, nop
	.type	"drop-while-transition",@function
"drop-while-transition":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$96, %rsp
	movq	%rdi, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB26_2
	leaq	.Lprofile_name.77(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB26_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, -24(%rbp)
	movq	%rdx, %rsp
	movq	%rcx, -16(%rax)
	movq	-16(%rax), %rax
	movslq	(%rax), %rax
	movq	%rax, -16(%rbp)
	testq	%rax, %rax
	je	.LBB26_5
	jmp	.LBB26_9
.LBB26_9:
	movq	-16(%rbp), %rax
	subq	$1, %rax
	je	.LBB26_6
	jmp	.LBB26_3
.LBB26_3:
	leaq	.Lerr_file.79(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.78(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB26_4:
	movq	-40(%rbp), %rax
	movq	%rax, -32(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB26_7
	jmp	.LBB26_8
.LBB26_5:
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	callq	__field_Dropping_0@PLT
	movq	%rax, %rcx
	movq	-24(%rbp), %rax
	movq	%rcx, -56(%rbp)
	movq	(%rax), %rdi
	callq	__field_Dropping_1@PLT
	movq	%rax, %rcx
	movq	-24(%rbp), %rax
	movq	%rcx, -48(%rbp)
	movq	(%rax), %rdi
	callq	__field_Dropping_1@PLT
	movq	%rax, %rcx
	movq	-24(%rbp), %rax
	movq	%rcx, -72(%rbp)
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -64(%rbp)
	movq	%rcx, %rsp
	movq	(%rax), %rdi
	callq	__field_Dropping_2@PLT
	movq	-72(%rbp), %rdi
	movq	-64(%rbp), %rdx
	movq	%rax, (%rdx)
	movl	$1, %esi
	callq	rt_closure_calln@PLT
	movq	-56(%rbp), %rdi
	movq	-48(%rbp), %rsi
	movq	%rax, %rdx
	callq	"dropping-next"
	movq	%rax, -40(%rbp)
	jmp	.LBB26_4
.LBB26_6:
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	callq	__field_Passing_0@PLT
	movq	%rax, %rcx
	movq	-24(%rbp), %rax
	movq	%rcx, -80(%rbp)
	movq	(%rax), %rdi
	callq	__field_Passing_0@PLT
	movq	%rax, %rcx
	movq	-24(%rbp), %rax
	movq	%rcx, -96(%rbp)
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -88(%rbp)
	movq	%rcx, %rsp
	movq	(%rax), %rdi
	callq	__field_Passing_1@PLT
	movq	-96(%rbp), %rdi
	movq	-88(%rbp), %rdx
	movq	%rax, (%rdx)
	movl	$1, %esi
	callq	rt_closure_calln@PLT
	movq	-80(%rbp), %rdi
	movq	%rax, %rsi
	callq	"passing-next"
	movq	%rax, -40(%rbp)
	jmp	.LBB26_4
.LBB26_7:
	callq	rt_profile_call_exit@PLT
.LBB26_8:
	movq	-32(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end26:
	.size	"drop-while-transition", .Lfunc_end26-"drop-while-transition"
	.cfi_endproc

	.globl	"Data_Sequence_Producer__drop-while-producer"
	.prefalign	4, .Lfunc_end27, nop
	.type	"Data_Sequence_Producer__drop-while-producer",@function
"Data_Sequence_Producer__drop-while-producer":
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
	je	.LBB27_2
	leaq	.Lprofile_name.80(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB27_2:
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
	je	.LBB27_5
	jmp	.LBB27_3
.LBB27_3:
	leaq	.Lerr_file.83(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.82(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB27_4:
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB27_6
	jmp	.LBB27_7
.LBB27_5:
	leaq	__tramp_3(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %esi
	xorl	%edx, %edx
	movl	$1, %ecx
	leaq	.Lfn_name.81(%rip), %r8
	callq	rt_value_closure_named@PLT
	movq	-32(%rbp), %rcx
	movq	%rax, %rdx
	movq	-24(%rbp), %rax
	movq	%rdx, -48(%rbp)
	movq	(%rcx), %rcx
	movq	%rcx, -64(%rbp)
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_ProducerState_0@PLT
	movq	%rax, %rcx
	movq	-24(%rbp), %rax
	movq	%rcx, -56(%rbp)
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_ProducerState_1@PLT
	movq	-64(%rbp), %rdi
	movq	-56(%rbp), %rsi
	movq	%rax, %rdx
	callq	Dropping@PLT
	movq	-48(%rbp), %rdi
	movq	%rax, %rsi
	callq	Data_Sequence_Producer__ProducerState@PLT
	movq	%rax, -40(%rbp)
	jmp	.LBB27_4
.LBB27_6:
	callq	rt_profile_call_exit@PLT
.LBB27_7:
	movq	-40(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end27:
	.size	"Data_Sequence_Producer__drop-while-producer", .Lfunc_end27-"Data_Sequence_Producer__drop-while-producer"
	.cfi_endproc

	.prefalign	4, .Lfunc_end28, nop
	.type	"append-right-next",@function
"append-right-next":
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
	je	.LBB28_2
	leaq	.Lprofile_name.84(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB28_2:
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
	movq	%rsi, -32(%rbp)
	movq	%rsi, %rsp
	movq	%rdx, -16(%rcx)
	movq	%rsp, %rcx
	movq	%rcx, %rdx
	addq	$-16, %rdx
	movq	%rdx, -40(%rbp)
	movq	%rdx, %rsp
	movq	$0, -16(%rcx)
	movq	%rsp, %rsi
	addq	$-16, %rsi
	movq	%rsi, %rsp
	movq	(%rax), %rax
	movq	%rax, (%rsi)
	leaq	__anon_val_13(%rip), %rdi
	movl	$1, %ecx
	movl	%ecx, %edx
	callq	rt_value_closure@PLT
	movq	-40(%rbp), %rcx
	movq	%rax, %rdi
	movq	-32(%rbp), %rax
	movq	%rdi, (%rcx)
	movq	(%rax), %rsi
	callq	"map-step-state"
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
	.size	"append-right-next", .Lfunc_end28-"append-right-next"
	.cfi_endproc

	.prefalign	4, .Lfunc_end29, nop
	.type	"append-left-next",@function
"append-left-next":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$128, %rsp
	movq	%rdi, -32(%rbp)
	movq	%rsi, -24(%rbp)
	movq	%rdx, -16(%rbp)
	movq	%rcx, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB29_2
	leaq	.Lprofile_name.86(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB29_2:
	callq	__monad_live_checkpoint@PLT
	movq	-32(%rbp), %rdi
	movq	-24(%rbp), %rsi
	movq	-16(%rbp), %rdx
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	movq	%rax, %r8
	addq	$-16, %r8
	movq	%r8, -72(%rbp)
	movq	%r8, %rsp
	movq	%rdi, -16(%rax)
	movq	%rsp, %rax
	movq	%rax, %rdi
	addq	$-16, %rdi
	movq	%rdi, -64(%rbp)
	movq	%rdi, %rsp
	movq	%rsi, -16(%rax)
	movq	%rsp, %rax
	movq	%rax, %rsi
	addq	$-16, %rsi
	movq	%rsi, -56(%rbp)
	movq	%rsi, %rsp
	movq	%rdx, -16(%rax)
	movq	%rsp, %rax
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, -48(%rbp)
	movq	%rdx, %rsp
	movq	%rcx, -16(%rax)
	movq	-16(%rax), %rax
	movslq	(%rax), %rax
	movq	%rax, -40(%rbp)
	testq	%rax, %rax
	je	.LBB29_5
	jmp	.LBB29_10
.LBB29_10:
	movq	-40(%rbp), %rax
	subq	$1, %rax
	je	.LBB29_6
	jmp	.LBB29_11
.LBB29_11:
	movq	-40(%rbp), %rax
	subq	$2, %rax
	je	.LBB29_7
	jmp	.LBB29_3
.LBB29_3:
	leaq	.Lerr_file.90(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.89(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB29_4:
	movq	-88(%rbp), %rax
	movq	%rax, -80(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB29_8
	jmp	.LBB29_9
.LBB29_5:
	xorl	%eax, %eax
	movl	%eax, %edi
	callq	Data_Sequence_Producer__Skip@PLT
	movq	%rax, -88(%rbp)
	jmp	.LBB29_4
.LBB29_6:
	movq	-56(%rbp), %rax
	movq	-64(%rbp), %rcx
	movq	-72(%rbp), %rdx
	movq	%rsp, %rsi
	movq	%rsi, %rdi
	addq	$-16, %rdi
	movq	%rdi, -104(%rbp)
	movq	%rdi, %rsp
	movq	$0, -16(%rsi)
	movq	%rsp, %rsi
	addq	$-32, %rsi
	movq	%rsi, %rsp
	movq	(%rdx), %rdx
	movq	%rdx, (%rsi)
	movq	(%rcx), %rcx
	movq	%rcx, 8(%rsi)
	movq	(%rax), %rax
	movq	%rax, 16(%rsi)
	leaq	__anon_val_14(%rip), %rdi
	movl	$3, %edx
	movl	$1, %ecx
	callq	rt_value_closure@PLT
	movq	-104(%rbp), %rcx
	movq	%rax, %rdx
	movq	-48(%rbp), %rax
	movq	%rdx, -96(%rbp)
	movq	%rdx, (%rcx)
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_Skip_0@PLT
	movq	-96(%rbp), %rdi
	movq	%rax, %rsi
	callq	__impl_Functor_Coll_map@PLT
	movq	%rax, %rdi
	callq	Data_Sequence_Producer__Skip@PLT
	movq	%rax, -88(%rbp)
	jmp	.LBB29_4
.LBB29_7:
	movq	-48(%rbp), %rax
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_Yield_0@PLT
	movq	-72(%rbp), %rdx
	movq	-64(%rbp), %rcx
	movq	%rax, %rsi
	movq	-56(%rbp), %rax
	movq	%rsi, -112(%rbp)
	movq	%rsp, %rsi
	movq	%rsi, %rdi
	addq	$-16, %rdi
	movq	%rdi, -128(%rbp)
	movq	%rdi, %rsp
	movq	$0, -16(%rsi)
	movq	%rsp, %rsi
	addq	$-32, %rsi
	movq	%rsi, %rsp
	movq	(%rdx), %rdx
	movq	%rdx, (%rsi)
	movq	(%rcx), %rcx
	movq	%rcx, 8(%rsi)
	movq	(%rax), %rax
	movq	%rax, 16(%rsi)
	leaq	__anon_val_15(%rip), %rdi
	movl	$3, %edx
	movl	$1, %ecx
	callq	rt_value_closure@PLT
	movq	-128(%rbp), %rcx
	movq	%rax, %rdx
	movq	-48(%rbp), %rax
	movq	%rdx, -120(%rbp)
	movq	%rdx, (%rcx)
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_Yield_1@PLT
	movq	-120(%rbp), %rdi
	movq	%rax, %rsi
	callq	__impl_Functor_Coll_map@PLT
	movq	-112(%rbp), %rdi
	movq	%rax, %rsi
	callq	Data_Sequence_Producer__Yield@PLT
	movq	%rax, -88(%rbp)
	jmp	.LBB29_4
.LBB29_8:
	callq	rt_profile_call_exit@PLT
.LBB29_9:
	movq	-80(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end29:
	.size	"append-left-next", .Lfunc_end29-"append-left-next"
	.cfi_endproc

	.prefalign	4, .Lfunc_end30, nop
	.type	"append-transition",@function
"append-transition":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$112, %rsp
	movq	%rdi, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB30_2
	leaq	.Lprofile_name.91(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB30_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, -24(%rbp)
	movq	%rdx, %rsp
	movq	%rcx, -16(%rax)
	movq	-16(%rax), %rax
	movslq	(%rax), %rax
	movq	%rax, -16(%rbp)
	testq	%rax, %rax
	je	.LBB30_5
	jmp	.LBB30_9
.LBB30_9:
	movq	-16(%rbp), %rax
	subq	$1, %rax
	je	.LBB30_6
	jmp	.LBB30_3
.LBB30_3:
	leaq	.Lerr_file.93(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.92(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB30_4:
	movq	-40(%rbp), %rax
	movq	%rax, -32(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB30_7
	jmp	.LBB30_8
.LBB30_5:
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	callq	__field_AppendLeft_0@PLT
	movq	%rax, %rcx
	movq	-24(%rbp), %rax
	movq	%rcx, -64(%rbp)
	movq	(%rax), %rdi
	callq	__field_AppendLeft_2@PLT
	movq	%rax, %rcx
	movq	-24(%rbp), %rax
	movq	%rcx, -56(%rbp)
	movq	(%rax), %rdi
	callq	__field_AppendLeft_3@PLT
	movq	%rax, %rcx
	movq	-24(%rbp), %rax
	movq	%rcx, -48(%rbp)
	movq	(%rax), %rdi
	callq	__field_AppendLeft_0@PLT
	movq	%rax, %rcx
	movq	-24(%rbp), %rax
	movq	%rcx, -80(%rbp)
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -72(%rbp)
	movq	%rcx, %rsp
	movq	(%rax), %rdi
	callq	__field_AppendLeft_1@PLT
	movq	-80(%rbp), %rdi
	movq	-72(%rbp), %rdx
	movq	%rax, (%rdx)
	movl	$1, %esi
	callq	rt_closure_calln@PLT
	movq	-64(%rbp), %rdi
	movq	-56(%rbp), %rsi
	movq	-48(%rbp), %rdx
	movq	%rax, %rcx
	callq	"append-left-next"
	movq	%rax, -40(%rbp)
	jmp	.LBB30_4
.LBB30_6:
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	callq	__field_AppendRight_0@PLT
	movq	%rax, %rcx
	movq	-24(%rbp), %rax
	movq	%rcx, -88(%rbp)
	movq	(%rax), %rdi
	callq	__field_AppendRight_0@PLT
	movq	%rax, %rcx
	movq	-24(%rbp), %rax
	movq	%rcx, -104(%rbp)
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -96(%rbp)
	movq	%rcx, %rsp
	movq	(%rax), %rdi
	callq	__field_AppendRight_1@PLT
	movq	-104(%rbp), %rdi
	movq	-96(%rbp), %rdx
	movq	%rax, (%rdx)
	movl	$1, %esi
	callq	rt_closure_calln@PLT
	movq	-88(%rbp), %rdi
	movq	%rax, %rsi
	callq	"append-right-next"
	movq	%rax, -40(%rbp)
	jmp	.LBB30_4
.LBB30_7:
	callq	rt_profile_call_exit@PLT
.LBB30_8:
	movq	-32(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end30:
	.size	"append-transition", .Lfunc_end30-"append-transition"
	.cfi_endproc

	.globl	"Data_Sequence_Producer__append-producer"
	.prefalign	4, .Lfunc_end31, nop
	.type	"Data_Sequence_Producer__append-producer",@function
"Data_Sequence_Producer__append-producer":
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
	je	.LBB31_2
	leaq	.Lprofile_name.94(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB31_2:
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
	je	.LBB31_4
.LBB31_3:
	movb	-17(%rbp), %al
	testb	$1, %al
	jne	.LBB31_5
	jmp	.LBB31_6
.LBB31_4:
	movq	-32(%rbp), %rax
	movq	(%rax), %rax
	movslq	(%rax), %rax
	cmpq	$0, %rax
	sete	%al
	movb	%al, -17(%rbp)
	jmp	.LBB31_3
.LBB31_5:
	leaq	__tramp_4(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %esi
	xorl	%edx, %edx
	movl	$1, %ecx
	leaq	.Lfn_name.95(%rip), %r8
	callq	rt_value_closure_named@PLT
	movq	%rax, %rcx
	movq	-40(%rbp), %rax
	movq	%rcx, -56(%rbp)
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_ProducerState_0@PLT
	movq	%rax, %rcx
	movq	-40(%rbp), %rax
	movq	%rcx, -80(%rbp)
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_ProducerState_1@PLT
	movq	%rax, %rcx
	movq	-32(%rbp), %rax
	movq	%rcx, -72(%rbp)
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_ProducerState_0@PLT
	movq	%rax, %rcx
	movq	-32(%rbp), %rax
	movq	%rcx, -64(%rbp)
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_ProducerState_1@PLT
	movq	-80(%rbp), %rdi
	movq	-72(%rbp), %rsi
	movq	-64(%rbp), %rdx
	movq	%rax, %rcx
	callq	AppendLeft@PLT
	movq	-56(%rbp), %rdi
	movq	%rax, %rsi
	callq	Data_Sequence_Producer__ProducerState@PLT
	movq	%rax, -48(%rbp)
	jmp	.LBB31_7
.LBB31_6:
	leaq	.Lerr_file.97(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.96(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB31_7:
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB31_9
	callq	rt_profile_call_exit@PLT
.LBB31_9:
	movq	-48(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end31:
	.size	"Data_Sequence_Producer__append-producer", .Lfunc_end31-"Data_Sequence_Producer__append-producer"
	.cfi_endproc

	.prefalign	4, .Lfunc_end32, nop
	.type	"zip-left-state",@function
"zip-left-state":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$48, %rsp
	movq	%rdi, -32(%rbp)
	movq	%rsi, -24(%rbp)
	movq	%rdx, -16(%rbp)
	movq	%rcx, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB32_2
	leaq	.Lprofile_name.98(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB32_2:
	callq	__monad_live_checkpoint@PLT
	movq	-32(%rbp), %rdx
	movq	-24(%rbp), %rcx
	movq	-16(%rbp), %r8
	movq	-8(%rbp), %rdi
	movq	%rsp, %rax
	movq	%rax, %rsi
	addq	$-16, %rsi
	movq	%rsi, %rsp
	movq	%rdx, -16(%rax)
	movq	%rsp, %rax
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movq	%rcx, -16(%rax)
	movq	%rsp, %rax
	movq	%rax, %rcx
	addq	$-16, %rcx
	movq	%rcx, %rsp
	movq	%r8, -16(%rax)
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rdi, (%rax)
	movq	(%rsi), %rdi
	movq	(%rdx), %rsi
	movq	(%rcx), %rdx
	movq	(%rax), %rcx
	callq	NeedLeft@PLT
	movq	%rax, -40(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB32_4
	callq	rt_profile_call_exit@PLT
.LBB32_4:
	movq	-40(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end32:
	.size	"zip-left-state", .Lfunc_end32-"zip-left-state"
	.cfi_endproc

	.prefalign	4, .Lfunc_end33, nop
	.type	"zip-right-state",@function
"zip-right-state":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$48, %rsp
	movq	%rdi, -40(%rbp)
	movq	%rsi, -32(%rbp)
	movq	%rdx, -24(%rbp)
	movq	%rcx, -16(%rbp)
	movq	%r8, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB33_2
	leaq	.Lprofile_name.99(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB33_2:
	callq	__monad_live_checkpoint@PLT
	movq	-40(%rbp), %rsi
	movq	-32(%rbp), %rdx
	movq	-24(%rbp), %rcx
	movq	-16(%rbp), %r9
	movq	-8(%rbp), %r8
	movq	%rsp, %rax
	movq	%rax, %rdi
	addq	$-16, %rdi
	movq	%rdi, %rsp
	movq	%rsi, -16(%rax)
	movq	%rsp, %rax
	movq	%rax, %rsi
	addq	$-16, %rsi
	movq	%rsi, %rsp
	movq	%rdx, -16(%rax)
	movq	%rsp, %rax
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movq	%rcx, -16(%rax)
	movq	%rsp, %rax
	movq	%rax, %rcx
	addq	$-16, %rcx
	movq	%rcx, %rsp
	movq	%r9, -16(%rax)
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%r8, (%rax)
	movq	(%rdi), %rdi
	movq	(%rsi), %rsi
	movq	(%rdx), %rdx
	movq	(%rcx), %rcx
	movq	(%rax), %r8
	callq	NeedRight@PLT
	movq	%rax, -48(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB33_4
	callq	rt_profile_call_exit@PLT
.LBB33_4:
	movq	-48(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end33:
	.size	"zip-right-state", .Lfunc_end33-"zip-right-state"
	.cfi_endproc

	.prefalign	4, .Lfunc_end34, nop
	.type	"zip-left-next",@function
"zip-left-next":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$96, %rsp
	movq	%rdi, -32(%rbp)
	movq	%rsi, -24(%rbp)
	movq	%rdx, -16(%rbp)
	movq	%rcx, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB34_2
	leaq	.Lprofile_name.100(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB34_2:
	callq	__monad_live_checkpoint@PLT
	movq	-32(%rbp), %rdi
	movq	-24(%rbp), %rsi
	movq	-16(%rbp), %rdx
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	movq	%rax, %r8
	addq	$-16, %r8
	movq	%r8, -72(%rbp)
	movq	%r8, %rsp
	movq	%rdi, -16(%rax)
	movq	%rsp, %rax
	movq	%rax, %rdi
	addq	$-16, %rdi
	movq	%rdi, -64(%rbp)
	movq	%rdi, %rsp
	movq	%rsi, -16(%rax)
	movq	%rsp, %rax
	movq	%rax, %rsi
	addq	$-16, %rsi
	movq	%rsi, -56(%rbp)
	movq	%rsi, %rsp
	movq	%rdx, -16(%rax)
	movq	%rsp, %rax
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, -48(%rbp)
	movq	%rdx, %rsp
	movq	%rcx, -16(%rax)
	movq	-16(%rax), %rax
	movslq	(%rax), %rax
	movq	%rax, -40(%rbp)
	testq	%rax, %rax
	je	.LBB34_5
	jmp	.LBB34_10
.LBB34_10:
	movq	-40(%rbp), %rax
	subq	$1, %rax
	je	.LBB34_6
	jmp	.LBB34_11
.LBB34_11:
	movq	-40(%rbp), %rax
	subq	$2, %rax
	je	.LBB34_7
	jmp	.LBB34_3
.LBB34_3:
	leaq	.Lerr_file.102(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.101(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB34_4:
	movq	-88(%rbp), %rax
	movq	%rax, -80(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB34_8
	jmp	.LBB34_9
.LBB34_5:
	callq	Data_Sequence_Producer__Stop@PLT
	movq	%rax, -88(%rbp)
	jmp	.LBB34_4
.LBB34_6:
	movq	-56(%rbp), %rax
	movq	-64(%rbp), %rcx
	movq	-72(%rbp), %rdx
	movq	%rsp, %rsi
	addq	$-32, %rsi
	movq	%rsi, %rsp
	movq	(%rdx), %rdx
	movq	%rdx, (%rsi)
	movq	(%rcx), %rcx
	movq	%rcx, 8(%rsi)
	movq	(%rax), %rax
	movq	%rax, 16(%rsi)
	movq	__curry_Data.Sequence.Producer_1@GOTPCREL(%rip), %rdi
	movl	$3, %edx
	movl	$1, %ecx
	callq	rt_value_closure@PLT
	movq	%rax, %rcx
	movq	-48(%rbp), %rax
	movq	%rcx, -96(%rbp)
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_Skip_0@PLT
	movq	-96(%rbp), %rdi
	movq	%rax, %rsi
	callq	__impl_Functor_Coll_map@PLT
	movq	%rax, %rdi
	callq	Data_Sequence_Producer__Skip@PLT
	movq	%rax, -88(%rbp)
	jmp	.LBB34_4
.LBB34_7:
	xorl	%eax, %eax
	movl	%eax, %edi
	callq	Data_Sequence_Producer__Skip@PLT
	movq	%rax, -88(%rbp)
	jmp	.LBB34_4
.LBB34_8:
	callq	rt_profile_call_exit@PLT
.LBB34_9:
	movq	-80(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end34:
	.size	"zip-left-next", .Lfunc_end34-"zip-left-next"
	.cfi_endproc

	.prefalign	4, .Lfunc_end35, nop
	.type	"zip-right-next",@function
"zip-right-next":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$128, %rsp
	movq	%rdi, -40(%rbp)
	movq	%rsi, -32(%rbp)
	movq	%rdx, -24(%rbp)
	movq	%rcx, -16(%rbp)
	movq	%r8, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB35_2
	leaq	.Lprofile_name.103(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB35_2:
	callq	__monad_live_checkpoint@PLT
	movq	-40(%rbp), %r8
	movq	-32(%rbp), %rdi
	movq	-24(%rbp), %rsi
	movq	-16(%rbp), %rdx
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	movq	%rax, %r9
	addq	$-16, %r9
	movq	%r9, -88(%rbp)
	movq	%r9, %rsp
	movq	%r8, -16(%rax)
	movq	%rsp, %rax
	movq	%rax, %r8
	addq	$-16, %r8
	movq	%r8, -80(%rbp)
	movq	%r8, %rsp
	movq	%rdi, -16(%rax)
	movq	%rsp, %rax
	movq	%rax, %rdi
	addq	$-16, %rdi
	movq	%rdi, -72(%rbp)
	movq	%rdi, %rsp
	movq	%rsi, -16(%rax)
	movq	%rsp, %rax
	movq	%rax, %rsi
	addq	$-16, %rsi
	movq	%rsi, -64(%rbp)
	movq	%rsi, %rsp
	movq	%rdx, -16(%rax)
	movq	%rsp, %rax
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, -56(%rbp)
	movq	%rdx, %rsp
	movq	%rcx, -16(%rax)
	movq	-16(%rax), %rax
	movslq	(%rax), %rax
	movq	%rax, -48(%rbp)
	testq	%rax, %rax
	je	.LBB35_5
	jmp	.LBB35_10
.LBB35_10:
	movq	-48(%rbp), %rax
	subq	$1, %rax
	je	.LBB35_6
	jmp	.LBB35_11
.LBB35_11:
	movq	-48(%rbp), %rax
	subq	$2, %rax
	je	.LBB35_7
	jmp	.LBB35_3
.LBB35_3:
	leaq	.Lerr_file.105(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.104(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB35_4:
	movq	-104(%rbp), %rax
	movq	%rax, -96(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB35_8
	jmp	.LBB35_9
.LBB35_5:
	callq	Data_Sequence_Producer__Stop@PLT
	movq	%rax, -104(%rbp)
	jmp	.LBB35_4
.LBB35_6:
	movq	-64(%rbp), %rax
	movq	-72(%rbp), %rcx
	movq	-80(%rbp), %rdx
	movq	-88(%rbp), %rdi
	movq	%rsp, %rsi
	addq	$-32, %rsi
	movq	%rsi, %rsp
	movq	(%rdi), %rdi
	movq	%rdi, (%rsi)
	movq	(%rdx), %rdx
	movq	%rdx, 8(%rsi)
	movq	(%rcx), %rcx
	movq	%rcx, 16(%rsi)
	movq	(%rax), %rax
	movq	%rax, 24(%rsi)
	movq	__curry_Data.Sequence.Producer_2@GOTPCREL(%rip), %rdi
	movl	$4, %edx
	movl	$1, %ecx
	callq	rt_value_closure@PLT
	movq	%rax, %rcx
	movq	-56(%rbp), %rax
	movq	%rcx, -112(%rbp)
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_Skip_0@PLT
	movq	-112(%rbp), %rdi
	movq	%rax, %rsi
	callq	__impl_Functor_Coll_map@PLT
	movq	%rax, %rdi
	callq	Data_Sequence_Producer__Skip@PLT
	movq	%rax, -104(%rbp)
	jmp	.LBB35_4
.LBB35_7:
	callq	rt_list_new@PLT
	movq	%rax, %rdi
	movq	-88(%rbp), %rax
	movq	%rdi, -120(%rbp)
	movq	(%rax), %rsi
	callq	rt_list_append@PLT
	movq	-56(%rbp), %rax
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_Yield_0@PLT
	movq	-120(%rbp), %rdi
	movq	%rax, %rsi
	callq	rt_list_append@PLT
	movq	-120(%rbp), %rdi
	callq	rt_value_list@PLT
	movq	%rax, %rdi
	xorl	%eax, %eax
	movl	%eax, %esi
	callq	Data_Sequence_Producer__Yield@PLT
	movq	%rax, -104(%rbp)
	jmp	.LBB35_4
.LBB35_8:
	callq	rt_profile_call_exit@PLT
.LBB35_9:
	movq	-96(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end35:
	.size	"zip-right-next", .Lfunc_end35-"zip-right-next"
	.cfi_endproc

	.prefalign	4, .Lfunc_end36, nop
	.type	"zip-left-deferred-step",@function
"zip-left-deferred-step":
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
	je	.LBB36_2
	leaq	.Lprofile_name.106(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB36_2:
	callq	__monad_live_checkpoint@PLT
	movq	-24(%rbp), %rcx
	movq	-16(%rbp), %rax
	movq	-8(%rbp), %rsi
	movq	%rsp, %rdx
	movq	%rdx, -88(%rbp)
	movq	%rdx, %rdi
	addq	$-16, %rdi
	movq	%rdi, %rsp
	movq	%rcx, -16(%rdx)
	movq	%rsp, %rcx
	movq	%rcx, %rdi
	addq	$-16, %rdi
	movq	%rdi, %rsp
	movq	%rax, -16(%rcx)
	movq	%rsp, %rax
	movq	%rax, %rdi
	addq	$-16, %rdi
	movq	%rdi, -80(%rbp)
	movq	%rdi, %rsp
	movq	%rsi, -16(%rax)
	movq	-16(%rdx), %rdx
	movq	%rdx, -56(%rbp)
	movq	-16(%rcx), %rcx
	movq	%rcx, -48(%rbp)
	movq	-16(%rax), %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	movl	$1, %esi
	callq	rt_list_nth@PLT
	movq	-88(%rbp), %rcx
	movq	%rax, %rdx
	movq	-80(%rbp), %rax
	movq	%rdx, -40(%rbp)
	movq	-16(%rcx), %rcx
	movq	%rcx, -72(%rbp)
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -64(%rbp)
	movq	%rcx, %rsp
	movq	(%rax), %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	xorl	%eax, %eax
	movl	%eax, %esi
	callq	rt_list_nth@PLT
	movq	-72(%rbp), %rdi
	movq	-64(%rbp), %rdx
	movq	%rax, (%rdx)
	movl	$1, %esi
	callq	rt_closure_calln@PLT
	movq	-56(%rbp), %rdi
	movq	-48(%rbp), %rsi
	movq	-40(%rbp), %rdx
	movq	%rax, %rcx
	callq	"zip-left-next"
	movq	%rax, -32(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB36_4
	callq	rt_profile_call_exit@PLT
.LBB36_4:
	movq	-32(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end36:
	.size	"zip-left-deferred-step", .Lfunc_end36-"zip-left-deferred-step"
	.cfi_endproc

	.prefalign	4, .Lfunc_end37, nop
	.type	"zip-left-deferred-transition",@function
"zip-left-deferred-transition":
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
	je	.LBB37_2
	leaq	.Lprofile_name.107(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB37_2:
	callq	__monad_live_checkpoint@PLT
	movq	-24(%rbp), %rdx
	movq	-16(%rbp), %rdi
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
	movq	%rdi, -16(%rdx)
	movq	%rsp, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movq	%rsi, (%rdx)
	movq	(%rcx), %rcx
	movq	%rcx, -48(%rbp)
	movq	(%rax), %rax
	movq	%rax, -40(%rbp)
	xorl	%eax, %eax
	movl	%eax, %edi
	callq	rt_unbox_list@PLT
	movq	-48(%rbp), %rdi
	movq	-40(%rbp), %rsi
	movq	%rax, %rdx
	callq	"zip-left-deferred-step"
	movq	%rax, -32(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB37_4
	callq	rt_profile_call_exit@PLT
.LBB37_4:
	movq	-32(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end37:
	.size	"zip-left-deferred-transition", .Lfunc_end37-"zip-left-deferred-transition"
	.cfi_endproc

	.prefalign	4, .Lfunc_end38, nop
	.type	"zip-transition",@function
"zip-transition":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$144, %rsp
	movq	%rdi, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB38_2
	leaq	.Lprofile_name.108(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB38_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, -24(%rbp)
	movq	%rdx, %rsp
	movq	%rcx, -16(%rax)
	movq	-16(%rax), %rax
	movslq	(%rax), %rax
	movq	%rax, -16(%rbp)
	testq	%rax, %rax
	je	.LBB38_5
	jmp	.LBB38_10
.LBB38_10:
	movq	-16(%rbp), %rax
	subq	$1, %rax
	je	.LBB38_6
	jmp	.LBB38_11
.LBB38_11:
	movq	-16(%rbp), %rax
	subq	$2, %rax
	je	.LBB38_7
	jmp	.LBB38_3
.LBB38_3:
	leaq	.Lerr_file.110(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.109(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB38_4:
	movq	-40(%rbp), %rax
	movq	%rax, -32(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB38_8
	jmp	.LBB38_9
.LBB38_5:
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	callq	__field_NeedLeft_0@PLT
	movq	%rax, %rcx
	movq	-24(%rbp), %rax
	movq	%rcx, -64(%rbp)
	movq	(%rax), %rdi
	callq	__field_NeedLeft_1@PLT
	movq	%rax, %rcx
	movq	-24(%rbp), %rax
	movq	%rcx, -56(%rbp)
	movq	(%rax), %rdi
	callq	__field_NeedLeft_2@PLT
	movq	%rax, %rcx
	movq	-24(%rbp), %rax
	movq	%rcx, -48(%rbp)
	movq	(%rax), %rdi
	callq	__field_NeedLeft_0@PLT
	movq	%rax, %rcx
	movq	-24(%rbp), %rax
	movq	%rcx, -80(%rbp)
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -72(%rbp)
	movq	%rcx, %rsp
	movq	(%rax), %rdi
	callq	__field_NeedLeft_3@PLT
	movq	-80(%rbp), %rdi
	movq	-72(%rbp), %rdx
	movq	%rax, (%rdx)
	movl	$1, %esi
	callq	rt_closure_calln@PLT
	movq	-64(%rbp), %rdi
	movq	-56(%rbp), %rsi
	movq	-48(%rbp), %rdx
	movq	%rax, %rcx
	callq	"zip-left-next"
	movq	%rax, -40(%rbp)
	jmp	.LBB38_4
.LBB38_6:
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	callq	__field_NeedRight_0@PLT
	movq	%rax, %rcx
	movq	-24(%rbp), %rax
	movq	%rcx, -112(%rbp)
	movq	(%rax), %rdi
	callq	__field_NeedRight_1@PLT
	movq	%rax, %rcx
	movq	-24(%rbp), %rax
	movq	%rcx, -104(%rbp)
	movq	(%rax), %rdi
	callq	__field_NeedRight_2@PLT
	movq	%rax, %rcx
	movq	-24(%rbp), %rax
	movq	%rcx, -96(%rbp)
	movq	(%rax), %rdi
	callq	__field_NeedRight_3@PLT
	movq	%rax, %rcx
	movq	-24(%rbp), %rax
	movq	%rcx, -88(%rbp)
	movq	(%rax), %rdi
	callq	__field_NeedRight_3@PLT
	movq	%rax, %rcx
	movq	-24(%rbp), %rax
	movq	%rcx, -128(%rbp)
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -120(%rbp)
	movq	%rcx, %rsp
	movq	(%rax), %rdi
	callq	__field_NeedRight_4@PLT
	movq	-128(%rbp), %rdi
	movq	-120(%rbp), %rdx
	movq	%rax, (%rdx)
	movl	$1, %esi
	callq	rt_closure_calln@PLT
	movq	-112(%rbp), %rdi
	movq	-104(%rbp), %rsi
	movq	-96(%rbp), %rdx
	movq	-88(%rbp), %rcx
	movq	%rax, %r8
	callq	"zip-right-next"
	movq	%rax, -40(%rbp)
	jmp	.LBB38_4
.LBB38_7:
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	callq	__field_NeedLeftDeferred_0@PLT
	movq	%rax, %rcx
	movq	-24(%rbp), %rax
	movq	%rcx, -144(%rbp)
	movq	(%rax), %rdi
	callq	__field_NeedLeftDeferred_1@PLT
	movq	%rax, %rcx
	movq	-24(%rbp), %rax
	movq	%rcx, -136(%rbp)
	movq	(%rax), %rdi
	callq	__field_NeedLeftDeferred_2@PLT
	movq	-144(%rbp), %rdi
	movq	-136(%rbp), %rsi
	movq	%rax, %rdx
	callq	"zip-left-deferred-transition"
	movq	%rax, -40(%rbp)
	jmp	.LBB38_4
.LBB38_8:
	callq	rt_profile_call_exit@PLT
.LBB38_9:
	movq	-32(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end38:
	.size	"zip-transition", .Lfunc_end38-"zip-transition"
	.cfi_endproc

	.globl	"Data_Sequence_Producer__zip-producer"
	.prefalign	4, .Lfunc_end39, nop
	.type	"Data_Sequence_Producer__zip-producer",@function
"Data_Sequence_Producer__zip-producer":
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
	je	.LBB39_2
	leaq	.Lprofile_name.111(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB39_2:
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
	je	.LBB39_4
.LBB39_3:
	movb	-17(%rbp), %al
	testb	$1, %al
	jne	.LBB39_5
	jmp	.LBB39_6
.LBB39_4:
	movq	-32(%rbp), %rax
	movq	(%rax), %rax
	movslq	(%rax), %rax
	cmpq	$0, %rax
	sete	%al
	movb	%al, -17(%rbp)
	jmp	.LBB39_3
.LBB39_5:
	leaq	__tramp_5(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %esi
	xorl	%edx, %edx
	movl	$1, %ecx
	leaq	.Lfn_name.112(%rip), %r8
	callq	rt_value_closure_named@PLT
	movq	%rax, %rcx
	movq	-40(%rbp), %rax
	movq	%rcx, -56(%rbp)
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_ProducerState_0@PLT
	movq	%rax, %rcx
	movq	-32(%rbp), %rax
	movq	%rcx, -80(%rbp)
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_ProducerState_0@PLT
	movq	%rax, %rcx
	movq	-32(%rbp), %rax
	movq	%rcx, -72(%rbp)
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_ProducerState_1@PLT
	movq	%rax, %rcx
	movq	-40(%rbp), %rax
	movq	%rcx, -64(%rbp)
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_ProducerState_1@PLT
	movq	-80(%rbp), %rdi
	movq	-72(%rbp), %rsi
	movq	-64(%rbp), %rdx
	movq	%rax, %rcx
	callq	NeedLeft@PLT
	movq	-56(%rbp), %rdi
	movq	%rax, %rsi
	callq	Data_Sequence_Producer__ProducerState@PLT
	movq	%rax, -48(%rbp)
	jmp	.LBB39_7
.LBB39_6:
	leaq	.Lerr_file.114(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.113(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB39_7:
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB39_9
	callq	rt_profile_call_exit@PLT
.LBB39_9:
	movq	-48(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end39:
	.size	"Data_Sequence_Producer__zip-producer", .Lfunc_end39-"Data_Sequence_Producer__zip-producer"
	.cfi_endproc

	.globl	"Data_Sequence_Producer__zip-with-producer"
	.prefalign	4, .Lfunc_end40, nop
	.type	"Data_Sequence_Producer__zip-with-producer",@function
"Data_Sequence_Producer__zip-with-producer":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$64, %rsp
	movq	%rdi, -24(%rbp)
	movq	%rsi, -16(%rbp)
	movq	%rdx, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB40_2
	leaq	.Lprofile_name.115(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB40_2:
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
	movq	%rdi, -56(%rbp)
	movq	%rdi, %rsp
	movq	%rsi, -16(%rcx)
	movq	%rsp, %rcx
	movq	%rcx, %rsi
	addq	$-16, %rsi
	movq	%rsi, -48(%rbp)
	movq	%rsi, %rsp
	movq	%rdx, -16(%rcx)
	movq	%rsp, %rsi
	addq	$-16, %rsi
	movq	%rsi, %rsp
	movq	(%rax), %rax
	movq	%rax, (%rsi)
	movq	__curry_Data.Sequence.Producer_3@GOTPCREL(%rip), %rdi
	movl	$1, %ecx
	movl	%ecx, %edx
	callq	rt_value_closure@PLT
	movq	-56(%rbp), %rcx
	movq	%rax, %rdx
	movq	-48(%rbp), %rax
	movq	%rdx, -40(%rbp)
	movq	(%rcx), %rdi
	movq	(%rax), %rsi
	callq	"Data_Sequence_Producer__zip-producer"@PLT
	movq	-40(%rbp), %rdi
	movq	%rax, %rsi
	callq	__impl_Functor_Coll_map@PLT
	movq	%rax, -32(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB40_4
	callq	rt_profile_call_exit@PLT
.LBB40_4:
	movq	-32(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end40:
	.size	"Data_Sequence_Producer__zip-with-producer", .Lfunc_end40-"Data_Sequence_Producer__zip-with-producer"
	.cfi_endproc

	.prefalign	4, .Lfunc_end41, nop
	.type	"flat-map-need-outer",@function
"flat-map-need-outer":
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
	je	.LBB41_2
	leaq	.Lprofile_name.116(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB41_2:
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
	callq	NeedOuter@PLT
	movq	%rax, -24(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB41_4
	callq	rt_profile_call_exit@PLT
.LBB41_4:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end41:
	.size	"flat-map-need-outer", .Lfunc_end41-"flat-map-need-outer"
	.cfi_endproc

	.prefalign	4, .Lfunc_end42, nop
	.type	"flat-map-need-inner",@function
"flat-map-need-inner":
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
	je	.LBB42_2
	leaq	.Lprofile_name.117(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB42_2:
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
	callq	NeedInner@PLT
	movq	%rax, -32(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB42_4
	callq	rt_profile_call_exit@PLT
.LBB42_4:
	movq	-32(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end42:
	.size	"flat-map-need-inner", .Lfunc_end42-"flat-map-need-inner"
	.cfi_endproc

	.prefalign	4, .Lfunc_end43, nop
	.type	"flat-map-outer-next",@function
"flat-map-outer-next":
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
	je	.LBB43_2
	leaq	.Lprofile_name.118(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB43_2:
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
	movq	-16(%rax), %rax
	movslq	(%rax), %rax
	movq	%rax, -24(%rbp)
	testq	%rax, %rax
	je	.LBB43_5
	jmp	.LBB43_10
.LBB43_10:
	movq	-24(%rbp), %rax
	subq	$1, %rax
	je	.LBB43_6
	jmp	.LBB43_11
.LBB43_11:
	movq	-24(%rbp), %rax
	subq	$2, %rax
	je	.LBB43_7
	jmp	.LBB43_3
.LBB43_3:
	leaq	.Lerr_file.120(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.119(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB43_4:
	movq	-56(%rbp), %rax
	movq	%rax, -48(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB43_8
	jmp	.LBB43_9
.LBB43_5:
	callq	Data_Sequence_Producer__Stop@PLT
	movq	%rax, -56(%rbp)
	jmp	.LBB43_4
.LBB43_6:
	movq	-40(%rbp), %rax
	movq	%rsp, %rsi
	addq	$-16, %rsi
	movq	%rsi, %rsp
	movq	(%rax), %rax
	movq	%rax, (%rsi)
	movq	__curry_Data.Sequence.Producer_4@GOTPCREL(%rip), %rdi
	movl	$1, %ecx
	movl	%ecx, %edx
	callq	rt_value_closure@PLT
	movq	%rax, %rcx
	movq	-32(%rbp), %rax
	movq	%rcx, -64(%rbp)
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_Skip_0@PLT
	movq	-64(%rbp), %rdi
	movq	%rax, %rsi
	callq	__impl_Functor_Coll_map@PLT
	movq	%rax, %rdi
	callq	Data_Sequence_Producer__Skip@PLT
	movq	%rax, -56(%rbp)
	jmp	.LBB43_4
.LBB43_7:
	xorl	%eax, %eax
	movl	%eax, %edi
	callq	Data_Sequence_Producer__Skip@PLT
	movq	%rax, -56(%rbp)
	jmp	.LBB43_4
.LBB43_8:
	callq	rt_profile_call_exit@PLT
.LBB43_9:
	movq	-48(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end43:
	.size	"flat-map-outer-next", .Lfunc_end43-"flat-map-outer-next"
	.cfi_endproc

	.prefalign	4, .Lfunc_end44, nop
	.type	"flat-map-inner-next",@function
"flat-map-inner-next":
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
	je	.LBB44_2
	leaq	.Lprofile_name.121(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB44_2:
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
	je	.LBB44_5
	jmp	.LBB44_10
.LBB44_10:
	movq	-32(%rbp), %rax
	subq	$1, %rax
	je	.LBB44_6
	jmp	.LBB44_11
.LBB44_11:
	movq	-32(%rbp), %rax
	subq	$2, %rax
	je	.LBB44_7
	jmp	.LBB44_3
.LBB44_3:
	leaq	.Lerr_file.123(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.122(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB44_4:
	movq	-72(%rbp), %rax
	movq	%rax, -64(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB44_8
	jmp	.LBB44_9
.LBB44_5:
	movq	-56(%rbp), %rax
	movq	%rsp, %rsi
	addq	$-16, %rsi
	movq	%rsi, %rsp
	movq	(%rax), %rax
	movq	%rax, (%rsi)
	movq	__curry_Data.Sequence.Producer_5@GOTPCREL(%rip), %rdi
	movl	$1, %ecx
	movl	%ecx, %edx
	callq	rt_value_closure@PLT
	movq	%rax, %rdi
	movq	-48(%rbp), %rax
	movq	(%rax), %rsi
	callq	__impl_Functor_Coll_map@PLT
	movq	%rax, %rdi
	callq	Data_Sequence_Producer__Skip@PLT
	movq	%rax, -72(%rbp)
	jmp	.LBB44_4
.LBB44_6:
	movq	-48(%rbp), %rax
	movq	-56(%rbp), %rcx
	movq	%rsp, %rsi
	addq	$-16, %rsi
	movq	%rsi, %rsp
	movq	(%rcx), %rcx
	movq	%rcx, (%rsi)
	movq	(%rax), %rax
	movq	%rax, 8(%rsi)
	movq	__curry_Data.Sequence.Producer_6@GOTPCREL(%rip), %rdi
	movl	$2, %edx
	movl	$1, %ecx
	callq	rt_value_closure@PLT
	movq	%rax, %rcx
	movq	-40(%rbp), %rax
	movq	%rcx, -80(%rbp)
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_Skip_0@PLT
	movq	-80(%rbp), %rdi
	movq	%rax, %rsi
	callq	__impl_Functor_Coll_map@PLT
	movq	%rax, %rdi
	callq	Data_Sequence_Producer__Skip@PLT
	movq	%rax, -72(%rbp)
	jmp	.LBB44_4
.LBB44_7:
	movq	-40(%rbp), %rax
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_Yield_0@PLT
	movq	-56(%rbp), %rcx
	movq	%rax, %rdx
	movq	-48(%rbp), %rax
	movq	%rdx, -88(%rbp)
	movq	%rsp, %rsi
	addq	$-16, %rsi
	movq	%rsi, %rsp
	movq	(%rcx), %rcx
	movq	%rcx, (%rsi)
	movq	(%rax), %rax
	movq	%rax, 8(%rsi)
	movq	__curry_Data.Sequence.Producer_7@GOTPCREL(%rip), %rdi
	movl	$2, %edx
	movl	$1, %ecx
	callq	rt_value_closure@PLT
	movq	%rax, %rcx
	movq	-40(%rbp), %rax
	movq	%rcx, -96(%rbp)
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_Yield_1@PLT
	movq	-96(%rbp), %rdi
	movq	%rax, %rsi
	callq	__impl_Functor_Coll_map@PLT
	movq	-88(%rbp), %rdi
	movq	%rax, %rsi
	callq	Data_Sequence_Producer__Yield@PLT
	movq	%rax, -72(%rbp)
	jmp	.LBB44_4
.LBB44_8:
	callq	rt_profile_call_exit@PLT
.LBB44_9:
	movq	-64(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end44:
	.size	"flat-map-inner-next", .Lfunc_end44-"flat-map-inner-next"
	.cfi_endproc

	.prefalign	4, .Lfunc_end45, nop
	.type	"flat-map-transition",@function
"flat-map-transition":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$96, %rsp
	movq	%rdi, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB45_2
	leaq	.Lprofile_name.124(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB45_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, -24(%rbp)
	movq	%rdx, %rsp
	movq	%rcx, -16(%rax)
	movq	-16(%rax), %rax
	movslq	(%rax), %rax
	movq	%rax, -16(%rbp)
	testq	%rax, %rax
	je	.LBB45_5
	jmp	.LBB45_10
.LBB45_10:
	movq	-16(%rbp), %rax
	subq	$1, %rax
	je	.LBB45_6
	jmp	.LBB45_11
.LBB45_11:
	movq	-16(%rbp), %rax
	subq	$2, %rax
	je	.LBB45_7
	jmp	.LBB45_3
.LBB45_3:
	leaq	.Lerr_file.126(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.125(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB45_4:
	movq	-40(%rbp), %rax
	movq	%rax, -32(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB45_8
	jmp	.LBB45_9
.LBB45_5:
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	callq	__field_NeedOuter_0@PLT
	movq	%rax, %rcx
	movq	-24(%rbp), %rax
	movq	%rcx, -48(%rbp)
	movq	(%rax), %rdi
	callq	__field_NeedOuter_1@PLT
	movq	%rax, %rdi
	callq	"advance-producer"
	movq	-48(%rbp), %rdi
	movq	%rax, %rsi
	callq	"flat-map-outer-next"
	movq	%rax, -40(%rbp)
	jmp	.LBB45_4
.LBB45_6:
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	callq	__field_NeedInner_0@PLT
	movq	%rax, %rcx
	movq	-24(%rbp), %rax
	movq	%rcx, -64(%rbp)
	movq	(%rax), %rdi
	callq	__field_NeedInner_1@PLT
	movq	%rax, %rcx
	movq	-24(%rbp), %rax
	movq	%rcx, -56(%rbp)
	movq	(%rax), %rdi
	callq	__field_NeedInner_2@PLT
	movq	%rax, %rdi
	callq	"advance-producer"
	movq	-64(%rbp), %rdi
	movq	-56(%rbp), %rsi
	movq	%rax, %rdx
	callq	"flat-map-inner-next"
	movq	%rax, -40(%rbp)
	jmp	.LBB45_4
.LBB45_7:
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	callq	__field_NeedInnerDeferred_0@PLT
	movq	%rax, %rcx
	movq	-24(%rbp), %rax
	movq	%rcx, -80(%rbp)
	movq	(%rax), %rdi
	callq	__field_NeedInnerDeferred_1@PLT
	movq	%rax, %rcx
	movq	-24(%rbp), %rax
	movq	%rcx, -72(%rbp)
	movq	(%rax), %rdi
	callq	__field_NeedInnerDeferred_0@PLT
	movq	%rax, %rcx
	movq	-24(%rbp), %rax
	movq	%rcx, -96(%rbp)
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -88(%rbp)
	movq	%rcx, %rsp
	movq	(%rax), %rdi
	callq	__field_NeedInnerDeferred_2@PLT
	movq	-96(%rbp), %rdi
	movq	-88(%rbp), %rdx
	movq	%rax, (%rdx)
	movl	$1, %esi
	callq	rt_closure_calln@PLT
	movq	%rax, %rdi
	callq	"advance-producer"
	movq	-80(%rbp), %rdi
	movq	-72(%rbp), %rsi
	movq	%rax, %rdx
	callq	"flat-map-inner-next"
	movq	%rax, -40(%rbp)
	jmp	.LBB45_4
.LBB45_8:
	callq	rt_profile_call_exit@PLT
.LBB45_9:
	movq	-32(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end45:
	.size	"flat-map-transition", .Lfunc_end45-"flat-map-transition"
	.cfi_endproc

	.globl	"Data_Sequence_Producer__flat-map-producer"
	.prefalign	4, .Lfunc_end46, nop
	.type	"Data_Sequence_Producer__flat-map-producer",@function
"Data_Sequence_Producer__flat-map-producer":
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
	je	.LBB46_2
	leaq	.Lprofile_name.127(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB46_2:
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
	leaq	__tramp_6(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %esi
	xorl	%edx, %edx
	movl	$1, %ecx
	leaq	.Lfn_name.128(%rip), %r8
	callq	rt_value_closure_named@PLT
	movq	-48(%rbp), %rcx
	movq	%rax, %rdx
	movq	-40(%rbp), %rax
	movq	%rdx, -32(%rbp)
	movq	(%rcx), %rdi
	movq	(%rax), %rsi
	callq	NeedOuter@PLT
	movq	-32(%rbp), %rdi
	movq	%rax, %rsi
	callq	Data_Sequence_Producer__ProducerState@PLT
	movq	%rax, -24(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB46_4
	callq	rt_profile_call_exit@PLT
.LBB46_4:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end46:
	.size	"Data_Sequence_Producer__flat-map-producer", .Lfunc_end46-"Data_Sequence_Producer__flat-map-producer"
	.cfi_endproc

	.prefalign	4, .Lfunc_end47, nop
	.type	"map-accumulate-next",@function
"map-accumulate-next":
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
	je	.LBB47_2
	leaq	.Lprofile_name.129(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB47_2:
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
	je	.LBB47_5
	jmp	.LBB47_10
.LBB47_10:
	movq	-32(%rbp), %rax
	subq	$1, %rax
	je	.LBB47_6
	jmp	.LBB47_11
.LBB47_11:
	movq	-32(%rbp), %rax
	subq	$2, %rax
	je	.LBB47_7
	jmp	.LBB47_3
.LBB47_3:
	leaq	.Lerr_file.132(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.131(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB47_4:
	movq	-72(%rbp), %rax
	movq	%rax, -64(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB47_8
	jmp	.LBB47_9
.LBB47_5:
	callq	Data_Sequence_Producer__Stop@PLT
	movq	%rax, -72(%rbp)
	jmp	.LBB47_4
.LBB47_6:
	movq	-48(%rbp), %rax
	movq	-56(%rbp), %rcx
	movq	%rsp, %rdx
	movq	%rdx, %rsi
	addq	$-16, %rsi
	movq	%rsi, -88(%rbp)
	movq	%rsi, %rsp
	movq	$0, -16(%rdx)
	movq	%rsp, %rsi
	addq	$-16, %rsi
	movq	%rsi, %rsp
	movq	(%rcx), %rcx
	movq	%rcx, (%rsi)
	movq	(%rax), %rax
	movq	%rax, 8(%rsi)
	leaq	__anon_val_16(%rip), %rdi
	movl	$2, %edx
	movl	$1, %ecx
	callq	rt_value_closure@PLT
	movq	-88(%rbp), %rcx
	movq	%rax, %rdx
	movq	-40(%rbp), %rax
	movq	%rdx, -80(%rbp)
	movq	%rdx, (%rcx)
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_Skip_0@PLT
	movq	-80(%rbp), %rdi
	movq	%rax, %rsi
	callq	__impl_Functor_Coll_map@PLT
	movq	%rax, %rdi
	callq	Data_Sequence_Producer__Skip@PLT
	movq	%rax, -72(%rbp)
	jmp	.LBB47_4
.LBB47_7:
	movq	-40(%rbp), %rax
	movq	-56(%rbp), %rcx
	movq	(%rcx), %rcx
	movq	%rcx, -104(%rbp)
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_Yield_1@PLT
	movq	-56(%rbp), %rcx
	movq	-48(%rbp), %rdx
	movq	%rax, %rsi
	movq	-40(%rbp), %rax
	movq	%rsi, -96(%rbp)
	movq	(%rcx), %rcx
	movq	%rcx, -120(%rbp)
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -112(%rbp)
	movq	%rcx, %rsp
	movq	(%rdx), %rdx
	movq	%rdx, (%rcx)
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_Yield_0@PLT
	movq	-120(%rbp), %rdi
	movq	-112(%rbp), %rdx
	movq	%rax, 8(%rdx)
	movl	$2, %esi
	callq	rt_closure_calln@PLT
	movq	%rax, %rdi
	callq	rt_unbox_list@PLT
	movq	-104(%rbp), %rdi
	movq	-96(%rbp), %rsi
	movq	%rax, %rdx
	callq	"map-accumulate-yield"
	movq	%rax, -72(%rbp)
	jmp	.LBB47_4
.LBB47_8:
	callq	rt_profile_call_exit@PLT
.LBB47_9:
	movq	-64(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end47:
	.size	"map-accumulate-next", .Lfunc_end47-"map-accumulate-next"
	.cfi_endproc

	.prefalign	4, .Lfunc_end48, nop
	.type	"map-accumulate-yield",@function
"map-accumulate-yield":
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
	je	.LBB48_2
	leaq	.Lprofile_name.133(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB48_2:
	callq	__monad_live_checkpoint@PLT
	movq	-24(%rbp), %rsi
	movq	-16(%rbp), %rdx
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	movq	%rax, %rdi
	addq	$-16, %rdi
	movq	%rdi, -72(%rbp)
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
	movq	%rdx, -64(%rbp)
	movq	%rdx, %rsp
	movq	%rcx, -16(%rax)
	movq	-16(%rax), %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	callq	Data_Tuple__snd@PLT
	movq	-72(%rbp), %rcx
	movq	%rax, %rdx
	movq	-64(%rbp), %rax
	movq	%rdx, -40(%rbp)
	movq	%rsp, %rdx
	movq	%rdx, %rsi
	addq	$-16, %rsi
	movq	%rsi, -56(%rbp)
	movq	%rsi, %rsp
	movq	$0, -16(%rdx)
	movq	%rsp, %rsi
	addq	$-16, %rsi
	movq	%rsi, %rsp
	movq	(%rcx), %rcx
	movq	%rcx, (%rsi)
	movq	(%rax), %rax
	movq	%rax, 8(%rsi)
	leaq	__anon_val_17(%rip), %rdi
	movl	$2, %edx
	movl	$1, %ecx
	callq	rt_value_closure@PLT
	movq	-56(%rbp), %rcx
	movq	%rax, %rdi
	movq	-48(%rbp), %rax
	movq	%rdi, (%rcx)
	movq	(%rax), %rsi
	callq	__impl_Functor_Coll_map@PLT
	movq	-40(%rbp), %rdi
	movq	%rax, %rsi
	callq	Data_Sequence_Producer__Yield@PLT
	movq	%rax, -32(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB48_4
	callq	rt_profile_call_exit@PLT
.LBB48_4:
	movq	-32(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end48:
	.size	"map-accumulate-yield", .Lfunc_end48-"map-accumulate-yield"
	.cfi_endproc

	.prefalign	4, .Lfunc_end49, nop
	.type	"map-accumulate-transition",@function
"map-accumulate-transition":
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
	je	.LBB49_2
	leaq	.Lprofile_name.135(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB49_2:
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
	je	.LBB49_5
	jmp	.LBB49_3
.LBB49_3:
	leaq	.Lerr_file.137(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.136(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB49_4:
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB49_6
	jmp	.LBB49_7
.LBB49_5:
	movq	-16(%rbp), %rax
	movq	(%rax), %rdi
	callq	__field_MapAccumulateState_0@PLT
	movq	%rax, %rcx
	movq	-16(%rbp), %rax
	movq	%rcx, -40(%rbp)
	movq	(%rax), %rdi
	callq	__field_MapAccumulateState_1@PLT
	movq	%rax, %rdi
	callq	rt_value_int@PLT
	movq	%rax, %rcx
	movq	-16(%rbp), %rax
	movq	%rcx, -32(%rbp)
	movq	(%rax), %rdi
	callq	__field_MapAccumulateState_2@PLT
	movq	%rax, %rdi
	callq	"advance-producer"
	movq	-40(%rbp), %rdi
	movq	-32(%rbp), %rsi
	movq	%rax, %rdx
	callq	"map-accumulate-next"
	movq	%rax, -24(%rbp)
	jmp	.LBB49_4
.LBB49_6:
	callq	rt_profile_call_exit@PLT
.LBB49_7:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end49:
	.size	"map-accumulate-transition", .Lfunc_end49-"map-accumulate-transition"
	.cfi_endproc

	.globl	"Data_Sequence_Producer__map-accumulate-producer"
	.prefalign	4, .Lfunc_end50, nop
	.type	"Data_Sequence_Producer__map-accumulate-producer",@function
"Data_Sequence_Producer__map-accumulate-producer":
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
	je	.LBB50_2
	leaq	.Lprofile_name.138(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB50_2:
	callq	__monad_live_checkpoint@PLT
	movq	-24(%rbp), %rsi
	movq	-16(%rbp), %rdx
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	movq	%rax, %rdi
	addq	$-16, %rdi
	movq	%rdi, -72(%rbp)
	movq	%rdi, %rsp
	movq	%rsi, -16(%rax)
	movq	%rsp, %rax
	movq	%rax, %rsi
	addq	$-16, %rsi
	movq	%rsi, -64(%rbp)
	movq	%rsi, %rsp
	movq	%rdx, -16(%rax)
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, -48(%rbp)
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	leaq	__tramp_7(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %esi
	xorl	%edx, %edx
	movl	$1, %ecx
	leaq	.Lfn_name.139(%rip), %r8
	callq	rt_value_closure_named@PLT
	movq	-72(%rbp), %rcx
	movq	%rax, %rdx
	movq	-64(%rbp), %rax
	movq	%rdx, -40(%rbp)
	movq	(%rcx), %rcx
	movq	%rcx, -56(%rbp)
	movq	(%rax), %rdi
	callq	rt_unbox_int@PLT
	movq	-56(%rbp), %rdi
	movq	%rax, %rsi
	movq	-48(%rbp), %rax
	movq	(%rax), %rdx
	callq	MapAccumulateState@PLT
	movq	-40(%rbp), %rdi
	movq	%rax, %rsi
	callq	Data_Sequence_Producer__ProducerState@PLT
	movq	%rax, -32(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB50_4
	callq	rt_profile_call_exit@PLT
.LBB50_4:
	movq	-32(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end50:
	.size	"Data_Sequence_Producer__map-accumulate-producer", .Lfunc_end50-"Data_Sequence_Producer__map-accumulate-producer"
	.cfi_endproc

	.prefalign	4, .Lfunc_end51, nop
	.type	"map-filter-result",@function
"map-filter-result":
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
	je	.LBB51_2
	leaq	.Lprofile_name.140(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB51_2:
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
	je	.LBB51_5
	jmp	.LBB51_9
.LBB51_9:
	movq	-32(%rbp), %rax
	subq	$1, %rax
	je	.LBB51_6
	jmp	.LBB51_3
.LBB51_3:
	leaq	.Lerr_file.144(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.143(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB51_4:
	movq	-72(%rbp), %rax
	movq	%rax, -64(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB51_7
	jmp	.LBB51_8
.LBB51_5:
	movq	-40(%rbp), %rax
	movq	-56(%rbp), %rcx
	movq	%rsp, %rdx
	movq	%rdx, %rsi
	addq	$-16, %rsi
	movq	%rsi, -80(%rbp)
	movq	%rsi, %rsp
	movq	$0, -16(%rdx)
	movq	%rsp, %rsi
	addq	$-16, %rsi
	movq	%rsi, %rsp
	movq	(%rcx), %rcx
	movq	%rcx, (%rsi)
	movq	(%rax), %rax
	movq	%rax, 8(%rsi)
	leaq	__anon_val_18(%rip), %rdi
	movl	$2, %edx
	movl	$1, %ecx
	callq	rt_value_closure@PLT
	movq	-80(%rbp), %rcx
	movq	%rax, %rdi
	movq	-48(%rbp), %rax
	movq	%rdi, (%rcx)
	movq	(%rax), %rsi
	callq	__impl_Functor_Coll_map@PLT
	movq	%rax, %rdi
	callq	Data_Sequence_Producer__Skip@PLT
	movq	%rax, -72(%rbp)
	jmp	.LBB51_4
.LBB51_6:
	movq	-40(%rbp), %rax
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_Emitted_1@PLT
	movq	-56(%rbp), %rcx
	movq	%rax, %rdx
	movq	-40(%rbp), %rax
	movq	%rdx, -88(%rbp)
	movq	%rsp, %rdx
	movq	%rdx, %rsi
	addq	$-16, %rsi
	movq	%rsi, -96(%rbp)
	movq	%rsi, %rsp
	movq	$0, -16(%rdx)
	movq	%rsp, %rsi
	addq	$-16, %rsi
	movq	%rsi, %rsp
	movq	(%rcx), %rcx
	movq	%rcx, (%rsi)
	movq	(%rax), %rax
	movq	%rax, 8(%rsi)
	leaq	__anon_val_19(%rip), %rdi
	movl	$2, %edx
	movl	$1, %ecx
	callq	rt_value_closure@PLT
	movq	-96(%rbp), %rcx
	movq	%rax, %rdi
	movq	-48(%rbp), %rax
	movq	%rdi, (%rcx)
	movq	(%rax), %rsi
	callq	__impl_Functor_Coll_map@PLT
	movq	-88(%rbp), %rdi
	movq	%rax, %rsi
	callq	Data_Sequence_Producer__Yield@PLT
	movq	%rax, -72(%rbp)
	jmp	.LBB51_4
.LBB51_7:
	callq	rt_profile_call_exit@PLT
.LBB51_8:
	movq	-64(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end51:
	.size	"map-filter-result", .Lfunc_end51-"map-filter-result"
	.cfi_endproc

	.prefalign	4, .Lfunc_end52, nop
	.type	"map-filter-accumulate-next",@function
"map-filter-accumulate-next":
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
	je	.LBB52_2
	leaq	.Lprofile_name.145(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB52_2:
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
	je	.LBB52_5
	jmp	.LBB52_10
.LBB52_10:
	movq	-32(%rbp), %rax
	subq	$1, %rax
	je	.LBB52_6
	jmp	.LBB52_11
.LBB52_11:
	movq	-32(%rbp), %rax
	subq	$2, %rax
	je	.LBB52_7
	jmp	.LBB52_3
.LBB52_3:
	leaq	.Lerr_file.148(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.147(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB52_4:
	movq	-72(%rbp), %rax
	movq	%rax, -64(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB52_8
	jmp	.LBB52_9
.LBB52_5:
	callq	Data_Sequence_Producer__Stop@PLT
	movq	%rax, -72(%rbp)
	jmp	.LBB52_4
.LBB52_6:
	movq	-48(%rbp), %rax
	movq	-56(%rbp), %rcx
	movq	%rsp, %rdx
	movq	%rdx, %rsi
	addq	$-16, %rsi
	movq	%rsi, -88(%rbp)
	movq	%rsi, %rsp
	movq	$0, -16(%rdx)
	movq	%rsp, %rsi
	addq	$-16, %rsi
	movq	%rsi, %rsp
	movq	(%rcx), %rcx
	movq	%rcx, (%rsi)
	movq	(%rax), %rax
	movq	%rax, 8(%rsi)
	leaq	__anon_val_20(%rip), %rdi
	movl	$2, %edx
	movl	$1, %ecx
	callq	rt_value_closure@PLT
	movq	-88(%rbp), %rcx
	movq	%rax, %rdx
	movq	-40(%rbp), %rax
	movq	%rdx, -80(%rbp)
	movq	%rdx, (%rcx)
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_Skip_0@PLT
	movq	-80(%rbp), %rdi
	movq	%rax, %rsi
	callq	__impl_Functor_Coll_map@PLT
	movq	%rax, %rdi
	callq	Data_Sequence_Producer__Skip@PLT
	movq	%rax, -72(%rbp)
	jmp	.LBB52_4
.LBB52_7:
	movq	-40(%rbp), %rax
	movq	-56(%rbp), %rcx
	movq	(%rcx), %rcx
	movq	%rcx, -104(%rbp)
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_Yield_1@PLT
	movq	-56(%rbp), %rcx
	movq	-48(%rbp), %rdx
	movq	%rax, %rsi
	movq	-40(%rbp), %rax
	movq	%rsi, -96(%rbp)
	movq	(%rcx), %rcx
	movq	%rcx, -120(%rbp)
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -112(%rbp)
	movq	%rcx, %rsp
	movq	(%rdx), %rdx
	movq	%rdx, (%rcx)
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_Yield_0@PLT
	movq	-120(%rbp), %rdi
	movq	-112(%rbp), %rdx
	movq	%rax, 8(%rdx)
	movl	$2, %esi
	callq	rt_closure_calln@PLT
	movq	-104(%rbp), %rdi
	movq	-96(%rbp), %rsi
	movq	%rax, %rdx
	callq	"map-filter-result"
	movq	%rax, -72(%rbp)
	jmp	.LBB52_4
.LBB52_8:
	callq	rt_profile_call_exit@PLT
.LBB52_9:
	movq	-64(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end52:
	.size	"map-filter-accumulate-next", .Lfunc_end52-"map-filter-accumulate-next"
	.cfi_endproc

	.prefalign	4, .Lfunc_end53, nop
	.type	"map-filter-accumulate-transition",@function
"map-filter-accumulate-transition":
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
	je	.LBB53_2
	leaq	.Lprofile_name.149(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB53_2:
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
	je	.LBB53_5
	jmp	.LBB53_3
.LBB53_3:
	leaq	.Lerr_file.151(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.150(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB53_4:
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB53_6
	jmp	.LBB53_7
.LBB53_5:
	movq	-16(%rbp), %rax
	movq	(%rax), %rdi
	callq	__field_MapFilterAccumulateState_0@PLT
	movq	%rax, %rcx
	movq	-16(%rbp), %rax
	movq	%rcx, -40(%rbp)
	movq	(%rax), %rdi
	callq	__field_MapFilterAccumulateState_1@PLT
	movq	%rax, %rdi
	callq	rt_value_int@PLT
	movq	%rax, %rcx
	movq	-16(%rbp), %rax
	movq	%rcx, -32(%rbp)
	movq	(%rax), %rdi
	callq	__field_MapFilterAccumulateState_2@PLT
	movq	%rax, %rdi
	callq	"advance-producer"
	movq	-40(%rbp), %rdi
	movq	-32(%rbp), %rsi
	movq	%rax, %rdx
	callq	"map-filter-accumulate-next"
	movq	%rax, -24(%rbp)
	jmp	.LBB53_4
.LBB53_6:
	callq	rt_profile_call_exit@PLT
.LBB53_7:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end53:
	.size	"map-filter-accumulate-transition", .Lfunc_end53-"map-filter-accumulate-transition"
	.cfi_endproc

	.globl	"Data_Sequence_Producer__map-filter-accumulate-producer"
	.prefalign	4, .Lfunc_end54, nop
	.type	"Data_Sequence_Producer__map-filter-accumulate-producer",@function
"Data_Sequence_Producer__map-filter-accumulate-producer":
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
	je	.LBB54_2
	leaq	.Lprofile_name.152(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB54_2:
	callq	__monad_live_checkpoint@PLT
	movq	-24(%rbp), %rsi
	movq	-16(%rbp), %rdx
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	movq	%rax, %rdi
	addq	$-16, %rdi
	movq	%rdi, -72(%rbp)
	movq	%rdi, %rsp
	movq	%rsi, -16(%rax)
	movq	%rsp, %rax
	movq	%rax, %rsi
	addq	$-16, %rsi
	movq	%rsi, -64(%rbp)
	movq	%rsi, %rsp
	movq	%rdx, -16(%rax)
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, -48(%rbp)
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	leaq	__tramp_8(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %esi
	xorl	%edx, %edx
	movl	$1, %ecx
	leaq	.Lfn_name.153(%rip), %r8
	callq	rt_value_closure_named@PLT
	movq	-72(%rbp), %rcx
	movq	%rax, %rdx
	movq	-64(%rbp), %rax
	movq	%rdx, -40(%rbp)
	movq	(%rcx), %rcx
	movq	%rcx, -56(%rbp)
	movq	(%rax), %rdi
	callq	rt_unbox_int@PLT
	movq	-56(%rbp), %rdi
	movq	%rax, %rsi
	movq	-48(%rbp), %rax
	movq	(%rax), %rdx
	callq	MapFilterAccumulateState@PLT
	movq	-40(%rbp), %rdi
	movq	%rax, %rsi
	callq	Data_Sequence_Producer__ProducerState@PLT
	movq	%rax, -32(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB54_4
	callq	rt_profile_call_exit@PLT
.LBB54_4:
	movq	-32(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end54:
	.size	"Data_Sequence_Producer__map-filter-accumulate-producer", .Lfunc_end54-"Data_Sequence_Producer__map-filter-accumulate-producer"
	.cfi_endproc

	.prefalign	4, .Lfunc_end55, nop
	.type	"scan-more-next",@function
"scan-more-next":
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
	je	.LBB55_2
	leaq	.Lprofile_name.154(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB55_2:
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
	je	.LBB55_5
	jmp	.LBB55_10
.LBB55_10:
	movq	-32(%rbp), %rax
	subq	$1, %rax
	je	.LBB55_6
	jmp	.LBB55_11
.LBB55_11:
	movq	-32(%rbp), %rax
	subq	$2, %rax
	je	.LBB55_7
	jmp	.LBB55_3
.LBB55_3:
	leaq	.Lerr_file.157(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.156(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB55_4:
	movq	-72(%rbp), %rax
	movq	%rax, -64(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB55_8
	jmp	.LBB55_9
.LBB55_5:
	callq	Data_Sequence_Producer__Stop@PLT
	movq	%rax, -72(%rbp)
	jmp	.LBB55_4
.LBB55_6:
	movq	-48(%rbp), %rax
	movq	-56(%rbp), %rcx
	movq	%rsp, %rdx
	movq	%rdx, %rsi
	addq	$-16, %rsi
	movq	%rsi, -88(%rbp)
	movq	%rsi, %rsp
	movq	$0, -16(%rdx)
	movq	%rsp, %rsi
	addq	$-16, %rsi
	movq	%rsi, %rsp
	movq	(%rcx), %rcx
	movq	%rcx, (%rsi)
	movq	(%rax), %rax
	movq	%rax, 8(%rsi)
	leaq	__anon_val_21(%rip), %rdi
	movl	$2, %edx
	movl	$1, %ecx
	callq	rt_value_closure@PLT
	movq	-88(%rbp), %rcx
	movq	%rax, %rdx
	movq	-40(%rbp), %rax
	movq	%rdx, -80(%rbp)
	movq	%rdx, (%rcx)
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_Skip_0@PLT
	movq	-80(%rbp), %rdi
	movq	%rax, %rsi
	callq	__impl_Functor_Coll_map@PLT
	movq	%rax, %rdi
	callq	Data_Sequence_Producer__Skip@PLT
	movq	%rax, -72(%rbp)
	jmp	.LBB55_4
.LBB55_7:
	movq	-40(%rbp), %rax
	movq	-56(%rbp), %rcx
	movq	(%rcx), %rcx
	movq	%rcx, -104(%rbp)
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_Yield_1@PLT
	movq	-56(%rbp), %rcx
	movq	-48(%rbp), %rdx
	movq	%rax, %rsi
	movq	-40(%rbp), %rax
	movq	%rsi, -96(%rbp)
	movq	(%rcx), %rcx
	movq	%rcx, -120(%rbp)
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -112(%rbp)
	movq	%rcx, %rsp
	movq	(%rdx), %rdx
	movq	%rdx, (%rcx)
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_Yield_0@PLT
	movq	-120(%rbp), %rdi
	movq	-112(%rbp), %rdx
	movq	%rax, 8(%rdx)
	movl	$2, %esi
	callq	rt_closure_calln@PLT
	movq	-104(%rbp), %rdi
	movq	-96(%rbp), %rsi
	movq	%rax, %rdx
	callq	"scan-yield"
	movq	%rax, -72(%rbp)
	jmp	.LBB55_4
.LBB55_8:
	callq	rt_profile_call_exit@PLT
.LBB55_9:
	movq	-64(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end55:
	.size	"scan-more-next", .Lfunc_end55-"scan-more-next"
	.cfi_endproc

	.prefalign	4, .Lfunc_end56, nop
	.type	"scan-yield",@function
"scan-yield":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$64, %rsp
	movq	%rdi, -24(%rbp)
	movq	%rsi, -16(%rbp)
	movq	%rdx, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB56_2
	leaq	.Lprofile_name.158(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB56_2:
	callq	__monad_live_checkpoint@PLT
	movq	-24(%rbp), %rdi
	movq	-16(%rbp), %rdx
	movq	-8(%rbp), %rsi
	movq	%rsp, %rax
	movq	%rax, %rcx
	addq	$-16, %rcx
	movq	%rcx, %rsp
	movq	%rdi, -16(%rax)
	movq	%rsp, %rax
	movq	%rax, %rdi
	addq	$-16, %rdi
	movq	%rdi, -48(%rbp)
	movq	%rdi, %rsp
	movq	%rdx, -16(%rax)
	movq	%rsp, %rdx
	movq	%rdx, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rsi, -16(%rdx)
	movq	-16(%rdx), %rdx
	movq	%rdx, -40(%rbp)
	movq	%rsp, %rdx
	movq	%rdx, %rsi
	addq	$-16, %rsi
	movq	%rsi, -56(%rbp)
	movq	%rsi, %rsp
	movq	$0, -16(%rdx)
	movq	%rsp, %rsi
	addq	$-16, %rsi
	movq	%rsi, %rsp
	movq	(%rcx), %rcx
	movq	%rcx, (%rsi)
	movq	(%rax), %rax
	movq	%rax, 8(%rsi)
	leaq	__anon_val_22(%rip), %rdi
	movl	$2, %edx
	movl	$1, %ecx
	callq	rt_value_closure@PLT
	movq	-56(%rbp), %rcx
	movq	%rax, %rdi
	movq	-48(%rbp), %rax
	movq	%rdi, (%rcx)
	movq	(%rax), %rsi
	callq	__impl_Functor_Coll_map@PLT
	movq	-40(%rbp), %rdi
	movq	%rax, %rsi
	callq	Data_Sequence_Producer__Yield@PLT
	movq	%rax, -32(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB56_4
	callq	rt_profile_call_exit@PLT
.LBB56_4:
	movq	-32(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end56:
	.size	"scan-yield", .Lfunc_end56-"scan-yield"
	.cfi_endproc

	.prefalign	4, .Lfunc_end57, nop
	.type	"scan-transition",@function
"scan-transition":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$64, %rsp
	movq	%rdi, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB57_2
	leaq	.Lprofile_name.160(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB57_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, -24(%rbp)
	movq	%rdx, %rsp
	movq	%rcx, -16(%rax)
	movq	-16(%rax), %rax
	movslq	(%rax), %rax
	movq	%rax, -16(%rbp)
	testq	%rax, %rax
	je	.LBB57_5
	jmp	.LBB57_9
.LBB57_9:
	movq	-16(%rbp), %rax
	subq	$1, %rax
	je	.LBB57_6
	jmp	.LBB57_3
.LBB57_3:
	leaq	.Lerr_file.162(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.161(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB57_4:
	movq	-40(%rbp), %rax
	movq	%rax, -32(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB57_7
	jmp	.LBB57_8
.LBB57_5:
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	callq	__field_ScanSeed_1@PLT
	movq	%rax, %rdi
	callq	rt_value_int@PLT
	movq	%rax, %rdi
	xorl	%eax, %eax
	movl	%eax, %esi
	callq	Data_Sequence_Producer__Yield@PLT
	movq	%rax, -40(%rbp)
	jmp	.LBB57_4
.LBB57_6:
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	callq	__field_ScanMore_0@PLT
	movq	%rax, %rcx
	movq	-24(%rbp), %rax
	movq	%rcx, -56(%rbp)
	movq	(%rax), %rdi
	callq	__field_ScanMore_1@PLT
	movq	%rax, %rdi
	callq	rt_value_int@PLT
	movq	%rax, %rcx
	movq	-24(%rbp), %rax
	movq	%rcx, -48(%rbp)
	movq	(%rax), %rdi
	callq	__field_ScanMore_2@PLT
	movq	%rax, %rdi
	callq	"advance-producer"
	movq	-56(%rbp), %rdi
	movq	-48(%rbp), %rsi
	movq	%rax, %rdx
	callq	"scan-more-next"
	movq	%rax, -40(%rbp)
	jmp	.LBB57_4
.LBB57_7:
	callq	rt_profile_call_exit@PLT
.LBB57_8:
	movq	-32(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end57:
	.size	"scan-transition", .Lfunc_end57-"scan-transition"
	.cfi_endproc

	.globl	"Data_Sequence_Producer__scan-producer"
	.prefalign	4, .Lfunc_end58, nop
	.type	"Data_Sequence_Producer__scan-producer",@function
"Data_Sequence_Producer__scan-producer":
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
	je	.LBB58_2
	leaq	.Lprofile_name.163(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB58_2:
	callq	__monad_live_checkpoint@PLT
	movq	-24(%rbp), %rsi
	movq	-16(%rbp), %rdx
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	movq	%rax, %rdi
	addq	$-16, %rdi
	movq	%rdi, -72(%rbp)
	movq	%rdi, %rsp
	movq	%rsi, -16(%rax)
	movq	%rsp, %rax
	movq	%rax, %rsi
	addq	$-16, %rsi
	movq	%rsi, -64(%rbp)
	movq	%rsi, %rsp
	movq	%rdx, -16(%rax)
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, -48(%rbp)
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	leaq	__tramp_9(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %esi
	xorl	%edx, %edx
	movl	$1, %ecx
	leaq	.Lfn_name.164(%rip), %r8
	callq	rt_value_closure_named@PLT
	movq	-72(%rbp), %rcx
	movq	%rax, %rdx
	movq	-64(%rbp), %rax
	movq	%rdx, -40(%rbp)
	movq	(%rcx), %rcx
	movq	%rcx, -56(%rbp)
	movq	(%rax), %rdi
	callq	rt_unbox_int@PLT
	movq	-56(%rbp), %rdi
	movq	%rax, %rsi
	movq	-48(%rbp), %rax
	movq	(%rax), %rdx
	callq	ScanSeed@PLT
	movq	-40(%rbp), %rdi
	movq	%rax, %rsi
	callq	Data_Sequence_Producer__ProducerState@PLT
	movq	%rax, -32(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB58_4
	callq	rt_profile_call_exit@PLT
.LBB58_4:
	movq	-32(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end58:
	.size	"Data_Sequence_Producer__scan-producer", .Lfunc_end58-"Data_Sequence_Producer__scan-producer"
	.cfi_endproc

	.prefalign	4, .Lfunc_end59, nop
	.type	"enumerate-next",@function
"enumerate-next":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$128, %rsp
	movq	%rdi, -16(%rbp)
	movq	%rsi, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB59_2
	leaq	.Lprofile_name.165(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB59_2:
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
	movq	-16(%rax), %rax
	movslq	(%rax), %rax
	movq	%rax, -24(%rbp)
	testq	%rax, %rax
	je	.LBB59_5
	jmp	.LBB59_10
.LBB59_10:
	movq	-24(%rbp), %rax
	subq	$1, %rax
	je	.LBB59_6
	jmp	.LBB59_11
.LBB59_11:
	movq	-24(%rbp), %rax
	subq	$2, %rax
	je	.LBB59_7
	jmp	.LBB59_3
.LBB59_3:
	leaq	.Lerr_file.169(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.168(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB59_4:
	movq	-56(%rbp), %rax
	movq	%rax, -48(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB59_8
	jmp	.LBB59_9
.LBB59_5:
	callq	Data_Sequence_Producer__Stop@PLT
	movq	%rax, -56(%rbp)
	jmp	.LBB59_4
.LBB59_6:
	movq	-40(%rbp), %rax
	movq	%rsp, %rcx
	movq	%rcx, %rdx
	addq	$-16, %rdx
	movq	%rdx, -72(%rbp)
	movq	%rdx, %rsp
	movq	$0, -16(%rcx)
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -80(%rbp)
	movq	%rcx, %rsp
	movq	(%rax), %rdi
	callq	rt_value_int@PLT
	movq	-80(%rbp), %rsi
	movq	%rax, (%rsi)
	leaq	__anon_val_23(%rip), %rdi
	movl	$1, %ecx
	movl	%ecx, %edx
	callq	rt_value_closure@PLT
	movq	-72(%rbp), %rcx
	movq	%rax, %rdx
	movq	-32(%rbp), %rax
	movq	%rdx, -64(%rbp)
	movq	%rdx, (%rcx)
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_Skip_0@PLT
	movq	-64(%rbp), %rdi
	movq	%rax, %rsi
	callq	__impl_Functor_Coll_map@PLT
	movq	%rax, %rdi
	callq	Data_Sequence_Producer__Skip@PLT
	movq	%rax, -56(%rbp)
	jmp	.LBB59_4
.LBB59_7:
	callq	rt_list_new@PLT
	movq	%rax, %rcx
	movq	-40(%rbp), %rax
	movq	%rcx, -120(%rbp)
	movq	(%rax), %rdi
	callq	rt_value_int@PLT
	movq	-120(%rbp), %rdi
	movq	%rax, %rsi
	callq	rt_list_append@PLT
	movq	-32(%rbp), %rax
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_Yield_0@PLT
	movq	-120(%rbp), %rdi
	movq	%rax, %rsi
	callq	rt_list_append@PLT
	movq	-120(%rbp), %rdi
	callq	rt_value_list@PLT
	movq	%rax, %rcx
	movq	-40(%rbp), %rax
	movq	%rcx, -88(%rbp)
	movq	%rsp, %rcx
	movq	%rcx, %rdx
	addq	$-16, %rdx
	movq	%rdx, -104(%rbp)
	movq	%rdx, %rsp
	movq	$0, -16(%rcx)
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -112(%rbp)
	movq	%rcx, %rsp
	movq	(%rax), %rdi
	callq	rt_value_int@PLT
	movq	-112(%rbp), %rsi
	movq	%rax, (%rsi)
	leaq	__anon_val_24(%rip), %rdi
	movl	$1, %ecx
	movl	%ecx, %edx
	callq	rt_value_closure@PLT
	movq	-104(%rbp), %rcx
	movq	%rax, %rdx
	movq	-32(%rbp), %rax
	movq	%rdx, -96(%rbp)
	movq	%rdx, (%rcx)
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_Yield_1@PLT
	movq	-96(%rbp), %rdi
	movq	%rax, %rsi
	callq	__impl_Functor_Coll_map@PLT
	movq	-88(%rbp), %rdi
	movq	%rax, %rsi
	callq	Data_Sequence_Producer__Yield@PLT
	movq	%rax, -56(%rbp)
	jmp	.LBB59_4
.LBB59_8:
	callq	rt_profile_call_exit@PLT
.LBB59_9:
	movq	-48(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end59:
	.size	"enumerate-next", .Lfunc_end59-"enumerate-next"
	.cfi_endproc

	.prefalign	4, .Lfunc_end60, nop
	.type	"enumerate-transition",@function
"enumerate-transition":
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
	je	.LBB60_2
	leaq	.Lprofile_name.170(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB60_2:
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
	je	.LBB60_5
	jmp	.LBB60_3
.LBB60_3:
	leaq	.Lerr_file.172(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.171(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB60_4:
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB60_6
	jmp	.LBB60_7
.LBB60_5:
	movq	-16(%rbp), %rax
	movq	(%rax), %rdi
	callq	__field_EnumerateState_0@PLT
	movq	%rax, %rcx
	movq	-16(%rbp), %rax
	movq	%rcx, -32(%rbp)
	movq	(%rax), %rdi
	callq	__field_EnumerateState_1@PLT
	movq	%rax, %rdi
	callq	"advance-producer"
	movq	-32(%rbp), %rdi
	movq	%rax, %rsi
	callq	"enumerate-next"
	movq	%rax, -24(%rbp)
	jmp	.LBB60_4
.LBB60_6:
	callq	rt_profile_call_exit@PLT
.LBB60_7:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end60:
	.size	"enumerate-transition", .Lfunc_end60-"enumerate-transition"
	.cfi_endproc

	.globl	"Data_Sequence_Producer__enumerate-producer"
	.prefalign	4, .Lfunc_end61, nop
	.type	"Data_Sequence_Producer__enumerate-producer",@function
"Data_Sequence_Producer__enumerate-producer":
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
	je	.LBB61_2
	leaq	.Lprofile_name.173(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB61_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, -32(%rbp)
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	leaq	__tramp_10(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %esi
	xorl	%edx, %edx
	movl	$1, %ecx
	leaq	.Lfn_name.174(%rip), %r8
	callq	rt_value_closure_named@PLT
	movq	%rax, %rcx
	movq	-32(%rbp), %rax
	movq	%rcx, -24(%rbp)
	movq	(%rax), %rsi
	xorl	%eax, %eax
	movl	%eax, %edi
	callq	EnumerateState@PLT
	movq	-24(%rbp), %rdi
	movq	%rax, %rsi
	callq	Data_Sequence_Producer__ProducerState@PLT
	movq	%rax, -16(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB61_4
	callq	rt_profile_call_exit@PLT
.LBB61_4:
	movq	-16(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end61:
	.size	"Data_Sequence_Producer__enumerate-producer", .Lfunc_end61-"Data_Sequence_Producer__enumerate-producer"
	.cfi_endproc

	.prefalign	4, .Lfunc_end62, nop
	.type	"first-value-next",@function
"first-value-next":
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
	je	.LBB62_2
	leaq	.Lprofile_name.175(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB62_2:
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
	movq	-16(%rax), %rax
	movslq	(%rax), %rax
	movq	%rax, -24(%rbp)
	testq	%rax, %rax
	je	.LBB62_5
	jmp	.LBB62_10
.LBB62_10:
	movq	-24(%rbp), %rax
	subq	$1, %rax
	je	.LBB62_6
	jmp	.LBB62_11
.LBB62_11:
	movq	-24(%rbp), %rax
	subq	$2, %rax
	je	.LBB62_7
	jmp	.LBB62_3
.LBB62_3:
	leaq	.Lerr_file.179(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.178(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB62_4:
	movq	-56(%rbp), %rax
	movq	%rax, -48(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB62_8
	jmp	.LBB62_9
.LBB62_5:
	callq	Data_Sequence_Producer__Stop@PLT
	movq	%rax, -56(%rbp)
	jmp	.LBB62_4
.LBB62_6:
	movq	-40(%rbp), %rax
	movq	%rsp, %rcx
	movq	%rcx, %rdx
	addq	$-16, %rdx
	movq	%rdx, -72(%rbp)
	movq	%rdx, %rsp
	movq	$0, -16(%rcx)
	movq	%rsp, %rsi
	addq	$-16, %rsi
	movq	%rsi, %rsp
	movq	(%rax), %rax
	movq	%rax, (%rsi)
	leaq	__anon_val_25(%rip), %rdi
	movl	$1, %ecx
	movl	%ecx, %edx
	callq	rt_value_closure@PLT
	movq	-72(%rbp), %rcx
	movq	%rax, %rdx
	movq	-32(%rbp), %rax
	movq	%rdx, -64(%rbp)
	movq	%rdx, (%rcx)
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_Skip_0@PLT
	movq	-64(%rbp), %rdi
	movq	%rax, %rsi
	callq	__impl_Functor_Coll_map@PLT
	movq	%rax, %rdi
	callq	Data_Sequence_Producer__Skip@PLT
	movq	%rax, -56(%rbp)
	jmp	.LBB62_4
.LBB62_7:
	movq	-32(%rbp), %rax
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_Yield_0@PLT
	movq	%rax, %rcx
	movq	-40(%rbp), %rax
	movq	%rcx, -80(%rbp)
	movq	%rsp, %rcx
	movq	%rcx, %rdx
	addq	$-16, %rdx
	movq	%rdx, -96(%rbp)
	movq	%rdx, %rsp
	movq	$0, -16(%rcx)
	movq	%rsp, %rsi
	addq	$-16, %rsi
	movq	%rsi, %rsp
	movq	(%rax), %rax
	movq	%rax, (%rsi)
	leaq	__anon_val_26(%rip), %rdi
	movl	$1, %ecx
	movl	%ecx, %edx
	callq	rt_value_closure@PLT
	movq	-96(%rbp), %rcx
	movq	%rax, %rdx
	movq	-32(%rbp), %rax
	movq	%rdx, -88(%rbp)
	movq	%rdx, (%rcx)
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_Yield_1@PLT
	movq	-88(%rbp), %rdi
	movq	%rax, %rsi
	callq	__impl_Functor_Coll_map@PLT
	movq	-80(%rbp), %rdi
	movq	%rax, %rsi
	callq	Data_Sequence_Producer__Yield@PLT
	movq	%rax, -56(%rbp)
	jmp	.LBB62_4
.LBB62_8:
	callq	rt_profile_call_exit@PLT
.LBB62_9:
	movq	-48(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end62:
	.size	"first-value-next", .Lfunc_end62-"first-value-next"
	.cfi_endproc

	.prefalign	4, .Lfunc_end63, nop
	.type	"need-value-next",@function
"need-value-next":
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
	je	.LBB63_2
	leaq	.Lprofile_name.180(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB63_2:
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
	movq	-16(%rax), %rax
	movslq	(%rax), %rax
	movq	%rax, -24(%rbp)
	testq	%rax, %rax
	je	.LBB63_5
	jmp	.LBB63_10
.LBB63_10:
	movq	-24(%rbp), %rax
	subq	$1, %rax
	je	.LBB63_6
	jmp	.LBB63_11
.LBB63_11:
	movq	-24(%rbp), %rax
	subq	$2, %rax
	je	.LBB63_7
	jmp	.LBB63_3
.LBB63_3:
	leaq	.Lerr_file.183(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.182(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB63_4:
	movq	-56(%rbp), %rax
	movq	%rax, -48(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB63_8
	jmp	.LBB63_9
.LBB63_5:
	callq	Data_Sequence_Producer__Stop@PLT
	movq	%rax, -56(%rbp)
	jmp	.LBB63_4
.LBB63_6:
	movq	-40(%rbp), %rax
	movq	%rsp, %rcx
	movq	%rcx, %rdx
	addq	$-16, %rdx
	movq	%rdx, -72(%rbp)
	movq	%rdx, %rsp
	movq	$0, -16(%rcx)
	movq	%rsp, %rsi
	addq	$-16, %rsi
	movq	%rsi, %rsp
	movq	(%rax), %rax
	movq	%rax, (%rsi)
	leaq	__anon_val_27(%rip), %rdi
	movl	$1, %ecx
	movl	%ecx, %edx
	callq	rt_value_closure@PLT
	movq	-72(%rbp), %rcx
	movq	%rax, %rdx
	movq	-32(%rbp), %rax
	movq	%rdx, -64(%rbp)
	movq	%rdx, (%rcx)
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_Skip_0@PLT
	movq	-64(%rbp), %rdi
	movq	%rax, %rsi
	callq	__impl_Functor_Coll_map@PLT
	movq	%rax, %rdi
	callq	Data_Sequence_Producer__Skip@PLT
	movq	%rax, -56(%rbp)
	jmp	.LBB63_4
.LBB63_7:
	movq	-40(%rbp), %rax
	movq	(%rax), %rdi
	xorl	%eax, %eax
	movl	%eax, %esi
	callq	Data_Sequence_Producer__Yield@PLT
	movq	%rax, -56(%rbp)
	jmp	.LBB63_4
.LBB63_8:
	callq	rt_profile_call_exit@PLT
.LBB63_9:
	movq	-48(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end63:
	.size	"need-value-next", .Lfunc_end63-"need-value-next"
	.cfi_endproc

	.prefalign	4, .Lfunc_end64, nop
	.type	"intersperse-transition",@function
"intersperse-transition":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$80, %rsp
	movq	%rdi, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB64_2
	leaq	.Lprofile_name.184(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB64_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, -24(%rbp)
	movq	%rdx, %rsp
	movq	%rcx, -16(%rax)
	movq	-16(%rax), %rax
	movslq	(%rax), %rax
	movq	%rax, -16(%rbp)
	testq	%rax, %rax
	je	.LBB64_5
	jmp	.LBB64_10
.LBB64_10:
	movq	-16(%rbp), %rax
	subq	$1, %rax
	je	.LBB64_6
	jmp	.LBB64_11
.LBB64_11:
	movq	-16(%rbp), %rax
	subq	$2, %rax
	je	.LBB64_7
	jmp	.LBB64_3
.LBB64_3:
	leaq	.Lerr_file.187(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.186(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB64_4:
	movq	-40(%rbp), %rax
	movq	%rax, -32(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB64_8
	jmp	.LBB64_9
.LBB64_5:
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	callq	__field_FirstValue_0@PLT
	movq	%rax, %rcx
	movq	-24(%rbp), %rax
	movq	%rcx, -48(%rbp)
	movq	(%rax), %rdi
	callq	__field_FirstValue_1@PLT
	movq	%rax, %rdi
	callq	"advance-producer"
	movq	-48(%rbp), %rdi
	movq	%rax, %rsi
	callq	"first-value-next"
	movq	%rax, -40(%rbp)
	jmp	.LBB64_4
.LBB64_6:
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	callq	__field_NeedValue_0@PLT
	movq	%rax, %rcx
	movq	-24(%rbp), %rax
	movq	%rcx, -56(%rbp)
	movq	(%rax), %rdi
	callq	__field_NeedValue_1@PLT
	movq	%rax, %rdi
	callq	"advance-producer"
	movq	-56(%rbp), %rdi
	movq	%rax, %rsi
	callq	"need-value-next"
	movq	%rax, -40(%rbp)
	jmp	.LBB64_4
.LBB64_7:
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	callq	__field_BufferedValue_1@PLT
	movq	%rax, %rcx
	movq	-24(%rbp), %rax
	movq	%rcx, -64(%rbp)
	movq	%rsp, %rcx
	movq	%rcx, %rdx
	addq	$-16, %rdx
	movq	%rdx, -80(%rbp)
	movq	%rdx, %rsp
	movq	$0, -16(%rcx)
	movq	%rsp, %rsi
	addq	$-16, %rsi
	movq	%rsi, %rsp
	movq	(%rax), %rax
	movq	%rax, (%rsi)
	leaq	__anon_val_28(%rip), %rdi
	movl	$1, %ecx
	movl	%ecx, %edx
	callq	rt_value_closure@PLT
	movq	-80(%rbp), %rcx
	movq	%rax, %rdx
	movq	-24(%rbp), %rax
	movq	%rdx, -72(%rbp)
	movq	%rdx, (%rcx)
	movq	(%rax), %rdi
	callq	__field_BufferedValue_2@PLT
	movq	-72(%rbp), %rdi
	movq	%rax, %rsi
	callq	__impl_Functor_Coll_map@PLT
	movq	-64(%rbp), %rdi
	movq	%rax, %rsi
	callq	Data_Sequence_Producer__Yield@PLT
	movq	%rax, -40(%rbp)
	jmp	.LBB64_4
.LBB64_8:
	callq	rt_profile_call_exit@PLT
.LBB64_9:
	movq	-32(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end64:
	.size	"intersperse-transition", .Lfunc_end64-"intersperse-transition"
	.cfi_endproc

	.globl	"Data_Sequence_Producer__intersperse-producer"
	.prefalign	4, .Lfunc_end65, nop
	.type	"Data_Sequence_Producer__intersperse-producer",@function
"Data_Sequence_Producer__intersperse-producer":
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
	je	.LBB65_2
	leaq	.Lprofile_name.188(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB65_2:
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
	leaq	__tramp_11(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %esi
	xorl	%edx, %edx
	movl	$1, %ecx
	leaq	.Lfn_name.189(%rip), %r8
	callq	rt_value_closure_named@PLT
	movq	-48(%rbp), %rcx
	movq	%rax, %rdx
	movq	-40(%rbp), %rax
	movq	%rdx, -32(%rbp)
	movq	(%rcx), %rdi
	movq	(%rax), %rsi
	callq	FirstValue@PLT
	movq	-32(%rbp), %rdi
	movq	%rax, %rsi
	callq	Data_Sequence_Producer__ProducerState@PLT
	movq	%rax, -24(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB65_4
	callq	rt_profile_call_exit@PLT
.LBB65_4:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end65:
	.size	"Data_Sequence_Producer__intersperse-producer", .Lfunc_end65-"Data_Sequence_Producer__intersperse-producer"
	.cfi_endproc

	.globl	Data_Sequence_Producer__Stop
	.prefalign	4, .Lfunc_end66, nop
	.type	Data_Sequence_Producer__Stop,@function
Data_Sequence_Producer__Stop:
	.cfi_startproc
	pushq	%rax
	.cfi_def_cfa_offset 16
	xorl	%eax, %eax
	movl	%eax, %edi
	addq	$24, %rdi
	callq	malloc@PLT
	movl	$0, (%rax)
	popq	%rcx
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end66:
	.size	Data_Sequence_Producer__Stop, .Lfunc_end66-Data_Sequence_Producer__Stop
	.cfi_endproc

	.globl	Data_Sequence_Producer__Skip
	.prefalign	4, .Lfunc_end67, nop
	.type	Data_Sequence_Producer__Skip,@function
Data_Sequence_Producer__Skip:
	.cfi_startproc
	pushq	%rax
	.cfi_def_cfa_offset 16
	movq	%rdi, (%rsp)
	xorl	%eax, %eax
	movl	%eax, %edi
	addq	$24, %rdi
	callq	malloc@PLT
	movq	(%rsp), %rdi
	movl	$1, (%rax)
	movq	%rdi, 8(%rax)
	popq	%rcx
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end67:
	.size	Data_Sequence_Producer__Skip, .Lfunc_end67-Data_Sequence_Producer__Skip
	.cfi_endproc

	.weak	Data_Sequence_Producer____field_Skip_0
	.prefalign	4, .Lfunc_end68, nop
	.type	Data_Sequence_Producer____field_Skip_0,@function
Data_Sequence_Producer____field_Skip_0:
	.cfi_startproc
	movq	8(%rdi), %rax
	retq
.Lfunc_end68:
	.size	Data_Sequence_Producer____field_Skip_0, .Lfunc_end68-Data_Sequence_Producer____field_Skip_0
	.cfi_endproc

	.globl	Data_Sequence_Producer__Yield
	.prefalign	4, .Lfunc_end69, nop
	.type	Data_Sequence_Producer__Yield,@function
Data_Sequence_Producer__Yield:
	.cfi_startproc
	subq	$24, %rsp
	.cfi_def_cfa_offset 32
	movq	%rdi, 8(%rsp)
	movq	%rsi, 16(%rsp)
	xorl	%eax, %eax
	movl	%eax, %edi
	addq	$24, %rdi
	callq	malloc@PLT
	movq	8(%rsp), %rdi
	movq	16(%rsp), %rsi
	movl	$2, (%rax)
	movq	%rdi, 8(%rax)
	movq	%rsi, 16(%rax)
	addq	$24, %rsp
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end69:
	.size	Data_Sequence_Producer__Yield, .Lfunc_end69-Data_Sequence_Producer__Yield
	.cfi_endproc

	.weak	Data_Sequence_Producer____field_Yield_0
	.prefalign	4, .Lfunc_end70, nop
	.type	Data_Sequence_Producer____field_Yield_0,@function
Data_Sequence_Producer____field_Yield_0:
	.cfi_startproc
	movq	8(%rdi), %rax
	retq
.Lfunc_end70:
	.size	Data_Sequence_Producer____field_Yield_0, .Lfunc_end70-Data_Sequence_Producer____field_Yield_0
	.cfi_endproc

	.weak	Data_Sequence_Producer____field_Yield_1
	.prefalign	4, .Lfunc_end71, nop
	.type	Data_Sequence_Producer____field_Yield_1,@function
Data_Sequence_Producer____field_Yield_1:
	.cfi_startproc
	movq	16(%rdi), %rax
	retq
.Lfunc_end71:
	.size	Data_Sequence_Producer____field_Yield_1, .Lfunc_end71-Data_Sequence_Producer____field_Yield_1
	.cfi_endproc

	.globl	Data_Sequence_Producer__ProducerState
	.prefalign	4, .Lfunc_end72, nop
	.type	Data_Sequence_Producer__ProducerState,@function
Data_Sequence_Producer__ProducerState:
	.cfi_startproc
	subq	$24, %rsp
	.cfi_def_cfa_offset 32
	movq	%rdi, 8(%rsp)
	movq	%rsi, 16(%rsp)
	xorl	%eax, %eax
	movl	%eax, %edi
	addq	$24, %rdi
	callq	malloc@PLT
	movq	8(%rsp), %rdi
	movq	16(%rsp), %rsi
	movl	$0, (%rax)
	movq	%rdi, 8(%rax)
	movq	%rsi, 16(%rax)
	addq	$24, %rsp
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end72:
	.size	Data_Sequence_Producer__ProducerState, .Lfunc_end72-Data_Sequence_Producer__ProducerState
	.cfi_endproc

	.weak	Data_Sequence_Producer____field_ProducerState_0
	.prefalign	4, .Lfunc_end73, nop
	.type	Data_Sequence_Producer____field_ProducerState_0,@function
Data_Sequence_Producer____field_ProducerState_0:
	.cfi_startproc
	movq	8(%rdi), %rax
	retq
.Lfunc_end73:
	.size	Data_Sequence_Producer____field_ProducerState_0, .Lfunc_end73-Data_Sequence_Producer____field_ProducerState_0
	.cfi_endproc

	.weak	Data_Sequence_Producer____field_ProducerState_1
	.prefalign	4, .Lfunc_end74, nop
	.type	Data_Sequence_Producer____field_ProducerState_1,@function
Data_Sequence_Producer____field_ProducerState_1:
	.cfi_startproc
	movq	16(%rdi), %rax
	retq
.Lfunc_end74:
	.size	Data_Sequence_Producer____field_ProducerState_1, .Lfunc_end74-Data_Sequence_Producer____field_ProducerState_1
	.cfi_endproc

	.prefalign	4, .Lfunc_end75, nop
	.type	__anon_val_1,@function
__anon_val_1:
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
	je	.LBB75_2
	leaq	.Lprofile_name.15(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB75_2:
	callq	__monad_live_checkpoint@PLT
	movq	-16(%rbp), %rsi
	leaq	__anon_val_1(%rip), %rdi
	movl	$1, %ecx
	movl	%ecx, %edx
	callq	rt_value_closure@PLT
	movq	-8(%rbp), %rcx
	movq	%rax, %rsi
	movq	-16(%rbp), %rax
	movq	%rsp, %rdx
	movq	%rdx, %rdi
	addq	$-16, %rdi
	movq	%rdi, %rsp
	movq	%rsi, -16(%rdx)
	movq	(%rcx), %rdx
	movq	%rsp, %rcx
	movq	%rcx, %rsi
	addq	$-16, %rsi
	movq	%rsi, -32(%rbp)
	movq	%rsi, %rsp
	movq	%rdx, -16(%rcx)
	movq	(%rax), %rcx
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_ProducerState_0@PLT
	movq	%rax, %rdi
	movq	-32(%rbp), %rax
	movq	(%rax), %rsi
	callq	Data_Sequence_Producer__ProducerState@PLT
	movq	%rax, %rdi
	callq	rt_value_opaque@PLT
	movq	%rax, -24(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB75_4
	callq	rt_profile_call_exit@PLT
.LBB75_4:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end75:
	.size	__anon_val_1, .Lfunc_end75-__anon_val_1
	.cfi_endproc

	.globl	NoObservation
	.prefalign	4, .Lfunc_end76, nop
	.type	NoObservation,@function
NoObservation:
	.cfi_startproc
	pushq	%rax
	.cfi_def_cfa_offset 16
	movb	%dil, %al
	movb	%al, 7(%rsp)
	xorl	%eax, %eax
	movl	%eax, %edi
	addq	$24, %rdi
	callq	malloc@PLT
	movb	7(%rsp), %cl
	movl	$0, (%rax)
	andb	$1, %cl
	movb	%cl, 8(%rax)
	popq	%rcx
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end76:
	.size	NoObservation, .Lfunc_end76-NoObservation
	.cfi_endproc

	.weak	__field_NoObservation_0
	.prefalign	4, .Lfunc_end77, nop
	.type	__field_NoObservation_0,@function
__field_NoObservation_0:
	.cfi_startproc
	movb	8(%rdi), %al
	retq
.Lfunc_end77:
	.size	__field_NoObservation_0, .Lfunc_end77-__field_NoObservation_0
	.cfi_endproc

	.globl	Observed
	.prefalign	4, .Lfunc_end78, nop
	.type	Observed,@function
Observed:
	.cfi_startproc
	subq	$24, %rsp
	.cfi_def_cfa_offset 32
	movq	%rdi, 8(%rsp)
	movq	%rsi, 16(%rsp)
	xorl	%eax, %eax
	movl	%eax, %edi
	addq	$24, %rdi
	callq	malloc@PLT
	movq	8(%rsp), %rdi
	movq	16(%rsp), %rsi
	movl	$1, (%rax)
	movq	%rdi, 8(%rax)
	movq	%rsi, 16(%rax)
	addq	$24, %rsp
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end78:
	.size	Observed, .Lfunc_end78-Observed
	.cfi_endproc

	.weak	__field_Observed_0
	.prefalign	4, .Lfunc_end79, nop
	.type	__field_Observed_0,@function
__field_Observed_0:
	.cfi_startproc
	movq	8(%rdi), %rax
	retq
.Lfunc_end79:
	.size	__field_Observed_0, .Lfunc_end79-__field_Observed_0
	.cfi_endproc

	.weak	__field_Observed_1
	.prefalign	4, .Lfunc_end80, nop
	.type	__field_Observed_1,@function
__field_Observed_1:
	.cfi_startproc
	movq	16(%rdi), %rax
	retq
.Lfunc_end80:
	.size	__field_Observed_1, .Lfunc_end80-__field_Observed_1
	.cfi_endproc

	.globl	__curry_Data.Sequence.Producer_0
	.prefalign	4, .Lfunc_end81, nop
	.type	__curry_Data.Sequence.Producer_0,@function
__curry_Data.Sequence.Producer_0:
	.cfi_startproc
	pushq	%rax
	.cfi_def_cfa_offset 16
	movq	%rdi, %rax
	movq	(%rax), %rdi
	movq	8(%rax), %rsi
	movq	(%rdx), %rdx
	callq	"filter-transition"
	popq	%rcx
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end81:
	.size	__curry_Data.Sequence.Producer_0, .Lfunc_end81-__curry_Data.Sequence.Producer_0
	.cfi_endproc

	.globl	TakeState
	.prefalign	4, .Lfunc_end82, nop
	.type	TakeState,@function
TakeState:
	.cfi_startproc
	subq	$24, %rsp
	.cfi_def_cfa_offset 32
	movq	%rdi, (%rsp)
	movq	%rsi, 8(%rsp)
	movq	%rdx, 16(%rsp)
	xorl	%eax, %eax
	movl	%eax, %edi
	addq	$32, %rdi
	callq	malloc@PLT
	movq	(%rsp), %rdi
	movq	8(%rsp), %rsi
	movq	16(%rsp), %rdx
	movl	$0, (%rax)
	movq	%rdi, 8(%rax)
	movq	%rsi, 16(%rax)
	movq	%rdx, 24(%rax)
	addq	$24, %rsp
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end82:
	.size	TakeState, .Lfunc_end82-TakeState
	.cfi_endproc

	.weak	__field_TakeState_0
	.prefalign	4, .Lfunc_end83, nop
	.type	__field_TakeState_0,@function
__field_TakeState_0:
	.cfi_startproc
	movq	8(%rdi), %rax
	retq
.Lfunc_end83:
	.size	__field_TakeState_0, .Lfunc_end83-__field_TakeState_0
	.cfi_endproc

	.weak	__field_TakeState_1
	.prefalign	4, .Lfunc_end84, nop
	.type	__field_TakeState_1,@function
__field_TakeState_1:
	.cfi_startproc
	movq	16(%rdi), %rax
	retq
.Lfunc_end84:
	.size	__field_TakeState_1, .Lfunc_end84-__field_TakeState_1
	.cfi_endproc

	.weak	__field_TakeState_2
	.prefalign	4, .Lfunc_end85, nop
	.type	__field_TakeState_2,@function
__field_TakeState_2:
	.cfi_startproc
	movq	24(%rdi), %rax
	retq
.Lfunc_end85:
	.size	__field_TakeState_2, .Lfunc_end85-__field_TakeState_2
	.cfi_endproc

	.prefalign	4, .Lfunc_end86, nop
	.type	__anon_val_2,@function
__anon_val_2:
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
	je	.LBB86_2
	leaq	.Lprofile_name.33(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB86_2:
	callq	__monad_live_checkpoint@PLT
	movq	-16(%rbp), %rsi
	leaq	__anon_val_2(%rip), %rdi
	movl	$2, %edx
	movl	$1, %ecx
	callq	rt_value_closure@PLT
	movq	-8(%rbp), %rcx
	movq	%rax, %rsi
	movq	-16(%rbp), %rax
	movq	%rsp, %rdx
	movq	%rdx, %rdi
	addq	$-16, %rdi
	movq	%rdi, %rsp
	movq	%rsi, -16(%rdx)
	movq	(%rcx), %rdx
	movq	%rsp, %rcx
	movq	%rcx, %rsi
	addq	$-16, %rsi
	movq	%rsi, -32(%rbp)
	movq	%rsi, %rsp
	movq	%rdx, -16(%rcx)
	movq	(%rax), %rdi
	callq	rt_unbox_int@PLT
	movq	-16(%rbp), %rcx
	movq	%rax, %rdi
	movq	-32(%rbp), %rax
	movq	%rsp, %rsi
	movq	%rsi, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movq	%rdi, -16(%rsi)
	movq	8(%rcx), %rsi
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, %rsp
	movq	%rsi, (%rcx)
	movq	(%rdx), %rdi
	movq	(%rcx), %rsi
	movq	(%rax), %rdx
	callq	TakeState@PLT
	movq	%rax, %rdi
	callq	rt_value_opaque@PLT
	movq	%rax, -24(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB86_4
	callq	rt_profile_call_exit@PLT
.LBB86_4:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end86:
	.size	__anon_val_2, .Lfunc_end86-__anon_val_2
	.cfi_endproc

	.prefalign	4, .Lfunc_end87, nop
	.type	__anon_val_3,@function
__anon_val_3:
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
	je	.LBB87_2
	leaq	.Lprofile_name.34(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB87_2:
	callq	__monad_live_checkpoint@PLT
	movq	-16(%rbp), %rsi
	leaq	__anon_val_3(%rip), %rdi
	movl	$2, %edx
	movl	$1, %ecx
	callq	rt_value_closure@PLT
	movq	-8(%rbp), %rcx
	movq	%rax, %rsi
	movq	-16(%rbp), %rax
	movq	%rsp, %rdx
	movq	%rdx, %rdi
	addq	$-16, %rdi
	movq	%rdi, %rsp
	movq	%rsi, -16(%rdx)
	movq	(%rcx), %rdx
	movq	%rsp, %rcx
	movq	%rcx, %rsi
	addq	$-16, %rsi
	movq	%rsi, -32(%rbp)
	movq	%rsi, %rsp
	movq	%rdx, -16(%rcx)
	movq	(%rax), %rdi
	callq	rt_unbox_int@PLT
	movq	-16(%rbp), %rcx
	movq	%rax, %rdi
	movq	-32(%rbp), %rax
	movq	%rsp, %rsi
	movq	%rsi, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movq	%rdi, -16(%rsi)
	movq	8(%rcx), %rsi
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, %rsp
	movq	%rsi, (%rcx)
	movq	(%rdx), %rdi
	subq	$1, %rdi
	movq	(%rcx), %rsi
	movq	(%rax), %rdx
	callq	TakeState@PLT
	movq	%rax, %rdi
	callq	rt_value_opaque@PLT
	movq	%rax, -24(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB87_4
	callq	rt_profile_call_exit@PLT
.LBB87_4:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end87:
	.size	__anon_val_3, .Lfunc_end87-__anon_val_3
	.cfi_endproc

	.prefalign	4, .Lfunc_end88, nop
	.type	__tramp_0,@function
__tramp_0:
	.cfi_startproc
	pushq	%rax
	.cfi_def_cfa_offset 16
	movq	(%rdx), %rdi
	callq	"take-transition"
	popq	%rcx
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end88:
	.size	__tramp_0, .Lfunc_end88-__tramp_0
	.cfi_endproc

	.globl	DropState
	.prefalign	4, .Lfunc_end89, nop
	.type	DropState,@function
DropState:
	.cfi_startproc
	subq	$24, %rsp
	.cfi_def_cfa_offset 32
	movq	%rdi, (%rsp)
	movq	%rsi, 8(%rsp)
	movq	%rdx, 16(%rsp)
	xorl	%eax, %eax
	movl	%eax, %edi
	addq	$32, %rdi
	callq	malloc@PLT
	movq	(%rsp), %rdi
	movq	8(%rsp), %rsi
	movq	16(%rsp), %rdx
	movl	$0, (%rax)
	movq	%rdi, 8(%rax)
	movq	%rsi, 16(%rax)
	movq	%rdx, 24(%rax)
	addq	$24, %rsp
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end89:
	.size	DropState, .Lfunc_end89-DropState
	.cfi_endproc

	.weak	__field_DropState_0
	.prefalign	4, .Lfunc_end90, nop
	.type	__field_DropState_0,@function
__field_DropState_0:
	.cfi_startproc
	movq	8(%rdi), %rax
	retq
.Lfunc_end90:
	.size	__field_DropState_0, .Lfunc_end90-__field_DropState_0
	.cfi_endproc

	.weak	__field_DropState_1
	.prefalign	4, .Lfunc_end91, nop
	.type	__field_DropState_1,@function
__field_DropState_1:
	.cfi_startproc
	movq	16(%rdi), %rax
	retq
.Lfunc_end91:
	.size	__field_DropState_1, .Lfunc_end91-__field_DropState_1
	.cfi_endproc

	.weak	__field_DropState_2
	.prefalign	4, .Lfunc_end92, nop
	.type	__field_DropState_2,@function
__field_DropState_2:
	.cfi_startproc
	movq	24(%rdi), %rax
	retq
.Lfunc_end92:
	.size	__field_DropState_2, .Lfunc_end92-__field_DropState_2
	.cfi_endproc

	.prefalign	4, .Lfunc_end93, nop
	.type	__anon_val_4,@function
__anon_val_4:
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
	je	.LBB93_2
	leaq	.Lprofile_name.44(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB93_2:
	callq	__monad_live_checkpoint@PLT
	movq	-16(%rbp), %rsi
	leaq	__anon_val_4(%rip), %rdi
	movl	$1, %ecx
	movl	%ecx, %edx
	callq	rt_value_closure@PLT
	movq	-16(%rbp), %rcx
	movq	%rax, %rsi
	movq	-8(%rbp), %rax
	movq	%rsp, %rdx
	movq	%rdx, %rdi
	addq	$-16, %rdi
	movq	%rdi, %rsp
	movq	%rsi, -16(%rdx)
	movq	(%rax), %rsi
	movq	%rsp, %rdx
	movq	%rdx, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rsi, -16(%rdx)
	movq	(%rcx), %rdx
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, %rsp
	movq	%rdx, (%rcx)
	movq	(%rcx), %rsi
	movq	(%rax), %rdx
	xorl	%eax, %eax
	movl	%eax, %edi
	callq	DropState@PLT
	movq	%rax, %rdi
	callq	rt_value_opaque@PLT
	movq	%rax, -24(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB93_4
	callq	rt_profile_call_exit@PLT
.LBB93_4:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end93:
	.size	__anon_val_4, .Lfunc_end93-__anon_val_4
	.cfi_endproc

	.prefalign	4, .Lfunc_end94, nop
	.type	__anon_val_5,@function
__anon_val_5:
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
	je	.LBB94_2
	leaq	.Lprofile_name.46(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB94_2:
	callq	__monad_live_checkpoint@PLT
	movq	-16(%rbp), %rsi
	leaq	__anon_val_5(%rip), %rdi
	movl	$2, %edx
	movl	$1, %ecx
	callq	rt_value_closure@PLT
	movq	-8(%rbp), %rcx
	movq	%rax, %rsi
	movq	-16(%rbp), %rax
	movq	%rsp, %rdx
	movq	%rdx, %rdi
	addq	$-16, %rdi
	movq	%rdi, %rsp
	movq	%rsi, -16(%rdx)
	movq	(%rcx), %rdx
	movq	%rsp, %rcx
	movq	%rcx, %rsi
	addq	$-16, %rsi
	movq	%rsi, -32(%rbp)
	movq	%rsi, %rsp
	movq	%rdx, -16(%rcx)
	movq	(%rax), %rdi
	callq	rt_unbox_int@PLT
	movq	-16(%rbp), %rcx
	movq	%rax, %rdi
	movq	-32(%rbp), %rax
	movq	%rsp, %rsi
	movq	%rsi, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movq	%rdi, -16(%rsi)
	movq	8(%rcx), %rsi
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, %rsp
	movq	%rsi, (%rcx)
	movq	(%rdx), %rdi
	movq	(%rcx), %rsi
	movq	(%rax), %rdx
	callq	DropState@PLT
	movq	%rax, %rdi
	callq	rt_value_opaque@PLT
	movq	%rax, -24(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB94_4
	callq	rt_profile_call_exit@PLT
.LBB94_4:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end94:
	.size	__anon_val_5, .Lfunc_end94-__anon_val_5
	.cfi_endproc

	.prefalign	4, .Lfunc_end95, nop
	.type	__anon_val_6,@function
__anon_val_6:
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
	je	.LBB95_2
	leaq	.Lprofile_name.47(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB95_2:
	callq	__monad_live_checkpoint@PLT
	movq	-16(%rbp), %rsi
	leaq	__anon_val_6(%rip), %rdi
	movl	$2, %edx
	movl	$1, %ecx
	callq	rt_value_closure@PLT
	movq	-8(%rbp), %rcx
	movq	%rax, %rsi
	movq	-16(%rbp), %rax
	movq	%rsp, %rdx
	movq	%rdx, %rdi
	addq	$-16, %rdi
	movq	%rdi, %rsp
	movq	%rsi, -16(%rdx)
	movq	(%rcx), %rdx
	movq	%rsp, %rcx
	movq	%rcx, %rsi
	addq	$-16, %rsi
	movq	%rsi, -32(%rbp)
	movq	%rsi, %rsp
	movq	%rdx, -16(%rcx)
	movq	(%rax), %rdi
	callq	rt_unbox_int@PLT
	movq	-16(%rbp), %rcx
	movq	%rax, %rdi
	movq	-32(%rbp), %rax
	movq	%rsp, %rsi
	movq	%rsi, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movq	%rdi, -16(%rsi)
	movq	8(%rcx), %rsi
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, %rsp
	movq	%rsi, (%rcx)
	movq	(%rdx), %rdi
	subq	$1, %rdi
	movq	(%rcx), %rsi
	movq	(%rax), %rdx
	callq	DropState@PLT
	movq	%rax, %rdi
	callq	rt_value_opaque@PLT
	movq	%rax, -24(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB95_4
	callq	rt_profile_call_exit@PLT
.LBB95_4:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end95:
	.size	__anon_val_6, .Lfunc_end95-__anon_val_6
	.cfi_endproc

	.prefalign	4, .Lfunc_end96, nop
	.type	__tramp_1,@function
__tramp_1:
	.cfi_startproc
	pushq	%rax
	.cfi_def_cfa_offset 16
	movq	(%rdx), %rdi
	callq	"drop-transition"
	popq	%rcx
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end96:
	.size	__tramp_1, .Lfunc_end96-__tramp_1
	.cfi_endproc

	.globl	TakeWhileState
	.prefalign	4, .Lfunc_end97, nop
	.type	TakeWhileState,@function
TakeWhileState:
	.cfi_startproc
	subq	$24, %rsp
	.cfi_def_cfa_offset 32
	movq	%rdi, (%rsp)
	movq	%rsi, 8(%rsp)
	movq	%rdx, 16(%rsp)
	xorl	%eax, %eax
	movl	%eax, %edi
	addq	$32, %rdi
	callq	malloc@PLT
	movq	(%rsp), %rdi
	movq	8(%rsp), %rsi
	movq	16(%rsp), %rdx
	movl	$0, (%rax)
	movq	%rdi, 8(%rax)
	movq	%rsi, 16(%rax)
	movq	%rdx, 24(%rax)
	addq	$24, %rsp
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end97:
	.size	TakeWhileState, .Lfunc_end97-TakeWhileState
	.cfi_endproc

	.weak	__field_TakeWhileState_0
	.prefalign	4, .Lfunc_end98, nop
	.type	__field_TakeWhileState_0,@function
__field_TakeWhileState_0:
	.cfi_startproc
	movq	8(%rdi), %rax
	retq
.Lfunc_end98:
	.size	__field_TakeWhileState_0, .Lfunc_end98-__field_TakeWhileState_0
	.cfi_endproc

	.weak	__field_TakeWhileState_1
	.prefalign	4, .Lfunc_end99, nop
	.type	__field_TakeWhileState_1,@function
__field_TakeWhileState_1:
	.cfi_startproc
	movq	16(%rdi), %rax
	retq
.Lfunc_end99:
	.size	__field_TakeWhileState_1, .Lfunc_end99-__field_TakeWhileState_1
	.cfi_endproc

	.weak	__field_TakeWhileState_2
	.prefalign	4, .Lfunc_end100, nop
	.type	__field_TakeWhileState_2,@function
__field_TakeWhileState_2:
	.cfi_startproc
	movq	24(%rdi), %rax
	retq
.Lfunc_end100:
	.size	__field_TakeWhileState_2, .Lfunc_end100-__field_TakeWhileState_2
	.cfi_endproc

	.prefalign	4, .Lfunc_end101, nop
	.type	__anon_val_7,@function
__anon_val_7:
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
	je	.LBB101_2
	leaq	.Lprofile_name.58(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB101_2:
	callq	__monad_live_checkpoint@PLT
	movq	-16(%rbp), %rsi
	leaq	__anon_val_7(%rip), %rdi
	movl	$2, %edx
	movl	$1, %ecx
	callq	rt_value_closure@PLT
	movq	-16(%rbp), %rcx
	movq	%rax, %rsi
	movq	-8(%rbp), %rax
	movq	%rsp, %rdx
	movq	%rdx, %rdi
	addq	$-16, %rdi
	movq	%rdi, %rsp
	movq	%rsi, -16(%rdx)
	movq	(%rax), %rsi
	movq	%rsp, %rdx
	movq	%rdx, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rsi, -16(%rdx)
	movq	(%rcx), %rdi
	movq	%rsp, %rsi
	movq	%rsi, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movq	%rdi, -16(%rsi)
	movq	8(%rcx), %rsi
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, %rsp
	movq	%rsi, (%rcx)
	movq	(%rdx), %rdi
	movq	(%rcx), %rsi
	movq	(%rax), %rdx
	callq	TakeWhileState@PLT
	movq	%rax, %rdi
	callq	rt_value_opaque@PLT
	movq	%rax, -24(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB101_4
	callq	rt_profile_call_exit@PLT
.LBB101_4:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end101:
	.size	__anon_val_7, .Lfunc_end101-__anon_val_7
	.cfi_endproc

	.prefalign	4, .Lfunc_end102, nop
	.type	__anon_val_8,@function
__anon_val_8:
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
	je	.LBB102_2
	leaq	.Lprofile_name.59(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB102_2:
	callq	__monad_live_checkpoint@PLT
	movq	-16(%rbp), %rsi
	leaq	__anon_val_8(%rip), %rdi
	movl	$2, %edx
	movl	$1, %ecx
	callq	rt_value_closure@PLT
	movq	-16(%rbp), %rcx
	movq	%rax, %rsi
	movq	-8(%rbp), %rax
	movq	%rsp, %rdx
	movq	%rdx, %rdi
	addq	$-16, %rdi
	movq	%rdi, %rsp
	movq	%rsi, -16(%rdx)
	movq	(%rax), %rsi
	movq	%rsp, %rdx
	movq	%rdx, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rsi, -16(%rdx)
	movq	(%rcx), %rdi
	movq	%rsp, %rsi
	movq	%rsi, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movq	%rdi, -16(%rsi)
	movq	8(%rcx), %rsi
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, %rsp
	movq	%rsi, (%rcx)
	movq	(%rdx), %rdi
	movq	(%rcx), %rsi
	movq	(%rax), %rdx
	callq	TakeWhileState@PLT
	movq	%rax, %rdi
	callq	rt_value_opaque@PLT
	movq	%rax, -24(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB102_4
	callq	rt_profile_call_exit@PLT
.LBB102_4:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end102:
	.size	__anon_val_8, .Lfunc_end102-__anon_val_8
	.cfi_endproc

	.prefalign	4, .Lfunc_end103, nop
	.type	__tramp_2,@function
__tramp_2:
	.cfi_startproc
	pushq	%rax
	.cfi_def_cfa_offset 16
	movq	(%rdx), %rdi
	callq	"take-while-transition"
	popq	%rcx
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end103:
	.size	__tramp_2, .Lfunc_end103-__tramp_2
	.cfi_endproc

	.globl	Dropping
	.prefalign	4, .Lfunc_end104, nop
	.type	Dropping,@function
Dropping:
	.cfi_startproc
	subq	$24, %rsp
	.cfi_def_cfa_offset 32
	movq	%rdi, (%rsp)
	movq	%rsi, 8(%rsp)
	movq	%rdx, 16(%rsp)
	xorl	%eax, %eax
	movl	%eax, %edi
	addq	$32, %rdi
	callq	malloc@PLT
	movq	(%rsp), %rdi
	movq	8(%rsp), %rsi
	movq	16(%rsp), %rdx
	movl	$0, (%rax)
	movq	%rdi, 8(%rax)
	movq	%rsi, 16(%rax)
	movq	%rdx, 24(%rax)
	addq	$24, %rsp
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end104:
	.size	Dropping, .Lfunc_end104-Dropping
	.cfi_endproc

	.weak	__field_Dropping_0
	.prefalign	4, .Lfunc_end105, nop
	.type	__field_Dropping_0,@function
__field_Dropping_0:
	.cfi_startproc
	movq	8(%rdi), %rax
	retq
.Lfunc_end105:
	.size	__field_Dropping_0, .Lfunc_end105-__field_Dropping_0
	.cfi_endproc

	.weak	__field_Dropping_1
	.prefalign	4, .Lfunc_end106, nop
	.type	__field_Dropping_1,@function
__field_Dropping_1:
	.cfi_startproc
	movq	16(%rdi), %rax
	retq
.Lfunc_end106:
	.size	__field_Dropping_1, .Lfunc_end106-__field_Dropping_1
	.cfi_endproc

	.weak	__field_Dropping_2
	.prefalign	4, .Lfunc_end107, nop
	.type	__field_Dropping_2,@function
__field_Dropping_2:
	.cfi_startproc
	movq	24(%rdi), %rax
	retq
.Lfunc_end107:
	.size	__field_Dropping_2, .Lfunc_end107-__field_Dropping_2
	.cfi_endproc

	.globl	Passing
	.prefalign	4, .Lfunc_end108, nop
	.type	Passing,@function
Passing:
	.cfi_startproc
	subq	$24, %rsp
	.cfi_def_cfa_offset 32
	movq	%rdi, 8(%rsp)
	movq	%rsi, 16(%rsp)
	xorl	%eax, %eax
	movl	%eax, %edi
	addq	$32, %rdi
	callq	malloc@PLT
	movq	8(%rsp), %rdi
	movq	16(%rsp), %rsi
	movl	$1, (%rax)
	movq	%rdi, 8(%rax)
	movq	%rsi, 16(%rax)
	addq	$24, %rsp
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end108:
	.size	Passing, .Lfunc_end108-Passing
	.cfi_endproc

	.weak	__field_Passing_0
	.prefalign	4, .Lfunc_end109, nop
	.type	__field_Passing_0,@function
__field_Passing_0:
	.cfi_startproc
	movq	8(%rdi), %rax
	retq
.Lfunc_end109:
	.size	__field_Passing_0, .Lfunc_end109-__field_Passing_0
	.cfi_endproc

	.weak	__field_Passing_1
	.prefalign	4, .Lfunc_end110, nop
	.type	__field_Passing_1,@function
__field_Passing_1:
	.cfi_startproc
	movq	16(%rdi), %rax
	retq
.Lfunc_end110:
	.size	__field_Passing_1, .Lfunc_end110-__field_Passing_1
	.cfi_endproc

	.prefalign	4, .Lfunc_end111, nop
	.type	__anon_val_9,@function
__anon_val_9:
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
	je	.LBB111_2
	leaq	.Lprofile_name.70(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB111_2:
	callq	__monad_live_checkpoint@PLT
	movq	-16(%rbp), %rsi
	leaq	__anon_val_9(%rip), %rdi
	movl	$1, %ecx
	movl	%ecx, %edx
	callq	rt_value_closure@PLT
	movq	-16(%rbp), %rcx
	movq	%rax, %rsi
	movq	-8(%rbp), %rax
	movq	%rsp, %rdx
	movq	%rdx, %rdi
	addq	$-16, %rdi
	movq	%rdi, %rsp
	movq	%rsi, -16(%rdx)
	movq	(%rax), %rsi
	movq	%rsp, %rdx
	movq	%rdx, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rsi, -16(%rdx)
	movq	(%rcx), %rdx
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, %rsp
	movq	%rdx, (%rcx)
	movq	(%rcx), %rdi
	movq	(%rax), %rsi
	callq	Passing@PLT
	movq	%rax, %rdi
	callq	rt_value_opaque@PLT
	movq	%rax, -24(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB111_4
	callq	rt_profile_call_exit@PLT
.LBB111_4:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end111:
	.size	__anon_val_9, .Lfunc_end111-__anon_val_9
	.cfi_endproc

	.prefalign	4, .Lfunc_end112, nop
	.type	__anon_val_10,@function
__anon_val_10:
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
	je	.LBB112_2
	leaq	.Lprofile_name.72(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB112_2:
	callq	__monad_live_checkpoint@PLT
	movq	-16(%rbp), %rsi
	leaq	__anon_val_10(%rip), %rdi
	movl	$2, %edx
	movl	$1, %ecx
	callq	rt_value_closure@PLT
	movq	-16(%rbp), %rcx
	movq	%rax, %rsi
	movq	-8(%rbp), %rax
	movq	%rsp, %rdx
	movq	%rdx, %rdi
	addq	$-16, %rdi
	movq	%rdi, %rsp
	movq	%rsi, -16(%rdx)
	movq	(%rax), %rsi
	movq	%rsp, %rdx
	movq	%rdx, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rsi, -16(%rdx)
	movq	(%rcx), %rdi
	movq	%rsp, %rsi
	movq	%rsi, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movq	%rdi, -16(%rsi)
	movq	8(%rcx), %rsi
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, %rsp
	movq	%rsi, (%rcx)
	movq	(%rdx), %rdi
	movq	(%rcx), %rsi
	movq	(%rax), %rdx
	callq	Dropping@PLT
	movq	%rax, %rdi
	callq	rt_value_opaque@PLT
	movq	%rax, -24(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB112_4
	callq	rt_profile_call_exit@PLT
.LBB112_4:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end112:
	.size	__anon_val_10, .Lfunc_end112-__anon_val_10
	.cfi_endproc

	.prefalign	4, .Lfunc_end113, nop
	.type	__anon_val_11,@function
__anon_val_11:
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
	je	.LBB113_2
	leaq	.Lprofile_name.73(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB113_2:
	callq	__monad_live_checkpoint@PLT
	movq	-16(%rbp), %rsi
	leaq	__anon_val_11(%rip), %rdi
	movl	$2, %edx
	movl	$1, %ecx
	callq	rt_value_closure@PLT
	movq	-16(%rbp), %rcx
	movq	%rax, %rsi
	movq	-8(%rbp), %rax
	movq	%rsp, %rdx
	movq	%rdx, %rdi
	addq	$-16, %rdi
	movq	%rdi, %rsp
	movq	%rsi, -16(%rdx)
	movq	(%rax), %rsi
	movq	%rsp, %rdx
	movq	%rdx, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rsi, -16(%rdx)
	movq	(%rcx), %rdi
	movq	%rsp, %rsi
	movq	%rsi, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movq	%rdi, -16(%rsi)
	movq	8(%rcx), %rsi
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, %rsp
	movq	%rsi, (%rcx)
	movq	(%rdx), %rdi
	movq	(%rcx), %rsi
	movq	(%rax), %rdx
	callq	Dropping@PLT
	movq	%rax, %rdi
	callq	rt_value_opaque@PLT
	movq	%rax, -24(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB113_4
	callq	rt_profile_call_exit@PLT
.LBB113_4:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end113:
	.size	__anon_val_11, .Lfunc_end113-__anon_val_11
	.cfi_endproc

	.prefalign	4, .Lfunc_end114, nop
	.type	__anon_val_12,@function
__anon_val_12:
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
	je	.LBB114_2
	leaq	.Lprofile_name.74(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB114_2:
	callq	__monad_live_checkpoint@PLT
	movq	-16(%rbp), %rsi
	leaq	__anon_val_12(%rip), %rdi
	movl	$1, %ecx
	movl	%ecx, %edx
	callq	rt_value_closure@PLT
	movq	-16(%rbp), %rcx
	movq	%rax, %rsi
	movq	-8(%rbp), %rax
	movq	%rsp, %rdx
	movq	%rdx, %rdi
	addq	$-16, %rdi
	movq	%rdi, %rsp
	movq	%rsi, -16(%rdx)
	movq	(%rax), %rsi
	movq	%rsp, %rdx
	movq	%rdx, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rsi, -16(%rdx)
	movq	(%rcx), %rdx
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, %rsp
	movq	%rdx, (%rcx)
	movq	(%rcx), %rdi
	movq	(%rax), %rsi
	callq	Passing@PLT
	movq	%rax, %rdi
	callq	rt_value_opaque@PLT
	movq	%rax, -24(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB114_4
	callq	rt_profile_call_exit@PLT
.LBB114_4:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end114:
	.size	__anon_val_12, .Lfunc_end114-__anon_val_12
	.cfi_endproc

	.prefalign	4, .Lfunc_end115, nop
	.type	__tramp_3,@function
__tramp_3:
	.cfi_startproc
	pushq	%rax
	.cfi_def_cfa_offset 16
	movq	(%rdx), %rdi
	callq	"drop-while-transition"
	popq	%rcx
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end115:
	.size	__tramp_3, .Lfunc_end115-__tramp_3
	.cfi_endproc

	.globl	AppendLeft
	.prefalign	4, .Lfunc_end116, nop
	.type	AppendLeft,@function
AppendLeft:
	.cfi_startproc
	subq	$40, %rsp
	.cfi_def_cfa_offset 48
	movq	%rdi, 8(%rsp)
	movq	%rsi, 16(%rsp)
	movq	%rdx, 24(%rsp)
	movq	%rcx, 32(%rsp)
	xorl	%eax, %eax
	movl	%eax, %edi
	addq	$40, %rdi
	callq	malloc@PLT
	movq	8(%rsp), %rdi
	movq	16(%rsp), %rsi
	movq	24(%rsp), %rdx
	movq	32(%rsp), %rcx
	movl	$0, (%rax)
	movq	%rdi, 8(%rax)
	movq	%rsi, 16(%rax)
	movq	%rdx, 24(%rax)
	movq	%rcx, 32(%rax)
	addq	$40, %rsp
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end116:
	.size	AppendLeft, .Lfunc_end116-AppendLeft
	.cfi_endproc

	.weak	__field_AppendLeft_0
	.prefalign	4, .Lfunc_end117, nop
	.type	__field_AppendLeft_0,@function
__field_AppendLeft_0:
	.cfi_startproc
	movq	8(%rdi), %rax
	retq
.Lfunc_end117:
	.size	__field_AppendLeft_0, .Lfunc_end117-__field_AppendLeft_0
	.cfi_endproc

	.weak	__field_AppendLeft_1
	.prefalign	4, .Lfunc_end118, nop
	.type	__field_AppendLeft_1,@function
__field_AppendLeft_1:
	.cfi_startproc
	movq	16(%rdi), %rax
	retq
.Lfunc_end118:
	.size	__field_AppendLeft_1, .Lfunc_end118-__field_AppendLeft_1
	.cfi_endproc

	.weak	__field_AppendLeft_2
	.prefalign	4, .Lfunc_end119, nop
	.type	__field_AppendLeft_2,@function
__field_AppendLeft_2:
	.cfi_startproc
	movq	24(%rdi), %rax
	retq
.Lfunc_end119:
	.size	__field_AppendLeft_2, .Lfunc_end119-__field_AppendLeft_2
	.cfi_endproc

	.weak	__field_AppendLeft_3
	.prefalign	4, .Lfunc_end120, nop
	.type	__field_AppendLeft_3,@function
__field_AppendLeft_3:
	.cfi_startproc
	movq	32(%rdi), %rax
	retq
.Lfunc_end120:
	.size	__field_AppendLeft_3, .Lfunc_end120-__field_AppendLeft_3
	.cfi_endproc

	.globl	AppendRight
	.prefalign	4, .Lfunc_end121, nop
	.type	AppendRight,@function
AppendRight:
	.cfi_startproc
	subq	$24, %rsp
	.cfi_def_cfa_offset 32
	movq	%rdi, 8(%rsp)
	movq	%rsi, 16(%rsp)
	xorl	%eax, %eax
	movl	%eax, %edi
	addq	$40, %rdi
	callq	malloc@PLT
	movq	8(%rsp), %rdi
	movq	16(%rsp), %rsi
	movl	$1, (%rax)
	movq	%rdi, 8(%rax)
	movq	%rsi, 16(%rax)
	addq	$24, %rsp
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end121:
	.size	AppendRight, .Lfunc_end121-AppendRight
	.cfi_endproc

	.weak	__field_AppendRight_0
	.prefalign	4, .Lfunc_end122, nop
	.type	__field_AppendRight_0,@function
__field_AppendRight_0:
	.cfi_startproc
	movq	8(%rdi), %rax
	retq
.Lfunc_end122:
	.size	__field_AppendRight_0, .Lfunc_end122-__field_AppendRight_0
	.cfi_endproc

	.weak	__field_AppendRight_1
	.prefalign	4, .Lfunc_end123, nop
	.type	__field_AppendRight_1,@function
__field_AppendRight_1:
	.cfi_startproc
	movq	16(%rdi), %rax
	retq
.Lfunc_end123:
	.size	__field_AppendRight_1, .Lfunc_end123-__field_AppendRight_1
	.cfi_endproc

	.prefalign	4, .Lfunc_end124, nop
	.type	__anon_val_13,@function
__anon_val_13:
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
	je	.LBB124_2
	leaq	.Lprofile_name.85(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB124_2:
	callq	__monad_live_checkpoint@PLT
	movq	-16(%rbp), %rsi
	leaq	__anon_val_13(%rip), %rdi
	movl	$1, %ecx
	movl	%ecx, %edx
	callq	rt_value_closure@PLT
	movq	-16(%rbp), %rcx
	movq	%rax, %rsi
	movq	-8(%rbp), %rax
	movq	%rsp, %rdx
	movq	%rdx, %rdi
	addq	$-16, %rdi
	movq	%rdi, %rsp
	movq	%rsi, -16(%rdx)
	movq	(%rax), %rsi
	movq	%rsp, %rdx
	movq	%rdx, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rsi, -16(%rdx)
	movq	(%rcx), %rdx
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, %rsp
	movq	%rdx, (%rcx)
	movq	(%rcx), %rdi
	movq	(%rax), %rsi
	callq	AppendRight@PLT
	movq	%rax, %rdi
	callq	rt_value_opaque@PLT
	movq	%rax, -24(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB124_4
	callq	rt_profile_call_exit@PLT
.LBB124_4:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end124:
	.size	__anon_val_13, .Lfunc_end124-__anon_val_13
	.cfi_endproc

	.prefalign	4, .Lfunc_end125, nop
	.type	__anon_val_14,@function
__anon_val_14:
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
	je	.LBB125_2
	leaq	.Lprofile_name.87(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB125_2:
	callq	__monad_live_checkpoint@PLT
	movq	-16(%rbp), %rsi
	leaq	__anon_val_14(%rip), %rdi
	movl	$3, %edx
	movl	$1, %ecx
	callq	rt_value_closure@PLT
	movq	-8(%rbp), %rcx
	movq	%rax, %rsi
	movq	-16(%rbp), %rax
	movq	%rsp, %rdx
	movq	%rdx, %rdi
	addq	$-16, %rdi
	movq	%rdi, %rsp
	movq	%rsi, -16(%rdx)
	movq	(%rcx), %rsi
	movq	%rsp, %rcx
	movq	%rcx, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movq	%rsi, -16(%rcx)
	movq	(%rax), %rdi
	movq	%rsp, %rcx
	movq	%rcx, %rsi
	addq	$-16, %rsi
	movq	%rsi, %rsp
	movq	%rdi, -16(%rcx)
	movq	8(%rax), %r8
	movq	%rsp, %rdi
	movq	%rdi, %rcx
	addq	$-16, %rcx
	movq	%rcx, %rsp
	movq	%r8, -16(%rdi)
	movq	16(%rax), %rdi
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rdi, (%rax)
	movq	(%rsi), %rdi
	movq	(%rdx), %rsi
	movq	(%rcx), %rdx
	movq	(%rax), %rcx
	callq	AppendLeft@PLT
	movq	%rax, %rdi
	callq	rt_value_opaque@PLT
	movq	%rax, -24(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB125_4
	callq	rt_profile_call_exit@PLT
.LBB125_4:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end125:
	.size	__anon_val_14, .Lfunc_end125-__anon_val_14
	.cfi_endproc

	.prefalign	4, .Lfunc_end126, nop
	.type	__anon_val_15,@function
__anon_val_15:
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
	je	.LBB126_2
	leaq	.Lprofile_name.88(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB126_2:
	callq	__monad_live_checkpoint@PLT
	movq	-16(%rbp), %rsi
	leaq	__anon_val_15(%rip), %rdi
	movl	$3, %edx
	movl	$1, %ecx
	callq	rt_value_closure@PLT
	movq	-8(%rbp), %rcx
	movq	%rax, %rsi
	movq	-16(%rbp), %rax
	movq	%rsp, %rdx
	movq	%rdx, %rdi
	addq	$-16, %rdi
	movq	%rdi, %rsp
	movq	%rsi, -16(%rdx)
	movq	(%rcx), %rsi
	movq	%rsp, %rcx
	movq	%rcx, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movq	%rsi, -16(%rcx)
	movq	(%rax), %rdi
	movq	%rsp, %rcx
	movq	%rcx, %rsi
	addq	$-16, %rsi
	movq	%rsi, %rsp
	movq	%rdi, -16(%rcx)
	movq	8(%rax), %r8
	movq	%rsp, %rdi
	movq	%rdi, %rcx
	addq	$-16, %rcx
	movq	%rcx, %rsp
	movq	%r8, -16(%rdi)
	movq	16(%rax), %rdi
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rdi, (%rax)
	movq	(%rsi), %rdi
	movq	(%rdx), %rsi
	movq	(%rcx), %rdx
	movq	(%rax), %rcx
	callq	AppendLeft@PLT
	movq	%rax, %rdi
	callq	rt_value_opaque@PLT
	movq	%rax, -24(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB126_4
	callq	rt_profile_call_exit@PLT
.LBB126_4:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end126:
	.size	__anon_val_15, .Lfunc_end126-__anon_val_15
	.cfi_endproc

	.prefalign	4, .Lfunc_end127, nop
	.type	__tramp_4,@function
__tramp_4:
	.cfi_startproc
	pushq	%rax
	.cfi_def_cfa_offset 16
	movq	(%rdx), %rdi
	callq	"append-transition"
	popq	%rcx
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end127:
	.size	__tramp_4, .Lfunc_end127-__tramp_4
	.cfi_endproc

	.globl	NeedLeft
	.prefalign	4, .Lfunc_end128, nop
	.type	NeedLeft,@function
NeedLeft:
	.cfi_startproc
	subq	$40, %rsp
	.cfi_def_cfa_offset 48
	movq	%rdi, 8(%rsp)
	movq	%rsi, 16(%rsp)
	movq	%rdx, 24(%rsp)
	movq	%rcx, 32(%rsp)
	xorl	%eax, %eax
	movl	%eax, %edi
	addq	$48, %rdi
	callq	malloc@PLT
	movq	8(%rsp), %rdi
	movq	16(%rsp), %rsi
	movq	24(%rsp), %rdx
	movq	32(%rsp), %rcx
	movl	$0, (%rax)
	movq	%rdi, 8(%rax)
	movq	%rsi, 16(%rax)
	movq	%rdx, 24(%rax)
	movq	%rcx, 32(%rax)
	addq	$40, %rsp
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end128:
	.size	NeedLeft, .Lfunc_end128-NeedLeft
	.cfi_endproc

	.weak	__field_NeedLeft_0
	.prefalign	4, .Lfunc_end129, nop
	.type	__field_NeedLeft_0,@function
__field_NeedLeft_0:
	.cfi_startproc
	movq	8(%rdi), %rax
	retq
.Lfunc_end129:
	.size	__field_NeedLeft_0, .Lfunc_end129-__field_NeedLeft_0
	.cfi_endproc

	.weak	__field_NeedLeft_1
	.prefalign	4, .Lfunc_end130, nop
	.type	__field_NeedLeft_1,@function
__field_NeedLeft_1:
	.cfi_startproc
	movq	16(%rdi), %rax
	retq
.Lfunc_end130:
	.size	__field_NeedLeft_1, .Lfunc_end130-__field_NeedLeft_1
	.cfi_endproc

	.weak	__field_NeedLeft_2
	.prefalign	4, .Lfunc_end131, nop
	.type	__field_NeedLeft_2,@function
__field_NeedLeft_2:
	.cfi_startproc
	movq	24(%rdi), %rax
	retq
.Lfunc_end131:
	.size	__field_NeedLeft_2, .Lfunc_end131-__field_NeedLeft_2
	.cfi_endproc

	.weak	__field_NeedLeft_3
	.prefalign	4, .Lfunc_end132, nop
	.type	__field_NeedLeft_3,@function
__field_NeedLeft_3:
	.cfi_startproc
	movq	32(%rdi), %rax
	retq
.Lfunc_end132:
	.size	__field_NeedLeft_3, .Lfunc_end132-__field_NeedLeft_3
	.cfi_endproc

	.globl	NeedRight
	.prefalign	4, .Lfunc_end133, nop
	.type	NeedRight,@function
NeedRight:
	.cfi_startproc
	subq	$40, %rsp
	.cfi_def_cfa_offset 48
	movq	%rdi, (%rsp)
	movq	%rsi, 8(%rsp)
	movq	%rdx, 16(%rsp)
	movq	%rcx, 24(%rsp)
	movq	%r8, 32(%rsp)
	xorl	%eax, %eax
	movl	%eax, %edi
	addq	$48, %rdi
	callq	malloc@PLT
	movq	(%rsp), %rdi
	movq	8(%rsp), %rsi
	movq	16(%rsp), %rdx
	movq	24(%rsp), %rcx
	movq	32(%rsp), %r8
	movl	$1, (%rax)
	movq	%rdi, 8(%rax)
	movq	%rsi, 16(%rax)
	movq	%rdx, 24(%rax)
	movq	%rcx, 32(%rax)
	movq	%r8, 40(%rax)
	addq	$40, %rsp
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end133:
	.size	NeedRight, .Lfunc_end133-NeedRight
	.cfi_endproc

	.weak	__field_NeedRight_0
	.prefalign	4, .Lfunc_end134, nop
	.type	__field_NeedRight_0,@function
__field_NeedRight_0:
	.cfi_startproc
	movq	8(%rdi), %rax
	retq
.Lfunc_end134:
	.size	__field_NeedRight_0, .Lfunc_end134-__field_NeedRight_0
	.cfi_endproc

	.weak	__field_NeedRight_1
	.prefalign	4, .Lfunc_end135, nop
	.type	__field_NeedRight_1,@function
__field_NeedRight_1:
	.cfi_startproc
	movq	16(%rdi), %rax
	retq
.Lfunc_end135:
	.size	__field_NeedRight_1, .Lfunc_end135-__field_NeedRight_1
	.cfi_endproc

	.weak	__field_NeedRight_2
	.prefalign	4, .Lfunc_end136, nop
	.type	__field_NeedRight_2,@function
__field_NeedRight_2:
	.cfi_startproc
	movq	24(%rdi), %rax
	retq
.Lfunc_end136:
	.size	__field_NeedRight_2, .Lfunc_end136-__field_NeedRight_2
	.cfi_endproc

	.weak	__field_NeedRight_3
	.prefalign	4, .Lfunc_end137, nop
	.type	__field_NeedRight_3,@function
__field_NeedRight_3:
	.cfi_startproc
	movq	32(%rdi), %rax
	retq
.Lfunc_end137:
	.size	__field_NeedRight_3, .Lfunc_end137-__field_NeedRight_3
	.cfi_endproc

	.weak	__field_NeedRight_4
	.prefalign	4, .Lfunc_end138, nop
	.type	__field_NeedRight_4,@function
__field_NeedRight_4:
	.cfi_startproc
	movq	40(%rdi), %rax
	retq
.Lfunc_end138:
	.size	__field_NeedRight_4, .Lfunc_end138-__field_NeedRight_4
	.cfi_endproc

	.globl	NeedLeftDeferred
	.prefalign	4, .Lfunc_end139, nop
	.type	NeedLeftDeferred,@function
NeedLeftDeferred:
	.cfi_startproc
	subq	$24, %rsp
	.cfi_def_cfa_offset 32
	movq	%rdi, (%rsp)
	movq	%rsi, 8(%rsp)
	movq	%rdx, 16(%rsp)
	xorl	%eax, %eax
	movl	%eax, %edi
	addq	$48, %rdi
	callq	malloc@PLT
	movq	(%rsp), %rdi
	movq	8(%rsp), %rsi
	movq	16(%rsp), %rdx
	movl	$2, (%rax)
	movq	%rdi, 8(%rax)
	movq	%rsi, 16(%rax)
	movq	%rdx, 24(%rax)
	addq	$24, %rsp
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end139:
	.size	NeedLeftDeferred, .Lfunc_end139-NeedLeftDeferred
	.cfi_endproc

	.weak	__field_NeedLeftDeferred_0
	.prefalign	4, .Lfunc_end140, nop
	.type	__field_NeedLeftDeferred_0,@function
__field_NeedLeftDeferred_0:
	.cfi_startproc
	movq	8(%rdi), %rax
	retq
.Lfunc_end140:
	.size	__field_NeedLeftDeferred_0, .Lfunc_end140-__field_NeedLeftDeferred_0
	.cfi_endproc

	.weak	__field_NeedLeftDeferred_1
	.prefalign	4, .Lfunc_end141, nop
	.type	__field_NeedLeftDeferred_1,@function
__field_NeedLeftDeferred_1:
	.cfi_startproc
	movq	16(%rdi), %rax
	retq
.Lfunc_end141:
	.size	__field_NeedLeftDeferred_1, .Lfunc_end141-__field_NeedLeftDeferred_1
	.cfi_endproc

	.weak	__field_NeedLeftDeferred_2
	.prefalign	4, .Lfunc_end142, nop
	.type	__field_NeedLeftDeferred_2,@function
__field_NeedLeftDeferred_2:
	.cfi_startproc
	movq	24(%rdi), %rax
	retq
.Lfunc_end142:
	.size	__field_NeedLeftDeferred_2, .Lfunc_end142-__field_NeedLeftDeferred_2
	.cfi_endproc

	.globl	__curry_Data.Sequence.Producer_1
	.prefalign	4, .Lfunc_end143, nop
	.type	__curry_Data.Sequence.Producer_1,@function
__curry_Data.Sequence.Producer_1:
	.cfi_startproc
	pushq	%rax
	.cfi_def_cfa_offset 16
	movq	%rdx, %rax
	movq	%rdi, %rcx
	movq	(%rcx), %rdi
	movq	8(%rcx), %rsi
	movq	16(%rcx), %rdx
	movq	(%rax), %rcx
	callq	"zip-left-state"
	popq	%rcx
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end143:
	.size	__curry_Data.Sequence.Producer_1, .Lfunc_end143-__curry_Data.Sequence.Producer_1
	.cfi_endproc

	.globl	__curry_Data.Sequence.Producer_2
	.prefalign	4, .Lfunc_end144, nop
	.type	__curry_Data.Sequence.Producer_2,@function
__curry_Data.Sequence.Producer_2:
	.cfi_startproc
	pushq	%rax
	.cfi_def_cfa_offset 16
	movq	%rdx, %rax
	movq	%rdi, %rcx
	movq	(%rcx), %rdi
	movq	8(%rcx), %rsi
	movq	16(%rcx), %rdx
	movq	24(%rcx), %rcx
	movq	(%rax), %r8
	callq	"zip-right-state"
	popq	%rcx
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end144:
	.size	__curry_Data.Sequence.Producer_2, .Lfunc_end144-__curry_Data.Sequence.Producer_2
	.cfi_endproc

	.prefalign	4, .Lfunc_end145, nop
	.type	__tramp_5,@function
__tramp_5:
	.cfi_startproc
	pushq	%rax
	.cfi_def_cfa_offset 16
	movq	(%rdx), %rdi
	callq	"zip-transition"
	popq	%rcx
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end145:
	.size	__tramp_5, .Lfunc_end145-__tramp_5
	.cfi_endproc

	.globl	__curry_Data.Sequence.Producer_3
	.prefalign	4, .Lfunc_end146, nop
	.type	__curry_Data.Sequence.Producer_3,@function
__curry_Data.Sequence.Producer_3:
	.cfi_startproc
	pushq	%rax
	.cfi_def_cfa_offset 16
	movq	(%rdi), %rdi
	movq	(%rdx), %rsi
	callq	Data_Tuple__uncurry@PLT
	popq	%rcx
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end146:
	.size	__curry_Data.Sequence.Producer_3, .Lfunc_end146-__curry_Data.Sequence.Producer_3
	.cfi_endproc

	.globl	NeedOuter
	.prefalign	4, .Lfunc_end147, nop
	.type	NeedOuter,@function
NeedOuter:
	.cfi_startproc
	subq	$24, %rsp
	.cfi_def_cfa_offset 32
	movq	%rdi, 8(%rsp)
	movq	%rsi, 16(%rsp)
	xorl	%eax, %eax
	movl	%eax, %edi
	addq	$32, %rdi
	callq	malloc@PLT
	movq	8(%rsp), %rdi
	movq	16(%rsp), %rsi
	movl	$0, (%rax)
	movq	%rdi, 8(%rax)
	movq	%rsi, 16(%rax)
	addq	$24, %rsp
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end147:
	.size	NeedOuter, .Lfunc_end147-NeedOuter
	.cfi_endproc

	.weak	__field_NeedOuter_0
	.prefalign	4, .Lfunc_end148, nop
	.type	__field_NeedOuter_0,@function
__field_NeedOuter_0:
	.cfi_startproc
	movq	8(%rdi), %rax
	retq
.Lfunc_end148:
	.size	__field_NeedOuter_0, .Lfunc_end148-__field_NeedOuter_0
	.cfi_endproc

	.weak	__field_NeedOuter_1
	.prefalign	4, .Lfunc_end149, nop
	.type	__field_NeedOuter_1,@function
__field_NeedOuter_1:
	.cfi_startproc
	movq	16(%rdi), %rax
	retq
.Lfunc_end149:
	.size	__field_NeedOuter_1, .Lfunc_end149-__field_NeedOuter_1
	.cfi_endproc

	.globl	NeedInner
	.prefalign	4, .Lfunc_end150, nop
	.type	NeedInner,@function
NeedInner:
	.cfi_startproc
	subq	$24, %rsp
	.cfi_def_cfa_offset 32
	movq	%rdi, (%rsp)
	movq	%rsi, 8(%rsp)
	movq	%rdx, 16(%rsp)
	xorl	%eax, %eax
	movl	%eax, %edi
	addq	$32, %rdi
	callq	malloc@PLT
	movq	(%rsp), %rdi
	movq	8(%rsp), %rsi
	movq	16(%rsp), %rdx
	movl	$1, (%rax)
	movq	%rdi, 8(%rax)
	movq	%rsi, 16(%rax)
	movq	%rdx, 24(%rax)
	addq	$24, %rsp
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end150:
	.size	NeedInner, .Lfunc_end150-NeedInner
	.cfi_endproc

	.weak	__field_NeedInner_0
	.prefalign	4, .Lfunc_end151, nop
	.type	__field_NeedInner_0,@function
__field_NeedInner_0:
	.cfi_startproc
	movq	8(%rdi), %rax
	retq
.Lfunc_end151:
	.size	__field_NeedInner_0, .Lfunc_end151-__field_NeedInner_0
	.cfi_endproc

	.weak	__field_NeedInner_1
	.prefalign	4, .Lfunc_end152, nop
	.type	__field_NeedInner_1,@function
__field_NeedInner_1:
	.cfi_startproc
	movq	16(%rdi), %rax
	retq
.Lfunc_end152:
	.size	__field_NeedInner_1, .Lfunc_end152-__field_NeedInner_1
	.cfi_endproc

	.weak	__field_NeedInner_2
	.prefalign	4, .Lfunc_end153, nop
	.type	__field_NeedInner_2,@function
__field_NeedInner_2:
	.cfi_startproc
	movq	24(%rdi), %rax
	retq
.Lfunc_end153:
	.size	__field_NeedInner_2, .Lfunc_end153-__field_NeedInner_2
	.cfi_endproc

	.globl	NeedInnerDeferred
	.prefalign	4, .Lfunc_end154, nop
	.type	NeedInnerDeferred,@function
NeedInnerDeferred:
	.cfi_startproc
	subq	$24, %rsp
	.cfi_def_cfa_offset 32
	movq	%rdi, (%rsp)
	movq	%rsi, 8(%rsp)
	movq	%rdx, 16(%rsp)
	xorl	%eax, %eax
	movl	%eax, %edi
	addq	$32, %rdi
	callq	malloc@PLT
	movq	(%rsp), %rdi
	movq	8(%rsp), %rsi
	movq	16(%rsp), %rdx
	movl	$2, (%rax)
	movq	%rdi, 8(%rax)
	movq	%rsi, 16(%rax)
	movq	%rdx, 24(%rax)
	addq	$24, %rsp
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end154:
	.size	NeedInnerDeferred, .Lfunc_end154-NeedInnerDeferred
	.cfi_endproc

	.weak	__field_NeedInnerDeferred_0
	.prefalign	4, .Lfunc_end155, nop
	.type	__field_NeedInnerDeferred_0,@function
__field_NeedInnerDeferred_0:
	.cfi_startproc
	movq	8(%rdi), %rax
	retq
.Lfunc_end155:
	.size	__field_NeedInnerDeferred_0, .Lfunc_end155-__field_NeedInnerDeferred_0
	.cfi_endproc

	.weak	__field_NeedInnerDeferred_1
	.prefalign	4, .Lfunc_end156, nop
	.type	__field_NeedInnerDeferred_1,@function
__field_NeedInnerDeferred_1:
	.cfi_startproc
	movq	16(%rdi), %rax
	retq
.Lfunc_end156:
	.size	__field_NeedInnerDeferred_1, .Lfunc_end156-__field_NeedInnerDeferred_1
	.cfi_endproc

	.weak	__field_NeedInnerDeferred_2
	.prefalign	4, .Lfunc_end157, nop
	.type	__field_NeedInnerDeferred_2,@function
__field_NeedInnerDeferred_2:
	.cfi_startproc
	movq	24(%rdi), %rax
	retq
.Lfunc_end157:
	.size	__field_NeedInnerDeferred_2, .Lfunc_end157-__field_NeedInnerDeferred_2
	.cfi_endproc

	.globl	__curry_Data.Sequence.Producer_4
	.prefalign	4, .Lfunc_end158, nop
	.type	__curry_Data.Sequence.Producer_4,@function
__curry_Data.Sequence.Producer_4:
	.cfi_startproc
	pushq	%rax
	.cfi_def_cfa_offset 16
	movq	(%rdi), %rdi
	movq	(%rdx), %rsi
	callq	"flat-map-need-outer"
	popq	%rcx
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end158:
	.size	__curry_Data.Sequence.Producer_4, .Lfunc_end158-__curry_Data.Sequence.Producer_4
	.cfi_endproc

	.globl	__curry_Data.Sequence.Producer_5
	.prefalign	4, .Lfunc_end159, nop
	.type	__curry_Data.Sequence.Producer_5,@function
__curry_Data.Sequence.Producer_5:
	.cfi_startproc
	pushq	%rax
	.cfi_def_cfa_offset 16
	movq	(%rdi), %rdi
	movq	(%rdx), %rsi
	callq	"flat-map-need-outer"
	popq	%rcx
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end159:
	.size	__curry_Data.Sequence.Producer_5, .Lfunc_end159-__curry_Data.Sequence.Producer_5
	.cfi_endproc

	.globl	__curry_Data.Sequence.Producer_6
	.prefalign	4, .Lfunc_end160, nop
	.type	__curry_Data.Sequence.Producer_6,@function
__curry_Data.Sequence.Producer_6:
	.cfi_startproc
	pushq	%rax
	.cfi_def_cfa_offset 16
	movq	%rdi, %rax
	movq	(%rax), %rdi
	movq	8(%rax), %rsi
	movq	(%rdx), %rdx
	callq	"flat-map-need-inner"
	popq	%rcx
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end160:
	.size	__curry_Data.Sequence.Producer_6, .Lfunc_end160-__curry_Data.Sequence.Producer_6
	.cfi_endproc

	.globl	__curry_Data.Sequence.Producer_7
	.prefalign	4, .Lfunc_end161, nop
	.type	__curry_Data.Sequence.Producer_7,@function
__curry_Data.Sequence.Producer_7:
	.cfi_startproc
	pushq	%rax
	.cfi_def_cfa_offset 16
	movq	%rdi, %rax
	movq	(%rax), %rdi
	movq	8(%rax), %rsi
	movq	(%rdx), %rdx
	callq	"flat-map-need-inner"
	popq	%rcx
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end161:
	.size	__curry_Data.Sequence.Producer_7, .Lfunc_end161-__curry_Data.Sequence.Producer_7
	.cfi_endproc

	.prefalign	4, .Lfunc_end162, nop
	.type	__tramp_6,@function
__tramp_6:
	.cfi_startproc
	pushq	%rax
	.cfi_def_cfa_offset 16
	movq	(%rdx), %rdi
	callq	"flat-map-transition"
	popq	%rcx
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end162:
	.size	__tramp_6, .Lfunc_end162-__tramp_6
	.cfi_endproc

	.globl	MapAccumulateState
	.prefalign	4, .Lfunc_end163, nop
	.type	MapAccumulateState,@function
MapAccumulateState:
	.cfi_startproc
	subq	$24, %rsp
	.cfi_def_cfa_offset 32
	movq	%rdi, (%rsp)
	movq	%rsi, 8(%rsp)
	movq	%rdx, 16(%rsp)
	xorl	%eax, %eax
	movl	%eax, %edi
	addq	$32, %rdi
	callq	malloc@PLT
	movq	(%rsp), %rdi
	movq	8(%rsp), %rsi
	movq	16(%rsp), %rdx
	movl	$0, (%rax)
	movq	%rdi, 8(%rax)
	movq	%rsi, 16(%rax)
	movq	%rdx, 24(%rax)
	addq	$24, %rsp
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end163:
	.size	MapAccumulateState, .Lfunc_end163-MapAccumulateState
	.cfi_endproc

	.weak	__field_MapAccumulateState_0
	.prefalign	4, .Lfunc_end164, nop
	.type	__field_MapAccumulateState_0,@function
__field_MapAccumulateState_0:
	.cfi_startproc
	movq	8(%rdi), %rax
	retq
.Lfunc_end164:
	.size	__field_MapAccumulateState_0, .Lfunc_end164-__field_MapAccumulateState_0
	.cfi_endproc

	.weak	__field_MapAccumulateState_1
	.prefalign	4, .Lfunc_end165, nop
	.type	__field_MapAccumulateState_1,@function
__field_MapAccumulateState_1:
	.cfi_startproc
	movq	16(%rdi), %rax
	retq
.Lfunc_end165:
	.size	__field_MapAccumulateState_1, .Lfunc_end165-__field_MapAccumulateState_1
	.cfi_endproc

	.weak	__field_MapAccumulateState_2
	.prefalign	4, .Lfunc_end166, nop
	.type	__field_MapAccumulateState_2,@function
__field_MapAccumulateState_2:
	.cfi_startproc
	movq	24(%rdi), %rax
	retq
.Lfunc_end166:
	.size	__field_MapAccumulateState_2, .Lfunc_end166-__field_MapAccumulateState_2
	.cfi_endproc

	.prefalign	4, .Lfunc_end167, nop
	.type	__anon_val_16,@function
__anon_val_16:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$48, %rsp
	movq	%rdi, -16(%rbp)
	movq	%rdx, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB167_2
	leaq	.Lprofile_name.130(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB167_2:
	callq	__monad_live_checkpoint@PLT
	movq	-16(%rbp), %rsi
	leaq	__anon_val_16(%rip), %rdi
	movl	$2, %edx
	movl	$1, %ecx
	callq	rt_value_closure@PLT
	movq	-8(%rbp), %rcx
	movq	%rax, %rsi
	movq	-16(%rbp), %rax
	movq	%rsp, %rdx
	movq	%rdx, %rdi
	addq	$-16, %rdi
	movq	%rdi, %rsp
	movq	%rsi, -16(%rdx)
	movq	(%rcx), %rdx
	movq	%rsp, %rcx
	movq	%rcx, %rsi
	addq	$-16, %rsi
	movq	%rsi, -32(%rbp)
	movq	%rsi, %rsp
	movq	%rdx, -16(%rcx)
	movq	(%rax), %rsi
	movq	%rsp, %rdx
	movq	%rdx, %rcx
	addq	$-16, %rcx
	movq	%rcx, %rsp
	movq	%rsi, -16(%rdx)
	movq	8(%rax), %rdx
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rdx, (%rax)
	movq	(%rcx), %rcx
	movq	%rcx, -40(%rbp)
	movq	(%rax), %rdi
	callq	rt_unbox_int@PLT
	movq	-40(%rbp), %rdi
	movq	%rax, %rsi
	movq	-32(%rbp), %rax
	movq	(%rax), %rdx
	callq	MapAccumulateState@PLT
	movq	%rax, %rdi
	callq	rt_value_opaque@PLT
	movq	%rax, -24(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB167_4
	callq	rt_profile_call_exit@PLT
.LBB167_4:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end167:
	.size	__anon_val_16, .Lfunc_end167-__anon_val_16
	.cfi_endproc

	.prefalign	4, .Lfunc_end168, nop
	.type	__anon_val_17,@function
__anon_val_17:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$48, %rsp
	movq	%rdi, -16(%rbp)
	movq	%rdx, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB168_2
	leaq	.Lprofile_name.134(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB168_2:
	callq	__monad_live_checkpoint@PLT
	movq	-16(%rbp), %rsi
	leaq	__anon_val_17(%rip), %rdi
	movl	$2, %edx
	movl	$1, %ecx
	callq	rt_value_closure@PLT
	movq	-8(%rbp), %rcx
	movq	%rax, %rsi
	movq	-16(%rbp), %rax
	movq	%rsp, %rdx
	movq	%rdx, %rdi
	addq	$-16, %rdi
	movq	%rdi, %rsp
	movq	%rsi, -16(%rdx)
	movq	(%rcx), %rdx
	movq	%rsp, %rcx
	movq	%rcx, %rsi
	addq	$-16, %rsi
	movq	%rsi, -32(%rbp)
	movq	%rsi, %rsp
	movq	%rdx, -16(%rcx)
	movq	(%rax), %rsi
	movq	%rsp, %rdx
	movq	%rdx, %rcx
	addq	$-16, %rcx
	movq	%rcx, %rsp
	movq	%rsi, -16(%rdx)
	movq	8(%rax), %rdx
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rdx, (%rax)
	movq	(%rcx), %rcx
	movq	%rcx, -40(%rbp)
	movq	(%rax), %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	callq	Data_Tuple__fst@PLT
	movq	%rax, %rdi
	callq	rt_unbox_int@PLT
	movq	-40(%rbp), %rdi
	movq	%rax, %rsi
	movq	-32(%rbp), %rax
	movq	(%rax), %rdx
	callq	MapAccumulateState@PLT
	movq	%rax, %rdi
	callq	rt_value_opaque@PLT
	movq	%rax, -24(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB168_4
	callq	rt_profile_call_exit@PLT
.LBB168_4:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end168:
	.size	__anon_val_17, .Lfunc_end168-__anon_val_17
	.cfi_endproc

	.prefalign	4, .Lfunc_end169, nop
	.type	__tramp_7,@function
__tramp_7:
	.cfi_startproc
	pushq	%rax
	.cfi_def_cfa_offset 16
	movq	(%rdx), %rdi
	callq	"map-accumulate-transition"
	popq	%rcx
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end169:
	.size	__tramp_7, .Lfunc_end169-__tramp_7
	.cfi_endproc

	.globl	Data_Sequence_Producer__Filtered
	.prefalign	4, .Lfunc_end170, nop
	.type	Data_Sequence_Producer__Filtered,@function
Data_Sequence_Producer__Filtered:
	.cfi_startproc
	pushq	%rax
	.cfi_def_cfa_offset 16
	movq	%rdi, (%rsp)
	xorl	%eax, %eax
	movl	%eax, %edi
	addq	$24, %rdi
	callq	malloc@PLT
	movq	(%rsp), %rdi
	movl	$0, (%rax)
	movq	%rdi, 8(%rax)
	popq	%rcx
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end170:
	.size	Data_Sequence_Producer__Filtered, .Lfunc_end170-Data_Sequence_Producer__Filtered
	.cfi_endproc

	.weak	Data_Sequence_Producer____field_Filtered_0
	.prefalign	4, .Lfunc_end171, nop
	.type	Data_Sequence_Producer____field_Filtered_0,@function
Data_Sequence_Producer____field_Filtered_0:
	.cfi_startproc
	movq	8(%rdi), %rax
	retq
.Lfunc_end171:
	.size	Data_Sequence_Producer____field_Filtered_0, .Lfunc_end171-Data_Sequence_Producer____field_Filtered_0
	.cfi_endproc

	.globl	Data_Sequence_Producer__Emitted
	.prefalign	4, .Lfunc_end172, nop
	.type	Data_Sequence_Producer__Emitted,@function
Data_Sequence_Producer__Emitted:
	.cfi_startproc
	subq	$24, %rsp
	.cfi_def_cfa_offset 32
	movq	%rdi, 8(%rsp)
	movq	%rsi, 16(%rsp)
	xorl	%eax, %eax
	movl	%eax, %edi
	addq	$24, %rdi
	callq	malloc@PLT
	movq	8(%rsp), %rdi
	movq	16(%rsp), %rsi
	movl	$1, (%rax)
	movq	%rdi, 8(%rax)
	movq	%rsi, 16(%rax)
	addq	$24, %rsp
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end172:
	.size	Data_Sequence_Producer__Emitted, .Lfunc_end172-Data_Sequence_Producer__Emitted
	.cfi_endproc

	.weak	Data_Sequence_Producer____field_Emitted_0
	.prefalign	4, .Lfunc_end173, nop
	.type	Data_Sequence_Producer____field_Emitted_0,@function
Data_Sequence_Producer____field_Emitted_0:
	.cfi_startproc
	movq	8(%rdi), %rax
	retq
.Lfunc_end173:
	.size	Data_Sequence_Producer____field_Emitted_0, .Lfunc_end173-Data_Sequence_Producer____field_Emitted_0
	.cfi_endproc

	.weak	Data_Sequence_Producer____field_Emitted_1
	.prefalign	4, .Lfunc_end174, nop
	.type	Data_Sequence_Producer____field_Emitted_1,@function
Data_Sequence_Producer____field_Emitted_1:
	.cfi_startproc
	movq	16(%rdi), %rax
	retq
.Lfunc_end174:
	.size	Data_Sequence_Producer____field_Emitted_1, .Lfunc_end174-Data_Sequence_Producer____field_Emitted_1
	.cfi_endproc

	.globl	MapFilterAccumulateState
	.prefalign	4, .Lfunc_end175, nop
	.type	MapFilterAccumulateState,@function
MapFilterAccumulateState:
	.cfi_startproc
	subq	$24, %rsp
	.cfi_def_cfa_offset 32
	movq	%rdi, (%rsp)
	movq	%rsi, 8(%rsp)
	movq	%rdx, 16(%rsp)
	xorl	%eax, %eax
	movl	%eax, %edi
	addq	$32, %rdi
	callq	malloc@PLT
	movq	(%rsp), %rdi
	movq	8(%rsp), %rsi
	movq	16(%rsp), %rdx
	movl	$0, (%rax)
	movq	%rdi, 8(%rax)
	movq	%rsi, 16(%rax)
	movq	%rdx, 24(%rax)
	addq	$24, %rsp
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end175:
	.size	MapFilterAccumulateState, .Lfunc_end175-MapFilterAccumulateState
	.cfi_endproc

	.weak	__field_MapFilterAccumulateState_0
	.prefalign	4, .Lfunc_end176, nop
	.type	__field_MapFilterAccumulateState_0,@function
__field_MapFilterAccumulateState_0:
	.cfi_startproc
	movq	8(%rdi), %rax
	retq
.Lfunc_end176:
	.size	__field_MapFilterAccumulateState_0, .Lfunc_end176-__field_MapFilterAccumulateState_0
	.cfi_endproc

	.weak	__field_MapFilterAccumulateState_1
	.prefalign	4, .Lfunc_end177, nop
	.type	__field_MapFilterAccumulateState_1,@function
__field_MapFilterAccumulateState_1:
	.cfi_startproc
	movq	16(%rdi), %rax
	retq
.Lfunc_end177:
	.size	__field_MapFilterAccumulateState_1, .Lfunc_end177-__field_MapFilterAccumulateState_1
	.cfi_endproc

	.weak	__field_MapFilterAccumulateState_2
	.prefalign	4, .Lfunc_end178, nop
	.type	__field_MapFilterAccumulateState_2,@function
__field_MapFilterAccumulateState_2:
	.cfi_startproc
	movq	24(%rdi), %rax
	retq
.Lfunc_end178:
	.size	__field_MapFilterAccumulateState_2, .Lfunc_end178-__field_MapFilterAccumulateState_2
	.cfi_endproc

	.prefalign	4, .Lfunc_end179, nop
	.type	__anon_val_18,@function
__anon_val_18:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$48, %rsp
	movq	%rdi, -16(%rbp)
	movq	%rdx, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB179_2
	leaq	.Lprofile_name.141(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB179_2:
	callq	__monad_live_checkpoint@PLT
	movq	-16(%rbp), %rsi
	leaq	__anon_val_18(%rip), %rdi
	movl	$2, %edx
	movl	$1, %ecx
	callq	rt_value_closure@PLT
	movq	-8(%rbp), %rcx
	movq	%rax, %rsi
	movq	-16(%rbp), %rax
	movq	%rsp, %rdx
	movq	%rdx, %rdi
	addq	$-16, %rdi
	movq	%rdi, %rsp
	movq	%rsi, -16(%rdx)
	movq	(%rcx), %rdx
	movq	%rsp, %rcx
	movq	%rcx, %rsi
	addq	$-16, %rsi
	movq	%rsi, -32(%rbp)
	movq	%rsi, %rsp
	movq	%rdx, -16(%rcx)
	movq	(%rax), %rsi
	movq	%rsp, %rdx
	movq	%rdx, %rcx
	addq	$-16, %rcx
	movq	%rcx, %rsp
	movq	%rsi, -16(%rdx)
	movq	8(%rax), %rdx
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rdx, (%rax)
	movq	(%rcx), %rcx
	movq	%rcx, -40(%rbp)
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_Filtered_0@PLT
	movq	-40(%rbp), %rdi
	movq	%rax, %rsi
	movq	-32(%rbp), %rax
	movq	(%rax), %rdx
	callq	MapFilterAccumulateState@PLT
	movq	%rax, %rdi
	callq	rt_value_opaque@PLT
	movq	%rax, -24(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB179_4
	callq	rt_profile_call_exit@PLT
.LBB179_4:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end179:
	.size	__anon_val_18, .Lfunc_end179-__anon_val_18
	.cfi_endproc

	.prefalign	4, .Lfunc_end180, nop
	.type	__anon_val_19,@function
__anon_val_19:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$48, %rsp
	movq	%rdi, -16(%rbp)
	movq	%rdx, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB180_2
	leaq	.Lprofile_name.142(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB180_2:
	callq	__monad_live_checkpoint@PLT
	movq	-16(%rbp), %rsi
	leaq	__anon_val_19(%rip), %rdi
	movl	$2, %edx
	movl	$1, %ecx
	callq	rt_value_closure@PLT
	movq	-8(%rbp), %rcx
	movq	%rax, %rsi
	movq	-16(%rbp), %rax
	movq	%rsp, %rdx
	movq	%rdx, %rdi
	addq	$-16, %rdi
	movq	%rdi, %rsp
	movq	%rsi, -16(%rdx)
	movq	(%rcx), %rdx
	movq	%rsp, %rcx
	movq	%rcx, %rsi
	addq	$-16, %rsi
	movq	%rsi, -32(%rbp)
	movq	%rsi, %rsp
	movq	%rdx, -16(%rcx)
	movq	(%rax), %rsi
	movq	%rsp, %rdx
	movq	%rdx, %rcx
	addq	$-16, %rcx
	movq	%rcx, %rsp
	movq	%rsi, -16(%rdx)
	movq	8(%rax), %rdx
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rdx, (%rax)
	movq	(%rcx), %rcx
	movq	%rcx, -40(%rbp)
	movq	(%rax), %rdi
	callq	Data_Sequence_Producer____field_Emitted_0@PLT
	movq	-40(%rbp), %rdi
	movq	%rax, %rsi
	movq	-32(%rbp), %rax
	movq	(%rax), %rdx
	callq	MapFilterAccumulateState@PLT
	movq	%rax, %rdi
	callq	rt_value_opaque@PLT
	movq	%rax, -24(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB180_4
	callq	rt_profile_call_exit@PLT
.LBB180_4:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end180:
	.size	__anon_val_19, .Lfunc_end180-__anon_val_19
	.cfi_endproc

	.prefalign	4, .Lfunc_end181, nop
	.type	__anon_val_20,@function
__anon_val_20:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$48, %rsp
	movq	%rdi, -16(%rbp)
	movq	%rdx, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB181_2
	leaq	.Lprofile_name.146(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB181_2:
	callq	__monad_live_checkpoint@PLT
	movq	-16(%rbp), %rsi
	leaq	__anon_val_20(%rip), %rdi
	movl	$2, %edx
	movl	$1, %ecx
	callq	rt_value_closure@PLT
	movq	-8(%rbp), %rcx
	movq	%rax, %rsi
	movq	-16(%rbp), %rax
	movq	%rsp, %rdx
	movq	%rdx, %rdi
	addq	$-16, %rdi
	movq	%rdi, %rsp
	movq	%rsi, -16(%rdx)
	movq	(%rcx), %rdx
	movq	%rsp, %rcx
	movq	%rcx, %rsi
	addq	$-16, %rsi
	movq	%rsi, -32(%rbp)
	movq	%rsi, %rsp
	movq	%rdx, -16(%rcx)
	movq	(%rax), %rsi
	movq	%rsp, %rdx
	movq	%rdx, %rcx
	addq	$-16, %rcx
	movq	%rcx, %rsp
	movq	%rsi, -16(%rdx)
	movq	8(%rax), %rdx
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rdx, (%rax)
	movq	(%rcx), %rcx
	movq	%rcx, -40(%rbp)
	movq	(%rax), %rdi
	callq	rt_unbox_int@PLT
	movq	-40(%rbp), %rdi
	movq	%rax, %rsi
	movq	-32(%rbp), %rax
	movq	(%rax), %rdx
	callq	MapFilterAccumulateState@PLT
	movq	%rax, %rdi
	callq	rt_value_opaque@PLT
	movq	%rax, -24(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB181_4
	callq	rt_profile_call_exit@PLT
.LBB181_4:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end181:
	.size	__anon_val_20, .Lfunc_end181-__anon_val_20
	.cfi_endproc

	.prefalign	4, .Lfunc_end182, nop
	.type	__tramp_8,@function
__tramp_8:
	.cfi_startproc
	pushq	%rax
	.cfi_def_cfa_offset 16
	movq	(%rdx), %rdi
	callq	"map-filter-accumulate-transition"
	popq	%rcx
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end182:
	.size	__tramp_8, .Lfunc_end182-__tramp_8
	.cfi_endproc

	.globl	ScanSeed
	.prefalign	4, .Lfunc_end183, nop
	.type	ScanSeed,@function
ScanSeed:
	.cfi_startproc
	subq	$24, %rsp
	.cfi_def_cfa_offset 32
	movq	%rdi, (%rsp)
	movq	%rsi, 8(%rsp)
	movq	%rdx, 16(%rsp)
	xorl	%eax, %eax
	movl	%eax, %edi
	addq	$32, %rdi
	callq	malloc@PLT
	movq	(%rsp), %rdi
	movq	8(%rsp), %rsi
	movq	16(%rsp), %rdx
	movl	$0, (%rax)
	movq	%rdi, 8(%rax)
	movq	%rsi, 16(%rax)
	movq	%rdx, 24(%rax)
	addq	$24, %rsp
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end183:
	.size	ScanSeed, .Lfunc_end183-ScanSeed
	.cfi_endproc

	.weak	__field_ScanSeed_0
	.prefalign	4, .Lfunc_end184, nop
	.type	__field_ScanSeed_0,@function
__field_ScanSeed_0:
	.cfi_startproc
	movq	8(%rdi), %rax
	retq
.Lfunc_end184:
	.size	__field_ScanSeed_0, .Lfunc_end184-__field_ScanSeed_0
	.cfi_endproc

	.weak	__field_ScanSeed_1
	.prefalign	4, .Lfunc_end185, nop
	.type	__field_ScanSeed_1,@function
__field_ScanSeed_1:
	.cfi_startproc
	movq	16(%rdi), %rax
	retq
.Lfunc_end185:
	.size	__field_ScanSeed_1, .Lfunc_end185-__field_ScanSeed_1
	.cfi_endproc

	.weak	__field_ScanSeed_2
	.prefalign	4, .Lfunc_end186, nop
	.type	__field_ScanSeed_2,@function
__field_ScanSeed_2:
	.cfi_startproc
	movq	24(%rdi), %rax
	retq
.Lfunc_end186:
	.size	__field_ScanSeed_2, .Lfunc_end186-__field_ScanSeed_2
	.cfi_endproc

	.globl	ScanMore
	.prefalign	4, .Lfunc_end187, nop
	.type	ScanMore,@function
ScanMore:
	.cfi_startproc
	subq	$24, %rsp
	.cfi_def_cfa_offset 32
	movq	%rdi, (%rsp)
	movq	%rsi, 8(%rsp)
	movq	%rdx, 16(%rsp)
	xorl	%eax, %eax
	movl	%eax, %edi
	addq	$32, %rdi
	callq	malloc@PLT
	movq	(%rsp), %rdi
	movq	8(%rsp), %rsi
	movq	16(%rsp), %rdx
	movl	$1, (%rax)
	movq	%rdi, 8(%rax)
	movq	%rsi, 16(%rax)
	movq	%rdx, 24(%rax)
	addq	$24, %rsp
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end187:
	.size	ScanMore, .Lfunc_end187-ScanMore
	.cfi_endproc

	.weak	__field_ScanMore_0
	.prefalign	4, .Lfunc_end188, nop
	.type	__field_ScanMore_0,@function
__field_ScanMore_0:
	.cfi_startproc
	movq	8(%rdi), %rax
	retq
.Lfunc_end188:
	.size	__field_ScanMore_0, .Lfunc_end188-__field_ScanMore_0
	.cfi_endproc

	.weak	__field_ScanMore_1
	.prefalign	4, .Lfunc_end189, nop
	.type	__field_ScanMore_1,@function
__field_ScanMore_1:
	.cfi_startproc
	movq	16(%rdi), %rax
	retq
.Lfunc_end189:
	.size	__field_ScanMore_1, .Lfunc_end189-__field_ScanMore_1
	.cfi_endproc

	.weak	__field_ScanMore_2
	.prefalign	4, .Lfunc_end190, nop
	.type	__field_ScanMore_2,@function
__field_ScanMore_2:
	.cfi_startproc
	movq	24(%rdi), %rax
	retq
.Lfunc_end190:
	.size	__field_ScanMore_2, .Lfunc_end190-__field_ScanMore_2
	.cfi_endproc

	.prefalign	4, .Lfunc_end191, nop
	.type	__anon_val_21,@function
__anon_val_21:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$48, %rsp
	movq	%rdi, -16(%rbp)
	movq	%rdx, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB191_2
	leaq	.Lprofile_name.155(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB191_2:
	callq	__monad_live_checkpoint@PLT
	movq	-16(%rbp), %rsi
	leaq	__anon_val_21(%rip), %rdi
	movl	$2, %edx
	movl	$1, %ecx
	callq	rt_value_closure@PLT
	movq	-8(%rbp), %rcx
	movq	%rax, %rsi
	movq	-16(%rbp), %rax
	movq	%rsp, %rdx
	movq	%rdx, %rdi
	addq	$-16, %rdi
	movq	%rdi, %rsp
	movq	%rsi, -16(%rdx)
	movq	(%rcx), %rdx
	movq	%rsp, %rcx
	movq	%rcx, %rsi
	addq	$-16, %rsi
	movq	%rsi, -32(%rbp)
	movq	%rsi, %rsp
	movq	%rdx, -16(%rcx)
	movq	(%rax), %rsi
	movq	%rsp, %rdx
	movq	%rdx, %rcx
	addq	$-16, %rcx
	movq	%rcx, %rsp
	movq	%rsi, -16(%rdx)
	movq	8(%rax), %rdx
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rdx, (%rax)
	movq	(%rcx), %rcx
	movq	%rcx, -40(%rbp)
	movq	(%rax), %rdi
	callq	rt_unbox_int@PLT
	movq	-40(%rbp), %rdi
	movq	%rax, %rsi
	movq	-32(%rbp), %rax
	movq	(%rax), %rdx
	callq	ScanMore@PLT
	movq	%rax, %rdi
	callq	rt_value_opaque@PLT
	movq	%rax, -24(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB191_4
	callq	rt_profile_call_exit@PLT
.LBB191_4:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end191:
	.size	__anon_val_21, .Lfunc_end191-__anon_val_21
	.cfi_endproc

	.prefalign	4, .Lfunc_end192, nop
	.type	__anon_val_22,@function
__anon_val_22:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$48, %rsp
	movq	%rdi, -16(%rbp)
	movq	%rdx, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB192_2
	leaq	.Lprofile_name.159(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB192_2:
	callq	__monad_live_checkpoint@PLT
	movq	-16(%rbp), %rsi
	leaq	__anon_val_22(%rip), %rdi
	movl	$2, %edx
	movl	$1, %ecx
	callq	rt_value_closure@PLT
	movq	-8(%rbp), %rcx
	movq	%rax, %rsi
	movq	-16(%rbp), %rax
	movq	%rsp, %rdx
	movq	%rdx, %rdi
	addq	$-16, %rdi
	movq	%rdi, %rsp
	movq	%rsi, -16(%rdx)
	movq	(%rcx), %rdx
	movq	%rsp, %rcx
	movq	%rcx, %rsi
	addq	$-16, %rsi
	movq	%rsi, -32(%rbp)
	movq	%rsi, %rsp
	movq	%rdx, -16(%rcx)
	movq	(%rax), %rsi
	movq	%rsp, %rdx
	movq	%rdx, %rcx
	addq	$-16, %rcx
	movq	%rcx, %rsp
	movq	%rsi, -16(%rdx)
	movq	8(%rax), %rdx
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rdx, (%rax)
	movq	(%rcx), %rcx
	movq	%rcx, -40(%rbp)
	movq	(%rax), %rdi
	callq	rt_unbox_int@PLT
	movq	-40(%rbp), %rdi
	movq	%rax, %rsi
	movq	-32(%rbp), %rax
	movq	(%rax), %rdx
	callq	ScanMore@PLT
	movq	%rax, %rdi
	callq	rt_value_opaque@PLT
	movq	%rax, -24(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB192_4
	callq	rt_profile_call_exit@PLT
.LBB192_4:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end192:
	.size	__anon_val_22, .Lfunc_end192-__anon_val_22
	.cfi_endproc

	.prefalign	4, .Lfunc_end193, nop
	.type	__tramp_9,@function
__tramp_9:
	.cfi_startproc
	pushq	%rax
	.cfi_def_cfa_offset 16
	movq	(%rdx), %rdi
	callq	"scan-transition"
	popq	%rcx
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end193:
	.size	__tramp_9, .Lfunc_end193-__tramp_9
	.cfi_endproc

	.globl	EnumerateState
	.prefalign	4, .Lfunc_end194, nop
	.type	EnumerateState,@function
EnumerateState:
	.cfi_startproc
	subq	$24, %rsp
	.cfi_def_cfa_offset 32
	movq	%rdi, 8(%rsp)
	movq	%rsi, 16(%rsp)
	xorl	%eax, %eax
	movl	%eax, %edi
	addq	$24, %rdi
	callq	malloc@PLT
	movq	8(%rsp), %rdi
	movq	16(%rsp), %rsi
	movl	$0, (%rax)
	movq	%rdi, 8(%rax)
	movq	%rsi, 16(%rax)
	addq	$24, %rsp
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end194:
	.size	EnumerateState, .Lfunc_end194-EnumerateState
	.cfi_endproc

	.weak	__field_EnumerateState_0
	.prefalign	4, .Lfunc_end195, nop
	.type	__field_EnumerateState_0,@function
__field_EnumerateState_0:
	.cfi_startproc
	movq	8(%rdi), %rax
	retq
.Lfunc_end195:
	.size	__field_EnumerateState_0, .Lfunc_end195-__field_EnumerateState_0
	.cfi_endproc

	.weak	__field_EnumerateState_1
	.prefalign	4, .Lfunc_end196, nop
	.type	__field_EnumerateState_1,@function
__field_EnumerateState_1:
	.cfi_startproc
	movq	16(%rdi), %rax
	retq
.Lfunc_end196:
	.size	__field_EnumerateState_1, .Lfunc_end196-__field_EnumerateState_1
	.cfi_endproc

	.prefalign	4, .Lfunc_end197, nop
	.type	__anon_val_23,@function
__anon_val_23:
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
	je	.LBB197_2
	leaq	.Lprofile_name.166(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB197_2:
	callq	__monad_live_checkpoint@PLT
	movq	-16(%rbp), %rsi
	leaq	__anon_val_23(%rip), %rdi
	movl	$1, %ecx
	movl	%ecx, %edx
	callq	rt_value_closure@PLT
	movq	-8(%rbp), %rcx
	movq	%rax, %rsi
	movq	-16(%rbp), %rax
	movq	%rsp, %rdx
	movq	%rdx, %rdi
	addq	$-16, %rdi
	movq	%rdi, %rsp
	movq	%rsi, -16(%rdx)
	movq	(%rcx), %rdx
	movq	%rsp, %rcx
	movq	%rcx, %rsi
	addq	$-16, %rsi
	movq	%rsi, -32(%rbp)
	movq	%rsi, %rsp
	movq	%rdx, -16(%rcx)
	movq	(%rax), %rdi
	callq	rt_unbox_int@PLT
	movq	%rax, %rdx
	movq	-32(%rbp), %rax
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, %rsp
	movq	%rdx, (%rcx)
	movq	(%rcx), %rdi
	movq	(%rax), %rsi
	callq	EnumerateState@PLT
	movq	%rax, %rdi
	callq	rt_value_opaque@PLT
	movq	%rax, -24(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB197_4
	callq	rt_profile_call_exit@PLT
.LBB197_4:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end197:
	.size	__anon_val_23, .Lfunc_end197-__anon_val_23
	.cfi_endproc

	.prefalign	4, .Lfunc_end198, nop
	.type	__anon_val_24,@function
__anon_val_24:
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
	je	.LBB198_2
	leaq	.Lprofile_name.167(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB198_2:
	callq	__monad_live_checkpoint@PLT
	movq	-16(%rbp), %rsi
	leaq	__anon_val_24(%rip), %rdi
	movl	$1, %ecx
	movl	%ecx, %edx
	callq	rt_value_closure@PLT
	movq	-8(%rbp), %rcx
	movq	%rax, %rsi
	movq	-16(%rbp), %rax
	movq	%rsp, %rdx
	movq	%rdx, %rdi
	addq	$-16, %rdi
	movq	%rdi, %rsp
	movq	%rsi, -16(%rdx)
	movq	(%rcx), %rdx
	movq	%rsp, %rcx
	movq	%rcx, %rsi
	addq	$-16, %rsi
	movq	%rsi, -32(%rbp)
	movq	%rsi, %rsp
	movq	%rdx, -16(%rcx)
	movq	(%rax), %rdi
	callq	rt_unbox_int@PLT
	movq	%rax, %rdx
	movq	-32(%rbp), %rax
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, %rsp
	movq	%rdx, (%rcx)
	movq	(%rcx), %rdi
	addq	$1, %rdi
	movq	(%rax), %rsi
	callq	EnumerateState@PLT
	movq	%rax, %rdi
	callq	rt_value_opaque@PLT
	movq	%rax, -24(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB198_4
	callq	rt_profile_call_exit@PLT
.LBB198_4:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end198:
	.size	__anon_val_24, .Lfunc_end198-__anon_val_24
	.cfi_endproc

	.prefalign	4, .Lfunc_end199, nop
	.type	__tramp_10,@function
__tramp_10:
	.cfi_startproc
	pushq	%rax
	.cfi_def_cfa_offset 16
	movq	(%rdx), %rdi
	callq	"enumerate-transition"
	popq	%rcx
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end199:
	.size	__tramp_10, .Lfunc_end199-__tramp_10
	.cfi_endproc

	.globl	FirstValue
	.prefalign	4, .Lfunc_end200, nop
	.type	FirstValue,@function
FirstValue:
	.cfi_startproc
	subq	$24, %rsp
	.cfi_def_cfa_offset 32
	movq	%rdi, 8(%rsp)
	movq	%rsi, 16(%rsp)
	xorl	%eax, %eax
	movl	%eax, %edi
	addq	$32, %rdi
	callq	malloc@PLT
	movq	8(%rsp), %rdi
	movq	16(%rsp), %rsi
	movl	$0, (%rax)
	movq	%rdi, 8(%rax)
	movq	%rsi, 16(%rax)
	addq	$24, %rsp
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end200:
	.size	FirstValue, .Lfunc_end200-FirstValue
	.cfi_endproc

	.weak	__field_FirstValue_0
	.prefalign	4, .Lfunc_end201, nop
	.type	__field_FirstValue_0,@function
__field_FirstValue_0:
	.cfi_startproc
	movq	8(%rdi), %rax
	retq
.Lfunc_end201:
	.size	__field_FirstValue_0, .Lfunc_end201-__field_FirstValue_0
	.cfi_endproc

	.weak	__field_FirstValue_1
	.prefalign	4, .Lfunc_end202, nop
	.type	__field_FirstValue_1,@function
__field_FirstValue_1:
	.cfi_startproc
	movq	16(%rdi), %rax
	retq
.Lfunc_end202:
	.size	__field_FirstValue_1, .Lfunc_end202-__field_FirstValue_1
	.cfi_endproc

	.globl	NeedValue
	.prefalign	4, .Lfunc_end203, nop
	.type	NeedValue,@function
NeedValue:
	.cfi_startproc
	subq	$24, %rsp
	.cfi_def_cfa_offset 32
	movq	%rdi, 8(%rsp)
	movq	%rsi, 16(%rsp)
	xorl	%eax, %eax
	movl	%eax, %edi
	addq	$32, %rdi
	callq	malloc@PLT
	movq	8(%rsp), %rdi
	movq	16(%rsp), %rsi
	movl	$1, (%rax)
	movq	%rdi, 8(%rax)
	movq	%rsi, 16(%rax)
	addq	$24, %rsp
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end203:
	.size	NeedValue, .Lfunc_end203-NeedValue
	.cfi_endproc

	.weak	__field_NeedValue_0
	.prefalign	4, .Lfunc_end204, nop
	.type	__field_NeedValue_0,@function
__field_NeedValue_0:
	.cfi_startproc
	movq	8(%rdi), %rax
	retq
.Lfunc_end204:
	.size	__field_NeedValue_0, .Lfunc_end204-__field_NeedValue_0
	.cfi_endproc

	.weak	__field_NeedValue_1
	.prefalign	4, .Lfunc_end205, nop
	.type	__field_NeedValue_1,@function
__field_NeedValue_1:
	.cfi_startproc
	movq	16(%rdi), %rax
	retq
.Lfunc_end205:
	.size	__field_NeedValue_1, .Lfunc_end205-__field_NeedValue_1
	.cfi_endproc

	.globl	BufferedValue
	.prefalign	4, .Lfunc_end206, nop
	.type	BufferedValue,@function
BufferedValue:
	.cfi_startproc
	subq	$24, %rsp
	.cfi_def_cfa_offset 32
	movq	%rdi, (%rsp)
	movq	%rsi, 8(%rsp)
	movq	%rdx, 16(%rsp)
	xorl	%eax, %eax
	movl	%eax, %edi
	addq	$32, %rdi
	callq	malloc@PLT
	movq	(%rsp), %rdi
	movq	8(%rsp), %rsi
	movq	16(%rsp), %rdx
	movl	$2, (%rax)
	movq	%rdi, 8(%rax)
	movq	%rsi, 16(%rax)
	movq	%rdx, 24(%rax)
	addq	$24, %rsp
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end206:
	.size	BufferedValue, .Lfunc_end206-BufferedValue
	.cfi_endproc

	.weak	__field_BufferedValue_0
	.prefalign	4, .Lfunc_end207, nop
	.type	__field_BufferedValue_0,@function
__field_BufferedValue_0:
	.cfi_startproc
	movq	8(%rdi), %rax
	retq
.Lfunc_end207:
	.size	__field_BufferedValue_0, .Lfunc_end207-__field_BufferedValue_0
	.cfi_endproc

	.weak	__field_BufferedValue_1
	.prefalign	4, .Lfunc_end208, nop
	.type	__field_BufferedValue_1,@function
__field_BufferedValue_1:
	.cfi_startproc
	movq	16(%rdi), %rax
	retq
.Lfunc_end208:
	.size	__field_BufferedValue_1, .Lfunc_end208-__field_BufferedValue_1
	.cfi_endproc

	.weak	__field_BufferedValue_2
	.prefalign	4, .Lfunc_end209, nop
	.type	__field_BufferedValue_2,@function
__field_BufferedValue_2:
	.cfi_startproc
	movq	24(%rdi), %rax
	retq
.Lfunc_end209:
	.size	__field_BufferedValue_2, .Lfunc_end209-__field_BufferedValue_2
	.cfi_endproc

	.prefalign	4, .Lfunc_end210, nop
	.type	__anon_val_25,@function
__anon_val_25:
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
	je	.LBB210_2
	leaq	.Lprofile_name.176(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB210_2:
	callq	__monad_live_checkpoint@PLT
	movq	-16(%rbp), %rsi
	leaq	__anon_val_25(%rip), %rdi
	movl	$1, %ecx
	movl	%ecx, %edx
	callq	rt_value_closure@PLT
	movq	-16(%rbp), %rcx
	movq	%rax, %rsi
	movq	-8(%rbp), %rax
	movq	%rsp, %rdx
	movq	%rdx, %rdi
	addq	$-16, %rdi
	movq	%rdi, %rsp
	movq	%rsi, -16(%rdx)
	movq	(%rax), %rsi
	movq	%rsp, %rdx
	movq	%rdx, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rsi, -16(%rdx)
	movq	(%rcx), %rdx
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, %rsp
	movq	%rdx, (%rcx)
	movq	(%rcx), %rdi
	movq	(%rax), %rsi
	callq	FirstValue@PLT
	movq	%rax, %rdi
	callq	rt_value_opaque@PLT
	movq	%rax, -24(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB210_4
	callq	rt_profile_call_exit@PLT
.LBB210_4:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end210:
	.size	__anon_val_25, .Lfunc_end210-__anon_val_25
	.cfi_endproc

	.prefalign	4, .Lfunc_end211, nop
	.type	__anon_val_26,@function
__anon_val_26:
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
	je	.LBB211_2
	leaq	.Lprofile_name.177(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB211_2:
	callq	__monad_live_checkpoint@PLT
	movq	-16(%rbp), %rsi
	leaq	__anon_val_26(%rip), %rdi
	movl	$1, %ecx
	movl	%ecx, %edx
	callq	rt_value_closure@PLT
	movq	-16(%rbp), %rcx
	movq	%rax, %rsi
	movq	-8(%rbp), %rax
	movq	%rsp, %rdx
	movq	%rdx, %rdi
	addq	$-16, %rdi
	movq	%rdi, %rsp
	movq	%rsi, -16(%rdx)
	movq	(%rax), %rsi
	movq	%rsp, %rdx
	movq	%rdx, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rsi, -16(%rdx)
	movq	(%rcx), %rdx
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, %rsp
	movq	%rdx, (%rcx)
	movq	(%rcx), %rdi
	movq	(%rax), %rsi
	callq	NeedValue@PLT
	movq	%rax, %rdi
	callq	rt_value_opaque@PLT
	movq	%rax, -24(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB211_4
	callq	rt_profile_call_exit@PLT
.LBB211_4:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end211:
	.size	__anon_val_26, .Lfunc_end211-__anon_val_26
	.cfi_endproc

	.prefalign	4, .Lfunc_end212, nop
	.type	__anon_val_27,@function
__anon_val_27:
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
	je	.LBB212_2
	leaq	.Lprofile_name.181(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB212_2:
	callq	__monad_live_checkpoint@PLT
	movq	-16(%rbp), %rsi
	leaq	__anon_val_27(%rip), %rdi
	movl	$1, %ecx
	movl	%ecx, %edx
	callq	rt_value_closure@PLT
	movq	-16(%rbp), %rcx
	movq	%rax, %rsi
	movq	-8(%rbp), %rax
	movq	%rsp, %rdx
	movq	%rdx, %rdi
	addq	$-16, %rdi
	movq	%rdi, %rsp
	movq	%rsi, -16(%rdx)
	movq	(%rax), %rsi
	movq	%rsp, %rdx
	movq	%rdx, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rsi, -16(%rdx)
	movq	(%rcx), %rdx
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, %rsp
	movq	%rdx, (%rcx)
	movq	(%rcx), %rdi
	movq	(%rax), %rsi
	callq	NeedValue@PLT
	movq	%rax, %rdi
	callq	rt_value_opaque@PLT
	movq	%rax, -24(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB212_4
	callq	rt_profile_call_exit@PLT
.LBB212_4:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end212:
	.size	__anon_val_27, .Lfunc_end212-__anon_val_27
	.cfi_endproc

	.prefalign	4, .Lfunc_end213, nop
	.type	__anon_val_28,@function
__anon_val_28:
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
	je	.LBB213_2
	leaq	.Lprofile_name.185(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB213_2:
	callq	__monad_live_checkpoint@PLT
	movq	-16(%rbp), %rsi
	leaq	__anon_val_28(%rip), %rdi
	movl	$1, %ecx
	movl	%ecx, %edx
	callq	rt_value_closure@PLT
	movq	-8(%rbp), %rcx
	movq	%rax, %rsi
	movq	-16(%rbp), %rax
	movq	%rsp, %rdx
	movq	%rdx, %rdi
	addq	$-16, %rdi
	movq	%rdi, %rsp
	movq	%rsi, -16(%rdx)
	movq	(%rcx), %rdx
	movq	%rsp, %rcx
	movq	%rcx, %rsi
	addq	$-16, %rsi
	movq	%rsi, -32(%rbp)
	movq	%rsi, %rsp
	movq	%rdx, -16(%rcx)
	movq	(%rax), %rcx
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	movq	(%rax), %rdi
	callq	__field_BufferedValue_0@PLT
	movq	%rax, %rdi
	movq	-32(%rbp), %rax
	movq	(%rax), %rsi
	callq	NeedValue@PLT
	movq	%rax, %rdi
	callq	rt_value_opaque@PLT
	movq	%rax, -24(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB213_4
	callq	rt_profile_call_exit@PLT
.LBB213_4:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end213:
	.size	__anon_val_28, .Lfunc_end213-__anon_val_28
	.cfi_endproc

	.prefalign	4, .Lfunc_end214, nop
	.type	__tramp_11,@function
__tramp_11:
	.cfi_startproc
	pushq	%rax
	.cfi_def_cfa_offset 16
	movq	(%rdx), %rdi
	callq	"intersperse-transition"
	popq	%rcx
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end214:
	.size	__tramp_11, .Lfunc_end214-__tramp_11
	.cfi_endproc

	.type	__init_Data_Sequence_Producer_guard,@object
	.local	__init_Data_Sequence_Producer_guard
	.comm	__init_Data_Sequence_Producer_guard,1,1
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
	.asciz	"producer"
	.size	.Lprofile_name, 9

	.type	.Lprofile_name.9,@object
.Lprofile_name.9:
	.asciz	"map-step-element"
	.size	.Lprofile_name.9, 17

	.type	.Lerr_msg,@object
.Lerr_msg:
	.asciz	"called undefined function 'map-step-element'"
	.size	.Lerr_msg, 45

	.type	.Lerr_file,@object
.Lerr_file:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Sequence/Producer.mon"
	.size	.Lerr_file, 70

	.type	.Lprofile_name.10,@object
.Lprofile_name.10:
	.asciz	"map-step-state"
	.size	.Lprofile_name.10, 15

	.type	.Lerr_msg.11,@object
.Lerr_msg.11:
	.asciz	"called undefined function 'map-step-state'"
	.size	.Lerr_msg.11, 43

	.type	.Lerr_file.12,@object
.Lerr_file.12:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Sequence/Producer.mon"
	.size	.Lerr_file.12, 70

	.type	.Lprofile_name.13,@object
.Lprofile_name.13:
	.asciz	"map-producer-transition"
	.size	.Lprofile_name.13, 24

	.type	.Lprofile_name.14,@object
.Lprofile_name.14:
	.asciz	"advance-producer"
	.size	.Lprofile_name.14, 17

	.type	.Lprofile_name.15,@object
.Lprofile_name.15:
	.asciz	"__anon_val_1"
	.size	.Lprofile_name.15, 13

	.type	.Lerr_msg.16,@object
.Lerr_msg.16:
	.asciz	"called undefined function 'advance-producer'"
	.size	.Lerr_msg.16, 45

	.type	.Lerr_file.17,@object
.Lerr_file.17:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Sequence/Producer.mon"
	.size	.Lerr_file.17, 70

	.type	.Lprofile_name.18,@object
.Lprofile_name.18:
	.asciz	"observation-result"
	.size	.Lprofile_name.18, 19

	.type	.Lerr_msg.19,@object
.Lerr_msg.19:
	.asciz	"called undefined function 'observation-result'"
	.size	.Lerr_msg.19, 47

	.type	.Lerr_file.20,@object
.Lerr_file.20:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Sequence/Producer.mon"
	.size	.Lerr_file.20, 70

	.type	.Lprofile_name.21,@object
.Lprofile_name.21:
	.asciz	"demand-producer"
	.size	.Lprofile_name.21, 16

	.type	.Lprofile_name.22,@object
.Lprofile_name.22:
	.asciz	"observe-machine-step"
	.size	.Lprofile_name.22, 21

	.type	.Lprofile_name.23,@object
.Lprofile_name.23:
	.asciz	"observe-machine"
	.size	.Lprofile_name.23, 16

	.type	.Lprofile_name.24,@object
.Lprofile_name.24:
	.asciz	"observe-producer"
	.size	.Lprofile_name.24, 17

	.type	.Lprofile_name.25,@object
.Lprofile_name.25:
	.asciz	"filter-step"
	.size	.Lprofile_name.25, 12

	.type	.Lerr_msg.26,@object
.Lerr_msg.26:
	.asciz	"called undefined function 'filter-step'"
	.size	.Lerr_msg.26, 40

	.type	.Lerr_file.27,@object
.Lerr_file.27:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Sequence/Producer.mon"
	.size	.Lerr_file.27, 70

	.type	.Lprofile_name.28,@object
.Lprofile_name.28:
	.asciz	"filter-transition"
	.size	.Lprofile_name.28, 18

	.type	.Lprofile_name.29,@object
.Lprofile_name.29:
	.asciz	"filter-producer"
	.size	.Lprofile_name.29, 16

	.type	.Lerr_msg.30,@object
.Lerr_msg.30:
	.asciz	"called undefined function 'filter-producer'"
	.size	.Lerr_msg.30, 44

	.type	.Lerr_file.31,@object
.Lerr_file.31:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Sequence/Producer.mon"
	.size	.Lerr_file.31, 70

	.type	.Lprofile_name.32,@object
.Lprofile_name.32:
	.asciz	"take-next"
	.size	.Lprofile_name.32, 10

	.type	.Lprofile_name.33,@object
.Lprofile_name.33:
	.asciz	"__anon_val_2"
	.size	.Lprofile_name.33, 13

	.type	.Lprofile_name.34,@object
.Lprofile_name.34:
	.asciz	"__anon_val_3"
	.size	.Lprofile_name.34, 13

	.type	.Lerr_msg.35,@object
.Lerr_msg.35:
	.asciz	"called undefined function 'take-next'"
	.size	.Lerr_msg.35, 38

	.type	.Lerr_file.36,@object
.Lerr_file.36:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Sequence/Producer.mon"
	.size	.Lerr_file.36, 70

	.type	.Lprofile_name.37,@object
.Lprofile_name.37:
	.asciz	"take-transition"
	.size	.Lprofile_name.37, 16

	.type	.Lerr_msg.38,@object
.Lerr_msg.38:
	.asciz	"called undefined function 'take-transition'"
	.size	.Lerr_msg.38, 44

	.type	.Lerr_file.39,@object
.Lerr_file.39:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Sequence/Producer.mon"
	.size	.Lerr_file.39, 70

	.type	.Lprofile_name.40,@object
.Lprofile_name.40:
	.asciz	"take-producer"
	.size	.Lprofile_name.40, 14

	.type	.Lfn_name,@object
.Lfn_name:
	.asciz	"take-transition"
	.size	.Lfn_name, 16

	.type	.Lerr_msg.41,@object
.Lerr_msg.41:
	.asciz	"called undefined function 'take-producer'"
	.size	.Lerr_msg.41, 42

	.type	.Lerr_file.42,@object
.Lerr_file.42:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Sequence/Producer.mon"
	.size	.Lerr_file.42, 70

	.type	.Lprofile_name.43,@object
.Lprofile_name.43:
	.asciz	"pass-drop-step"
	.size	.Lprofile_name.43, 15

	.type	.Lprofile_name.44,@object
.Lprofile_name.44:
	.asciz	"__anon_val_4"
	.size	.Lprofile_name.44, 13

	.type	.Lprofile_name.45,@object
.Lprofile_name.45:
	.asciz	"drop-next"
	.size	.Lprofile_name.45, 10

	.type	.Lprofile_name.46,@object
.Lprofile_name.46:
	.asciz	"__anon_val_5"
	.size	.Lprofile_name.46, 13

	.type	.Lprofile_name.47,@object
.Lprofile_name.47:
	.asciz	"__anon_val_6"
	.size	.Lprofile_name.47, 13

	.type	.Lerr_msg.48,@object
.Lerr_msg.48:
	.asciz	"called undefined function 'drop-next'"
	.size	.Lerr_msg.48, 38

	.type	.Lerr_file.49,@object
.Lerr_file.49:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Sequence/Producer.mon"
	.size	.Lerr_file.49, 70

	.type	.Lprofile_name.50,@object
.Lprofile_name.50:
	.asciz	"drop-transition"
	.size	.Lprofile_name.50, 16

	.type	.Lerr_msg.51,@object
.Lerr_msg.51:
	.asciz	"called undefined function 'drop-transition'"
	.size	.Lerr_msg.51, 44

	.type	.Lerr_file.52,@object
.Lerr_file.52:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Sequence/Producer.mon"
	.size	.Lerr_file.52, 70

	.type	.Lprofile_name.53,@object
.Lprofile_name.53:
	.asciz	"drop-producer"
	.size	.Lprofile_name.53, 14

	.type	.Lfn_name.54,@object
.Lfn_name.54:
	.asciz	"drop-transition"
	.size	.Lfn_name.54, 16

	.type	.Lerr_msg.55,@object
.Lerr_msg.55:
	.asciz	"called undefined function 'drop-producer'"
	.size	.Lerr_msg.55, 42

	.type	.Lerr_file.56,@object
.Lerr_file.56:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Sequence/Producer.mon"
	.size	.Lerr_file.56, 70

	.type	.Lprofile_name.57,@object
.Lprofile_name.57:
	.asciz	"take-while-next"
	.size	.Lprofile_name.57, 16

	.type	.Lprofile_name.58,@object
.Lprofile_name.58:
	.asciz	"__anon_val_7"
	.size	.Lprofile_name.58, 13

	.type	.Lprofile_name.59,@object
.Lprofile_name.59:
	.asciz	"__anon_val_8"
	.size	.Lprofile_name.59, 13

	.type	.Lerr_msg.60,@object
.Lerr_msg.60:
	.asciz	"called undefined function 'take-while-next'"
	.size	.Lerr_msg.60, 44

	.type	.Lerr_file.61,@object
.Lerr_file.61:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Sequence/Producer.mon"
	.size	.Lerr_file.61, 70

	.type	.Lprofile_name.62,@object
.Lprofile_name.62:
	.asciz	"take-while-transition"
	.size	.Lprofile_name.62, 22

	.type	.Lerr_msg.63,@object
.Lerr_msg.63:
	.asciz	"called undefined function 'take-while-transition'"
	.size	.Lerr_msg.63, 50

	.type	.Lerr_file.64,@object
.Lerr_file.64:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Sequence/Producer.mon"
	.size	.Lerr_file.64, 70

	.type	.Lprofile_name.65,@object
.Lprofile_name.65:
	.asciz	"take-while-producer"
	.size	.Lprofile_name.65, 20

	.type	.Lfn_name.66,@object
.Lfn_name.66:
	.asciz	"take-while-transition"
	.size	.Lfn_name.66, 22

	.type	.Lerr_msg.67,@object
.Lerr_msg.67:
	.asciz	"called undefined function 'take-while-producer'"
	.size	.Lerr_msg.67, 48

	.type	.Lerr_file.68,@object
.Lerr_file.68:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Sequence/Producer.mon"
	.size	.Lerr_file.68, 70

	.type	.Lprofile_name.69,@object
.Lprofile_name.69:
	.asciz	"passing-next"
	.size	.Lprofile_name.69, 13

	.type	.Lprofile_name.70,@object
.Lprofile_name.70:
	.asciz	"__anon_val_9"
	.size	.Lprofile_name.70, 13

	.type	.Lprofile_name.71,@object
.Lprofile_name.71:
	.asciz	"dropping-next"
	.size	.Lprofile_name.71, 14

	.type	.Lprofile_name.72,@object
.Lprofile_name.72:
	.asciz	"__anon_val_10"
	.size	.Lprofile_name.72, 14

	.type	.Lprofile_name.73,@object
.Lprofile_name.73:
	.asciz	"__anon_val_11"
	.size	.Lprofile_name.73, 14

	.type	.Lprofile_name.74,@object
.Lprofile_name.74:
	.asciz	"__anon_val_12"
	.size	.Lprofile_name.74, 14

	.type	.Lerr_msg.75,@object
.Lerr_msg.75:
	.asciz	"called undefined function 'dropping-next'"
	.size	.Lerr_msg.75, 42

	.type	.Lerr_file.76,@object
.Lerr_file.76:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Sequence/Producer.mon"
	.size	.Lerr_file.76, 70

	.type	.Lprofile_name.77,@object
.Lprofile_name.77:
	.asciz	"drop-while-transition"
	.size	.Lprofile_name.77, 22

	.type	.Lerr_msg.78,@object
.Lerr_msg.78:
	.asciz	"called undefined function 'drop-while-transition'"
	.size	.Lerr_msg.78, 50

	.type	.Lerr_file.79,@object
.Lerr_file.79:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Sequence/Producer.mon"
	.size	.Lerr_file.79, 70

	.type	.Lprofile_name.80,@object
.Lprofile_name.80:
	.asciz	"drop-while-producer"
	.size	.Lprofile_name.80, 20

	.type	.Lfn_name.81,@object
.Lfn_name.81:
	.asciz	"drop-while-transition"
	.size	.Lfn_name.81, 22

	.type	.Lerr_msg.82,@object
.Lerr_msg.82:
	.asciz	"called undefined function 'drop-while-producer'"
	.size	.Lerr_msg.82, 48

	.type	.Lerr_file.83,@object
.Lerr_file.83:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Sequence/Producer.mon"
	.size	.Lerr_file.83, 70

	.type	.Lprofile_name.84,@object
.Lprofile_name.84:
	.asciz	"append-right-next"
	.size	.Lprofile_name.84, 18

	.type	.Lprofile_name.85,@object
.Lprofile_name.85:
	.asciz	"__anon_val_13"
	.size	.Lprofile_name.85, 14

	.type	.Lprofile_name.86,@object
.Lprofile_name.86:
	.asciz	"append-left-next"
	.size	.Lprofile_name.86, 17

	.type	.Lprofile_name.87,@object
.Lprofile_name.87:
	.asciz	"__anon_val_14"
	.size	.Lprofile_name.87, 14

	.type	.Lprofile_name.88,@object
.Lprofile_name.88:
	.asciz	"__anon_val_15"
	.size	.Lprofile_name.88, 14

	.type	.Lerr_msg.89,@object
.Lerr_msg.89:
	.asciz	"called undefined function 'append-left-next'"
	.size	.Lerr_msg.89, 45

	.type	.Lerr_file.90,@object
.Lerr_file.90:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Sequence/Producer.mon"
	.size	.Lerr_file.90, 70

	.type	.Lprofile_name.91,@object
.Lprofile_name.91:
	.asciz	"append-transition"
	.size	.Lprofile_name.91, 18

	.type	.Lerr_msg.92,@object
.Lerr_msg.92:
	.asciz	"called undefined function 'append-transition'"
	.size	.Lerr_msg.92, 46

	.type	.Lerr_file.93,@object
.Lerr_file.93:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Sequence/Producer.mon"
	.size	.Lerr_file.93, 70

	.type	.Lprofile_name.94,@object
.Lprofile_name.94:
	.asciz	"append-producer"
	.size	.Lprofile_name.94, 16

	.type	.Lfn_name.95,@object
.Lfn_name.95:
	.asciz	"append-transition"
	.size	.Lfn_name.95, 18

	.type	.Lerr_msg.96,@object
.Lerr_msg.96:
	.asciz	"called undefined function 'append-producer'"
	.size	.Lerr_msg.96, 44

	.type	.Lerr_file.97,@object
.Lerr_file.97:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Sequence/Producer.mon"
	.size	.Lerr_file.97, 70

	.type	.Lprofile_name.98,@object
.Lprofile_name.98:
	.asciz	"zip-left-state"
	.size	.Lprofile_name.98, 15

	.type	.Lprofile_name.99,@object
.Lprofile_name.99:
	.asciz	"zip-right-state"
	.size	.Lprofile_name.99, 16

	.type	.Lprofile_name.100,@object
.Lprofile_name.100:
	.asciz	"zip-left-next"
	.size	.Lprofile_name.100, 14

	.type	.Lerr_msg.101,@object
.Lerr_msg.101:
	.asciz	"called undefined function 'zip-left-next'"
	.size	.Lerr_msg.101, 42

	.type	.Lerr_file.102,@object
.Lerr_file.102:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Sequence/Producer.mon"
	.size	.Lerr_file.102, 70

	.type	.Lprofile_name.103,@object
.Lprofile_name.103:
	.asciz	"zip-right-next"
	.size	.Lprofile_name.103, 15

	.type	.Lerr_msg.104,@object
.Lerr_msg.104:
	.asciz	"called undefined function 'zip-right-next'"
	.size	.Lerr_msg.104, 43

	.type	.Lerr_file.105,@object
.Lerr_file.105:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Sequence/Producer.mon"
	.size	.Lerr_file.105, 70

	.type	.Lprofile_name.106,@object
.Lprofile_name.106:
	.asciz	"zip-left-deferred-step"
	.size	.Lprofile_name.106, 23

	.type	.Lprofile_name.107,@object
.Lprofile_name.107:
	.asciz	"zip-left-deferred-transition"
	.size	.Lprofile_name.107, 29

	.type	.Lprofile_name.108,@object
.Lprofile_name.108:
	.asciz	"zip-transition"
	.size	.Lprofile_name.108, 15

	.type	.Lerr_msg.109,@object
.Lerr_msg.109:
	.asciz	"called undefined function 'zip-transition'"
	.size	.Lerr_msg.109, 43

	.type	.Lerr_file.110,@object
.Lerr_file.110:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Sequence/Producer.mon"
	.size	.Lerr_file.110, 70

	.type	.Lprofile_name.111,@object
.Lprofile_name.111:
	.asciz	"zip-producer"
	.size	.Lprofile_name.111, 13

	.type	.Lfn_name.112,@object
.Lfn_name.112:
	.asciz	"zip-transition"
	.size	.Lfn_name.112, 15

	.type	.Lerr_msg.113,@object
.Lerr_msg.113:
	.asciz	"called undefined function 'zip-producer'"
	.size	.Lerr_msg.113, 41

	.type	.Lerr_file.114,@object
.Lerr_file.114:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Sequence/Producer.mon"
	.size	.Lerr_file.114, 70

	.type	.Lprofile_name.115,@object
.Lprofile_name.115:
	.asciz	"zip-with-producer"
	.size	.Lprofile_name.115, 18

	.type	.Lprofile_name.116,@object
.Lprofile_name.116:
	.asciz	"flat-map-need-outer"
	.size	.Lprofile_name.116, 20

	.type	.Lprofile_name.117,@object
.Lprofile_name.117:
	.asciz	"flat-map-need-inner"
	.size	.Lprofile_name.117, 20

	.type	.Lprofile_name.118,@object
.Lprofile_name.118:
	.asciz	"flat-map-outer-next"
	.size	.Lprofile_name.118, 20

	.type	.Lerr_msg.119,@object
.Lerr_msg.119:
	.asciz	"called undefined function 'flat-map-outer-next'"
	.size	.Lerr_msg.119, 48

	.type	.Lerr_file.120,@object
.Lerr_file.120:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Sequence/Producer.mon"
	.size	.Lerr_file.120, 70

	.type	.Lprofile_name.121,@object
.Lprofile_name.121:
	.asciz	"flat-map-inner-next"
	.size	.Lprofile_name.121, 20

	.type	.Lerr_msg.122,@object
.Lerr_msg.122:
	.asciz	"called undefined function 'flat-map-inner-next'"
	.size	.Lerr_msg.122, 48

	.type	.Lerr_file.123,@object
.Lerr_file.123:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Sequence/Producer.mon"
	.size	.Lerr_file.123, 70

	.type	.Lprofile_name.124,@object
.Lprofile_name.124:
	.asciz	"flat-map-transition"
	.size	.Lprofile_name.124, 20

	.type	.Lerr_msg.125,@object
.Lerr_msg.125:
	.asciz	"called undefined function 'flat-map-transition'"
	.size	.Lerr_msg.125, 48

	.type	.Lerr_file.126,@object
.Lerr_file.126:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Sequence/Producer.mon"
	.size	.Lerr_file.126, 70

	.type	.Lprofile_name.127,@object
.Lprofile_name.127:
	.asciz	"flat-map-producer"
	.size	.Lprofile_name.127, 18

	.type	.Lfn_name.128,@object
.Lfn_name.128:
	.asciz	"flat-map-transition"
	.size	.Lfn_name.128, 20

	.type	.Lprofile_name.129,@object
.Lprofile_name.129:
	.asciz	"map-accumulate-next"
	.size	.Lprofile_name.129, 20

	.type	.Lprofile_name.130,@object
.Lprofile_name.130:
	.asciz	"__anon_val_16"
	.size	.Lprofile_name.130, 14

	.type	.Lerr_msg.131,@object
.Lerr_msg.131:
	.asciz	"called undefined function 'map-accumulate-next'"
	.size	.Lerr_msg.131, 48

	.type	.Lerr_file.132,@object
.Lerr_file.132:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Sequence/Producer.mon"
	.size	.Lerr_file.132, 70

	.type	.Lprofile_name.133,@object
.Lprofile_name.133:
	.asciz	"map-accumulate-yield"
	.size	.Lprofile_name.133, 21

	.type	.Lprofile_name.134,@object
.Lprofile_name.134:
	.asciz	"__anon_val_17"
	.size	.Lprofile_name.134, 14

	.type	.Lprofile_name.135,@object
.Lprofile_name.135:
	.asciz	"map-accumulate-transition"
	.size	.Lprofile_name.135, 26

	.type	.Lerr_msg.136,@object
.Lerr_msg.136:
	.asciz	"called undefined function 'map-accumulate-transition'"
	.size	.Lerr_msg.136, 54

	.type	.Lerr_file.137,@object
.Lerr_file.137:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Sequence/Producer.mon"
	.size	.Lerr_file.137, 70

	.type	.Lprofile_name.138,@object
.Lprofile_name.138:
	.asciz	"map-accumulate-producer"
	.size	.Lprofile_name.138, 24

	.type	.Lfn_name.139,@object
.Lfn_name.139:
	.asciz	"map-accumulate-transition"
	.size	.Lfn_name.139, 26

	.type	.Lprofile_name.140,@object
.Lprofile_name.140:
	.asciz	"map-filter-result"
	.size	.Lprofile_name.140, 18

	.type	.Lprofile_name.141,@object
.Lprofile_name.141:
	.asciz	"__anon_val_18"
	.size	.Lprofile_name.141, 14

	.type	.Lprofile_name.142,@object
.Lprofile_name.142:
	.asciz	"__anon_val_19"
	.size	.Lprofile_name.142, 14

	.type	.Lerr_msg.143,@object
.Lerr_msg.143:
	.asciz	"called undefined function 'map-filter-result'"
	.size	.Lerr_msg.143, 46

	.type	.Lerr_file.144,@object
.Lerr_file.144:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Sequence/Producer.mon"
	.size	.Lerr_file.144, 70

	.type	.Lprofile_name.145,@object
.Lprofile_name.145:
	.asciz	"map-filter-accumulate-next"
	.size	.Lprofile_name.145, 27

	.type	.Lprofile_name.146,@object
.Lprofile_name.146:
	.asciz	"__anon_val_20"
	.size	.Lprofile_name.146, 14

	.type	.Lerr_msg.147,@object
.Lerr_msg.147:
	.asciz	"called undefined function 'map-filter-accumulate-next'"
	.size	.Lerr_msg.147, 55

	.type	.Lerr_file.148,@object
.Lerr_file.148:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Sequence/Producer.mon"
	.size	.Lerr_file.148, 70

	.type	.Lprofile_name.149,@object
.Lprofile_name.149:
	.asciz	"map-filter-accumulate-transition"
	.size	.Lprofile_name.149, 33

	.type	.Lerr_msg.150,@object
.Lerr_msg.150:
	.asciz	"called undefined function 'map-filter-accumulate-transition'"
	.size	.Lerr_msg.150, 61

	.type	.Lerr_file.151,@object
.Lerr_file.151:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Sequence/Producer.mon"
	.size	.Lerr_file.151, 70

	.type	.Lprofile_name.152,@object
.Lprofile_name.152:
	.asciz	"map-filter-accumulate-producer"
	.size	.Lprofile_name.152, 31

	.type	.Lfn_name.153,@object
.Lfn_name.153:
	.asciz	"map-filter-accumulate-transition"
	.size	.Lfn_name.153, 33

	.type	.Lprofile_name.154,@object
.Lprofile_name.154:
	.asciz	"scan-more-next"
	.size	.Lprofile_name.154, 15

	.type	.Lprofile_name.155,@object
.Lprofile_name.155:
	.asciz	"__anon_val_21"
	.size	.Lprofile_name.155, 14

	.type	.Lerr_msg.156,@object
.Lerr_msg.156:
	.asciz	"called undefined function 'scan-more-next'"
	.size	.Lerr_msg.156, 43

	.type	.Lerr_file.157,@object
.Lerr_file.157:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Sequence/Producer.mon"
	.size	.Lerr_file.157, 70

	.type	.Lprofile_name.158,@object
.Lprofile_name.158:
	.asciz	"scan-yield"
	.size	.Lprofile_name.158, 11

	.type	.Lprofile_name.159,@object
.Lprofile_name.159:
	.asciz	"__anon_val_22"
	.size	.Lprofile_name.159, 14

	.type	.Lprofile_name.160,@object
.Lprofile_name.160:
	.asciz	"scan-transition"
	.size	.Lprofile_name.160, 16

	.type	.Lerr_msg.161,@object
.Lerr_msg.161:
	.asciz	"called undefined function 'scan-transition'"
	.size	.Lerr_msg.161, 44

	.type	.Lerr_file.162,@object
.Lerr_file.162:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Sequence/Producer.mon"
	.size	.Lerr_file.162, 70

	.type	.Lprofile_name.163,@object
.Lprofile_name.163:
	.asciz	"scan-producer"
	.size	.Lprofile_name.163, 14

	.type	.Lfn_name.164,@object
.Lfn_name.164:
	.asciz	"scan-transition"
	.size	.Lfn_name.164, 16

	.type	.Lprofile_name.165,@object
.Lprofile_name.165:
	.asciz	"enumerate-next"
	.size	.Lprofile_name.165, 15

	.type	.Lprofile_name.166,@object
.Lprofile_name.166:
	.asciz	"__anon_val_23"
	.size	.Lprofile_name.166, 14

	.type	.Lprofile_name.167,@object
.Lprofile_name.167:
	.asciz	"__anon_val_24"
	.size	.Lprofile_name.167, 14

	.type	.Lerr_msg.168,@object
.Lerr_msg.168:
	.asciz	"called undefined function 'enumerate-next'"
	.size	.Lerr_msg.168, 43

	.type	.Lerr_file.169,@object
.Lerr_file.169:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Sequence/Producer.mon"
	.size	.Lerr_file.169, 70

	.type	.Lprofile_name.170,@object
.Lprofile_name.170:
	.asciz	"enumerate-transition"
	.size	.Lprofile_name.170, 21

	.type	.Lerr_msg.171,@object
.Lerr_msg.171:
	.asciz	"called undefined function 'enumerate-transition'"
	.size	.Lerr_msg.171, 49

	.type	.Lerr_file.172,@object
.Lerr_file.172:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Sequence/Producer.mon"
	.size	.Lerr_file.172, 70

	.type	.Lprofile_name.173,@object
.Lprofile_name.173:
	.asciz	"enumerate-producer"
	.size	.Lprofile_name.173, 19

	.type	.Lfn_name.174,@object
.Lfn_name.174:
	.asciz	"enumerate-transition"
	.size	.Lfn_name.174, 21

	.type	.Lprofile_name.175,@object
.Lprofile_name.175:
	.asciz	"first-value-next"
	.size	.Lprofile_name.175, 17

	.type	.Lprofile_name.176,@object
.Lprofile_name.176:
	.asciz	"__anon_val_25"
	.size	.Lprofile_name.176, 14

	.type	.Lprofile_name.177,@object
.Lprofile_name.177:
	.asciz	"__anon_val_26"
	.size	.Lprofile_name.177, 14

	.type	.Lerr_msg.178,@object
.Lerr_msg.178:
	.asciz	"called undefined function 'first-value-next'"
	.size	.Lerr_msg.178, 45

	.type	.Lerr_file.179,@object
.Lerr_file.179:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Sequence/Producer.mon"
	.size	.Lerr_file.179, 70

	.type	.Lprofile_name.180,@object
.Lprofile_name.180:
	.asciz	"need-value-next"
	.size	.Lprofile_name.180, 16

	.type	.Lprofile_name.181,@object
.Lprofile_name.181:
	.asciz	"__anon_val_27"
	.size	.Lprofile_name.181, 14

	.type	.Lerr_msg.182,@object
.Lerr_msg.182:
	.asciz	"called undefined function 'need-value-next'"
	.size	.Lerr_msg.182, 44

	.type	.Lerr_file.183,@object
.Lerr_file.183:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Sequence/Producer.mon"
	.size	.Lerr_file.183, 70

	.type	.Lprofile_name.184,@object
.Lprofile_name.184:
	.asciz	"intersperse-transition"
	.size	.Lprofile_name.184, 23

	.type	.Lprofile_name.185,@object
.Lprofile_name.185:
	.asciz	"__anon_val_28"
	.size	.Lprofile_name.185, 14

	.type	.Lerr_msg.186,@object
.Lerr_msg.186:
	.asciz	"called undefined function 'intersperse-transition'"
	.size	.Lerr_msg.186, 51

	.type	.Lerr_file.187,@object
.Lerr_file.187:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Sequence/Producer.mon"
	.size	.Lerr_file.187, 70

	.type	.Lprofile_name.188,@object
.Lprofile_name.188:
	.asciz	"intersperse-producer"
	.size	.Lprofile_name.188, 21

	.type	.Lfn_name.189,@object
.Lfn_name.189:
	.asciz	"intersperse-transition"
	.size	.Lfn_name.189, 23

	.section	".note.GNU-stack","",@progbits
