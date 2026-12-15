	.att_syntax
	.file	"Text.Unicode"
	.text
	.globl	__init_Text_Unicode
	.prefalign	4, .Lfunc_end0, nop
	.type	__init_Text_Unicode,@function
__init_Text_Unicode:
	.cfi_startproc
	subq	$88, %rsp
	.cfi_def_cfa_offset 96
	testb	$1, __init_Text_Unicode_guard(%rip)
	jne	.LBB0_2
	movb	$1, __init_Text_Unicode_guard(%rip)
	callq	rt_list_empty@PLT
	movq	%rax, 8(%rsp)
	leaq	.Lfk(%rip), %rdi
	callq	rt_value_keyword@PLT
	movq	8(%rsp), %rsi
	movq	%rax, %rdi
	callq	rt_list_cons@PLT
	movq	%rax, 16(%rsp)
	leaq	.Lfk.1(%rip), %rdi
	callq	rt_value_keyword@PLT
	movq	16(%rsp), %rsi
	movq	%rax, %rdi
	callq	rt_list_cons@PLT
	movq	%rax, 24(%rsp)
	leaq	.Lfk.2(%rip), %rdi
	callq	rt_value_keyword@PLT
	movq	24(%rsp), %rsi
	movq	%rax, %rdi
	callq	rt_list_cons@PLT
	movq	%rax, 32(%rsp)
	leaq	.Lfk.3(%rip), %rdi
	callq	rt_value_keyword@PLT
	movq	32(%rsp), %rsi
	movq	%rax, %rdi
	callq	rt_list_cons@PLT
	movq	%rax, 40(%rsp)
	leaq	.Lfk.4(%rip), %rdi
	callq	rt_value_keyword@PLT
	movq	40(%rsp), %rsi
	movq	%rax, %rdi
	callq	rt_list_cons@PLT
	movq	%rax, 48(%rsp)
	leaq	.Lfk.5(%rip), %rdi
	callq	rt_value_keyword@PLT
	movq	48(%rsp), %rsi
	movq	%rax, %rdi
	callq	rt_list_cons@PLT
	movq	%rax, 56(%rsp)
	leaq	.Lfk.6(%rip), %rdi
	callq	rt_value_keyword@PLT
	movq	56(%rsp), %rsi
	movq	%rax, %rdi
	callq	rt_list_cons@PLT
	movq	%rax, 64(%rsp)
	leaq	.Lfk.7(%rip), %rdi
	callq	rt_value_keyword@PLT
	movq	64(%rsp), %rsi
	movq	%rax, %rdi
	callq	rt_list_cons@PLT
	movq	%rax, 72(%rsp)
	leaq	.Lfk.8(%rip), %rdi
	callq	rt_value_keyword@PLT
	movq	72(%rsp), %rsi
	movq	%rax, %rdi
	callq	rt_list_cons@PLT
	movq	%rax, __features__(%rip)
	callq	__init_Sequence@PLT
	callq	__init_Data_Bool@PLT
	callq	__init_Data_Char@PLT
	callq	__init_Data_Either@PLT
	callq	__init_Data_Nat@PLT
	callq	__init_Primitive@PLT
	callq	__init_Function@PLT
	callq	__init_Text_Format@PLT
	callq	__init_Builtin_Nat@PLT
	leaq	.L__monad_str_lit(%rip), %rdi
	callq	strdup@PLT
	movq	%rax, %rcx
	movq	"Text_Unicode__unicode-version"@GOTPCREL(%rip), %rax
	movq	%rcx, (%rax)
	movq	"Text_Unicode__replacement-character"@GOTPCREL(%rip), %rax
	movq	$65533, (%rax)
	movq	"Text_Unicode__replacement-character"@GOTPCREL(%rip), %rax
	movq	(%rax), %rdi
	callq	Text_Unicode__UnicodeScalarValue@PLT
	movq	%rax, %rsi
	movq	%rsi, 80(%rsp)
	leaq	.Llay_name(%rip), %rdi
	callq	__layout_ptr_set@PLT
	movq	80(%rsp), %rcx
	movq	"Text_Unicode__replacement-scalar"@GOTPCREL(%rip), %rax
	movq	%rcx, (%rax)
	addq	$88, %rsp
	.cfi_def_cfa_offset 8
	retq
.LBB0_2:
	.cfi_def_cfa_offset 96
	addq	$88, %rsp
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end0:
	.size	__init_Text_Unicode, .Lfunc_end0-__init_Text_Unicode
	.cfi_endproc

	.globl	"Text_Unicode__valid-scalar?"
	.prefalign	4, .Lfunc_end1, nop
	.type	"Text_Unicode__valid-scalar?",@function
"Text_Unicode__valid-scalar?":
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
	je	.LBB1_2
	leaq	.Lprofile_name(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB1_2:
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
	cmpq	$0, (%rax)
	jge	.LBB1_4
	xorl	%eax, %eax
	movb	%al, -17(%rbp)
	jmp	.LBB1_5
.LBB1_4:
	movq	-16(%rbp), %rax
	cmpq	$1114111, (%rax)
	jg	.LBB1_6
	jmp	.LBB1_7
.LBB1_5:
	movb	-17(%rbp), %al
	movb	%al, -18(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB1_15
	jmp	.LBB1_16
.LBB1_6:
	xorl	%eax, %eax
	movb	%al, -19(%rbp)
	jmp	.LBB1_8
.LBB1_7:
	movq	-16(%rbp), %rax
	cmpq	$55296, (%rax)
	jl	.LBB1_9
	jmp	.LBB1_10
.LBB1_8:
	movb	-19(%rbp), %al
	movb	%al, -17(%rbp)
	jmp	.LBB1_5
.LBB1_9:
	movb	$1, %al
	movb	%al, -20(%rbp)
	jmp	.LBB1_11
.LBB1_10:
	movq	-16(%rbp), %rax
	cmpq	$57343, (%rax)
	jg	.LBB1_12
	jmp	.LBB1_13
.LBB1_11:
	movb	-20(%rbp), %al
	movb	%al, -19(%rbp)
	jmp	.LBB1_8
.LBB1_12:
	movb	$1, %al
	movb	%al, -21(%rbp)
	jmp	.LBB1_14
.LBB1_13:
	xorl	%eax, %eax
	movb	%al, -21(%rbp)
	jmp	.LBB1_14
.LBB1_14:
	movb	-21(%rbp), %al
	movb	%al, -20(%rbp)
	jmp	.LBB1_11
.LBB1_15:
	callq	rt_profile_call_exit@PLT
.LBB1_16:
	movb	-18(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end1:
	.size	"Text_Unicode__valid-scalar?", .Lfunc_end1-"Text_Unicode__valid-scalar?"
	.cfi_endproc

	.globl	"Text_Unicode__unicode-scalar"
	.prefalign	4, .Lfunc_end2, nop
	.type	"Text_Unicode__unicode-scalar",@function
"Text_Unicode__unicode-scalar":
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
	movq	-16(%rax), %rcx
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, -16(%rbp)
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	movq	(%rax), %rdi
	callq	"Text_Unicode__valid-scalar?"@PLT
	testb	$1, %al
	jne	.LBB2_3
	jmp	.LBB2_4
.LBB2_3:
	movq	-16(%rbp), %rax
	movq	(%rax), %rdi
	callq	Text_Unicode__UnicodeScalarValue@PLT
	movq	%rax, %rdi
	callq	Data_Either__Right@PLT
	movq	%rax, -24(%rbp)
	jmp	.LBB2_5
.LBB2_4:
	movq	-16(%rbp), %rax
	movq	(%rax), %rdi
	callq	Text_Unicode__InvalidScalar@PLT
	movq	%rax, %rdi
	callq	Data_Either__Left@PLT
	movq	%rax, -24(%rbp)
.LBB2_5:
	movq	-24(%rbp), %rax
	movq	%rax, -32(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB2_7
	callq	rt_profile_call_exit@PLT
.LBB2_7:
	movq	-32(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end2:
	.size	"Text_Unicode__unicode-scalar", .Lfunc_end2-"Text_Unicode__unicode-scalar"
	.cfi_endproc

	.globl	"Text_Unicode__unicode-scalar-value"
	.prefalign	4, .Lfunc_end3, nop
	.type	"Text_Unicode__unicode-scalar-value",@function
"Text_Unicode__unicode-scalar-value":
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
	leaq	.Lerr_file(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg(%rip), %rcx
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
	callq	Text_Unicode____field_UnicodeScalarValue_0@PLT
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
	.size	"Text_Unicode__unicode-scalar-value", .Lfunc_end3-"Text_Unicode__unicode-scalar-value"
	.cfi_endproc

	.globl	"Text_Unicode__unicode-scalar-to-nat"
	.prefalign	4, .Lfunc_end4, nop
	.type	"Text_Unicode__unicode-scalar-to-nat",@function
"Text_Unicode__unicode-scalar-to-nat":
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
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, -16(%rbp)
	movq	%rdx, %rsp
	movq	%rcx, -16(%rax)
	movq	-16(%rax), %rax
	movl	(%rax), %eax
	testl	%eax, %eax
	je	.LBB4_5
	jmp	.LBB4_3
.LBB4_3:
	leaq	.Lerr_file.13(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.12(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB4_4:
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB4_6
	jmp	.LBB4_7
.LBB4_5:
	movq	-16(%rbp), %rax
	movq	(%rax), %rdi
	callq	Text_Unicode____field_UnicodeScalarValue_0@PLT
	movq	%rax, %rdi
	callq	primNonnegativeIntToNat@PLT
	movq	%rax, -24(%rbp)
	jmp	.LBB4_4
.LBB4_6:
	callq	rt_profile_call_exit@PLT
.LBB4_7:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end4:
	.size	"Text_Unicode__unicode-scalar-to-nat", .Lfunc_end4-"Text_Unicode__unicode-scalar-to-nat"
	.cfi_endproc

	.globl	"Text_Unicode__byte-count"
	.prefalign	4, .Lfunc_end5, nop
	.type	"Text_Unicode__byte-count",@function
"Text_Unicode__byte-count":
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
	je	.LBB5_2
	leaq	.Lprofile_name.14(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB5_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	movq	(%rax), %rdi
	callq	rt_string_to_list@PLT
	movq	%rax, %rdi
	callq	rt_value_list@PLT
	movq	%rax, %rdi
	callq	Sequence__length@PLT
	movq	%rax, -16(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB5_4
	callq	rt_profile_call_exit@PLT
.LBB5_4:
	movq	-16(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end5:
	.size	"Text_Unicode__byte-count", .Lfunc_end5-"Text_Unicode__byte-count"
	.cfi_endproc

	.globl	"Text_Unicode__ascii-byte?"
	.prefalign	4, .Lfunc_end6, nop
	.type	"Text_Unicode__ascii-byte?",@function
"Text_Unicode__ascii-byte?":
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
	je	.LBB6_2
	leaq	.Lprofile_name.15(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB6_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movq	%rcx, -16(%rax)
	movq	-16(%rax), %rax
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -24(%rbp)
	movq	%rcx, %rsp
	movq	%rax, (%rcx)
	xorl	%eax, %eax
	cmpq	$0, (%rcx)
	movb	%al, -9(%rbp)
	jge	.LBB6_4
.LBB6_3:
	movb	-9(%rbp), %al
	testb	$1, %al
	jne	.LBB6_5
	jmp	.LBB6_6
.LBB6_4:
	movq	-24(%rbp), %rax
	cmpq	$127, (%rax)
	setle	%al
	movb	%al, -9(%rbp)
	jmp	.LBB6_3
.LBB6_5:
	movb	$1, %al
	movb	%al, -25(%rbp)
	jmp	.LBB6_7
.LBB6_6:
	xorl	%eax, %eax
	movb	%al, -25(%rbp)
	jmp	.LBB6_7
.LBB6_7:
	movb	-25(%rbp), %al
	movb	%al, -26(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB6_9
	callq	rt_profile_call_exit@PLT
.LBB6_9:
	movb	-26(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end6:
	.size	"Text_Unicode__ascii-byte?", .Lfunc_end6-"Text_Unicode__ascii-byte?"
	.cfi_endproc

	.globl	"Text_Unicode__continuation-byte?"
	.prefalign	4, .Lfunc_end7, nop
	.type	"Text_Unicode__continuation-byte?",@function
"Text_Unicode__continuation-byte?":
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
	je	.LBB7_2
	leaq	.Lprofile_name.16(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB7_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movq	%rcx, -16(%rax)
	movq	-16(%rax), %rax
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -24(%rbp)
	movq	%rcx, %rsp
	movq	%rax, (%rcx)
	xorl	%eax, %eax
	cmpq	$128, (%rcx)
	movb	%al, -9(%rbp)
	jge	.LBB7_4
.LBB7_3:
	movb	-9(%rbp), %al
	testb	$1, %al
	jne	.LBB7_5
	jmp	.LBB7_6
.LBB7_4:
	movq	-24(%rbp), %rax
	cmpq	$191, (%rax)
	setle	%al
	movb	%al, -9(%rbp)
	jmp	.LBB7_3
.LBB7_5:
	movb	$1, %al
	movb	%al, -25(%rbp)
	jmp	.LBB7_7
.LBB7_6:
	xorl	%eax, %eax
	movb	%al, -25(%rbp)
	jmp	.LBB7_7
.LBB7_7:
	movb	-25(%rbp), %al
	movb	%al, -26(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB7_9
	callq	rt_profile_call_exit@PLT
.LBB7_9:
	movb	-26(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end7:
	.size	"Text_Unicode__continuation-byte?", .Lfunc_end7-"Text_Unicode__continuation-byte?"
	.cfi_endproc

	.prefalign	4, .Lfunc_end8, nop
	.type	"byte-between?",@function
"byte-between?":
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
	movq	-24(%rbp), %rsi
	movq	-16(%rbp), %rdi
	movq	-8(%rbp), %rcx
	movq	%rsp, %rdx
	movq	%rdx, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rsi, -16(%rdx)
	movq	%rsp, %rdx
	movq	%rdx, %rsi
	addq	$-16, %rsi
	movq	%rsi, %rsp
	movq	%rdi, -16(%rdx)
	movq	%rsp, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movq	%rcx, (%rdx)
	movq	(%rax), %rcx
	cmpq	(%rsi), %rcx
	setge	%cl
	movq	(%rax), %rax
	cmpq	(%rdx), %rax
	setle	%al
	movzbl	%cl, %edi
	movzbl	%al, %esi
	callq	"Data_Bool__and?"@PLT
	movb	%al, -25(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB8_4
	callq	rt_profile_call_exit@PLT
.LBB8_4:
	movb	-25(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end8:
	.size	"byte-between?", .Lfunc_end8-"byte-between?"
	.cfi_endproc

	.prefalign	4, .Lfunc_end9, nop
	.type	"valid-two-byte-prefix?",@function
"valid-two-byte-prefix?":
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
	leaq	.Lprofile_name.18(%rip), %rdi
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
	movl	$194, %esi
	movl	$223, %edx
	callq	"byte-between?"
	movb	%al, %cl
	movq	-32(%rbp), %rax
	movb	%cl, -18(%rbp)
	movq	(%rax), %rdi
	callq	"Text_Unicode__continuation-byte?"@PLT
	movb	-18(%rbp), %cl
	movzbl	%cl, %edi
	movzbl	%al, %esi
	callq	"Data_Bool__and?"@PLT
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
	.size	"valid-two-byte-prefix?", .Lfunc_end9-"valid-two-byte-prefix?"
	.cfi_endproc

	.prefalign	4, .Lfunc_end10, nop
	.type	"valid-three-byte-prefix?",@function
"valid-three-byte-prefix?":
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
	je	.LBB10_2
	leaq	.Lprofile_name.19(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB10_2:
	callq	__monad_live_checkpoint@PLT
	movq	-24(%rbp), %rcx
	movq	-16(%rbp), %rsi
	movq	-8(%rbp), %rdx
	movq	%rsp, %rax
	movq	%rax, -96(%rbp)
	movq	%rax, %rdi
	addq	$-16, %rdi
	movq	%rdi, -56(%rbp)
	movq	%rdi, %rsp
	movq	%rcx, -16(%rax)
	movq	%rsp, %rcx
	movq	%rcx, -120(%rbp)
	movq	%rcx, %rdi
	addq	$-16, %rdi
	movq	%rdi, -48(%rbp)
	movq	%rdi, %rsp
	movq	%rsi, -16(%rcx)
	movq	%rsp, %rcx
	movq	%rcx, -112(%rbp)
	movq	%rcx, %rsi
	addq	$-16, %rsi
	movq	%rsi, -40(%rbp)
	movq	%rsi, %rsp
	movq	%rdx, -16(%rcx)
	movq	-16(%rax), %rdi
	callq	rt_value_int@PLT
	movq	%rax, -152(%rbp)
	movl	$224, %edi
	callq	rt_value_int@PLT
	movq	-152(%rbp), %rdi
	movq	%rax, %rcx
	movq	%rcx, -144(%rbp)
	movq	%rsp, %rax
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movq	%rdi, -16(%rax)
	movq	%rcx, -8(%rax)
	callq	rt_unbox_int@PLT
	movq	-144(%rbp), %rdi
	movq	%rax, -136(%rbp)
	callq	rt_unbox_int@PLT
	movq	-136(%rbp), %rdi
	movq	%rax, %rsi
	callq	__impl_Eq_Int_eq_x3f@PLT
	movb	%al, %cl
	movq	-120(%rbp), %rax
	movb	%cl, -121(%rbp)
	movq	-16(%rax), %rdi
	movl	$160, %esi
	movl	$191, %edx
	callq	"byte-between?"
	movb	%al, %cl
	movq	-112(%rbp), %rax
	movb	%cl, -122(%rbp)
	movq	-16(%rax), %rdi
	callq	"Text_Unicode__continuation-byte?"@PLT
	movb	-122(%rbp), %cl
	movzbl	%cl, %edi
	movzbl	%al, %esi
	callq	"Data_Bool__and?"@PLT
	movb	%al, %cl
	movb	-121(%rbp), %al
	movzbl	%cl, %esi
	movzbl	%al, %edi
	callq	"Data_Bool__and?"@PLT
	movb	%al, %cl
	movq	-96(%rbp), %rax
	movb	%cl, -26(%rbp)
	movq	-16(%rax), %rdi
	movl	$225, %esi
	movl	$236, %edx
	callq	"byte-between?"
	movb	%al, %cl
	movq	-120(%rbp), %rax
	movb	%cl, -97(%rbp)
	movq	-16(%rax), %rdi
	callq	"Text_Unicode__continuation-byte?"@PLT
	movb	%al, %cl
	movq	-112(%rbp), %rax
	movb	%cl, -98(%rbp)
	movq	-16(%rax), %rdi
	callq	"Text_Unicode__continuation-byte?"@PLT
	movb	-98(%rbp), %cl
	movzbl	%cl, %edi
	movzbl	%al, %esi
	callq	"Data_Bool__and?"@PLT
	movb	-97(%rbp), %cl
	movzbl	%cl, %edi
	movzbl	%al, %esi
	callq	"Data_Bool__and?"@PLT
	movb	%al, %cl
	movq	-96(%rbp), %rax
	movb	%cl, -27(%rbp)
	movq	-16(%rax), %rdi
	callq	rt_value_int@PLT
	movq	%rax, -88(%rbp)
	movl	$237, %edi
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
	movb	%al, %cl
	movq	-48(%rbp), %rax
	movb	%cl, -57(%rbp)
	movq	(%rax), %rdi
	movl	$128, %esi
	movl	$159, %edx
	callq	"byte-between?"
	movb	%al, %cl
	movq	-40(%rbp), %rax
	movb	%cl, -58(%rbp)
	movq	(%rax), %rdi
	callq	"Text_Unicode__continuation-byte?"@PLT
	movb	-58(%rbp), %cl
	movzbl	%cl, %edi
	movzbl	%al, %esi
	callq	"Data_Bool__and?"@PLT
	movb	-57(%rbp), %cl
	movzbl	%cl, %edi
	movzbl	%al, %esi
	callq	"Data_Bool__and?"@PLT
	movb	%al, %cl
	movq	-56(%rbp), %rax
	movb	%cl, -28(%rbp)
	movq	(%rax), %rdi
	movl	$238, %esi
	movl	$239, %edx
	callq	"byte-between?"
	movb	%al, %cl
	movq	-48(%rbp), %rax
	movb	%cl, -29(%rbp)
	movq	(%rax), %rdi
	callq	"Text_Unicode__continuation-byte?"@PLT
	movb	%al, %cl
	movq	-40(%rbp), %rax
	movb	%cl, -30(%rbp)
	movq	(%rax), %rdi
	callq	"Text_Unicode__continuation-byte?"@PLT
	movb	-30(%rbp), %cl
	movzbl	%cl, %edi
	movzbl	%al, %esi
	callq	"Data_Bool__and?"@PLT
	movb	-29(%rbp), %cl
	movzbl	%cl, %edi
	movzbl	%al, %esi
	callq	"Data_Bool__and?"@PLT
	movb	-28(%rbp), %cl
	movzbl	%cl, %edi
	movzbl	%al, %esi
	callq	"Data_Bool__or?"@PLT
	movb	-27(%rbp), %cl
	movzbl	%cl, %edi
	movzbl	%al, %esi
	callq	"Data_Bool__or?"@PLT
	movb	-26(%rbp), %cl
	movzbl	%cl, %edi
	movzbl	%al, %esi
	callq	"Data_Bool__or?"@PLT
	movb	%al, -25(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB10_4
	callq	rt_profile_call_exit@PLT
.LBB10_4:
	movb	-25(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end10:
	.size	"valid-three-byte-prefix?", .Lfunc_end10-"valid-three-byte-prefix?"
	.cfi_endproc

	.prefalign	4, .Lfunc_end11, nop
	.type	"valid-four-byte-prefix?",@function
"valid-four-byte-prefix?":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$160, %rsp
	movq	%rdi, -32(%rbp)
	movq	%rsi, -24(%rbp)
	movq	%rdx, -16(%rbp)
	movq	%rcx, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB11_2
	leaq	.Lprofile_name.20(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB11_2:
	callq	__monad_live_checkpoint@PLT
	movq	-32(%rbp), %rcx
	movq	-24(%rbp), %rdi
	movq	-16(%rbp), %rsi
	movq	-8(%rbp), %rdx
	movq	%rsp, %rax
	movq	%rax, -96(%rbp)
	movq	%rax, %r8
	addq	$-16, %r8
	movq	%r8, %rsp
	movq	%rcx, -16(%rax)
	movq	%rsp, %rcx
	movq	%rcx, -128(%rbp)
	movq	%rcx, %r8
	addq	$-16, %r8
	movq	%r8, -64(%rbp)
	movq	%r8, %rsp
	movq	%rdi, -16(%rcx)
	movq	%rsp, %rcx
	movq	%rcx, -120(%rbp)
	movq	%rcx, %rdi
	addq	$-16, %rdi
	movq	%rdi, -56(%rbp)
	movq	%rdi, %rsp
	movq	%rsi, -16(%rcx)
	movq	%rsp, %rcx
	movq	%rcx, -112(%rbp)
	movq	%rcx, %rsi
	addq	$-16, %rsi
	movq	%rsi, -48(%rbp)
	movq	%rsi, %rsp
	movq	%rdx, -16(%rcx)
	movq	-16(%rax), %rdi
	callq	rt_value_int@PLT
	movq	%rax, -160(%rbp)
	movl	$240, %edi
	callq	rt_value_int@PLT
	movq	-160(%rbp), %rdi
	movq	%rax, %rcx
	movq	%rcx, -152(%rbp)
	movq	%rsp, %rax
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movq	%rdi, -16(%rax)
	movq	%rcx, -8(%rax)
	callq	rt_unbox_int@PLT
	movq	-152(%rbp), %rdi
	movq	%rax, -144(%rbp)
	callq	rt_unbox_int@PLT
	movq	-144(%rbp), %rdi
	movq	%rax, %rsi
	callq	__impl_Eq_Int_eq_x3f@PLT
	movb	%al, %cl
	movq	-128(%rbp), %rax
	movb	%cl, -129(%rbp)
	movq	-16(%rax), %rdi
	movl	$144, %esi
	movl	$191, %edx
	callq	"byte-between?"
	movb	%al, %cl
	movq	-120(%rbp), %rax
	movb	%cl, -130(%rbp)
	movq	-16(%rax), %rdi
	callq	"Text_Unicode__continuation-byte?"@PLT
	movb	%al, %cl
	movq	-112(%rbp), %rax
	movb	%cl, -131(%rbp)
	movq	-16(%rax), %rdi
	callq	"Text_Unicode__continuation-byte?"@PLT
	movb	-131(%rbp), %cl
	movzbl	%cl, %edi
	movzbl	%al, %esi
	callq	"Data_Bool__and?"@PLT
	movb	-130(%rbp), %cl
	movzbl	%cl, %edi
	movzbl	%al, %esi
	callq	"Data_Bool__and?"@PLT
	movb	%al, %cl
	movb	-129(%rbp), %al
	movzbl	%cl, %esi
	movzbl	%al, %edi
	callq	"Data_Bool__and?"@PLT
	movb	%al, %cl
	movq	-96(%rbp), %rax
	movb	%cl, -34(%rbp)
	movq	-16(%rax), %rdi
	movl	$241, %esi
	movl	$243, %edx
	callq	"byte-between?"
	movb	%al, %cl
	movq	-128(%rbp), %rax
	movb	%cl, -97(%rbp)
	movq	-16(%rax), %rdi
	callq	"Text_Unicode__continuation-byte?"@PLT
	movb	%al, %cl
	movq	-120(%rbp), %rax
	movb	%cl, -98(%rbp)
	movq	-16(%rax), %rdi
	callq	"Text_Unicode__continuation-byte?"@PLT
	movb	%al, %cl
	movq	-112(%rbp), %rax
	movb	%cl, -99(%rbp)
	movq	-16(%rax), %rdi
	callq	"Text_Unicode__continuation-byte?"@PLT
	movb	-99(%rbp), %cl
	movzbl	%cl, %edi
	movzbl	%al, %esi
	callq	"Data_Bool__and?"@PLT
	movb	%al, %cl
	movb	-98(%rbp), %al
	movzbl	%cl, %esi
	movzbl	%al, %edi
	callq	"Data_Bool__and?"@PLT
	movb	-97(%rbp), %cl
	movzbl	%cl, %edi
	movzbl	%al, %esi
	callq	"Data_Bool__and?"@PLT
	movb	%al, %cl
	movq	-96(%rbp), %rax
	movb	%cl, -35(%rbp)
	movq	-16(%rax), %rdi
	callq	rt_value_int@PLT
	movq	%rax, -88(%rbp)
	movl	$244, %edi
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
	movb	%al, %cl
	movq	-64(%rbp), %rax
	movb	%cl, -36(%rbp)
	movq	(%rax), %rdi
	movl	$128, %esi
	movl	$143, %edx
	callq	"byte-between?"
	movb	%al, %cl
	movq	-56(%rbp), %rax
	movb	%cl, -37(%rbp)
	movq	(%rax), %rdi
	callq	"Text_Unicode__continuation-byte?"@PLT
	movb	%al, %cl
	movq	-48(%rbp), %rax
	movb	%cl, -38(%rbp)
	movq	(%rax), %rdi
	callq	"Text_Unicode__continuation-byte?"@PLT
	movb	-38(%rbp), %cl
	movzbl	%cl, %edi
	movzbl	%al, %esi
	callq	"Data_Bool__and?"@PLT
	movb	-37(%rbp), %cl
	movzbl	%cl, %edi
	movzbl	%al, %esi
	callq	"Data_Bool__and?"@PLT
	movb	-36(%rbp), %cl
	movzbl	%cl, %edi
	movzbl	%al, %esi
	callq	"Data_Bool__and?"@PLT
	movb	-35(%rbp), %cl
	movzbl	%cl, %edi
	movzbl	%al, %esi
	callq	"Data_Bool__or?"@PLT
	movb	-34(%rbp), %cl
	movzbl	%cl, %edi
	movzbl	%al, %esi
	callq	"Data_Bool__or?"@PLT
	movb	%al, -33(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB11_4
	callq	rt_profile_call_exit@PLT
.LBB11_4:
	movb	-33(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end11:
	.size	"valid-four-byte-prefix?", .Lfunc_end11-"valid-four-byte-prefix?"
	.cfi_endproc

	.prefalign	4, .Lfunc_end12, nop
	.type	"utf8-prefix-width-three-or-less",@function
"utf8-prefix-width-three-or-less":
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
	je	.LBB12_2
	leaq	.Lprofile_name.21(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB12_2:
	callq	__monad_live_checkpoint@PLT
	movq	-24(%rbp), %rcx
	movq	-16(%rbp), %rdi
	movq	-8(%rbp), %rsi
	movq	%rsp, %rax
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, -40(%rbp)
	movq	%rdx, %rsp
	movq	%rcx, -16(%rax)
	movq	%rsp, %rax
	movq	%rax, %rcx
	addq	$-16, %rcx
	movq	%rcx, -32(%rbp)
	movq	%rcx, %rsp
	movq	%rdi, -16(%rax)
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rsi, (%rax)
	movq	(%rdx), %rdi
	movq	(%rcx), %rsi
	movq	(%rax), %rdx
	callq	"valid-three-byte-prefix?"
	testb	$1, %al
	jne	.LBB12_3
	jmp	.LBB12_4
.LBB12_3:
	movl	$3, %eax
	movq	%rax, -48(%rbp)
	jmp	.LBB12_5
.LBB12_4:
	movq	-32(%rbp), %rax
	movq	-40(%rbp), %rcx
	movq	(%rcx), %rdi
	movq	(%rax), %rsi
	callq	"valid-two-byte-prefix?"
	testb	$1, %al
	jne	.LBB12_6
	jmp	.LBB12_7
.LBB12_5:
	movq	-48(%rbp), %rax
	movq	%rax, -56(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB12_12
	jmp	.LBB12_13
.LBB12_6:
	movl	$2, %eax
	movq	%rax, -64(%rbp)
	jmp	.LBB12_8
.LBB12_7:
	movq	-40(%rbp), %rax
	cmpq	$127, (%rax)
	jle	.LBB12_9
	jmp	.LBB12_10
.LBB12_8:
	movq	-64(%rbp), %rax
	movq	%rax, -48(%rbp)
	jmp	.LBB12_5
.LBB12_9:
	movl	$1, %eax
	movq	%rax, -72(%rbp)
	jmp	.LBB12_11
.LBB12_10:
	xorl	%eax, %eax
	movq	%rax, -72(%rbp)
	jmp	.LBB12_11
.LBB12_11:
	movq	-72(%rbp), %rax
	movq	%rax, -64(%rbp)
	jmp	.LBB12_8
.LBB12_12:
	callq	rt_profile_call_exit@PLT
.LBB12_13:
	movq	-56(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end12:
	.size	"utf8-prefix-width-three-or-less", .Lfunc_end12-"utf8-prefix-width-three-or-less"
	.cfi_endproc

	.globl	"Text_Unicode__utf8-prefix-width"
	.prefalign	4, .Lfunc_end13, nop
	.type	"Text_Unicode__utf8-prefix-width",@function
"Text_Unicode__utf8-prefix-width":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$192, %rsp
	movq	%rdi, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB13_2
	leaq	.Lprofile_name.22(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB13_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, -16(%rbp)
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	movq	(%rax), %rdi
	movl	$3, %esi
	callq	rt_coll_drop@PLT
	movq	%rax, %rdi
	callq	rt_coll_is_empty@PLT
	cmpl	$0, %eax
	je	.LBB13_4
	xorl	%eax, %eax
	movb	%al, -17(%rbp)
	jmp	.LBB13_5
.LBB13_4:
	movb	$1, %al
	movb	%al, -17(%rbp)
	jmp	.LBB13_5
.LBB13_5:
	movb	-17(%rbp), %al
	testb	$1, %al
	jne	.LBB13_6
	jmp	.LBB13_7
.LBB13_6:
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
	movq	%rax, %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	callq	rt_list_car@PLT
	movq	%rax, %rdi
	callq	rt_unbox_int@PLT
	movq	%rax, %rcx
	movq	-16(%rbp), %rax
	movq	%rcx, -40(%rbp)
	movq	(%rax), %rdi
	movl	$2, %esi
	callq	rt_coll_drop@PLT
	movq	%rax, %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	callq	rt_list_car@PLT
	movq	%rax, %rdi
	callq	rt_unbox_int@PLT
	movq	%rax, %rcx
	movq	-16(%rbp), %rax
	movq	%rcx, -32(%rbp)
	movq	(%rax), %rdi
	movl	$3, %esi
	callq	rt_coll_drop@PLT
	movq	%rax, %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	callq	rt_list_car@PLT
	movq	%rax, %rdi
	callq	rt_unbox_int@PLT
	movq	-48(%rbp), %rdi
	movq	-40(%rbp), %rsi
	movq	-32(%rbp), %rdx
	movq	%rax, %rcx
	callq	"valid-four-byte-prefix?"
	testb	$1, %al
	jne	.LBB13_9
	jmp	.LBB13_10
.LBB13_7:
	movq	-16(%rbp), %rax
	movq	(%rax), %rdi
	movl	$2, %esi
	callq	rt_coll_drop@PLT
	movq	%rax, %rdi
	callq	rt_coll_is_empty@PLT
	cmpl	$0, %eax
	jne	.LBB13_12
	jmp	.LBB13_13
.LBB13_8:
	movq	-64(%rbp), %rax
	movq	%rax, -56(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB13_42
	jmp	.LBB13_43
.LBB13_9:
	movl	$4, %eax
	movq	%rax, -72(%rbp)
	jmp	.LBB13_11
.LBB13_10:
	movq	-16(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	callq	rt_list_car@PLT
	movq	%rax, %rdi
	callq	rt_unbox_int@PLT
	movq	%rax, %rcx
	movq	-16(%rbp), %rax
	movq	%rcx, -88(%rbp)
	movq	(%rax), %rdi
	movl	$1, %esi
	callq	rt_coll_drop@PLT
	movq	%rax, %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	callq	rt_list_car@PLT
	movq	%rax, %rdi
	callq	rt_unbox_int@PLT
	movq	%rax, %rcx
	movq	-16(%rbp), %rax
	movq	%rcx, -80(%rbp)
	movq	(%rax), %rdi
	movl	$2, %esi
	callq	rt_coll_drop@PLT
	movq	%rax, %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	callq	rt_list_car@PLT
	movq	%rax, %rdi
	callq	rt_unbox_int@PLT
	movq	-88(%rbp), %rdi
	movq	-80(%rbp), %rsi
	movq	%rax, %rdx
	callq	"utf8-prefix-width-three-or-less"
	movq	%rax, -72(%rbp)
.LBB13_11:
	movq	-72(%rbp), %rax
	movq	%rax, -64(%rbp)
	jmp	.LBB13_8
.LBB13_12:
	xorl	%eax, %eax
	movb	%al, -89(%rbp)
	jmp	.LBB13_14
.LBB13_13:
	movb	$1, %al
	movb	%al, -89(%rbp)
	jmp	.LBB13_14
.LBB13_14:
	movb	-89(%rbp), %al
	testb	$1, %al
	jne	.LBB13_15
	jmp	.LBB13_16
.LBB13_15:
	movq	-16(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	callq	rt_list_car@PLT
	movq	%rax, %rdi
	callq	rt_unbox_int@PLT
	movq	%rax, %rcx
	movq	-16(%rbp), %rax
	movq	%rcx, -120(%rbp)
	movq	(%rax), %rdi
	movl	$1, %esi
	callq	rt_coll_drop@PLT
	movq	%rax, %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	callq	rt_list_car@PLT
	movq	%rax, %rdi
	callq	rt_unbox_int@PLT
	movq	%rax, %rcx
	movq	-16(%rbp), %rax
	movq	%rcx, -112(%rbp)
	movq	(%rax), %rdi
	movl	$2, %esi
	callq	rt_coll_drop@PLT
	movq	%rax, %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	callq	rt_list_car@PLT
	movq	%rax, %rdi
	callq	rt_unbox_int@PLT
	movq	-120(%rbp), %rdi
	movq	-112(%rbp), %rsi
	movq	%rax, %rdx
	callq	"utf8-prefix-width-three-or-less"
	movq	%rax, -104(%rbp)
	jmp	.LBB13_17
.LBB13_16:
	movq	-16(%rbp), %rax
	movq	(%rax), %rdi
	movl	$1, %esi
	callq	rt_coll_drop@PLT
	movq	%rax, %rdi
	callq	rt_coll_is_empty@PLT
	cmpl	$0, %eax
	jne	.LBB13_18
	jmp	.LBB13_19
.LBB13_17:
	movq	-104(%rbp), %rax
	movq	%rax, -64(%rbp)
	jmp	.LBB13_8
.LBB13_18:
	xorl	%eax, %eax
	movb	%al, -121(%rbp)
	jmp	.LBB13_20
.LBB13_19:
	movb	$1, %al
	movb	%al, -121(%rbp)
	jmp	.LBB13_20
.LBB13_20:
	movb	-121(%rbp), %al
	testb	$1, %al
	jne	.LBB13_21
	jmp	.LBB13_22
.LBB13_21:
	movq	-16(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	callq	rt_list_car@PLT
	movq	%rax, %rdi
	callq	rt_unbox_int@PLT
	movq	%rax, %rcx
	movq	-16(%rbp), %rax
	movq	%rcx, -136(%rbp)
	movq	(%rax), %rdi
	movl	$1, %esi
	callq	rt_coll_drop@PLT
	movq	%rax, %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	callq	rt_list_car@PLT
	movq	%rax, %rdi
	callq	rt_unbox_int@PLT
	movq	-136(%rbp), %rdi
	movq	%rax, %rsi
	callq	"valid-two-byte-prefix?"
	testb	$1, %al
	jne	.LBB13_24
	jmp	.LBB13_25
.LBB13_22:
	movq	-16(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_coll_is_empty@PLT
	cmpl	$0, %eax
	jne	.LBB13_30
	jmp	.LBB13_31
.LBB13_23:
	movq	-144(%rbp), %rax
	movq	%rax, -104(%rbp)
	jmp	.LBB13_17
.LBB13_24:
	movl	$2, %eax
	movq	%rax, -152(%rbp)
	jmp	.LBB13_26
.LBB13_25:
	movq	-16(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	callq	rt_list_car@PLT
	movq	%rax, %rdi
	callq	rt_unbox_int@PLT
	cmpq	$127, %rax
	jle	.LBB13_27
	jmp	.LBB13_28
.LBB13_26:
	movq	-152(%rbp), %rax
	movq	%rax, -144(%rbp)
	jmp	.LBB13_23
.LBB13_27:
	movl	$1, %eax
	movq	%rax, -160(%rbp)
	jmp	.LBB13_29
.LBB13_28:
	xorl	%eax, %eax
	movq	%rax, -160(%rbp)
	jmp	.LBB13_29
.LBB13_29:
	movq	-160(%rbp), %rax
	movq	%rax, -152(%rbp)
	jmp	.LBB13_26
.LBB13_30:
	xorl	%eax, %eax
	movb	%al, -161(%rbp)
	jmp	.LBB13_32
.LBB13_31:
	movb	$1, %al
	movb	%al, -161(%rbp)
	jmp	.LBB13_32
.LBB13_32:
	movb	-161(%rbp), %al
	testb	$1, %al
	jne	.LBB13_33
	jmp	.LBB13_34
.LBB13_33:
	movq	-16(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	callq	rt_list_car@PLT
	movq	%rax, %rdi
	callq	rt_unbox_int@PLT
	cmpq	$127, %rax
	jle	.LBB13_36
	jmp	.LBB13_37
.LBB13_34:
	movq	-16(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_coll_is_empty@PLT
	cmpl	$0, %eax
	jne	.LBB13_39
	jmp	.LBB13_40
.LBB13_35:
	movq	-176(%rbp), %rax
	movq	%rax, -144(%rbp)
	jmp	.LBB13_23
.LBB13_36:
	movl	$1, %eax
	movq	%rax, -184(%rbp)
	jmp	.LBB13_38
.LBB13_37:
	xorl	%eax, %eax
	movq	%rax, -184(%rbp)
	jmp	.LBB13_38
.LBB13_38:
	movq	-184(%rbp), %rax
	movq	%rax, -176(%rbp)
	jmp	.LBB13_35
.LBB13_39:
	jmp	.LBB13_41
.LBB13_40:
	leaq	.Lerr_file.24(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.23(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB13_41:
	xorl	%eax, %eax
	movq	%rax, -176(%rbp)
	jmp	.LBB13_35
.LBB13_42:
	callq	rt_profile_call_exit@PLT
.LBB13_43:
	movq	-56(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end13:
	.size	"Text_Unicode__utf8-prefix-width", .Lfunc_end13-"Text_Unicode__utf8-prefix-width"
	.cfi_endproc

	.globl	"Text_Unicode__bytes-prefix-to-text"
	.prefalign	4, .Lfunc_end14, nop
	.type	"Text_Unicode__bytes-prefix-to-text",@function
"Text_Unicode__bytes-prefix-to-text":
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
	je	.LBB14_2
	leaq	.Lprofile_name.25(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB14_2:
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
	je	.LBB14_4
	leaq	.L__monad_str_lit.26(%rip), %rax
	movq	%rax, -40(%rbp)
	jmp	.LBB14_5
.LBB14_4:
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_coll_is_empty@PLT
	cmpl	$0, %eax
	jne	.LBB14_6
	jmp	.LBB14_7
.LBB14_5:
	movq	-40(%rbp), %rax
	movq	%rax, -48(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB14_15
	jmp	.LBB14_16
.LBB14_6:
	xorl	%eax, %eax
	movb	%al, -49(%rbp)
	jmp	.LBB14_8
.LBB14_7:
	movb	$1, %al
	movb	%al, -49(%rbp)
	jmp	.LBB14_8
.LBB14_8:
	movb	-49(%rbp), %al
	testb	$1, %al
	jne	.LBB14_9
	jmp	.LBB14_10
.LBB14_9:
	movq	-32(%rbp), %rax
	cmpq	$0, (%rax)
	jle	.LBB14_12
	jmp	.LBB14_13
.LBB14_10:
	leaq	.Lerr_file.29(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.28(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB14_11:
	movq	-64(%rbp), %rax
	movq	%rax, -40(%rbp)
	jmp	.LBB14_5
.LBB14_12:
	leaq	.L__monad_str_lit.27(%rip), %rax
	movq	%rax, -72(%rbp)
	jmp	.LBB14_14
.LBB14_13:
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	callq	rt_list_car@PLT
	movq	%rax, %rdi
	callq	rt_unbox_int@PLT
	movq	%rax, %rdi
	callq	Data_Char__chr@PLT
	movzbl	%al, %edi
	callq	"Text_Format__char->text"@PLT
	movq	-32(%rbp), %rcx
	movq	%rax, %rdx
	movq	-24(%rbp), %rax
	movq	%rdx, -80(%rbp)
	movq	(%rcx), %rcx
	subq	$1, %rcx
	movq	%rcx, -88(%rbp)
	movq	(%rax), %rdi
	movl	$1, %esi
	callq	rt_coll_drop@PLT
	movq	-88(%rbp), %rdi
	movq	%rax, %rsi
	callq	"Text_Unicode__bytes-prefix-to-text"@PLT
	movq	-80(%rbp), %rdi
	movq	%rax, %rsi
	callq	__impl_Semigroup_String_append@PLT
	movq	%rax, -72(%rbp)
.LBB14_14:
	movq	-72(%rbp), %rax
	movq	%rax, -64(%rbp)
	jmp	.LBB14_11
.LBB14_15:
	callq	rt_profile_call_exit@PLT
.LBB14_16:
	movq	-48(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end14:
	.size	"Text_Unicode__bytes-prefix-to-text", .Lfunc_end14-"Text_Unicode__bytes-prefix-to-text"
	.cfi_endproc

	.globl	"Text_Unicode__bytes-prefix->text"
	.prefalign	4, .Lfunc_end15, nop
	.type	"Text_Unicode__bytes-prefix->text",@function
"Text_Unicode__bytes-prefix->text":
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
	je	.LBB15_2
	leaq	.Lprofile_name.30(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB15_2:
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
	callq	"Text_Unicode__bytes-prefix-to-text"@PLT
	movq	%rax, -24(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB15_4
	callq	rt_profile_call_exit@PLT
.LBB15_4:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end15:
	.size	"Text_Unicode__bytes-prefix->text", .Lfunc_end15-"Text_Unicode__bytes-prefix->text"
	.cfi_endproc

	.prefalign	4, .Lfunc_end16, nop
	.type	"continuation-in?",@function
"continuation-in?":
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
	je	.LBB16_2
	leaq	.Lprofile_name.31(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB16_2:
	callq	__monad_live_checkpoint@PLT
	movq	-24(%rbp), %rcx
	movq	-16(%rbp), %rdi
	movq	-8(%rbp), %rsi
	movq	%rsp, %rax
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, -32(%rbp)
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
	callq	"byte-between?"
	testb	$1, %al
	jne	.LBB16_3
	jmp	.LBB16_4
.LBB16_3:
	movq	-32(%rbp), %rax
	movq	(%rax), %rdi
	callq	"Text_Unicode__continuation-byte?"@PLT
	movb	%al, -33(%rbp)
	jmp	.LBB16_5
.LBB16_4:
	xorl	%eax, %eax
	movb	%al, -33(%rbp)
	jmp	.LBB16_5
.LBB16_5:
	movb	-33(%rbp), %al
	movb	%al, -34(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB16_7
	callq	rt_profile_call_exit@PLT
.LBB16_7:
	movb	-34(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end16:
	.size	"continuation-in?", .Lfunc_end16-"continuation-in?"
	.cfi_endproc

	.prefalign	4, .Lfunc_end17, nop
	.type	"two-continuations?",@function
"two-continuations?":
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
	je	.LBB17_2
	leaq	.Lprofile_name.32(%rip), %rdi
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
	addq	$-16, %rcx
	movq	%rcx, -32(%rbp)
	movq	%rcx, %rsp
	movq	%rdx, (%rcx)
	movq	(%rax), %rdi
	callq	"Text_Unicode__continuation-byte?"@PLT
	movb	%al, %cl
	movq	-32(%rbp), %rax
	movb	%cl, -18(%rbp)
	movq	(%rax), %rdi
	callq	"Text_Unicode__continuation-byte?"@PLT
	movb	-18(%rbp), %cl
	movzbl	%cl, %edi
	movzbl	%al, %esi
	callq	"Data_Bool__and?"@PLT
	movb	%al, -17(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB17_4
	callq	rt_profile_call_exit@PLT
.LBB17_4:
	movb	-17(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end17:
	.size	"two-continuations?", .Lfunc_end17-"two-continuations?"
	.cfi_endproc

	.prefalign	4, .Lfunc_end18, nop
	.type	"valid-two-at?",@function
"valid-two-at?":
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
	je	.LBB18_2
	leaq	.Lprofile_name.33(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB18_2:
	callq	__monad_live_checkpoint@PLT
	movq	-24(%rbp), %rcx
	movq	-16(%rbp), %rsi
	movq	-8(%rbp), %rdx
	movq	%rsp, %rax
	movq	%rax, %rdi
	addq	$-16, %rdi
	movq	%rdi, -40(%rbp)
	movq	%rdi, %rsp
	movq	%rcx, -16(%rax)
	movq	%rsp, %rcx
	movq	%rcx, %rax
	addq	$-16, %rax
	movq	%rax, -32(%rbp)
	movq	%rax, %rsp
	movq	%rsi, -16(%rcx)
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, %rsp
	movq	%rdx, (%rcx)
	movq	(%rax), %rax
	addq	$1, %rax
	cmpq	(%rcx), %rax
	jl	.LBB18_4
	xorl	%eax, %eax
	movb	%al, -41(%rbp)
	jmp	.LBB18_5
.LBB18_4:
	movq	-32(%rbp), %rax
	movq	-40(%rbp), %rcx
	movq	(%rcx), %rdi
	movq	(%rax), %rsi
	callq	"byte-at"
	movq	-40(%rbp), %rcx
	movq	%rax, %rsi
	movq	-32(%rbp), %rax
	movq	%rsp, %rdx
	movq	%rdx, %rdi
	addq	$-16, %rdi
	movq	%rdi, -64(%rbp)
	movq	%rdi, %rsp
	movq	%rsi, -16(%rdx)
	movq	(%rcx), %rdi
	movq	(%rax), %rsi
	incq	%rsi
	callq	"byte-at"
	movq	%rax, %rdx
	movq	-64(%rbp), %rax
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -56(%rbp)
	movq	%rcx, %rsp
	movq	%rdx, (%rcx)
	movq	(%rax), %rdi
	movl	$194, %esi
	movl	$223, %edx
	callq	"byte-between?"
	testb	$1, %al
	jne	.LBB18_6
	jmp	.LBB18_7
.LBB18_5:
	movb	-41(%rbp), %al
	movb	%al, -65(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB18_9
	jmp	.LBB18_10
.LBB18_6:
	movq	-56(%rbp), %rax
	movq	(%rax), %rdi
	callq	"Text_Unicode__continuation-byte?"@PLT
	movb	%al, -66(%rbp)
	jmp	.LBB18_8
.LBB18_7:
	xorl	%eax, %eax
	movb	%al, -66(%rbp)
	jmp	.LBB18_8
.LBB18_8:
	movb	-66(%rbp), %al
	movb	%al, -41(%rbp)
	jmp	.LBB18_5
.LBB18_9:
	callq	rt_profile_call_exit@PLT
.LBB18_10:
	movb	-65(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end18:
	.size	"valid-two-at?", .Lfunc_end18-"valid-two-at?"
	.cfi_endproc

	.prefalign	4, .Lfunc_end19, nop
	.type	"valid-three-at?",@function
"valid-three-at?":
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
	je	.LBB19_2
	leaq	.Lprofile_name.34(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB19_2:
	callq	__monad_live_checkpoint@PLT
	movq	-24(%rbp), %rcx
	movq	-16(%rbp), %rsi
	movq	-8(%rbp), %rdx
	movq	%rsp, %rax
	movq	%rax, %rdi
	addq	$-16, %rdi
	movq	%rdi, -40(%rbp)
	movq	%rdi, %rsp
	movq	%rcx, -16(%rax)
	movq	%rsp, %rcx
	movq	%rcx, %rax
	addq	$-16, %rax
	movq	%rax, -32(%rbp)
	movq	%rax, %rsp
	movq	%rsi, -16(%rcx)
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, %rsp
	movq	%rdx, (%rcx)
	movq	(%rax), %rax
	addq	$2, %rax
	cmpq	(%rcx), %rax
	jl	.LBB19_4
	xorl	%eax, %eax
	movb	%al, -41(%rbp)
	jmp	.LBB19_5
.LBB19_4:
	movq	-32(%rbp), %rax
	movq	-40(%rbp), %rcx
	movq	(%rcx), %rdi
	movq	(%rax), %rsi
	callq	"byte-at"
	movq	%rax, %rdi
	callq	rt_value_int@PLT
	movq	%rax, -72(%rbp)
	movl	$224, %edi
	callq	rt_value_int@PLT
	movq	-72(%rbp), %rdi
	movq	%rax, %rcx
	movq	%rcx, -64(%rbp)
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rdi, (%rax)
	movq	%rcx, 8(%rax)
	callq	rt_unbox_int@PLT
	movq	-64(%rbp), %rdi
	movq	%rax, -56(%rbp)
	callq	rt_unbox_int@PLT
	movq	-56(%rbp), %rdi
	movq	%rax, %rsi
	callq	__impl_Eq_Int_eq_x3f@PLT
	testb	$1, %al
	jne	.LBB19_6
	jmp	.LBB19_7
.LBB19_5:
	movb	-41(%rbp), %al
	movb	%al, -73(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB19_18
	jmp	.LBB19_19
.LBB19_6:
	movq	-32(%rbp), %rax
	movq	-40(%rbp), %rcx
	movq	(%rcx), %rdi
	movq	(%rax), %rsi
	addq	$1, %rsi
	callq	"byte-at"
	movq	%rax, %rdi
	movl	$160, %esi
	movl	$191, %edx
	callq	"continuation-in?"
	movq	-40(%rbp), %rcx
	movb	%al, %dl
	movq	-32(%rbp), %rax
	movb	%dl, -75(%rbp)
	movq	(%rcx), %rdi
	movq	(%rax), %rsi
	addq	$2, %rsi
	callq	"byte-at"
	movq	%rax, %rdi
	callq	"Text_Unicode__continuation-byte?"@PLT
	movb	-75(%rbp), %cl
	movzbl	%cl, %edi
	movzbl	%al, %esi
	callq	"Data_Bool__and?"@PLT
	movb	%al, -74(%rbp)
	jmp	.LBB19_8
.LBB19_7:
	movq	-32(%rbp), %rax
	movq	-40(%rbp), %rcx
	movq	(%rcx), %rdi
	movq	(%rax), %rsi
	callq	"byte-at"
	movq	%rax, %rdi
	movl	$225, %esi
	movl	$236, %edx
	callq	"byte-between?"
	testb	$1, %al
	jne	.LBB19_9
	jmp	.LBB19_10
.LBB19_8:
	movb	-74(%rbp), %al
	movb	%al, -41(%rbp)
	jmp	.LBB19_5
.LBB19_9:
	movq	-32(%rbp), %rax
	movq	-40(%rbp), %rcx
	movq	(%rcx), %rdi
	movq	(%rax), %rsi
	addq	$1, %rsi
	callq	"byte-at"
	movq	%rax, %rdi
	callq	"Text_Unicode__continuation-byte?"@PLT
	movq	-40(%rbp), %rcx
	movb	%al, %dl
	movq	-32(%rbp), %rax
	movb	%dl, -77(%rbp)
	movq	(%rcx), %rdi
	movq	(%rax), %rsi
	addq	$2, %rsi
	callq	"byte-at"
	movq	%rax, %rdi
	callq	"Text_Unicode__continuation-byte?"@PLT
	movb	-77(%rbp), %cl
	movzbl	%cl, %edi
	movzbl	%al, %esi
	callq	"Data_Bool__and?"@PLT
	movb	%al, -76(%rbp)
	jmp	.LBB19_11
.LBB19_10:
	movq	-32(%rbp), %rax
	movq	-40(%rbp), %rcx
	movq	(%rcx), %rdi
	movq	(%rax), %rsi
	callq	"byte-at"
	movq	%rax, %rdi
	callq	rt_value_int@PLT
	movq	%rax, -104(%rbp)
	movl	$237, %edi
	callq	rt_value_int@PLT
	movq	-104(%rbp), %rdi
	movq	%rax, %rcx
	movq	%rcx, -96(%rbp)
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rdi, (%rax)
	movq	%rcx, 8(%rax)
	callq	rt_unbox_int@PLT
	movq	-96(%rbp), %rdi
	movq	%rax, -88(%rbp)
	callq	rt_unbox_int@PLT
	movq	-88(%rbp), %rdi
	movq	%rax, %rsi
	callq	__impl_Eq_Int_eq_x3f@PLT
	testb	$1, %al
	jne	.LBB19_12
	jmp	.LBB19_13
.LBB19_11:
	movb	-76(%rbp), %al
	movb	%al, -74(%rbp)
	jmp	.LBB19_8
.LBB19_12:
	movq	-32(%rbp), %rax
	movq	-40(%rbp), %rcx
	movq	(%rcx), %rdi
	movq	(%rax), %rsi
	addq	$1, %rsi
	callq	"byte-at"
	movq	%rax, %rdi
	movl	$128, %esi
	movl	$159, %edx
	callq	"continuation-in?"
	movq	-40(%rbp), %rcx
	movb	%al, %dl
	movq	-32(%rbp), %rax
	movb	%dl, -106(%rbp)
	movq	(%rcx), %rdi
	movq	(%rax), %rsi
	addq	$2, %rsi
	callq	"byte-at"
	movq	%rax, %rdi
	callq	"Text_Unicode__continuation-byte?"@PLT
	movb	-106(%rbp), %cl
	movzbl	%cl, %edi
	movzbl	%al, %esi
	callq	"Data_Bool__and?"@PLT
	movb	%al, -105(%rbp)
	jmp	.LBB19_14
.LBB19_13:
	movq	-32(%rbp), %rax
	movq	-40(%rbp), %rcx
	movq	(%rcx), %rdi
	movq	(%rax), %rsi
	callq	"byte-at"
	movq	%rax, %rdi
	movl	$238, %esi
	movl	$239, %edx
	callq	"byte-between?"
	testb	$1, %al
	jne	.LBB19_15
	jmp	.LBB19_16
.LBB19_14:
	movb	-105(%rbp), %al
	movb	%al, -76(%rbp)
	jmp	.LBB19_11
.LBB19_15:
	movq	-32(%rbp), %rax
	movq	-40(%rbp), %rcx
	movq	(%rcx), %rdi
	movq	(%rax), %rsi
	addq	$1, %rsi
	callq	"byte-at"
	movq	%rax, %rdi
	callq	"Text_Unicode__continuation-byte?"@PLT
	movq	-40(%rbp), %rcx
	movb	%al, %dl
	movq	-32(%rbp), %rax
	movb	%dl, -108(%rbp)
	movq	(%rcx), %rdi
	movq	(%rax), %rsi
	addq	$2, %rsi
	callq	"byte-at"
	movq	%rax, %rdi
	callq	"Text_Unicode__continuation-byte?"@PLT
	movb	-108(%rbp), %cl
	movzbl	%cl, %edi
	movzbl	%al, %esi
	callq	"Data_Bool__and?"@PLT
	movb	%al, -107(%rbp)
	jmp	.LBB19_17
.LBB19_16:
	xorl	%eax, %eax
	movb	%al, -107(%rbp)
	jmp	.LBB19_17
.LBB19_17:
	movb	-107(%rbp), %al
	movb	%al, -105(%rbp)
	jmp	.LBB19_14
.LBB19_18:
	callq	rt_profile_call_exit@PLT
.LBB19_19:
	movb	-73(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end19:
	.size	"valid-three-at?", .Lfunc_end19-"valid-three-at?"
	.cfi_endproc

	.prefalign	4, .Lfunc_end20, nop
	.type	"valid-four-at?",@function
"valid-four-at?":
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
	je	.LBB20_2
	leaq	.Lprofile_name.35(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB20_2:
	callq	__monad_live_checkpoint@PLT
	movq	-24(%rbp), %rcx
	movq	-16(%rbp), %rsi
	movq	-8(%rbp), %rdx
	movq	%rsp, %rax
	movq	%rax, %rdi
	addq	$-16, %rdi
	movq	%rdi, -40(%rbp)
	movq	%rdi, %rsp
	movq	%rcx, -16(%rax)
	movq	%rsp, %rcx
	movq	%rcx, %rax
	addq	$-16, %rax
	movq	%rax, -32(%rbp)
	movq	%rax, %rsp
	movq	%rsi, -16(%rcx)
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, %rsp
	movq	%rdx, (%rcx)
	movq	(%rax), %rax
	addq	$3, %rax
	cmpq	(%rcx), %rax
	jl	.LBB20_4
	xorl	%eax, %eax
	movb	%al, -41(%rbp)
	jmp	.LBB20_5
.LBB20_4:
	movq	-32(%rbp), %rax
	movq	-40(%rbp), %rcx
	movq	(%rcx), %rdi
	movq	(%rax), %rsi
	callq	"byte-at"
	movq	%rax, %rdi
	callq	rt_value_int@PLT
	movq	%rax, -72(%rbp)
	movl	$240, %edi
	callq	rt_value_int@PLT
	movq	-72(%rbp), %rdi
	movq	%rax, %rcx
	movq	%rcx, -64(%rbp)
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rdi, (%rax)
	movq	%rcx, 8(%rax)
	callq	rt_unbox_int@PLT
	movq	-64(%rbp), %rdi
	movq	%rax, -56(%rbp)
	callq	rt_unbox_int@PLT
	movq	-56(%rbp), %rdi
	movq	%rax, %rsi
	callq	__impl_Eq_Int_eq_x3f@PLT
	testb	$1, %al
	jne	.LBB20_6
	jmp	.LBB20_7
.LBB20_5:
	movb	-41(%rbp), %al
	movb	%al, -73(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB20_15
	jmp	.LBB20_16
.LBB20_6:
	movq	-32(%rbp), %rax
	movq	-40(%rbp), %rcx
	movq	(%rcx), %rdi
	movq	(%rax), %rsi
	addq	$1, %rsi
	callq	"byte-at"
	movq	%rax, %rdi
	movl	$144, %esi
	movl	$191, %edx
	callq	"continuation-in?"
	movq	-40(%rbp), %rcx
	movb	%al, %dl
	movq	-32(%rbp), %rax
	movb	%dl, -75(%rbp)
	movq	(%rcx), %rdi
	movq	(%rax), %rsi
	addq	$2, %rsi
	callq	"byte-at"
	movq	-40(%rbp), %rcx
	movq	%rax, %rdx
	movq	-32(%rbp), %rax
	movq	%rdx, -88(%rbp)
	movq	(%rcx), %rdi
	movq	(%rax), %rsi
	addq	$3, %rsi
	callq	"byte-at"
	movq	-88(%rbp), %rdi
	movq	%rax, %rsi
	callq	"two-continuations?"
	movb	-75(%rbp), %cl
	movzbl	%cl, %edi
	movzbl	%al, %esi
	callq	"Data_Bool__and?"@PLT
	movb	%al, -74(%rbp)
	jmp	.LBB20_8
.LBB20_7:
	movq	-32(%rbp), %rax
	movq	-40(%rbp), %rcx
	movq	(%rcx), %rdi
	movq	(%rax), %rsi
	callq	"byte-at"
	movq	%rax, %rdi
	movl	$241, %esi
	movl	$243, %edx
	callq	"byte-between?"
	testb	$1, %al
	jne	.LBB20_9
	jmp	.LBB20_10
.LBB20_8:
	movb	-74(%rbp), %al
	movb	%al, -41(%rbp)
	jmp	.LBB20_5
.LBB20_9:
	movq	-32(%rbp), %rax
	movq	-40(%rbp), %rcx
	movq	(%rcx), %rdi
	movq	(%rax), %rsi
	addq	$1, %rsi
	callq	"byte-at"
	movq	%rax, %rdi
	callq	"Text_Unicode__continuation-byte?"@PLT
	movq	-40(%rbp), %rcx
	movb	%al, %dl
	movq	-32(%rbp), %rax
	movb	%dl, -90(%rbp)
	movq	(%rcx), %rdi
	movq	(%rax), %rsi
	addq	$2, %rsi
	callq	"byte-at"
	movq	-40(%rbp), %rcx
	movq	%rax, %rdx
	movq	-32(%rbp), %rax
	movq	%rdx, -104(%rbp)
	movq	(%rcx), %rdi
	movq	(%rax), %rsi
	addq	$3, %rsi
	callq	"byte-at"
	movq	-104(%rbp), %rdi
	movq	%rax, %rsi
	callq	"two-continuations?"
	movb	-90(%rbp), %cl
	movzbl	%cl, %edi
	movzbl	%al, %esi
	callq	"Data_Bool__and?"@PLT
	movb	%al, -89(%rbp)
	jmp	.LBB20_11
.LBB20_10:
	movq	-32(%rbp), %rax
	movq	-40(%rbp), %rcx
	movq	(%rcx), %rdi
	movq	(%rax), %rsi
	callq	"byte-at"
	subq	$244, %rax
	je	.LBB20_14
	jmp	.LBB20_12
.LBB20_11:
	movb	-89(%rbp), %al
	movb	%al, -74(%rbp)
	jmp	.LBB20_8
.LBB20_12:
	xorl	%eax, %eax
	movb	%al, -105(%rbp)
	jmp	.LBB20_13
.LBB20_13:
	movb	-105(%rbp), %al
	movb	%al, -89(%rbp)
	jmp	.LBB20_11
.LBB20_14:
	movq	-32(%rbp), %rax
	movq	-40(%rbp), %rcx
	movq	(%rcx), %rdi
	movq	(%rax), %rsi
	addq	$1, %rsi
	callq	"byte-at"
	movq	%rax, %rdi
	movl	$128, %esi
	movl	$143, %edx
	callq	"continuation-in?"
	movq	-40(%rbp), %rcx
	movb	%al, %dl
	movq	-32(%rbp), %rax
	movb	%dl, -106(%rbp)
	movq	(%rcx), %rdi
	movq	(%rax), %rsi
	addq	$2, %rsi
	callq	"byte-at"
	movq	-40(%rbp), %rcx
	movq	%rax, %rdx
	movq	-32(%rbp), %rax
	movq	%rdx, -120(%rbp)
	movq	(%rcx), %rdi
	movq	(%rax), %rsi
	addq	$3, %rsi
	callq	"byte-at"
	movq	-120(%rbp), %rdi
	movq	%rax, %rsi
	callq	"two-continuations?"
	movb	-106(%rbp), %cl
	movzbl	%cl, %edi
	movzbl	%al, %esi
	callq	"Data_Bool__and?"@PLT
	movb	%al, -105(%rbp)
	jmp	.LBB20_13
.LBB20_15:
	callq	rt_profile_call_exit@PLT
.LBB20_16:
	movb	-73(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end20:
	.size	"valid-four-at?", .Lfunc_end20-"valid-four-at?"
	.cfi_endproc

	.prefalign	4, .Lfunc_end21, nop
	.type	"utf8-width-at",@function
"utf8-width-at":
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
	je	.LBB21_2
	leaq	.Lprofile_name.36(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB21_2:
	callq	__monad_live_checkpoint@PLT
	movq	-24(%rbp), %rcx
	movq	-16(%rbp), %rsi
	movq	-8(%rbp), %rdx
	movq	%rsp, %rax
	movq	%rax, %rdi
	addq	$-16, %rdi
	movq	%rdi, -48(%rbp)
	movq	%rdi, %rsp
	movq	%rcx, -16(%rax)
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
	cmpq	(%rcx), %rax
	jl	.LBB21_4
	xorl	%eax, %eax
	movq	%rax, -56(%rbp)
	jmp	.LBB21_5
.LBB21_4:
	movq	-40(%rbp), %rax
	movq	-48(%rbp), %rcx
	movq	(%rcx), %rdi
	movq	(%rax), %rsi
	callq	"byte-at"
	movq	%rax, %rdi
	callq	"Text_Unicode__ascii-byte?"@PLT
	testb	$1, %al
	jne	.LBB21_6
	jmp	.LBB21_7
.LBB21_5:
	movq	-56(%rbp), %rax
	movq	%rax, -64(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB21_18
	jmp	.LBB21_19
.LBB21_6:
	movl	$1, %eax
	movq	%rax, -72(%rbp)
	jmp	.LBB21_8
.LBB21_7:
	movq	-32(%rbp), %rax
	movq	-40(%rbp), %rcx
	movq	-48(%rbp), %rdx
	movq	(%rdx), %rdi
	movq	(%rcx), %rsi
	movq	(%rax), %rdx
	callq	"valid-two-at?"
	testb	$1, %al
	jne	.LBB21_9
	jmp	.LBB21_10
.LBB21_8:
	movq	-72(%rbp), %rax
	movq	%rax, -56(%rbp)
	jmp	.LBB21_5
.LBB21_9:
	movl	$2, %eax
	movq	%rax, -80(%rbp)
	jmp	.LBB21_11
.LBB21_10:
	movq	-32(%rbp), %rax
	movq	-40(%rbp), %rcx
	movq	-48(%rbp), %rdx
	movq	(%rdx), %rdi
	movq	(%rcx), %rsi
	movq	(%rax), %rdx
	callq	"valid-three-at?"
	testb	$1, %al
	jne	.LBB21_12
	jmp	.LBB21_13
.LBB21_11:
	movq	-80(%rbp), %rax
	movq	%rax, -72(%rbp)
	jmp	.LBB21_8
.LBB21_12:
	movl	$3, %eax
	movq	%rax, -88(%rbp)
	jmp	.LBB21_14
.LBB21_13:
	movq	-32(%rbp), %rax
	movq	-40(%rbp), %rcx
	movq	-48(%rbp), %rdx
	movq	(%rdx), %rdi
	movq	(%rcx), %rsi
	movq	(%rax), %rdx
	callq	"valid-four-at?"
	testb	$1, %al
	jne	.LBB21_15
	jmp	.LBB21_16
.LBB21_14:
	movq	-88(%rbp), %rax
	movq	%rax, -80(%rbp)
	jmp	.LBB21_11
.LBB21_15:
	movl	$4, %eax
	movq	%rax, -96(%rbp)
	jmp	.LBB21_17
.LBB21_16:
	xorl	%eax, %eax
	movq	%rax, -96(%rbp)
	jmp	.LBB21_17
.LBB21_17:
	movq	-96(%rbp), %rax
	movq	%rax, -88(%rbp)
	jmp	.LBB21_14
.LBB21_18:
	callq	rt_profile_call_exit@PLT
.LBB21_19:
	movq	-64(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end21:
	.size	"utf8-width-at", .Lfunc_end21-"utf8-width-at"
	.cfi_endproc

	.prefalign	4, .Lfunc_end22, nop
	.type	"valid-utf8-from?",@function
"valid-utf8-from?":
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
	je	.LBB22_2
	leaq	.Lprofile_name.37(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB22_2:
	callq	__monad_live_checkpoint@PLT
	movq	-24(%rbp), %rcx
	movq	-16(%rbp), %rsi
	movq	-8(%rbp), %rdx
	movq	%rsp, %rax
	movq	%rax, %rdi
	addq	$-16, %rdi
	movq	%rdi, -48(%rbp)
	movq	%rdi, %rsp
	movq	%rcx, -16(%rax)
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
	cmpq	(%rcx), %rax
	jl	.LBB22_4
	movb	$1, %al
	movb	%al, -49(%rbp)
	jmp	.LBB22_5
.LBB22_4:
	movq	-32(%rbp), %rax
	movq	-40(%rbp), %rcx
	movq	-48(%rbp), %rdx
	movq	(%rdx), %rdi
	movq	(%rcx), %rsi
	movq	(%rax), %rdx
	callq	"utf8-width-at"
	movq	%rax, %rcx
	movq	%rsp, %rax
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, -64(%rbp)
	movq	%rdx, %rsp
	movq	%rcx, -16(%rax)
	movq	-16(%rax), %rax
	testq	%rax, %rax
	je	.LBB22_8
	jmp	.LBB22_6
.LBB22_5:
	movb	-49(%rbp), %al
	movb	%al, -65(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB22_9
	jmp	.LBB22_10
.LBB22_6:
	movq	-32(%rbp), %rax
	movq	-64(%rbp), %rcx
	movq	-40(%rbp), %rdx
	movq	-48(%rbp), %rsi
	movq	(%rsi), %rdi
	movq	(%rdx), %rsi
	addq	(%rcx), %rsi
	movq	(%rax), %rdx
	callq	"valid-utf8-from?"
	movb	%al, -66(%rbp)
.LBB22_7:
	movb	-66(%rbp), %al
	movb	%al, -49(%rbp)
	jmp	.LBB22_5
.LBB22_8:
	xorl	%eax, %eax
	movb	%al, -66(%rbp)
	jmp	.LBB22_7
.LBB22_9:
	callq	rt_profile_call_exit@PLT
.LBB22_10:
	movb	-65(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end22:
	.size	"valid-utf8-from?", .Lfunc_end22-"valid-utf8-from?"
	.cfi_endproc

	.globl	"Text_Unicode__valid-utf8?"
	.prefalign	4, .Lfunc_end23, nop
	.type	"Text_Unicode__valid-utf8?",@function
"Text_Unicode__valid-utf8?":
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
	je	.LBB23_2
	leaq	.Lprofile_name.38(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB23_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	movq	(%rax), %rcx
	movq	%rcx, -24(%rbp)
	movq	(%rax), %rdi
	callq	"Text_Unicode__byte-count"@PLT
	movq	-24(%rbp), %rdi
	movq	%rax, %rdx
	xorl	%eax, %eax
	movl	%eax, %esi
	callq	"valid-utf8-from?"
	movb	%al, -9(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB23_4
	callq	rt_profile_call_exit@PLT
.LBB23_4:
	movb	-9(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end23:
	.size	"Text_Unicode__valid-utf8?", .Lfunc_end23-"Text_Unicode__valid-utf8?"
	.cfi_endproc

	.prefalign	4, .Lfunc_end24, nop
	.type	"byte-text",@function
"byte-text":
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
	je	.LBB24_2
	leaq	.Lprofile_name.39(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB24_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	movq	(%rax), %rdi
	callq	Data_Char__chr@PLT
	movzbl	%al, %edi
	callq	"Text_Format__char->text"@PLT
	movq	%rax, -16(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB24_4
	callq	rt_profile_call_exit@PLT
.LBB24_4:
	movq	-16(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end24:
	.size	"byte-text", .Lfunc_end24-"byte-text"
	.cfi_endproc

	.prefalign	4, .Lfunc_end25, nop
	.type	"encode-valid-scalar",@function
"encode-valid-scalar":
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
	je	.LBB25_2
	leaq	.Lprofile_name.40(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB25_2:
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
	cmpq	$127, (%rax)
	jg	.LBB25_4
	movq	-16(%rbp), %rax
	movq	(%rax), %rdi
	callq	"byte-text"
	movq	%rax, -24(%rbp)
	jmp	.LBB25_5
.LBB25_4:
	movq	-16(%rbp), %rax
	cmpq	$2047, (%rax)
	jle	.LBB25_6
	jmp	.LBB25_7
.LBB25_5:
	movq	-24(%rbp), %rax
	movq	%rax, -32(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB25_12
	jmp	.LBB25_13
.LBB25_6:
	movq	-16(%rbp), %rax
	movq	(%rax), %rax
	movl	$64, %ecx
	cqto
	idivq	%rcx
	movq	%rax, %rdi
	addq	$192, %rdi
	callq	"byte-text"
	movq	%rax, %rcx
	movq	-16(%rbp), %rax
	movq	%rcx, -48(%rbp)
	movq	(%rax), %rax
	movl	$64, %ecx
	cqto
	idivq	%rcx
	movq	%rdx, %rdi
	addq	$128, %rdi
	callq	"byte-text"
	movq	-48(%rbp), %rdi
	movq	%rax, %rsi
	callq	__impl_Semigroup_String_append@PLT
	movq	%rax, -40(%rbp)
	jmp	.LBB25_8
.LBB25_7:
	movq	-16(%rbp), %rax
	cmpq	$65535, (%rax)
	jle	.LBB25_9
	jmp	.LBB25_10
.LBB25_8:
	movq	-40(%rbp), %rax
	movq	%rax, -24(%rbp)
	jmp	.LBB25_5
.LBB25_9:
	movq	-16(%rbp), %rax
	movq	(%rax), %rax
	movl	$4096, %ecx
	cqto
	idivq	%rcx
	movq	%rax, %rdi
	addq	$224, %rdi
	callq	"byte-text"
	movq	%rax, %rcx
	movq	-16(%rbp), %rax
	movq	%rcx, -72(%rbp)
	movq	(%rax), %rax
	movl	$64, %ecx
	cqto
	idivq	%rcx
	movl	$64, %ecx
	cqto
	idivq	%rcx
	movq	%rdx, %rdi
	addq	$128, %rdi
	callq	"byte-text"
	movq	-72(%rbp), %rdi
	movq	%rax, %rsi
	callq	__impl_Semigroup_String_append@PLT
	movq	%rax, %rcx
	movq	-16(%rbp), %rax
	movq	%rcx, -64(%rbp)
	movq	(%rax), %rax
	movl	$64, %ecx
	cqto
	idivq	%rcx
	movq	%rdx, %rdi
	addq	$128, %rdi
	callq	"byte-text"
	movq	-64(%rbp), %rdi
	movq	%rax, %rsi
	callq	__impl_Semigroup_String_append@PLT
	movq	%rax, -56(%rbp)
	jmp	.LBB25_11
.LBB25_10:
	movq	-16(%rbp), %rax
	movq	(%rax), %rax
	movl	$262144, %ecx
	cqto
	idivq	%rcx
	movq	%rax, %rdi
	addq	$240, %rdi
	callq	"byte-text"
	movq	%rax, %rcx
	movq	-16(%rbp), %rax
	movq	%rcx, -96(%rbp)
	movq	(%rax), %rax
	movl	$4096, %ecx
	cqto
	idivq	%rcx
	movl	$64, %ecx
	cqto
	idivq	%rcx
	movq	%rdx, %rdi
	addq	$128, %rdi
	callq	"byte-text"
	movq	-96(%rbp), %rdi
	movq	%rax, %rsi
	callq	__impl_Semigroup_String_append@PLT
	movq	%rax, %rcx
	movq	-16(%rbp), %rax
	movq	%rcx, -88(%rbp)
	movq	(%rax), %rax
	movl	$64, %ecx
	cqto
	idivq	%rcx
	movl	$64, %ecx
	cqto
	idivq	%rcx
	movq	%rdx, %rdi
	addq	$128, %rdi
	callq	"byte-text"
	movq	-88(%rbp), %rdi
	movq	%rax, %rsi
	callq	__impl_Semigroup_String_append@PLT
	movq	%rax, %rcx
	movq	-16(%rbp), %rax
	movq	%rcx, -80(%rbp)
	movq	(%rax), %rax
	movl	$64, %ecx
	cqto
	idivq	%rcx
	movq	%rdx, %rdi
	addq	$128, %rdi
	callq	"byte-text"
	movq	-80(%rbp), %rdi
	movq	%rax, %rsi
	callq	__impl_Semigroup_String_append@PLT
	movq	%rax, -56(%rbp)
.LBB25_11:
	movq	-56(%rbp), %rax
	movq	%rax, -40(%rbp)
	jmp	.LBB25_8
.LBB25_12:
	callq	rt_profile_call_exit@PLT
.LBB25_13:
	movq	-32(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end25:
	.size	"encode-valid-scalar", .Lfunc_end25-"encode-valid-scalar"
	.cfi_endproc

	.globl	"Text_Unicode__encode-unicode-scalar"
	.prefalign	4, .Lfunc_end26, nop
	.type	"Text_Unicode__encode-unicode-scalar",@function
"Text_Unicode__encode-unicode-scalar":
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
	je	.LBB26_2
	leaq	.Lprofile_name.41(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB26_2:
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
	je	.LBB26_5
	jmp	.LBB26_3
.LBB26_3:
	leaq	.Lerr_file.43(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.42(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB26_4:
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB26_6
	jmp	.LBB26_7
.LBB26_5:
	movq	-16(%rbp), %rax
	movq	(%rax), %rdi
	callq	Text_Unicode____field_UnicodeScalarValue_0@PLT
	movq	%rax, %rdi
	callq	"encode-valid-scalar"
	movq	%rax, -24(%rbp)
	jmp	.LBB26_4
.LBB26_6:
	callq	rt_profile_call_exit@PLT
.LBB26_7:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end26:
	.size	"Text_Unicode__encode-unicode-scalar", .Lfunc_end26-"Text_Unicode__encode-unicode-scalar"
	.cfi_endproc

	.globl	"Text_Unicode__encode-scalar-result"
	.prefalign	4, .Lfunc_end27, nop
	.type	"Text_Unicode__encode-scalar-result",@function
"Text_Unicode__encode-scalar-result":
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
	leaq	.Lprofile_name.44(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB27_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	movq	(%rax), %rdi
	callq	"Text_Unicode__unicode-scalar"@PLT
	movq	%rax, %rdi
	callq	"encode-scalar-result-from"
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
	.size	"Text_Unicode__encode-scalar-result", .Lfunc_end27-"Text_Unicode__encode-scalar-result"
	.cfi_endproc

	.prefalign	4, .Lfunc_end28, nop
	.type	"encode-scalar-result-from",@function
"encode-scalar-result-from":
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
	je	.LBB28_2
	leaq	.Lprofile_name.45(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB28_2:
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
	je	.LBB28_5
	jmp	.LBB28_9
.LBB28_9:
	movq	-16(%rbp), %rax
	subq	$1, %rax
	je	.LBB28_6
	jmp	.LBB28_3
.LBB28_3:
	leaq	.Lerr_file.47(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.46(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB28_4:
	movq	-40(%rbp), %rax
	movq	%rax, -32(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB28_7
	jmp	.LBB28_8
.LBB28_5:
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	callq	Data_Either____field_Left_0@PLT
	movq	%rax, %rdi
	callq	rt_unbox_opaque@PLT
	movq	%rax, %rdi
	callq	Data_Either__Left@PLT
	movq	%rax, -40(%rbp)
	jmp	.LBB28_4
.LBB28_6:
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	callq	Data_Either____field_Right_0@PLT
	movq	%rax, %rdi
	callq	rt_unbox_opaque@PLT
	movq	%rax, %rdi
	callq	"Text_Unicode__encode-unicode-scalar"@PLT
	movq	%rax, %rdi
	callq	rt_value_string@PLT
	movq	%rax, %rdi
	callq	Data_Either__Right@PLT
	movq	%rax, -40(%rbp)
	jmp	.LBB28_4
.LBB28_7:
	callq	rt_profile_call_exit@PLT
.LBB28_8:
	movq	-32(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end28:
	.size	"encode-scalar-result-from", .Lfunc_end28-"encode-scalar-result-from"
	.cfi_endproc

	.globl	"Text_Unicode__encode-scalar"
	.prefalign	4, .Lfunc_end29, nop
	.type	"Text_Unicode__encode-scalar",@function
"Text_Unicode__encode-scalar":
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
	je	.LBB29_2
	leaq	.Lprofile_name.48(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB29_2:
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
	movq	(%rax), %rdi
	callq	"Text_Unicode__valid-scalar?"@PLT
	testb	$1, %al
	jne	.LBB29_3
	jmp	.LBB29_4
.LBB29_3:
	movq	-16(%rbp), %rax
	movq	(%rax), %rdi
	callq	"encode-valid-scalar"
	movq	%rax, -24(%rbp)
	jmp	.LBB29_5
.LBB29_4:
	movq	"Text_Unicode__replacement-scalar"@GOTPCREL(%rip), %rax
	movq	(%rax), %rdi
	callq	"Text_Unicode__encode-unicode-scalar"@PLT
	movq	%rax, -24(%rbp)
.LBB29_5:
	movq	-24(%rbp), %rax
	movq	%rax, -32(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB29_7
	callq	rt_profile_call_exit@PLT
.LBB29_7:
	movq	-32(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end29:
	.size	"Text_Unicode__encode-scalar", .Lfunc_end29-"Text_Unicode__encode-scalar"
	.cfi_endproc

	.globl	"Text_Unicode__scalars->text"
	.prefalign	4, .Lfunc_end30, nop
	.type	"Text_Unicode__scalars->text",@function
"Text_Unicode__scalars->text":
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
	je	.LBB30_2
	leaq	.Lprofile_name.49(%rip), %rdi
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
	leaq	.L__monad_str_lit.50(%rip), %rax
	movq	%rax, -24(%rbp)
	jmp	.LBB30_5
.LBB30_4:
	movq	-16(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_coll_is_empty@PLT
	cmpl	$0, %eax
	jne	.LBB30_6
	jmp	.LBB30_7
.LBB30_5:
	movq	-24(%rbp), %rax
	movq	%rax, -32(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB30_12
	jmp	.LBB30_13
.LBB30_6:
	xorl	%eax, %eax
	movb	%al, -33(%rbp)
	jmp	.LBB30_8
.LBB30_7:
	movb	$1, %al
	movb	%al, -33(%rbp)
	jmp	.LBB30_8
.LBB30_8:
	movb	-33(%rbp), %al
	testb	$1, %al
	jne	.LBB30_9
	jmp	.LBB30_10
.LBB30_9:
	movq	-16(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	callq	rt_list_car@PLT
	movq	%rax, %rdi
	callq	rt_unbox_int@PLT
	movq	%rax, %rdi
	callq	"Text_Unicode__encode-scalar"@PLT
	movq	%rax, %rcx
	movq	-16(%rbp), %rax
	movq	%rcx, -56(%rbp)
	movq	(%rax), %rdi
	movl	$1, %esi
	callq	rt_coll_drop@PLT
	movq	%rax, %rdi
	callq	"Text_Unicode__scalars->text"@PLT
	movq	-56(%rbp), %rdi
	movq	%rax, %rsi
	callq	__impl_Semigroup_String_append@PLT
	movq	%rax, -48(%rbp)
	jmp	.LBB30_11
.LBB30_10:
	leaq	.Lerr_file.52(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.51(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB30_11:
	movq	-48(%rbp), %rax
	movq	%rax, -24(%rbp)
	jmp	.LBB30_5
.LBB30_12:
	callq	rt_profile_call_exit@PLT
.LBB30_13:
	movq	-32(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end30:
	.size	"Text_Unicode__scalars->text", .Lfunc_end30-"Text_Unicode__scalars->text"
	.cfi_endproc

	.globl	"Text_Unicode__scalars->text-result"
	.prefalign	4, .Lfunc_end31, nop
	.type	"Text_Unicode__scalars->text-result",@function
"Text_Unicode__scalars->text-result":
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
	je	.LBB31_2
	leaq	.Lprofile_name.53(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB31_2:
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
	je	.LBB31_4
	leaq	.L__monad_str_lit.54(%rip), %rdi
	callq	rt_value_string@PLT
	movq	%rax, %rdi
	callq	Data_Either__Right@PLT
	movq	%rax, -24(%rbp)
	jmp	.LBB31_5
.LBB31_4:
	movq	-16(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_coll_is_empty@PLT
	cmpl	$0, %eax
	jne	.LBB31_6
	jmp	.LBB31_7
.LBB31_5:
	movq	-24(%rbp), %rax
	movq	%rax, -32(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB31_12
	jmp	.LBB31_13
.LBB31_6:
	xorl	%eax, %eax
	movb	%al, -33(%rbp)
	jmp	.LBB31_8
.LBB31_7:
	movb	$1, %al
	movb	%al, -33(%rbp)
	jmp	.LBB31_8
.LBB31_8:
	movb	-33(%rbp), %al
	testb	$1, %al
	jne	.LBB31_9
	jmp	.LBB31_10
.LBB31_9:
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
	callq	"combine-scalar-and-tail"
	movq	%rax, -48(%rbp)
	jmp	.LBB31_11
.LBB31_10:
	leaq	.Lerr_file.56(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.55(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB31_11:
	movq	-48(%rbp), %rax
	movq	%rax, -24(%rbp)
	jmp	.LBB31_5
.LBB31_12:
	callq	rt_profile_call_exit@PLT
.LBB31_13:
	movq	-32(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end31:
	.size	"Text_Unicode__scalars->text-result", .Lfunc_end31-"Text_Unicode__scalars->text-result"
	.cfi_endproc

	.prefalign	4, .Lfunc_end32, nop
	.type	"combine-scalar-and-tail",@function
"combine-scalar-and-tail":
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
	je	.LBB32_2
	leaq	.Lprofile_name.57(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB32_2:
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
	callq	"Text_Unicode__encode-scalar-result"@PLT
	movq	%rax, %rdi
	movq	-32(%rbp), %rax
	movq	(%rax), %rsi
	callq	"combine-encoded-scalar-and-tail"
	movq	%rax, -24(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB32_4
	callq	rt_profile_call_exit@PLT
.LBB32_4:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end32:
	.size	"combine-scalar-and-tail", .Lfunc_end32-"combine-scalar-and-tail"
	.cfi_endproc

	.prefalign	4, .Lfunc_end33, nop
	.type	"combine-encoded-scalar-and-tail",@function
"combine-encoded-scalar-and-tail":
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
	je	.LBB33_2
	leaq	.Lprofile_name.58(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB33_2:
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
	je	.LBB33_5
	jmp	.LBB33_9
.LBB33_9:
	movq	-24(%rbp), %rax
	subq	$1, %rax
	je	.LBB33_6
	jmp	.LBB33_3
.LBB33_3:
	leaq	.Lerr_file.60(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.59(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB33_4:
	movq	-56(%rbp), %rax
	movq	%rax, -48(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB33_7
	jmp	.LBB33_8
.LBB33_5:
	movq	-40(%rbp), %rax
	movq	(%rax), %rdi
	callq	Data_Either____field_Left_0@PLT
	movq	%rax, %rdi
	callq	rt_unbox_opaque@PLT
	movq	%rax, %rdi
	callq	Data_Either__Left@PLT
	movq	%rax, -56(%rbp)
	jmp	.LBB33_4
.LBB33_6:
	movq	-40(%rbp), %rax
	movq	(%rax), %rdi
	callq	Data_Either____field_Right_0@PLT
	movq	%rax, %rcx
	movq	-32(%rbp), %rax
	movq	%rcx, -64(%rbp)
	movq	(%rax), %rdi
	callq	"Text_Unicode__scalars->text-result"@PLT
	movq	-64(%rbp), %rdi
	movq	%rax, %rsi
	callq	"combine-scalar-text-tail"
	movq	%rax, -56(%rbp)
	jmp	.LBB33_4
.LBB33_7:
	callq	rt_profile_call_exit@PLT
.LBB33_8:
	movq	-48(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end33:
	.size	"combine-encoded-scalar-and-tail", .Lfunc_end33-"combine-encoded-scalar-and-tail"
	.cfi_endproc

	.prefalign	4, .Lfunc_end34, nop
	.type	"combine-scalar-text-tail",@function
"combine-scalar-text-tail":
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
	je	.LBB34_2
	leaq	.Lprofile_name.61(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB34_2:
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
	je	.LBB34_5
	jmp	.LBB34_9
.LBB34_9:
	movq	-24(%rbp), %rax
	subq	$1, %rax
	je	.LBB34_6
	jmp	.LBB34_3
.LBB34_3:
	leaq	.Lerr_file.63(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.62(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB34_4:
	movq	-56(%rbp), %rax
	movq	%rax, -48(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB34_7
	jmp	.LBB34_8
.LBB34_5:
	movq	-32(%rbp), %rax
	movq	(%rax), %rdi
	callq	Data_Either____field_Left_0@PLT
	movq	%rax, %rdi
	callq	rt_unbox_opaque@PLT
	movq	%rax, %rdi
	callq	Data_Either__Left@PLT
	movq	%rax, -56(%rbp)
	jmp	.LBB34_4
.LBB34_6:
	movq	-32(%rbp), %rax
	movq	-40(%rbp), %rcx
	movq	(%rcx), %rcx
	movq	%rcx, -64(%rbp)
	movq	(%rax), %rdi
	callq	Data_Either____field_Right_0@PLT
	movq	-64(%rbp), %rdi
	movq	%rax, %rsi
	callq	__impl_Semigroup_String_append@PLT
	movq	%rax, %rdi
	callq	rt_value_string@PLT
	movq	%rax, %rdi
	callq	Data_Either__Right@PLT
	movq	%rax, -56(%rbp)
	jmp	.LBB34_4
.LBB34_7:
	callq	rt_profile_call_exit@PLT
.LBB34_8:
	movq	-48(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end34:
	.size	"combine-scalar-text-tail", .Lfunc_end34-"combine-scalar-text-tail"
	.cfi_endproc

	.prefalign	4, .Lfunc_end35, nop
	.type	"prepend-scalar",@function
"prepend-scalar":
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
	je	.LBB35_2
	leaq	.Lprofile_name.64(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB35_2:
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
	callq	rt_value_int@PLT
	movq	%rax, %rdi
	movq	-32(%rbp), %rax
	movq	(%rax), %rsi
	callq	Sequence__prepend@PLT
	movq	%rax, -24(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB35_4
	callq	rt_profile_call_exit@PLT
.LBB35_4:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end35:
	.size	"prepend-scalar", .Lfunc_end35-"prepend-scalar"
	.cfi_endproc

	.prefalign	4, .Lfunc_end36, nop
	.type	"empty-scalars",@function
"empty-scalars":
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
	leaq	.Lprofile_name.65(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB36_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	callq	rt_list_new@PLT
	movq	%rax, %rdi
	callq	rt_value_list@PLT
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
	.size	"empty-scalars", .Lfunc_end36-"empty-scalars"
	.cfi_endproc

	.prefalign	4, .Lfunc_end37, nop
	.type	"byte-at",@function
"byte-at":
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
	je	.LBB37_2
	leaq	.Lprofile_name.66(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB37_2:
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
	movq	(%rcx), %rcx
	movzbl	(%rax,%rcx), %edi
	callq	Data_Char__ord@PLT
	movq	%rax, -24(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB37_4
	callq	rt_profile_call_exit@PLT
.LBB37_4:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end37:
	.size	"byte-at", .Lfunc_end37-"byte-at"
	.cfi_endproc

	.prefalign	4, .Lfunc_end38, nop
	.type	"decode-two",@function
"decode-two":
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
	leaq	.Lprofile_name.67(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB38_2:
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
	subq	$192, %rax
	shlq	$6, %rax
	movq	(%rcx), %rcx
	subq	$128, %rcx
	addq	%rcx, %rax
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
	.size	"decode-two", .Lfunc_end38-"decode-two"
	.cfi_endproc

	.prefalign	4, .Lfunc_end39, nop
	.type	"decode-three",@function
"decode-three":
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
	je	.LBB39_2
	leaq	.Lprofile_name.68(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB39_2:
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
	movq	(%rax), %rax
	subq	$224, %rax
	shlq	$12, %rax
	movq	(%rdx), %rdx
	subq	$128, %rdx
	shlq	$6, %rdx
	addq	%rdx, %rax
	movq	(%rcx), %rcx
	subq	$128, %rcx
	addq	%rcx, %rax
	movq	%rax, -32(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB39_4
	callq	rt_profile_call_exit@PLT
.LBB39_4:
	movq	-32(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end39:
	.size	"decode-three", .Lfunc_end39-"decode-three"
	.cfi_endproc

	.prefalign	4, .Lfunc_end40, nop
	.type	"decode-four",@function
"decode-four":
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
	je	.LBB40_2
	leaq	.Lprofile_name.69(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB40_2:
	callq	__monad_live_checkpoint@PLT
	movq	-32(%rbp), %rsi
	movq	-24(%rbp), %rdx
	movq	-16(%rbp), %r8
	movq	-8(%rbp), %rdi
	movq	%rsp, %rcx
	movq	%rcx, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rsi, -16(%rcx)
	movq	%rsp, %rcx
	movq	%rcx, %rsi
	addq	$-16, %rsi
	movq	%rsi, %rsp
	movq	%rdx, -16(%rcx)
	movq	%rsp, %rcx
	movq	%rcx, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movq	%r8, -16(%rcx)
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, %rsp
	movq	%rdi, (%rcx)
	movq	(%rax), %rax
	subq	$240, %rax
	shlq	$18, %rax
	movq	(%rsi), %rsi
	subq	$128, %rsi
	shlq	$12, %rsi
	addq	%rsi, %rax
	movq	(%rdx), %rdx
	subq	$128, %rdx
	shlq	$6, %rdx
	addq	%rdx, %rax
	movq	(%rcx), %rcx
	subq	$128, %rcx
	addq	%rcx, %rax
	movq	%rax, -40(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB40_4
	callq	rt_profile_call_exit@PLT
.LBB40_4:
	movq	-40(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end40:
	.size	"decode-four", .Lfunc_end40-"decode-four"
	.cfi_endproc

	.prefalign	4, .Lfunc_end41, nop
	.type	"decode-utf8-from",@function
"decode-utf8-from":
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
	je	.LBB41_2
	leaq	.Lprofile_name.70(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB41_2:
	callq	__monad_live_checkpoint@PLT
	movq	-24(%rbp), %rax
	movq	-16(%rbp), %rcx
	movq	-8(%rbp), %rsi
	movq	%rsp, %rdx
	movq	%rdx, %rdi
	addq	$-16, %rdi
	movq	%rdi, %rsp
	movq	%rax, -16(%rdx)
	movq	%rsp, %rax
	movq	%rax, %rdi
	addq	$-16, %rdi
	movq	%rdi, %rsp
	movq	%rcx, -16(%rax)
	movq	%rsp, %rcx
	movq	%rcx, %rdi
	addq	$-16, %rdi
	movq	%rdi, %rsp
	movq	%rsi, -16(%rcx)
	movq	-16(%rdx), %rsi
	movq	%rsp, %rdx
	movq	%rdx, %rdi
	addq	$-16, %rdi
	movq	%rdi, -48(%rbp)
	movq	%rdi, %rsp
	movq	%rsi, -16(%rdx)
	movq	-16(%rax), %rsi
	movq	%rsp, %rdx
	movq	%rdx, %rax
	addq	$-16, %rax
	movq	%rax, -40(%rbp)
	movq	%rax, %rsp
	movq	%rsi, -16(%rdx)
	movq	-16(%rcx), %rdx
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -32(%rbp)
	movq	%rcx, %rsp
	movq	%rdx, (%rcx)
	movq	(%rax), %rax
	cmpq	(%rcx), %rax
	jl	.LBB41_4
	xorl	%eax, %eax
	movl	%eax, %edi
	callq	"empty-scalars"
	movq	%rax, -56(%rbp)
	jmp	.LBB41_5
.LBB41_4:
	movq	-40(%rbp), %rax
	movq	-48(%rbp), %rcx
	movq	(%rcx), %rdi
	movq	(%rax), %rsi
	callq	"byte-at"
	cmpq	$127, %rax
	jle	.LBB41_6
	jmp	.LBB41_7
.LBB41_5:
	movq	-56(%rbp), %rax
	movq	%rax, -64(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB41_15
	jmp	.LBB41_16
.LBB41_6:
	movq	-40(%rbp), %rax
	movq	-48(%rbp), %rcx
	movq	(%rcx), %rdi
	movq	(%rax), %rsi
	callq	"byte-at"
	movq	-48(%rbp), %rdx
	movq	-40(%rbp), %rcx
	movq	%rax, %rsi
	movq	-32(%rbp), %rax
	movq	%rsi, -80(%rbp)
	movq	(%rdx), %rdi
	movq	(%rcx), %rsi
	addq	$1, %rsi
	movq	(%rax), %rdx
	callq	"decode-utf8-from"
	movq	-80(%rbp), %rdi
	movq	%rax, %rsi
	callq	"prepend-scalar"
	movq	%rax, -72(%rbp)
	jmp	.LBB41_8
.LBB41_7:
	movq	-40(%rbp), %rax
	movq	-48(%rbp), %rcx
	movq	(%rcx), %rdi
	movq	(%rax), %rsi
	callq	"byte-at"
	cmpq	$223, %rax
	jle	.LBB41_9
	jmp	.LBB41_10
.LBB41_8:
	movq	-72(%rbp), %rax
	movq	%rax, -56(%rbp)
	jmp	.LBB41_5
.LBB41_9:
	movq	-40(%rbp), %rax
	movq	-48(%rbp), %rcx
	movq	(%rcx), %rdi
	movq	(%rax), %rsi
	callq	"byte-at"
	movq	-48(%rbp), %rcx
	movq	%rax, %rdx
	movq	-40(%rbp), %rax
	movq	%rdx, -104(%rbp)
	movq	(%rcx), %rdi
	movq	(%rax), %rsi
	addq	$1, %rsi
	callq	"byte-at"
	movq	-104(%rbp), %rdi
	movq	%rax, %rsi
	callq	"decode-two"
	movq	-48(%rbp), %rdx
	movq	-40(%rbp), %rcx
	movq	%rax, %rsi
	movq	-32(%rbp), %rax
	movq	%rsi, -96(%rbp)
	movq	(%rdx), %rdi
	movq	(%rcx), %rsi
	addq	$2, %rsi
	movq	(%rax), %rdx
	callq	"decode-utf8-from"
	movq	-96(%rbp), %rdi
	movq	%rax, %rsi
	callq	"prepend-scalar"
	movq	%rax, -88(%rbp)
	jmp	.LBB41_11
.LBB41_10:
	movq	-40(%rbp), %rax
	movq	-48(%rbp), %rcx
	movq	(%rcx), %rdi
	movq	(%rax), %rsi
	callq	"byte-at"
	cmpq	$239, %rax
	jle	.LBB41_12
	jmp	.LBB41_13
.LBB41_11:
	movq	-88(%rbp), %rax
	movq	%rax, -72(%rbp)
	jmp	.LBB41_8
.LBB41_12:
	movq	-40(%rbp), %rax
	movq	-48(%rbp), %rcx
	movq	(%rcx), %rdi
	movq	(%rax), %rsi
	callq	"byte-at"
	movq	-48(%rbp), %rcx
	movq	%rax, %rdx
	movq	-40(%rbp), %rax
	movq	%rdx, -136(%rbp)
	movq	(%rcx), %rdi
	movq	(%rax), %rsi
	addq	$1, %rsi
	callq	"byte-at"
	movq	-48(%rbp), %rcx
	movq	%rax, %rdx
	movq	-40(%rbp), %rax
	movq	%rdx, -128(%rbp)
	movq	(%rcx), %rdi
	movq	(%rax), %rsi
	addq	$2, %rsi
	callq	"byte-at"
	movq	-136(%rbp), %rdi
	movq	-128(%rbp), %rsi
	movq	%rax, %rdx
	callq	"decode-three"
	movq	-48(%rbp), %rdx
	movq	-40(%rbp), %rcx
	movq	%rax, %rsi
	movq	-32(%rbp), %rax
	movq	%rsi, -120(%rbp)
	movq	(%rdx), %rdi
	movq	(%rcx), %rsi
	addq	$3, %rsi
	movq	(%rax), %rdx
	callq	"decode-utf8-from"
	movq	-120(%rbp), %rdi
	movq	%rax, %rsi
	callq	"prepend-scalar"
	movq	%rax, -112(%rbp)
	jmp	.LBB41_14
.LBB41_13:
	movq	-40(%rbp), %rax
	movq	-48(%rbp), %rcx
	movq	(%rcx), %rdi
	movq	(%rax), %rsi
	callq	"byte-at"
	movq	-48(%rbp), %rcx
	movq	%rax, %rdx
	movq	-40(%rbp), %rax
	movq	%rdx, -168(%rbp)
	movq	(%rcx), %rdi
	movq	(%rax), %rsi
	addq	$1, %rsi
	callq	"byte-at"
	movq	-48(%rbp), %rcx
	movq	%rax, %rdx
	movq	-40(%rbp), %rax
	movq	%rdx, -160(%rbp)
	movq	(%rcx), %rdi
	movq	(%rax), %rsi
	addq	$2, %rsi
	callq	"byte-at"
	movq	-48(%rbp), %rcx
	movq	%rax, %rdx
	movq	-40(%rbp), %rax
	movq	%rdx, -152(%rbp)
	movq	(%rcx), %rdi
	movq	(%rax), %rsi
	addq	$3, %rsi
	callq	"byte-at"
	movq	-168(%rbp), %rdi
	movq	-160(%rbp), %rsi
	movq	-152(%rbp), %rdx
	movq	%rax, %rcx
	callq	"decode-four"
	movq	-48(%rbp), %rdx
	movq	-40(%rbp), %rcx
	movq	%rax, %rsi
	movq	-32(%rbp), %rax
	movq	%rsi, -144(%rbp)
	movq	(%rdx), %rdi
	movq	(%rcx), %rsi
	addq	$4, %rsi
	movq	(%rax), %rdx
	callq	"decode-utf8-from"
	movq	-144(%rbp), %rdi
	movq	%rax, %rsi
	callq	"prepend-scalar"
	movq	%rax, -112(%rbp)
.LBB41_14:
	movq	-112(%rbp), %rax
	movq	%rax, -88(%rbp)
	jmp	.LBB41_11
.LBB41_15:
	callq	rt_profile_call_exit@PLT
.LBB41_16:
	movq	-64(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end41:
	.size	"decode-utf8-from", .Lfunc_end41-"decode-utf8-from"
	.cfi_endproc

	.globl	"Text_Unicode__decode-utf8"
	.prefalign	4, .Lfunc_end42, nop
	.type	"Text_Unicode__decode-utf8",@function
"Text_Unicode__decode-utf8":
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
	je	.LBB42_2
	leaq	.Lprofile_name.71(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB42_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, -16(%rbp)
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	movq	(%rax), %rdi
	callq	"Text_Unicode__valid-utf8?"@PLT
	testb	$1, %al
	jne	.LBB42_3
	jmp	.LBB42_4
.LBB42_3:
	movq	-16(%rbp), %rax
	movq	(%rax), %rcx
	movq	%rcx, -32(%rbp)
	movq	(%rax), %rdi
	callq	"Text_Unicode__byte-count"@PLT
	movq	-32(%rbp), %rdi
	movq	%rax, %rdx
	xorl	%eax, %eax
	movl	%eax, %esi
	callq	"decode-utf8-from"
	movq	%rax, -24(%rbp)
	jmp	.LBB42_5
.LBB42_4:
	leaq	.Lerror_source(%rip), %rdi
	movl	$362, %esi
	movl	$140, %edx
	leaq	.L__monad_str_lit.72(%rip), %rcx
	callq	__monad_runtime_error@PLT
.LBB42_5:
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB42_7
	callq	rt_profile_call_exit@PLT
.LBB42_7:
	movq	-24(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end42:
	.size	"Text_Unicode__decode-utf8", .Lfunc_end42-"Text_Unicode__decode-utf8"
	.cfi_endproc

	.prefalign	4, .Lfunc_end43, nop
	.type	"wrap-unicode-scalars",@function
"wrap-unicode-scalars":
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
	je	.LBB43_2
	leaq	.Lprofile_name.73(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB43_2:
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
	je	.LBB43_4
	movq	-16(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_coll_empty@PLT
	movq	%rax, -24(%rbp)
	jmp	.LBB43_5
.LBB43_4:
	movq	-16(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_coll_is_empty@PLT
	cmpl	$0, %eax
	jne	.LBB43_6
	jmp	.LBB43_7
.LBB43_5:
	movq	-24(%rbp), %rax
	movq	%rax, -32(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB43_12
	jmp	.LBB43_13
.LBB43_6:
	xorl	%eax, %eax
	movb	%al, -33(%rbp)
	jmp	.LBB43_8
.LBB43_7:
	movb	$1, %al
	movb	%al, -33(%rbp)
	jmp	.LBB43_8
.LBB43_8:
	movb	-33(%rbp), %al
	testb	$1, %al
	jne	.LBB43_9
	jmp	.LBB43_10
.LBB43_9:
	movq	-16(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_unbox_list@PLT
	movq	%rax, %rdi
	callq	rt_list_car@PLT
	movq	%rax, %rdi
	callq	rt_unbox_int@PLT
	movq	%rax, %rdi
	callq	Text_Unicode__UnicodeScalarValue@PLT
	movq	%rax, %rdi
	callq	rt_value_opaque@PLT
	movq	%rax, %rcx
	movq	-16(%rbp), %rax
	movq	%rcx, -56(%rbp)
	movq	(%rax), %rdi
	movl	$1, %esi
	callq	rt_coll_drop@PLT
	movq	%rax, %rdi
	callq	"wrap-unicode-scalars"
	movq	-56(%rbp), %rdi
	movq	%rax, %rsi
	callq	Sequence__prepend@PLT
	movq	%rax, -48(%rbp)
	jmp	.LBB43_11
.LBB43_10:
	leaq	.Lerr_file.75(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.74(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB43_11:
	movq	-48(%rbp), %rax
	movq	%rax, -24(%rbp)
	jmp	.LBB43_5
.LBB43_12:
	callq	rt_profile_call_exit@PLT
.LBB43_13:
	movq	-32(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end43:
	.size	"wrap-unicode-scalars", .Lfunc_end43-"wrap-unicode-scalars"
	.cfi_endproc

	.globl	"Text_Unicode__decode-utf8-scalars-result"
	.prefalign	4, .Lfunc_end44, nop
	.type	"Text_Unicode__decode-utf8-scalars-result",@function
"Text_Unicode__decode-utf8-scalars-result":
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
	je	.LBB44_2
	leaq	.Lprofile_name.76(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB44_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, -16(%rbp)
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	movq	(%rax), %rdi
	callq	"Text_Unicode__valid-utf8?"@PLT
	testb	$1, %al
	jne	.LBB44_3
	jmp	.LBB44_4
.LBB44_3:
	movq	-16(%rbp), %rax
	movq	(%rax), %rcx
	movq	%rcx, -32(%rbp)
	movq	(%rax), %rdi
	callq	"Text_Unicode__byte-count"@PLT
	movq	-32(%rbp), %rdi
	movq	%rax, %rdx
	xorl	%eax, %eax
	movl	%eax, %esi
	callq	"decode-utf8-from"
	movq	%rax, %rdi
	callq	"wrap-unicode-scalars"
	movq	%rax, %rdi
	callq	Data_Either__Right@PLT
	movq	%rax, -24(%rbp)
	jmp	.LBB44_5
.LBB44_4:
	callq	Text_Unicode__MalformedUTF8@PLT
	movq	%rax, %rdi
	callq	Data_Either__Left@PLT
	movq	%rax, -24(%rbp)
.LBB44_5:
	movq	-24(%rbp), %rax
	movq	%rax, -40(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB44_7
	callq	rt_profile_call_exit@PLT
.LBB44_7:
	movq	-40(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end44:
	.size	"Text_Unicode__decode-utf8-scalars-result", .Lfunc_end44-"Text_Unicode__decode-utf8-scalars-result"
	.cfi_endproc

	.globl	"Text_Unicode__scalar-count"
	.prefalign	4, .Lfunc_end45, nop
	.type	"Text_Unicode__scalar-count",@function
"Text_Unicode__scalar-count":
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
	je	.LBB45_2
	leaq	.Lprofile_name.77(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB45_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	movq	(%rax), %rdi
	callq	"Text_Unicode__decode-utf8"@PLT
	movq	%rax, %rdi
	callq	Sequence__length@PLT
	movq	%rax, -16(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB45_4
	callq	rt_profile_call_exit@PLT
.LBB45_4:
	movq	-16(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end45:
	.size	"Text_Unicode__scalar-count", .Lfunc_end45-"Text_Unicode__scalar-count"
	.cfi_endproc

	.prefalign	4, .Lfunc_end46, nop
	.type	"combining-scalar?",@function
"combining-scalar?":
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
	je	.LBB46_2
	leaq	.Lprofile_name.78(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB46_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movq	%rcx, -16(%rax)
	movq	-16(%rax), %rax
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -24(%rbp)
	movq	%rcx, %rsp
	movq	%rax, (%rcx)
	xorl	%eax, %eax
	cmpq	$768, (%rcx)
	movb	%al, -9(%rbp)
	jge	.LBB46_4
.LBB46_3:
	movb	-9(%rbp), %al
	testb	$1, %al
	jne	.LBB46_5
	jmp	.LBB46_6
.LBB46_4:
	movq	-24(%rbp), %rax
	cmpq	$879, (%rax)
	setle	%al
	movb	%al, -9(%rbp)
	jmp	.LBB46_3
.LBB46_5:
	movb	$1, %al
	movb	%al, -25(%rbp)
	jmp	.LBB46_7
.LBB46_6:
	movq	-24(%rbp), %rcx
	xorl	%eax, %eax
	cmpq	$6832, (%rcx)
	movb	%al, -26(%rbp)
	jge	.LBB46_9
	jmp	.LBB46_8
.LBB46_7:
	movb	-25(%rbp), %al
	movb	%al, -27(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB46_28
	jmp	.LBB46_29
.LBB46_8:
	movb	-26(%rbp), %al
	testb	$1, %al
	jne	.LBB46_10
	jmp	.LBB46_11
.LBB46_9:
	movq	-24(%rbp), %rax
	cmpq	$6911, (%rax)
	setle	%al
	movb	%al, -26(%rbp)
	jmp	.LBB46_8
.LBB46_10:
	movb	$1, %al
	movb	%al, -28(%rbp)
	jmp	.LBB46_12
.LBB46_11:
	movq	-24(%rbp), %rcx
	xorl	%eax, %eax
	cmpq	$7616, (%rcx)
	movb	%al, -29(%rbp)
	jge	.LBB46_14
	jmp	.LBB46_13
.LBB46_12:
	movb	-28(%rbp), %al
	movb	%al, -25(%rbp)
	jmp	.LBB46_7
.LBB46_13:
	movb	-29(%rbp), %al
	testb	$1, %al
	jne	.LBB46_15
	jmp	.LBB46_16
.LBB46_14:
	movq	-24(%rbp), %rax
	cmpq	$7679, (%rax)
	setle	%al
	movb	%al, -29(%rbp)
	jmp	.LBB46_13
.LBB46_15:
	movb	$1, %al
	movb	%al, -30(%rbp)
	jmp	.LBB46_17
.LBB46_16:
	movq	-24(%rbp), %rcx
	xorl	%eax, %eax
	cmpq	$8400, (%rcx)
	movb	%al, -31(%rbp)
	jge	.LBB46_19
	jmp	.LBB46_18
.LBB46_17:
	movb	-30(%rbp), %al
	movb	%al, -28(%rbp)
	jmp	.LBB46_12
.LBB46_18:
	movb	-31(%rbp), %al
	testb	$1, %al
	jne	.LBB46_20
	jmp	.LBB46_21
.LBB46_19:
	movq	-24(%rbp), %rax
	cmpq	$8447, (%rax)
	setle	%al
	movb	%al, -31(%rbp)
	jmp	.LBB46_18
.LBB46_20:
	movb	$1, %al
	movb	%al, -32(%rbp)
	jmp	.LBB46_22
.LBB46_21:
	movq	-24(%rbp), %rcx
	xorl	%eax, %eax
	cmpq	$65056, (%rcx)
	movb	%al, -33(%rbp)
	jge	.LBB46_24
	jmp	.LBB46_23
.LBB46_22:
	movb	-32(%rbp), %al
	movb	%al, -30(%rbp)
	jmp	.LBB46_17
.LBB46_23:
	movb	-33(%rbp), %al
	testb	$1, %al
	jne	.LBB46_25
	jmp	.LBB46_26
.LBB46_24:
	movq	-24(%rbp), %rax
	cmpq	$65071, (%rax)
	setle	%al
	movb	%al, -33(%rbp)
	jmp	.LBB46_23
.LBB46_25:
	movb	$1, %al
	movb	%al, -34(%rbp)
	jmp	.LBB46_27
.LBB46_26:
	xorl	%eax, %eax
	movb	%al, -34(%rbp)
	jmp	.LBB46_27
.LBB46_27:
	movb	-34(%rbp), %al
	movb	%al, -32(%rbp)
	jmp	.LBB46_22
.LBB46_28:
	callq	rt_profile_call_exit@PLT
.LBB46_29:
	movb	-27(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end46:
	.size	"combining-scalar?", .Lfunc_end46-"combining-scalar?"
	.cfi_endproc

	.prefalign	4, .Lfunc_end47, nop
	.type	"variation-selector?",@function
"variation-selector?":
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
	je	.LBB47_2
	leaq	.Lprofile_name.79(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB47_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movq	%rcx, -16(%rax)
	movq	-16(%rax), %rax
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -24(%rbp)
	movq	%rcx, %rsp
	movq	%rax, (%rcx)
	xorl	%eax, %eax
	cmpq	$65024, (%rcx)
	movb	%al, -9(%rbp)
	jge	.LBB47_4
.LBB47_3:
	movb	-9(%rbp), %al
	testb	$1, %al
	jne	.LBB47_5
	jmp	.LBB47_6
.LBB47_4:
	movq	-24(%rbp), %rax
	cmpq	$65039, (%rax)
	setle	%al
	movb	%al, -9(%rbp)
	jmp	.LBB47_3
.LBB47_5:
	movb	$1, %al
	movb	%al, -25(%rbp)
	jmp	.LBB47_7
.LBB47_6:
	movq	-24(%rbp), %rcx
	xorl	%eax, %eax
	cmpq	$917760, (%rcx)
	movb	%al, -26(%rbp)
	jge	.LBB47_9
	jmp	.LBB47_8
.LBB47_7:
	movb	-25(%rbp), %al
	movb	%al, -27(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB47_13
	jmp	.LBB47_14
.LBB47_8:
	movb	-26(%rbp), %al
	testb	$1, %al
	jne	.LBB47_10
	jmp	.LBB47_11
.LBB47_9:
	movq	-24(%rbp), %rax
	cmpq	$917999, (%rax)
	setle	%al
	movb	%al, -26(%rbp)
	jmp	.LBB47_8
.LBB47_10:
	movb	$1, %al
	movb	%al, -28(%rbp)
	jmp	.LBB47_12
.LBB47_11:
	xorl	%eax, %eax
	movb	%al, -28(%rbp)
	jmp	.LBB47_12
.LBB47_12:
	movb	-28(%rbp), %al
	movb	%al, -25(%rbp)
	jmp	.LBB47_7
.LBB47_13:
	callq	rt_profile_call_exit@PLT
.LBB47_14:
	movb	-27(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end47:
	.size	"variation-selector?", .Lfunc_end47-"variation-selector?"
	.cfi_endproc

	.prefalign	4, .Lfunc_end48, nop
	.type	"regional-indicator?",@function
"regional-indicator?":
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
	je	.LBB48_2
	leaq	.Lprofile_name.80(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB48_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movq	%rcx, -16(%rax)
	movq	-16(%rax), %rax
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -24(%rbp)
	movq	%rcx, %rsp
	movq	%rax, (%rcx)
	xorl	%eax, %eax
	cmpq	$127462, (%rcx)
	movb	%al, -9(%rbp)
	jge	.LBB48_4
.LBB48_3:
	movb	-9(%rbp), %al
	testb	$1, %al
	jne	.LBB48_5
	jmp	.LBB48_6
.LBB48_4:
	movq	-24(%rbp), %rax
	cmpq	$127487, (%rax)
	setle	%al
	movb	%al, -9(%rbp)
	jmp	.LBB48_3
.LBB48_5:
	movb	$1, %al
	movb	%al, -25(%rbp)
	jmp	.LBB48_7
.LBB48_6:
	xorl	%eax, %eax
	movb	%al, -25(%rbp)
	jmp	.LBB48_7
.LBB48_7:
	movb	-25(%rbp), %al
	movb	%al, -26(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB48_9
	callq	rt_profile_call_exit@PLT
.LBB48_9:
	movb	-26(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end48:
	.size	"regional-indicator?", .Lfunc_end48-"regional-indicator?"
	.cfi_endproc

	.prefalign	4, .Lfunc_end49, nop
	.type	"hangul-l?",@function
"hangul-l?":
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
	je	.LBB49_2
	leaq	.Lprofile_name.81(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB49_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movq	%rcx, -16(%rax)
	movq	-16(%rax), %rax
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -24(%rbp)
	movq	%rcx, %rsp
	movq	%rax, (%rcx)
	xorl	%eax, %eax
	cmpq	$4352, (%rcx)
	movb	%al, -9(%rbp)
	jge	.LBB49_4
.LBB49_3:
	movb	-9(%rbp), %al
	testb	$1, %al
	jne	.LBB49_5
	jmp	.LBB49_6
.LBB49_4:
	movq	-24(%rbp), %rax
	cmpq	$4447, (%rax)
	setle	%al
	movb	%al, -9(%rbp)
	jmp	.LBB49_3
.LBB49_5:
	movb	$1, %al
	movb	%al, -25(%rbp)
	jmp	.LBB49_7
.LBB49_6:
	movq	-24(%rbp), %rcx
	xorl	%eax, %eax
	cmpq	$43360, (%rcx)
	movb	%al, -26(%rbp)
	jge	.LBB49_9
	jmp	.LBB49_8
.LBB49_7:
	movb	-25(%rbp), %al
	movb	%al, -27(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB49_13
	jmp	.LBB49_14
.LBB49_8:
	movb	-26(%rbp), %al
	testb	$1, %al
	jne	.LBB49_10
	jmp	.LBB49_11
.LBB49_9:
	movq	-24(%rbp), %rax
	cmpq	$43388, (%rax)
	setle	%al
	movb	%al, -26(%rbp)
	jmp	.LBB49_8
.LBB49_10:
	movb	$1, %al
	movb	%al, -28(%rbp)
	jmp	.LBB49_12
.LBB49_11:
	xorl	%eax, %eax
	movb	%al, -28(%rbp)
	jmp	.LBB49_12
.LBB49_12:
	movb	-28(%rbp), %al
	movb	%al, -25(%rbp)
	jmp	.LBB49_7
.LBB49_13:
	callq	rt_profile_call_exit@PLT
.LBB49_14:
	movb	-27(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end49:
	.size	"hangul-l?", .Lfunc_end49-"hangul-l?"
	.cfi_endproc

	.prefalign	4, .Lfunc_end50, nop
	.type	"hangul-v?",@function
"hangul-v?":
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
	je	.LBB50_2
	leaq	.Lprofile_name.82(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB50_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movq	%rcx, -16(%rax)
	movq	-16(%rax), %rax
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -24(%rbp)
	movq	%rcx, %rsp
	movq	%rax, (%rcx)
	xorl	%eax, %eax
	cmpq	$4448, (%rcx)
	movb	%al, -9(%rbp)
	jge	.LBB50_4
.LBB50_3:
	movb	-9(%rbp), %al
	testb	$1, %al
	jne	.LBB50_5
	jmp	.LBB50_6
.LBB50_4:
	movq	-24(%rbp), %rax
	cmpq	$4519, (%rax)
	setle	%al
	movb	%al, -9(%rbp)
	jmp	.LBB50_3
.LBB50_5:
	movb	$1, %al
	movb	%al, -25(%rbp)
	jmp	.LBB50_7
.LBB50_6:
	movq	-24(%rbp), %rcx
	xorl	%eax, %eax
	cmpq	$55216, (%rcx)
	movb	%al, -26(%rbp)
	jge	.LBB50_9
	jmp	.LBB50_8
.LBB50_7:
	movb	-25(%rbp), %al
	movb	%al, -27(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB50_13
	jmp	.LBB50_14
.LBB50_8:
	movb	-26(%rbp), %al
	testb	$1, %al
	jne	.LBB50_10
	jmp	.LBB50_11
.LBB50_9:
	movq	-24(%rbp), %rax
	cmpq	$55238, (%rax)
	setle	%al
	movb	%al, -26(%rbp)
	jmp	.LBB50_8
.LBB50_10:
	movb	$1, %al
	movb	%al, -28(%rbp)
	jmp	.LBB50_12
.LBB50_11:
	xorl	%eax, %eax
	movb	%al, -28(%rbp)
	jmp	.LBB50_12
.LBB50_12:
	movb	-28(%rbp), %al
	movb	%al, -25(%rbp)
	jmp	.LBB50_7
.LBB50_13:
	callq	rt_profile_call_exit@PLT
.LBB50_14:
	movb	-27(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end50:
	.size	"hangul-v?", .Lfunc_end50-"hangul-v?"
	.cfi_endproc

	.prefalign	4, .Lfunc_end51, nop
	.type	"hangul-t?",@function
"hangul-t?":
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
	je	.LBB51_2
	leaq	.Lprofile_name.83(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB51_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movq	%rcx, -16(%rax)
	movq	-16(%rax), %rax
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -24(%rbp)
	movq	%rcx, %rsp
	movq	%rax, (%rcx)
	xorl	%eax, %eax
	cmpq	$4520, (%rcx)
	movb	%al, -9(%rbp)
	jge	.LBB51_4
.LBB51_3:
	movb	-9(%rbp), %al
	testb	$1, %al
	jne	.LBB51_5
	jmp	.LBB51_6
.LBB51_4:
	movq	-24(%rbp), %rax
	cmpq	$4607, (%rax)
	setle	%al
	movb	%al, -9(%rbp)
	jmp	.LBB51_3
.LBB51_5:
	movb	$1, %al
	movb	%al, -25(%rbp)
	jmp	.LBB51_7
.LBB51_6:
	movq	-24(%rbp), %rcx
	xorl	%eax, %eax
	cmpq	$55243, (%rcx)
	movb	%al, -26(%rbp)
	jge	.LBB51_9
	jmp	.LBB51_8
.LBB51_7:
	movb	-25(%rbp), %al
	movb	%al, -27(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB51_13
	jmp	.LBB51_14
.LBB51_8:
	movb	-26(%rbp), %al
	testb	$1, %al
	jne	.LBB51_10
	jmp	.LBB51_11
.LBB51_9:
	movq	-24(%rbp), %rax
	cmpq	$55291, (%rax)
	setle	%al
	movb	%al, -26(%rbp)
	jmp	.LBB51_8
.LBB51_10:
	movb	$1, %al
	movb	%al, -28(%rbp)
	jmp	.LBB51_12
.LBB51_11:
	xorl	%eax, %eax
	movb	%al, -28(%rbp)
	jmp	.LBB51_12
.LBB51_12:
	movb	-28(%rbp), %al
	movb	%al, -25(%rbp)
	jmp	.LBB51_7
.LBB51_13:
	callq	rt_profile_call_exit@PLT
.LBB51_14:
	movb	-27(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end51:
	.size	"hangul-t?", .Lfunc_end51-"hangul-t?"
	.cfi_endproc

	.prefalign	4, .Lfunc_end52, nop
	.type	"hangul-syllable?",@function
"hangul-syllable?":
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
	je	.LBB52_2
	leaq	.Lprofile_name.84(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB52_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movq	%rcx, -16(%rax)
	movq	-16(%rax), %rax
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -24(%rbp)
	movq	%rcx, %rsp
	movq	%rax, (%rcx)
	xorl	%eax, %eax
	cmpq	$44032, (%rcx)
	movb	%al, -9(%rbp)
	jge	.LBB52_4
.LBB52_3:
	movb	-9(%rbp), %al
	testb	$1, %al
	jne	.LBB52_5
	jmp	.LBB52_6
.LBB52_4:
	movq	-24(%rbp), %rax
	cmpq	$55203, (%rax)
	setle	%al
	movb	%al, -9(%rbp)
	jmp	.LBB52_3
.LBB52_5:
	movb	$1, %al
	movb	%al, -25(%rbp)
	jmp	.LBB52_7
.LBB52_6:
	xorl	%eax, %eax
	movb	%al, -25(%rbp)
	jmp	.LBB52_7
.LBB52_7:
	movb	-25(%rbp), %al
	movb	%al, -26(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB52_9
	callq	rt_profile_call_exit@PLT
.LBB52_9:
	movb	-26(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end52:
	.size	"hangul-syllable?", .Lfunc_end52-"hangul-syllable?"
	.cfi_endproc

	.prefalign	4, .Lfunc_end53, nop
	.type	"hangul-lv?",@function
"hangul-lv?":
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
	je	.LBB53_2
	leaq	.Lprofile_name.85(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB53_2:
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
	movq	(%rax), %rdi
	callq	"hangul-syllable?"
	testb	$1, %al
	jne	.LBB53_3
	jmp	.LBB53_4
.LBB53_3:
	movq	-16(%rbp), %rax
	movq	(%rax), %rdi
	callq	"hangul-lv-offset?"
	movb	%al, -17(%rbp)
	jmp	.LBB53_5
.LBB53_4:
	xorl	%eax, %eax
	movb	%al, -17(%rbp)
	jmp	.LBB53_5
.LBB53_5:
	movb	-17(%rbp), %al
	movb	%al, -18(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB53_7
	callq	rt_profile_call_exit@PLT
.LBB53_7:
	movb	-18(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end53:
	.size	"hangul-lv?", .Lfunc_end53-"hangul-lv?"
	.cfi_endproc

	.prefalign	4, .Lfunc_end54, nop
	.type	"hangul-lv-offset?",@function
"hangul-lv-offset?":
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
	je	.LBB54_2
	leaq	.Lprofile_name.86(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB54_2:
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
	movq	%rdx, %rsp
	movq	%rcx, -16(%rax)
	movq	-16(%rax), %rax
	movabsq	$7905747460161236407, %rcx
	imulq	%rcx, %rax
	movabsq	$3952873730080611912, %rcx
	addq	%rcx, %rax
	rorq	$2, %rax
	movabsq	$658812288346769701, %rcx
	subq	%rcx, %rax
	jb	.LBB54_5
	jmp	.LBB54_3
.LBB54_3:
	xorl	%eax, %eax
	movb	%al, -9(%rbp)
	jmp	.LBB54_4
.LBB54_4:
	movb	-9(%rbp), %al
	movb	%al, -10(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB54_6
	jmp	.LBB54_7
.LBB54_5:
	movb	$1, %al
	movb	%al, -9(%rbp)
	jmp	.LBB54_4
.LBB54_6:
	callq	rt_profile_call_exit@PLT
.LBB54_7:
	movb	-10(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end54:
	.size	"hangul-lv-offset?", .Lfunc_end54-"hangul-lv-offset?"
	.cfi_endproc

	.prefalign	4, .Lfunc_end55, nop
	.type	"hangul-lvt?",@function
"hangul-lvt?":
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
	je	.LBB55_2
	leaq	.Lprofile_name.87(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB55_2:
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
	movq	(%rax), %rdi
	callq	"hangul-syllable?"
	testb	$1, %al
	jne	.LBB55_3
	jmp	.LBB55_4
.LBB55_3:
	movq	-16(%rbp), %rax
	movq	(%rax), %rdi
	callq	"hangul-lvt-offset?"
	movb	%al, -17(%rbp)
	jmp	.LBB55_5
.LBB55_4:
	xorl	%eax, %eax
	movb	%al, -17(%rbp)
	jmp	.LBB55_5
.LBB55_5:
	movb	-17(%rbp), %al
	movb	%al, -18(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB55_7
	callq	rt_profile_call_exit@PLT
.LBB55_7:
	movb	-18(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end55:
	.size	"hangul-lvt?", .Lfunc_end55-"hangul-lvt?"
	.cfi_endproc

	.prefalign	4, .Lfunc_end56, nop
	.type	"hangul-lvt-offset?",@function
"hangul-lvt-offset?":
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
	je	.LBB56_2
	leaq	.Lprofile_name.88(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB56_2:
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
	movq	%rdx, %rsp
	movq	%rcx, -16(%rax)
	movq	-16(%rax), %rax
	movq	%rax, -40(%rbp)
	addq	$-44032, %rax
	movabsq	$5270498306774157605, %rcx
	imulq	%rcx
	movq	-40(%rbp), %rax
	movq	%rdx, %rcx
	shrq	$63, %rcx
	sarq	$3, %rdx
	addq	%rcx, %rdx
	leaq	(%rdx,%rdx,8), %rcx
	leaq	(%rcx,%rcx,2), %rcx
	addq	%rdx, %rcx
	negq	%rcx
	leaq	-44032(%rax,%rcx), %rdi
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
	callq	__impl_Eq_Int_not_x2deq_x3f@PLT
	testb	$1, %al
	jne	.LBB56_3
	jmp	.LBB56_4
.LBB56_3:
	movb	$1, %al
	movb	%al, -41(%rbp)
	jmp	.LBB56_5
.LBB56_4:
	xorl	%eax, %eax
	movb	%al, -41(%rbp)
	jmp	.LBB56_5
.LBB56_5:
	movb	-41(%rbp), %al
	movb	%al, -42(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB56_7
	callq	rt_profile_call_exit@PLT
.LBB56_7:
	movb	-42(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end56:
	.size	"hangul-lvt-offset?", .Lfunc_end56-"hangul-lvt-offset?"
	.cfi_endproc

	.prefalign	4, .Lfunc_end57, nop
	.type	"crlf-pair?",@function
"crlf-pair?":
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
	je	.LBB57_2
	leaq	.Lprofile_name.89(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB57_2:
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
	movq	%rsi, %rsp
	movq	%rdx, -16(%rcx)
	movq	-16(%rax), %rdx
	movq	%rsp, %rax
	movq	%rax, %rsi
	addq	$-16, %rsi
	movq	%rsi, %rsp
	movq	%rdx, -16(%rax)
	movq	-16(%rcx), %rdx
	movq	%rsp, %rcx
	movq	%rcx, %rsi
	addq	$-16, %rsi
	movq	%rsi, -24(%rbp)
	movq	%rsi, %rsp
	movq	%rdx, -16(%rcx)
	movq	-16(%rax), %rax
	subq	$13, %rax
	je	.LBB57_5
	jmp	.LBB57_3
.LBB57_3:
	xorl	%eax, %eax
	movb	%al, -25(%rbp)
	jmp	.LBB57_4
.LBB57_4:
	movb	-25(%rbp), %al
	movb	%al, -26(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB57_6
	jmp	.LBB57_7
.LBB57_5:
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	callq	"line-feed?"
	movb	%al, -25(%rbp)
	jmp	.LBB57_4
.LBB57_6:
	callq	rt_profile_call_exit@PLT
.LBB57_7:
	movb	-26(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end57:
	.size	"crlf-pair?", .Lfunc_end57-"crlf-pair?"
	.cfi_endproc

	.prefalign	4, .Lfunc_end58, nop
	.type	"line-feed?",@function
"line-feed?":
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
	je	.LBB58_2
	leaq	.Lprofile_name.90(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB58_2:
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
	movq	%rdx, %rsp
	movq	%rcx, -16(%rax)
	movq	-16(%rax), %rax
	subq	$10, %rax
	je	.LBB58_5
	jmp	.LBB58_3
.LBB58_3:
	xorl	%eax, %eax
	movb	%al, -9(%rbp)
	jmp	.LBB58_4
.LBB58_4:
	movb	-9(%rbp), %al
	movb	%al, -10(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB58_6
	jmp	.LBB58_7
.LBB58_5:
	movb	$1, %al
	movb	%al, -9(%rbp)
	jmp	.LBB58_4
.LBB58_6:
	callq	rt_profile_call_exit@PLT
.LBB58_7:
	movb	-10(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end58:
	.size	"line-feed?", .Lfunc_end58-"line-feed?"
	.cfi_endproc

	.prefalign	4, .Lfunc_end59, nop
	.type	"hangul-after-l?",@function
"hangul-after-l?":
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
	je	.LBB59_2
	leaq	.Lprofile_name.91(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB59_2:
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
	movq	(%rax), %rdi
	callq	"hangul-l?"
	testb	$1, %al
	jne	.LBB59_3
	jmp	.LBB59_4
.LBB59_3:
	movb	$1, %al
	movb	%al, -17(%rbp)
	jmp	.LBB59_5
.LBB59_4:
	movq	-16(%rbp), %rax
	movq	(%rax), %rdi
	callq	"hangul-v?"
	testb	$1, %al
	jne	.LBB59_6
	jmp	.LBB59_7
.LBB59_5:
	movb	-17(%rbp), %al
	movb	%al, -18(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB59_15
	jmp	.LBB59_16
.LBB59_6:
	movb	$1, %al
	movb	%al, -19(%rbp)
	jmp	.LBB59_8
.LBB59_7:
	movq	-16(%rbp), %rax
	movq	(%rax), %rdi
	callq	"hangul-lv?"
	testb	$1, %al
	jne	.LBB59_9
	jmp	.LBB59_10
.LBB59_8:
	movb	-19(%rbp), %al
	movb	%al, -17(%rbp)
	jmp	.LBB59_5
.LBB59_9:
	movb	$1, %al
	movb	%al, -20(%rbp)
	jmp	.LBB59_11
.LBB59_10:
	movq	-16(%rbp), %rax
	movq	(%rax), %rdi
	callq	"hangul-lvt?"
	testb	$1, %al
	jne	.LBB59_12
	jmp	.LBB59_13
.LBB59_11:
	movb	-20(%rbp), %al
	movb	%al, -19(%rbp)
	jmp	.LBB59_8
.LBB59_12:
	movb	$1, %al
	movb	%al, -21(%rbp)
	jmp	.LBB59_14
.LBB59_13:
	xorl	%eax, %eax
	movb	%al, -21(%rbp)
	jmp	.LBB59_14
.LBB59_14:
	movb	-21(%rbp), %al
	movb	%al, -20(%rbp)
	jmp	.LBB59_11
.LBB59_15:
	callq	rt_profile_call_exit@PLT
.LBB59_16:
	movb	-18(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end59:
	.size	"hangul-after-l?", .Lfunc_end59-"hangul-after-l?"
	.cfi_endproc

	.prefalign	4, .Lfunc_end60, nop
	.type	"hangul-after-v?",@function
"hangul-after-v?":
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
	leaq	.Lprofile_name.92(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB60_2:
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
	movq	(%rax), %rdi
	callq	"hangul-v?"
	testb	$1, %al
	jne	.LBB60_3
	jmp	.LBB60_4
.LBB60_3:
	movb	$1, %al
	movb	%al, -17(%rbp)
	jmp	.LBB60_5
.LBB60_4:
	movq	-16(%rbp), %rax
	movq	(%rax), %rdi
	callq	"hangul-t?"
	testb	$1, %al
	jne	.LBB60_6
	jmp	.LBB60_7
.LBB60_5:
	movb	-17(%rbp), %al
	movb	%al, -18(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB60_9
	jmp	.LBB60_10
.LBB60_6:
	movb	$1, %al
	movb	%al, -19(%rbp)
	jmp	.LBB60_8
.LBB60_7:
	xorl	%eax, %eax
	movb	%al, -19(%rbp)
	jmp	.LBB60_8
.LBB60_8:
	movb	-19(%rbp), %al
	movb	%al, -17(%rbp)
	jmp	.LBB60_5
.LBB60_9:
	callq	rt_profile_call_exit@PLT
.LBB60_10:
	movb	-18(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end60:
	.size	"hangul-after-v?", .Lfunc_end60-"hangul-after-v?"
	.cfi_endproc

	.prefalign	4, .Lfunc_end61, nop
	.type	"hangul-no-break?",@function
"hangul-no-break?":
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
	je	.LBB61_2
	leaq	.Lprofile_name.93(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB61_2:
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
	movq	%rsi, %rsp
	movq	%rdx, -16(%rcx)
	movq	-16(%rax), %rsi
	movq	%rsp, %rdx
	movq	%rdx, %rax
	addq	$-16, %rax
	movq	%rax, -32(%rbp)
	movq	%rax, %rsp
	movq	%rsi, -16(%rdx)
	movq	-16(%rcx), %rdx
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -24(%rbp)
	movq	%rcx, %rsp
	movq	%rdx, (%rcx)
	movq	(%rax), %rdi
	callq	"hangul-l?"
	testb	$1, %al
	jne	.LBB61_3
	jmp	.LBB61_4
.LBB61_3:
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	callq	"hangul-after-l?"
	movb	%al, -33(%rbp)
	jmp	.LBB61_5
.LBB61_4:
	movq	-32(%rbp), %rax
	movq	(%rax), %rdi
	callq	"hangul-lv?"
	testb	$1, %al
	jne	.LBB61_6
	jmp	.LBB61_7
.LBB61_5:
	movb	-33(%rbp), %al
	movb	%al, -34(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB61_18
	jmp	.LBB61_19
.LBB61_6:
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	callq	"hangul-after-v?"
	movb	%al, -35(%rbp)
	jmp	.LBB61_8
.LBB61_7:
	movq	-32(%rbp), %rax
	movq	(%rax), %rdi
	callq	"hangul-v?"
	testb	$1, %al
	jne	.LBB61_9
	jmp	.LBB61_10
.LBB61_8:
	movb	-35(%rbp), %al
	movb	%al, -33(%rbp)
	jmp	.LBB61_5
.LBB61_9:
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	callq	"hangul-after-v?"
	movb	%al, -36(%rbp)
	jmp	.LBB61_11
.LBB61_10:
	movq	-32(%rbp), %rax
	movq	(%rax), %rdi
	callq	"hangul-lvt?"
	testb	$1, %al
	jne	.LBB61_12
	jmp	.LBB61_13
.LBB61_11:
	movb	-36(%rbp), %al
	movb	%al, -35(%rbp)
	jmp	.LBB61_8
.LBB61_12:
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	callq	"hangul-t?"
	movb	%al, -37(%rbp)
	jmp	.LBB61_14
.LBB61_13:
	movq	-32(%rbp), %rax
	movq	(%rax), %rdi
	callq	"hangul-t?"
	testb	$1, %al
	jne	.LBB61_15
	jmp	.LBB61_16
.LBB61_14:
	movb	-37(%rbp), %al
	movb	%al, -36(%rbp)
	jmp	.LBB61_11
.LBB61_15:
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	callq	"hangul-t?"
	movb	%al, -38(%rbp)
	jmp	.LBB61_17
.LBB61_16:
	xorl	%eax, %eax
	movb	%al, -38(%rbp)
	jmp	.LBB61_17
.LBB61_17:
	movb	-38(%rbp), %al
	movb	%al, -37(%rbp)
	jmp	.LBB61_14
.LBB61_18:
	callq	rt_profile_call_exit@PLT
.LBB61_19:
	movb	-34(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end61:
	.size	"hangul-no-break?", .Lfunc_end61-"hangul-no-break?"
	.cfi_endproc

	.prefalign	4, .Lfunc_end62, nop
	.type	"regional-pair?",@function
"regional-pair?":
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
	je	.LBB62_2
	leaq	.Lprofile_name.94(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB62_2:
	callq	__monad_live_checkpoint@PLT
	movq	-24(%rbp), %rdx
	movq	-16(%rbp), %rcx
	movq	-8(%rbp), %rsi
	movq	%rsp, %rax
	movq	%rax, %rdi
	addq	$-16, %rdi
	movq	%rdi, %rsp
	movq	%rdx, -16(%rax)
	movq	%rsp, %rdx
	movq	%rdx, %rdi
	addq	$-16, %rdi
	movq	%rdi, %rsp
	movq	%rcx, -16(%rdx)
	movq	%rsp, %rcx
	movq	%rcx, %rdi
	addq	$-16, %rdi
	movq	%rdi, %rsp
	movq	%rsi, -16(%rcx)
	movq	-16(%rax), %rdi
	movq	%rsp, %rsi
	movq	%rsi, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rdi, -16(%rsi)
	movq	-16(%rdx), %rsi
	movq	%rsp, %rdx
	movq	%rdx, %rdi
	addq	$-16, %rdi
	movq	%rdi, -40(%rbp)
	movq	%rdi, %rsp
	movq	%rsi, -16(%rdx)
	movq	-16(%rcx), %rdx
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -32(%rbp)
	movq	%rcx, %rsp
	movq	%rdx, (%rcx)
	movq	(%rax), %rdi
	callq	"regional-indicator?"
	testb	$1, %al
	jne	.LBB62_3
	jmp	.LBB62_4
.LBB62_3:
	movq	-32(%rbp), %rax
	movq	-40(%rbp), %rcx
	movq	(%rcx), %rdi
	movq	(%rax), %rsi
	callq	"regional-current-pair?"
	movb	%al, -41(%rbp)
	jmp	.LBB62_5
.LBB62_4:
	xorl	%eax, %eax
	movb	%al, -41(%rbp)
	jmp	.LBB62_5
.LBB62_5:
	movb	-41(%rbp), %al
	movb	%al, -42(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB62_7
	callq	rt_profile_call_exit@PLT
.LBB62_7:
	movb	-42(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end62:
	.size	"regional-pair?", .Lfunc_end62-"regional-pair?"
	.cfi_endproc

	.prefalign	4, .Lfunc_end63, nop
	.type	"regional-current-pair?",@function
"regional-current-pair?":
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
	je	.LBB63_2
	leaq	.Lprofile_name.95(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB63_2:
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
	movq	%rsi, %rsp
	movq	%rdx, -16(%rcx)
	movq	-16(%rax), %rsi
	movq	%rsp, %rdx
	movq	%rdx, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rsi, -16(%rdx)
	movq	-16(%rcx), %rdx
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -24(%rbp)
	movq	%rcx, %rsp
	movq	%rdx, (%rcx)
	movq	(%rax), %rdi
	callq	"regional-indicator?"
	testb	$1, %al
	jne	.LBB63_3
	jmp	.LBB63_4
.LBB63_3:
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	callq	"odd?"
	movb	%al, -25(%rbp)
	jmp	.LBB63_5
.LBB63_4:
	xorl	%eax, %eax
	movb	%al, -25(%rbp)
	jmp	.LBB63_5
.LBB63_5:
	movb	-25(%rbp), %al
	movb	%al, -26(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB63_7
	callq	rt_profile_call_exit@PLT
.LBB63_7:
	movb	-26(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end63:
	.size	"regional-current-pair?", .Lfunc_end63-"regional-current-pair?"
	.cfi_endproc

	.prefalign	4, .Lfunc_end64, nop
	.type	"odd?",@function
"odd?":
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
	je	.LBB64_2
	leaq	.Lprofile_name.96(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB64_2:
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
	movq	%rdx, %rsp
	movq	%rcx, -16(%rax)
	movq	-16(%rax), %rax
	movq	%rax, %rdx
	shrq	$63, %rdx
	movq	%rax, %rcx
	addq	%rdx, %rcx
	andq	$-2, %rcx
	subq	%rcx, %rax
	subq	$1, %rax
	je	.LBB64_5
	jmp	.LBB64_3
.LBB64_3:
	xorl	%eax, %eax
	movb	%al, -9(%rbp)
	jmp	.LBB64_4
.LBB64_4:
	movb	-9(%rbp), %al
	movb	%al, -10(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB64_6
	jmp	.LBB64_7
.LBB64_5:
	movb	$1, %al
	movb	%al, -9(%rbp)
	jmp	.LBB64_4
.LBB64_6:
	callq	rt_profile_call_exit@PLT
.LBB64_7:
	movb	-10(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end64:
	.size	"odd?", .Lfunc_end64-"odd?"
	.cfi_endproc

	.prefalign	4, .Lfunc_end65, nop
	.type	"grapheme-no-break?",@function
"grapheme-no-break?":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$144, %rsp
	movq	%rdi, -32(%rbp)
	movq	%rsi, -24(%rbp)
	movq	%rdx, -16(%rbp)
	movq	%rcx, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB65_2
	leaq	.Lprofile_name.97(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB65_2:
	callq	__monad_live_checkpoint@PLT
	movq	-32(%rbp), %rax
	movq	-24(%rbp), %rsi
	movq	-16(%rbp), %rdx
	movq	-8(%rbp), %rdi
	movq	%rsp, %rcx
	movq	%rcx, %r8
	addq	$-16, %r8
	movq	%r8, %rsp
	movq	%rax, -16(%rcx)
	movq	%rsp, %rax
	movq	%rax, %r8
	addq	$-16, %r8
	movq	%r8, %rsp
	movq	%rsi, -16(%rax)
	movq	%rsp, %rsi
	movq	%rsi, %r8
	addq	$-16, %r8
	movq	%r8, %rsp
	movq	%rdx, -16(%rsi)
	movq	%rsp, %rdx
	movq	%rdx, %r8
	addq	$-16, %r8
	movq	%r8, %rsp
	movq	%rdi, -16(%rdx)
	movq	-16(%rcx), %r8
	movq	%rsp, %rdi
	movq	%rdi, %rcx
	addq	$-16, %rcx
	movq	%rcx, -64(%rbp)
	movq	%rcx, %rsp
	movq	%r8, -16(%rdi)
	movq	-16(%rax), %r8
	movq	%rsp, %rdi
	movq	%rdi, %rax
	addq	$-16, %rax
	movq	%rax, -56(%rbp)
	movq	%rax, %rsp
	movq	%r8, -16(%rdi)
	movq	-16(%rsi), %rdi
	movq	%rsp, %rsi
	movq	%rsi, %r8
	addq	$-16, %r8
	movq	%r8, -48(%rbp)
	movq	%r8, %rsp
	movq	%rdi, -16(%rsi)
	movq	-16(%rdx), %rsi
	movq	%rsp, %rdx
	addq	$-16, %rdx
	movq	%rdx, -40(%rbp)
	movq	%rdx, %rsp
	movq	%rsi, (%rdx)
	movq	(%rcx), %rdi
	movq	(%rax), %rsi
	callq	"crlf-pair?"
	testb	$1, %al
	jne	.LBB65_3
	jmp	.LBB65_4
.LBB65_3:
	movb	$1, %al
	movb	%al, -65(%rbp)
	jmp	.LBB65_5
.LBB65_4:
	movq	-56(%rbp), %rax
	movq	-64(%rbp), %rcx
	movq	(%rcx), %rdi
	movq	(%rax), %rsi
	callq	"hangul-no-break?"
	testb	$1, %al
	jne	.LBB65_6
	jmp	.LBB65_7
.LBB65_5:
	movb	-65(%rbp), %al
	movb	%al, -66(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB65_24
	jmp	.LBB65_25
.LBB65_6:
	movb	$1, %al
	movb	%al, -67(%rbp)
	jmp	.LBB65_8
.LBB65_7:
	movq	-56(%rbp), %rax
	movq	(%rax), %rdi
	callq	"combining-scalar?"
	testb	$1, %al
	jne	.LBB65_9
	jmp	.LBB65_10
.LBB65_8:
	movb	-67(%rbp), %al
	movb	%al, -65(%rbp)
	jmp	.LBB65_5
.LBB65_9:
	movb	$1, %al
	movb	%al, -68(%rbp)
	jmp	.LBB65_11
.LBB65_10:
	movq	-56(%rbp), %rax
	movq	(%rax), %rdi
	callq	"variation-selector?"
	testb	$1, %al
	jne	.LBB65_12
	jmp	.LBB65_13
.LBB65_11:
	movb	-68(%rbp), %al
	movb	%al, -67(%rbp)
	jmp	.LBB65_8
.LBB65_12:
	movb	$1, %al
	movb	%al, -69(%rbp)
	jmp	.LBB65_14
.LBB65_13:
	movq	-56(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_value_int@PLT
	movq	%rax, -96(%rbp)
	movl	$8205, %edi
	callq	rt_value_int@PLT
	movq	-96(%rbp), %rdi
	movq	%rax, %rcx
	movq	%rcx, -88(%rbp)
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rdi, (%rax)
	movq	%rcx, 8(%rax)
	callq	rt_unbox_int@PLT
	movq	-88(%rbp), %rdi
	movq	%rax, -80(%rbp)
	callq	rt_unbox_int@PLT
	movq	-80(%rbp), %rdi
	movq	%rax, %rsi
	callq	__impl_Eq_Int_eq_x3f@PLT
	testb	$1, %al
	jne	.LBB65_15
	jmp	.LBB65_16
.LBB65_14:
	movb	-69(%rbp), %al
	movb	%al, -68(%rbp)
	jmp	.LBB65_11
.LBB65_15:
	movb	$1, %al
	movb	%al, -97(%rbp)
	jmp	.LBB65_17
.LBB65_16:
	movq	-40(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_value_int@PLT
	movq	%rax, -128(%rbp)
	movl	$1, %edi
	callq	rt_value_int@PLT
	movq	-128(%rbp), %rdi
	movq	%rax, %rcx
	movq	%rcx, -120(%rbp)
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rdi, (%rax)
	movq	%rcx, 8(%rax)
	callq	rt_unbox_int@PLT
	movq	-120(%rbp), %rdi
	movq	%rax, -112(%rbp)
	callq	rt_unbox_int@PLT
	movq	-112(%rbp), %rdi
	movq	%rax, %rsi
	callq	__impl_Eq_Int_eq_x3f@PLT
	testb	$1, %al
	jne	.LBB65_18
	jmp	.LBB65_19
.LBB65_17:
	movb	-97(%rbp), %al
	movb	%al, -69(%rbp)
	jmp	.LBB65_14
.LBB65_18:
	movb	$1, %al
	movb	%al, -129(%rbp)
	jmp	.LBB65_20
.LBB65_19:
	movq	-48(%rbp), %rax
	movq	-56(%rbp), %rcx
	movq	-64(%rbp), %rdx
	movq	(%rdx), %rdi
	movq	(%rcx), %rsi
	movq	(%rax), %rdx
	callq	"regional-pair?"
	testb	$1, %al
	jne	.LBB65_21
	jmp	.LBB65_22
.LBB65_20:
	movb	-129(%rbp), %al
	movb	%al, -97(%rbp)
	jmp	.LBB65_17
.LBB65_21:
	movb	$1, %al
	movb	%al, -130(%rbp)
	jmp	.LBB65_23
.LBB65_22:
	xorl	%eax, %eax
	movb	%al, -130(%rbp)
	jmp	.LBB65_23
.LBB65_23:
	movb	-130(%rbp), %al
	movb	%al, -129(%rbp)
	jmp	.LBB65_20
.LBB65_24:
	callq	rt_profile_call_exit@PLT
.LBB65_25:
	movb	-66(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end65:
	.size	"grapheme-no-break?", .Lfunc_end65-"grapheme-no-break?"
	.cfi_endproc

	.prefalign	4, .Lfunc_end66, nop
	.type	"next-regional-run",@function
"next-regional-run":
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
	je	.LBB66_2
	leaq	.Lprofile_name.98(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB66_2:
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
	movq	%rsi, %rsp
	movq	%rdx, -16(%rcx)
	movq	-16(%rax), %rsi
	movq	%rsp, %rdx
	movq	%rdx, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rsi, -16(%rdx)
	movq	-16(%rcx), %rdx
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -24(%rbp)
	movq	%rcx, %rsp
	movq	%rdx, (%rcx)
	movq	(%rax), %rdi
	callq	"regional-indicator?"
	testb	$1, %al
	jne	.LBB66_3
	jmp	.LBB66_4
.LBB66_3:
	movq	-24(%rbp), %rax
	movq	(%rax), %rax
	addq	$1, %rax
	movq	%rax, -32(%rbp)
	jmp	.LBB66_5
.LBB66_4:
	xorl	%eax, %eax
	movq	%rax, -32(%rbp)
	jmp	.LBB66_5
.LBB66_5:
	movq	-32(%rbp), %rax
	movq	%rax, -40(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB66_7
	callq	rt_profile_call_exit@PLT
.LBB66_7:
	movq	-40(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end66:
	.size	"next-regional-run", .Lfunc_end66-"next-regional-run"
	.cfi_endproc

	.prefalign	4, .Lfunc_end67, nop
	.type	"joiner-code",@function
"joiner-code":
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
	je	.LBB67_2
	leaq	.Lprofile_name.99(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB67_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movq	%rcx, -16(%rax)
	movq	-16(%rax), %rdi
	callq	rt_value_int@PLT
	movq	%rax, -32(%rbp)
	movl	$8205, %edi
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
	jne	.LBB67_3
	jmp	.LBB67_4
.LBB67_3:
	movl	$1, %eax
	movq	%rax, -40(%rbp)
	jmp	.LBB67_5
.LBB67_4:
	xorl	%eax, %eax
	movq	%rax, -40(%rbp)
	jmp	.LBB67_5
.LBB67_5:
	movq	-40(%rbp), %rax
	movq	%rax, -48(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB67_7
	callq	rt_profile_call_exit@PLT
.LBB67_7:
	movq	-48(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end67:
	.size	"joiner-code", .Lfunc_end67-"joiner-code"
	.cfi_endproc

	.prefalign	4, .Lfunc_end68, nop
	.type	"grapheme-count-scalars",@function
"grapheme-count-scalars":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$208, %rsp
	movq	%rdi, -40(%rbp)
	movq	%rsi, -32(%rbp)
	movq	%rdx, -24(%rbp)
	movq	%rcx, -16(%rbp)
	movq	%r8, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB68_2
	leaq	.Lprofile_name.100(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB68_2:
	callq	__monad_live_checkpoint@PLT
	movq	-40(%rbp), %rdi
	movq	-32(%rbp), %rsi
	movq	-24(%rbp), %rdx
	movq	-16(%rbp), %rcx
	movq	-8(%rbp), %r8
	movq	%rsp, %rax
	movq	%rax, %r9
	addq	$-16, %r9
	movq	%r9, %rsp
	movq	%rdi, -16(%rax)
	movq	%rsp, %rdi
	movq	%rdi, %r9
	addq	$-16, %r9
	movq	%r9, %rsp
	movq	%rsi, -16(%rdi)
	movq	%rsp, %rsi
	movq	%rsi, %r9
	addq	$-16, %r9
	movq	%r9, %rsp
	movq	%rdx, -16(%rsi)
	movq	%rsp, %rdx
	movq	%rdx, %r9
	addq	$-16, %r9
	movq	%r9, %rsp
	movq	%rcx, -16(%rdx)
	movq	%rsp, %rcx
	movq	%rcx, %r9
	addq	$-16, %r9
	movq	%r9, %rsp
	movq	%r8, -16(%rcx)
	movq	-16(%rax), %r9
	movq	%rsp, %r8
	movq	%r8, %rax
	addq	$-16, %rax
	movq	%rax, -80(%rbp)
	movq	%rax, %rsp
	movq	%r9, -16(%r8)
	movq	-16(%rdi), %r8
	movq	%rsp, %rdi
	movq	%rdi, %r9
	addq	$-16, %r9
	movq	%r9, -72(%rbp)
	movq	%r9, %rsp
	movq	%r8, -16(%rdi)
	movq	-16(%rsi), %rdi
	movq	%rsp, %rsi
	movq	%rsi, %r8
	addq	$-16, %r8
	movq	%r8, -64(%rbp)
	movq	%r8, %rsp
	movq	%rdi, -16(%rsi)
	movq	-16(%rdx), %rsi
	movq	%rsp, %rdx
	movq	%rdx, %rdi
	addq	$-16, %rdi
	movq	%rdi, -56(%rbp)
	movq	%rdi, %rsp
	movq	%rsi, -16(%rdx)
	movq	-16(%rcx), %rdx
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -48(%rbp)
	movq	%rcx, %rsp
	movq	%rdx, (%rcx)
	movq	(%rax), %rdi
	callq	"Sequence__null?"@PLT
	testb	$1, %al
	jne	.LBB68_3
	jmp	.LBB68_4
.LBB68_3:
	movq	-72(%rbp), %rax
	movq	(%rax), %rdi
	callq	id_Int@PLT
	movq	%rax, -88(%rbp)
	jmp	.LBB68_5
.LBB68_4:
	movq	-64(%rbp), %rax
	cmpq	$0, (%rax)
	jl	.LBB68_6
	jmp	.LBB68_7
.LBB68_5:
	movq	-88(%rbp), %rax
	movq	%rax, -96(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB68_12
	jmp	.LBB68_13
.LBB68_6:
	movq	-80(%rbp), %rax
	movq	(%rax), %rsi
	movl	$1, %edi
	callq	Sequence__drop@PLT
	movq	%rax, %rcx
	movq	-80(%rbp), %rax
	movq	%rcx, -120(%rbp)
	movq	(%rax), %rdi
	xorl	%eax, %eax
	movl	%eax, %esi
	callq	Sequence__nth@PLT
	movq	%rax, %rdi
	callq	rt_unbox_int@PLT
	movq	%rax, %rcx
	movq	-80(%rbp), %rax
	movq	%rcx, -112(%rbp)
	movq	(%rax), %rdi
	xorl	%eax, %eax
	movl	%eax, %esi
	callq	Sequence__nth@PLT
	movq	%rax, %rdi
	callq	rt_unbox_int@PLT
	movq	%rax, %rdi
	xorl	%eax, %eax
	movl	%eax, %esi
	callq	"next-regional-run"
	movq	-120(%rbp), %rdi
	movq	-112(%rbp), %rdx
	movq	%rax, %rcx
	movl	$1, %esi
	xorl	%eax, %eax
	movl	%eax, %r8d
	callq	"grapheme-count-scalars"
	movq	%rax, -104(%rbp)
	jmp	.LBB68_8
.LBB68_7:
	movq	-80(%rbp), %rax
	movq	-64(%rbp), %rcx
	movq	(%rcx), %rcx
	movq	%rcx, -128(%rbp)
	movq	(%rax), %rdi
	xorl	%eax, %eax
	movl	%eax, %esi
	callq	Sequence__nth@PLT
	movq	%rax, %rdi
	callq	rt_unbox_int@PLT
	movq	-56(%rbp), %rcx
	movq	-128(%rbp), %rdi
	movq	%rax, %rsi
	movq	-48(%rbp), %rax
	movq	(%rcx), %rdx
	movq	(%rax), %rcx
	callq	"grapheme-no-break?"
	testb	$1, %al
	jne	.LBB68_9
	jmp	.LBB68_10
.LBB68_8:
	movq	-104(%rbp), %rax
	movq	%rax, -88(%rbp)
	jmp	.LBB68_5
.LBB68_9:
	movq	-80(%rbp), %rax
	movq	(%rax), %rsi
	movl	$1, %edi
	callq	Sequence__drop@PLT
	movq	-72(%rbp), %rcx
	movq	%rax, %rdx
	movq	-80(%rbp), %rax
	movq	%rdx, -168(%rbp)
	movq	(%rcx), %rcx
	movq	%rcx, -160(%rbp)
	movq	(%rax), %rdi
	xorl	%eax, %eax
	movl	%eax, %esi
	callq	Sequence__nth@PLT
	movq	%rax, %rdi
	callq	rt_unbox_int@PLT
	movq	%rax, %rcx
	movq	-80(%rbp), %rax
	movq	%rcx, -152(%rbp)
	movq	(%rax), %rdi
	xorl	%eax, %eax
	movl	%eax, %esi
	callq	Sequence__nth@PLT
	movq	%rax, %rdi
	callq	rt_unbox_int@PLT
	movq	%rax, %rdi
	movq	-56(%rbp), %rax
	movq	(%rax), %rsi
	callq	"next-regional-run"
	movq	%rax, %rcx
	movq	-80(%rbp), %rax
	movq	%rcx, -144(%rbp)
	movq	(%rax), %rdi
	xorl	%eax, %eax
	movl	%eax, %esi
	callq	Sequence__nth@PLT
	movq	%rax, %rdi
	callq	rt_unbox_int@PLT
	movq	%rax, %rdi
	callq	"joiner-code"
	movq	-168(%rbp), %rdi
	movq	-160(%rbp), %rsi
	movq	-152(%rbp), %rdx
	movq	-144(%rbp), %rcx
	movq	%rax, %r8
	callq	"grapheme-count-scalars"
	movq	%rax, -136(%rbp)
	jmp	.LBB68_11
.LBB68_10:
	movq	-80(%rbp), %rax
	movq	(%rax), %rsi
	movl	$1, %edi
	callq	Sequence__drop@PLT
	movq	-72(%rbp), %rcx
	movq	%rax, %rdx
	movq	-80(%rbp), %rax
	movq	%rdx, -200(%rbp)
	movq	(%rcx), %rcx
	addq	$1, %rcx
	movq	%rcx, -192(%rbp)
	movq	(%rax), %rdi
	xorl	%eax, %eax
	movl	%eax, %esi
	callq	Sequence__nth@PLT
	movq	%rax, %rdi
	callq	rt_unbox_int@PLT
	movq	%rax, %rcx
	movq	-80(%rbp), %rax
	movq	%rcx, -184(%rbp)
	movq	(%rax), %rdi
	xorl	%eax, %eax
	movl	%eax, %esi
	callq	Sequence__nth@PLT
	movq	%rax, %rdi
	callq	rt_unbox_int@PLT
	movq	%rax, %rdi
	xorl	%eax, %eax
	movl	%eax, %esi
	callq	"next-regional-run"
	movq	%rax, %rcx
	movq	-80(%rbp), %rax
	movq	%rcx, -176(%rbp)
	movq	(%rax), %rdi
	xorl	%eax, %eax
	movl	%eax, %esi
	callq	Sequence__nth@PLT
	movq	%rax, %rdi
	callq	rt_unbox_int@PLT
	movq	%rax, %rdi
	callq	"joiner-code"
	movq	-200(%rbp), %rdi
	movq	-192(%rbp), %rsi
	movq	-184(%rbp), %rdx
	movq	-176(%rbp), %rcx
	movq	%rax, %r8
	callq	"grapheme-count-scalars"
	movq	%rax, -136(%rbp)
.LBB68_11:
	movq	-136(%rbp), %rax
	movq	%rax, -104(%rbp)
	jmp	.LBB68_8
.LBB68_12:
	callq	rt_profile_call_exit@PLT
.LBB68_13:
	movq	-96(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end68:
	.size	"grapheme-count-scalars", .Lfunc_end68-"grapheme-count-scalars"
	.cfi_endproc

	.globl	"Text_Unicode__grapheme-count"
	.prefalign	4, .Lfunc_end69, nop
	.type	"Text_Unicode__grapheme-count",@function
"Text_Unicode__grapheme-count":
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
	je	.LBB69_2
	leaq	.Lprofile_name.102(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB69_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	movq	(%rax), %rdi
	callq	"Text_Unicode__decode-utf8"@PLT
	movq	%rax, %rdi
	xorl	%eax, %eax
	movl	%eax, %r8d
	movq	$-1, %rdx
	movq	%r8, %rsi
	movq	%r8, %rcx
	callq	"grapheme-count-scalars"
	movq	%rax, -16(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB69_4
	callq	rt_profile_call_exit@PLT
.LBB69_4:
	movq	-16(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end69:
	.size	"Text_Unicode__grapheme-count", .Lfunc_end69-"Text_Unicode__grapheme-count"
	.cfi_endproc

	.prefalign	4, .Lfunc_end70, nop
	.type	"control-scalar?",@function
"control-scalar?":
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
	je	.LBB70_2
	leaq	.Lprofile_name.103(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB70_2:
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
	cmpq	$32, (%rax)
	jge	.LBB70_4
	movb	$1, %al
	movb	%al, -17(%rbp)
	jmp	.LBB70_5
.LBB70_4:
	movq	-16(%rbp), %rcx
	xorl	%eax, %eax
	cmpq	$127, (%rcx)
	movb	%al, -18(%rbp)
	jge	.LBB70_7
	jmp	.LBB70_6
.LBB70_5:
	movb	-17(%rbp), %al
	movb	%al, -19(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB70_11
	jmp	.LBB70_12
.LBB70_6:
	movb	-18(%rbp), %al
	testb	$1, %al
	jne	.LBB70_8
	jmp	.LBB70_9
.LBB70_7:
	movq	-16(%rbp), %rax
	cmpq	$160, (%rax)
	setl	%al
	movb	%al, -18(%rbp)
	jmp	.LBB70_6
.LBB70_8:
	movb	$1, %al
	movb	%al, -20(%rbp)
	jmp	.LBB70_10
.LBB70_9:
	xorl	%eax, %eax
	movb	%al, -20(%rbp)
	jmp	.LBB70_10
.LBB70_10:
	movb	-20(%rbp), %al
	movb	%al, -17(%rbp)
	jmp	.LBB70_5
.LBB70_11:
	callq	rt_profile_call_exit@PLT
.LBB70_12:
	movb	-19(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end70:
	.size	"control-scalar?", .Lfunc_end70-"control-scalar?"
	.cfi_endproc

	.prefalign	4, .Lfunc_end71, nop
	.type	"wide-scalar?",@function
"wide-scalar?":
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
	je	.LBB71_2
	leaq	.Lprofile_name.104(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB71_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, %rsp
	movq	%rcx, -16(%rax)
	movq	-16(%rax), %rax
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -24(%rbp)
	movq	%rcx, %rsp
	movq	%rax, (%rcx)
	xorl	%eax, %eax
	cmpq	$4352, (%rcx)
	movb	%al, -9(%rbp)
	jge	.LBB71_4
.LBB71_3:
	movb	-9(%rbp), %al
	testb	$1, %al
	jne	.LBB71_5
	jmp	.LBB71_6
.LBB71_4:
	movq	-24(%rbp), %rax
	cmpq	$4447, (%rax)
	setle	%al
	movb	%al, -9(%rbp)
	jmp	.LBB71_3
.LBB71_5:
	movb	$1, %al
	movb	%al, -25(%rbp)
	jmp	.LBB71_7
.LBB71_6:
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_value_int@PLT
	movq	%rax, -56(%rbp)
	movl	$9001, %edi
	callq	rt_value_int@PLT
	movq	-56(%rbp), %rdi
	movq	%rax, %rcx
	movq	%rcx, -48(%rbp)
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rdi, (%rax)
	movq	%rcx, 8(%rax)
	callq	rt_unbox_int@PLT
	movq	-48(%rbp), %rdi
	movq	%rax, -40(%rbp)
	callq	rt_unbox_int@PLT
	movq	-40(%rbp), %rdi
	movq	%rax, %rsi
	callq	__impl_Eq_Int_eq_x3f@PLT
	testb	$1, %al
	jne	.LBB71_8
	jmp	.LBB71_9
.LBB71_7:
	movb	-25(%rbp), %al
	movb	%al, -57(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB71_59
	jmp	.LBB71_60
.LBB71_8:
	movb	$1, %al
	movb	%al, -58(%rbp)
	jmp	.LBB71_10
.LBB71_9:
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_value_int@PLT
	movq	%rax, -88(%rbp)
	movl	$9002, %edi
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
	testb	$1, %al
	jne	.LBB71_11
	jmp	.LBB71_12
.LBB71_10:
	movb	-58(%rbp), %al
	movb	%al, -25(%rbp)
	jmp	.LBB71_7
.LBB71_11:
	movb	$1, %al
	movb	%al, -89(%rbp)
	jmp	.LBB71_13
.LBB71_12:
	movq	-24(%rbp), %rcx
	xorl	%eax, %eax
	cmpq	$11904, (%rcx)
	movb	%al, -90(%rbp)
	jge	.LBB71_15
	jmp	.LBB71_14
.LBB71_13:
	movb	-89(%rbp), %al
	movb	%al, -58(%rbp)
	jmp	.LBB71_10
.LBB71_14:
	movb	-90(%rbp), %al
	testb	$1, %al
	jne	.LBB71_16
	jmp	.LBB71_17
.LBB71_15:
	movq	-24(%rbp), %rax
	cmpq	$42191, (%rax)
	setle	%al
	movb	%al, -90(%rbp)
	jmp	.LBB71_14
.LBB71_16:
	movb	$1, %al
	movb	%al, -91(%rbp)
	jmp	.LBB71_18
.LBB71_17:
	movq	-24(%rbp), %rcx
	xorl	%eax, %eax
	cmpq	$44032, (%rcx)
	movb	%al, -92(%rbp)
	jge	.LBB71_20
	jmp	.LBB71_19
.LBB71_18:
	movb	-91(%rbp), %al
	movb	%al, -89(%rbp)
	jmp	.LBB71_13
.LBB71_19:
	movb	-92(%rbp), %al
	testb	$1, %al
	jne	.LBB71_21
	jmp	.LBB71_22
.LBB71_20:
	movq	-24(%rbp), %rax
	cmpq	$55203, (%rax)
	setle	%al
	movb	%al, -92(%rbp)
	jmp	.LBB71_19
.LBB71_21:
	movb	$1, %al
	movb	%al, -93(%rbp)
	jmp	.LBB71_23
.LBB71_22:
	movq	-24(%rbp), %rcx
	xorl	%eax, %eax
	cmpq	$63744, (%rcx)
	movb	%al, -94(%rbp)
	jge	.LBB71_25
	jmp	.LBB71_24
.LBB71_23:
	movb	-93(%rbp), %al
	movb	%al, -91(%rbp)
	jmp	.LBB71_18
.LBB71_24:
	movb	-94(%rbp), %al
	testb	$1, %al
	jne	.LBB71_26
	jmp	.LBB71_27
.LBB71_25:
	movq	-24(%rbp), %rax
	cmpq	$64255, (%rax)
	setle	%al
	movb	%al, -94(%rbp)
	jmp	.LBB71_24
.LBB71_26:
	movb	$1, %al
	movb	%al, -95(%rbp)
	jmp	.LBB71_28
.LBB71_27:
	movq	-24(%rbp), %rcx
	xorl	%eax, %eax
	cmpq	$65040, (%rcx)
	movb	%al, -96(%rbp)
	jge	.LBB71_30
	jmp	.LBB71_29
.LBB71_28:
	movb	-95(%rbp), %al
	movb	%al, -93(%rbp)
	jmp	.LBB71_23
.LBB71_29:
	movb	-96(%rbp), %al
	testb	$1, %al
	jne	.LBB71_31
	jmp	.LBB71_32
.LBB71_30:
	movq	-24(%rbp), %rax
	cmpq	$65049, (%rax)
	setle	%al
	movb	%al, -96(%rbp)
	jmp	.LBB71_29
.LBB71_31:
	movb	$1, %al
	movb	%al, -97(%rbp)
	jmp	.LBB71_33
.LBB71_32:
	movq	-24(%rbp), %rcx
	xorl	%eax, %eax
	cmpq	$65072, (%rcx)
	movb	%al, -98(%rbp)
	jge	.LBB71_35
	jmp	.LBB71_34
.LBB71_33:
	movb	-97(%rbp), %al
	movb	%al, -95(%rbp)
	jmp	.LBB71_28
.LBB71_34:
	movb	-98(%rbp), %al
	testb	$1, %al
	jne	.LBB71_36
	jmp	.LBB71_37
.LBB71_35:
	movq	-24(%rbp), %rax
	cmpq	$65135, (%rax)
	setle	%al
	movb	%al, -98(%rbp)
	jmp	.LBB71_34
.LBB71_36:
	movb	$1, %al
	movb	%al, -99(%rbp)
	jmp	.LBB71_38
.LBB71_37:
	movq	-24(%rbp), %rcx
	xorl	%eax, %eax
	cmpq	$65280, (%rcx)
	movb	%al, -100(%rbp)
	jge	.LBB71_40
	jmp	.LBB71_39
.LBB71_38:
	movb	-99(%rbp), %al
	movb	%al, -97(%rbp)
	jmp	.LBB71_33
.LBB71_39:
	movb	-100(%rbp), %al
	testb	$1, %al
	jne	.LBB71_41
	jmp	.LBB71_42
.LBB71_40:
	movq	-24(%rbp), %rax
	cmpq	$65376, (%rax)
	setle	%al
	movb	%al, -100(%rbp)
	jmp	.LBB71_39
.LBB71_41:
	movb	$1, %al
	movb	%al, -101(%rbp)
	jmp	.LBB71_43
.LBB71_42:
	movq	-24(%rbp), %rcx
	xorl	%eax, %eax
	cmpq	$65504, (%rcx)
	movb	%al, -102(%rbp)
	jge	.LBB71_45
	jmp	.LBB71_44
.LBB71_43:
	movb	-101(%rbp), %al
	movb	%al, -99(%rbp)
	jmp	.LBB71_38
.LBB71_44:
	movb	-102(%rbp), %al
	testb	$1, %al
	jne	.LBB71_46
	jmp	.LBB71_47
.LBB71_45:
	movq	-24(%rbp), %rax
	cmpq	$65510, (%rax)
	setle	%al
	movb	%al, -102(%rbp)
	jmp	.LBB71_44
.LBB71_46:
	movb	$1, %al
	movb	%al, -103(%rbp)
	jmp	.LBB71_48
.LBB71_47:
	movq	-24(%rbp), %rcx
	xorl	%eax, %eax
	cmpq	$127744, (%rcx)
	movb	%al, -104(%rbp)
	jge	.LBB71_50
	jmp	.LBB71_49
.LBB71_48:
	movb	-103(%rbp), %al
	movb	%al, -101(%rbp)
	jmp	.LBB71_43
.LBB71_49:
	movb	-104(%rbp), %al
	testb	$1, %al
	jne	.LBB71_51
	jmp	.LBB71_52
.LBB71_50:
	movq	-24(%rbp), %rax
	cmpq	$129791, (%rax)
	setle	%al
	movb	%al, -104(%rbp)
	jmp	.LBB71_49
.LBB71_51:
	movb	$1, %al
	movb	%al, -105(%rbp)
	jmp	.LBB71_53
.LBB71_52:
	movq	-24(%rbp), %rcx
	xorl	%eax, %eax
	cmpq	$131072, (%rcx)
	movb	%al, -106(%rbp)
	jge	.LBB71_55
	jmp	.LBB71_54
.LBB71_53:
	movb	-105(%rbp), %al
	movb	%al, -103(%rbp)
	jmp	.LBB71_48
.LBB71_54:
	movb	-106(%rbp), %al
	testb	$1, %al
	jne	.LBB71_56
	jmp	.LBB71_57
.LBB71_55:
	movq	-24(%rbp), %rax
	cmpq	$262141, (%rax)
	setle	%al
	movb	%al, -106(%rbp)
	jmp	.LBB71_54
.LBB71_56:
	movb	$1, %al
	movb	%al, -107(%rbp)
	jmp	.LBB71_58
.LBB71_57:
	xorl	%eax, %eax
	movb	%al, -107(%rbp)
	jmp	.LBB71_58
.LBB71_58:
	movb	-107(%rbp), %al
	movb	%al, -105(%rbp)
	jmp	.LBB71_53
.LBB71_59:
	callq	rt_profile_call_exit@PLT
.LBB71_60:
	movb	-57(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end71:
	.size	"wide-scalar?", .Lfunc_end71-"wide-scalar?"
	.cfi_endproc

	.prefalign	4, .Lfunc_end72, nop
	.type	"scalar-width",@function
"scalar-width":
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
	je	.LBB72_2
	leaq	.Lprofile_name.105(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB72_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, -16(%rbp)
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	movq	(%rax), %rdi
	callq	"control-scalar?"
	testb	$1, %al
	jne	.LBB72_3
	jmp	.LBB72_4
.LBB72_3:
	xorl	%eax, %eax
	movq	%rax, -24(%rbp)
	jmp	.LBB72_5
.LBB72_4:
	movq	-16(%rbp), %rax
	movq	(%rax), %rdi
	callq	"combining-scalar?"
	testb	$1, %al
	jne	.LBB72_6
	jmp	.LBB72_7
.LBB72_5:
	movq	-24(%rbp), %rax
	movq	%rax, -32(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB72_21
	jmp	.LBB72_22
.LBB72_6:
	xorl	%eax, %eax
	movq	%rax, -40(%rbp)
	jmp	.LBB72_8
.LBB72_7:
	movq	-16(%rbp), %rax
	movq	(%rax), %rdi
	callq	"variation-selector?"
	testb	$1, %al
	jne	.LBB72_9
	jmp	.LBB72_10
.LBB72_8:
	movq	-40(%rbp), %rax
	movq	%rax, -24(%rbp)
	jmp	.LBB72_5
.LBB72_9:
	xorl	%eax, %eax
	movq	%rax, -48(%rbp)
	jmp	.LBB72_11
.LBB72_10:
	movq	-16(%rbp), %rax
	movq	(%rax), %rdi
	callq	rt_value_int@PLT
	movq	%rax, -72(%rbp)
	movl	$8205, %edi
	callq	rt_value_int@PLT
	movq	-72(%rbp), %rdi
	movq	%rax, %rcx
	movq	%rcx, -64(%rbp)
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rdi, (%rax)
	movq	%rcx, 8(%rax)
	callq	rt_unbox_int@PLT
	movq	-64(%rbp), %rdi
	movq	%rax, -56(%rbp)
	callq	rt_unbox_int@PLT
	movq	-56(%rbp), %rdi
	movq	%rax, %rsi
	callq	__impl_Eq_Int_eq_x3f@PLT
	testb	$1, %al
	jne	.LBB72_12
	jmp	.LBB72_13
.LBB72_11:
	movq	-48(%rbp), %rax
	movq	%rax, -40(%rbp)
	jmp	.LBB72_8
.LBB72_12:
	xorl	%eax, %eax
	movq	%rax, -80(%rbp)
	jmp	.LBB72_14
.LBB72_13:
	movq	-16(%rbp), %rax
	movq	(%rax), %rdi
	callq	"regional-indicator?"
	testb	$1, %al
	jne	.LBB72_15
	jmp	.LBB72_16
.LBB72_14:
	movq	-80(%rbp), %rax
	movq	%rax, -48(%rbp)
	jmp	.LBB72_11
.LBB72_15:
	movl	$2, %eax
	movq	%rax, -88(%rbp)
	jmp	.LBB72_17
.LBB72_16:
	movq	-16(%rbp), %rax
	movq	(%rax), %rdi
	callq	"wide-scalar?"
	testb	$1, %al
	jne	.LBB72_18
	jmp	.LBB72_19
.LBB72_17:
	movq	-88(%rbp), %rax
	movq	%rax, -80(%rbp)
	jmp	.LBB72_14
.LBB72_18:
	movl	$2, %eax
	movq	%rax, -96(%rbp)
	jmp	.LBB72_20
.LBB72_19:
	movl	$1, %eax
	movq	%rax, -96(%rbp)
	jmp	.LBB72_20
.LBB72_20:
	movq	-96(%rbp), %rax
	movq	%rax, -88(%rbp)
	jmp	.LBB72_17
.LBB72_21:
	callq	rt_profile_call_exit@PLT
.LBB72_22:
	movq	-32(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end72:
	.size	"scalar-width", .Lfunc_end72-"scalar-width"
	.cfi_endproc

	.prefalign	4, .Lfunc_end73, nop
	.type	maximum,@function
maximum:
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
	je	.LBB73_2
	leaq	.Lprofile_name.106(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB73_2:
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
	movq	%rsi, %rsp
	movq	%rdx, -16(%rcx)
	movq	-16(%rax), %rsi
	movq	%rsp, %rdx
	movq	%rdx, %rax
	addq	$-16, %rax
	movq	%rax, -32(%rbp)
	movq	%rax, %rsp
	movq	%rsi, -16(%rdx)
	movq	-16(%rcx), %rdx
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -24(%rbp)
	movq	%rcx, %rsp
	movq	%rdx, (%rcx)
	movq	(%rax), %rax
	cmpq	(%rcx), %rax
	jl	.LBB73_4
	movq	-32(%rbp), %rax
	movq	(%rax), %rax
	movq	%rax, -40(%rbp)
	jmp	.LBB73_5
.LBB73_4:
	movq	-24(%rbp), %rax
	movq	(%rax), %rax
	movq	%rax, -40(%rbp)
.LBB73_5:
	movq	-40(%rbp), %rax
	movq	%rax, -48(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB73_7
	callq	rt_profile_call_exit@PLT
.LBB73_7:
	movq	-48(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end73:
	.size	maximum, .Lfunc_end73-maximum
	.cfi_endproc

	.prefalign	4, .Lfunc_end74, nop
	.type	"display-width-scalars",@function
"display-width-scalars":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$272, %rsp
	movq	%rdi, -48(%rbp)
	movq	%rsi, -40(%rbp)
	movq	%rdx, -32(%rbp)
	movq	%rcx, -24(%rbp)
	movq	%r8, -16(%rbp)
	movq	%r9, -8(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB74_2
	leaq	.Lprofile_name.107(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB74_2:
	callq	__monad_live_checkpoint@PLT
	movq	-48(%rbp), %r8
	movq	-40(%rbp), %rdi
	movq	-32(%rbp), %rsi
	movq	-24(%rbp), %rdx
	movq	-16(%rbp), %rcx
	movq	-8(%rbp), %r9
	movq	%rsp, %rax
	movq	%rax, %r10
	addq	$-16, %r10
	movq	%r10, %rsp
	movq	%r8, -16(%rax)
	movq	%rsp, %r8
	movq	%r8, %r10
	addq	$-16, %r10
	movq	%r10, %rsp
	movq	%rdi, -16(%r8)
	movq	%rsp, %rdi
	movq	%rdi, %r10
	addq	$-16, %r10
	movq	%r10, %rsp
	movq	%rsi, -16(%rdi)
	movq	%rsp, %rsi
	movq	%rsi, %r10
	addq	$-16, %r10
	movq	%r10, %rsp
	movq	%rdx, -16(%rsi)
	movq	%rsp, %rdx
	movq	%rdx, %r10
	addq	$-16, %r10
	movq	%r10, %rsp
	movq	%rcx, -16(%rdx)
	movq	%rsp, %rcx
	movq	%rcx, %r10
	addq	$-16, %r10
	movq	%r10, %rsp
	movq	%r9, -16(%rcx)
	movq	-16(%rax), %r10
	movq	%rsp, %r9
	movq	%r9, %rax
	addq	$-16, %rax
	movq	%rax, -96(%rbp)
	movq	%rax, %rsp
	movq	%r10, -16(%r9)
	movq	-16(%r8), %r9
	movq	%rsp, %r8
	movq	%r8, %r10
	addq	$-16, %r10
	movq	%r10, -88(%rbp)
	movq	%r10, %rsp
	movq	%r9, -16(%r8)
	movq	-16(%rdi), %r8
	movq	%rsp, %rdi
	movq	%rdi, %r9
	addq	$-16, %r9
	movq	%r9, -80(%rbp)
	movq	%r9, %rsp
	movq	%r8, -16(%rdi)
	movq	-16(%rsi), %rdi
	movq	%rsp, %rsi
	movq	%rsi, %r8
	addq	$-16, %r8
	movq	%r8, -72(%rbp)
	movq	%r8, %rsp
	movq	%rdi, -16(%rsi)
	movq	-16(%rdx), %rsi
	movq	%rsp, %rdx
	movq	%rdx, %rdi
	addq	$-16, %rdi
	movq	%rdi, -64(%rbp)
	movq	%rdi, %rsp
	movq	%rsi, -16(%rdx)
	movq	-16(%rcx), %rdx
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -56(%rbp)
	movq	%rcx, %rsp
	movq	%rdx, (%rcx)
	movq	(%rax), %rdi
	callq	"Sequence__null?"@PLT
	testb	$1, %al
	jne	.LBB74_3
	jmp	.LBB74_4
.LBB74_3:
	movq	-80(%rbp), %rcx
	movq	-88(%rbp), %rax
	movq	(%rax), %rax
	addq	(%rcx), %rax
	movq	%rax, -104(%rbp)
	jmp	.LBB74_5
.LBB74_4:
	movq	-72(%rbp), %rax
	cmpq	$0, (%rax)
	jl	.LBB74_6
	jmp	.LBB74_7
.LBB74_5:
	movq	-104(%rbp), %rax
	movq	%rax, -112(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB74_12
	jmp	.LBB74_13
.LBB74_6:
	movq	-96(%rbp), %rax
	movq	(%rax), %rsi
	movl	$1, %edi
	callq	Sequence__drop@PLT
	movq	-88(%rbp), %rcx
	movq	%rax, %rdx
	movq	-96(%rbp), %rax
	movq	%rdx, -160(%rbp)
	movq	(%rcx), %rcx
	movq	%rcx, -152(%rbp)
	movq	(%rax), %rdi
	xorl	%eax, %eax
	movl	%eax, %esi
	callq	Sequence__nth@PLT
	movq	%rax, %rdi
	callq	rt_unbox_int@PLT
	movq	%rax, %rdi
	callq	"scalar-width"
	movq	%rax, %rcx
	movq	-96(%rbp), %rax
	movq	%rcx, -144(%rbp)
	movq	(%rax), %rdi
	xorl	%eax, %eax
	movl	%eax, %esi
	callq	Sequence__nth@PLT
	movq	%rax, %rdi
	callq	rt_unbox_int@PLT
	movq	%rax, %rcx
	movq	-96(%rbp), %rax
	movq	%rcx, -136(%rbp)
	movq	(%rax), %rdi
	xorl	%eax, %eax
	movl	%eax, %esi
	callq	Sequence__nth@PLT
	movq	%rax, %rdi
	callq	rt_unbox_int@PLT
	movq	%rax, %rdi
	xorl	%eax, %eax
	movl	%eax, %esi
	callq	"next-regional-run"
	movq	%rax, %rcx
	movq	-96(%rbp), %rax
	movq	%rcx, -128(%rbp)
	movq	(%rax), %rdi
	xorl	%eax, %eax
	movl	%eax, %esi
	callq	Sequence__nth@PLT
	movq	%rax, %rdi
	callq	rt_unbox_int@PLT
	movq	%rax, %rdi
	callq	"joiner-code"
	movq	-160(%rbp), %rdi
	movq	-152(%rbp), %rsi
	movq	-144(%rbp), %rdx
	movq	-136(%rbp), %rcx
	movq	-128(%rbp), %r8
	movq	%rax, %r9
	callq	"display-width-scalars"
	movq	%rax, -120(%rbp)
	jmp	.LBB74_8
.LBB74_7:
	movq	-96(%rbp), %rax
	movq	-72(%rbp), %rcx
	movq	(%rcx), %rcx
	movq	%rcx, -168(%rbp)
	movq	(%rax), %rdi
	xorl	%eax, %eax
	movl	%eax, %esi
	callq	Sequence__nth@PLT
	movq	%rax, %rdi
	callq	rt_unbox_int@PLT
	movq	-64(%rbp), %rcx
	movq	-168(%rbp), %rdi
	movq	%rax, %rsi
	movq	-56(%rbp), %rax
	movq	(%rcx), %rdx
	movq	(%rax), %rcx
	callq	"grapheme-no-break?"
	testb	$1, %al
	jne	.LBB74_9
	jmp	.LBB74_10
.LBB74_8:
	movq	-120(%rbp), %rax
	movq	%rax, -104(%rbp)
	jmp	.LBB74_5
.LBB74_9:
	movq	-96(%rbp), %rax
	movq	(%rax), %rsi
	movl	$1, %edi
	callq	Sequence__drop@PLT
	movq	-88(%rbp), %rdx
	movq	-80(%rbp), %rcx
	movq	%rax, %rsi
	movq	-96(%rbp), %rax
	movq	%rsi, -216(%rbp)
	movq	(%rdx), %rdx
	movq	%rdx, -208(%rbp)
	movq	(%rcx), %rcx
	movq	%rcx, -224(%rbp)
	movq	(%rax), %rdi
	xorl	%eax, %eax
	movl	%eax, %esi
	callq	Sequence__nth@PLT
	movq	%rax, %rdi
	callq	rt_unbox_int@PLT
	movq	%rax, %rdi
	callq	"scalar-width"
	movq	-224(%rbp), %rdi
	movq	%rax, %rsi
	callq	maximum
	movq	%rax, %rcx
	movq	-96(%rbp), %rax
	movq	%rcx, -200(%rbp)
	movq	(%rax), %rdi
	xorl	%eax, %eax
	movl	%eax, %esi
	callq	Sequence__nth@PLT
	movq	%rax, %rdi
	callq	rt_unbox_int@PLT
	movq	%rax, %rcx
	movq	-96(%rbp), %rax
	movq	%rcx, -192(%rbp)
	movq	(%rax), %rdi
	xorl	%eax, %eax
	movl	%eax, %esi
	callq	Sequence__nth@PLT
	movq	%rax, %rdi
	callq	rt_unbox_int@PLT
	movq	%rax, %rdi
	movq	-64(%rbp), %rax
	movq	(%rax), %rsi
	callq	"next-regional-run"
	movq	%rax, %rcx
	movq	-96(%rbp), %rax
	movq	%rcx, -184(%rbp)
	movq	(%rax), %rdi
	xorl	%eax, %eax
	movl	%eax, %esi
	callq	Sequence__nth@PLT
	movq	%rax, %rdi
	callq	rt_unbox_int@PLT
	movq	%rax, %rdi
	callq	"joiner-code"
	movq	-216(%rbp), %rdi
	movq	-208(%rbp), %rsi
	movq	-200(%rbp), %rdx
	movq	-192(%rbp), %rcx
	movq	-184(%rbp), %r8
	movq	%rax, %r9
	callq	"display-width-scalars"
	movq	%rax, -176(%rbp)
	jmp	.LBB74_11
.LBB74_10:
	movq	-96(%rbp), %rax
	movq	(%rax), %rsi
	movl	$1, %edi
	callq	Sequence__drop@PLT
	movq	-88(%rbp), %rcx
	movq	-80(%rbp), %rdx
	movq	%rax, %rsi
	movq	-96(%rbp), %rax
	movq	%rsi, -264(%rbp)
	movq	(%rcx), %rcx
	addq	(%rdx), %rcx
	movq	%rcx, -256(%rbp)
	movq	(%rax), %rdi
	xorl	%eax, %eax
	movl	%eax, %esi
	callq	Sequence__nth@PLT
	movq	%rax, %rdi
	callq	rt_unbox_int@PLT
	movq	%rax, %rdi
	callq	"scalar-width"
	movq	%rax, %rcx
	movq	-96(%rbp), %rax
	movq	%rcx, -248(%rbp)
	movq	(%rax), %rdi
	xorl	%eax, %eax
	movl	%eax, %esi
	callq	Sequence__nth@PLT
	movq	%rax, %rdi
	callq	rt_unbox_int@PLT
	movq	%rax, %rcx
	movq	-96(%rbp), %rax
	movq	%rcx, -240(%rbp)
	movq	(%rax), %rdi
	xorl	%eax, %eax
	movl	%eax, %esi
	callq	Sequence__nth@PLT
	movq	%rax, %rdi
	callq	rt_unbox_int@PLT
	movq	%rax, %rdi
	xorl	%eax, %eax
	movl	%eax, %esi
	callq	"next-regional-run"
	movq	%rax, %rcx
	movq	-96(%rbp), %rax
	movq	%rcx, -232(%rbp)
	movq	(%rax), %rdi
	xorl	%eax, %eax
	movl	%eax, %esi
	callq	Sequence__nth@PLT
	movq	%rax, %rdi
	callq	rt_unbox_int@PLT
	movq	%rax, %rdi
	callq	"joiner-code"
	movq	-264(%rbp), %rdi
	movq	-256(%rbp), %rsi
	movq	-248(%rbp), %rdx
	movq	-240(%rbp), %rcx
	movq	-232(%rbp), %r8
	movq	%rax, %r9
	callq	"display-width-scalars"
	movq	%rax, -176(%rbp)
.LBB74_11:
	movq	-176(%rbp), %rax
	movq	%rax, -120(%rbp)
	jmp	.LBB74_8
.LBB74_12:
	callq	rt_profile_call_exit@PLT
.LBB74_13:
	movq	-112(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end74:
	.size	"display-width-scalars", .Lfunc_end74-"display-width-scalars"
	.cfi_endproc

	.globl	"Text_Unicode__display-width"
	.prefalign	4, .Lfunc_end75, nop
	.type	"Text_Unicode__display-width",@function
"Text_Unicode__display-width":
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
	je	.LBB75_2
	leaq	.Lprofile_name.108(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB75_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	movq	(%rax), %rdi
	callq	"Text_Unicode__decode-utf8"@PLT
	movq	%rax, %rdi
	xorl	%eax, %eax
	movl	%eax, %r9d
	movq	$-1, %rcx
	movq	%r9, %rsi
	movq	%r9, %rdx
	movq	%r9, %r8
	callq	"display-width-scalars"
	movq	%rax, -16(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB75_4
	callq	rt_profile_call_exit@PLT
.LBB75_4:
	movq	-16(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end75:
	.size	"Text_Unicode__display-width", .Lfunc_end75-"Text_Unicode__display-width"
	.cfi_endproc

	.globl	"Text_Unicode__text-width"
	.prefalign	4, .Lfunc_end76, nop
	.type	"Text_Unicode__text-width",@function
"Text_Unicode__text-width":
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
	je	.LBB76_2
	leaq	.Lprofile_name.109(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB76_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	movq	(%rax), %rdi
	callq	"Text_Unicode__display-width"@PLT
	movq	%rax, -16(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB76_4
	callq	rt_profile_call_exit@PLT
.LBB76_4:
	movq	-16(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end76:
	.size	"Text_Unicode__text-width", .Lfunc_end76-"Text_Unicode__text-width"
	.cfi_endproc

	.globl	Text_Unicode__MalformedUTF8
	.prefalign	4, .Lfunc_end77, nop
	.type	Text_Unicode__MalformedUTF8,@function
Text_Unicode__MalformedUTF8:
	.cfi_startproc
	pushq	%rax
	.cfi_def_cfa_offset 16
	xorl	%eax, %eax
	movl	%eax, %edi
	addq	$16, %rdi
	callq	malloc@PLT
	movl	$0, (%rax)
	popq	%rcx
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end77:
	.size	Text_Unicode__MalformedUTF8, .Lfunc_end77-Text_Unicode__MalformedUTF8
	.cfi_endproc

	.globl	Text_Unicode__InvalidScalar
	.prefalign	4, .Lfunc_end78, nop
	.type	Text_Unicode__InvalidScalar,@function
Text_Unicode__InvalidScalar:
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
.Lfunc_end78:
	.size	Text_Unicode__InvalidScalar, .Lfunc_end78-Text_Unicode__InvalidScalar
	.cfi_endproc

	.weak	Text_Unicode____field_InvalidScalar_0
	.prefalign	4, .Lfunc_end79, nop
	.type	Text_Unicode____field_InvalidScalar_0,@function
Text_Unicode____field_InvalidScalar_0:
	.cfi_startproc
	movq	8(%rdi), %rax
	retq
.Lfunc_end79:
	.size	Text_Unicode____field_InvalidScalar_0, .Lfunc_end79-Text_Unicode____field_InvalidScalar_0
	.cfi_endproc

	.globl	Text_Unicode__UnicodeScalarValue
	.prefalign	4, .Lfunc_end80, nop
	.type	Text_Unicode__UnicodeScalarValue,@function
Text_Unicode__UnicodeScalarValue:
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
.Lfunc_end80:
	.size	Text_Unicode__UnicodeScalarValue, .Lfunc_end80-Text_Unicode__UnicodeScalarValue
	.cfi_endproc

	.weak	Text_Unicode____field_UnicodeScalarValue_0
	.prefalign	4, .Lfunc_end81, nop
	.type	Text_Unicode____field_UnicodeScalarValue_0,@function
Text_Unicode____field_UnicodeScalarValue_0:
	.cfi_startproc
	movq	8(%rdi), %rax
	retq
.Lfunc_end81:
	.size	Text_Unicode____field_UnicodeScalarValue_0, .Lfunc_end81-Text_Unicode____field_UnicodeScalarValue_0
	.cfi_endproc

	.weak	id_Int
	.prefalign	4, .Lfunc_end82, nop
	.type	id_Int,@function
id_Int:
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
	je	.LBB82_2
	leaq	.Lprofile_name.101(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB82_2:
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	movq	(%rax), %rax
	movq	%rax, -16(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB82_4
	callq	rt_profile_call_exit@PLT
.LBB82_4:
	movq	-16(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end82:
	.size	id_Int, .Lfunc_end82-id_Int
	.cfi_endproc

	.type	__init_Text_Unicode_guard,@object
	.local	__init_Text_Unicode_guard
	.comm	__init_Text_Unicode_guard,1,1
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
	.type	"Text_Unicode__unicode-version",@object
	.bss
	.globl	"Text_Unicode__unicode-version"
	.p2align	3, 0x0
"Text_Unicode__unicode-version":
	.quad	0
	.size	"Text_Unicode__unicode-version", 8

	.type	"Text_Unicode__replacement-character",@object
	.globl	"Text_Unicode__replacement-character"
	.p2align	3, 0x0
"Text_Unicode__replacement-character":
	.quad	0
	.size	"Text_Unicode__replacement-character", 8

	.type	"Text_Unicode__replacement-scalar",@object
	.globl	"Text_Unicode__replacement-scalar"
	.p2align	3, 0x0
"Text_Unicode__replacement-scalar":
	.quad	0
	.size	"Text_Unicode__replacement-scalar", 8

	.type	.L__monad_str_lit,@object
	.section	.rodata.str1.1,"aMS",@progbits,1
.L__monad_str_lit:
	.asciz	"17.0.0"
	.size	.L__monad_str_lit, 7

	.type	.Llay_name,@object
.Llay_name:
	.asciz	"replacement-scalar"
	.size	.Llay_name, 19

	.type	.Lprofile_name,@object
.Lprofile_name:
	.asciz	"valid-scalar?"
	.size	.Lprofile_name, 14

	.type	.Lprofile_name.9,@object
.Lprofile_name.9:
	.asciz	"unicode-scalar"
	.size	.Lprofile_name.9, 15

	.type	.Lprofile_name.10,@object
.Lprofile_name.10:
	.asciz	"unicode-scalar-value"
	.size	.Lprofile_name.10, 21

	.type	.Lerr_msg,@object
.Lerr_msg:
	.asciz	"called undefined function 'unicode-scalar-value'"
	.size	.Lerr_msg, 49

	.type	.Lerr_file,@object
.Lerr_file:
	.asciz	"/home/l/xos/projects/c/monadc/core/Text/Unicode.mon"
	.size	.Lerr_file, 52

	.type	.Lprofile_name.11,@object
.Lprofile_name.11:
	.asciz	"unicode-scalar-to-nat"
	.size	.Lprofile_name.11, 22

	.type	.Lerr_msg.12,@object
.Lerr_msg.12:
	.asciz	"called undefined function 'unicode-scalar-to-nat'"
	.size	.Lerr_msg.12, 50

	.type	.Lerr_file.13,@object
.Lerr_file.13:
	.asciz	"/home/l/xos/projects/c/monadc/core/Text/Unicode.mon"
	.size	.Lerr_file.13, 52

	.type	.Lprofile_name.14,@object
.Lprofile_name.14:
	.asciz	"byte-count"
	.size	.Lprofile_name.14, 11

	.type	.Lprofile_name.15,@object
.Lprofile_name.15:
	.asciz	"ascii-byte?"
	.size	.Lprofile_name.15, 12

	.type	.Lprofile_name.16,@object
.Lprofile_name.16:
	.asciz	"continuation-byte?"
	.size	.Lprofile_name.16, 19

	.type	.Lprofile_name.17,@object
.Lprofile_name.17:
	.asciz	"byte-between?"
	.size	.Lprofile_name.17, 14

	.type	.Lprofile_name.18,@object
.Lprofile_name.18:
	.asciz	"valid-two-byte-prefix?"
	.size	.Lprofile_name.18, 23

	.type	.Lprofile_name.19,@object
.Lprofile_name.19:
	.asciz	"valid-three-byte-prefix?"
	.size	.Lprofile_name.19, 25

	.type	.Lprofile_name.20,@object
.Lprofile_name.20:
	.asciz	"valid-four-byte-prefix?"
	.size	.Lprofile_name.20, 24

	.type	.Lprofile_name.21,@object
.Lprofile_name.21:
	.asciz	"utf8-prefix-width-three-or-less"
	.size	.Lprofile_name.21, 32

	.type	.Lprofile_name.22,@object
.Lprofile_name.22:
	.asciz	"utf8-prefix-width"
	.size	.Lprofile_name.22, 18

	.type	.Lerr_msg.23,@object
.Lerr_msg.23:
	.asciz	"called undefined function 'utf8-prefix-width'"
	.size	.Lerr_msg.23, 46

	.type	.Lerr_file.24,@object
.Lerr_file.24:
	.asciz	"/home/l/xos/projects/c/monadc/core/Text/Unicode.mon"
	.size	.Lerr_file.24, 52

	.type	.Lprofile_name.25,@object
.Lprofile_name.25:
	.asciz	"bytes-prefix-to-text"
	.size	.Lprofile_name.25, 21

	.type	.L__monad_str_lit.26,@object
.L__monad_str_lit.26:
	.zero	1
	.size	.L__monad_str_lit.26, 1

	.type	.L__monad_str_lit.27,@object
.L__monad_str_lit.27:
	.zero	1
	.size	.L__monad_str_lit.27, 1

	.type	.Lerr_msg.28,@object
.Lerr_msg.28:
	.asciz	"called undefined function 'bytes-prefix-to-text'"
	.size	.Lerr_msg.28, 49

	.type	.Lerr_file.29,@object
.Lerr_file.29:
	.asciz	"/home/l/xos/projects/c/monadc/core/Text/Unicode.mon"
	.size	.Lerr_file.29, 52

	.type	.Lprofile_name.30,@object
.Lprofile_name.30:
	.asciz	"bytes-prefix->text"
	.size	.Lprofile_name.30, 19

	.type	.Lprofile_name.31,@object
.Lprofile_name.31:
	.asciz	"continuation-in?"
	.size	.Lprofile_name.31, 17

	.type	.Lprofile_name.32,@object
.Lprofile_name.32:
	.asciz	"two-continuations?"
	.size	.Lprofile_name.32, 19

	.type	.Lprofile_name.33,@object
.Lprofile_name.33:
	.asciz	"valid-two-at?"
	.size	.Lprofile_name.33, 14

	.type	.Lprofile_name.34,@object
.Lprofile_name.34:
	.asciz	"valid-three-at?"
	.size	.Lprofile_name.34, 16

	.type	.Lprofile_name.35,@object
.Lprofile_name.35:
	.asciz	"valid-four-at?"
	.size	.Lprofile_name.35, 15

	.type	.Lprofile_name.36,@object
.Lprofile_name.36:
	.asciz	"utf8-width-at"
	.size	.Lprofile_name.36, 14

	.type	.Lprofile_name.37,@object
.Lprofile_name.37:
	.asciz	"valid-utf8-from?"
	.size	.Lprofile_name.37, 17

	.type	.Lprofile_name.38,@object
.Lprofile_name.38:
	.asciz	"valid-utf8?"
	.size	.Lprofile_name.38, 12

	.type	.Lprofile_name.39,@object
.Lprofile_name.39:
	.asciz	"byte-text"
	.size	.Lprofile_name.39, 10

	.type	.Lprofile_name.40,@object
.Lprofile_name.40:
	.asciz	"encode-valid-scalar"
	.size	.Lprofile_name.40, 20

	.type	.Lprofile_name.41,@object
.Lprofile_name.41:
	.asciz	"encode-unicode-scalar"
	.size	.Lprofile_name.41, 22

	.type	.Lerr_msg.42,@object
.Lerr_msg.42:
	.asciz	"called undefined function 'encode-unicode-scalar'"
	.size	.Lerr_msg.42, 50

	.type	.Lerr_file.43,@object
.Lerr_file.43:
	.asciz	"/home/l/xos/projects/c/monadc/core/Text/Unicode.mon"
	.size	.Lerr_file.43, 52

	.type	.Lprofile_name.44,@object
.Lprofile_name.44:
	.asciz	"encode-scalar-result"
	.size	.Lprofile_name.44, 21

	.type	.Lprofile_name.45,@object
.Lprofile_name.45:
	.asciz	"encode-scalar-result-from"
	.size	.Lprofile_name.45, 26

	.type	.Lerr_msg.46,@object
.Lerr_msg.46:
	.asciz	"called undefined function 'encode-scalar-result-from'"
	.size	.Lerr_msg.46, 54

	.type	.Lerr_file.47,@object
.Lerr_file.47:
	.asciz	"/home/l/xos/projects/c/monadc/core/Text/Unicode.mon"
	.size	.Lerr_file.47, 52

	.type	.Lprofile_name.48,@object
.Lprofile_name.48:
	.asciz	"encode-scalar"
	.size	.Lprofile_name.48, 14

	.type	.Lprofile_name.49,@object
.Lprofile_name.49:
	.asciz	"scalars->text"
	.size	.Lprofile_name.49, 14

	.type	.L__monad_str_lit.50,@object
.L__monad_str_lit.50:
	.zero	1
	.size	.L__monad_str_lit.50, 1

	.type	.Lerr_msg.51,@object
.Lerr_msg.51:
	.asciz	"called undefined function 'scalars->text'"
	.size	.Lerr_msg.51, 42

	.type	.Lerr_file.52,@object
.Lerr_file.52:
	.asciz	"/home/l/xos/projects/c/monadc/core/Text/Unicode.mon"
	.size	.Lerr_file.52, 52

	.type	.Lprofile_name.53,@object
.Lprofile_name.53:
	.asciz	"scalars->text-result"
	.size	.Lprofile_name.53, 21

	.type	.L__monad_str_lit.54,@object
.L__monad_str_lit.54:
	.zero	1
	.size	.L__monad_str_lit.54, 1

	.type	.Lerr_msg.55,@object
.Lerr_msg.55:
	.asciz	"called undefined function 'scalars->text-result'"
	.size	.Lerr_msg.55, 49

	.type	.Lerr_file.56,@object
.Lerr_file.56:
	.asciz	"/home/l/xos/projects/c/monadc/core/Text/Unicode.mon"
	.size	.Lerr_file.56, 52

	.type	.Lprofile_name.57,@object
.Lprofile_name.57:
	.asciz	"combine-scalar-and-tail"
	.size	.Lprofile_name.57, 24

	.type	.Lprofile_name.58,@object
.Lprofile_name.58:
	.asciz	"combine-encoded-scalar-and-tail"
	.size	.Lprofile_name.58, 32

	.type	.Lerr_msg.59,@object
.Lerr_msg.59:
	.asciz	"called undefined function 'combine-encoded-scalar-and-tail'"
	.size	.Lerr_msg.59, 60

	.type	.Lerr_file.60,@object
.Lerr_file.60:
	.asciz	"/home/l/xos/projects/c/monadc/core/Text/Unicode.mon"
	.size	.Lerr_file.60, 52

	.type	.Lprofile_name.61,@object
.Lprofile_name.61:
	.asciz	"combine-scalar-text-tail"
	.size	.Lprofile_name.61, 25

	.type	.Lerr_msg.62,@object
.Lerr_msg.62:
	.asciz	"called undefined function 'combine-scalar-text-tail'"
	.size	.Lerr_msg.62, 53

	.type	.Lerr_file.63,@object
.Lerr_file.63:
	.asciz	"/home/l/xos/projects/c/monadc/core/Text/Unicode.mon"
	.size	.Lerr_file.63, 52

	.type	.Lprofile_name.64,@object
.Lprofile_name.64:
	.asciz	"prepend-scalar"
	.size	.Lprofile_name.64, 15

	.type	.Lprofile_name.65,@object
.Lprofile_name.65:
	.asciz	"empty-scalars"
	.size	.Lprofile_name.65, 14

	.type	.Lprofile_name.66,@object
.Lprofile_name.66:
	.asciz	"byte-at"
	.size	.Lprofile_name.66, 8

	.type	.Lprofile_name.67,@object
.Lprofile_name.67:
	.asciz	"decode-two"
	.size	.Lprofile_name.67, 11

	.type	.Lprofile_name.68,@object
.Lprofile_name.68:
	.asciz	"decode-three"
	.size	.Lprofile_name.68, 13

	.type	.Lprofile_name.69,@object
.Lprofile_name.69:
	.asciz	"decode-four"
	.size	.Lprofile_name.69, 12

	.type	.Lprofile_name.70,@object
.Lprofile_name.70:
	.asciz	"decode-utf8-from"
	.size	.Lprofile_name.70, 17

	.type	.Lprofile_name.71,@object
.Lprofile_name.71:
	.asciz	"decode-utf8"
	.size	.Lprofile_name.71, 12

	.type	.L__monad_str_lit.72,@object
.L__monad_str_lit.72:
	.asciz	"Text.Unicode.decode-utf8: malformed UTF-8"
	.size	.L__monad_str_lit.72, 42

	.type	.Lerror_source,@object
.Lerror_source:
	.asciz	"/home/l/xos/projects/c/monadc/core/Text/Unicode.mon"
	.size	.Lerror_source, 52

	.type	.Lprofile_name.73,@object
.Lprofile_name.73:
	.asciz	"wrap-unicode-scalars"
	.size	.Lprofile_name.73, 21

	.type	.Lerr_msg.74,@object
.Lerr_msg.74:
	.asciz	"called undefined function 'wrap-unicode-scalars'"
	.size	.Lerr_msg.74, 49

	.type	.Lerr_file.75,@object
.Lerr_file.75:
	.asciz	"/home/l/xos/projects/c/monadc/core/Text/Unicode.mon"
	.size	.Lerr_file.75, 52

	.type	.Lprofile_name.76,@object
.Lprofile_name.76:
	.asciz	"decode-utf8-scalars-result"
	.size	.Lprofile_name.76, 27

	.type	.Lprofile_name.77,@object
.Lprofile_name.77:
	.asciz	"scalar-count"
	.size	.Lprofile_name.77, 13

	.type	.Lprofile_name.78,@object
.Lprofile_name.78:
	.asciz	"combining-scalar?"
	.size	.Lprofile_name.78, 18

	.type	.Lprofile_name.79,@object
.Lprofile_name.79:
	.asciz	"variation-selector?"
	.size	.Lprofile_name.79, 20

	.type	.Lprofile_name.80,@object
.Lprofile_name.80:
	.asciz	"regional-indicator?"
	.size	.Lprofile_name.80, 20

	.type	.Lprofile_name.81,@object
.Lprofile_name.81:
	.asciz	"hangul-l?"
	.size	.Lprofile_name.81, 10

	.type	.Lprofile_name.82,@object
.Lprofile_name.82:
	.asciz	"hangul-v?"
	.size	.Lprofile_name.82, 10

	.type	.Lprofile_name.83,@object
.Lprofile_name.83:
	.asciz	"hangul-t?"
	.size	.Lprofile_name.83, 10

	.type	.Lprofile_name.84,@object
.Lprofile_name.84:
	.asciz	"hangul-syllable?"
	.size	.Lprofile_name.84, 17

	.type	.Lprofile_name.85,@object
.Lprofile_name.85:
	.asciz	"hangul-lv?"
	.size	.Lprofile_name.85, 11

	.type	.Lprofile_name.86,@object
.Lprofile_name.86:
	.asciz	"hangul-lv-offset?"
	.size	.Lprofile_name.86, 18

	.type	.Lprofile_name.87,@object
.Lprofile_name.87:
	.asciz	"hangul-lvt?"
	.size	.Lprofile_name.87, 12

	.type	.Lprofile_name.88,@object
.Lprofile_name.88:
	.asciz	"hangul-lvt-offset?"
	.size	.Lprofile_name.88, 19

	.type	.Lprofile_name.89,@object
.Lprofile_name.89:
	.asciz	"crlf-pair?"
	.size	.Lprofile_name.89, 11

	.type	.Lprofile_name.90,@object
.Lprofile_name.90:
	.asciz	"line-feed?"
	.size	.Lprofile_name.90, 11

	.type	.Lprofile_name.91,@object
.Lprofile_name.91:
	.asciz	"hangul-after-l?"
	.size	.Lprofile_name.91, 16

	.type	.Lprofile_name.92,@object
.Lprofile_name.92:
	.asciz	"hangul-after-v?"
	.size	.Lprofile_name.92, 16

	.type	.Lprofile_name.93,@object
.Lprofile_name.93:
	.asciz	"hangul-no-break?"
	.size	.Lprofile_name.93, 17

	.type	.Lprofile_name.94,@object
.Lprofile_name.94:
	.asciz	"regional-pair?"
	.size	.Lprofile_name.94, 15

	.type	.Lprofile_name.95,@object
.Lprofile_name.95:
	.asciz	"regional-current-pair?"
	.size	.Lprofile_name.95, 23

	.type	.Lprofile_name.96,@object
.Lprofile_name.96:
	.asciz	"odd?"
	.size	.Lprofile_name.96, 5

	.type	.Lprofile_name.97,@object
.Lprofile_name.97:
	.asciz	"grapheme-no-break?"
	.size	.Lprofile_name.97, 19

	.type	.Lprofile_name.98,@object
.Lprofile_name.98:
	.asciz	"next-regional-run"
	.size	.Lprofile_name.98, 18

	.type	.Lprofile_name.99,@object
.Lprofile_name.99:
	.asciz	"joiner-code"
	.size	.Lprofile_name.99, 12

	.type	.Lprofile_name.100,@object
.Lprofile_name.100:
	.asciz	"grapheme-count-scalars"
	.size	.Lprofile_name.100, 23

	.type	.Lprofile_name.101,@object
.Lprofile_name.101:
	.asciz	"id_Int"
	.size	.Lprofile_name.101, 7

	.type	.Lprofile_name.102,@object
.Lprofile_name.102:
	.asciz	"grapheme-count"
	.size	.Lprofile_name.102, 15

	.type	.Lprofile_name.103,@object
.Lprofile_name.103:
	.asciz	"control-scalar?"
	.size	.Lprofile_name.103, 16

	.type	.Lprofile_name.104,@object
.Lprofile_name.104:
	.asciz	"wide-scalar?"
	.size	.Lprofile_name.104, 13

	.type	.Lprofile_name.105,@object
.Lprofile_name.105:
	.asciz	"scalar-width"
	.size	.Lprofile_name.105, 13

	.type	.Lprofile_name.106,@object
.Lprofile_name.106:
	.asciz	"maximum"
	.size	.Lprofile_name.106, 8

	.type	.Lprofile_name.107,@object
.Lprofile_name.107:
	.asciz	"display-width-scalars"
	.size	.Lprofile_name.107, 22

	.type	.Lprofile_name.108,@object
.Lprofile_name.108:
	.asciz	"display-width"
	.size	.Lprofile_name.108, 14

	.type	.Lprofile_name.109,@object
.Lprofile_name.109:
	.asciz	"text-width"
	.size	.Lprofile_name.109, 11

	.section	".note.GNU-stack","",@progbits
