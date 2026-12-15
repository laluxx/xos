	.att_syntax
	.file	"Builtin.Nat"
	.text
	.globl	__init_Builtin_Nat
	.prefalign	4, .Lfunc_end0, nop
	.type	__init_Builtin_Nat,@function
__init_Builtin_Nat:
	.cfi_startproc
	subq	$88, %rsp
	.cfi_def_cfa_offset 96
	testb	$1, __init_Builtin_Nat_guard(%rip)
	jne	.LBB0_2
	movb	$1, __init_Builtin_Nat_guard(%rip)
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
	callq	__init_Primitive@PLT
	callq	__init_Data_Nat@PLT
	callq	__init_Data_Bool@PLT
	callq	Data_Nat__Z@PLT
	movq	%rax, %rsi
	movq	%rsi, 80(%rsp)
	leaq	.Llay_name(%rip), %rdi
	callq	__layout_ptr_set@PLT
	movq	80(%rsp), %rax
	movq	%rax, .LBuiltin_Nat__zero$local(%rip)
	addq	$88, %rsp
	.cfi_def_cfa_offset 8
	retq
.LBB0_2:
	.cfi_def_cfa_offset 96
	addq	$88, %rsp
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end0:
	.size	__init_Builtin_Nat, .Lfunc_end0-__init_Builtin_Nat
	.cfi_endproc

	.globl	Builtin_Nat__suc
	.prefalign	4, .Lfunc_end1, nop
	.type	Builtin_Nat__suc,@function
Builtin_Nat__suc:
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
	callq	Data_Nat__S@PLT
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
	.size	Builtin_Nat__suc, .Lfunc_end1-Builtin_Nat__suc
	.cfi_endproc

	.globl	"Builtin_Nat___+_"
	.prefalign	4, .Lfunc_end2, nop
	.type	"Builtin_Nat___+_",@function
"Builtin_Nat___+_":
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
	je	.LBB2_2
	leaq	.Lprofile_name.9(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB2_2:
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
	je	.LBB2_5
	jmp	.LBB2_9
.LBB2_9:
	movq	-24(%rbp), %rax
	subq	$1, %rax
	je	.LBB2_6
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
	jne	.LBB2_7
	jmp	.LBB2_8
.LBB2_5:
	movq	-32(%rbp), %rax
	movq	(%rax), %rax
	movq	%rax, -56(%rbp)
	jmp	.LBB2_4
.LBB2_6:
	movq	-40(%rbp), %rax
	movq	(%rax), %rdi
	callq	Data_Nat____field_S_0@PLT
	movq	%rax, %rdi
	movq	-32(%rbp), %rax
	movq	(%rax), %rsi
	callq	"Builtin_Nat___+_"@PLT
	movq	%rax, %rdi
	callq	rt_value_opaque@PLT
	movq	%rax, %rdi
	callq	Builtin_Nat__suc@PLT
	movq	%rax, -56(%rbp)
	jmp	.LBB2_4
.LBB2_7:
	callq	rt_profile_call_exit@PLT
.LBB2_8:
	movq	-48(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end2:
	.size	"Builtin_Nat___+_", .Lfunc_end2-"Builtin_Nat___+_"
	.cfi_endproc

	.globl	"Builtin_Nat___-_"
	.prefalign	4, .Lfunc_end3, nop
	.type	"Builtin_Nat___-_",@function
"Builtin_Nat___-_":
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
	jne	.LBB3_4
	movq	-32(%rbp), %rax
	movq	(%rax), %rax
	movq	%rax, -40(%rbp)
	jmp	.LBB3_5
.LBB3_4:
	movq	-32(%rbp), %rax
	movq	(%rax), %rax
	movslq	(%rax), %rcx
	xorl	%eax, %eax
	cmpq	$0, %rcx
	movb	%al, -41(%rbp)
	je	.LBB3_7
	jmp	.LBB3_6
.LBB3_5:
	movq	-40(%rbp), %rax
	movq	%rax, -56(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB3_16
	jmp	.LBB3_17
.LBB3_6:
	movb	-41(%rbp), %al
	testb	$1, %al
	jne	.LBB3_8
	jmp	.LBB3_9
.LBB3_7:
	movq	-24(%rbp), %rax
	movq	(%rax), %rax
	movslq	(%rax), %rax
	cmpq	$1, %rax
	sete	%al
	movb	%al, -41(%rbp)
	jmp	.LBB3_6
.LBB3_8:
	movq	-24(%rbp), %rax
	movq	(%rax), %rax
	movq	%rax, -64(%rbp)
	jmp	.LBB3_10
.LBB3_9:
	movq	-32(%rbp), %rax
	movq	(%rax), %rax
	movslq	(%rax), %rcx
	xorl	%eax, %eax
	cmpq	$1, %rcx
	movb	%al, -65(%rbp)
	je	.LBB3_12
	jmp	.LBB3_11
.LBB3_10:
	movq	-64(%rbp), %rax
	movq	%rax, -40(%rbp)
	jmp	.LBB3_5
.LBB3_11:
	movb	-65(%rbp), %al
	testb	$1, %al
	jne	.LBB3_13
	jmp	.LBB3_14
.LBB3_12:
	movq	-24(%rbp), %rax
	movq	(%rax), %rax
	movslq	(%rax), %rax
	cmpq	$1, %rax
	sete	%al
	movb	%al, -65(%rbp)
	jmp	.LBB3_11
.LBB3_13:
	movq	-32(%rbp), %rax
	movq	(%rax), %rdi
	callq	Data_Nat____field_S_0@PLT
	movq	%rax, %rcx
	movq	-24(%rbp), %rax
	movq	%rcx, -88(%rbp)
	movq	(%rax), %rdi
	callq	Data_Nat____field_S_0@PLT
	movq	-88(%rbp), %rdi
	movq	%rax, %rsi
	callq	"Builtin_Nat___-_"@PLT
	movq	%rax, -80(%rbp)
	jmp	.LBB3_15
.LBB3_14:
	leaq	.Lerr_file.12(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.11(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB3_15:
	movq	-80(%rbp), %rax
	movq	%rax, -64(%rbp)
	jmp	.LBB3_10
.LBB3_16:
	callq	rt_profile_call_exit@PLT
.LBB3_17:
	movq	-56(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end3:
	.size	"Builtin_Nat___-_", .Lfunc_end3-"Builtin_Nat___-_"
	.cfi_endproc

	.globl	"Builtin_Nat___*_"
	.prefalign	4, .Lfunc_end4, nop
	.type	"Builtin_Nat___*_",@function
"Builtin_Nat___*_":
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
	je	.LBB4_2
	leaq	.Lprofile_name.13(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB4_2:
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
	je	.LBB4_5
	jmp	.LBB4_9
.LBB4_9:
	movq	-24(%rbp), %rax
	subq	$1, %rax
	je	.LBB4_6
	jmp	.LBB4_3
.LBB4_3:
	leaq	.Lerr_file.15(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.14(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB4_4:
	movq	-56(%rbp), %rax
	movq	%rax, -48(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB4_7
	jmp	.LBB4_8
.LBB4_5:
	movq	-40(%rbp), %rax
	movq	(%rax), %rax
	movq	%rax, -56(%rbp)
	jmp	.LBB4_4
.LBB4_6:
	movq	-32(%rbp), %rcx
	movq	-40(%rbp), %rax
	movq	(%rcx), %rcx
	movq	%rcx, -64(%rbp)
	movq	(%rax), %rdi
	callq	Data_Nat____field_S_0@PLT
	movq	%rax, %rdi
	movq	-32(%rbp), %rax
	movq	(%rax), %rsi
	callq	"Builtin_Nat___*_"@PLT
	movq	-64(%rbp), %rdi
	movq	%rax, %rsi
	callq	"Builtin_Nat___+_"@PLT
	movq	%rax, -56(%rbp)
	jmp	.LBB4_4
.LBB4_7:
	callq	rt_profile_call_exit@PLT
.LBB4_8:
	movq	-48(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end4:
	.size	"Builtin_Nat___*_", .Lfunc_end4-"Builtin_Nat___*_"
	.cfi_endproc

	.globl	"Builtin_Nat___≡ᵇ_"
	.prefalign	4, .Lfunc_end5, nop
	.type	"Builtin_Nat___≡ᵇ_",@function
"Builtin_Nat___≡ᵇ_":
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
	leaq	.Lprofile_name.16(%rip), %rdi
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
	callq	"Data_Nat__nat-equal?"@PLT
	movb	%al, -17(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB5_4
	callq	rt_profile_call_exit@PLT
.LBB5_4:
	movb	-17(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end5:
	.size	"Builtin_Nat___≡ᵇ_", .Lfunc_end5-"Builtin_Nat___≡ᵇ_"
	.cfi_endproc

	.globl	"Builtin_Nat___<ᵇ_"
	.prefalign	4, .Lfunc_end6, nop
	.type	"Builtin_Nat___<ᵇ_",@function
"Builtin_Nat___<ᵇ_":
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
	je	.LBB6_2
	leaq	.Lprofile_name.17(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB6_2:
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
	callq	"Data_Nat__nat-less?"@PLT
	movb	%al, -17(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB6_4
	callq	rt_profile_call_exit@PLT
.LBB6_4:
	movb	-17(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end6:
	.size	"Builtin_Nat___<ᵇ_", .Lfunc_end6-"Builtin_Nat___<ᵇ_"
	.cfi_endproc

	.type	__init_Builtin_Nat_guard,@object
	.local	__init_Builtin_Nat_guard
	.comm	__init_Builtin_Nat_guard,1,1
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
	.type	.Llay_name,@object
.Llay_name:
	.asciz	"zero"
	.size	.Llay_name, 5

	.type	Builtin_Nat__zero,@object
	.bss
	.globl	Builtin_Nat__zero
	.p2align	3, 0x0
Builtin_Nat__zero:
.LBuiltin_Nat__zero$local:
	.quad	0
	.size	Builtin_Nat__zero, 8

	.type	.Lprofile_name,@object
	.section	.rodata.str1.1,"aMS",@progbits,1
.Lprofile_name:
	.asciz	"suc"
	.size	.Lprofile_name, 4

	.type	.Lprofile_name.9,@object
.Lprofile_name.9:
	.asciz	"_+_"
	.size	.Lprofile_name.9, 4

	.type	.Lerr_msg,@object
.Lerr_msg:
	.asciz	"called undefined function '_+_'"
	.size	.Lerr_msg, 32

	.type	.Lerr_file,@object
.Lerr_file:
	.asciz	"/home/l/xos/projects/c/monadc/core/Syntax/Agda/Builtin/Nat.mon"
	.size	.Lerr_file, 63

	.type	.Lprofile_name.10,@object
.Lprofile_name.10:
	.asciz	"_-_"
	.size	.Lprofile_name.10, 4

	.type	.Lerr_msg.11,@object
.Lerr_msg.11:
	.asciz	"called undefined function '_-_'"
	.size	.Lerr_msg.11, 32

	.type	.Lerr_file.12,@object
.Lerr_file.12:
	.asciz	"/home/l/xos/projects/c/monadc/core/Syntax/Agda/Builtin/Nat.mon"
	.size	.Lerr_file.12, 63

	.type	.Lprofile_name.13,@object
.Lprofile_name.13:
	.asciz	"_*_"
	.size	.Lprofile_name.13, 4

	.type	.Lerr_msg.14,@object
.Lerr_msg.14:
	.asciz	"called undefined function '_*_'"
	.size	.Lerr_msg.14, 32

	.type	.Lerr_file.15,@object
.Lerr_file.15:
	.asciz	"/home/l/xos/projects/c/monadc/core/Syntax/Agda/Builtin/Nat.mon"
	.size	.Lerr_file.15, 63

	.type	.Lprofile_name.16,@object
.Lprofile_name.16:
	.asciz	"_\342\211\241\341\265\207_"
	.size	.Lprofile_name.16, 9

	.type	.Lprofile_name.17,@object
.Lprofile_name.17:
	.asciz	"_<\341\265\207_"
	.size	.Lprofile_name.17, 7

	.section	".note.GNU-stack","",@progbits
