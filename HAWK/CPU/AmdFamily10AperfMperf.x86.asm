; SPDX-License-Identifier: MPL-2.0

; Reads the AMD Family 10h APERF and MPERF registers into consecutive 64-bit output fields.
; This cdecl leaf uses the second argument as scratch space.

.586p
.model flat, C
option casemap:none

PUBLIC ReadAmdFamily10AperfMperf

; Selects the actual-performance counter.
AMD_FAMILY_10H_APERF_MSR EQU 0E8h

; Selects the maximum-performance counter.
AMD_FAMILY_10H_MPERF_MSR EQU 0E7h

_TEXT SEGMENT

ReadAmdFamily10AperfMperf PROC
    mov ecx, AMD_FAMILY_10H_APERF_MSR
    rdmsr

    ; Preserve APERF in the scratch argument using only the three MOVs allowed by the Family 10h BKDG.
    mov DWORD PTR [esp + 8], eax
    mov DWORD PTR [esp + 12], edx
    mov ecx, AMD_FAMILY_10H_MPERF_MSR
    rdmsr

    ; Copy both counters to the first argument once both reads have completed.
    mov ecx, DWORD PTR [esp + 4]
    mov DWORD PTR [ecx + 8], eax
    mov DWORD PTR [ecx + 12], edx
    mov eax, DWORD PTR [esp + 8]
    mov edx, DWORD PTR [esp + 12]
    mov DWORD PTR [ecx], eax
    mov DWORD PTR [ecx + 4], edx
    ret
ReadAmdFamily10AperfMperf ENDP

_TEXT ENDS

END
