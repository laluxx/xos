	.att_syntax
	.file	"Data.Foldable"
	.text
	.globl	__init_Data_Foldable
	.prefalign	4, .Lfunc_end0, nop
	.type	__init_Data_Foldable,@function
__init_Data_Foldable:
	.cfi_startproc
	subq	$72, %rsp
	.cfi_def_cfa_offset 80
	testb	$1, __init_Data_Foldable_guard(%rip)
	jne	.LBB0_2
	movb	$1, __init_Data_Foldable_guard(%rip)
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
	callq	__init_Data_Semigroup@PLT
	movq	__dict_Foldable_Coll@GOTPCREL(%rip), %rax
	movq	__impl_Foldable_Coll_foldr@GOTPCREL(%rip), %rcx
	movq	%rcx, (%rax)
	movq	__dict_Foldable_Coll@GOTPCREL(%rip), %rax
	movq	__impl_Foldable_Coll_foldl@GOTPCREL(%rip), %rcx
	movq	%rcx, 8(%rax)
	movq	__dict_Foldable_Coll@GOTPCREL(%rip), %rax
	movq	__impl_Foldable_Coll_foldMap@GOTPCREL(%rip), %rcx
	movq	%rcx, 16(%rax)
	movq	__dict_Foldable_Coll@GOTPCREL(%rip), %rax
	movq	__impl_Foldable_Coll_sumWith@GOTPCREL(%rip), %rcx
	movq	%rcx, 24(%rax)
	movq	__dict_Foldable_Coll@GOTPCREL(%rip), %rax
	movq	__impl_Foldable_Coll_productWith@GOTPCREL(%rip), %rcx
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
	.size	__init_Data_Foldable, .Lfunc_end0-__init_Data_Foldable
	.cfi_endproc

	.globl	"Data_Foldable__fold-list-left"
	.prefalign	4, .Lfunc_end1, nop
	.type	"Data_Foldable__fold-list-left",@function
"Data_Foldable__fold-list-left":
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
	movq	(%rax), %rdi
	callq	rt_coll_is_empty@PLT
	cmpl	$0, %eax
	je	.LBB1_4
	movq	-40(%rbp), %rax
	movq	(%rax), %rax
	movq	%rax, -56(%rbp)
	jmp	.LBB1_5
.LBB1_4:
	movq	-32(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_coll_is_empty@PLT
	cmpl	$0, %eax
	jne	.LBB1_6
	jmp	.LBB1_7
.LBB1_5:
	movq	-56(%rbp), %rax
	movq	%rax, -64(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB1_12
	jmp	.LBB1_13
.LBB1_6:
	xorl	%eax, %eax
	movb	%al, -65(%rbp)
	jmp	.LBB1_8
.LBB1_7:
	movb	$1, %al
	movb	%al, -65(%rbp)
	jmp	.LBB1_8
.LBB1_8:
	movb	-65(%rbp), %al
	testb	$1, %al
	jne	.LBB1_9
	jmp	.LBB1_10
.LBB1_9:
	movq	-32(%rbp), %rax
	movq	-40(%rbp), %rdx
	movq	-48(%rbp), %rcx
	movq	(%rcx), %rcx
	movq	%rcx, -112(%rbp)
	movq	%rcx, -96(%rbp)
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -104(%rbp)
	movq	%rcx, %rsp
	movq	(%rdx), %rdx
	movq	%rdx, (%rcx)
	movq	(%rax), %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	callq	rt_list_car@PLT
	movq	%rax, %rdi
	callq	rt_unbox_opaque@PLT
	movq	-112(%rbp), %rdi
	movq	-104(%rbp), %rdx
	movq	%rax, 8(%rdx)
	movl	$2, %esi
	callq	rt_closure_calln@PLT
	movq	%rax, %rcx
	movq	-32(%rbp), %rax
	movq	%rcx, -88(%rbp)
	movq	(%rax), %rdi
	movl	$1, %esi
	callq	rt_coll_drop@PLT
	movq	-96(%rbp), %rdi
	movq	-88(%rbp), %rsi
	movq	%rax, %rdx
	callq	"Data_Foldable__fold-list-left"@PLT
	movq	%rax, -80(%rbp)
	jmp	.LBB1_11
.LBB1_10:
	leaq	.Lerr_file(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB1_11:
	movq	-80(%rbp), %rax
	movq	%rax, -56(%rbp)
	jmp	.LBB1_5
.LBB1_12:
	callq	rt_profile_call_exit@PLT
.LBB1_13:
	movq	-64(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end1:
	.size	"Data_Foldable__fold-list-left", .Lfunc_end1-"Data_Foldable__fold-list-left"
	.cfi_endproc

	.prefalign	4, .Lfunc_end2, nop
	.type	"Data_Foldable__fold-list-right",@function
"Data_Foldable__fold-list-right":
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
	je	.LBB2_2
	leaq	.Lprofile_name.9(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB2_2:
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
	movq	(%rax), %rdi
	callq	rt_coll_is_empty@PLT
	cmpl	$0, %eax
	je	.LBB2_4
	movq	-40(%rbp), %rax
	movq	(%rax), %rax
	movq	%rax, -56(%rbp)
	jmp	.LBB2_5
.LBB2_4:
	movq	-32(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_coll_is_empty@PLT
	cmpl	$0, %eax
	jne	.LBB2_6
	jmp	.LBB2_7
.LBB2_5:
	movq	-56(%rbp), %rax
	movq	%rax, -64(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB2_12
	jmp	.LBB2_13
.LBB2_6:
	xorl	%eax, %eax
	movb	%al, -65(%rbp)
	jmp	.LBB2_8
.LBB2_7:
	movb	$1, %al
	movb	%al, -65(%rbp)
	jmp	.LBB2_8
.LBB2_8:
	movb	-65(%rbp), %al
	testb	$1, %al
	jne	.LBB2_9
	jmp	.LBB2_10
.LBB2_9:
	movq	-32(%rbp), %rax
	movq	-48(%rbp), %rcx
	movq	(%rcx), %rcx
	movq	%rcx, -96(%rbp)
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -88(%rbp)
	movq	%rcx, %rsp
	movq	(%rax), %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	callq	rt_list_car@PLT
	movq	%rax, %rdi
	callq	rt_unbox_opaque@PLT
	movq	-48(%rbp), %rdx
	movq	-40(%rbp), %rcx
	movq	-88(%rbp), %rsi
	movq	%rax, %rdi
	movq	-32(%rbp), %rax
	movq	%rdi, (%rsi)
	movq	(%rdx), %rdx
	movq	%rdx, -112(%rbp)
	movq	(%rcx), %rcx
	movq	%rcx, -104(%rbp)
	movq	(%rax), %rdi
	movl	$1, %esi
	callq	rt_coll_drop@PLT
	movq	-112(%rbp), %rdi
	movq	-104(%rbp), %rsi
	movq	%rax, %rdx
	callq	"Data_Foldable__fold-list-right"
	movq	-96(%rbp), %rdi
	movq	-88(%rbp), %rdx
	movq	%rax, 8(%rdx)
	movl	$2, %esi
	callq	rt_closure_calln@PLT
	movq	%rax, -80(%rbp)
	jmp	.LBB2_11
.LBB2_10:
	leaq	.Lerr_file.11(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.10(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB2_11:
	movq	-80(%rbp), %rax
	movq	%rax, -56(%rbp)
	jmp	.LBB2_5
.LBB2_12:
	callq	rt_profile_call_exit@PLT
.LBB2_13:
	movq	-64(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end2:
	.size	"Data_Foldable__fold-list-right", .Lfunc_end2-"Data_Foldable__fold-list-right"
	.cfi_endproc

	.globl	__impl_Foldable_Coll_foldr
	.prefalign	4, .Lfunc_end3, nop
	.type	__impl_Foldable_Coll_foldr,@function
__impl_Foldable_Coll_foldr:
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
	je	.LBB3_2
	leaq	.Lprofile_name.12(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB3_2:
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
	callq	"Data_Foldable__fold-list-right"
	movq	%rax, -32(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB3_4
	callq	rt_profile_call_exit@PLT
.LBB3_4:
	movq	-32(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end3:
	.size	__impl_Foldable_Coll_foldr, .Lfunc_end3-__impl_Foldable_Coll_foldr
	.cfi_endproc

	.globl	__impl_Foldable_Coll_foldl
	.prefalign	4, .Lfunc_end4, nop
	.type	__impl_Foldable_Coll_foldl,@function
__impl_Foldable_Coll_foldl:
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
	je	.LBB4_2
	leaq	.Lprofile_name.13(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB4_2:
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
	callq	"Data_Foldable__fold-list-left"@PLT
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
	.size	__impl_Foldable_Coll_foldl, .Lfunc_end4-__impl_Foldable_Coll_foldl
	.cfi_endproc

	.globl	__impl_Foldable_Coll_foldMap
	.prefalign	4, .Lfunc_end5, nop
	.type	__impl_Foldable_Coll_foldMap,@function
__impl_Foldable_Coll_foldMap:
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
	je	.LBB5_2
	leaq	.Lprofile_name.14(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB5_2:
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
	movq	%rdx, -48(%rbp)
	movq	%rdx, %rsp
	movq	$0, -16(%rcx)
	movq	%rsp, %rsi
	addq	$-16, %rsi
	movq	%rsi, %rsp
	movq	(%rax), %rax
	movq	%rax, (%rsi)
	leaq	__anon_val_0(%rip), %rdi
	movl	$1, %edx
	movl	$2, %ecx
	callq	rt_value_closure@PLT
	movq	%rax, %rcx
	movq	-48(%rbp), %rax
	movq	%rcx, -40(%rbp)
	movq	%rcx, (%rax)
	callq	__impl_Monoid_Coll_mempty@PLT
	movq	-40(%rbp), %rdi
	movq	%rax, %rsi
	movq	-32(%rbp), %rax
	movq	(%rax), %rdx
	callq	__impl_Foldable_Coll_foldr@PLT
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
	.size	__impl_Foldable_Coll_foldMap, .Lfunc_end5-__impl_Foldable_Coll_foldMap
	.cfi_endproc

	.prefalign	4, .Lfunc_end6, nop
	.type	__anon_val_0,@function
__anon_val_0:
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
	je	.LBB6_2
	leaq	.Lprofile_name.15(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB6_2:
	callq	__monad_live_checkpoint@PLT
	movq	-16(%rbp), %rsi
	leaq	__anon_val_0(%rip), %rdi
	movl	$1, %edx
	movl	$2, %ecx
	callq	rt_value_closure@PLT
	movq	-8(%rbp), %rdx
	movq	-16(%rbp), %rcx
	movq	%rax, %rsi
	movq	%rsp, %rax
	movq	%rax, %rdi
	addq	$-16, %rdi
	movq	%rdi, %rsp
	movq	%rsi, -16(%rax)
	movq	(%rdx), %rdi
	movq	%rsp, %rsi
	movq	%rsi, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rdi, -16(%rsi)
	movq	8(%rdx), %rsi
	movq	%rsp, %rdx
	movq	%rdx, %rdi
	addq	$-16, %rdi
	movq	%rdi, -32(%rbp)
	movq	%rdi, %rsp
	movq	%rsi, -16(%rdx)
	movq	(%rcx), %rdx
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
	movq	%rax, %rdi
	movq	-32(%rbp), %rax
	movq	(%rax), %rsi
	callq	__impl_Semigroup_Coll_append@PLT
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
	.size	__anon_val_0, .Lfunc_end6-__anon_val_0
	.cfi_endproc

	.globl	__impl_Foldable_Coll_sumWith
	.prefalign	4, .Lfunc_end7, nop
	.type	__impl_Foldable_Coll_sumWith,@function
__impl_Foldable_Coll_sumWith:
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
	je	.LBB7_2
	leaq	.Lprofile_name.16(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB7_2:
	callq	__monad_live_checkpoint@PLT
	movq	-24(%rbp), %rdx
	movq	-16(%rbp), %rdi
	movq	-8(%rbp), %rsi
	movq	%rsp, %rax
	movq	%rax, %rcx
	addq	$-16, %rcx
	movq	%rcx, %rsp
	movq	%rdx, -16(%rax)
	movq	%rsp, %rax
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movq	%rdi, -16(%rax)
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rsi, (%rax)
	movq	(%rdx), %rdi
	movq	(%rcx), %rsi
	movq	(%rax), %rdx
	callq	__impl_Foldable_Coll_foldl@PLT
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
	.size	__impl_Foldable_Coll_sumWith, .Lfunc_end7-__impl_Foldable_Coll_sumWith
	.cfi_endproc

	.globl	__impl_Foldable_Coll_productWith
	.prefalign	4, .Lfunc_end8, nop
	.type	__impl_Foldable_Coll_productWith,@function
__impl_Foldable_Coll_productWith:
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
	je	.LBB8_2
	leaq	.Lprofile_name.17(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB8_2:
	callq	__monad_live_checkpoint@PLT
	movq	-24(%rbp), %rdx
	movq	-16(%rbp), %rdi
	movq	-8(%rbp), %rsi
	movq	%rsp, %rax
	movq	%rax, %rcx
	addq	$-16, %rcx
	movq	%rcx, %rsp
	movq	%rdx, -16(%rax)
	movq	%rsp, %rax
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movq	%rdi, -16(%rax)
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rsi, (%rax)
	movq	(%rdx), %rdi
	movq	(%rcx), %rsi
	movq	(%rax), %rdx
	callq	__impl_Foldable_Coll_foldl@PLT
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
	.size	__impl_Foldable_Coll_productWith, .Lfunc_end8-__impl_Foldable_Coll_productWith
	.cfi_endproc

	.type	__init_Data_Foldable_guard,@object
	.local	__init_Data_Foldable_guard
	.comm	__init_Data_Foldable_guard,1,1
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
	.asciz	"Foldable.fold-list-left"
	.size	.Lprofile_name, 24

	.type	.Lerr_msg,@object
.Lerr_msg:
	.asciz	"called undefined function 'Foldable.fold-list-left'"
	.size	.Lerr_msg, 52

	.type	.Lerr_file,@object
.Lerr_file:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Foldable.mon"
	.size	.Lerr_file, 61

	.type	.Lprofile_name.9,@object
.Lprofile_name.9:
	.asciz	"Foldable.fold-list-right"
	.size	.Lprofile_name.9, 25

	.type	.Lerr_msg.10,@object
.Lerr_msg.10:
	.asciz	"called undefined function 'Foldable.fold-list-right'"
	.size	.Lerr_msg.10, 53

	.type	.Lerr_file.11,@object
.Lerr_file.11:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Foldable.mon"
	.size	.Lerr_file.11, 61

	.type	.Lprofile_name.12,@object
.Lprofile_name.12:
	.asciz	"__impl_Foldable_Coll_foldr"
	.size	.Lprofile_name.12, 27

	.type	.Lprofile_name.13,@object
.Lprofile_name.13:
	.asciz	"__impl_Foldable_Coll_foldl"
	.size	.Lprofile_name.13, 27

	.type	.Lprofile_name.14,@object
.Lprofile_name.14:
	.asciz	"__impl_Foldable_Coll_foldMap"
	.size	.Lprofile_name.14, 29

	.type	.Lprofile_name.15,@object
.Lprofile_name.15:
	.asciz	"__anon_val_0"
	.size	.Lprofile_name.15, 13

	.type	.Lprofile_name.16,@object
.Lprofile_name.16:
	.asciz	"__impl_Foldable_Coll_sumWith"
	.size	.Lprofile_name.16, 29

	.type	.Lprofile_name.17,@object
.Lprofile_name.17:
	.asciz	"__impl_Foldable_Coll_productWith"
	.size	.Lprofile_name.17, 33

	.type	__dict_Foldable_Coll,@object
	.bss
	.globl	__dict_Foldable_Coll
	.p2align	4, 0x0
__dict_Foldable_Coll:
	.zero	40
	.size	__dict_Foldable_Coll, 40

	.section	".note.GNU-stack","",@progbits
