.arm
	.section .vitalink.fstubs.taihenUnsafe,"ax",%progbits
	.align 4
	.global scStubTaiLoadStartModuleForPidForUser
	.type scStubTaiLoadStartModuleForPidForUser, %function
scStubTaiLoadStartModuleForPidForUser:
	.word 0x00000000
	.word 0xB2B67326
	.word 0xE853ABCB
	.inst 0xE320F000
	.size scStubTaiLoadStartModuleForPidForUser, 16

	.section .note.GNU-stack,"",%progbits

.section .note.GNU-stack,"",%progbits
