.intel_syntax noprefix
.text

# These hooks run inside the stock building toolbar function. The version table
# in wrsr_gui.cpp checks the displaced instructions before enabling the adapter.
# The native frame keeps the visible count at rsp+58h and the hidden count at
# rsp+50h. Its 12th slot is the game's own overflow button.
.macro begin_toolbar anchor
    sub rsp, 0x30
    mov dword ptr [rsp+0x20], r14d
    mov ecx, \anchor
    mov rdx, r13
    mov r8, r15
    mov r9, r12
    call guiBeginToolbar
    add rsp, 0x30
.endm

guiNextSlot:
    mov eax, dword ptr [rsp+0x58]
    mov r11d, dword ptr [rsp+0x50]
    mov r14d, dword ptr [rip+guiCurrentEnabled]
    jmp qword ptr [rip+guiSlotLayout]

.globl guiAtRelocation
guiAtRelocation:
    mov ecx, dword ptr [rsp+0x60]
    inc ecx
    cmp dword ptr [rsp+0x54], ecx
    jne guiStockRelocation
    begin_toolbar 1
    cmp qword ptr [rip+guiCurrentTexture], 0
    jne guiNextSlot
guiStockRelocation:
    mov r11d, dword ptr [rsp+0x50]
    mov ecx, dword ptr [rsp+0x60]
    inc ecx
    mov dword ptr [rsp+0x60], ecx
    mov edx, dword ptr [rsp+0x54]
    mov eax, dword ptr [rsp+0x58]
    cmp edx, ecx
    jmp qword ptr [rip+guiRelocationResume]

.globl guiAtToolbarEnd
guiAtToolbarEnd:
    begin_toolbar 2
    cmp qword ptr [rip+guiCurrentTexture], 0
    jne guiNextSlot
guiStockToolbarEnd:
    test ebx, ebx
    jne .Loverflow
    cmp byte ptr [r15+0x6c4], sil
    je .LnoOverflow
.Loverflow:
    jmp qword ptr [rip+guiOverflowButton]
.LnoOverflow:
    jmp qword ptr [rip+guiToolbarEnd]

.globl guiAtTexture
guiAtTexture:
    mov rbx, qword ptr [rip+guiCurrentTexture]
    test rbx, rbx
    jne .Lbind
    mov rbx, qword ptr [r13+0xb6a0]
.Lbind:
    mov rdi, qword ptr [rbx]
    mov rcx, qword ptr [rip+guiTextureManager]
    jmp qword ptr [rip+guiBindTexture]

.globl guiAtActionId
guiAtActionId:
    mov rax, qword ptr [rip+guiCurrentId]
    test rax, rax
    jz .LstockId
    mov qword ptr [rsp+0x38], 0
    jmp qword ptr [rip+guiActionIdResume]
.LstockId:
    lea rax, [rbp+0xca0]
    mov qword ptr [rsp+0x38], rax
    mov rax, qword ptr [rip+guiStockActionId]
    jmp qword ptr [rip+guiActionIdResume]

.globl guiAtTooltip
guiAtTooltip:
    mov rax, qword ptr [rip+guiCurrentTooltip]
    test rax, rax
    jne .LtooltipReady
    call guiStockRelocationTooltip
.LtooltipReady:
    jmp qword ptr [rip+guiTooltipResume]

.globl guiAtClick
guiAtClick:
    cmp qword ptr [rip+guiCurrentTexture], 0
    jne .LcustomClick
    mov rcx, r13
    mov rdx, qword ptr [rip+guiStockToolName]
    call qword ptr [rip+guiFindTool]
    jmp qword ptr [rip+guiClickResume]
.LcustomClick:
    call guiActivate
    jmp qword ptr [rip+guiDrawSlot]

.globl guiAtTutorial
guiAtTutorial:
    cmp qword ptr [rip+guiCurrentTexture], 0
    jne .LadvanceSlot
    mov rdx, qword ptr [rip+guiTutorialFlag]
    cmp dword ptr [rdx], -1
    je .LadvanceSlot
    mov rdx, qword ptr [rip+guiTutorialTool]
    jmp qword ptr [rip+guiTutorialResume]
.LadvanceSlot:
    jmp qword ptr [rip+guiAdvanceSlot]

.globl guiAtSlotEnd
guiAtSlotEnd:
    cmp qword ptr [rip+guiCurrentTexture], 0
    je .LoriginalSlotEnd
    call guiAdvanceToolbar
    cmp qword ptr [rip+guiCurrentTexture], 0
    jne guiNextSlot
    mov r11d, dword ptr [rsp+0x50]
    cmp dword ptr [rip+guiAnchor], 2
    jne .LbackToRelocation
    mov ebx, r11d
    mov rdi, qword ptr [rsp+0x68]
    mov r14d, dword ptr [rsp+0x58]
    jmp guiStockToolbarEnd
.LbackToRelocation:
    mov r14d, dword ptr [rip+guiStockCount]
    mov rdi, qword ptr [rsp+0x68]
    jmp guiStockRelocation
.LoriginalSlotEnd:
    inc ecx
    mov dword ptr [rsp+0x60], ecx
    cmp edx, ecx
    jne .LskipStockEducated
    jmp qword ptr [rip+guiEducatedSlot]
.LskipStockEducated:
    jmp qword ptr [rip+guiAfterEducatedSlot]

# Append to the game's menu text array. The game draws and handles clicks
# for the additional entries.
.globl guiAtMainMenuEnd
guiAtMainMenuEnd:
    mov rcx, rbx
    call guiComposeMainMenu
    inc dword ptr [rbx+0x11e0]
guiStockMenuFooter:
    mov rax, qword ptr [rip+guiTextureManager]
    mov rcx, qword ptr [rax]
    mov rax, qword ptr [rcx]
    jmp qword ptr [rip+guiMainMenuResume]

.globl guiAtMainMenuEntry
guiAtMainMenuEntry:
    mov rcx, rbx
    call guiComposeMainMenuPage
    test eax, eax
    jne .LmenuPageReady
    call guiStockMainMenuTitle
    jmp qword ptr [rip+guiMainMenuStockTitleResume]
.LmenuPageReady:
    # The stock prologue normally zeros rdi while copying the stock title.
    xor edi, edi
    jmp guiStockMenuFooter

# The native popup controller has already prepared the frame here. Its shell
# continues with acceptance and cleanup after our call to the body.
.globl guiAtPopupBody
guiAtPopupBody:
    mov rcx, rbx
    call guiComposePopupBody
    jmp qword ptr [rip+guiPopupBodyResume]

.globl guiAtMainMenuWorkshop
guiAtMainMenuWorkshop:
    mov rcx, rbx
    call guiComposeWorkshopEntries
    inc dword ptr [rbx+0x11e0]
    mov rcx, qword ptr [rip+guiLanguage]
    mov edx, 0x25a
    jmp qword ptr [rip+guiMainMenuWorkshopResume]

.globl guiAtMenuCanvas
guiAtMenuCanvas:
    call guiDrawMenuCanvas
    jmp qword ptr [rip+guiMenuCanvasResume]
