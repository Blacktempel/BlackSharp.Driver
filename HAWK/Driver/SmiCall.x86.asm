; SPDX-License-Identifier: MPL-2.0

; Executes a firmware SMI call with the supplied 32-bit register frame.
; The helper preserves the Windows x86 non-volatile registers it uses.

.386
.model flat, C
option casemap:none

PUBLIC ExecuteSmiCall

_TEXT SEGMENT

ExecuteSmiCall PROC
    push ebp
    mov ebp, DWORD PTR [esp + 8]
    push ebx
    push esi
    push edi

    mov eax, DWORD PTR [ebp]
    mov ebx, DWORD PTR [ebp + 4]
    mov ecx, DWORD PTR [ebp + 8]
    mov edx, DWORD PTR [ebp + 12]
    mov esi, DWORD PTR [ebp + 16]
    mov edi, DWORD PTR [ebp + 20]

    ; Execute the Dell port sequence and capture the firmware carry result.
    mov DWORD PTR [ebp + 24], 0
    clc
    out 0B2h, al
    out 084h, al
    setc BYTE PTR [ebp + 24]

    mov DWORD PTR [ebp], eax
    mov DWORD PTR [ebp + 4], ebx
    mov DWORD PTR [ebp + 8], ecx
    mov DWORD PTR [ebp + 12], edx
    mov DWORD PTR [ebp + 16], esi
    mov DWORD PTR [ebp + 20], edi

    pop edi
    pop esi
    pop ebx
    pop ebp
    ret
ExecuteSmiCall ENDP

_TEXT ENDS

END
