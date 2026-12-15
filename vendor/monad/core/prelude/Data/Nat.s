	.att_syntax
	.file	"Data.Nat"
	.text
	.globl	__init_Data_Nat
	.prefalign	4, .Lfunc_end0, nop
	.type	__init_Data_Nat,@function
__init_Data_Nat:
	.cfi_startproc
	subq	$72, %rsp
	.cfi_def_cfa_offset 80
	testb	$1, __init_Data_Nat_guard(%rip)
	jne	.LBB0_2
	movb	$1, __init_Data_Nat_guard(%rip)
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
	addq	$72, %rsp
	.cfi_def_cfa_offset 8
	retq
.LBB0_2:
	.cfi_def_cfa_offset 80
	addq	$72, %rsp
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end0:
	.size	__init_Data_Nat, .Lfunc_end0-__init_Data_Nat
	.cfi_endproc

	.globl	"Data_Nat__nat-zero?"
	.prefalign	4, .Lfunc_end1, nop
	.type	"Data_Nat__nat-zero?",@function
"Data_Nat__nat-zero?":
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
	movq	-16(%rax), %rax
	movslq	(%rax), %rax
	movq	%rax, -16(%rbp)
	testq	%rax, %rax
	je	.LBB1_5
	jmp	.LBB1_9
.LBB1_9:
	movq	-16(%rbp), %rax
	subq	$1, %rax
	je	.LBB1_6
	jmp	.LBB1_3
.LBB1_3:
	leaq	.Lerr_file(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB1_4:
	movb	-18(%rbp), %al
	movb	%al, -17(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB1_7
	jmp	.LBB1_8
.LBB1_5:
	movb	$1, %al
	movb	%al, -18(%rbp)
	jmp	.LBB1_4
.LBB1_6:
	xorl	%eax, %eax
	movb	%al, -18(%rbp)
	jmp	.LBB1_4
.LBB1_7:
	callq	rt_profile_call_exit@PLT
.LBB1_8:
	movb	-17(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end1:
	.size	"Data_Nat__nat-zero?", .Lfunc_end1-"Data_Nat__nat-zero?"
	.cfi_endproc

	.globl	"Data_Nat__nat-pred?"
	.prefalign	4, .Lfunc_end2, nop
	.type	"Data_Nat__nat-pred?",@function
"Data_Nat__nat-pred?":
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
	je	.LBB2_2
	leaq	.Lprofile_name.9(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB2_2:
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
	je	.LBB2_5
	jmp	.LBB2_9
.LBB2_9:
	movq	-16(%rbp), %rax
	subq	$1, %rax
	je	.LBB2_6
	jmp	.LBB2_3
.LBB2_3:
	leaq	.Lerr_file.11(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.10(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB2_4:
	movq	-40(%rbp), %rax
	movq	%rax, -32(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB2_7
	jmp	.LBB2_8
.LBB2_5:
	xorl	%eax, %eax
	movq	%rax, -40(%rbp)
	jmp	.LBB2_4
.LBB2_6:
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	callq	Data_Nat____field_S_0@PLT
	movq	%rax, -40(%rbp)
	jmp	.LBB2_4
.LBB2_7:
	callq	rt_profile_call_exit@PLT
.LBB2_8:
	movq	-32(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end2:
	.size	"Data_Nat__nat-pred?", .Lfunc_end2-"Data_Nat__nat-pred?"
	.cfi_endproc

	.globl	"Data_Nat__nat-to-int"
	.prefalign	4, .Lfunc_end3, nop
	.type	"Data_Nat__nat-to-int",@function
"Data_Nat__nat-to-int":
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
	leaq	.Lprofile_name.12(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB3_2:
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
	je	.LBB3_5
	jmp	.LBB3_9
.LBB3_9:
	movq	-16(%rbp), %rax
	subq	$1, %rax
	je	.LBB3_6
	jmp	.LBB3_3
.LBB3_3:
	leaq	.Lerr_file.14(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.13(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB3_4:
	movq	-40(%rbp), %rax
	movq	%rax, -32(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB3_7
	jmp	.LBB3_8
.LBB3_5:
	xorl	%eax, %eax
	movq	%rax, -40(%rbp)
	jmp	.LBB3_4
.LBB3_6:
	movq	-24(%rbp), %rax
	movq	(%rax), %rdi
	callq	Data_Nat____field_S_0@PLT
	movq	%rax, %rdi
	callq	"Data_Nat__nat-to-int"@PLT
	addq	$1, %rax
	movq	%rax, -40(%rbp)
	jmp	.LBB3_4
.LBB3_7:
	callq	rt_profile_call_exit@PLT
.LBB3_8:
	movq	-32(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end3:
	.size	"Data_Nat__nat-to-int", .Lfunc_end3-"Data_Nat__nat-to-int"
	.cfi_endproc

	.globl	"Data_Nat__nat-add"
	.prefalign	4, .Lfunc_end4, nop
	.type	"Data_Nat__nat-add",@function
"Data_Nat__nat-add":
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
	leaq	.Lprofile_name.15(%rip), %rdi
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
	leaq	.Lerr_file.17(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.16(%rip), %rcx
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
	movq	-32(%rbp), %rax
	movq	(%rax), %rax
	movq	%rax, -56(%rbp)
	jmp	.LBB4_4
.LBB4_6:
	movq	-40(%rbp), %rax
	movq	(%rax), %rdi
	callq	Data_Nat____field_S_0@PLT
	movq	%rax, %rdi
	movq	-32(%rbp), %rax
	movq	(%rax), %rsi
	callq	"Data_Nat__nat-add"@PLT
	movq	%rax, %rdi
	callq	Data_Nat__S@PLT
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
	.size	"Data_Nat__nat-add", .Lfunc_end4-"Data_Nat__nat-add"
	.cfi_endproc

	.globl	"Data_Nat__nat-sub"
	.prefalign	4, .Lfunc_end5, nop
	.type	"Data_Nat__nat-sub",@function
"Data_Nat__nat-sub":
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
	je	.LBB5_2
	leaq	.Lprofile_name.18(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB5_2:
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
	jne	.LBB5_4
	movq	-32(%rbp), %rax
	movq	(%rax), %rax
	movq	%rax, -40(%rbp)
	jmp	.LBB5_5
.LBB5_4:
	movq	-32(%rbp), %rax
	movq	(%rax), %rax
	movslq	(%rax), %rcx
	xorl	%eax, %eax
	cmpq	$0, %rcx
	movb	%al, -41(%rbp)
	je	.LBB5_7
	jmp	.LBB5_6
.LBB5_5:
	movq	-40(%rbp), %rax
	movq	%rax, -56(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB5_16
	jmp	.LBB5_17
.LBB5_6:
	movb	-41(%rbp), %al
	testb	$1, %al
	jne	.LBB5_8
	jmp	.LBB5_9
.LBB5_7:
	movq	-24(%rbp), %rax
	movq	(%rax), %rax
	movslq	(%rax), %rax
	cmpq	$1, %rax
	sete	%al
	movb	%al, -41(%rbp)
	jmp	.LBB5_6
.LBB5_8:
	callq	Data_Nat__Z@PLT
	movq	%rax, -64(%rbp)
	jmp	.LBB5_10
.LBB5_9:
	movq	-32(%rbp), %rax
	movq	(%rax), %rax
	movslq	(%rax), %rcx
	xorl	%eax, %eax
	cmpq	$1, %rcx
	movb	%al, -65(%rbp)
	je	.LBB5_12
	jmp	.LBB5_11
.LBB5_10:
	movq	-64(%rbp), %rax
	movq	%rax, -40(%rbp)
	jmp	.LBB5_5
.LBB5_11:
	movb	-65(%rbp), %al
	testb	$1, %al
	jne	.LBB5_13
	jmp	.LBB5_14
.LBB5_12:
	movq	-24(%rbp), %rax
	movq	(%rax), %rax
	movslq	(%rax), %rax
	cmpq	$1, %rax
	sete	%al
	movb	%al, -65(%rbp)
	jmp	.LBB5_11
.LBB5_13:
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
	callq	"Data_Nat__nat-sub"@PLT
	movq	%rax, -80(%rbp)
	jmp	.LBB5_15
.LBB5_14:
	leaq	.Lerr_file.20(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.19(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB5_15:
	movq	-80(%rbp), %rax
	movq	%rax, -64(%rbp)
	jmp	.LBB5_10
.LBB5_16:
	callq	rt_profile_call_exit@PLT
.LBB5_17:
	movq	-56(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end5:
	.size	"Data_Nat__nat-sub", .Lfunc_end5-"Data_Nat__nat-sub"
	.cfi_endproc

	.globl	"Data_Nat__nat-mul"
	.prefalign	4, .Lfunc_end6, nop
	.type	"Data_Nat__nat-mul",@function
"Data_Nat__nat-mul":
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
	je	.LBB6_2
	leaq	.Lprofile_name.21(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB6_2:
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
	je	.LBB6_5
	jmp	.LBB6_9
.LBB6_9:
	movq	-24(%rbp), %rax
	subq	$1, %rax
	je	.LBB6_6
	jmp	.LBB6_3
.LBB6_3:
	leaq	.Lerr_file.23(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.22(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB6_4:
	movq	-56(%rbp), %rax
	movq	%rax, -48(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB6_7
	jmp	.LBB6_8
.LBB6_5:
	callq	Data_Nat__Z@PLT
	movq	%rax, -56(%rbp)
	jmp	.LBB6_4
.LBB6_6:
	movq	-32(%rbp), %rcx
	movq	-40(%rbp), %rax
	movq	(%rcx), %rcx
	movq	%rcx, -64(%rbp)
	movq	(%rax), %rdi
	callq	Data_Nat____field_S_0@PLT
	movq	%rax, %rdi
	movq	-32(%rbp), %rax
	movq	(%rax), %rsi
	callq	"Data_Nat__nat-mul"@PLT
	movq	-64(%rbp), %rdi
	movq	%rax, %rsi
	callq	"Data_Nat__nat-add"@PLT
	movq	%rax, -56(%rbp)
	jmp	.LBB6_4
.LBB6_7:
	callq	rt_profile_call_exit@PLT
.LBB6_8:
	movq	-48(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end6:
	.size	"Data_Nat__nat-mul", .Lfunc_end6-"Data_Nat__nat-mul"
	.cfi_endproc

	.globl	"Data_Nat__nat-less?"
	.prefalign	4, .Lfunc_end7, nop
	.type	"Data_Nat__nat-less?",@function
"Data_Nat__nat-less?":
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
	leaq	.Lprofile_name.24(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB7_2:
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
	movq	(%rcx), %rdi
	movq	(%rax), %rsi
	callq	"Data_Nat__nat-sub"@PLT
	movq	%rax, %rdi
	callq	"Data_Nat__nat-zero?"@PLT
	movzbl	%al, %edi
	callq	"Data_Bool__not?"@PLT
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
	.size	"Data_Nat__nat-less?", .Lfunc_end7-"Data_Nat__nat-less?"
	.cfi_endproc

	.globl	"Data_Nat__nat-equal?"
	.prefalign	4, .Lfunc_end8, nop
	.type	"Data_Nat__nat-equal?",@function
"Data_Nat__nat-equal?":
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
	je	.LBB8_2
	leaq	.Lprofile_name.25(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB8_2:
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
	je	.LBB8_4
.LBB8_3:
	movb	-17(%rbp), %al
	testb	$1, %al
	jne	.LBB8_5
	jmp	.LBB8_6
.LBB8_4:
	movq	-32(%rbp), %rax
	movq	(%rax), %rax
	movslq	(%rax), %rax
	cmpq	$0, %rax
	sete	%al
	movb	%al, -17(%rbp)
	jmp	.LBB8_3
.LBB8_5:
	movb	$1, %al
	movb	%al, -41(%rbp)
	jmp	.LBB8_7
.LBB8_6:
	movq	-40(%rbp), %rax
	movq	(%rax), %rax
	movslq	(%rax), %rcx
	xorl	%eax, %eax
	cmpq	$1, %rcx
	movb	%al, -42(%rbp)
	je	.LBB8_9
	jmp	.LBB8_8
.LBB8_7:
	movb	-41(%rbp), %al
	movb	%al, -43(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB8_13
	jmp	.LBB8_14
.LBB8_8:
	movb	-42(%rbp), %al
	testb	$1, %al
	jne	.LBB8_10
	jmp	.LBB8_11
.LBB8_9:
	movq	-32(%rbp), %rax
	movq	(%rax), %rax
	movslq	(%rax), %rax
	cmpq	$1, %rax
	sete	%al
	movb	%al, -42(%rbp)
	jmp	.LBB8_8
.LBB8_10:
	movq	-40(%rbp), %rax
	movq	(%rax), %rdi
	callq	Data_Nat____field_S_0@PLT
	movq	%rax, %rcx
	movq	-32(%rbp), %rax
	movq	%rcx, -56(%rbp)
	movq	(%rax), %rdi
	callq	Data_Nat____field_S_0@PLT
	movq	-56(%rbp), %rdi
	movq	%rax, %rsi
	callq	"Data_Nat__nat-equal?"@PLT
	movb	%al, -44(%rbp)
	jmp	.LBB8_12
.LBB8_11:
	xorl	%eax, %eax
	movb	%al, -44(%rbp)
	jmp	.LBB8_12
.LBB8_12:
	movb	-44(%rbp), %al
	movb	%al, -41(%rbp)
	jmp	.LBB8_7
.LBB8_13:
	callq	rt_profile_call_exit@PLT
.LBB8_14:
	movb	-43(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end8:
	.size	"Data_Nat__nat-equal?", .Lfunc_end8-"Data_Nat__nat-equal?"
	.cfi_endproc

	.globl	"Data_Nat__nat-leq?"
	.prefalign	4, .Lfunc_end9, nop
	.type	"Data_Nat__nat-leq?",@function
"Data_Nat__nat-leq?":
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
	leaq	.Lprofile_name.26(%rip), %rdi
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
	movq	%rcx, %rsp
	movq	%rdx, (%rcx)
	movq	(%rcx), %rdi
	movq	(%rax), %rsi
	callq	"Data_Nat__nat-less?"@PLT
	movzbl	%al, %edi
	callq	"Data_Bool__not?"@PLT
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
	.size	"Data_Nat__nat-leq?", .Lfunc_end9-"Data_Nat__nat-leq?"
	.cfi_endproc

	.globl	"Data_Nat__nat-even?"
	.prefalign	4, .Lfunc_end10, nop
	.type	"Data_Nat__nat-even?",@function
"Data_Nat__nat-even?":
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
	je	.LBB10_2
	leaq	.Lprofile_name.27(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB10_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, -16(%rbp)
	movq	%rax, %rsp
	movq	%rcx, (%rax)
	movq	(%rax), %rax
	movslq	(%rax), %rax
	cmpq	$0, %rax
	jne	.LBB10_4
	movl	$1, %edi
	callq	rt_value_bool@PLT
	movq	%rax, -24(%rbp)
	jmp	.LBB10_5
.LBB10_4:
	movq	-16(%rbp), %rax
	movq	(%rax), %rax
	movslq	(%rax), %rcx
	xorl	%eax, %eax
	cmpq	$1, %rcx
	movb	%al, -25(%rbp)
	je	.LBB10_7
	jmp	.LBB10_6
.LBB10_5:
	movq	-24(%rbp), %rdi
	callq	rt_unbox_int@PLT
	movb	%al, -26(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB10_16
	jmp	.LBB10_17
.LBB10_6:
	movb	-25(%rbp), %al
	testb	$1, %al
	jne	.LBB10_8
	jmp	.LBB10_9
.LBB10_7:
	movq	-16(%rbp), %rax
	movq	(%rax), %rdi
	callq	Data_Nat____field_S_0@PLT
	movslq	(%rax), %rax
	cmpq	$0, %rax
	sete	%al
	movb	%al, -25(%rbp)
	jmp	.LBB10_6
.LBB10_8:
	xorl	%edi, %edi
	callq	rt_value_bool@PLT
	movq	%rax, -40(%rbp)
	jmp	.LBB10_10
.LBB10_9:
	movq	-16(%rbp), %rax
	movq	(%rax), %rax
	movslq	(%rax), %rcx
	xorl	%eax, %eax
	cmpq	$1, %rcx
	movb	%al, -41(%rbp)
	je	.LBB10_12
	jmp	.LBB10_11
.LBB10_10:
	movq	-40(%rbp), %rax
	movq	%rax, -24(%rbp)
	jmp	.LBB10_5
.LBB10_11:
	movb	-41(%rbp), %al
	testb	$1, %al
	jne	.LBB10_13
	jmp	.LBB10_14
.LBB10_12:
	movq	-16(%rbp), %rax
	movq	(%rax), %rdi
	callq	Data_Nat____field_S_0@PLT
	movslq	(%rax), %rax
	cmpq	$1, %rax
	sete	%al
	movb	%al, -41(%rbp)
	jmp	.LBB10_11
.LBB10_13:
	movq	-16(%rbp), %rax
	movq	(%rax), %rdi
	callq	Data_Nat____field_S_0@PLT
	movq	%rax, %rdi
	callq	Data_Nat____field_S_0@PLT
	movq	%rax, %rdi
	callq	"Data_Nat__nat-even?"@PLT
	andb	$1, %al
	movzbl	%al, %edi
	callq	rt_value_bool@PLT
	movq	%rax, -56(%rbp)
	jmp	.LBB10_15
.LBB10_14:
	leaq	.Lerr_file.29(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.28(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB10_15:
	movq	-56(%rbp), %rax
	movq	%rax, -40(%rbp)
	jmp	.LBB10_10
.LBB10_16:
	callq	rt_profile_call_exit@PLT
.LBB10_17:
	movb	-26(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end10:
	.size	"Data_Nat__nat-even?", .Lfunc_end10-"Data_Nat__nat-even?"
	.cfi_endproc

	.globl	Data_Nat__Z
	.prefalign	4, .Lfunc_end11, nop
	.type	Data_Nat__Z,@function
Data_Nat__Z:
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
.Lfunc_end11:
	.size	Data_Nat__Z, .Lfunc_end11-Data_Nat__Z
	.cfi_endproc

	.globl	Data_Nat__S
	.prefalign	4, .Lfunc_end12, nop
	.type	Data_Nat__S,@function
Data_Nat__S:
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
.Lfunc_end12:
	.size	Data_Nat__S, .Lfunc_end12-Data_Nat__S
	.cfi_endproc

	.weak	Data_Nat____field_S_0
	.prefalign	4, .Lfunc_end13, nop
	.type	Data_Nat____field_S_0,@function
Data_Nat____field_S_0:
	.cfi_startproc
	movq	8(%rdi), %rax
	retq
.Lfunc_end13:
	.size	Data_Nat____field_S_0, .Lfunc_end13-Data_Nat____field_S_0
	.cfi_endproc

	.type	__init_Data_Nat_guard,@object
	.local	__init_Data_Nat_guard
	.comm	__init_Data_Nat_guard,1,1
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
	.asciz	"nat-zero?"
	.size	.Lprofile_name, 10

	.type	.Lerr_msg,@object
.Lerr_msg:
	.asciz	"called undefined function 'nat-zero?'"
	.size	.Lerr_msg, 38

	.type	.Lerr_file,@object
.Lerr_file:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Nat.mon"
	.size	.Lerr_file, 56

	.type	.Lprofile_name.9,@object
.Lprofile_name.9:
	.asciz	"nat-pred?"
	.size	.Lprofile_name.9, 10

	.type	.Lerr_msg.10,@object
.Lerr_msg.10:
	.asciz	"called undefined function 'nat-pred?'"
	.size	.Lerr_msg.10, 38

	.type	.Lerr_file.11,@object
.Lerr_file.11:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Nat.mon"
	.size	.Lerr_file.11, 56

	.type	.Lprofile_name.12,@object
.Lprofile_name.12:
	.asciz	"nat-to-int"
	.size	.Lprofile_name.12, 11

	.type	.Lerr_msg.13,@object
.Lerr_msg.13:
	.asciz	"called undefined function 'nat-to-int'"
	.size	.Lerr_msg.13, 39

	.type	.Lerr_file.14,@object
.Lerr_file.14:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Nat.mon"
	.size	.Lerr_file.14, 56

	.type	.Lprofile_name.15,@object
.Lprofile_name.15:
	.asciz	"nat-add"
	.size	.Lprofile_name.15, 8

	.type	.Lerr_msg.16,@object
.Lerr_msg.16:
	.asciz	"called undefined function 'nat-add'"
	.size	.Lerr_msg.16, 36

	.type	.Lerr_file.17,@object
.Lerr_file.17:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Nat.mon"
	.size	.Lerr_file.17, 56

	.type	.Lprofile_name.18,@object
.Lprofile_name.18:
	.asciz	"nat-sub"
	.size	.Lprofile_name.18, 8

	.type	.Lerr_msg.19,@object
.Lerr_msg.19:
	.asciz	"called undefined function 'nat-sub'"
	.size	.Lerr_msg.19, 36

	.type	.Lerr_file.20,@object
.Lerr_file.20:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Nat.mon"
	.size	.Lerr_file.20, 56

	.type	.Lprofile_name.21,@object
.Lprofile_name.21:
	.asciz	"nat-mul"
	.size	.Lprofile_name.21, 8

	.type	.Lerr_msg.22,@object
.Lerr_msg.22:
	.asciz	"called undefined function 'nat-mul'"
	.size	.Lerr_msg.22, 36

	.type	.Lerr_file.23,@object
.Lerr_file.23:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Nat.mon"
	.size	.Lerr_file.23, 56

	.type	.Lprofile_name.24,@object
.Lprofile_name.24:
	.asciz	"nat-less?"
	.size	.Lprofile_name.24, 10

	.type	.Lprofile_name.25,@object
.Lprofile_name.25:
	.asciz	"nat-equal?"
	.size	.Lprofile_name.25, 11

	.type	.Lprofile_name.26,@object
.Lprofile_name.26:
	.asciz	"nat-leq?"
	.size	.Lprofile_name.26, 9

	.type	.Lprofile_name.27,@object
.Lprofile_name.27:
	.asciz	"nat-even?"
	.size	.Lprofile_name.27, 10

	.type	.Lerr_msg.28,@object
.Lerr_msg.28:
	.asciz	"called undefined function 'nat-even?'"
	.size	.Lerr_msg.28, 38

	.type	.Lerr_file.29,@object
.Lerr_file.29:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Data/Nat.mon"
	.size	.Lerr_file.29, 56

	.section	".note.GNU-stack","",@progbits
