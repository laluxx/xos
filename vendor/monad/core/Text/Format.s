	.att_syntax
	.file	"Text.Format"
	.text
	.globl	__init_Text_Format
	.prefalign	4, .Lfunc_end0, nop
	.type	__init_Text_Format,@function
__init_Text_Format:
	.cfi_startproc
	subq	$72, %rsp
	.cfi_def_cfa_offset 80
	testb	$1, __init_Text_Format_guard(%rip)
	jne	.LBB0_2
	movb	$1, __init_Text_Format_guard(%rip)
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
	callq	__init_Data_Semigroup@PLT
	callq	__init_Builtin_Nat@PLT
	callq	__init_Data_Nat@PLT
	addq	$72, %rsp
	.cfi_def_cfa_offset 8
	retq
.LBB0_2:
	.cfi_def_cfa_offset 80
	addq	$72, %rsp
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end0:
	.size	__init_Text_Format, .Lfunc_end0-__init_Text_Format
	.cfi_endproc

	.globl	"Text_Format__char->text"
	.prefalign	4, .Lfunc_end1, nop
	.type	"Text_Format__char->text",@function
"Text_Format__char->text":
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
	je	.LBB1_2
	leaq	.Lprofile_name(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB1_2:
	callq	__monad_live_checkpoint@PLT
	movb	-1(%rbp), %cl
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movb	%cl, (%rax)
	movzbl	(%rax), %eax
	movl	%eax, %edi
	callq	rt_char_string@PLT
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
	.size	"Text_Format__char->text", .Lfunc_end1-"Text_Format__char->text"
	.cfi_endproc

	.prefalign	4, .Lfunc_end2, nop
	.type	"int-digit-text",@function
"int-digit-text":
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
	movq	%rdx, %rsp
	movq	%rcx, -16(%rax)
	movq	-16(%rax), %rax
	movq	%rax, -16(%rbp)
	subq	$9, %rax
	ja	.LBB2_3
	movq	-16(%rbp), %rcx
	leaq	.LJTI2_0(%rip), %rax
	movslq	(%rax,%rcx,4), %rcx
	addq	%rcx, %rax
	jmpq	*%rax
.LBB2_3:
	leaq	.Lerr_file(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB2_4:
	movq	-32(%rbp), %rax
	movq	%rax, -24(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB2_15
	jmp	.LBB2_16
.LBB2_5:
	leaq	.L__monad_str_lit(%rip), %rax
	movq	%rax, -32(%rbp)
	jmp	.LBB2_4
.LBB2_6:
	leaq	.L__monad_str_lit.10(%rip), %rax
	movq	%rax, -32(%rbp)
	jmp	.LBB2_4
.LBB2_7:
	leaq	.L__monad_str_lit.11(%rip), %rax
	movq	%rax, -32(%rbp)
	jmp	.LBB2_4
.LBB2_8:
	leaq	.L__monad_str_lit.12(%rip), %rax
	movq	%rax, -32(%rbp)
	jmp	.LBB2_4
.LBB2_9:
	leaq	.L__monad_str_lit.13(%rip), %rax
	movq	%rax, -32(%rbp)
	jmp	.LBB2_4
.LBB2_10:
	leaq	.L__monad_str_lit.14(%rip), %rax
	movq	%rax, -32(%rbp)
	jmp	.LBB2_4
.LBB2_11:
	leaq	.L__monad_str_lit.15(%rip), %rax
	movq	%rax, -32(%rbp)
	jmp	.LBB2_4
.LBB2_12:
	leaq	.L__monad_str_lit.16(%rip), %rax
	movq	%rax, -32(%rbp)
	jmp	.LBB2_4
.LBB2_13:
	leaq	.L__monad_str_lit.17(%rip), %rax
	movq	%rax, -32(%rbp)
	jmp	.LBB2_4
.LBB2_14:
	leaq	.L__monad_str_lit.18(%rip), %rax
	movq	%rax, -32(%rbp)
	jmp	.LBB2_4
.LBB2_15:
	callq	rt_profile_call_exit@PLT
.LBB2_16:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end2:
	.size	"int-digit-text", .Lfunc_end2-"int-digit-text"
	.cfi_endproc
	.section	.rodata,"a",@progbits
	.p2align	2, 0x0
.LJTI2_0:
	.long	.LBB2_5-.LJTI2_0
	.long	.LBB2_6-.LJTI2_0
	.long	.LBB2_7-.LJTI2_0
	.long	.LBB2_8-.LJTI2_0
	.long	.LBB2_9-.LJTI2_0
	.long	.LBB2_10-.LJTI2_0
	.long	.LBB2_11-.LJTI2_0
	.long	.LBB2_12-.LJTI2_0
	.long	.LBB2_13-.LJTI2_0
	.long	.LBB2_14-.LJTI2_0

	.text
	.prefalign	4, .Lfunc_end3, nop
	.type	"positive-int-to-text",@function
"positive-int-to-text":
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
	je	.LBB3_2
	leaq	.Lprofile_name.19(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB3_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movq	%rcx, -16(%rax)
	movq	-16(%rax), %rcx
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, -16(%rbp)
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	cmpq	$10, (%rax)
	jge	.LBB3_4
	movq	-16(%rbp), %rax
	movq	(%rax), %rdi
	callq	"int-digit-text"
	movq	%rax, -24(%rbp)
	jmp	.LBB3_5
.LBB3_4:
	movq	-16(%rbp), %rax
	movq	(%rax), %rax
	movl	$10, %ecx
	cqto
	idivq	%rcx
	movq	%rax, %rdi
	callq	"positive-int-to-text"
	movq	%rax, %rcx
	movq	-16(%rbp), %rax
	movq	%rcx, -32(%rbp)
	movq	(%rax), %rax
	movl	$10, %ecx
	cqto
	idivq	%rcx
	movq	%rdx, %rdi
	callq	"int-digit-text"
	movq	-32(%rbp), %rdi
	movq	%rax, %rsi
	callq	__impl_Semigroup_String_append@PLT
	movq	%rax, -24(%rbp)
.LBB3_5:
	movq	-24(%rbp), %rax
	movq	%rax, -40(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB3_7
	callq	rt_profile_call_exit@PLT
.LBB3_7:
	movq	-40(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end3:
	.size	"positive-int-to-text", .Lfunc_end3-"positive-int-to-text"
	.cfi_endproc

	.prefalign	4, .Lfunc_end4, nop
	.type	"negative-int-to-text",@function
"negative-int-to-text":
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
	je	.LBB4_2
	leaq	.Lprofile_name.20(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB4_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movq	%rcx, -16(%rax)
	movq	-16(%rax), %rcx
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, -16(%rbp)
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	cmpq	$-10, (%rax)
	jle	.LBB4_4
	movq	-16(%rbp), %rax
	xorl	%ecx, %ecx
	movl	%ecx, %edi
	subq	(%rax), %rdi
	callq	"int-digit-text"
	movq	%rax, -24(%rbp)
	jmp	.LBB4_5
.LBB4_4:
	movq	-16(%rbp), %rax
	movq	(%rax), %rax
	movl	$10, %ecx
	cqto
	idivq	%rcx
	movq	%rax, %rdi
	callq	"negative-int-to-text"
	movq	%rax, %rcx
	movq	-16(%rbp), %rax
	movq	%rcx, -32(%rbp)
	movq	(%rax), %rax
	movl	$10, %ecx
	cqto
	idivq	%rcx
	xorl	%eax, %eax
	movl	%eax, %edi
	subq	%rdx, %rdi
	callq	"int-digit-text"
	movq	-32(%rbp), %rdi
	movq	%rax, %rsi
	callq	__impl_Semigroup_String_append@PLT
	movq	%rax, -24(%rbp)
.LBB4_5:
	movq	-24(%rbp), %rax
	movq	%rax, -40(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB4_7
	callq	rt_profile_call_exit@PLT
.LBB4_7:
	movq	-40(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end4:
	.size	"negative-int-to-text", .Lfunc_end4-"negative-int-to-text"
	.cfi_endproc

	.globl	"Text_Format__int->text"
	.prefalign	4, .Lfunc_end5, nop
	.type	"Text_Format__int->text",@function
"Text_Format__int->text":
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
	leaq	.Lprofile_name.21(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB5_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movq	%rcx, -16(%rax)
	movq	-16(%rax), %rcx
	movq	%rsp, %rax
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, -40(%rbp)
	movq	%rdx, %rsp
	movq	%rcx, -16(%rax)
	movq	-16(%rax), %rdi
	callq	rt_value_int@PLT
	movq	%rax, -32(%rbp)
	xorl	%eax, %eax
	movl	%eax, %edi
	callq	rt_value_int@PLT
	movq	-32(%rbp), %rdi
	movq	%rax, %rcx
	movq	%rcx, -24(%rbp)
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rdi, (%rax)
	movq	%rcx, 8(%rax)
	callq	rt_unbox_int@PLT
	movq	-24(%rbp), %rdi
	movq	%rax, -16(%rbp)
	callq	rt_unbox_int@PLT
	movq	-16(%rbp), %rdi
	movq	%rax, %rsi
	callq	__impl_Eq_Int_eq_x3f@PLT
	testb	$1, %al
	jne	.LBB5_3
	jmp	.LBB5_4
.LBB5_3:
	leaq	.L__monad_str_lit.22(%rip), %rax
	movq	%rax, -48(%rbp)
	jmp	.LBB5_5
.LBB5_4:
	movq	-40(%rbp), %rax
	cmpq	$0, (%rax)
	jl	.LBB5_6
	jmp	.LBB5_7
.LBB5_5:
	movq	-48(%rbp), %rax
	movq	%rax, -56(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB5_9
	jmp	.LBB5_10
.LBB5_6:
	movq	-40(%rbp), %rax
	movq	(%rax), %rdi
	callq	"negative-int-to-text"
	movq	%rax, %rsi
	leaq	.L__monad_str_lit.23(%rip), %rdi
	callq	__impl_Semigroup_String_append@PLT
	movq	%rax, -64(%rbp)
	jmp	.LBB5_8
.LBB5_7:
	movq	-40(%rbp), %rax
	movq	(%rax), %rdi
	callq	"positive-int-to-text"
	movq	%rax, -64(%rbp)
.LBB5_8:
	movq	-64(%rbp), %rax
	movq	%rax, -48(%rbp)
	jmp	.LBB5_5
.LBB5_9:
	callq	rt_profile_call_exit@PLT
.LBB5_10:
	movq	-56(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end5:
	.size	"Text_Format__int->text", .Lfunc_end5-"Text_Format__int->text"
	.cfi_endproc

	.type	__init_Text_Format_guard,@object
	.local	__init_Text_Format_guard
	.comm	__init_Text_Format_guard,1,1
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
	.asciz	"char->text"
	.size	.Lprofile_name, 11

	.type	.Lprofile_name.9,@object
.Lprofile_name.9:
	.asciz	"int-digit-text"
	.size	.Lprofile_name.9, 15

	.type	.L__monad_str_lit,@object
.L__monad_str_lit:
	.asciz	"0"
	.size	.L__monad_str_lit, 2

	.type	.L__monad_str_lit.10,@object
.L__monad_str_lit.10:
	.asciz	"1"
	.size	.L__monad_str_lit.10, 2

	.type	.L__monad_str_lit.11,@object
.L__monad_str_lit.11:
	.asciz	"2"
	.size	.L__monad_str_lit.11, 2

	.type	.L__monad_str_lit.12,@object
.L__monad_str_lit.12:
	.asciz	"3"
	.size	.L__monad_str_lit.12, 2

	.type	.L__monad_str_lit.13,@object
.L__monad_str_lit.13:
	.asciz	"4"
	.size	.L__monad_str_lit.13, 2

	.type	.L__monad_str_lit.14,@object
.L__monad_str_lit.14:
	.asciz	"5"
	.size	.L__monad_str_lit.14, 2

	.type	.L__monad_str_lit.15,@object
.L__monad_str_lit.15:
	.asciz	"6"
	.size	.L__monad_str_lit.15, 2

	.type	.L__monad_str_lit.16,@object
.L__monad_str_lit.16:
	.asciz	"7"
	.size	.L__monad_str_lit.16, 2

	.type	.L__monad_str_lit.17,@object
.L__monad_str_lit.17:
	.asciz	"8"
	.size	.L__monad_str_lit.17, 2

	.type	.L__monad_str_lit.18,@object
.L__monad_str_lit.18:
	.asciz	"9"
	.size	.L__monad_str_lit.18, 2

	.type	.Lerr_msg,@object
.Lerr_msg:
	.asciz	"called undefined function 'int-digit-text'"
	.size	.Lerr_msg, 43

	.type	.Lerr_file,@object
.Lerr_file:
	.asciz	"/home/l/xos/projects/c/monadc/core/Text/Format.mon"
	.size	.Lerr_file, 51

	.type	.Lprofile_name.19,@object
.Lprofile_name.19:
	.asciz	"positive-int-to-text"
	.size	.Lprofile_name.19, 21

	.type	.Lprofile_name.20,@object
.Lprofile_name.20:
	.asciz	"negative-int-to-text"
	.size	.Lprofile_name.20, 21

	.type	.Lprofile_name.21,@object
.Lprofile_name.21:
	.asciz	"int->text"
	.size	.Lprofile_name.21, 10

	.type	.L__monad_str_lit.22,@object
.L__monad_str_lit.22:
	.asciz	"0"
	.size	.L__monad_str_lit.22, 2

	.type	.L__monad_str_lit.23,@object
.L__monad_str_lit.23:
	.asciz	"-"
	.size	.L__monad_str_lit.23, 2

	.section	".note.GNU-stack","",@progbits
