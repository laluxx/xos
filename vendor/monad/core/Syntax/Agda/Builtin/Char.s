	.att_syntax
	.file	"Builtin.Char"
	.text
	.globl	main
	.prefalign	4, .Lfunc_end0, nop
	.type	main,@function
main:
	.cfi_startproc
	subq	$72, %rsp
	.cfi_def_cfa_offset 80
	leaq	.Llive_source(%rip), %rdi
	callq	__monad_live_register_source@PLT
	leaq	.Llive_fn_name(%rip), %rdi
	leaq	.Llive_fn_symbol(%rip), %rsi
	leaq	.Llive_fn_scheme(%rip), %rdx
	movq	Builtin_Char__primCharToNat@GOTPCREL(%rip), %rcx
	xorl	%r8d, %r8d
	callq	__monad_live_register_function@PLT
	callq	__monad_live_start@PLT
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
	callq	__init_Primitive@PLT
	callq	__init_Builtin_Nat@PLT
	callq	__init_Builtin_Bool@PLT
	callq	__init_Text_Unicode@PLT
	callq	__init_Data_Nat@PLT
	callq	__monad_live_stop@PLT
	xorl	%eax, %eax
	addq	$72, %rsp
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end0:
	.size	main, .Lfunc_end0-main
	.cfi_endproc

	.globl	Builtin_Char__primCharToNat
	.prefalign	4, .Lfunc_end1, nop
	.type	Builtin_Char__primCharToNat,@function
Builtin_Char__primCharToNat:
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
	callq	"Text_Unicode__unicode-scalar-to-nat"@PLT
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
	.size	Builtin_Char__primCharToNat, .Lfunc_end1-Builtin_Char__primCharToNat
	.cfi_endproc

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
	.asciz	"primCharToNat"
	.size	.Lprofile_name, 14

	.type	.Llive_source,@object
.Llive_source:
	.asciz	"core/Syntax/Agda/Builtin/Char.mon"
	.size	.Llive_source, 34

	.type	.Llive_fn_name,@object
.Llive_fn_name:
	.asciz	"primCharToNat"
	.size	.Llive_fn_name, 14

	.type	.Llive_fn_symbol,@object
.Llive_fn_symbol:
	.asciz	"Builtin_Char__primCharToNat"
	.size	.Llive_fn_symbol, 28

	.type	.Llive_fn_scheme,@object
.Llive_fn_scheme:
	.asciz	"monad-hm-scheme-v1|76b92af32617caca|0|k31!0:6d6f6e61642d6566666563742d736368656d652d76317c643835326463623837623666313261337c307c7c;(k15:556e69636f64655363616c6172:0:0:0:0:0:0;)(k15:4e6174:0:0:0:0:0:0;)"
	.size	.Llive_fn_scheme, 202

	.section	".note.GNU-stack","",@progbits
