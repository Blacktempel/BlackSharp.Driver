// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <ntddk.h>

#include <IOCTL.h>

namespace CpuAccess
{
    /// <summary>
    /// Initializes.
    /// </summary>
    void Initialize();

    _IRQL_requires_(PASSIVE_LEVEL)
    /// <summary>
    /// Closes the file object's CPU session and releases its reserved counters.
    /// </summary>
    /// <param name="fileObject">The file object associated with the cleanup request.</param>
    /// <remarks>
    /// Call at <c>PASSIVE_LEVEL</c>.
    /// </remarks>
    void CleanupSession(PFILE_OBJECT fileObject);

    /// <summary>
    /// Handles the CPUID I/O control request.
    /// </summary>
    /// <param name="buffer">The buffer that receives or supplies the native data.</param>
    /// <param name="inputLength">The input length used by the operation.</param>
    /// <param name="outputLength">The capacity of the output buffer, in bytes.</param>
    /// <param name="information">Receives the number of bytes written to the output buffer.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS HandleCpuid(void* buffer, uint32 inputLength, uint32 outputLength, uint64& information);

    /// <summary>
    /// Handles the read MSR I/O control request.
    /// </summary>
    /// <param name="buffer">The buffer that receives or supplies the native data.</param>
    /// <param name="inputLength">The input length used by the operation.</param>
    /// <param name="outputLength">The capacity of the output buffer, in bytes.</param>
    /// <param name="information">Receives the number of bytes written to the output buffer.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS HandleReadMsr(void* buffer, uint32 inputLength, uint32 outputLength, uint64& information);

    /// <summary>
    /// Reads each allowed register in a batch on a single logical processor.
    /// </summary>
    /// <param name="buffer">The shared request and response buffer.</param>
    /// <param name="inputLength">The size of the supplied header and entries in bytes.</param>
    /// <param name="outputLength">The capacity of the response buffer in bytes.</param>
    /// <param name="information">Receives the size of the completed batch in bytes.</param>
    /// <returns>An NTSTATUS code for the batch; individual read statuses are stored in the entries.</returns>
    NTSTATUS HandleReadMsrBatch(void* buffer, uint32 inputLength, uint32 outputLength, uint64& information);

    /// <summary>
    /// Handles the write MSR I/O control request.
    /// </summary>
    /// <param name="buffer">The buffer that receives or supplies the native data.</param>
    /// <param name="inputLength">The input length used by the operation.</param>
    /// <param name="information">Receives the number of bytes written to the output buffer.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS HandleWriteMsr(void* buffer, uint32 inputLength, uint64& information);

    /// <summary>
    /// Handles the measure clock I/O control request.
    /// </summary>
    /// <param name="fileObject">The file object that owns any Family 10h counter reservation.</param>
    /// <param name="buffer">The buffer that receives or supplies the native data.</param>
    /// <param name="inputLength">The input length used by the operation.</param>
    /// <param name="outputLength">The capacity of the output buffer, in bytes.</param>
    /// <param name="information">Receives the number of bytes written to the output buffer.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS HandleMeasureClock(PFILE_OBJECT fileObject, void* buffer, uint32 inputLength, uint32 outputLength, uint64& information);

    /// <summary>
    /// Handles the Intel oc mailbox I/O control request.
    /// </summary>
    /// <param name="buffer">The buffer that receives or supplies the native data.</param>
    /// <param name="inputLength">The input length used by the operation.</param>
    /// <param name="outputLength">The capacity of the output buffer, in bytes.</param>
    /// <param name="write">The write used by the operation.</param>
    /// <param name="information">Receives the number of bytes written to the output buffer.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS HandleIntelOcMailbox(void* buffer, uint32 inputLength, uint32 outputLength, bool write, uint64& information);

    /// <summary>
    /// Handles the Intel BIOS mailbox I/O control request.
    /// </summary>
    /// <param name="buffer">The buffer that receives or supplies the native data.</param>
    /// <param name="inputLength">The input length used by the operation.</param>
    /// <param name="outputLength">The capacity of the output buffer, in bytes.</param>
    /// <param name="write">The write used by the operation.</param>
    /// <param name="information">Receives the number of bytes written to the output buffer.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS HandleIntelBiosMailbox(void* buffer, uint32 inputLength, uint32 outputLength, bool write, uint64& information);

    /// <summary>
    /// Handles the Intel sideband I/O control request.
    /// </summary>
    /// <param name="buffer">The buffer that receives or supplies the native data.</param>
    /// <param name="inputLength">The input length used by the operation.</param>
    /// <param name="outputLength">The capacity of the output buffer, in bytes.</param>
    /// <param name="information">Receives the number of bytes written to the output buffer.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS HandleIntelSideband(void* buffer, uint32 inputLength, uint32 outputLength, uint64& information);

    /// <summary>
    /// Handles the AMD SMN I/O control request.
    /// </summary>
    /// <param name="buffer">The buffer that receives or supplies the native data.</param>
    /// <param name="inputLength">The input length used by the operation.</param>
    /// <param name="outputLength">The capacity of the output buffer, in bytes.</param>
    /// <param name="write">The write used by the operation.</param>
    /// <param name="information">Receives the number of bytes written to the output buffer.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS HandleAmdSmn(void* buffer, uint32 inputLength, uint32 outputLength, bool write, uint64& information);

    /// <summary>
    /// Handles the AMD SMU I/O control request.
    /// </summary>
    /// <param name="buffer">The buffer that receives or supplies the native data.</param>
    /// <param name="inputLength">The input length used by the operation.</param>
    /// <param name="outputLength">The capacity of the output buffer, in bytes.</param>
    /// <param name="information">Receives the number of bytes written to the output buffer.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS HandleAmdSmu(void* buffer, uint32 inputLength, uint32 outputLength, uint64& information);

    /// <summary>
    /// Handles the AMD PMT read I/O control request.
    /// </summary>
    /// <param name="buffer">The buffer that receives or supplies the native data.</param>
    /// <param name="inputLength">The input length used by the operation.</param>
    /// <param name="outputLength">The capacity of the output buffer, in bytes.</param>
    /// <param name="information">Receives the number of bytes written to the output buffer.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS HandleAmdPmtRead(void* buffer, uint32 inputLength, uint32 outputLength, uint64& information);

    /// <summary>
    /// Handles the AMD PMT configuration I/O control request.
    /// </summary>
    /// <param name="buffer">The buffer that receives or supplies the native data.</param>
    /// <param name="inputLength">The input length used by the operation.</param>
    /// <param name="outputLength">The capacity of the output buffer, in bytes.</param>
    /// <param name="information">Receives the number of bytes written to the output buffer.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS HandleAmdPmtConfiguration(void* buffer, uint32 inputLength, uint32 outputLength, uint64& information);

    /// <summary>
    /// Handles the AMD FCH I/O control request.
    /// </summary>
    /// <param name="buffer">The buffer that receives or supplies the native data.</param>
    /// <param name="inputLength">The input length used by the operation.</param>
    /// <param name="outputLength">The capacity of the output buffer, in bytes.</param>
    /// <param name="write">The write used by the operation.</param>
    /// <param name="information">Receives the number of bytes written to the output buffer.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS HandleAmdFch(void* buffer, uint32 inputLength, uint32 outputLength, bool write, uint64& information);

    /// <summary>
    /// Handles the AMD PCI config read I/O control request.
    /// </summary>
    /// <param name="buffer">The buffer that receives or supplies the native data.</param>
    /// <param name="inputLength">The input length used by the operation.</param>
    /// <param name="outputLength">The capacity of the output buffer, in bytes.</param>
    /// <param name="information">Receives the number of bytes written to the output buffer.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS HandleAmdPciConfigRead(void* buffer, uint32 inputLength, uint32 outputLength, uint64& information);

    /// <summary>
    /// Handles the AMD legacy thermtrip read I/O control request.
    /// </summary>
    /// <param name="buffer">The buffer that receives or supplies the native data.</param>
    /// <param name="inputLength">The input length used by the operation.</param>
    /// <param name="outputLength">The capacity of the output buffer, in bytes.</param>
    /// <param name="information">Receives the number of bytes written to the output buffer.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS HandleAmdLegacyThermtripRead(void* buffer, uint32 inputLength, uint32 outputLength, uint64& information);

    /// <summary>
    /// Handles the AMD legacy cstate residency read I/O control request.
    /// </summary>
    /// <param name="buffer">The buffer that receives or supplies the native data.</param>
    /// <param name="inputLength">The input length used by the operation.</param>
    /// <param name="outputLength">The capacity of the output buffer, in bytes.</param>
    /// <param name="information">Receives the number of bytes written to the output buffer.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS HandleAmdLegacyCstateResidencyRead(void* buffer, uint32 inputLength, uint32 outputLength, uint64& information);

    /// <summary>
    /// Handles the pcct read I/O control request.
    /// </summary>
    /// <param name="buffer">The buffer that receives or supplies the native data.</param>
    /// <param name="inputLength">The input length used by the operation.</param>
    /// <param name="outputLength">The capacity of the output buffer, in bytes.</param>
    /// <param name="information">Receives the number of bytes written to the output buffer.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS HandlePcctRead(void* buffer, uint32 inputLength, uint32 outputLength, uint64& information);

    /// <summary>
    /// Handles the tpmi plr I/O control request.
    /// </summary>
    /// <param name="buffer">The buffer that receives or supplies the native data.</param>
    /// <param name="inputLength">The input length used by the operation.</param>
    /// <param name="outputLength">The capacity of the output buffer, in bytes.</param>
    /// <param name="clear">The clear used by the operation.</param>
    /// <param name="information">Receives the number of bytes written to the output buffer.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS HandleTpmiPlr(void* buffer, uint32 inputLength, uint32 outputLength, bool clear, uint64& information);

    /// <summary>
    /// Handles the Intel MCHBAR mailbox I/O control request.
    /// </summary>
    /// <param name="buffer">The buffer that receives or supplies the native data.</param>
    /// <param name="inputLength">The input length used by the operation.</param>
    /// <param name="outputLength">The capacity of the output buffer, in bytes.</param>
    /// <param name="write">The write used by the operation.</param>
    /// <param name="information">Receives the number of bytes written to the output buffer.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS HandleIntelMchbarMailbox(void* buffer, uint32 inputLength, uint32 outputLength, bool write, uint64& information);

    /// <summary>
    /// Handles the Intel MCHBAR read I/O control request.
    /// </summary>
    /// <param name="buffer">The buffer that receives or supplies the native data.</param>
    /// <param name="inputLength">The input length used by the operation.</param>
    /// <param name="outputLength">The capacity of the output buffer, in bytes.</param>
    /// <param name="information">Receives the number of bytes written to the output buffer.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS HandleIntelMchbarRead(void* buffer, uint32 inputLength, uint32 outputLength, uint64& information);

    /// <summary>
    /// Reads a temperature register only after recognizing an Intel PCH thermal function.
    /// </summary>
    /// <param name="buffer">The buffered I/O control packet.</param>
    /// <param name="inputLength">The input packet length.</param>
    /// <param name="outputLength">The output packet capacity.</param>
    /// <param name="information">Receives the number of output bytes.</param>
    /// <returns>The native status of the PCH temperature-register read.</returns>
    NTSTATUS HandleIntelPchTemperatureRead(void* buffer, uint32 inputLength, uint32 outputLength, uint64& information);

    /// <summary>
    /// Handles the Intel PCI mailbox I/O control request.
    /// </summary>
    /// <param name="buffer">The buffer that receives or supplies the native data.</param>
    /// <param name="inputLength">The input length used by the operation.</param>
    /// <param name="outputLength">The capacity of the output buffer, in bytes.</param>
    /// <param name="write">The write used by the operation.</param>
    /// <param name="information">Receives the number of bytes written to the output buffer.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS HandleIntelPciMailbox(void* buffer, uint32 inputLength, uint32 outputLength, bool write, uint64& information);

    /// <summary>
    /// Handles the Intel dmr mailbox I/O control request.
    /// </summary>
    /// <param name="buffer">The buffer that receives or supplies the native data.</param>
    /// <param name="inputLength">The input length used by the operation.</param>
    /// <param name="outputLength">The capacity of the output buffer, in bytes.</param>
    /// <param name="write">The write used by the operation.</param>
    /// <param name="information">Receives the number of bytes written to the output buffer.</param>
    /// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
    NTSTATUS HandleIntelDmrMailbox(void* buffer, uint32 inputLength, uint32 outputLength, bool write, uint64& information);
}
