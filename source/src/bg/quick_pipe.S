/* vita-headers SceThreadmgr NIDs, firmware 3.60+, named message pipe access. */
.arm
.section .vitalink.fstubs.SceThreadmgr,"ax",%progbits
.align 4
.global vqOpenPipe
.type vqOpenPipe,%function
vqOpenPipe:
.word 0,0x859A24B1,0x0E1CB9F6
.inst 0xE320F000
.size vqOpenPipe,16
.align 4
.global vqClosePipe
.type vqClosePipe,%function
vqClosePipe:
.word 0,0x859A24B1,0x1305A065
.inst 0xE320F000
.size vqClosePipe,16
.section .note.GNU-stack,"",%progbits
