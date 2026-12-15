	.att_syntax
	.file	"Sequence"
	.text
	.globl	__init_Sequence
	.prefalign	4, .Lfunc_end0, nop
	.type	__init_Sequence,@function
__init_Sequence:
	.cfi_startproc
	subq	$72, %rsp
	.cfi_def_cfa_offset 80
	testb	$1, __init_Sequence_guard(%rip)
	jne	.LBB0_2
	movb	$1, __init_Sequence_guard(%rip)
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
	callq	__init_Control_Strict@PLT
	callq	__init_Data_Functor@PLT
	callq	__init_Data_Foldable@PLT
	callq	__init_Data_Bool@PLT
	callq	__init_Data_Semigroup@PLT
	callq	__init_Data_Sequence_Producer@PLT
	movq	__dict_Sequence__x5ba_x5d@GOTPCREL(%rip), %rax
	movq	__impl_Sequence__x5ba_x5d_uncons@GOTPCREL(%rip), %rcx
	movq	%rcx, (%rax)
	movq	__dict_Sequence__x5ba_x5d@GOTPCREL(%rip), %rax
	movq	__impl_Sequence__x5ba_x5d_lower@GOTPCREL(%rip), %rcx
	movq	%rcx, 8(%rax)
	movq	__dict_Sequence_Coll@GOTPCREL(%rip), %rax
	movq	__impl_Sequence_Coll_uncons@GOTPCREL(%rip), %rcx
	movq	%rcx, (%rax)
	movq	__dict_Sequence_Coll@GOTPCREL(%rip), %rax
	movq	__impl_Sequence_Coll_lower@GOTPCREL(%rip), %rcx
	movq	%rcx, 8(%rax)
	movq	__dict_MaterializedSequence_Coll@GOTPCREL(%rip), %rax
	movq	__impl_MaterializedSequence_Coll_filter@GOTPCREL(%rip), %rcx
	movq	%rcx, (%rax)
	movq	__dict_MaterializedSequence_Coll@GOTPCREL(%rip), %rax
	movq	__impl_MaterializedSequence_Coll_prepend@GOTPCREL(%rip), %rcx
	movq	%rcx, 8(%rax)
	movq	__dict_MaterializedSequence_Coll@GOTPCREL(%rip), %rax
	movq	__impl_MaterializedSequence_Coll_null_x3f@GOTPCREL(%rip), %rcx
	movq	%rcx, 16(%rax)
	movq	__dict_MaterializedSequence_Coll@GOTPCREL(%rip), %rax
	movq	__impl_MaterializedSequence_Coll_length@GOTPCREL(%rip), %rcx
	movq	%rcx, 24(%rax)
	movq	__dict_MaterializedSequence_Coll@GOTPCREL(%rip), %rax
	movq	__impl_MaterializedSequence_Coll_reverse@GOTPCREL(%rip), %rcx
	movq	%rcx, 32(%rax)
	movq	__dict_MaterializedSequence_Coll@GOTPCREL(%rip), %rax
	movq	__impl_MaterializedSequence_Coll_at@GOTPCREL(%rip), %rcx
	movq	%rcx, 40(%rax)
	movq	__dict_MaterializedSequence_Coll@GOTPCREL(%rip), %rax
	movq	__impl_MaterializedSequence_Coll_nth@GOTPCREL(%rip), %rcx
	movq	%rcx, 48(%rax)
	movq	__dict_MaterializedSequence_Coll@GOTPCREL(%rip), %rax
	movq	__impl_MaterializedSequence_Coll_take@GOTPCREL(%rip), %rcx
	movq	%rcx, 56(%rax)
	movq	__dict_MaterializedSequence_Coll@GOTPCREL(%rip), %rax
	movq	__impl_MaterializedSequence_Coll_drop@GOTPCREL(%rip), %rcx
	movq	%rcx, 64(%rax)
	movq	__dict_MaterializedSequence_Coll@GOTPCREL(%rip), %rax
	movq	__impl_MaterializedSequence_Coll_takeWhile@GOTPCREL(%rip), %rcx
	movq	%rcx, 72(%rax)
	movq	__dict_MaterializedSequence_Coll@GOTPCREL(%rip), %rax
	movq	__impl_MaterializedSequence_Coll_dropWhile@GOTPCREL(%rip), %rcx
	movq	%rcx, 80(%rax)
	movq	__dict_MaterializedSequence_Coll@GOTPCREL(%rip), %rax
	movq	__impl_MaterializedSequence_Coll_any_x3f@GOTPCREL(%rip), %rcx
	movq	%rcx, 88(%rax)
	movq	__dict_MaterializedSequence_Coll@GOTPCREL(%rip), %rax
	movq	__impl_MaterializedSequence_Coll_all_x3f@GOTPCREL(%rip), %rcx
	movq	%rcx, 96(%rax)
	movq	__dict_MaterializedSequence_Coll@GOTPCREL(%rip), %rax
	movq	__impl_MaterializedSequence_Coll_zip@GOTPCREL(%rip), %rcx
	movq	%rcx, 104(%rax)
	movq	__dict_MaterializedSequence_Coll@GOTPCREL(%rip), %rax
	movq	__impl_MaterializedSequence_Coll_zipWith@GOTPCREL(%rip), %rcx
	movq	%rcx, 112(%rax)
	movq	__dict_MaterializedSequence_Coll@GOTPCREL(%rip), %rax
	movq	__impl_MaterializedSequence_Coll_snoc@GOTPCREL(%rip), %rcx
	movq	%rcx, 120(%rax)
	addq	$72, %rsp
	.cfi_def_cfa_offset 8
	retq
.LBB0_2:
	.cfi_def_cfa_offset 80
	addq	$72, %rsp
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end0:
	.size	__init_Sequence, .Lfunc_end0-__init_Sequence
	.cfi_endproc

	.globl	"Sequence__sequence-step"
	.prefalign	4, .Lfunc_end1, nop
	.type	"Sequence__sequence-step",@function
"Sequence__sequence-step":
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
	je	.LBB1_2
	leaq	.Lprofile_name(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB1_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, -16(%rbp)
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	movq	(%rax), %rdi
	callq	rt_value_is_nil@PLT
	cmpl	$0, %eax
	je	.LBB1_4
	callq	Data_Sequence_Producer__Stop@PLT
	movq	%rax, -24(%rbp)
	jmp	.LBB1_5
.LBB1_4:
	movq	-16(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	xorl	%eax, %eax
	movl	%eax, %esi
	callq	rt_list_nth@PLT
	movq	%rax, %rcx
	movq	-16(%rbp), %rax
	movq	%rcx, -32(%rbp)
	movq	(%rax), %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	movl	$1, %esi
	callq	rt_list_nth@PLT
	movq	-32(%rbp), %rdi
	movq	%rax, %rsi
	callq	Data_Sequence_Producer__Yield@PLT
	movq	%rax, -24(%rbp)
.LBB1_5:
	movq	-24(%rbp), %rax
	movq	%rax, -40(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB1_7
	callq	rt_profile_call_exit@PLT
.LBB1_7:
	movq	-40(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end1:
	.size	"Sequence__sequence-step", .Lfunc_end1-"Sequence__sequence-step"
	.cfi_endproc

	.globl	"Sequence__sequence-transition"
	.prefalign	4, .Lfunc_end2, nop
	.type	"Sequence__sequence-transition",@function
"Sequence__sequence-transition":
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
	xorl	%eax, %eax
	movl	%eax, %edi
	callq	"Sequence__sequence-step"@PLT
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
	.size	"Sequence__sequence-transition", .Lfunc_end2-"Sequence__sequence-transition"
	.cfi_endproc

	.globl	"Sequence__starts-with?"
	.prefalign	4, .Lfunc_end3, nop
	.type	"Sequence__starts-with?",@function
"Sequence__starts-with?":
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
	je	.LBB3_2
	leaq	.Lprofile_name.10(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB3_2:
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
	callq	rt_coll_starts_with@PLT
	movb	%al, -17(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB3_4
	callq	rt_profile_call_exit@PLT
.LBB3_4:
	movb	-17(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end3:
	.size	"Sequence__starts-with?", .Lfunc_end3-"Sequence__starts-with?"
	.cfi_endproc

	.globl	"Sequence__ends-with?"
	.prefalign	4, .Lfunc_end4, nop
	.type	"Sequence__ends-with?",@function
"Sequence__ends-with?":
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
	callq	rt_coll_ends_with@PLT
	movb	%al, -17(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB4_4
	callq	rt_profile_call_exit@PLT
.LBB4_4:
	movb	-17(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end4:
	.size	"Sequence__ends-with?", .Lfunc_end4-"Sequence__ends-with?"
	.cfi_endproc

	.globl	Sequence__concat
	.prefalign	4, .Lfunc_end5, nop
	.type	Sequence__concat,@function
Sequence__concat:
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
	je	.LBB5_2
	leaq	.Lprofile_name.12(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB5_2:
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
	callq	__impl_Semigroup_Coll_append@PLT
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
	.size	Sequence__concat, .Lfunc_end5-Sequence__concat
	.cfi_endproc

	.globl	Sequence__head
	.prefalign	4, .Lfunc_end6, nop
	.type	Sequence__head,@function
Sequence__head:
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
	movq	(%rax), %rdi
	xorl	%eax, %eax
	movl	%eax, %esi
	callq	Sequence__nth@PLT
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
	.size	Sequence__head, .Lfunc_end6-Sequence__head
	.cfi_endproc

	.globl	Sequence__tail
	.prefalign	4, .Lfunc_end7, nop
	.type	Sequence__tail,@function
Sequence__tail:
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
	movq	(%rax), %rsi
	movl	$1, %edi
	callq	Sequence__drop@PLT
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
	.size	Sequence__tail, .Lfunc_end7-Sequence__tail
	.cfi_endproc

	.globl	Sequence__count
	.prefalign	4, .Lfunc_end8, nop
	.type	Sequence__count,@function
Sequence__count:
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
	je	.LBB8_2
	leaq	.Lprofile_name.15(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB8_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	movq	(%rax), %rdi
	callq	rt_coll_count@PLT
	movq	%rax, -16(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB8_4
	callq	rt_profile_call_exit@PLT
.LBB8_4:
	movq	-16(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end8:
	.size	Sequence__count, .Lfunc_end8-Sequence__count
	.cfi_endproc

	.globl	"Sequence__is-empty?"
	.prefalign	4, .Lfunc_end9, nop
	.type	"Sequence__is-empty?",@function
"Sequence__is-empty?":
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
	leaq	.Lprofile_name.16(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB9_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	movq	(%rax), %rdi
	callq	"Sequence__null?"@PLT
	movb	%al, -9(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB9_4
	callq	rt_profile_call_exit@PLT
.LBB9_4:
	movb	-9(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end9:
	.size	"Sequence__is-empty?", .Lfunc_end9-"Sequence__is-empty?"
	.cfi_endproc

	.globl	Sequence__prepend
	.prefalign	4, .Lfunc_end10, nop
	.type	Sequence__prepend,@function
Sequence__prepend:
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
	je	.LBB10_2
	leaq	.Lprofile_name.17(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB10_2:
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
	callq	rt_coll_prepend@PLT
	movq	%rax, -24(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB10_4
	callq	rt_profile_call_exit@PLT
.LBB10_4:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end10:
	.size	Sequence__prepend, .Lfunc_end10-Sequence__prepend
	.cfi_endproc

	.globl	"Sequence__null?"
	.prefalign	4, .Lfunc_end11, nop
	.type	"Sequence__null?",@function
"Sequence__null?":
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
	movq	%rax, -16(%rbp)
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	movq	(%rax), %rdi
	callq	rt_coll_is_empty@PLT
	cmpl	$0, %eax
	je	.LBB11_4
	movl	$1, %edi
	callq	rt_value_bool@PLT
	movq	%rax, -24(%rbp)
	jmp	.LBB11_5
.LBB11_4:
	movq	-16(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_coll_is_empty@PLT
	cmpl	$0, %eax
	jne	.LBB11_6
	jmp	.LBB11_7
.LBB11_5:
	movq	-24(%rbp), %rdi
	callq	rt_unbox_int@PLT
	movb	%al, -25(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB11_12
	jmp	.LBB11_13
.LBB11_6:
	xorl	%eax, %eax
	movb	%al, -26(%rbp)
	jmp	.LBB11_8
.LBB11_7:
	movb	$1, %al
	movb	%al, -26(%rbp)
	jmp	.LBB11_8
.LBB11_8:
	movb	-26(%rbp), %al
	testb	$1, %al
	jne	.LBB11_9
	jmp	.LBB11_10
.LBB11_9:
	xorl	%edi, %edi
	callq	rt_value_bool@PLT
	movq	%rax, -40(%rbp)
	jmp	.LBB11_11
.LBB11_10:
	leaq	.Lerr_file(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB11_11:
	movq	-40(%rbp), %rax
	movq	%rax, -24(%rbp)
	jmp	.LBB11_5
.LBB11_12:
	callq	rt_profile_call_exit@PLT
.LBB11_13:
	movb	-25(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end11:
	.size	"Sequence__null?", .Lfunc_end11-"Sequence__null?"
	.cfi_endproc

	.globl	Sequence__length
	.prefalign	4, .Lfunc_end12, nop
	.type	Sequence__length,@function
Sequence__length:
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
	je	.LBB12_2
	leaq	.Lprofile_name.19(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB12_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, -16(%rbp)
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	movq	(%rax), %rdi
	callq	rt_coll_is_empty@PLT
	cmpl	$0, %eax
	je	.LBB12_4
	xorl	%eax, %eax
	movq	%rax, -24(%rbp)
	jmp	.LBB12_5
.LBB12_4:
	movq	-16(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_coll_is_empty@PLT
	cmpl	$0, %eax
	jne	.LBB12_6
	jmp	.LBB12_7
.LBB12_5:
	movq	-24(%rbp), %rax
	movq	%rax, -32(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB12_12
	jmp	.LBB12_13
.LBB12_6:
	xorl	%eax, %eax
	movb	%al, -33(%rbp)
	jmp	.LBB12_8
.LBB12_7:
	movb	$1, %al
	movb	%al, -33(%rbp)
	jmp	.LBB12_8
.LBB12_8:
	movb	-33(%rbp), %al
	testb	$1, %al
	jne	.LBB12_9
	jmp	.LBB12_10
.LBB12_9:
	movq	-16(%rbp), %rax
	movq	(%rax), %rdi
	movl	$1, %esi
	callq	rt_coll_drop@PLT
	movq	%rax, %rdi
	callq	Sequence__length@PLT
	addq	$1, %rax
	movq	%rax, -48(%rbp)
	jmp	.LBB12_11
.LBB12_10:
	leaq	.Lerr_file.21(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.20(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB12_11:
	movq	-48(%rbp), %rax
	movq	%rax, -24(%rbp)
	jmp	.LBB12_5
.LBB12_12:
	callq	rt_profile_call_exit@PLT
.LBB12_13:
	movq	-32(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end12:
	.size	Sequence__length, .Lfunc_end12-Sequence__length
	.cfi_endproc

	.prefalign	4, .Lfunc_end13, nop
	.type	"Sequence__reverse-into",@function
"Sequence__reverse-into":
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
	je	.LBB13_2
	leaq	.Lprofile_name.22(%rip), %rdi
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
	addq	$-16, %rax
	movq	%rax, -24(%rbp)
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	movq	(%rax), %rdi
	callq	rt_coll_is_empty@PLT
	cmpl	$0, %eax
	je	.LBB13_4
	movq	-32(%rbp), %rax
	movq	(%rax), %rax
	movq	%rax, -40(%rbp)
	jmp	.LBB13_5
.LBB13_4:
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_coll_is_empty@PLT
	cmpl	$0, %eax
	jne	.LBB13_6
	jmp	.LBB13_7
.LBB13_5:
	movq	-40(%rbp), %rax
	movq	%rax, -48(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB13_12
	jmp	.LBB13_13
.LBB13_6:
	xorl	%eax, %eax
	movb	%al, -49(%rbp)
	jmp	.LBB13_8
.LBB13_7:
	movb	$1, %al
	movb	%al, -49(%rbp)
	jmp	.LBB13_8
.LBB13_8:
	movb	-49(%rbp), %al
	testb	$1, %al
	jne	.LBB13_9
	jmp	.LBB13_10
.LBB13_9:
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	callq	rt_list_car@PLT
	movq	%rax, %rdi
	callq	rt_unbox_opaque@PLT
	movq	%rax, %rdi
	movq	-32(%rbp), %rax
	movq	(%rax), %rsi
	callq	Sequence__prepend@PLT
	movq	%rax, %rcx
	movq	-24(%rbp), %rax
	movq	%rcx, -72(%rbp)
	movq	(%rax), %rdi
	movl	$1, %esi
	callq	rt_coll_drop@PLT
	movq	-72(%rbp), %rdi
	movq	%rax, %rsi
	callq	"Sequence__reverse-into"
	movq	%rax, -64(%rbp)
	jmp	.LBB13_11
.LBB13_10:
	leaq	.Lerr_file.24(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.23(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB13_11:
	movq	-64(%rbp), %rax
	movq	%rax, -40(%rbp)
	jmp	.LBB13_5
.LBB13_12:
	callq	rt_profile_call_exit@PLT
.LBB13_13:
	movq	-48(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end13:
	.size	"Sequence__reverse-into", .Lfunc_end13-"Sequence__reverse-into"
	.cfi_endproc

	.globl	Sequence__reverse
	.prefalign	4, .Lfunc_end14, nop
	.type	Sequence__reverse,@function
Sequence__reverse:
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
	je	.LBB14_2
	leaq	.Lprofile_name.25(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB14_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, -24(%rbp)
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	callq	rt_list_new@PLT
	movq	%rax, %rdi
	callq	rt_value_list@PLT
	movq	%rax, %rdi
	movq	-24(%rbp), %rax
	movq	(%rax), %rsi
	callq	"Sequence__reverse-into"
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
	.size	Sequence__reverse, .Lfunc_end14-Sequence__reverse
	.cfi_endproc

	.globl	Sequence__at
	.prefalign	4, .Lfunc_end15, nop
	.type	Sequence__at,@function
Sequence__at:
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
	je	.LBB15_2
	leaq	.Lprofile_name.26(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB15_2:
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
	cmpq	$0, (%rax)
	jge	.LBB15_4
	xorl	%eax, %eax
	movq	%rax, -40(%rbp)
	jmp	.LBB15_5
.LBB15_4:
	movq	-32(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_coll_is_empty@PLT
	cmpl	$0, %eax
	jne	.LBB15_6
	jmp	.LBB15_7
.LBB15_5:
	movq	-40(%rbp), %rax
	movq	%rax, -48(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB15_23
	jmp	.LBB15_24
.LBB15_6:
	xorl	%eax, %eax
	movq	%rax, -56(%rbp)
	jmp	.LBB15_8
.LBB15_7:
	movq	-32(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_coll_is_empty@PLT
	cmpl	$0, %eax
	jne	.LBB15_10
	jmp	.LBB15_11
.LBB15_8:
	movq	-56(%rbp), %rax
	movq	%rax, -40(%rbp)
	jmp	.LBB15_5
.LBB15_9:
	movb	-57(%rbp), %al
	testb	$1, %al
	jne	.LBB15_14
	jmp	.LBB15_15
.LBB15_10:
	xorl	%eax, %eax
	movb	%al, -58(%rbp)
	jmp	.LBB15_12
.LBB15_11:
	movb	$1, %al
	movb	%al, -58(%rbp)
	jmp	.LBB15_12
.LBB15_12:
	movb	-58(%rbp), %cl
	xorl	%eax, %eax
	testb	$1, %cl
	movb	%al, -57(%rbp)
	jne	.LBB15_13
	jmp	.LBB15_9
.LBB15_13:
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_value_int@PLT
	movq	%rax, -88(%rbp)
	xorl	%eax, %eax
	movl	%eax, %edi
	callq	rt_value_int@PLT
	movq	-88(%rbp), %rdi
	movq	%rax, %rcx
	movq	%rcx, -80(%rbp)
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rdi, (%rax)
	movq	%rcx, 8(%rax)
	callq	rt_unbox_int@PLT
	movq	-80(%rbp), %rdi
	movq	%rax, -72(%rbp)
	callq	rt_unbox_int@PLT
	movq	-72(%rbp), %rdi
	movq	%rax, %rsi
	callq	__impl_Eq_Int_eq_x3f@PLT
	movb	%al, -57(%rbp)
	jmp	.LBB15_9
.LBB15_14:
	movq	-32(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	callq	rt_list_car@PLT
	movq	%rax, %rdi
	callq	rt_unbox_opaque@PLT
	movq	%rax, -96(%rbp)
	jmp	.LBB15_16
.LBB15_15:
	movq	-32(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_coll_is_empty@PLT
	cmpl	$0, %eax
	jne	.LBB15_17
	jmp	.LBB15_18
.LBB15_16:
	movq	-96(%rbp), %rax
	movq	%rax, -56(%rbp)
	jmp	.LBB15_8
.LBB15_17:
	xorl	%eax, %eax
	movb	%al, -97(%rbp)
	jmp	.LBB15_19
.LBB15_18:
	movb	$1, %al
	movb	%al, -97(%rbp)
	jmp	.LBB15_19
.LBB15_19:
	movb	-97(%rbp), %al
	testb	$1, %al
	jne	.LBB15_20
	jmp	.LBB15_21
.LBB15_20:
	movq	-32(%rbp), %rax
	movq	(%rax), %rdi
	movl	$1, %esi
	callq	rt_coll_drop@PLT
	movq	%rax, %rdi
	movq	-24(%rbp), %rax
	movq	(%rax), %rsi
	subq	$1, %rsi
	callq	Sequence__at@PLT
	movq	%rax, -112(%rbp)
	jmp	.LBB15_22
.LBB15_21:
	leaq	.Lerr_file.28(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.27(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB15_22:
	movq	-112(%rbp), %rax
	movq	%rax, -96(%rbp)
	jmp	.LBB15_16
.LBB15_23:
	callq	rt_profile_call_exit@PLT
.LBB15_24:
	movq	-48(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end15:
	.size	Sequence__at, .Lfunc_end15-Sequence__at
	.cfi_endproc

	.globl	Sequence__nth
	.prefalign	4, .Lfunc_end16, nop
	.type	Sequence__nth,@function
Sequence__nth:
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
	je	.LBB16_2
	leaq	.Lprofile_name.29(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB16_2:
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
	movq	(%rax), %rdi
	callq	rt_coll_is_empty@PLT
	cmpl	$0, %eax
	je	.LBB16_4
	leaq	.Lerror_source(%rip), %rdi
	movl	$401, %esi
	movl	$63, %edx
	leaq	.L__monad_str_lit(%rip), %rcx
	callq	__monad_runtime_error@PLT
.LBB16_4:
	movq	-32(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_coll_is_empty@PLT
	cmpl	$0, %eax
	jne	.LBB16_7
	jmp	.LBB16_8
.LBB16_5:
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB16_20
	jmp	.LBB16_21
.LBB16_6:
	movb	-33(%rbp), %al
	testb	$1, %al
	jne	.LBB16_11
	jmp	.LBB16_12
.LBB16_7:
	xorl	%eax, %eax
	movb	%al, -34(%rbp)
	jmp	.LBB16_9
.LBB16_8:
	movb	$1, %al
	movb	%al, -34(%rbp)
	jmp	.LBB16_9
.LBB16_9:
	movb	-34(%rbp), %cl
	xorl	%eax, %eax
	testb	$1, %cl
	movb	%al, -33(%rbp)
	jne	.LBB16_10
	jmp	.LBB16_6
.LBB16_10:
	movq	-24(%rbp), %rax
	cmpq	$0, (%rax)
	setle	%al
	movb	%al, -33(%rbp)
	jmp	.LBB16_6
.LBB16_11:
	movq	-32(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	callq	rt_list_car@PLT
	movq	%rax, %rdi
	callq	rt_unbox_opaque@PLT
	movq	%rax, -48(%rbp)
	jmp	.LBB16_13
.LBB16_12:
	movq	-32(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_coll_is_empty@PLT
	cmpl	$0, %eax
	jne	.LBB16_14
	jmp	.LBB16_15
.LBB16_13:
	movq	-48(%rbp), %rax
	movq	%rax, -56(%rbp)
	jmp	.LBB16_5
.LBB16_14:
	xorl	%eax, %eax
	movb	%al, -57(%rbp)
	jmp	.LBB16_16
.LBB16_15:
	movb	$1, %al
	movb	%al, -57(%rbp)
	jmp	.LBB16_16
.LBB16_16:
	movb	-57(%rbp), %al
	testb	$1, %al
	jne	.LBB16_17
	jmp	.LBB16_18
.LBB16_17:
	movq	-32(%rbp), %rax
	movq	(%rax), %rdi
	movl	$1, %esi
	callq	rt_coll_drop@PLT
	movq	%rax, %rdi
	movq	-24(%rbp), %rax
	movq	(%rax), %rsi
	subq	$1, %rsi
	callq	Sequence__nth@PLT
	movq	%rax, -72(%rbp)
	jmp	.LBB16_19
.LBB16_18:
	leaq	.Lerr_file.31(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.30(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB16_19:
	movq	-72(%rbp), %rax
	movq	%rax, -48(%rbp)
	jmp	.LBB16_13
.LBB16_20:
	callq	rt_profile_call_exit@PLT
.LBB16_21:
	movq	-56(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end16:
	.size	Sequence__nth, .Lfunc_end16-Sequence__nth
	.cfi_endproc

	.globl	Sequence__take
	.prefalign	4, .Lfunc_end17, nop
	.type	Sequence__take,@function
Sequence__take:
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
	je	.LBB17_2
	leaq	.Lprofile_name.32(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB17_2:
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
	movq	(%rax), %rdi
	callq	rt_coll_is_empty@PLT
	cmpl	$0, %eax
	je	.LBB17_4
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_coll_empty@PLT
	movq	%rax, -40(%rbp)
	jmp	.LBB17_5
.LBB17_4:
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_coll_is_empty@PLT
	cmpl	$0, %eax
	jne	.LBB17_7
	jmp	.LBB17_8
.LBB17_5:
	movq	-40(%rbp), %rax
	movq	%rax, -48(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB17_20
	jmp	.LBB17_21
.LBB17_6:
	movb	-49(%rbp), %al
	testb	$1, %al
	jne	.LBB17_11
	jmp	.LBB17_12
.LBB17_7:
	xorl	%eax, %eax
	movb	%al, -50(%rbp)
	jmp	.LBB17_9
.LBB17_8:
	movb	$1, %al
	movb	%al, -50(%rbp)
	jmp	.LBB17_9
.LBB17_9:
	movb	-50(%rbp), %cl
	xorl	%eax, %eax
	testb	$1, %cl
	movb	%al, -49(%rbp)
	jne	.LBB17_10
	jmp	.LBB17_6
.LBB17_10:
	movq	-32(%rbp), %rax
	cmpq	$0, (%rax)
	setg	%al
	movb	%al, -49(%rbp)
	jmp	.LBB17_6
.LBB17_11:
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	callq	rt_list_car@PLT
	movq	%rax, %rdi
	callq	rt_unbox_opaque@PLT
	movq	-32(%rbp), %rcx
	movq	%rax, %rdx
	movq	-24(%rbp), %rax
	movq	%rdx, -72(%rbp)
	movq	(%rcx), %rcx
	subq	$1, %rcx
	movq	%rcx, -80(%rbp)
	movq	(%rax), %rdi
	movl	$1, %esi
	callq	rt_coll_drop@PLT
	movq	-80(%rbp), %rdi
	movq	%rax, %rsi
	callq	Sequence__take@PLT
	movq	-72(%rbp), %rdi
	movq	%rax, %rsi
	callq	Sequence__prepend@PLT
	movq	%rax, -64(%rbp)
	jmp	.LBB17_13
.LBB17_12:
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_coll_is_empty@PLT
	cmpl	$0, %eax
	jne	.LBB17_14
	jmp	.LBB17_15
.LBB17_13:
	movq	-64(%rbp), %rax
	movq	%rax, -40(%rbp)
	jmp	.LBB17_5
.LBB17_14:
	xorl	%eax, %eax
	movb	%al, -81(%rbp)
	jmp	.LBB17_16
.LBB17_15:
	movb	$1, %al
	movb	%al, -81(%rbp)
	jmp	.LBB17_16
.LBB17_16:
	movb	-81(%rbp), %al
	testb	$1, %al
	jne	.LBB17_17
	jmp	.LBB17_18
.LBB17_17:
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_coll_empty@PLT
	movq	%rax, -96(%rbp)
	jmp	.LBB17_19
.LBB17_18:
	leaq	.Lerr_file.34(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.33(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB17_19:
	movq	-96(%rbp), %rax
	movq	%rax, -64(%rbp)
	jmp	.LBB17_13
.LBB17_20:
	callq	rt_profile_call_exit@PLT
.LBB17_21:
	movq	-48(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end17:
	.size	Sequence__take, .Lfunc_end17-Sequence__take
	.cfi_endproc

	.globl	Sequence__drop
	.prefalign	4, .Lfunc_end18, nop
	.type	Sequence__drop,@function
Sequence__drop:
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
	je	.LBB18_2
	leaq	.Lprofile_name.35(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB18_2:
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
	movq	(%rax), %rdi
	callq	rt_coll_is_empty@PLT
	cmpl	$0, %eax
	je	.LBB18_4
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_coll_empty@PLT
	movq	%rax, -40(%rbp)
	jmp	.LBB18_5
.LBB18_4:
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_coll_is_empty@PLT
	cmpl	$0, %eax
	jne	.LBB18_7
	jmp	.LBB18_8
.LBB18_5:
	movq	-40(%rbp), %rax
	movq	%rax, -48(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB18_20
	jmp	.LBB18_21
.LBB18_6:
	movb	-49(%rbp), %al
	testb	$1, %al
	jne	.LBB18_11
	jmp	.LBB18_12
.LBB18_7:
	xorl	%eax, %eax
	movb	%al, -50(%rbp)
	jmp	.LBB18_9
.LBB18_8:
	movb	$1, %al
	movb	%al, -50(%rbp)
	jmp	.LBB18_9
.LBB18_9:
	movb	-50(%rbp), %cl
	xorl	%eax, %eax
	testb	$1, %cl
	movb	%al, -49(%rbp)
	jne	.LBB18_10
	jmp	.LBB18_6
.LBB18_10:
	movq	-32(%rbp), %rax
	cmpq	$0, (%rax)
	setg	%al
	movb	%al, -49(%rbp)
	jmp	.LBB18_6
.LBB18_11:
	movq	-24(%rbp), %rax
	movq	-32(%rbp), %rcx
	movq	(%rcx), %rcx
	subq	$1, %rcx
	movq	%rcx, -72(%rbp)
	movq	(%rax), %rdi
	movl	$1, %esi
	callq	rt_coll_drop@PLT
	movq	-72(%rbp), %rdi
	movq	%rax, %rsi
	callq	Sequence__drop@PLT
	movq	%rax, -64(%rbp)
	jmp	.LBB18_13
.LBB18_12:
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_coll_is_empty@PLT
	cmpl	$0, %eax
	jne	.LBB18_14
	jmp	.LBB18_15
.LBB18_13:
	movq	-64(%rbp), %rax
	movq	%rax, -40(%rbp)
	jmp	.LBB18_5
.LBB18_14:
	xorl	%eax, %eax
	movb	%al, -73(%rbp)
	jmp	.LBB18_16
.LBB18_15:
	movb	$1, %al
	movb	%al, -73(%rbp)
	jmp	.LBB18_16
.LBB18_16:
	movb	-73(%rbp), %al
	testb	$1, %al
	jne	.LBB18_17
	jmp	.LBB18_18
.LBB18_17:
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	callq	rt_list_car@PLT
	movq	%rax, %rdi
	callq	rt_unbox_opaque@PLT
	movq	%rax, %rcx
	movq	-24(%rbp), %rax
	movq	%rcx, -96(%rbp)
	movq	(%rax), %rdi
	movl	$1, %esi
	callq	rt_coll_drop@PLT
	movq	-96(%rbp), %rdi
	movq	%rax, %rsi
	callq	Sequence__prepend@PLT
	movq	%rax, -88(%rbp)
	jmp	.LBB18_19
.LBB18_18:
	leaq	.Lerr_file.37(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.36(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB18_19:
	movq	-88(%rbp), %rax
	movq	%rax, -64(%rbp)
	jmp	.LBB18_13
.LBB18_20:
	callq	rt_profile_call_exit@PLT
.LBB18_21:
	movq	-48(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end18:
	.size	Sequence__drop, .Lfunc_end18-Sequence__drop
	.cfi_endproc

	.prefalign	4, .Lfunc_end19, nop
	.type	"Sequence__take-while",@function
"Sequence__take-while":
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
	je	.LBB19_2
	leaq	.Lprofile_name.38(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB19_2:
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
	movq	(%rax), %rdi
	callq	rt_coll_is_empty@PLT
	cmpl	$0, %eax
	je	.LBB19_4
	movq	-32(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_coll_empty@PLT
	movq	%rax, -40(%rbp)
	jmp	.LBB19_5
.LBB19_4:
	movq	-32(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_coll_is_empty@PLT
	cmpl	$0, %eax
	jne	.LBB19_7
	jmp	.LBB19_8
.LBB19_5:
	movq	-40(%rbp), %rax
	movq	%rax, -48(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB19_20
	jmp	.LBB19_21
.LBB19_6:
	movb	-49(%rbp), %al
	testb	$1, %al
	jne	.LBB19_11
	jmp	.LBB19_12
.LBB19_7:
	xorl	%eax, %eax
	movb	%al, -50(%rbp)
	jmp	.LBB19_9
.LBB19_8:
	movb	$1, %al
	movb	%al, -50(%rbp)
	jmp	.LBB19_9
.LBB19_9:
	movb	-50(%rbp), %cl
	xorl	%eax, %eax
	testb	$1, %cl
	movb	%al, -49(%rbp)
	jne	.LBB19_10
	jmp	.LBB19_6
.LBB19_10:
	movq	-32(%rbp), %rax
	movq	-24(%rbp), %rcx
	movq	(%rcx), %rcx
	movq	%rcx, -72(%rbp)
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -64(%rbp)
	movq	%rcx, %rsp
	movq	(%rax), %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	callq	rt_list_car@PLT
	movq	%rax, %rdi
	callq	rt_unbox_opaque@PLT
	movq	-72(%rbp), %rdi
	movq	-64(%rbp), %rdx
	movq	%rax, (%rdx)
	movl	$1, %esi
	callq	rt_closure_calln@PLT
	movq	%rax, %rdi
	callq	rt_unbox_int@PLT
	movb	%al, -49(%rbp)
	jmp	.LBB19_6
.LBB19_11:
	movq	-32(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	callq	rt_list_car@PLT
	movq	%rax, %rdi
	callq	rt_unbox_opaque@PLT
	movq	%rax, %rcx
	movq	-32(%rbp), %rax
	movq	%rcx, -88(%rbp)
	movq	(%rax), %rdi
	movl	$1, %esi
	callq	rt_coll_drop@PLT
	movq	%rax, %rdi
	movq	-24(%rbp), %rax
	movq	(%rax), %rsi
	callq	"Sequence__take-while"
	movq	-88(%rbp), %rdi
	movq	%rax, %rsi
	callq	Sequence__prepend@PLT
	movq	%rax, -80(%rbp)
	jmp	.LBB19_13
.LBB19_12:
	movq	-32(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_coll_is_empty@PLT
	cmpl	$0, %eax
	jne	.LBB19_14
	jmp	.LBB19_15
.LBB19_13:
	movq	-80(%rbp), %rax
	movq	%rax, -40(%rbp)
	jmp	.LBB19_5
.LBB19_14:
	xorl	%eax, %eax
	movb	%al, -89(%rbp)
	jmp	.LBB19_16
.LBB19_15:
	movb	$1, %al
	movb	%al, -89(%rbp)
	jmp	.LBB19_16
.LBB19_16:
	movb	-89(%rbp), %al
	testb	$1, %al
	jne	.LBB19_17
	jmp	.LBB19_18
.LBB19_17:
	movq	-32(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_coll_empty@PLT
	movq	%rax, -104(%rbp)
	jmp	.LBB19_19
.LBB19_18:
	leaq	.Lerr_file.40(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.39(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB19_19:
	movq	-104(%rbp), %rax
	movq	%rax, -80(%rbp)
	jmp	.LBB19_13
.LBB19_20:
	callq	rt_profile_call_exit@PLT
.LBB19_21:
	movq	-48(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end19:
	.size	"Sequence__take-while", .Lfunc_end19-"Sequence__take-while"
	.cfi_endproc

	.prefalign	4, .Lfunc_end20, nop
	.type	"Sequence__drop-while",@function
"Sequence__drop-while":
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
	je	.LBB20_2
	leaq	.Lprofile_name.41(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB20_2:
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
	movq	(%rax), %rdi
	callq	rt_coll_is_empty@PLT
	cmpl	$0, %eax
	je	.LBB20_4
	movq	-32(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_coll_empty@PLT
	movq	%rax, -40(%rbp)
	jmp	.LBB20_5
.LBB20_4:
	movq	-32(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_coll_is_empty@PLT
	cmpl	$0, %eax
	jne	.LBB20_7
	jmp	.LBB20_8
.LBB20_5:
	movq	-40(%rbp), %rax
	movq	%rax, -48(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB20_20
	jmp	.LBB20_21
.LBB20_6:
	movb	-49(%rbp), %al
	testb	$1, %al
	jne	.LBB20_11
	jmp	.LBB20_12
.LBB20_7:
	xorl	%eax, %eax
	movb	%al, -50(%rbp)
	jmp	.LBB20_9
.LBB20_8:
	movb	$1, %al
	movb	%al, -50(%rbp)
	jmp	.LBB20_9
.LBB20_9:
	movb	-50(%rbp), %cl
	xorl	%eax, %eax
	testb	$1, %cl
	movb	%al, -49(%rbp)
	jne	.LBB20_10
	jmp	.LBB20_6
.LBB20_10:
	movq	-32(%rbp), %rax
	movq	-24(%rbp), %rcx
	movq	(%rcx), %rcx
	movq	%rcx, -72(%rbp)
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -64(%rbp)
	movq	%rcx, %rsp
	movq	(%rax), %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	callq	rt_list_car@PLT
	movq	%rax, %rdi
	callq	rt_unbox_opaque@PLT
	movq	-72(%rbp), %rdi
	movq	-64(%rbp), %rdx
	movq	%rax, (%rdx)
	movl	$1, %esi
	callq	rt_closure_calln@PLT
	movq	%rax, %rdi
	callq	rt_unbox_int@PLT
	movb	%al, -49(%rbp)
	jmp	.LBB20_6
.LBB20_11:
	movq	-32(%rbp), %rax
	movq	(%rax), %rdi
	movl	$1, %esi
	callq	rt_coll_drop@PLT
	movq	%rax, %rdi
	movq	-24(%rbp), %rax
	movq	(%rax), %rsi
	callq	"Sequence__drop-while"
	movq	%rax, -80(%rbp)
	jmp	.LBB20_13
.LBB20_12:
	movq	-32(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_coll_is_empty@PLT
	cmpl	$0, %eax
	jne	.LBB20_14
	jmp	.LBB20_15
.LBB20_13:
	movq	-80(%rbp), %rax
	movq	%rax, -40(%rbp)
	jmp	.LBB20_5
.LBB20_14:
	xorl	%eax, %eax
	movb	%al, -81(%rbp)
	jmp	.LBB20_16
.LBB20_15:
	movb	$1, %al
	movb	%al, -81(%rbp)
	jmp	.LBB20_16
.LBB20_16:
	movb	-81(%rbp), %al
	testb	$1, %al
	jne	.LBB20_17
	jmp	.LBB20_18
.LBB20_17:
	movq	-32(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	callq	rt_list_car@PLT
	movq	%rax, %rdi
	callq	rt_unbox_opaque@PLT
	movq	%rax, %rcx
	movq	-32(%rbp), %rax
	movq	%rcx, -104(%rbp)
	movq	(%rax), %rdi
	movl	$1, %esi
	callq	rt_coll_drop@PLT
	movq	-104(%rbp), %rdi
	movq	%rax, %rsi
	callq	Sequence__prepend@PLT
	movq	%rax, -96(%rbp)
	jmp	.LBB20_19
.LBB20_18:
	leaq	.Lerr_file.43(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.42(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB20_19:
	movq	-96(%rbp), %rax
	movq	%rax, -80(%rbp)
	jmp	.LBB20_13
.LBB20_20:
	callq	rt_profile_call_exit@PLT
.LBB20_21:
	movq	-48(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end20:
	.size	"Sequence__drop-while", .Lfunc_end20-"Sequence__drop-while"
	.cfi_endproc

	.globl	Sequence__filter
	.prefalign	4, .Lfunc_end21, nop
	.type	Sequence__filter,@function
Sequence__filter:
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
	je	.LBB21_2
	leaq	.Lprofile_name.44(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB21_2:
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
	movq	(%rax), %rdi
	callq	rt_coll_is_empty@PLT
	cmpl	$0, %eax
	je	.LBB21_4
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_coll_empty@PLT
	movq	%rax, -40(%rbp)
	jmp	.LBB21_5
.LBB21_4:
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_coll_is_empty@PLT
	cmpl	$0, %eax
	jne	.LBB21_7
	jmp	.LBB21_8
.LBB21_5:
	movq	-40(%rbp), %rax
	movq	%rax, -48(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB21_20
	jmp	.LBB21_21
.LBB21_6:
	movb	-49(%rbp), %al
	testb	$1, %al
	jne	.LBB21_11
	jmp	.LBB21_12
.LBB21_7:
	xorl	%eax, %eax
	movb	%al, -50(%rbp)
	jmp	.LBB21_9
.LBB21_8:
	movb	$1, %al
	movb	%al, -50(%rbp)
	jmp	.LBB21_9
.LBB21_9:
	movb	-50(%rbp), %cl
	xorl	%eax, %eax
	testb	$1, %cl
	movb	%al, -49(%rbp)
	jne	.LBB21_10
	jmp	.LBB21_6
.LBB21_10:
	movq	-24(%rbp), %rax
	movq	-32(%rbp), %rcx
	movq	(%rcx), %rcx
	movq	%rcx, -72(%rbp)
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -64(%rbp)
	movq	%rcx, %rsp
	movq	(%rax), %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	callq	rt_list_car@PLT
	movq	%rax, %rdi
	callq	rt_unbox_opaque@PLT
	movq	-72(%rbp), %rdi
	movq	-64(%rbp), %rdx
	movq	%rax, (%rdx)
	movl	$1, %esi
	callq	rt_closure_calln@PLT
	movq	%rax, %rdi
	callq	rt_unbox_int@PLT
	movb	%al, -49(%rbp)
	jmp	.LBB21_6
.LBB21_11:
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	callq	rt_list_car@PLT
	movq	%rax, %rdi
	callq	rt_unbox_opaque@PLT
	movq	-32(%rbp), %rcx
	movq	%rax, %rdx
	movq	-24(%rbp), %rax
	movq	%rdx, -88(%rbp)
	movq	(%rcx), %rcx
	movq	%rcx, -96(%rbp)
	movq	(%rax), %rdi
	movl	$1, %esi
	callq	rt_coll_drop@PLT
	movq	-96(%rbp), %rdi
	movq	%rax, %rsi
	callq	Sequence__filter@PLT
	movq	-88(%rbp), %rdi
	movq	%rax, %rsi
	callq	Sequence__prepend@PLT
	movq	%rax, -80(%rbp)
	jmp	.LBB21_13
.LBB21_12:
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_coll_is_empty@PLT
	cmpl	$0, %eax
	jne	.LBB21_14
	jmp	.LBB21_15
.LBB21_13:
	movq	-80(%rbp), %rax
	movq	%rax, -40(%rbp)
	jmp	.LBB21_5
.LBB21_14:
	xorl	%eax, %eax
	movb	%al, -97(%rbp)
	jmp	.LBB21_16
.LBB21_15:
	movb	$1, %al
	movb	%al, -97(%rbp)
	jmp	.LBB21_16
.LBB21_16:
	movb	-97(%rbp), %al
	testb	$1, %al
	jne	.LBB21_17
	jmp	.LBB21_18
.LBB21_17:
	movq	-24(%rbp), %rax
	movq	-32(%rbp), %rcx
	movq	(%rcx), %rcx
	movq	%rcx, -120(%rbp)
	movq	(%rax), %rdi
	movl	$1, %esi
	callq	rt_coll_drop@PLT
	movq	-120(%rbp), %rdi
	movq	%rax, %rsi
	callq	Sequence__filter@PLT
	movq	%rax, -112(%rbp)
	jmp	.LBB21_19
.LBB21_18:
	leaq	.Lerr_file.46(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.45(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB21_19:
	movq	-112(%rbp), %rax
	movq	%rax, -80(%rbp)
	jmp	.LBB21_13
.LBB21_20:
	callq	rt_profile_call_exit@PLT
.LBB21_21:
	movq	-48(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end21:
	.size	Sequence__filter, .Lfunc_end21-Sequence__filter
	.cfi_endproc

	.globl	"Sequence__any?"
	.prefalign	4, .Lfunc_end22, nop
	.type	"Sequence__any?",@function
"Sequence__any?":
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
	je	.LBB22_2
	leaq	.Lprofile_name.47(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB22_2:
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
	movq	(%rax), %rdi
	callq	rt_coll_is_empty@PLT
	cmpl	$0, %eax
	je	.LBB22_4
	xorl	%edi, %edi
	callq	rt_value_bool@PLT
	movq	%rax, -40(%rbp)
	jmp	.LBB22_5
.LBB22_4:
	movq	-32(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_coll_is_empty@PLT
	cmpl	$0, %eax
	jne	.LBB22_6
	jmp	.LBB22_7
.LBB22_5:
	movq	-40(%rbp), %rdi
	callq	rt_unbox_int@PLT
	movb	%al, -41(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB22_15
	jmp	.LBB22_16
.LBB22_6:
	xorl	%eax, %eax
	movb	%al, -42(%rbp)
	jmp	.LBB22_8
.LBB22_7:
	movb	$1, %al
	movb	%al, -42(%rbp)
	jmp	.LBB22_8
.LBB22_8:
	movb	-42(%rbp), %al
	testb	$1, %al
	jne	.LBB22_9
	jmp	.LBB22_10
.LBB22_9:
	movq	-32(%rbp), %rax
	movq	-24(%rbp), %rcx
	movq	(%rcx), %rcx
	movq	%rcx, -64(%rbp)
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -56(%rbp)
	movq	%rcx, %rsp
	movq	(%rax), %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	callq	rt_list_car@PLT
	movq	%rax, %rdi
	callq	rt_unbox_opaque@PLT
	movq	-64(%rbp), %rdi
	movq	-56(%rbp), %rdx
	movq	%rax, (%rdx)
	movl	$1, %esi
	callq	rt_closure_calln@PLT
	movq	%rax, %rdi
	callq	rt_unbox_int@PLT
	testq	$1, %rax
	jne	.LBB22_12
	jmp	.LBB22_13
.LBB22_10:
	leaq	.Lerr_file.49(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.48(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB22_11:
	movq	-72(%rbp), %rax
	movq	%rax, -40(%rbp)
	jmp	.LBB22_5
.LBB22_12:
	movb	$1, %al
	movb	%al, -73(%rbp)
	jmp	.LBB22_14
.LBB22_13:
	movq	-32(%rbp), %rax
	movq	(%rax), %rdi
	movl	$1, %esi
	callq	rt_coll_drop@PLT
	movq	%rax, %rdi
	movq	-24(%rbp), %rax
	movq	(%rax), %rsi
	callq	"Sequence__any?"@PLT
	movb	%al, -73(%rbp)
.LBB22_14:
	movb	-73(%rbp), %al
	andb	$1, %al
	movzbl	%al, %edi
	callq	rt_value_bool@PLT
	movq	%rax, -72(%rbp)
	jmp	.LBB22_11
.LBB22_15:
	callq	rt_profile_call_exit@PLT
.LBB22_16:
	movb	-41(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end22:
	.size	"Sequence__any?", .Lfunc_end22-"Sequence__any?"
	.cfi_endproc

	.globl	"Sequence__all?"
	.prefalign	4, .Lfunc_end23, nop
	.type	"Sequence__all?",@function
"Sequence__all?":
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
	je	.LBB23_2
	leaq	.Lprofile_name.50(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB23_2:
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
	movq	(%rax), %rdi
	callq	rt_coll_is_empty@PLT
	cmpl	$0, %eax
	je	.LBB23_4
	movl	$1, %edi
	callq	rt_value_bool@PLT
	movq	%rax, -40(%rbp)
	jmp	.LBB23_5
.LBB23_4:
	movq	-32(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_coll_is_empty@PLT
	cmpl	$0, %eax
	jne	.LBB23_7
	jmp	.LBB23_8
.LBB23_5:
	movq	-40(%rbp), %rdi
	callq	rt_unbox_int@PLT
	movb	%al, -41(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB23_20
	jmp	.LBB23_21
.LBB23_6:
	movb	-42(%rbp), %al
	testb	$1, %al
	jne	.LBB23_11
	jmp	.LBB23_12
.LBB23_7:
	xorl	%eax, %eax
	movb	%al, -43(%rbp)
	jmp	.LBB23_9
.LBB23_8:
	movb	$1, %al
	movb	%al, -43(%rbp)
	jmp	.LBB23_9
.LBB23_9:
	movb	-43(%rbp), %cl
	xorl	%eax, %eax
	testb	$1, %cl
	movb	%al, -42(%rbp)
	jne	.LBB23_10
	jmp	.LBB23_6
.LBB23_10:
	movq	-32(%rbp), %rax
	movq	-24(%rbp), %rcx
	movq	(%rcx), %rcx
	movq	%rcx, -64(%rbp)
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -56(%rbp)
	movq	%rcx, %rsp
	movq	(%rax), %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	callq	rt_list_car@PLT
	movq	%rax, %rdi
	callq	rt_unbox_opaque@PLT
	movq	-64(%rbp), %rdi
	movq	-56(%rbp), %rdx
	movq	%rax, (%rdx)
	movl	$1, %esi
	callq	rt_closure_calln@PLT
	movq	%rax, %rdi
	callq	rt_unbox_int@PLT
	movb	%al, -42(%rbp)
	jmp	.LBB23_6
.LBB23_11:
	movq	-32(%rbp), %rax
	movq	(%rax), %rdi
	movl	$1, %esi
	callq	rt_coll_drop@PLT
	movq	%rax, %rdi
	movq	-24(%rbp), %rax
	movq	(%rax), %rsi
	callq	"Sequence__all?"@PLT
	andb	$1, %al
	movzbl	%al, %edi
	callq	rt_value_bool@PLT
	movq	%rax, -72(%rbp)
	jmp	.LBB23_13
.LBB23_12:
	movq	-32(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_coll_is_empty@PLT
	cmpl	$0, %eax
	jne	.LBB23_14
	jmp	.LBB23_15
.LBB23_13:
	movq	-72(%rbp), %rax
	movq	%rax, -40(%rbp)
	jmp	.LBB23_5
.LBB23_14:
	xorl	%eax, %eax
	movb	%al, -73(%rbp)
	jmp	.LBB23_16
.LBB23_15:
	movb	$1, %al
	movb	%al, -73(%rbp)
	jmp	.LBB23_16
.LBB23_16:
	movb	-73(%rbp), %al
	testb	$1, %al
	jne	.LBB23_17
	jmp	.LBB23_18
.LBB23_17:
	xorl	%edi, %edi
	callq	rt_value_bool@PLT
	movq	%rax, -88(%rbp)
	jmp	.LBB23_19
.LBB23_18:
	leaq	.Lerr_file.52(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.51(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB23_19:
	movq	-88(%rbp), %rax
	movq	%rax, -72(%rbp)
	jmp	.LBB23_13
.LBB23_20:
	callq	rt_profile_call_exit@PLT
.LBB23_21:
	movb	-41(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end23:
	.size	"Sequence__all?", .Lfunc_end23-"Sequence__all?"
	.cfi_endproc

	.globl	Sequence__zip
	.prefalign	4, .Lfunc_end24, nop
	.type	Sequence__zip,@function
Sequence__zip:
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
	je	.LBB24_2
	leaq	.Lprofile_name.53(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB24_2:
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
	movq	(%rax), %rdi
	callq	rt_coll_is_empty@PLT
	cmpl	$0, %eax
	je	.LBB24_4
	movq	-32(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_coll_empty@PLT
	movq	%rax, -40(%rbp)
	jmp	.LBB24_5
.LBB24_4:
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_coll_is_empty@PLT
	cmpl	$0, %eax
	jne	.LBB24_6
	jmp	.LBB24_7
.LBB24_5:
	movq	-40(%rbp), %rax
	movq	%rax, -48(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB24_20
	jmp	.LBB24_21
.LBB24_6:
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_coll_empty@PLT
	movq	%rax, -56(%rbp)
	jmp	.LBB24_8
.LBB24_7:
	movq	-32(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_coll_is_empty@PLT
	cmpl	$0, %eax
	jne	.LBB24_10
	jmp	.LBB24_11
.LBB24_8:
	movq	-56(%rbp), %rax
	movq	%rax, -40(%rbp)
	jmp	.LBB24_5
.LBB24_9:
	movb	-57(%rbp), %al
	testb	$1, %al
	jne	.LBB24_17
	jmp	.LBB24_18
.LBB24_10:
	xorl	%eax, %eax
	movb	%al, -58(%rbp)
	jmp	.LBB24_12
.LBB24_11:
	movb	$1, %al
	movb	%al, -58(%rbp)
	jmp	.LBB24_12
.LBB24_12:
	movb	-58(%rbp), %cl
	xorl	%eax, %eax
	testb	$1, %cl
	movb	%al, -57(%rbp)
	jne	.LBB24_13
	jmp	.LBB24_9
.LBB24_13:
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_coll_is_empty@PLT
	cmpl	$0, %eax
	je	.LBB24_15
	xorl	%eax, %eax
	movb	%al, -59(%rbp)
	jmp	.LBB24_16
.LBB24_15:
	movb	$1, %al
	movb	%al, -59(%rbp)
	jmp	.LBB24_16
.LBB24_16:
	movb	-59(%rbp), %al
	movb	%al, -57(%rbp)
	jmp	.LBB24_9
.LBB24_17:
	callq	rt_list_new@PLT
	movq	%rax, %rcx
	movq	-32(%rbp), %rax
	movq	%rcx, -96(%rbp)
	movq	(%rax), %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	callq	rt_list_car@PLT
	movq	%rax, %rdi
	callq	rt_unbox_opaque@PLT
	movq	-96(%rbp), %rdi
	movq	%rax, %rsi
	callq	rt_list_append@PLT
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	callq	rt_list_car@PLT
	movq	%rax, %rdi
	callq	rt_unbox_opaque@PLT
	movq	-96(%rbp), %rdi
	movq	%rax, %rsi
	callq	rt_list_append@PLT
	movq	-96(%rbp), %rdi
	callq	rt_value_list@PLT
	movq	%rax, %rcx
	movq	-32(%rbp), %rax
	movq	%rcx, -80(%rbp)
	movq	(%rax), %rdi
	movl	$1, %esi
	callq	rt_coll_drop@PLT
	movq	%rax, %rcx
	movq	-24(%rbp), %rax
	movq	%rcx, -88(%rbp)
	movq	(%rax), %rdi
	movl	$1, %esi
	callq	rt_coll_drop@PLT
	movq	-88(%rbp), %rdi
	movq	%rax, %rsi
	callq	Sequence__zip@PLT
	movq	-80(%rbp), %rdi
	movq	%rax, %rsi
	callq	Sequence__prepend@PLT
	movq	%rax, -72(%rbp)
	jmp	.LBB24_19
.LBB24_18:
	leaq	.Lerr_file.55(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.54(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB24_19:
	movq	-72(%rbp), %rax
	movq	%rax, -56(%rbp)
	jmp	.LBB24_8
.LBB24_20:
	callq	rt_profile_call_exit@PLT
.LBB24_21:
	movq	-48(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end24:
	.size	Sequence__zip, .Lfunc_end24-Sequence__zip
	.cfi_endproc

	.prefalign	4, .Lfunc_end25, nop
	.type	"Sequence__zip-with",@function
"Sequence__zip-with":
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
	je	.LBB25_2
	leaq	.Lprofile_name.56(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB25_2:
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
	movq	(%rax), %rdi
	callq	rt_coll_is_empty@PLT
	cmpl	$0, %eax
	je	.LBB25_4
	movq	-48(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_coll_empty@PLT
	movq	%rax, -56(%rbp)
	jmp	.LBB25_5
.LBB25_4:
	movq	-40(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_coll_is_empty@PLT
	cmpl	$0, %eax
	jne	.LBB25_6
	jmp	.LBB25_7
.LBB25_5:
	movq	-56(%rbp), %rax
	movq	%rax, -64(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB25_20
	jmp	.LBB25_21
.LBB25_6:
	movq	-40(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_coll_empty@PLT
	movq	%rax, -72(%rbp)
	jmp	.LBB25_8
.LBB25_7:
	movq	-48(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_coll_is_empty@PLT
	cmpl	$0, %eax
	jne	.LBB25_10
	jmp	.LBB25_11
.LBB25_8:
	movq	-72(%rbp), %rax
	movq	%rax, -56(%rbp)
	jmp	.LBB25_5
.LBB25_9:
	movb	-73(%rbp), %al
	testb	$1, %al
	jne	.LBB25_17
	jmp	.LBB25_18
.LBB25_10:
	xorl	%eax, %eax
	movb	%al, -74(%rbp)
	jmp	.LBB25_12
.LBB25_11:
	movb	$1, %al
	movb	%al, -74(%rbp)
	jmp	.LBB25_12
.LBB25_12:
	movb	-74(%rbp), %cl
	xorl	%eax, %eax
	testb	$1, %cl
	movb	%al, -73(%rbp)
	jne	.LBB25_13
	jmp	.LBB25_9
.LBB25_13:
	movq	-40(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_coll_is_empty@PLT
	cmpl	$0, %eax
	je	.LBB25_15
	xorl	%eax, %eax
	movb	%al, -75(%rbp)
	jmp	.LBB25_16
.LBB25_15:
	movb	$1, %al
	movb	%al, -75(%rbp)
	jmp	.LBB25_16
.LBB25_16:
	movb	-75(%rbp), %al
	movb	%al, -73(%rbp)
	jmp	.LBB25_9
.LBB25_17:
	movq	-32(%rbp), %rcx
	movq	-48(%rbp), %rax
	movq	(%rcx), %rcx
	movq	%rcx, -120(%rbp)
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -112(%rbp)
	movq	%rcx, %rsp
	movq	(%rax), %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	callq	rt_list_car@PLT
	movq	%rax, %rdi
	callq	rt_unbox_opaque@PLT
	movq	-112(%rbp), %rcx
	movq	%rax, %rdx
	movq	-40(%rbp), %rax
	movq	%rdx, (%rcx)
	movq	(%rax), %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	callq	rt_list_car@PLT
	movq	%rax, %rdi
	callq	rt_unbox_opaque@PLT
	movq	-120(%rbp), %rdi
	movq	-112(%rbp), %rdx
	movq	%rax, 8(%rdx)
	movl	$2, %esi
	callq	rt_closure_calln@PLT
	movq	%rax, %rcx
	movq	-48(%rbp), %rax
	movq	%rcx, -96(%rbp)
	movq	(%rax), %rdi
	movl	$1, %esi
	callq	rt_coll_drop@PLT
	movq	%rax, %rcx
	movq	-40(%rbp), %rax
	movq	%rcx, -104(%rbp)
	movq	(%rax), %rdi
	movl	$1, %esi
	callq	rt_coll_drop@PLT
	movq	-104(%rbp), %rdi
	movq	%rax, %rsi
	movq	-32(%rbp), %rax
	movq	(%rax), %rdx
	callq	"Sequence__zip-with"
	movq	-96(%rbp), %rdi
	movq	%rax, %rsi
	callq	Sequence__prepend@PLT
	movq	%rax, -88(%rbp)
	jmp	.LBB25_19
.LBB25_18:
	leaq	.Lerr_file.58(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.57(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB25_19:
	movq	-88(%rbp), %rax
	movq	%rax, -72(%rbp)
	jmp	.LBB25_8
.LBB25_20:
	callq	rt_profile_call_exit@PLT
.LBB25_21:
	movq	-64(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end25:
	.size	"Sequence__zip-with", .Lfunc_end25-"Sequence__zip-with"
	.cfi_endproc

	.globl	Sequence__snoc
	.prefalign	4, .Lfunc_end26, nop
	.type	Sequence__snoc,@function
Sequence__snoc:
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
	je	.LBB26_2
	leaq	.Lprofile_name.59(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB26_2:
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
	movq	(%rax), %rdi
	callq	rt_coll_is_empty@PLT
	cmpl	$0, %eax
	je	.LBB26_4
	callq	rt_list_new@PLT
	movq	%rax, %rdi
	movq	-24(%rbp), %rax
	movq	%rdi, -48(%rbp)
	movq	(%rax), %rsi
	callq	rt_list_append@PLT
	movq	-48(%rbp), %rdi
	callq	rt_value_list@PLT
	movq	%rax, -40(%rbp)
	jmp	.LBB26_5
.LBB26_4:
	movq	-32(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_coll_is_empty@PLT
	cmpl	$0, %eax
	jne	.LBB26_6
	jmp	.LBB26_7
.LBB26_5:
	movq	-40(%rbp), %rax
	movq	%rax, -56(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB26_12
	jmp	.LBB26_13
.LBB26_6:
	xorl	%eax, %eax
	movb	%al, -57(%rbp)
	jmp	.LBB26_8
.LBB26_7:
	movb	$1, %al
	movb	%al, -57(%rbp)
	jmp	.LBB26_8
.LBB26_8:
	movb	-57(%rbp), %al
	testb	$1, %al
	jne	.LBB26_9
	jmp	.LBB26_10
.LBB26_9:
	movq	-32(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	callq	rt_list_car@PLT
	movq	%rax, %rdi
	callq	rt_unbox_opaque@PLT
	movq	%rax, %rcx
	movq	-32(%rbp), %rax
	movq	%rcx, -80(%rbp)
	movq	(%rax), %rdi
	movl	$1, %esi
	callq	rt_coll_drop@PLT
	movq	%rax, %rdi
	movq	-24(%rbp), %rax
	movq	(%rax), %rsi
	callq	Sequence__snoc@PLT
	movq	-80(%rbp), %rdi
	movq	%rax, %rsi
	callq	Sequence__prepend@PLT
	movq	%rax, -72(%rbp)
	jmp	.LBB26_11
.LBB26_10:
	leaq	.Lerr_file.61(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.60(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB26_11:
	movq	-72(%rbp), %rax
	movq	%rax, -40(%rbp)
	jmp	.LBB26_5
.LBB26_12:
	callq	rt_profile_call_exit@PLT
.LBB26_13:
	movq	-56(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end26:
	.size	Sequence__snoc, .Lfunc_end26-Sequence__snoc
	.cfi_endproc

	.globl	__impl_Sequence__x5ba_x5d_uncons
	.prefalign	4, .Lfunc_end27, nop
	.type	__impl_Sequence__x5ba_x5d_uncons,@function
__impl_Sequence__x5ba_x5d_uncons:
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
	je	.LBB27_2
	leaq	.Lprofile_name.62(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB27_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, -16(%rbp)
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	movq	(%rax), %rdi
	callq	rt_coll_is_empty@PLT
	cmpl	$0, %eax
	je	.LBB27_4
	xorl	%eax, %eax
	movq	%rax, -24(%rbp)
	jmp	.LBB27_5
.LBB27_4:
	movq	-16(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_coll_is_empty@PLT
	cmpl	$0, %eax
	jne	.LBB27_6
	jmp	.LBB27_7
.LBB27_5:
	movq	-24(%rbp), %rax
	movq	%rax, -32(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB27_12
	jmp	.LBB27_13
.LBB27_6:
	xorl	%eax, %eax
	movb	%al, -33(%rbp)
	jmp	.LBB27_8
.LBB27_7:
	movb	$1, %al
	movb	%al, -33(%rbp)
	jmp	.LBB27_8
.LBB27_8:
	movb	-33(%rbp), %al
	testb	$1, %al
	jne	.LBB27_9
	jmp	.LBB27_10
.LBB27_9:
	callq	rt_list_new@PLT
	movq	%rax, %rcx
	movq	-16(%rbp), %rax
	movq	%rcx, -64(%rbp)
	movq	%rcx, -56(%rbp)
	movq	(%rax), %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	callq	rt_list_car@PLT
	movq	%rax, %rdi
	callq	rt_unbox_opaque@PLT
	movq	-64(%rbp), %rdi
	movq	%rax, %rsi
	callq	rt_list_append@PLT
	movq	-16(%rbp), %rax
	movq	(%rax), %rdi
	movl	$1, %esi
	callq	rt_coll_drop@PLT
	movq	%rax, %rcx
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	movq	(%rax), %rdi
	callq	Control_Strict__StrictValue@PLT
	movq	%rax, %rdi
	callq	rt_value_opaque@PLT
	movq	-56(%rbp), %rdi
	movq	%rax, %rsi
	callq	rt_list_append@PLT
	movq	-56(%rbp), %rdi
	callq	rt_value_list@PLT
	movq	%rax, -48(%rbp)
	jmp	.LBB27_11
.LBB27_10:
	leaq	.Lerr_file.64(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.63(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB27_11:
	movq	-48(%rbp), %rax
	movq	%rax, -24(%rbp)
	jmp	.LBB27_5
.LBB27_12:
	callq	rt_profile_call_exit@PLT
.LBB27_13:
	movq	-32(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end27:
	.size	__impl_Sequence__x5ba_x5d_uncons, .Lfunc_end27-__impl_Sequence__x5ba_x5d_uncons
	.cfi_endproc

	.globl	__impl_Sequence__x5ba_x5d_lower
	.prefalign	4, .Lfunc_end28, nop
	.type	__impl_Sequence__x5ba_x5d_lower,@function
__impl_Sequence__x5ba_x5d_lower:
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
	je	.LBB28_2
	leaq	.Lprofile_name.65(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB28_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, -24(%rbp)
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	leaq	__tramp_12(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %esi
	xorl	%edx, %edx
	movl	$1, %ecx
	leaq	.Lfn_name(%rip), %r8
	callq	rt_value_closure_named@PLT
	movq	%rax, %rdi
	movq	-24(%rbp), %rax
	movq	(%rax), %rsi
	callq	Data_Sequence_Producer__ProducerState@PLT
	movq	%rax, -16(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB28_4
	callq	rt_profile_call_exit@PLT
.LBB28_4:
	movq	-16(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end28:
	.size	__impl_Sequence__x5ba_x5d_lower, .Lfunc_end28-__impl_Sequence__x5ba_x5d_lower
	.cfi_endproc

	.prefalign	4, .Lfunc_end29, nop
	.type	__tramp_12,@function
__tramp_12:
	.cfi_startproc
	pushq	%rax
	.cfi_def_cfa_offset 16
	movq	(%rdx), %rdi
	callq	"Sequence__sequence-transition"@PLT
	popq	%rcx
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end29:
	.size	__tramp_12, .Lfunc_end29-__tramp_12
	.cfi_endproc

	.globl	__impl_Sequence_Coll_uncons
	.prefalign	4, .Lfunc_end30, nop
	.type	__impl_Sequence_Coll_uncons,@function
__impl_Sequence_Coll_uncons:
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
	je	.LBB30_2
	leaq	.Lprofile_name.66(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB30_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, -16(%rbp)
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	movq	(%rax), %rdi
	callq	rt_coll_is_empty@PLT
	cmpl	$0, %eax
	je	.LBB30_4
	xorl	%eax, %eax
	movq	%rax, -24(%rbp)
	jmp	.LBB30_5
.LBB30_4:
	callq	rt_list_new@PLT
	movq	%rax, %rcx
	movq	-16(%rbp), %rax
	movq	%rcx, -40(%rbp)
	movq	%rcx, -32(%rbp)
	movq	(%rax), %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	callq	rt_list_car@PLT
	movq	%rax, %rdi
	callq	rt_unbox_opaque@PLT
	movq	-40(%rbp), %rdi
	movq	%rax, %rsi
	callq	rt_list_append@PLT
	movq	-16(%rbp), %rax
	movq	(%rax), %rdi
	movl	$1, %esi
	callq	rt_coll_drop@PLT
	movq	%rax, %rcx
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	movq	(%rax), %rdi
	callq	Control_Strict__StrictValue@PLT
	movq	%rax, %rdi
	callq	rt_value_opaque@PLT
	movq	-32(%rbp), %rdi
	movq	%rax, %rsi
	callq	rt_list_append@PLT
	movq	-32(%rbp), %rdi
	callq	rt_value_list@PLT
	movq	%rax, -24(%rbp)
.LBB30_5:
	movq	-24(%rbp), %rax
	movq	%rax, -48(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB30_7
	callq	rt_profile_call_exit@PLT
.LBB30_7:
	movq	-48(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end30:
	.size	__impl_Sequence_Coll_uncons, .Lfunc_end30-__impl_Sequence_Coll_uncons
	.cfi_endproc

	.globl	__impl_Sequence_Coll_lower
	.prefalign	4, .Lfunc_end31, nop
	.type	__impl_Sequence_Coll_lower,@function
__impl_Sequence_Coll_lower:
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
	je	.LBB31_2
	leaq	.Lprofile_name.67(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB31_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, -24(%rbp)
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	leaq	__tramp_13(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %esi
	xorl	%edx, %edx
	movl	$1, %ecx
	leaq	.Lfn_name.68(%rip), %r8
	callq	rt_value_closure_named@PLT
	movq	%rax, %rdi
	movq	-24(%rbp), %rax
	movq	(%rax), %rsi
	callq	Data_Sequence_Producer__ProducerState@PLT
	movq	%rax, -16(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB31_4
	callq	rt_profile_call_exit@PLT
.LBB31_4:
	movq	-16(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end31:
	.size	__impl_Sequence_Coll_lower, .Lfunc_end31-__impl_Sequence_Coll_lower
	.cfi_endproc

	.prefalign	4, .Lfunc_end32, nop
	.type	__tramp_13,@function
__tramp_13:
	.cfi_startproc
	pushq	%rax
	.cfi_def_cfa_offset 16
	movq	(%rdx), %rdi
	callq	"Sequence__sequence-transition"@PLT
	popq	%rcx
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end32:
	.size	__tramp_13, .Lfunc_end32-__tramp_13
	.cfi_endproc

	.globl	__impl_MaterializedSequence_Coll_filter
	.prefalign	4, .Lfunc_end33, nop
	.type	__impl_MaterializedSequence_Coll_filter,@function
__impl_MaterializedSequence_Coll_filter:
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
	je	.LBB33_2
	leaq	.Lprofile_name.69(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB33_2:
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
	callq	Sequence__filter@PLT
	movq	%rax, -24(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB33_4
	callq	rt_profile_call_exit@PLT
.LBB33_4:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end33:
	.size	__impl_MaterializedSequence_Coll_filter, .Lfunc_end33-__impl_MaterializedSequence_Coll_filter
	.cfi_endproc

	.globl	__impl_MaterializedSequence_Coll_prepend
	.prefalign	4, .Lfunc_end34, nop
	.type	__impl_MaterializedSequence_Coll_prepend,@function
__impl_MaterializedSequence_Coll_prepend:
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
	je	.LBB34_2
	leaq	.Lprofile_name.70(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB34_2:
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
	callq	rt_coll_prepend@PLT
	movq	%rax, -24(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB34_4
	callq	rt_profile_call_exit@PLT
.LBB34_4:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end34:
	.size	__impl_MaterializedSequence_Coll_prepend, .Lfunc_end34-__impl_MaterializedSequence_Coll_prepend
	.cfi_endproc

	.globl	__impl_MaterializedSequence_Coll_null_x3f
	.prefalign	4, .Lfunc_end35, nop
	.type	__impl_MaterializedSequence_Coll_null_x3f,@function
__impl_MaterializedSequence_Coll_null_x3f:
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
	je	.LBB35_2
	leaq	.Lprofile_name.71(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB35_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	movq	(%rax), %rdi
	callq	"Sequence__null?"@PLT
	movb	%al, -9(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB35_4
	callq	rt_profile_call_exit@PLT
.LBB35_4:
	movb	-9(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end35:
	.size	__impl_MaterializedSequence_Coll_null_x3f, .Lfunc_end35-__impl_MaterializedSequence_Coll_null_x3f
	.cfi_endproc

	.globl	__impl_MaterializedSequence_Coll_length
	.prefalign	4, .Lfunc_end36, nop
	.type	__impl_MaterializedSequence_Coll_length,@function
__impl_MaterializedSequence_Coll_length:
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
	je	.LBB36_2
	leaq	.Lprofile_name.72(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB36_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	movq	(%rax), %rdi
	callq	rt_coll_count@PLT
	movq	%rax, -16(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB36_4
	callq	rt_profile_call_exit@PLT
.LBB36_4:
	movq	-16(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end36:
	.size	__impl_MaterializedSequence_Coll_length, .Lfunc_end36-__impl_MaterializedSequence_Coll_length
	.cfi_endproc

	.globl	__impl_MaterializedSequence_Coll_reverse
	.prefalign	4, .Lfunc_end37, nop
	.type	__impl_MaterializedSequence_Coll_reverse,@function
__impl_MaterializedSequence_Coll_reverse:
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
	je	.LBB37_2
	leaq	.Lprofile_name.73(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB37_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	movq	(%rax), %rdi
	callq	Sequence__reverse@PLT
	movq	%rax, -16(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB37_4
	callq	rt_profile_call_exit@PLT
.LBB37_4:
	movq	-16(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end37:
	.size	__impl_MaterializedSequence_Coll_reverse, .Lfunc_end37-__impl_MaterializedSequence_Coll_reverse
	.cfi_endproc

	.globl	__impl_MaterializedSequence_Coll_at
	.prefalign	4, .Lfunc_end38, nop
	.type	__impl_MaterializedSequence_Coll_at,@function
__impl_MaterializedSequence_Coll_at:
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
	je	.LBB38_2
	leaq	.Lprofile_name.74(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB38_2:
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
	callq	Sequence__at@PLT
	movq	%rax, -24(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB38_4
	callq	rt_profile_call_exit@PLT
.LBB38_4:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end38:
	.size	__impl_MaterializedSequence_Coll_at, .Lfunc_end38-__impl_MaterializedSequence_Coll_at
	.cfi_endproc

	.globl	__impl_MaterializedSequence_Coll_nth
	.prefalign	4, .Lfunc_end39, nop
	.type	__impl_MaterializedSequence_Coll_nth,@function
__impl_MaterializedSequence_Coll_nth:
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
	je	.LBB39_2
	leaq	.Lprofile_name.75(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB39_2:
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
	callq	Sequence__nth@PLT
	movq	%rax, -24(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB39_4
	callq	rt_profile_call_exit@PLT
.LBB39_4:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end39:
	.size	__impl_MaterializedSequence_Coll_nth, .Lfunc_end39-__impl_MaterializedSequence_Coll_nth
	.cfi_endproc

	.globl	__impl_MaterializedSequence_Coll_take
	.prefalign	4, .Lfunc_end40, nop
	.type	__impl_MaterializedSequence_Coll_take,@function
__impl_MaterializedSequence_Coll_take:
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
	je	.LBB40_2
	leaq	.Lprofile_name.76(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB40_2:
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
	callq	Sequence__take@PLT
	movq	%rax, -24(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB40_4
	callq	rt_profile_call_exit@PLT
.LBB40_4:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end40:
	.size	__impl_MaterializedSequence_Coll_take, .Lfunc_end40-__impl_MaterializedSequence_Coll_take
	.cfi_endproc

	.globl	__impl_MaterializedSequence_Coll_drop
	.prefalign	4, .Lfunc_end41, nop
	.type	__impl_MaterializedSequence_Coll_drop,@function
__impl_MaterializedSequence_Coll_drop:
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
	leaq	.Lprofile_name.77(%rip), %rdi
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
	callq	Sequence__drop@PLT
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
	.size	__impl_MaterializedSequence_Coll_drop, .Lfunc_end41-__impl_MaterializedSequence_Coll_drop
	.cfi_endproc

	.globl	__impl_MaterializedSequence_Coll_takeWhile
	.prefalign	4, .Lfunc_end42, nop
	.type	__impl_MaterializedSequence_Coll_takeWhile,@function
__impl_MaterializedSequence_Coll_takeWhile:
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
	je	.LBB42_2
	leaq	.Lprofile_name.78(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB42_2:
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
	callq	"Sequence__take-while"
	movq	%rax, -24(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB42_4
	callq	rt_profile_call_exit@PLT
.LBB42_4:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end42:
	.size	__impl_MaterializedSequence_Coll_takeWhile, .Lfunc_end42-__impl_MaterializedSequence_Coll_takeWhile
	.cfi_endproc

	.globl	__impl_MaterializedSequence_Coll_dropWhile
	.prefalign	4, .Lfunc_end43, nop
	.type	__impl_MaterializedSequence_Coll_dropWhile,@function
__impl_MaterializedSequence_Coll_dropWhile:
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
	je	.LBB43_2
	leaq	.Lprofile_name.79(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB43_2:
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
	callq	"Sequence__drop-while"
	movq	%rax, -24(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB43_4
	callq	rt_profile_call_exit@PLT
.LBB43_4:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end43:
	.size	__impl_MaterializedSequence_Coll_dropWhile, .Lfunc_end43-__impl_MaterializedSequence_Coll_dropWhile
	.cfi_endproc

	.globl	__impl_MaterializedSequence_Coll_any_x3f
	.prefalign	4, .Lfunc_end44, nop
	.type	__impl_MaterializedSequence_Coll_any_x3f,@function
__impl_MaterializedSequence_Coll_any_x3f:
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
	je	.LBB44_2
	leaq	.Lprofile_name.80(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB44_2:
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
	callq	"Sequence__any?"@PLT
	movb	%al, -17(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB44_4
	callq	rt_profile_call_exit@PLT
.LBB44_4:
	movb	-17(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end44:
	.size	__impl_MaterializedSequence_Coll_any_x3f, .Lfunc_end44-__impl_MaterializedSequence_Coll_any_x3f
	.cfi_endproc

	.globl	__impl_MaterializedSequence_Coll_all_x3f
	.prefalign	4, .Lfunc_end45, nop
	.type	__impl_MaterializedSequence_Coll_all_x3f,@function
__impl_MaterializedSequence_Coll_all_x3f:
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
	je	.LBB45_2
	leaq	.Lprofile_name.81(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB45_2:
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
	callq	"Sequence__all?"@PLT
	movb	%al, -17(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB45_4
	callq	rt_profile_call_exit@PLT
.LBB45_4:
	movb	-17(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end45:
	.size	__impl_MaterializedSequence_Coll_all_x3f, .Lfunc_end45-__impl_MaterializedSequence_Coll_all_x3f
	.cfi_endproc

	.globl	__impl_MaterializedSequence_Coll_zip
	.prefalign	4, .Lfunc_end46, nop
	.type	__impl_MaterializedSequence_Coll_zip,@function
__impl_MaterializedSequence_Coll_zip:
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
	je	.LBB46_2
	leaq	.Lprofile_name.82(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB46_2:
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
	callq	Sequence__zip@PLT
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
	.size	__impl_MaterializedSequence_Coll_zip, .Lfunc_end46-__impl_MaterializedSequence_Coll_zip
	.cfi_endproc

	.globl	__impl_MaterializedSequence_Coll_zipWith
	.prefalign	4, .Lfunc_end47, nop
	.type	__impl_MaterializedSequence_Coll_zipWith,@function
__impl_MaterializedSequence_Coll_zipWith:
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
	je	.LBB47_2
	leaq	.Lprofile_name.83(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB47_2:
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
	callq	"Sequence__zip-with"
	movq	%rax, -32(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB47_4
	callq	rt_profile_call_exit@PLT
.LBB47_4:
	movq	-32(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end47:
	.size	__impl_MaterializedSequence_Coll_zipWith, .Lfunc_end47-__impl_MaterializedSequence_Coll_zipWith
	.cfi_endproc

	.globl	__impl_MaterializedSequence_Coll_snoc
	.prefalign	4, .Lfunc_end48, nop
	.type	__impl_MaterializedSequence_Coll_snoc,@function
__impl_MaterializedSequence_Coll_snoc:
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
	je	.LBB48_2
	leaq	.Lprofile_name.84(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB48_2:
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
	callq	Sequence__snoc@PLT
	movq	%rax, -24(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB48_4
	callq	rt_profile_call_exit@PLT
.LBB48_4:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end48:
	.size	__impl_MaterializedSequence_Coll_snoc, .Lfunc_end48-__impl_MaterializedSequence_Coll_snoc
	.cfi_endproc

	.type	__init_Sequence_guard,@object
	.local	__init_Sequence_guard
	.comm	__init_Sequence_guard,1,1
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
	.asciz	"sequence-step"
	.size	.Lprofile_name, 14

	.type	.Lprofile_name.9,@object
.Lprofile_name.9:
	.asciz	"sequence-transition"
	.size	.Lprofile_name.9, 20

	.type	.Lprofile_name.10,@object
.Lprofile_name.10:
	.asciz	"Sequence.starts-with?"
	.size	.Lprofile_name.10, 22

	.type	.Lprofile_name.11,@object
.Lprofile_name.11:
	.asciz	"Sequence.ends-with?"
	.size	.Lprofile_name.11, 20

	.type	.Lprofile_name.12,@object
.Lprofile_name.12:
	.asciz	"Sequence.concat"
	.size	.Lprofile_name.12, 16

	.type	.Lprofile_name.13,@object
.Lprofile_name.13:
	.asciz	"Sequence.head"
	.size	.Lprofile_name.13, 14

	.type	.Lprofile_name.14,@object
.Lprofile_name.14:
	.asciz	"Sequence.tail"
	.size	.Lprofile_name.14, 14

	.type	.Lprofile_name.15,@object
.Lprofile_name.15:
	.asciz	"Sequence.count"
	.size	.Lprofile_name.15, 15

	.type	.Lprofile_name.16,@object
.Lprofile_name.16:
	.asciz	"Sequence.empty?"
	.size	.Lprofile_name.16, 16

	.type	.Lprofile_name.17,@object
.Lprofile_name.17:
	.asciz	"Sequence.prepend"
	.size	.Lprofile_name.17, 17

	.type	.Lprofile_name.18,@object
.Lprofile_name.18:
	.asciz	"Sequence.null?"
	.size	.Lprofile_name.18, 15

	.type	.Lerr_msg,@object
.Lerr_msg:
	.asciz	"called undefined function 'Sequence.null?'"
	.size	.Lerr_msg, 43

	.type	.Lerr_file,@object
.Lerr_file:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Sequence.mon"
	.size	.Lerr_file, 56

	.type	.Lprofile_name.19,@object
.Lprofile_name.19:
	.asciz	"Sequence.length"
	.size	.Lprofile_name.19, 16

	.type	.Lerr_msg.20,@object
.Lerr_msg.20:
	.asciz	"called undefined function 'Sequence.length'"
	.size	.Lerr_msg.20, 44

	.type	.Lerr_file.21,@object
.Lerr_file.21:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Sequence.mon"
	.size	.Lerr_file.21, 56

	.type	.Lprofile_name.22,@object
.Lprofile_name.22:
	.asciz	"Sequence.reverse-into"
	.size	.Lprofile_name.22, 22

	.type	.Lerr_msg.23,@object
.Lerr_msg.23:
	.asciz	"called undefined function 'Sequence.reverse-into'"
	.size	.Lerr_msg.23, 50

	.type	.Lerr_file.24,@object
.Lerr_file.24:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Sequence.mon"
	.size	.Lerr_file.24, 56

	.type	.Lprofile_name.25,@object
.Lprofile_name.25:
	.asciz	"Sequence.reverse"
	.size	.Lprofile_name.25, 17

	.type	.Lprofile_name.26,@object
.Lprofile_name.26:
	.asciz	"Sequence.at"
	.size	.Lprofile_name.26, 12

	.type	.Lerr_msg.27,@object
.Lerr_msg.27:
	.asciz	"called undefined function 'Sequence.at'"
	.size	.Lerr_msg.27, 40

	.type	.Lerr_file.28,@object
.Lerr_file.28:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Sequence.mon"
	.size	.Lerr_file.28, 56

	.type	.Lprofile_name.29,@object
.Lprofile_name.29:
	.asciz	"Sequence.nth"
	.size	.Lprofile_name.29, 13

	.type	.L__monad_str_lit,@object
.L__monad_str_lit:
	.asciz	"Sequence.nth: index out of bounds"
	.size	.L__monad_str_lit, 34

	.type	.Lerror_source,@object
.Lerror_source:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Sequence.mon"
	.size	.Lerror_source, 56

	.type	.Lerr_msg.30,@object
.Lerr_msg.30:
	.asciz	"called undefined function 'Sequence.nth'"
	.size	.Lerr_msg.30, 41

	.type	.Lerr_file.31,@object
.Lerr_file.31:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Sequence.mon"
	.size	.Lerr_file.31, 56

	.type	.Lprofile_name.32,@object
.Lprofile_name.32:
	.asciz	"Sequence.take"
	.size	.Lprofile_name.32, 14

	.type	.Lerr_msg.33,@object
.Lerr_msg.33:
	.asciz	"called undefined function 'Sequence.take'"
	.size	.Lerr_msg.33, 42

	.type	.Lerr_file.34,@object
.Lerr_file.34:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Sequence.mon"
	.size	.Lerr_file.34, 56

	.type	.Lprofile_name.35,@object
.Lprofile_name.35:
	.asciz	"Sequence.drop"
	.size	.Lprofile_name.35, 14

	.type	.Lerr_msg.36,@object
.Lerr_msg.36:
	.asciz	"called undefined function 'Sequence.drop'"
	.size	.Lerr_msg.36, 42

	.type	.Lerr_file.37,@object
.Lerr_file.37:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Sequence.mon"
	.size	.Lerr_file.37, 56

	.type	.Lprofile_name.38,@object
.Lprofile_name.38:
	.asciz	"Sequence.take-while"
	.size	.Lprofile_name.38, 20

	.type	.Lerr_msg.39,@object
.Lerr_msg.39:
	.asciz	"called undefined function 'Sequence.take-while'"
	.size	.Lerr_msg.39, 48

	.type	.Lerr_file.40,@object
.Lerr_file.40:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Sequence.mon"
	.size	.Lerr_file.40, 56

	.type	.Lprofile_name.41,@object
.Lprofile_name.41:
	.asciz	"Sequence.drop-while"
	.size	.Lprofile_name.41, 20

	.type	.Lerr_msg.42,@object
.Lerr_msg.42:
	.asciz	"called undefined function 'Sequence.drop-while'"
	.size	.Lerr_msg.42, 48

	.type	.Lerr_file.43,@object
.Lerr_file.43:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Sequence.mon"
	.size	.Lerr_file.43, 56

	.type	.Lprofile_name.44,@object
.Lprofile_name.44:
	.asciz	"Sequence.filter"
	.size	.Lprofile_name.44, 16

	.type	.Lerr_msg.45,@object
.Lerr_msg.45:
	.asciz	"called undefined function 'Sequence.filter'"
	.size	.Lerr_msg.45, 44

	.type	.Lerr_file.46,@object
.Lerr_file.46:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Sequence.mon"
	.size	.Lerr_file.46, 56

	.type	.Lprofile_name.47,@object
.Lprofile_name.47:
	.asciz	"Sequence.any?"
	.size	.Lprofile_name.47, 14

	.type	.Lerr_msg.48,@object
.Lerr_msg.48:
	.asciz	"called undefined function 'Sequence.any?'"
	.size	.Lerr_msg.48, 42

	.type	.Lerr_file.49,@object
.Lerr_file.49:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Sequence.mon"
	.size	.Lerr_file.49, 56

	.type	.Lprofile_name.50,@object
.Lprofile_name.50:
	.asciz	"Sequence.all?"
	.size	.Lprofile_name.50, 14

	.type	.Lerr_msg.51,@object
.Lerr_msg.51:
	.asciz	"called undefined function 'Sequence.all?'"
	.size	.Lerr_msg.51, 42

	.type	.Lerr_file.52,@object
.Lerr_file.52:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Sequence.mon"
	.size	.Lerr_file.52, 56

	.type	.Lprofile_name.53,@object
.Lprofile_name.53:
	.asciz	"Sequence.zip"
	.size	.Lprofile_name.53, 13

	.type	.Lerr_msg.54,@object
.Lerr_msg.54:
	.asciz	"called undefined function 'Sequence.zip'"
	.size	.Lerr_msg.54, 41

	.type	.Lerr_file.55,@object
.Lerr_file.55:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Sequence.mon"
	.size	.Lerr_file.55, 56

	.type	.Lprofile_name.56,@object
.Lprofile_name.56:
	.asciz	"Sequence.zip-with"
	.size	.Lprofile_name.56, 18

	.type	.Lerr_msg.57,@object
.Lerr_msg.57:
	.asciz	"called undefined function 'Sequence.zip-with'"
	.size	.Lerr_msg.57, 46

	.type	.Lerr_file.58,@object
.Lerr_file.58:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Sequence.mon"
	.size	.Lerr_file.58, 56

	.type	.Lprofile_name.59,@object
.Lprofile_name.59:
	.asciz	"Sequence.snoc"
	.size	.Lprofile_name.59, 14

	.type	.Lerr_msg.60,@object
.Lerr_msg.60:
	.asciz	"called undefined function 'Sequence.snoc'"
	.size	.Lerr_msg.60, 42

	.type	.Lerr_file.61,@object
.Lerr_file.61:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Sequence.mon"
	.size	.Lerr_file.61, 56

	.type	.Lprofile_name.62,@object
.Lprofile_name.62:
	.asciz	"__impl_Sequence__x5ba_x5d_uncons"
	.size	.Lprofile_name.62, 33

	.type	.Lerr_msg.63,@object
.Lerr_msg.63:
	.asciz	"called undefined function '__impl_Sequence__x5ba_x5d_uncons'"
	.size	.Lerr_msg.63, 61

	.type	.Lerr_file.64,@object
.Lerr_file.64:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Sequence.mon"
	.size	.Lerr_file.64, 56

	.type	.Lprofile_name.65,@object
.Lprofile_name.65:
	.asciz	"__impl_Sequence__x5ba_x5d_lower"
	.size	.Lprofile_name.65, 32

	.type	.Lfn_name,@object
.Lfn_name:
	.asciz	"sequence-transition"
	.size	.Lfn_name, 20

	.type	__dict_Sequence__x5ba_x5d,@object
	.bss
	.globl	__dict_Sequence__x5ba_x5d
	.p2align	3, 0x0
__dict_Sequence__x5ba_x5d:
	.zero	16
	.size	__dict_Sequence__x5ba_x5d, 16

	.type	__dict_ProductiveSequence__x5ba_x5d,@object
	.globl	__dict_ProductiveSequence__x5ba_x5d
	.p2align	3, 0x0
__dict_ProductiveSequence__x5ba_x5d:
	.size	__dict_ProductiveSequence__x5ba_x5d, 0

	.type	__dict_FiniteSequence__x5ba_x5d,@object
	.globl	__dict_FiniteSequence__x5ba_x5d
	.p2align	3, 0x0
__dict_FiniteSequence__x5ba_x5d:
	.size	__dict_FiniteSequence__x5ba_x5d, 0

	.type	.Lprofile_name.66,@object
	.section	.rodata.str1.1,"aMS",@progbits,1
.Lprofile_name.66:
	.asciz	"__impl_Sequence_Coll_uncons"
	.size	.Lprofile_name.66, 28

	.type	.Lprofile_name.67,@object
.Lprofile_name.67:
	.asciz	"__impl_Sequence_Coll_lower"
	.size	.Lprofile_name.67, 27

	.type	.Lfn_name.68,@object
.Lfn_name.68:
	.asciz	"sequence-transition"
	.size	.Lfn_name.68, 20

	.type	__dict_Sequence_Coll,@object
	.bss
	.globl	__dict_Sequence_Coll
	.p2align	3, 0x0
__dict_Sequence_Coll:
	.zero	16
	.size	__dict_Sequence_Coll, 16

	.type	__dict_ProductiveSequence_Coll,@object
	.globl	__dict_ProductiveSequence_Coll
	.p2align	3, 0x0
__dict_ProductiveSequence_Coll:
	.size	__dict_ProductiveSequence_Coll, 0

	.type	__dict_FiniteSequence_Coll,@object
	.globl	__dict_FiniteSequence_Coll
	.p2align	3, 0x0
__dict_FiniteSequence_Coll:
	.size	__dict_FiniteSequence_Coll, 0

	.type	.Lprofile_name.69,@object
	.section	.rodata.str1.1,"aMS",@progbits,1
.Lprofile_name.69:
	.asciz	"__impl_MaterializedSequence_Coll_filter"
	.size	.Lprofile_name.69, 40

	.type	.Lprofile_name.70,@object
.Lprofile_name.70:
	.asciz	"__impl_MaterializedSequence_Coll_prepend"
	.size	.Lprofile_name.70, 41

	.type	.Lprofile_name.71,@object
.Lprofile_name.71:
	.asciz	"__impl_MaterializedSequence_Coll_null_x3f"
	.size	.Lprofile_name.71, 42

	.type	.Lprofile_name.72,@object
.Lprofile_name.72:
	.asciz	"__impl_MaterializedSequence_Coll_length"
	.size	.Lprofile_name.72, 40

	.type	.Lprofile_name.73,@object
.Lprofile_name.73:
	.asciz	"__impl_MaterializedSequence_Coll_reverse"
	.size	.Lprofile_name.73, 41

	.type	.Lprofile_name.74,@object
.Lprofile_name.74:
	.asciz	"__impl_MaterializedSequence_Coll_at"
	.size	.Lprofile_name.74, 36

	.type	.Lprofile_name.75,@object
.Lprofile_name.75:
	.asciz	"__impl_MaterializedSequence_Coll_nth"
	.size	.Lprofile_name.75, 37

	.type	.Lprofile_name.76,@object
.Lprofile_name.76:
	.asciz	"__impl_MaterializedSequence_Coll_take"
	.size	.Lprofile_name.76, 38

	.type	.Lprofile_name.77,@object
.Lprofile_name.77:
	.asciz	"__impl_MaterializedSequence_Coll_drop"
	.size	.Lprofile_name.77, 38

	.type	.Lprofile_name.78,@object
.Lprofile_name.78:
	.asciz	"__impl_MaterializedSequence_Coll_takeWhile"
	.size	.Lprofile_name.78, 43

	.type	.Lprofile_name.79,@object
.Lprofile_name.79:
	.asciz	"__impl_MaterializedSequence_Coll_dropWhile"
	.size	.Lprofile_name.79, 43

	.type	.Lprofile_name.80,@object
.Lprofile_name.80:
	.asciz	"__impl_MaterializedSequence_Coll_any_x3f"
	.size	.Lprofile_name.80, 41

	.type	.Lprofile_name.81,@object
.Lprofile_name.81:
	.asciz	"__impl_MaterializedSequence_Coll_all_x3f"
	.size	.Lprofile_name.81, 41

	.type	.Lprofile_name.82,@object
.Lprofile_name.82:
	.asciz	"__impl_MaterializedSequence_Coll_zip"
	.size	.Lprofile_name.82, 37

	.type	.Lprofile_name.83,@object
.Lprofile_name.83:
	.asciz	"__impl_MaterializedSequence_Coll_zipWith"
	.size	.Lprofile_name.83, 41

	.type	.Lprofile_name.84,@object
.Lprofile_name.84:
	.asciz	"__impl_MaterializedSequence_Coll_snoc"
	.size	.Lprofile_name.84, 38

	.type	__dict_MaterializedSequence_Coll,@object
	.bss
	.globl	__dict_MaterializedSequence_Coll
	.p2align	4, 0x0
__dict_MaterializedSequence_Coll:
	.zero	128
	.size	__dict_MaterializedSequence_Coll, 128

	.globl	__alias_69732d656d7074793f
	.type	__alias_69732d656d7074793f,@function
__alias_69732d656d7074793f = "Sequence__is-empty?"
	.section	".note.GNU-stack","",@progbits
