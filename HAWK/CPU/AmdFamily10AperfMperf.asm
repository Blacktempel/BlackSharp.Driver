; SPDX-License-Identifier: MPL-2.0

; Reads the AMD Family 10h APERF and MPERF registers into consecutive 64-bit output fields.
; The caller masks interrupts and restores its saved flags.

PUBLIC ReadAmdFamily10AperfMperf

; Selects the actual-performance counter.
AMD_FAMILY_10H_APERF_MSR EQU 0E8h

; Selects the maximum-performance counter.
AMD_FAMILY_10H_MPERF_MSR EQU 0E7h

_TEXT SEGMENT

ReadAmdFamily10AperfMperf PROC
    mov r8, rcx
    mov ecx, AMD_FAMILY_10H_APERF_MSR
    rdmsr

    ; AMD Family 10h BKDG §2.4.5 allows at most three MOV instructions between these reads.
    mov r9d, eax
    mov r10d, edx
    mov ecx, AMD_FAMILY_10H_MPERF_MSR
    rdmsr

    mov DWORD PTR [r8], r9d
    mov DWORD PTR [r8 + 4], r10d
    mov DWORD PTR [r8 + 8], eax
    mov DWORD PTR [r8 + 12], edx
    ret
ReadAmdFamily10AperfMperf ENDP

_TEXT ENDS

END
