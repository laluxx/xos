	.att_syntax
	.file	"Data.Eq"
	.text
	.globl	__init_Data_Eq
	.prefalign	4, .Lfunc_end0, nop
	.type	__init_Data_Eq,@function
__init_Data_Eq:
	.cfi_startproc
	subq	$72, %rsp
	.cfi_def_cfa_offset 80
	testb	$1, __init_Data_Eq_guard(%rip)
	jne	.LBB0_2
	movb	$1, __init_Data_Eq_guard(%rip)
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
	movq	__dict_Eq_Int@GOTPCREL(%rip), %rax
	movq	__impl_Eq_Int_eq_x3f@GOTPCREL(%rip), %rcx
	movq	%rcx, (%rax)
	movq	__dict_Eq_Int@GOTPCREL(%rip), %rax
	movq	__impl_Eq_Int_not_x2deq_x3f@GOTPCREL(%rip), %rcx
	movq	%rcx, 8(%rax)
	movq	__dict_Eq_Bool@GOTPCREL(%rip), %rax
	movq	__impl_Eq_Bool_eq_x3f@GOTPCREL(%rip), %rcx
	movq	%rcx, (%rax)
	movq	__dict_Eq_Bool@GOTPCREL(%rip), %rax
	movq	__impl_Eq_Bool_not_x2deq_x3f@GOTPCREL(%rip), %rcx
	movq	%rcx, 8(%rax)
	movq	__dict_Eq_Char@GOTPCREL(%rip), %rax
	movq	__impl_Eq_Char_eq_x3f@GOTPCREL(%rip), %rcx
	movq	%rcx, (%rax)
	movq	__dict_Eq_Char@GOTPCREL(%rip), %rax
	movq	__impl_Eq_Char_not_x2deq_x3f@GOTPCREL(%rip), %rcx
	movq	%rcx, 8(%rax)
	movq	__dict_Eq_String@GOTPCREL(%rip), %rax
	movq	__impl_Eq_String_eq_x3f@GOTPCREL(%rip), %rcx
	movq	%rcx, (%rax)
	movq	__dict_Eq_String@GOTPCREL(%rip), %rax
	movq	__impl_Eq_String_not_x2deq_x3f@GOTPCREL(%rip), %rcx
	movq	%rcx, 8(%rax)
	movq	__dict_Eq_Float@GOTPCREL(%rip), %rax
	movq	__impl_Eq_Float_eq_x3f@GOTPCREL(%rip), %rcx
	movq	%rcx, (%rax)
	movq	__dict_Eq_Float@GOTPCREL(%rip), %rax
	movq	__impl_Eq_Float_not_x2deq_x3f@GOTPCREL(%rip), %rcx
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
	.size	__init_Data_Eq, .Lfunc_end0-__init_Data_Eq
	.cfi_endproc

	.globl	__impl_Eq_Int_eq_x3f
	.prefalign	4, .Lfunc_end1, nop
	.type	__impl_Eq_Int_eq_x3f,@function
__impl_Eq_Int_eq_x3f:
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
	cmpq	(%rcx), %rax
	sete	%al
	movb	%al, -17(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB1_4
	callq	rt_profile_call_exit@PLT
.LBB1_4:
	movb	-17(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end1:
	.size	__impl_Eq_Int_eq_x3f, .Lfunc_end1-__impl_Eq_Int_eq_x3f
	.cfi_endproc

	.globl	__impl_Eq_Int_not_x2deq_x3f
	.prefalign	4, .Lfunc_end2, nop
	.type	__impl_Eq_Int_not_x2deq_x3f,@function
__impl_Eq_Int_not_x2deq_x3f:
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
	je	.LBB2_2
	leaq	.Lprofile_name.9(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB2_2:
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
	callq	__impl_Eq_Int_eq_x3f@PLT
	movzbl	%al, %edi
	callq	"Data_Bool__not?"@PLT
	movb	%al, -17(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB2_4
	callq	rt_profile_call_exit@PLT
.LBB2_4:
	movb	-17(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end2:
	.size	__impl_Eq_Int_not_x2deq_x3f, .Lfunc_end2-__impl_Eq_Int_not_x2deq_x3f
	.cfi_endproc

	.globl	__impl_Eq_Bool_eq_x3f
	.prefalign	4, .Lfunc_end3, nop
	.type	__impl_Eq_Bool_eq_x3f,@function
__impl_Eq_Bool_eq_x3f:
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
	je	.LBB3_2
	leaq	.Lprofile_name.10(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB3_2:
	callq	__monad_live_checkpoint@PLT
	movb	-1(%rbp), %cl
	movb	-2(%rbp), %dl
	movq	%rsp, %rax
	movq	%rax, %rsi
	addq	$-16, %rsi
	movq	%rsi, %rsp
	andb	$1, %cl
	movb	%cl, -16(%rax)
	movq	%rsp, %rcx
	movq	%rcx, %rsi
	addq	$-16, %rsi
	movq	%rsi, %rsp
	andb	$1, %dl
	movb	%dl, -16(%rcx)
	movb	-16(%rax), %al
	movb	-16(%rcx), %cl
	xorb	%cl, %al
	xorb	$1, %al
	movb	%al, -3(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB3_4
	callq	rt_profile_call_exit@PLT
.LBB3_4:
	movb	-3(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end3:
	.size	__impl_Eq_Bool_eq_x3f, .Lfunc_end3-__impl_Eq_Bool_eq_x3f
	.cfi_endproc

	.globl	__impl_Eq_Bool_not_x2deq_x3f
	.prefalign	4, .Lfunc_end4, nop
	.type	__impl_Eq_Bool_not_x2deq_x3f,@function
__impl_Eq_Bool_not_x2deq_x3f:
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
	leaq	.Lprofile_name.11(%rip), %rdi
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
	callq	__impl_Eq_Bool_eq_x3f@PLT
	movzbl	%al, %edi
	callq	"Data_Bool__not?"@PLT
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
	.size	__impl_Eq_Bool_not_x2deq_x3f, .Lfunc_end4-__impl_Eq_Bool_not_x2deq_x3f
	.cfi_endproc

	.globl	__impl_Eq_Char_eq_x3f
	.prefalign	4, .Lfunc_end5, nop
	.type	__impl_Eq_Char_eq_x3f,@function
__impl_Eq_Char_eq_x3f:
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
	je	.LBB5_2
	leaq	.Lprofile_name.12(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB5_2:
	callq	__monad_live_checkpoint@PLT
	movb	-1(%rbp), %sil
	movb	-2(%rbp), %dl
	movq	%rsp, %rcx
	movq	%rcx, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movb	%sil, -16(%rcx)
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, %rsp
	movb	%dl, (%rcx)
	movb	(%rax), %al
	cmpb	(%rcx), %al
	sete	%al
	movb	%al, -3(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB5_4
	callq	rt_profile_call_exit@PLT
.LBB5_4:
	movb	-3(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end5:
	.size	__impl_Eq_Char_eq_x3f, .Lfunc_end5-__impl_Eq_Char_eq_x3f
	.cfi_endproc

	.globl	__impl_Eq_Char_not_x2deq_x3f
	.prefalign	4, .Lfunc_end6, nop
	.type	__impl_Eq_Char_not_x2deq_x3f,@function
__impl_Eq_Char_not_x2deq_x3f:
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
	je	.LBB6_2
	leaq	.Lprofile_name.13(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB6_2:
	callq	__monad_live_checkpoint@PLT
	movb	-1(%rbp), %sil
	movb	-2(%rbp), %dl
	movq	%rsp, %rax
	movq	%rax, %rcx
	addq	$-16, %rcx
	movq	%rcx, %rsp
	movb	%sil, -16(%rax)
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movb	%dl, (%rax)
	movb	(%rcx), %cl
	movzbl	%cl, %edi
	movzbl	(%rax), %esi
	callq	__impl_Eq_Char_eq_x3f@PLT
	movzbl	%al, %edi
	callq	"Data_Bool__not?"@PLT
	movb	%al, -3(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB6_4
	callq	rt_profile_call_exit@PLT
.LBB6_4:
	movb	-3(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end6:
	.size	__impl_Eq_Char_not_x2deq_x3f, .Lfunc_end6-__impl_Eq_Char_not_x2deq_x3f
	.cfi_endproc

	.globl	__impl_Eq_String_eq_x3f
	.prefalign	4, .Lfunc_end7, nop
	.type	__impl_Eq_String_eq_x3f,@function
__impl_Eq_String_eq_x3f:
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
	callq	strcmp@PLT
	cmpl	$0, %eax
	sete	%al
	movb	%al, -17(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB7_4
	callq	rt_profile_call_exit@PLT
.LBB7_4:
	movb	-17(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end7:
	.size	__impl_Eq_String_eq_x3f, .Lfunc_end7-__impl_Eq_String_eq_x3f
	.cfi_endproc

	.globl	__impl_Eq_String_not_x2deq_x3f
	.prefalign	4, .Lfunc_end8, nop
	.type	__impl_Eq_String_not_x2deq_x3f,@function
__impl_Eq_String_not_x2deq_x3f:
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
	callq	__impl_Eq_String_eq_x3f@PLT
	movzbl	%al, %edi
	callq	"Data_Bool__not?"@PLT
	movb	%al, -17(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB8_4
	callq	rt_profile_call_exit@PLT
.LBB8_4:
	movb	-17(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end8:
	.size	__impl_Eq_String_not_x2deq_x3f, .Lfunc_end8-__impl_Eq_String_not_x2deq_x3f
	.cfi_endproc

	.globl	__impl_Eq_Float_eq_x3f
	.prefalign	4, .Lfunc_end9, nop
	.type	__impl_Eq_Float_eq_x3f,@function
__impl_Eq_Float_eq_x3f:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$32, %rsp
	movsd	%xmm0, -16(%rbp)
	movsd	%xmm1, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB9_2
	leaq	.Lprofile_name.16(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB9_2:
	callq	__monad_live_checkpoint@PLT
	movsd	-16(%rbp), %xmm1
	movsd	-8(%rbp), %xmm0
	movq	%rsp, %rcx
	movq	%rcx, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movsd	%xmm1, -16(%rcx)
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -32(%rbp)
	movq	%rcx, %rsp
	movsd	%xmm0, (%rcx)
	movsd	(%rax), %xmm0
	ucomisd	(%rcx), %xmm0
	sete	%cl
	setnp	%dl
	andb	%dl, %cl
	movb	%cl, -18(%rbp)
	movsd	(%rax), %xmm0
	ucomisd	(%rax), %xmm0
	sete	%al
	setnp	%cl
	andb	%cl, %al
	movzbl	%al, %edi
	callq	"Data_Bool__not?"@PLT
	movb	%al, %cl
	movq	-32(%rbp), %rax
	movb	%cl, -19(%rbp)
	movsd	(%rax), %xmm0
	ucomisd	(%rax), %xmm0
	sete	%al
	setnp	%cl
	andb	%cl, %al
	movzbl	%al, %edi
	callq	"Data_Bool__not?"@PLT
	movb	-19(%rbp), %cl
	movzbl	%cl, %edi
	movzbl	%al, %esi
	callq	"Data_Bool__and?"@PLT
	movb	-18(%rbp), %cl
	movzbl	%cl, %edi
	movzbl	%al, %esi
	callq	"Data_Bool__or?"@PLT
	movb	%al, -17(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB9_4
	callq	rt_profile_call_exit@PLT
.LBB9_4:
	movb	-17(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end9:
	.size	__impl_Eq_Float_eq_x3f, .Lfunc_end9-__impl_Eq_Float_eq_x3f
	.cfi_endproc

	.globl	__impl_Eq_Float_not_x2deq_x3f
	.prefalign	4, .Lfunc_end10, nop
	.type	__impl_Eq_Float_not_x2deq_x3f,@function
__impl_Eq_Float_not_x2deq_x3f:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$32, %rsp
	movsd	%xmm0, -16(%rbp)
	movsd	%xmm1, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB10_2
	leaq	.Lprofile_name.17(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB10_2:
	callq	__monad_live_checkpoint@PLT
	movsd	-16(%rbp), %xmm1
	movsd	-8(%rbp), %xmm0
	movq	%rsp, %rax
	movq	%rax, %rcx
	addq	$-16, %rcx
	movq	%rcx, %rsp
	movsd	%xmm1, -16(%rax)
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movsd	%xmm0, (%rax)
	movsd	(%rcx), %xmm0
	movsd	(%rax), %xmm1
	callq	__impl_Eq_Float_eq_x3f@PLT
	movzbl	%al, %edi
	callq	"Data_Bool__not?"@PLT
	movb	%al, -17(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB10_4
	callq	rt_profile_call_exit@PLT
.LBB10_4:
	movb	-17(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end10:
	.size	__impl_Eq_Float_not_x2deq_x3f, .Lfunc_end10-__impl_Eq_Float_not_x2deq_x3f
	.cfi_endproc

	.type	__init_Data_Eq_guard,@object
	.local	__init_Data_Eq_guard
	.comm	__init_Data_Eq_guard,1,1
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
	.asciz	"__impl_Eq_Int_eq_x3f"
	.size	.Lprofile_name, 21

	.type	.Lprofile_name.9,@object
.Lprofile_name.9:
	.asciz	"__impl_Eq_Int_not_x2deq_x3f"
	.size	.Lprofile_name.9, 28

	.type	__dict_Eq_Int,@object
	.bss
	.globl	__dict_Eq_Int
	.p2align	3, 0x0
__dict_Eq_Int:
	.zero	16
	.size	__dict_Eq_Int, 16

	.type	.Lprofile_name.10,@object
	.section	.rodata.str1.1,"aMS",@progbits,1
.Lprofile_name.10:
	.asciz	"__impl_Eq_Bool_eq_x3f"
	.size	.Lprofile_name.10, 22

	.type	.Lprofile_name.11,@object
.Lprofile_name.11:
	.asciz	"__impl_Eq_Bool_not_x2deq_x3f"
	.size	.Lprofile_name.11, 29

	.type	__dict_Eq_Bool,@object
	.bss
	.globl	__dict_Eq_Bool
	.p2align	3, 0x0
__dict_Eq_Bool:
	.zero	16
	.size	__dict_Eq_Bool, 16

	.type	.Lprofile_name.12,@object
	.section	.rodata.str1.1,"aMS",@progbits,1
.Lprofile_name.12:
	.asciz	"__impl_Eq_Char_eq_x3f"
	.size	.Lprofile_name.12, 22

	.type	.Lprofile_name.13,@object
.Lprofile_name.13:
	.asciz	"__impl_Eq_Char_not_x2deq_x3f"
	.size	.Lprofile_name.13, 29

	.type	__dict_Eq_Char,@object
	.bss
	.globl	__dict_Eq_Char
	.p2align	3, 0x0
__dict_Eq_Char:
	.zero	16
	.size	__dict_Eq_Char, 16

	.type	.Lprofile_name.14,@object
	.section	.rodata.str1.1,"aMS",@progbits,1
.Lprofile_name.14:
	.asciz	"__impl_Eq_String_eq_x3f"
	.size	.Lprofile_name.14, 24

	.type	.Lprofile_name.15,@object
.Lprofile_name.15:
	.asciz	"__impl_Eq_String_not_x2deq_x3f"
	.size	.Lprofile_name.15, 31

	.type	__dict_Eq_String,@object
	.bss
	.globl	__dict_Eq_String
	.p2align	3, 0x0
__dict_Eq_String:
	.zero	16
	.size	__dict_Eq_String, 16

	.type	.Lprofile_name.16,@object
	.section	.rodata.str1.1,"aMS",@progbits,1
.Lprofile_name.16:
	.asciz	"__impl_Eq_Float_eq_x3f"
	.size	.Lprofile_name.16, 23

	.type	.Lprofile_name.17,@object
.Lprofile_name.17:
	.asciz	"__impl_Eq_Float_not_x2deq_x3f"
	.size	.Lprofile_name.17, 30

	.type	__dict_Eq_Float,@object
	.bss
	.globl	__dict_Eq_Float
	.p2align	3, 0x0
__dict_Eq_Float:
	.zero	16
	.size	__dict_Eq_Float, 16

	.section	".note.GNU-stack","",@progbits
