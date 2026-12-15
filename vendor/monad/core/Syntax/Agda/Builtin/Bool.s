	.att_syntax
	.file	"Builtin.Bool"
	.text
	.globl	__init_Builtin_Bool
	.prefalign	4, .Lfunc_end0, nop
	.type	__init_Builtin_Bool,@function
__init_Builtin_Bool:
	.cfi_startproc
	subq	$72, %rsp
	.cfi_def_cfa_offset 80
	testb	$1, __init_Builtin_Bool_guard(%rip)
	jne	.LBB0_2
	movb	$1, __init_Builtin_Bool_guard(%rip)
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
	callq	__init_Data_Bool@PLT
	callq	__init_Builtin_Nat@PLT
	callq	__init_Data_Nat@PLT
	movq	Builtin_Bool__true@GOTPCREL(%rip), %rax
	movb	$1, (%rax)
	movq	Builtin_Bool__t@GOTPCREL(%rip), %rax
	movb	$1, (%rax)
	movq	Builtin_Bool__false@GOTPCREL(%rip), %rax
	movb	$0, (%rax)
	movq	Builtin_Bool__f@GOTPCREL(%rip), %rax
	movb	$0, (%rax)
	addq	$72, %rsp
	.cfi_def_cfa_offset 8
	retq
.LBB0_2:
	.cfi_def_cfa_offset 80
	addq	$72, %rsp
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end0:
	.size	__init_Builtin_Bool, .Lfunc_end0-__init_Builtin_Bool
	.cfi_endproc

	.globl	Builtin_Bool__not
	.prefalign	4, .Lfunc_end1, nop
	.type	Builtin_Bool__not,@function
Builtin_Bool__not:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$48, %rsp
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
	movq	%rax, %rdx
	addq	$-16, %rdx
	movq	%rdx, -16(%rbp)
	movq	%rdx, %rsp
	andb	$1, %cl
	movb	%cl, -16(%rax)
	movb	-16(%rax), %al
	subb	$1, %al
	jne	.LBB1_4
	jmp	.LBB1_3
.LBB1_3:
	movq	Builtin_Bool__f@GOTPCREL(%rip), %rax
	movb	(%rax), %al
	andb	$1, %al
	movzbl	%al, %edi
	callq	rt_value_bool@PLT
	movq	%rax, -24(%rbp)
	jmp	.LBB1_5
.LBB1_4:
	movq	-16(%rbp), %rax
	movb	(%rax), %al
	testb	%al, %al
	je	.LBB1_6
	jmp	.LBB1_7
.LBB1_5:
	movq	-24(%rbp), %rdi
	callq	rt_unbox_int@PLT
	movb	%al, -25(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB1_9
	jmp	.LBB1_10
.LBB1_6:
	movq	-16(%rbp), %rax
	movb	(%rax), %al
	andb	$1, %al
	movzbl	%al, %edi
	callq	rt_value_bool@PLT
	movq	%rax, -40(%rbp)
	jmp	.LBB1_8
.LBB1_7:
	leaq	.Lerr_file(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB1_8:
	movq	-40(%rbp), %rax
	movq	%rax, -24(%rbp)
	jmp	.LBB1_5
.LBB1_9:
	callq	rt_profile_call_exit@PLT
.LBB1_10:
	movb	-25(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end1:
	.size	Builtin_Bool__not, .Lfunc_end1-Builtin_Bool__not
	.cfi_endproc

	.globl	"Builtin_Bool___∧_"
	.prefalign	4, .Lfunc_end2, nop
	.type	"Builtin_Bool___∧_",@function
"Builtin_Bool___∧_":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$48, %rsp
	movb	%sil, %al
	movb	%al, -2(%rbp)
	movb	%dil, %al
	movb	%al, -1(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB2_2
	leaq	.Lprofile_name.9(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB2_2:
	callq	__monad_live_checkpoint@PLT
	movb	-1(%rbp), %cl
	movb	-2(%rbp), %dl
	movq	%rsp, %rax
	movq	%rax, %rsi
	addq	$-16, %rsi
	movq	%rsi, -24(%rbp)
	movq	%rsi, %rsp
	andb	$1, %cl
	movb	%cl, -16(%rax)
	movq	%rsp, %rcx
	movq	%rcx, %rsi
	addq	$-16, %rsi
	movq	%rsi, -16(%rbp)
	movq	%rsi, %rsp
	andb	$1, %dl
	movb	%dl, -16(%rcx)
	movb	-16(%rax), %al
	subb	$1, %al
	jne	.LBB2_4
	jmp	.LBB2_3
.LBB2_3:
	movq	-16(%rbp), %rax
	movb	(%rax), %al
	andb	$1, %al
	movzbl	%al, %edi
	callq	rt_value_bool@PLT
	movq	%rax, -32(%rbp)
	jmp	.LBB2_5
.LBB2_4:
	movq	-24(%rbp), %rax
	movb	(%rax), %al
	testb	%al, %al
	je	.LBB2_6
	jmp	.LBB2_7
.LBB2_5:
	movq	-32(%rbp), %rdi
	callq	rt_unbox_int@PLT
	movb	%al, -33(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB2_9
	jmp	.LBB2_10
.LBB2_6:
	movq	Builtin_Bool__f@GOTPCREL(%rip), %rax
	movb	(%rax), %al
	andb	$1, %al
	movzbl	%al, %edi
	callq	rt_value_bool@PLT
	movq	%rax, -48(%rbp)
	jmp	.LBB2_8
.LBB2_7:
	leaq	.Lerr_file.11(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.10(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB2_8:
	movq	-48(%rbp), %rax
	movq	%rax, -32(%rbp)
	jmp	.LBB2_5
.LBB2_9:
	callq	rt_profile_call_exit@PLT
.LBB2_10:
	movb	-33(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end2:
	.size	"Builtin_Bool___∧_", .Lfunc_end2-"Builtin_Bool___∧_"
	.cfi_endproc

	.globl	"Builtin_Bool___∨_"
	.prefalign	4, .Lfunc_end3, nop
	.type	"Builtin_Bool___∨_",@function
"Builtin_Bool___∨_":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$48, %rsp
	movb	%sil, %al
	movb	%al, -2(%rbp)
	movb	%dil, %al
	movb	%al, -1(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB3_2
	leaq	.Lprofile_name.12(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB3_2:
	callq	__monad_live_checkpoint@PLT
	movb	-1(%rbp), %cl
	movb	-2(%rbp), %dl
	movq	%rsp, %rax
	movq	%rax, %rsi
	addq	$-16, %rsi
	movq	%rsi, -24(%rbp)
	movq	%rsi, %rsp
	andb	$1, %cl
	movb	%cl, -16(%rax)
	movq	%rsp, %rcx
	movq	%rcx, %rsi
	addq	$-16, %rsi
	movq	%rsi, -16(%rbp)
	movq	%rsi, %rsp
	andb	$1, %dl
	movb	%dl, -16(%rcx)
	movb	-16(%rax), %al
	subb	$1, %al
	jne	.LBB3_4
	jmp	.LBB3_3
.LBB3_3:
	movq	-24(%rbp), %rax
	movb	(%rax), %al
	andb	$1, %al
	movzbl	%al, %edi
	callq	rt_value_bool@PLT
	movq	%rax, -32(%rbp)
	jmp	.LBB3_5
.LBB3_4:
	movq	-24(%rbp), %rax
	movb	(%rax), %al
	testb	%al, %al
	je	.LBB3_6
	jmp	.LBB3_7
.LBB3_5:
	movq	-32(%rbp), %rdi
	callq	rt_unbox_int@PLT
	movb	%al, -33(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB3_9
	jmp	.LBB3_10
.LBB3_6:
	movq	-16(%rbp), %rax
	movb	(%rax), %al
	andb	$1, %al
	movzbl	%al, %edi
	callq	rt_value_bool@PLT
	movq	%rax, -48(%rbp)
	jmp	.LBB3_8
.LBB3_7:
	leaq	.Lerr_file.14(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.13(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB3_8:
	movq	-48(%rbp), %rax
	movq	%rax, -32(%rbp)
	jmp	.LBB3_5
.LBB3_9:
	callq	rt_profile_call_exit@PLT
.LBB3_10:
	movb	-33(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end3:
	.size	"Builtin_Bool___∨_", .Lfunc_end3-"Builtin_Bool___∨_"
	.cfi_endproc

	.globl	Builtin_Bool__if
	.prefalign	4, .Lfunc_end4, nop
	.type	Builtin_Bool__if,@function
Builtin_Bool__if:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$80, %rsp
	movq	%rdx, -24(%rbp)
	movq	%rsi, -16(%rbp)
	movb	%dil, %al
	movb	%al, -1(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB4_2
	leaq	.Lprofile_name.15(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB4_2:
	callq	__monad_live_checkpoint@PLT
	movb	-1(%rbp), %cl
	movq	-16(%rbp), %rsi
	movq	-24(%rbp), %rdx
	movq	%rsp, %rax
	movq	%rax, %rdi
	addq	$-16, %rdi
	movq	%rdi, -48(%rbp)
	movq	%rdi, %rsp
	andb	$1, %cl
	movb	%cl, -16(%rax)
	movq	%rsp, %rcx
	movq	%rcx, %rdi
	addq	$-16, %rdi
	movq	%rdi, -40(%rbp)
	movq	%rdi, %rsp
	movq	%rsi, -16(%rcx)
	movq	%rsp, %rcx
	movq	%rcx, %rsi
	addq	$-16, %rsi
	movq	%rsi, -32(%rbp)
	movq	%rsi, %rsp
	movq	%rdx, -16(%rcx)
	movb	-16(%rax), %al
	subb	$1, %al
	jne	.LBB4_4
	jmp	.LBB4_3
.LBB4_3:
	movq	-40(%rbp), %rax
	movq	(%rax), %rax
	movq	%rax, -56(%rbp)
	jmp	.LBB4_5
.LBB4_4:
	movq	-48(%rbp), %rax
	movb	(%rax), %al
	testb	%al, %al
	je	.LBB4_6
	jmp	.LBB4_7
.LBB4_5:
	movq	-56(%rbp), %rax
	movq	%rax, -64(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	jne	.LBB4_9
	jmp	.LBB4_10
.LBB4_6:
	movq	-32(%rbp), %rax
	movq	(%rax), %rax
	movq	%rax, -72(%rbp)
	jmp	.LBB4_8
.LBB4_7:
	leaq	.Lerr_file.17(%rip), %rdi
	xorl	%eax, %eax
	movl	%eax, %edx
	leaq	.Lerr_msg.16(%rip), %rcx
	movq	%rdx, %rsi
	callq	__monad_runtime_error@PLT
.LBB4_8:
	movq	-72(%rbp), %rax
	movq	%rax, -56(%rbp)
	jmp	.LBB4_5
.LBB4_9:
	callq	rt_profile_call_exit@PLT
.LBB4_10:
	movq	-64(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end4:
	.size	Builtin_Bool__if, .Lfunc_end4-Builtin_Bool__if
	.cfi_endproc

	.type	__init_Builtin_Bool_guard,@object
	.local	__init_Builtin_Bool_guard
	.comm	__init_Builtin_Bool_guard,1,1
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
	.type	Builtin_Bool__true,@object
	.bss
	.globl	Builtin_Bool__true
Builtin_Bool__true:
	.byte	0
	.size	Builtin_Bool__true, 1

	.type	Builtin_Bool__t,@object
	.globl	Builtin_Bool__t
Builtin_Bool__t:
	.byte	0
	.size	Builtin_Bool__t, 1

	.type	Builtin_Bool__false,@object
	.globl	Builtin_Bool__false
Builtin_Bool__false:
	.byte	0
	.size	Builtin_Bool__false, 1

	.type	Builtin_Bool__f,@object
	.globl	Builtin_Bool__f
Builtin_Bool__f:
	.byte	0
	.size	Builtin_Bool__f, 1

	.type	.Lprofile_name,@object
	.section	.rodata.str1.1,"aMS",@progbits,1
.Lprofile_name:
	.asciz	"not"
	.size	.Lprofile_name, 4

	.type	.Lerr_msg,@object
.Lerr_msg:
	.asciz	"called undefined function 'not'"
	.size	.Lerr_msg, 32

	.type	.Lerr_file,@object
.Lerr_file:
	.asciz	"/home/l/xos/projects/c/monadc/core/Syntax/Agda/Builtin/Bool.mon"
	.size	.Lerr_file, 64

	.type	.Lprofile_name.9,@object
.Lprofile_name.9:
	.asciz	"_\342\210\247_"
	.size	.Lprofile_name.9, 6

	.type	.Lerr_msg.10,@object
.Lerr_msg.10:
	.asciz	"called undefined function '_\342\210\247_'"
	.size	.Lerr_msg.10, 34

	.type	.Lerr_file.11,@object
.Lerr_file.11:
	.asciz	"/home/l/xos/projects/c/monadc/core/Syntax/Agda/Builtin/Bool.mon"
	.size	.Lerr_file.11, 64

	.type	.Lprofile_name.12,@object
.Lprofile_name.12:
	.asciz	"_\342\210\250_"
	.size	.Lprofile_name.12, 6

	.type	.Lerr_msg.13,@object
.Lerr_msg.13:
	.asciz	"called undefined function '_\342\210\250_'"
	.size	.Lerr_msg.13, 34

	.type	.Lerr_file.14,@object
.Lerr_file.14:
	.asciz	"/home/l/xos/projects/c/monadc/core/Syntax/Agda/Builtin/Bool.mon"
	.size	.Lerr_file.14, 64

	.type	.Lprofile_name.15,@object
.Lprofile_name.15:
	.asciz	"if"
	.size	.Lprofile_name.15, 3

	.type	.Lerr_msg.16,@object
.Lerr_msg.16:
	.asciz	"called undefined function 'if'"
	.size	.Lerr_msg.16, 31

	.type	.Lerr_file.17,@object
.Lerr_file.17:
	.asciz	"/home/l/xos/projects/c/monadc/core/Syntax/Agda/Builtin/Bool.mon"
	.size	.Lerr_file.17, 64

	.section	".note.GNU-stack","",@progbits
