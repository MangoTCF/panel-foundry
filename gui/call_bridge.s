.intel_syntax noprefix
.text

# The per-site stub supplies its registration index in the volatile r10.
# The stock return address and stack arguments stay on the original frame,
# so either tail-calling the native target or returning a substitute is possible.
.globl guiCallBridge
.seh_proc guiCallBridge
guiCallBridge:
    sub rsp, 0xa8
    .seh_stackalloc 0xa8
    .seh_endprologue
    mov [rsp+0x20], rcx
    mov [rsp+0x28], rdx
    mov [rsp+0x30], r8
    mov [rsp+0x38], r9
    movups [rsp+0x40], xmm0
    movups [rsp+0x50], xmm1
    movups [rsp+0x60], xmm2
    movups [rsp+0x70], xmm3
    lea rax, [rsp+0xd0]
    mov [rsp+0x80], rax
    mov qword ptr [rsp+0x88], 0
    xorps xmm4, xmm4
    movups [rsp+0x90], xmm4
    mov ecx, r10d
    lea rdx, [rsp+0x20]
    call guiDispatchCall
    test rax, rax
    jz .LreplaceResult
    mov r11, rax
    mov rcx, [rsp+0x20]
    mov rdx, [rsp+0x28]
    mov r8, [rsp+0x30]
    mov r9, [rsp+0x38]
    movups xmm0, [rsp+0x40]
    movups xmm1, [rsp+0x50]
    movups xmm2, [rsp+0x60]
    movups xmm3, [rsp+0x70]
    add rsp, 0xa8
    jmp r11
.LreplaceResult:
    mov rax, [rsp+0x88]
    movups xmm0, [rsp+0x90]
    add rsp, 0xa8
    ret
.seh_endproc
