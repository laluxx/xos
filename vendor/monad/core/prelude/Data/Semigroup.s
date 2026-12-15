	.att_syntax
	.file	"Data.Semigroup"
	.text
	.globl	__init_Data_Semigroup
	.prefalign	4, .Lfunc_end0, nop
	.type	__init_Data_Semigroup,@function
__init_Data_Semigroup:
	.cfi_startproc
	subq	$72, %rsp
	.cfi_def_cfa_offset 80
	testb	$1, __init_Data_Semigroup_guard(%rip)
	jne	.LBB0_2
	movb	$1, __init_Data_Semigroup_guard(%rip)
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
	movq	__dict_Semigroup_Int@GOTPCREL(%rip), %rax
	movq	__impl_Semigroup_Int_append@GOTPCREL(%rip), %rcx
	movq	%rcx, (%rax)
	movq	__dict_Semigroup_Int@GOTPCREL(%rip), %rax
	movq	__impl_Semigroup_Int_sconcat1@GOTPCREL(%rip), %rcx
	movq	%rcx, 8(%rax)
	movq	__dict_Semigroup_Int@GOTPCREL(%rip), %rax
	movq	__impl_Semigroup_Int_sconcat@GOTPCREL(%rip), %rcx
	movq	%rcx, 16(%rax)
	movq	__dict_Semigroup_Bool@GOTPCREL(%rip), %rax
	movq	__impl_Semigroup_Bool_append@GOTPCREL(%rip), %rcx
	movq	%rcx, (%rax)
	movq	__dict_Semigroup_Bool@GOTPCREL(%rip), %rax
	movq	__impl_Semigroup_Bool_sconcat1@GOTPCREL(%rip), %rcx
	movq	%rcx, 8(%rax)
	movq	__dict_Semigroup_Bool@GOTPCREL(%rip), %rax
	movq	__impl_Semigroup_Bool_sconcat@GOTPCREL(%rip), %rcx
	movq	%rcx, 16(%rax)
	movq	__dict_Semigroup_String@GOTPCREL(%rip), %rax
	movq	__impl_Semigroup_String_append@GOTPCREL(%rip), %rcx
	movq	%rcx, (%rax)
	movq	__dict_Semigroup_String@GOTPCREL(%rip), %rax
	movq	__impl_Semigroup_String_sconcat1@GOTPCREL(%rip), %rcx
	movq	%rcx, 8(%rax)
	movq	__dict_Semigroup_String@GOTPCREL(%rip), %rax
	movq	__impl_Semigroup_String_sconcat@GOTPCREL(%rip), %rcx
	movq	%rcx, 16(%rax)
	movq	__dict_Monoid_Bool@GOTPCREL(%rip), %rax
	movq	__impl_Monoid_Bool_mempty@GOTPCREL(%rip), %rcx
	movq	%rcx, (%rax)
	movq	__dict_Monoid_Bool@GOTPCREL(%rip), %rax
	movq	__impl_Monoid_Bool_mappend@GOTPCREL(%rip), %rcx
	movq	%rcx, 8(%rax)
	movq	__dict_Monoid_Bool@GOTPCREL(%rip), %rax
	movq	__impl_Monoid_Bool_mconcat@GOTPCREL(%rip), %rcx
	movq	%rcx, 16(%rax)
	movq	__dict_Monoid_String@GOTPCREL(%rip), %rax
	movq	__impl_Monoid_String_mempty@GOTPCREL(%rip), %rcx
	movq	%rcx, (%rax)
	movq	__dict_Monoid_String@GOTPCREL(%rip), %rax
	movq	__impl_Monoid_String_mappend@GOTPCREL(%rip), %rcx
	movq	%rcx, 8(%rax)
	movq	__dict_Monoid_String@GOTPCREL(%rip), %rax
	movq	__impl_Monoid_String_mconcat@GOTPCREL(%rip), %rcx
	movq	%rcx, 16(%rax)
	movq	__dict_Semigroup_Coll@GOTPCREL(%rip), %rax
	movq	__impl_Semigroup_Coll_append@GOTPCREL(%rip), %rcx
	movq	%rcx, (%rax)
	movq	__dict_Semigroup_Coll@GOTPCREL(%rip), %rax
	movq	__impl_Semigroup_Coll_sconcat1@GOTPCREL(%rip), %rcx
	movq	%rcx, 8(%rax)
	movq	__dict_Semigroup_Coll@GOTPCREL(%rip), %rax
	movq	__impl_Semigroup_Coll_sconcat@GOTPCREL(%rip), %rcx
	movq	%rcx, 16(%rax)
	movq	__dict_Monoid_Coll@GOTPCREL(%rip), %rax
	movq	__impl_Monoid_Coll_mempty@GOTPCREL(%rip), %rcx
	movq	%rcx, (%rax)
	movq	__dict_Monoid_Coll@GOTPCREL(%rip), %rax
	movq	__impl_Monoid_Coll_mappend@GOTPCREL(%rip), %rcx
	movq	%rcx, 8(%rax)
	movq	__dict_Monoid_Coll@GOTPCREL(%rip), %rax
	movq	__impl_Monoid_Coll_mconcat@GOTPCREL(%rip), %rcx
	movq	%rcx, 16(%rax)
	addq	$72, %rsp
	.cfi_def_cfa_offset 8
	retq
.LBB0_2:
	.cfi_def_cfa_offset 80
	addq	$72, %rsp
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end0:
	.size	__init_Data_Semigroup, .Lfunc_end0-__init_Data_Semigroup
	.cfi_endproc

	.globl	__impl_Semigroup_Int_append
	.prefalign	4, .Lfunc_end1, nop
	.type	__impl_Semigroup_Int_append,@function
__impl_Semigroup_Int_append:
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
	addq	(%rcx), %rax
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
	.size	__impl_Semigroup_Int_append, .Lfunc_end1-__impl_Semigroup_Int_append
	.cfi_endproc

	.globl	__impl_Semigroup_Int_sconcat1
	.prefalign	4, .Lfunc_end2, nop
	.type	__impl_Semigroup_Int_sconcat1,@function
__impl_Semigroup_Int_sconcat1:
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
	je	.LBB2_4
	movq	-32(%rbp), %rax
	movq	(%rax), %rax
	movq	%rax, -40(%rbp)
	jmp	.LBB2_5
.LBB2_4:
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_coll_is_empty@PLT
	cmpl	$0, %eax
	jne	.LBB2_6
	jmp	.LBB2_7
.LBB2_5:
	movq	-40(%rbp), %rax
	movq	%rax, -48(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB2_12
	jmp	.LBB2_13
.LBB2_6:
	xorl	%eax, %eax
	movb	%al, -49(%rbp)
	jmp	.LBB2_8
.LBB2_7:
	movb	$1, %al
	movb	%al, -49(%rbp)
	jmp	.LBB2_8
.LBB2_8:
	movb	-49(%rbp), %al
	testb	$1, %al
	jne	.LBB2_9
	jmp	.LBB2_10
.LBB2_9:
	movq	-24(%rbp), %rax
	movq	-32(%rbp), %rcx
	movq	(%rcx), %rcx
	movq	%rcx, -72(%rbp)
	movq	(%rax), %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	callq	rt_list_car@PLT
	movq	%rax, %rdi
	callq	rt_unbox_int@PLT
	movq	%rax, %rcx
	movq	-24(%rbp), %rax
	movq	%rcx, -80(%rbp)
	movq	(%rax), %rdi
	movl	$1, %esi
	callq	rt_coll_drop@PLT
	movq	-80(%rbp), %rdi
	movq	%rax, %rsi
	callq	__impl_Semigroup_Int_sconcat1@PLT
	movq	-72(%rbp), %rdi
	movq	%rax, %rsi
	callq	__impl_Semigroup_Int_append@PLT
	movq	%rax, -64(%rbp)
	jmp	.LBB2_11
.LBB2_10:
	leaq	.Lerr_file(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB2_11:
	movq	-64(%rbp), %rax
	movq	%rax, -40(%rbp)
	jmp	.LBB2_5
.LBB2_12:
	callq	rt_profile_call_exit@PLT
.LBB2_13:
	movq	-48(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end2:
	.size	__impl_Semigroup_Int_sconcat1, .Lfunc_end2-__impl_Semigroup_Int_sconcat1
	.cfi_endproc

	.globl	__impl_Semigroup_Int_sconcat
	.prefalign	4, .Lfunc_end3, nop
	.type	__impl_Semigroup_Int_sconcat,@function
__impl_Semigroup_Int_sconcat:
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
	je	.LBB3_2
	leaq	.Lprofile_name.10(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB3_2:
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
	je	.LBB3_4
	leaq	.Lerror_source(%rip), %rdi
	movl	$41, %esi
	movl	$284, %edx
	leaq	.L__monad_str_lit(%rip), %rcx
	callq	__monad_runtime_error@PLT
.LBB3_4:
	movq	-16(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_coll_is_empty@PLT
	cmpl	$0, %eax
	jne	.LBB3_6
	jmp	.LBB3_7
.LBB3_5:
	movq	-32(%rbp), %rdi
	callq	rt_unbox_int@PLT
	movq	%rax, -24(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB3_12
	jmp	.LBB3_13
.LBB3_6:
	xorl	%eax, %eax
	movb	%al, -33(%rbp)
	jmp	.LBB3_8
.LBB3_7:
	movb	$1, %al
	movb	%al, -33(%rbp)
	jmp	.LBB3_8
.LBB3_8:
	movb	-33(%rbp), %al
	testb	$1, %al
	jne	.LBB3_9
	jmp	.LBB3_10
.LBB3_9:
	movq	-16(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	callq	rt_list_car@PLT
	movq	%rax, %rdi
	callq	rt_unbox_int@PLT
	movq	%rax, %rcx
	movq	-16(%rbp), %rax
	movq	%rcx, -56(%rbp)
	movq	(%rax), %rdi
	movl	$1, %esi
	callq	rt_coll_drop@PLT
	movq	-56(%rbp), %rdi
	movq	%rax, %rsi
	callq	__impl_Semigroup_Int_sconcat1@PLT
	movq	%rax, -48(%rbp)
	jmp	.LBB3_11
.LBB3_10:
	leaq	.Lerr_file.12(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.11(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB3_11:
	movq	-48(%rbp), %rdi
	callq	rt_value_int@PLT
	movq	%rax, -32(%rbp)
	jmp	.LBB3_5
.LBB3_12:
	callq	rt_profile_call_exit@PLT
.LBB3_13:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end3:
	.size	__impl_Semigroup_Int_sconcat, .Lfunc_end3-__impl_Semigroup_Int_sconcat
	.cfi_endproc

	.globl	__impl_Semigroup_Bool_append
	.prefalign	4, .Lfunc_end4, nop
	.type	__impl_Semigroup_Bool_append,@function
__impl_Semigroup_Bool_append:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$16, %rsp
	movb	%sil, %al
	movb	%al, -2(%rbp)
	movb	%dil, %al
	movb	%al, -1(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB4_2
	leaq	.Lprofile_name.13(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB4_2:
	callq	__monad_live_checkpoint@PLT
	movb	-1(%rbp), %sil
	movb	-2(%rbp), %dl
	movq	%rsp, %rax
	movq	%rax, %rcx
	addq	$-16, %rcx
	movq	%rcx, %rsp
	andb	$1, %sil
	movb	%sil, -16(%rax)
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	andb	$1, %dl
	movb	%dl, (%rax)
	movb	(%rcx), %cl
	movb	(%rax), %al
	movzbl	%cl, %edi
	movzbl	%al, %esi
	callq	"Data_Bool__and?"@PLT
	movb	%al, -3(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB4_4
	callq	rt_profile_call_exit@PLT
.LBB4_4:
	movb	-3(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end4:
	.size	__impl_Semigroup_Bool_append, .Lfunc_end4-__impl_Semigroup_Bool_append
	.cfi_endproc

	.globl	__impl_Semigroup_Bool_sconcat1
	.prefalign	4, .Lfunc_end5, nop
	.type	__impl_Semigroup_Bool_sconcat1,@function
__impl_Semigroup_Bool_sconcat1:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$80, %rsp
	movq	%rsi, -16(%rbp)
	movb	%dil, %al
	movb	%al, -1(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB5_2
	leaq	.Lprofile_name.14(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB5_2:
	callq	__monad_live_checkpoint@PLT
	movb	-1(%rbp), %dl
	movq	-16(%rbp), %rcx
	movq	%rsp, %rax
	movq	%rax, %rsi
	addq	$-16, %rsi
	movq	%rsi, -32(%rbp)
	movq	%rsi, %rsp
	andb	$1, %dl
	movb	%dl, -16(%rax)
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, -24(%rbp)
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	movq	(%rax), %rdi
	callq	rt_coll_is_empty@PLT
	cmpl	$0, %eax
	je	.LBB5_4
	movq	-32(%rbp), %rax
	movb	(%rax), %al
	andb	$1, %al
	movzbl	%al, %edi
	callq	rt_value_bool@PLT
	movq	%rax, -40(%rbp)
	jmp	.LBB5_5
.LBB5_4:
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_coll_is_empty@PLT
	cmpl	$0, %eax
	jne	.LBB5_6
	jmp	.LBB5_7
.LBB5_5:
	movq	-40(%rbp), %rdi
	callq	rt_unbox_int@PLT
	movb	%al, -41(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB5_12
	jmp	.LBB5_13
.LBB5_6:
	xorl	%eax, %eax
	movb	%al, -42(%rbp)
	jmp	.LBB5_8
.LBB5_7:
	movb	$1, %al
	movb	%al, -42(%rbp)
	jmp	.LBB5_8
.LBB5_8:
	movb	-42(%rbp), %al
	testb	$1, %al
	jne	.LBB5_9
	jmp	.LBB5_10
.LBB5_9:
	movq	-24(%rbp), %rax
	movq	-32(%rbp), %rcx
	movb	(%rcx), %cl
	movb	%cl, -57(%rbp)
	movq	(%rax), %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	callq	rt_list_car@PLT
	movq	%rax, %rdi
	callq	rt_unbox_int@PLT
	movq	%rax, %rcx
	movq	-24(%rbp), %rax
	movq	%rcx, -72(%rbp)
	movq	(%rax), %rdi
	movl	$1, %esi
	callq	rt_coll_drop@PLT
	movq	-72(%rbp), %rdi
	movq	%rax, %rsi
	andq	$1, %rdi
	callq	__impl_Semigroup_Bool_sconcat1@PLT
	movb	-57(%rbp), %cl
	movzbl	%cl, %edi
	movzbl	%al, %esi
	callq	__impl_Semigroup_Bool_append@PLT
	andb	$1, %al
	movzbl	%al, %edi
	callq	rt_value_bool@PLT
	movq	%rax, -56(%rbp)
	jmp	.LBB5_11
.LBB5_10:
	leaq	.Lerr_file.16(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.15(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB5_11:
	movq	-56(%rbp), %rax
	movq	%rax, -40(%rbp)
	jmp	.LBB5_5
.LBB5_12:
	callq	rt_profile_call_exit@PLT
.LBB5_13:
	movb	-41(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end5:
	.size	__impl_Semigroup_Bool_sconcat1, .Lfunc_end5-__impl_Semigroup_Bool_sconcat1
	.cfi_endproc

	.globl	__impl_Semigroup_Bool_sconcat
	.prefalign	4, .Lfunc_end6, nop
	.type	__impl_Semigroup_Bool_sconcat,@function
__impl_Semigroup_Bool_sconcat:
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
	leaq	.Lprofile_name.17(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB6_2:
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
	je	.LBB6_4
	leaq	.Lerror_source.19(%rip), %rdi
	movl	$41, %esi
	movl	$284, %edx
	leaq	.L__monad_str_lit.18(%rip), %rcx
	callq	__monad_runtime_error@PLT
.LBB6_4:
	movq	-16(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_coll_is_empty@PLT
	cmpl	$0, %eax
	jne	.LBB6_6
	jmp	.LBB6_7
.LBB6_5:
	movq	-32(%rbp), %rdi
	callq	rt_unbox_int@PLT
	movb	%al, -17(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB6_12
	jmp	.LBB6_13
.LBB6_6:
	xorl	%eax, %eax
	movb	%al, -33(%rbp)
	jmp	.LBB6_8
.LBB6_7:
	movb	$1, %al
	movb	%al, -33(%rbp)
	jmp	.LBB6_8
.LBB6_8:
	movb	-33(%rbp), %al
	testb	$1, %al
	jne	.LBB6_9
	jmp	.LBB6_10
.LBB6_9:
	movq	-16(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	callq	rt_list_car@PLT
	movq	%rax, %rdi
	callq	rt_unbox_int@PLT
	movq	%rax, %rcx
	movq	-16(%rbp), %rax
	movq	%rcx, -48(%rbp)
	movq	(%rax), %rdi
	movl	$1, %esi
	callq	rt_coll_drop@PLT
	movq	-48(%rbp), %rdi
	movq	%rax, %rsi
	andq	$1, %rdi
	callq	__impl_Semigroup_Bool_sconcat1@PLT
	andb	$1, %al
	movzbl	%al, %edi
	callq	rt_value_bool@PLT
	movq	%rax, -32(%rbp)
	jmp	.LBB6_11
.LBB6_10:
	leaq	.Lerr_file.21(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.20(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB6_11:
	jmp	.LBB6_5
.LBB6_12:
	callq	rt_profile_call_exit@PLT
.LBB6_13:
	movb	-17(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end6:
	.size	__impl_Semigroup_Bool_sconcat, .Lfunc_end6-__impl_Semigroup_Bool_sconcat
	.cfi_endproc

	.globl	__impl_Semigroup_String_append
	.prefalign	4, .Lfunc_end7, nop
	.type	__impl_Semigroup_String_append,@function
__impl_Semigroup_String_append:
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
	je	.LBB7_2
	leaq	.Lprofile_name.22(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB7_2:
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
	movq	(%rcx), %rcx
	movq	%rcx, -40(%rbp)
	movq	(%rax), %rdi
	callq	rt_value_string@PLT
	movq	-40(%rbp), %rdi
	movq	%rax, -32(%rbp)
	callq	rt_value_string@PLT
	movq	-32(%rbp), %rsi
	movq	%rax, %rdi
	callq	rt_coll_concat@PLT
	movq	%rax, %rdi
	callq	rt_unbox_string@PLT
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
	.size	__impl_Semigroup_String_append, .Lfunc_end7-__impl_Semigroup_String_append
	.cfi_endproc

	.globl	__impl_Semigroup_String_sconcat1
	.prefalign	4, .Lfunc_end8, nop
	.type	__impl_Semigroup_String_sconcat1,@function
__impl_Semigroup_String_sconcat1:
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
	je	.LBB8_2
	leaq	.Lprofile_name.23(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB8_2:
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
	je	.LBB8_4
	movq	-32(%rbp), %rax
	movq	(%rax), %rax
	movq	%rax, -40(%rbp)
	jmp	.LBB8_5
.LBB8_4:
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_coll_is_empty@PLT
	cmpl	$0, %eax
	jne	.LBB8_6
	jmp	.LBB8_7
.LBB8_5:
	movq	-40(%rbp), %rax
	movq	%rax, -48(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB8_12
	jmp	.LBB8_13
.LBB8_6:
	xorl	%eax, %eax
	movb	%al, -49(%rbp)
	jmp	.LBB8_8
.LBB8_7:
	movb	$1, %al
	movb	%al, -49(%rbp)
	jmp	.LBB8_8
.LBB8_8:
	movb	-49(%rbp), %al
	testb	$1, %al
	jne	.LBB8_9
	jmp	.LBB8_10
.LBB8_9:
	movq	-24(%rbp), %rax
	movq	-32(%rbp), %rcx
	movq	(%rcx), %rcx
	movq	%rcx, -72(%rbp)
	movq	(%rax), %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	callq	rt_list_car@PLT
	movq	%rax, %rdi
	callq	rt_unbox_string@PLT
	movq	%rax, %rcx
	movq	-24(%rbp), %rax
	movq	%rcx, -80(%rbp)
	movq	(%rax), %rdi
	movl	$1, %esi
	callq	rt_coll_drop@PLT
	movq	-80(%rbp), %rdi
	movq	%rax, %rsi
	callq	__impl_Semigroup_String_sconcat1@PLT
	movq	-72(%rbp), %rdi
	movq	%rax, %rsi
	callq	__impl_Semigroup_String_append@PLT
	movq	%rax, -64(%rbp)
	jmp	.LBB8_11
.LBB8_10:
	leaq	.Lerr_file.25(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.24(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB8_11:
	movq	-64(%rbp), %rax
	movq	%rax, -40(%rbp)
	jmp	.LBB8_5
.LBB8_12:
	callq	rt_profile_call_exit@PLT
.LBB8_13:
	movq	-48(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end8:
	.size	__impl_Semigroup_String_sconcat1, .Lfunc_end8-__impl_Semigroup_String_sconcat1
	.cfi_endproc

	.globl	__impl_Semigroup_String_sconcat
	.prefalign	4, .Lfunc_end9, nop
	.type	__impl_Semigroup_String_sconcat,@function
__impl_Semigroup_String_sconcat:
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
	je	.LBB9_2
	leaq	.Lprofile_name.26(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB9_2:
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
	je	.LBB9_4
	leaq	.Lerror_source.28(%rip), %rdi
	movl	$41, %esi
	movl	$284, %edx
	leaq	.L__monad_str_lit.27(%rip), %rcx
	callq	__monad_runtime_error@PLT
.LBB9_4:
	movq	-16(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_coll_is_empty@PLT
	cmpl	$0, %eax
	jne	.LBB9_6
	jmp	.LBB9_7
.LBB9_5:
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB9_12
	jmp	.LBB9_13
.LBB9_6:
	xorl	%eax, %eax
	movb	%al, -17(%rbp)
	jmp	.LBB9_8
.LBB9_7:
	movb	$1, %al
	movb	%al, -17(%rbp)
	jmp	.LBB9_8
.LBB9_8:
	movb	-17(%rbp), %al
	testb	$1, %al
	jne	.LBB9_9
	jmp	.LBB9_10
.LBB9_9:
	movq	-16(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	callq	rt_list_car@PLT
	movq	%rax, %rdi
	callq	rt_unbox_string@PLT
	movq	%rax, %rcx
	movq	-16(%rbp), %rax
	movq	%rcx, -40(%rbp)
	movq	(%rax), %rdi
	movl	$1, %esi
	callq	rt_coll_drop@PLT
	movq	-40(%rbp), %rdi
	movq	%rax, %rsi
	callq	__impl_Semigroup_String_sconcat1@PLT
	movq	%rax, -32(%rbp)
	jmp	.LBB9_11
.LBB9_10:
	leaq	.Lerr_file.30(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.29(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB9_11:
	jmp	.LBB9_5
.LBB9_12:
	callq	rt_profile_call_exit@PLT
.LBB9_13:
	movq	-32(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end9:
	.size	__impl_Semigroup_String_sconcat, .Lfunc_end9-__impl_Semigroup_String_sconcat
	.cfi_endproc

	.globl	__impl_Monoid_Bool_mempty
	.prefalign	4, .Lfunc_end10, nop
	.type	__impl_Monoid_Bool_mempty,@function
__impl_Monoid_Bool_mempty:
	.cfi_startproc
	pushq	%rax
	.cfi_def_cfa_offset 16
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB10_2
	leaq	.Lprofile_name.31(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB10_2:
	callq	__monad_live_checkpoint@PLT
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB10_4
	callq	rt_profile_call_exit@PLT
.LBB10_4:
	movb	$1, %al
	popq	%rcx
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end10:
	.size	__impl_Monoid_Bool_mempty, .Lfunc_end10-__impl_Monoid_Bool_mempty
	.cfi_endproc

	.globl	__impl_Monoid_Bool_mappend
	.prefalign	4, .Lfunc_end11, nop
	.type	__impl_Monoid_Bool_mappend,@function
__impl_Monoid_Bool_mappend:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$16, %rsp
	movb	%sil, %al
	movb	%al, -2(%rbp)
	movb	%dil, %al
	movb	%al, -1(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB11_2
	leaq	.Lprofile_name.32(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB11_2:
	callq	__monad_live_checkpoint@PLT
	movb	-1(%rbp), %sil
	movb	-2(%rbp), %dl
	movq	%rsp, %rax
	movq	%rax, %rcx
	addq	$-16, %rcx
	movq	%rcx, %rsp
	andb	$1, %sil
	movb	%sil, -16(%rax)
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	andb	$1, %dl
	movb	%dl, (%rax)
	movb	(%rcx), %cl
	movb	(%rax), %al
	movzbl	%cl, %edi
	movzbl	%al, %esi
	callq	__impl_Semigroup_Bool_append@PLT
	movb	%al, -3(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB11_4
	callq	rt_profile_call_exit@PLT
.LBB11_4:
	movb	-3(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end11:
	.size	__impl_Monoid_Bool_mappend, .Lfunc_end11-__impl_Monoid_Bool_mappend
	.cfi_endproc

	.globl	__impl_Monoid_Bool_mconcat
	.prefalign	4, .Lfunc_end12, nop
	.type	__impl_Monoid_Bool_mconcat,@function
__impl_Monoid_Bool_mconcat:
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
	leaq	.Lprofile_name.33(%rip), %rdi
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
	callq	__impl_Monoid_Bool_mempty@PLT
	andb	$1, %al
	movzbl	%al, %edi
	callq	rt_value_bool@PLT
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
	movq	-24(%rbp), %rdi
	callq	rt_unbox_int@PLT
	movb	%al, -25(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB12_12
	jmp	.LBB12_13
.LBB12_6:
	xorl	%eax, %eax
	movb	%al, -26(%rbp)
	jmp	.LBB12_8
.LBB12_7:
	movb	$1, %al
	movb	%al, -26(%rbp)
	jmp	.LBB12_8
.LBB12_8:
	movb	-26(%rbp), %al
	testb	$1, %al
	jne	.LBB12_9
	jmp	.LBB12_10
.LBB12_9:
	movq	-16(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	callq	rt_list_car@PLT
	movq	%rax, %rdi
	callq	rt_unbox_int@PLT
	movq	%rax, %rcx
	movq	-16(%rbp), %rax
	movb	%cl, -41(%rbp)
	movq	(%rax), %rdi
	movl	$1, %esi
	callq	rt_coll_drop@PLT
	movq	%rax, %rdi
	callq	__impl_Monoid_Bool_mconcat@PLT
	movb	-41(%rbp), %cl
	movzbl	%cl, %edi
	movzbl	%al, %esi
	callq	__impl_Monoid_Bool_mappend@PLT
	andb	$1, %al
	movzbl	%al, %edi
	callq	rt_value_bool@PLT
	movq	%rax, -40(%rbp)
	jmp	.LBB12_11
.LBB12_10:
	leaq	.Lerr_file.35(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.34(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB12_11:
	movq	-40(%rbp), %rax
	movq	%rax, -24(%rbp)
	jmp	.LBB12_5
.LBB12_12:
	callq	rt_profile_call_exit@PLT
.LBB12_13:
	movb	-25(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end12:
	.size	__impl_Monoid_Bool_mconcat, .Lfunc_end12-__impl_Monoid_Bool_mconcat
	.cfi_endproc

	.globl	__impl_Monoid_String_mempty
	.prefalign	4, .Lfunc_end13, nop
	.type	__impl_Monoid_String_mempty,@function
__impl_Monoid_String_mempty:
	.cfi_startproc
	pushq	%rax
	.cfi_def_cfa_offset 16
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB13_2
	leaq	.Lprofile_name.36(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB13_2:
	callq	__monad_live_checkpoint@PLT
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB13_4
	callq	rt_profile_call_exit@PLT
.LBB13_4:
	leaq	.L__monad_str_lit.37(%rip), %rax
	popq	%rcx
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end13:
	.size	__impl_Monoid_String_mempty, .Lfunc_end13-__impl_Monoid_String_mempty
	.cfi_endproc

	.globl	__impl_Monoid_String_mappend
	.prefalign	4, .Lfunc_end14, nop
	.type	__impl_Monoid_String_mappend,@function
__impl_Monoid_String_mappend:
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
	leaq	.Lprofile_name.38(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB14_2:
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
	callq	__impl_Semigroup_String_append@PLT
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
	.size	__impl_Monoid_String_mappend, .Lfunc_end14-__impl_Monoid_String_mappend
	.cfi_endproc

	.globl	__impl_Monoid_String_mconcat
	.prefalign	4, .Lfunc_end15, nop
	.type	__impl_Monoid_String_mconcat,@function
__impl_Monoid_String_mconcat:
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
	je	.LBB15_2
	leaq	.Lprofile_name.39(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB15_2:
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
	je	.LBB15_4
	callq	__impl_Monoid_Bool_mempty@PLT
	andb	$1, %al
	movzbl	%al, %edi
	callq	rt_value_bool@PLT
	movq	%rax, -24(%rbp)
	jmp	.LBB15_5
.LBB15_4:
	movq	-16(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_coll_is_empty@PLT
	cmpl	$0, %eax
	jne	.LBB15_6
	jmp	.LBB15_7
.LBB15_5:
	movq	-24(%rbp), %rax
	movq	%rax, -32(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB15_12
	jmp	.LBB15_13
.LBB15_6:
	xorl	%eax, %eax
	movb	%al, -33(%rbp)
	jmp	.LBB15_8
.LBB15_7:
	movb	$1, %al
	movb	%al, -33(%rbp)
	jmp	.LBB15_8
.LBB15_8:
	movb	-33(%rbp), %al
	testb	$1, %al
	jne	.LBB15_9
	jmp	.LBB15_10
.LBB15_9:
	movq	-16(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	callq	rt_list_car@PLT
	movq	%rax, %rdi
	callq	rt_unbox_string@PLT
	movq	%rax, %rcx
	movq	-16(%rbp), %rax
	movq	%rcx, -56(%rbp)
	movq	(%rax), %rdi
	movl	$1, %esi
	callq	rt_coll_drop@PLT
	movq	%rax, %rdi
	callq	__impl_Monoid_String_mconcat@PLT
	movq	-56(%rbp), %rdi
	movq	%rax, %rsi
	callq	__impl_Monoid_String_mappend@PLT
	movq	%rax, -48(%rbp)
	jmp	.LBB15_11
.LBB15_10:
	leaq	.Lerr_file.41(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.40(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB15_11:
	movq	-48(%rbp), %rax
	movq	%rax, -24(%rbp)
	jmp	.LBB15_5
.LBB15_12:
	callq	rt_profile_call_exit@PLT
.LBB15_13:
	movq	-32(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end15:
	.size	__impl_Monoid_String_mconcat, .Lfunc_end15-__impl_Monoid_String_mconcat
	.cfi_endproc

	.globl	__impl_Semigroup_Coll_append
	.prefalign	4, .Lfunc_end16, nop
	.type	__impl_Semigroup_Coll_append,@function
__impl_Semigroup_Coll_append:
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
	je	.LBB16_2
	leaq	.Lprofile_name.42(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB16_2:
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
	callq	rt_coll_concat@PLT
	movq	%rax, -24(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB16_4
	callq	rt_profile_call_exit@PLT
.LBB16_4:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end16:
	.size	__impl_Semigroup_Coll_append, .Lfunc_end16-__impl_Semigroup_Coll_append
	.cfi_endproc

	.globl	__impl_Semigroup_Coll_sconcat1
	.prefalign	4, .Lfunc_end17, nop
	.type	__impl_Semigroup_Coll_sconcat1,@function
__impl_Semigroup_Coll_sconcat1:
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
	je	.LBB17_2
	leaq	.Lprofile_name.43(%rip), %rdi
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
	movq	-32(%rbp), %rax
	movq	(%rax), %rax
	movq	%rax, -40(%rbp)
	jmp	.LBB17_5
.LBB17_4:
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_coll_is_empty@PLT
	cmpl	$0, %eax
	jne	.LBB17_6
	jmp	.LBB17_7
.LBB17_5:
	movq	-40(%rbp), %rax
	movq	%rax, -48(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB17_12
	jmp	.LBB17_13
.LBB17_6:
	xorl	%eax, %eax
	movb	%al, -49(%rbp)
	jmp	.LBB17_8
.LBB17_7:
	movb	$1, %al
	movb	%al, -49(%rbp)
	jmp	.LBB17_8
.LBB17_8:
	movb	-49(%rbp), %al
	testb	$1, %al
	jne	.LBB17_9
	jmp	.LBB17_10
.LBB17_9:
	movq	-24(%rbp), %rax
	movq	-32(%rbp), %rcx
	movq	(%rcx), %rcx
	movq	%rcx, -72(%rbp)
	movq	(%rax), %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	callq	rt_list_car@PLT
	movq	%rax, %rdi
	callq	rt_unbox_opaque@PLT
	movq	%rax, %rcx
	movq	-24(%rbp), %rax
	movq	%rcx, -80(%rbp)
	movq	(%rax), %rdi
	movl	$1, %esi
	callq	rt_coll_drop@PLT
	movq	-80(%rbp), %rdi
	movq	%rax, %rsi
	callq	__impl_Semigroup_Coll_sconcat1@PLT
	movq	-72(%rbp), %rdi
	movq	%rax, %rsi
	callq	__impl_Semigroup_Coll_append@PLT
	movq	%rax, -64(%rbp)
	jmp	.LBB17_11
.LBB17_10:
	leaq	.Lerr_file.45(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.44(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB17_11:
	movq	-64(%rbp), %rax
	movq	%rax, -40(%rbp)
	jmp	.LBB17_5
.LBB17_12:
	callq	rt_profile_call_exit@PLT
.LBB17_13:
	movq	-48(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end17:
	.size	__impl_Semigroup_Coll_sconcat1, .Lfunc_end17-__impl_Semigroup_Coll_sconcat1
	.cfi_endproc

	.globl	__impl_Semigroup_Coll_sconcat
	.prefalign	4, .Lfunc_end18, nop
	.type	__impl_Semigroup_Coll_sconcat,@function
__impl_Semigroup_Coll_sconcat:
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
	je	.LBB18_2
	leaq	.Lprofile_name.46(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB18_2:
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
	je	.LBB18_4
	leaq	.Lerror_source.48(%rip), %rdi
	movl	$41, %esi
	movl	$284, %edx
	leaq	.L__monad_str_lit.47(%rip), %rcx
	callq	__monad_runtime_error@PLT
.LBB18_4:
	movq	-16(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_coll_is_empty@PLT
	cmpl	$0, %eax
	jne	.LBB18_6
	jmp	.LBB18_7
.LBB18_5:
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB18_12
	jmp	.LBB18_13
.LBB18_6:
	xorl	%eax, %eax
	movb	%al, -17(%rbp)
	jmp	.LBB18_8
.LBB18_7:
	movb	$1, %al
	movb	%al, -17(%rbp)
	jmp	.LBB18_8
.LBB18_8:
	movb	-17(%rbp), %al
	testb	$1, %al
	jne	.LBB18_9
	jmp	.LBB18_10
.LBB18_9:
	movq	-16(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	callq	rt_list_car@PLT
	movq	%rax, %rdi
	callq	rt_unbox_opaque@PLT
	movq	%rax, %rcx
	movq	-16(%rbp), %rax
	movq	%rcx, -40(%rbp)
	movq	(%rax), %rdi
	movl	$1, %esi
	callq	rt_coll_drop@PLT
	movq	-40(%rbp), %rdi
	movq	%rax, %rsi
	callq	__impl_Semigroup_Coll_sconcat1@PLT
	movq	%rax, -32(%rbp)
	jmp	.LBB18_11
.LBB18_10:
	leaq	.Lerr_file.50(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.49(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB18_11:
	jmp	.LBB18_5
.LBB18_12:
	callq	rt_profile_call_exit@PLT
.LBB18_13:
	movq	-32(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end18:
	.size	__impl_Semigroup_Coll_sconcat, .Lfunc_end18-__impl_Semigroup_Coll_sconcat
	.cfi_endproc

	.globl	__impl_Monoid_Coll_mempty
	.prefalign	4, .Lfunc_end19, nop
	.type	__impl_Monoid_Coll_mempty,@function
__impl_Monoid_Coll_mempty:
	.cfi_startproc
	pushq	%rax
	.cfi_def_cfa_offset 16
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB19_2
	leaq	.Lprofile_name.51(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB19_2:
	callq	__monad_live_checkpoint@PLT
	callq	rt_list_new@PLT
	movq	%rax, %rdi
	callq	rt_value_list@PLT
	movq	%rax, (%rsp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB19_4
	callq	rt_profile_call_exit@PLT
.LBB19_4:
	movq	(%rsp), %rax
	popq	%rcx
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end19:
	.size	__impl_Monoid_Coll_mempty, .Lfunc_end19-__impl_Monoid_Coll_mempty
	.cfi_endproc

	.globl	__impl_Monoid_Coll_mappend
	.prefalign	4, .Lfunc_end20, nop
	.type	__impl_Monoid_Coll_mappend,@function
__impl_Monoid_Coll_mappend:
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
	leaq	.Lprofile_name.52(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB20_2:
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
	je	.LBB20_4
	callq	rt_profile_call_exit@PLT
.LBB20_4:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end20:
	.size	__impl_Monoid_Coll_mappend, .Lfunc_end20-__impl_Monoid_Coll_mappend
	.cfi_endproc

	.globl	__impl_Monoid_Coll_mconcat
	.prefalign	4, .Lfunc_end21, nop
	.type	__impl_Monoid_Coll_mconcat,@function
__impl_Monoid_Coll_mconcat:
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
	je	.LBB21_2
	leaq	.Lprofile_name.53(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB21_2:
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
	je	.LBB21_4
	callq	__impl_Monoid_String_mempty@PLT
	movq	%rax, -24(%rbp)
	jmp	.LBB21_5
.LBB21_4:
	movq	-16(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_coll_is_empty@PLT
	cmpl	$0, %eax
	jne	.LBB21_6
	jmp	.LBB21_7
.LBB21_5:
	movq	-24(%rbp), %rax
	movq	%rax, -32(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB21_12
	jmp	.LBB21_13
.LBB21_6:
	xorl	%eax, %eax
	movb	%al, -33(%rbp)
	jmp	.LBB21_8
.LBB21_7:
	movb	$1, %al
	movb	%al, -33(%rbp)
	jmp	.LBB21_8
.LBB21_8:
	movb	-33(%rbp), %al
	testb	$1, %al
	jne	.LBB21_9
	jmp	.LBB21_10
.LBB21_9:
	movq	-16(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	callq	rt_list_car@PLT
	movq	%rax, %rdi
	callq	rt_unbox_opaque@PLT
	movq	%rax, %rcx
	movq	-16(%rbp), %rax
	movq	%rcx, -56(%rbp)
	movq	(%rax), %rdi
	movl	$1, %esi
	callq	rt_coll_drop@PLT
	movq	%rax, %rdi
	callq	__impl_Monoid_Coll_mconcat@PLT
	movq	-56(%rbp), %rdi
	movq	%rax, %rsi
	callq	__impl_Monoid_Coll_mappend@PLT
	movq	%rax, -48(%rbp)
	jmp	.LBB21_11
.LBB21_10:
	leaq	.Lerr_file.55(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.54(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB21_11:
	movq	-48(%rbp), %rax
	movq	%rax, -24(%rbp)
	jmp	.LBB21_5
.LBB21_12:
	callq	rt_profile_call_exit@PLT
.LBB21_13:
	movq	-32(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end21:
	.size	__impl_Monoid_Coll_mconcat, .Lfunc_end21-__impl_Monoid_Coll_mconcat
	.cfi_endproc

	.type	__init_Data_Semigroup_guard,@object
	.local	__init_Data_Semigroup_guard
	.comm	__init_Data_Semigroup_guard,1,1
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
	.asciz	"__impl_Semigroup_Int_append"
	.size	.Lprofile_name, 28

	.type	.Lprofile_name.9,@object
.Lprofile_name.9:
	.asciz	"__impl_Semigroup_Int_sconcat1"
	.size	.Lprofile_name.9, 30

	.type	.Lerr_msg,@object
.Lerr_msg:
	.asciz	"called undefined function '__impl_Semigroup_Int_sconcat1'"
	.size	.Lerr_msg, 58

	.type	.Lerr_file,@object
.Lerr_file:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Semigroup.mon"
	.size	.Lerr_file, 62

	.type	.Lprofile_name.10,@object
.Lprofile_name.10:
	.asciz	"__impl_Semigroup_Int_sconcat"
	.size	.Lprofile_name.10, 29

	.type	.L__monad_str_lit,@object
.L__monad_str_lit:
	.asciz	"Semigroup.sconcat: empty sequence; use sconcat1 when non-emptiness is structural"
	.size	.L__monad_str_lit, 81

	.type	.Lerror_source,@object
.Lerror_source:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Semigroup.mon"
	.size	.Lerror_source, 62

	.type	.Lerr_msg.11,@object
.Lerr_msg.11:
	.asciz	"called undefined function '__impl_Semigroup_Int_sconcat'"
	.size	.Lerr_msg.11, 57

	.type	.Lerr_file.12,@object
.Lerr_file.12:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Semigroup.mon"
	.size	.Lerr_file.12, 62

	.type	__dict_Semigroup_Int,@object
	.bss
	.globl	__dict_Semigroup_Int
	.p2align	4, 0x0
__dict_Semigroup_Int:
	.zero	24
	.size	__dict_Semigroup_Int, 24

	.type	.Lprofile_name.13,@object
	.section	.rodata.str1.1,"aMS",@progbits,1
.Lprofile_name.13:
	.asciz	"__impl_Semigroup_Bool_append"
	.size	.Lprofile_name.13, 29

	.type	.Lprofile_name.14,@object
.Lprofile_name.14:
	.asciz	"__impl_Semigroup_Bool_sconcat1"
	.size	.Lprofile_name.14, 31

	.type	.Lerr_msg.15,@object
.Lerr_msg.15:
	.asciz	"called undefined function '__impl_Semigroup_Bool_sconcat1'"
	.size	.Lerr_msg.15, 59

	.type	.Lerr_file.16,@object
.Lerr_file.16:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Semigroup.mon"
	.size	.Lerr_file.16, 62

	.type	.Lprofile_name.17,@object
.Lprofile_name.17:
	.asciz	"__impl_Semigroup_Bool_sconcat"
	.size	.Lprofile_name.17, 30

	.type	.L__monad_str_lit.18,@object
.L__monad_str_lit.18:
	.asciz	"Semigroup.sconcat: empty sequence; use sconcat1 when non-emptiness is structural"
	.size	.L__monad_str_lit.18, 81

	.type	.Lerror_source.19,@object
.Lerror_source.19:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Semigroup.mon"
	.size	.Lerror_source.19, 62

	.type	.Lerr_msg.20,@object
.Lerr_msg.20:
	.asciz	"called undefined function '__impl_Semigroup_Bool_sconcat'"
	.size	.Lerr_msg.20, 58

	.type	.Lerr_file.21,@object
.Lerr_file.21:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Semigroup.mon"
	.size	.Lerr_file.21, 62

	.type	__dict_Semigroup_Bool,@object
	.bss
	.globl	__dict_Semigroup_Bool
	.p2align	4, 0x0
__dict_Semigroup_Bool:
	.zero	24
	.size	__dict_Semigroup_Bool, 24

	.type	.Lprofile_name.22,@object
	.section	.rodata.str1.1,"aMS",@progbits,1
.Lprofile_name.22:
	.asciz	"__impl_Semigroup_String_append"
	.size	.Lprofile_name.22, 31

	.type	.Lprofile_name.23,@object
.Lprofile_name.23:
	.asciz	"__impl_Semigroup_String_sconcat1"
	.size	.Lprofile_name.23, 33

	.type	.Lerr_msg.24,@object
.Lerr_msg.24:
	.asciz	"called undefined function '__impl_Semigroup_String_sconcat1'"
	.size	.Lerr_msg.24, 61

	.type	.Lerr_file.25,@object
.Lerr_file.25:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Semigroup.mon"
	.size	.Lerr_file.25, 62

	.type	.Lprofile_name.26,@object
.Lprofile_name.26:
	.asciz	"__impl_Semigroup_String_sconcat"
	.size	.Lprofile_name.26, 32

	.type	.L__monad_str_lit.27,@object
.L__monad_str_lit.27:
	.asciz	"Semigroup.sconcat: empty sequence; use sconcat1 when non-emptiness is structural"
	.size	.L__monad_str_lit.27, 81

	.type	.Lerror_source.28,@object
.Lerror_source.28:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Semigroup.mon"
	.size	.Lerror_source.28, 62

	.type	.Lerr_msg.29,@object
.Lerr_msg.29:
	.asciz	"called undefined function '__impl_Semigroup_String_sconcat'"
	.size	.Lerr_msg.29, 60

	.type	.Lerr_file.30,@object
.Lerr_file.30:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Semigroup.mon"
	.size	.Lerr_file.30, 62

	.type	__dict_Semigroup_String,@object
	.bss
	.globl	__dict_Semigroup_String
	.p2align	4, 0x0
__dict_Semigroup_String:
	.zero	24
	.size	__dict_Semigroup_String, 24

	.type	.Lprofile_name.31,@object
	.section	.rodata.str1.1,"aMS",@progbits,1
.Lprofile_name.31:
	.asciz	"__impl_Monoid_Bool_mempty"
	.size	.Lprofile_name.31, 26

	.type	.Lprofile_name.32,@object
.Lprofile_name.32:
	.asciz	"__impl_Monoid_Bool_mappend"
	.size	.Lprofile_name.32, 27

	.type	.Lprofile_name.33,@object
.Lprofile_name.33:
	.asciz	"__impl_Monoid_Bool_mconcat"
	.size	.Lprofile_name.33, 27

	.type	.Lerr_msg.34,@object
.Lerr_msg.34:
	.asciz	"called undefined function '__impl_Monoid_Bool_mconcat'"
	.size	.Lerr_msg.34, 55

	.type	.Lerr_file.35,@object
.Lerr_file.35:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Semigroup.mon"
	.size	.Lerr_file.35, 62

	.type	__dict_Monoid_Bool,@object
	.bss
	.globl	__dict_Monoid_Bool
	.p2align	4, 0x0
__dict_Monoid_Bool:
	.zero	24
	.size	__dict_Monoid_Bool, 24

	.type	.Lprofile_name.36,@object
	.section	.rodata.str1.1,"aMS",@progbits,1
.Lprofile_name.36:
	.asciz	"__impl_Monoid_String_mempty"
	.size	.Lprofile_name.36, 28

	.type	.L__monad_str_lit.37,@object
.L__monad_str_lit.37:
	.zero	1
	.size	.L__monad_str_lit.37, 1

	.type	.Lprofile_name.38,@object
.Lprofile_name.38:
	.asciz	"__impl_Monoid_String_mappend"
	.size	.Lprofile_name.38, 29

	.type	.Lprofile_name.39,@object
.Lprofile_name.39:
	.asciz	"__impl_Monoid_String_mconcat"
	.size	.Lprofile_name.39, 29

	.type	.Lerr_msg.40,@object
.Lerr_msg.40:
	.asciz	"called undefined function '__impl_Monoid_String_mconcat'"
	.size	.Lerr_msg.40, 57

	.type	.Lerr_file.41,@object
.Lerr_file.41:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Semigroup.mon"
	.size	.Lerr_file.41, 62

	.type	__dict_Monoid_String,@object
	.bss
	.globl	__dict_Monoid_String
	.p2align	4, 0x0
__dict_Monoid_String:
	.zero	24
	.size	__dict_Monoid_String, 24

	.type	.Lprofile_name.42,@object
	.section	.rodata.str1.1,"aMS",@progbits,1
.Lprofile_name.42:
	.asciz	"__impl_Semigroup_Coll_append"
	.size	.Lprofile_name.42, 29

	.type	.Lprofile_name.43,@object
.Lprofile_name.43:
	.asciz	"__impl_Semigroup_Coll_sconcat1"
	.size	.Lprofile_name.43, 31

	.type	.Lerr_msg.44,@object
.Lerr_msg.44:
	.asciz	"called undefined function '__impl_Semigroup_Coll_sconcat1'"
	.size	.Lerr_msg.44, 59

	.type	.Lerr_file.45,@object
.Lerr_file.45:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Semigroup.mon"
	.size	.Lerr_file.45, 62

	.type	.Lprofile_name.46,@object
.Lprofile_name.46:
	.asciz	"__impl_Semigroup_Coll_sconcat"
	.size	.Lprofile_name.46, 30

	.type	.L__monad_str_lit.47,@object
.L__monad_str_lit.47:
	.asciz	"Semigroup.sconcat: empty sequence; use sconcat1 when non-emptiness is structural"
	.size	.L__monad_str_lit.47, 81

	.type	.Lerror_source.48,@object
.Lerror_source.48:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Semigroup.mon"
	.size	.Lerror_source.48, 62

	.type	.Lerr_msg.49,@object
.Lerr_msg.49:
	.asciz	"called undefined function '__impl_Semigroup_Coll_sconcat'"
	.size	.Lerr_msg.49, 58

	.type	.Lerr_file.50,@object
.Lerr_file.50:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Semigroup.mon"
	.size	.Lerr_file.50, 62

	.type	__dict_Semigroup_Coll,@object
	.bss
	.globl	__dict_Semigroup_Coll
	.p2align	4, 0x0
__dict_Semigroup_Coll:
	.zero	24
	.size	__dict_Semigroup_Coll, 24

	.type	.Lprofile_name.51,@object
	.section	.rodata.str1.1,"aMS",@progbits,1
.Lprofile_name.51:
	.asciz	"__impl_Monoid_Coll_mempty"
	.size	.Lprofile_name.51, 26

	.type	.Lprofile_name.52,@object
.Lprofile_name.52:
	.asciz	"__impl_Monoid_Coll_mappend"
	.size	.Lprofile_name.52, 27

	.type	.Lprofile_name.53,@object
.Lprofile_name.53:
	.asciz	"__impl_Monoid_Coll_mconcat"
	.size	.Lprofile_name.53, 27

	.type	.Lerr_msg.54,@object
.Lerr_msg.54:
	.asciz	"called undefined function '__impl_Monoid_Coll_mconcat'"
	.size	.Lerr_msg.54, 55

	.type	.Lerr_file.55,@object
.Lerr_file.55:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Semigroup.mon"
	.size	.Lerr_file.55, 62

	.type	__dict_Monoid_Coll,@object
	.bss
	.globl	__dict_Monoid_Coll
	.p2align	4, 0x0
__dict_Monoid_Coll:
	.zero	24
	.size	__dict_Monoid_Coll, 24

	.section	".note.GNU-stack","",@progbits
