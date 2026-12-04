; SPDX-License-Identifier: MPL-2.0

; Executes a firmware SMI call with the supplied 32-bit register frame.
; The helper preserves the Windows x64 non-volatile registers it uses.

PUBLIC ExecuteSmiCall

_TEXT SEGMENT

ExecuteSmiCall PROC
    push rbx
    push rsi
    push rdi

    mov r8, rcx
    mov eax, DWORD PTR [r8]
    mov ebx, DWORD PTR [r8 + 4]
    mov ecx, DWORD PTR [r8 + 8]
    mov edx, DWORD PTR [r8 + 12]
    mov esi, DWORD PTR [r8 + 16]
    mov edi, DWORD PTR [r8 + 20]

    ; Execute the Dell port sequence and capture the firmware carry result.
    mov DWORD PTR [r8 + 24], 0
    clc
    out 0B2h, al
    out 084h, al
    setc BYTE PTR [r8 + 24]

    mov DWORD PTR [r8], eax
    mov DWORD PTR [r8 + 4], ebx
    mov DWORD PTR [r8 + 8], ecx
    mov DWORD PTR [r8 + 12], edx
    mov DWORD PTR [r8 + 16], esi
    mov DWORD PTR [r8 + 20], edi

    pop rdi
    pop rsi
    pop rbx
    ret
ExecuteSmiCall ENDP

_TEXT ENDS

END
