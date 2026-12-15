	.att_syntax
	.file	"Control.Evaluation"
	.text
	.globl	__init_Control_Evaluation
	.prefalign	4, .Lfunc_end0, nop
	.type	__init_Control_Evaluation,@function
__init_Control_Evaluation:
	.cfi_startproc
	subq	$72, %rsp
	.cfi_def_cfa_offset 80
	testb	$1, __init_Control_Evaluation_guard(%rip)
	jne	.LBB0_2
	movb	$1, __init_Control_Evaluation_guard(%rip)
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
	callq	__init_Control_Applicative@PLT
	callq	__init_Data_Functor@PLT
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
	.size	__init_Control_Evaluation, .Lfunc_end0-__init_Control_Evaluation
	.cfi_endproc

	.globl	"Control_Evaluation__total-defer"
	.prefalign	4, .Lfunc_end1, nop
	.type	"Control_Evaluation__total-defer",@function
"Control_Evaluation__total-defer":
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
	xorl	%eax, %eax
	movl	%eax, %edi
	callq	Control_Evaluation__TotalDemandValue@PLT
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
	.size	"Control_Evaluation__total-defer", .Lfunc_end1-"Control_Evaluation__total-defer"
	.cfi_endproc

	.globl	"Control_Evaluation__total-pure"
	.prefalign	4, .Lfunc_end2, nop
	.type	"Control_Evaluation__total-pure",@function
"Control_Evaluation__total-pure":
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
	callq	Control_Evaluation__TotalDemandValue@PLT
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
	.size	"Control_Evaluation__total-pure", .Lfunc_end2-"Control_Evaluation__total-pure"
	.cfi_endproc

	.globl	"Control_Evaluation__forget-total"
	.prefalign	4, .Lfunc_end3, nop
	.type	"Control_Evaluation__forget-total",@function
"Control_Evaluation__forget-total":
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
	callq	Control_Evaluation____field_TotalDemandValue_0@PLT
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
	.size	"Control_Evaluation__forget-total", .Lfunc_end3-"Control_Evaluation__forget-total"
	.cfi_endproc

	.globl	"Control_Evaluation__demand-total"
	.prefalign	4, .Lfunc_end4, nop
	.type	"Control_Evaluation__demand-total",@function
"Control_Evaluation__demand-total":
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
	je	.LBB4_2
	leaq	.Lprofile_name.11(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB4_2:
	callq	__monad_live_checkpoint@PLT
	movq	-8(%rbp), %rcx
	movq	%rsp, %rax
	movq	%rax, %rdx
	addq	$-16, %rdx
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
	jmp	.LBB4_4
.LBB4_6:
	callq	rt_profile_call_exit@PLT
.LBB4_7:
	xorl	%eax, %eax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end4:
	.size	"Control_Evaluation__demand-total", .Lfunc_end4-"Control_Evaluation__demand-total"
	.cfi_endproc

	.globl	Control_Evaluation__TotalDemandValue
	.prefalign	4, .Lfunc_end5, nop
	.type	Control_Evaluation__TotalDemandValue,@function
Control_Evaluation__TotalDemandValue:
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
.Lfunc_end5:
	.size	Control_Evaluation__TotalDemandValue, .Lfunc_end5-Control_Evaluation__TotalDemandValue
	.cfi_endproc

	.weak	Control_Evaluation____field_TotalDemandValue_0
	.prefalign	4, .Lfunc_end6, nop
	.type	Control_Evaluation____field_TotalDemandValue_0,@function
Control_Evaluation____field_TotalDemandValue_0:
	.cfi_startproc
	movq	8(%rdi), %rax
	retq
.Lfunc_end6:
	.size	Control_Evaluation____field_TotalDemandValue_0, .Lfunc_end6-Control_Evaluation____field_TotalDemandValue_0
	.cfi_endproc

	.type	__init_Control_Evaluation_guard,@object
	.local	__init_Control_Evaluation_guard
	.comm	__init_Control_Evaluation_guard,1,1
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
	.asciz	"total-defer"
	.size	.Lprofile_name, 12

	.type	.Lprofile_name.9,@object
.Lprofile_name.9:
	.asciz	"total-pure"
	.size	.Lprofile_name.9, 11

	.type	.Lprofile_name.10,@object
.Lprofile_name.10:
	.asciz	"forget-total"
	.size	.Lprofile_name.10, 13

	.type	.Lerr_msg,@object
.Lerr_msg:
	.asciz	"called undefined function 'forget-total'"
	.size	.Lerr_msg, 41

	.type	.Lerr_file,@object
.Lerr_file:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Control/Evaluation.mon"
	.size	.Lerr_file, 66

	.type	.Lprofile_name.11,@object
.Lprofile_name.11:
	.asciz	"demand-total"
	.size	.Lprofile_name.11, 13

	.type	.Lerr_msg.12,@object
.Lerr_msg.12:
	.asciz	"called undefined function 'demand-total'"
	.size	.Lerr_msg.12, 41

	.type	.Lerr_file.13,@object
.Lerr_file.13:
	.asciz	"/home/l/xos/projects/c/monadc/core/prelude/Control/Evaluation.mon"
	.size	.Lerr_file.13, 66

	.section	".note.GNU-stack","",@progbits
