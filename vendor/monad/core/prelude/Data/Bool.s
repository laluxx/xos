	.att_syntax
	.file	"Data.Bool"
	.text
	.globl	__init_Data_Bool
	.prefalign	4, .Lfunc_end0, nop
	.type	__init_Data_Bool,@function
__init_Data_Bool:
	.cfi_startproc
	subq	$72, %rsp
	.cfi_def_cfa_offset 80
	testb	$1, __init_Data_Bool_guard(%rip)
	jne	.LBB0_2
	movb	$1, __init_Data_Bool_guard(%rip)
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
	addq	$72, %rsp
	.cfi_def_cfa_offset 8
	retq
.LBB0_2:
	.cfi_def_cfa_offset 80
	addq	$72, %rsp
	.cfi_def_cfa_offset 8
	retq
.Lfunc_end0:
	.size	__init_Data_Bool, .Lfunc_end0-__init_Data_Bool
	.cfi_endproc

	.globl	Data_Bool__bool
	.prefalign	4, .Lfunc_end1, nop
	.type	Data_Bool__bool,@function
Data_Bool__bool:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$64, %rsp
	movq	%rsi, -24(%rbp)
	movq	%rdi, -16(%rbp)
	movb	%dl, %al
	movb	%al, -1(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB1_2
	leaq	.Lprofile_name(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB1_2:
	callq	__monad_live_checkpoint@PLT
	movq	-16(%rbp), %rsi
	movq	-24(%rbp), %rdx
	movb	-1(%rbp), %cl
	movq	%rsp, %rax
	movq	%rax, %rdi
	addq	$-16, %rdi
	movq	%rdi, -40(%rbp)
	movq	%rdi, %rsp
	movq	%rsi, -16(%rax)
	movq	%rsp, %rax
	movq	%rax, %rsi
	addq	$-16, %rsi
	movq	%rsi, -32(%rbp)
	movq	%rsi, %rsp
	movq	%rdx, -16(%rax)
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	andb	$1, %cl
	movb	%cl, (%rax)
	testb	$1, (%rax)
	jne	.LBB1_3
	jmp	.LBB1_4
.LBB1_3:
	movq	-32(%rbp), %rax
	movq	(%rax), %rax
	movq	%rax, -48(%rbp)
	jmp	.LBB1_5
.LBB1_4:
	movq	-40(%rbp), %rax
	movq	(%rax), %rax
	movq	%rax, -48(%rbp)
.LBB1_5:
	movq	-48(%rbp), %rax
	movq	%rax, -56(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB1_7
	callq	rt_profile_call_exit@PLT
.LBB1_7:
	movq	-56(%rbp), %rax
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end1:
	.size	Data_Bool__bool, .Lfunc_end1-Data_Bool__bool
	.cfi_endproc

	.globl	"Data_Bool__not?"
	.prefalign	4, .Lfunc_end2, nop
	.type	"Data_Bool__not?",@function
"Data_Bool__not?":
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
	je	.LBB2_2
	leaq	.Lprofile_name.9(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB2_2:
	callq	__monad_live_checkpoint@PLT
	movb	-1(%rbp), %cl
	movq	%rsp, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	andb	$1, %cl
	movb	%cl, (%rax)
	testb	$1, (%rax)
	jne	.LBB2_3
	jmp	.LBB2_4
.LBB2_3:
	xorl	%eax, %eax
	movb	%al, -2(%rbp)
	jmp	.LBB2_5
.LBB2_4:
	movb	$1, %al
	movb	%al, -2(%rbp)
	jmp	.LBB2_5
.LBB2_5:
	movb	-2(%rbp), %al
	movb	%al, -3(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB2_7
	callq	rt_profile_call_exit@PLT
.LBB2_7:
	movb	-3(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end2:
	.size	"Data_Bool__not?", .Lfunc_end2-"Data_Bool__not?"
	.cfi_endproc

	.globl	"Data_Bool__and?"
	.prefalign	4, .Lfunc_end3, nop
	.type	"Data_Bool__and?",@function
"Data_Bool__and?":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$32, %rsp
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
	movb	-1(%rbp), %sil
	movb	-2(%rbp), %dl
	movq	%rsp, %rcx
	movq	%rcx, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	andb	$1, %sil
	movb	%sil, -16(%rcx)
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -16(%rbp)
	movq	%rcx, %rsp
	andb	$1, %dl
	movb	%dl, (%rcx)
	testb	$1, (%rax)
	jne	.LBB3_3
	jmp	.LBB3_4
.LBB3_3:
	movq	-16(%rbp), %rax
	movb	(%rax), %al
	movb	%al, -17(%rbp)
	jmp	.LBB3_5
.LBB3_4:
	xorl	%eax, %eax
	movb	%al, -17(%rbp)
	jmp	.LBB3_5
.LBB3_5:
	movb	-17(%rbp), %al
	movb	%al, -18(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB3_7
	callq	rt_profile_call_exit@PLT
.LBB3_7:
	movb	-18(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end3:
	.size	"Data_Bool__and?", .Lfunc_end3-"Data_Bool__and?"
	.cfi_endproc

	.globl	"Data_Bool__or?"
	.prefalign	4, .Lfunc_end4, nop
	.type	"Data_Bool__or?",@function
"Data_Bool__or?":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$32, %rsp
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
	movq	%rsp, %rcx
	movq	%rcx, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	andb	$1, %sil
	movb	%sil, -16(%rcx)
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -16(%rbp)
	movq	%rcx, %rsp
	andb	$1, %dl
	movb	%dl, (%rcx)
	testb	$1, (%rax)
	jne	.LBB4_3
	jmp	.LBB4_4
.LBB4_3:
	movb	$1, %al
	movb	%al, -17(%rbp)
	jmp	.LBB4_5
.LBB4_4:
	movq	-16(%rbp), %rax
	movb	(%rax), %al
	movb	%al, -17(%rbp)
.LBB4_5:
	movb	-17(%rbp), %al
	movb	%al, -18(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB4_7
	callq	rt_profile_call_exit@PLT
.LBB4_7:
	movb	-18(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end4:
	.size	"Data_Bool__or?", .Lfunc_end4-"Data_Bool__or?"
	.cfi_endproc

	.globl	"Data_Bool__xor?"
	.prefalign	4, .Lfunc_end5, nop
	.type	"Data_Bool__xor?",@function
"Data_Bool__xor?":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$32, %rsp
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
	andb	$1, %sil
	movb	%sil, -16(%rcx)
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -16(%rbp)
	movq	%rcx, %rsp
	andb	$1, %dl
	movb	%dl, (%rcx)
	testb	$1, (%rax)
	jne	.LBB5_3
	jmp	.LBB5_4
.LBB5_3:
	movq	-16(%rbp), %rax
	movb	(%rax), %al
	movzbl	%al, %edi
	callq	"Data_Bool__not?"@PLT
	movb	%al, -17(%rbp)
	jmp	.LBB5_5
.LBB5_4:
	movq	-16(%rbp), %rax
	movb	(%rax), %al
	movb	%al, -17(%rbp)
.LBB5_5:
	movb	-17(%rbp), %al
	movb	%al, -18(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB5_7
	callq	rt_profile_call_exit@PLT
.LBB5_7:
	movb	-18(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end5:
	.size	"Data_Bool__xor?", .Lfunc_end5-"Data_Bool__xor?"
	.cfi_endproc

	.globl	"Data_Bool__implies?"
	.prefalign	4, .Lfunc_end6, nop
	.type	"Data_Bool__implies?",@function
"Data_Bool__implies?":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$32, %rsp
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
	movq	%rsp, %rcx
	movq	%rcx, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	andb	$1, %sil
	movb	%sil, -16(%rcx)
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -16(%rbp)
	movq	%rcx, %rsp
	andb	$1, %dl
	movb	%dl, (%rcx)
	testb	$1, (%rax)
	jne	.LBB6_3
	jmp	.LBB6_4
.LBB6_3:
	movq	-16(%rbp), %rax
	movb	(%rax), %al
	movb	%al, -17(%rbp)
	jmp	.LBB6_5
.LBB6_4:
	movb	$1, %al
	movb	%al, -17(%rbp)
	jmp	.LBB6_5
.LBB6_5:
	movb	-17(%rbp), %al
	movb	%al, -18(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB6_7
	callq	rt_profile_call_exit@PLT
.LBB6_7:
	movb	-18(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end6:
	.size	"Data_Bool__implies?", .Lfunc_end6-"Data_Bool__implies?"
	.cfi_endproc

	.globl	"Data_Bool__iff?"
	.prefalign	4, .Lfunc_end7, nop
	.type	"Data_Bool__iff?",@function
"Data_Bool__iff?":
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	subq	$32, %rsp
	movb	%sil, %al
	movb	%al, -2(%rbp)
	movb	%dil, %al
	movb	%al, -1(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB7_2
	leaq	.Lprofile_name.14(%rip), %rdi
	callq	rt_profile_call_enter@PLT
.LBB7_2:
	callq	__monad_live_checkpoint@PLT
	movb	-1(%rbp), %sil
	movb	-2(%rbp), %dl
	movq	%rsp, %rcx
	movq	%rcx, %rax
	addq	$-16, %rax
	movq	%rax, %rsp
	andb	$1, %sil
	movb	%sil, -16(%rcx)
	movq	%rsp, %rcx
	addq	$-16, %rcx
	movq	%rcx, -16(%rbp)
	movq	%rcx, %rsp
	andb	$1, %dl
	movb	%dl, (%rcx)
	testb	$1, (%rax)
	jne	.LBB7_3
	jmp	.LBB7_4
.LBB7_3:
	movq	-16(%rbp), %rax
	movb	(%rax), %al
	movb	%al, -17(%rbp)
	jmp	.LBB7_5
.LBB7_4:
	movq	-16(%rbp), %rax
	movb	(%rax), %al
	movzbl	%al, %edi
	callq	"Data_Bool__not?"@PLT
	movb	%al, -17(%rbp)
.LBB7_5:
	movb	-17(%rbp), %al
	movb	%al, -18(%rbp)
	movq	rt_profile_call_stack_enabled@GOTPCREL(%rip), %rax
	movl	(%rax), %eax
	cmpl	$0, %eax
	je	.LBB7_7
	callq	rt_profile_call_exit@PLT
.LBB7_7:
	movb	-18(%rbp), %al
	movq	%rbp, %rsp
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
.Lfunc_end7:
	.size	"Data_Bool__iff?", .Lfunc_end7-"Data_Bool__iff?"
	.cfi_endproc

	.type	__init_Data_Bool_guard,@object
	.local	__init_Data_Bool_guard
	.comm	__init_Data_Bool_guard,1,1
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
	.asciz	"Bool.bool"
	.size	.Lprofile_name, 10

	.type	.Lprofile_name.9,@object
.Lprofile_name.9:
	.asciz	"Bool.not?"
	.size	.Lprofile_name.9, 10

	.type	.Lprofile_name.10,@object
.Lprofile_name.10:
	.asciz	"Bool.and?"
	.size	.Lprofile_name.10, 10

	.type	.Lprofile_name.11,@object
.Lprofile_name.11:
	.asciz	"Bool.or?"
	.size	.Lprofile_name.11, 9

	.type	.Lprofile_name.12,@object
.Lprofile_name.12:
	.asciz	"Bool.xor?"
	.size	.Lprofile_name.12, 10

	.type	.Lprofile_name.13,@object
.Lprofile_name.13:
	.asciz	"Bool.implies?"
	.size	.Lprofile_name.13, 14

	.type	.Lprofile_name.14,@object
.Lprofile_name.14:
	.asciz	"Bool.iff?"
	.size	.Lprofile_name.14, 10

	.section	".note.GNU-stack","",@progbits
