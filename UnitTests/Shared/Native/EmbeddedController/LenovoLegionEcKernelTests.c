// SPDX-License-Identifier: MPL-2.0

#include <stdbool.h>
#include <stdio.h>

#include "Shared/include/lenovo_legion_ec_impl.h"

/**
 * struct legion_test_registers - Provides raw register storage for the C implementation checks.
 * @Values: Byte-addressed fake EC RAM.
 * @PortWrites: Number of writes attempted through the selector-port test callback.
 */
struct legion_test_registers
{
    unsigned char Values[65536];
    unsigned int  PortWrites;
};

/**
 * ReadRegister - Reads one byte from the fake EC RAM.
 * @context: The register fixture.
 * @address: EC RAM byte address.
 * @value: Receives the stored byte.
 *
 * Return: true after copying the requested byte.
 */
static bool ReadRegister(void* context, unsigned short address, unsigned char* value)
{
    const struct legion_test_registers* registers = context;

    *value = registers->Values[address];

    return true;
}

/**
 * WriteRegister - Writes one byte to the fake EC RAM.
 * @context: The register fixture.
 * @address: EC RAM byte address.
 * @value: Byte to store.
 *
 * Return: true after storing the requested byte.
 */
static bool WriteRegister(void* context, unsigned short address, unsigned char value)
{
    struct legion_test_registers* registers = context;

    registers->Values[address] = value;

    return true;
}

/**
 * RejectPortWrite - Counts one attempted selector write and rejects it.
 * @context: The register fixture.
 * @port: Unused port address.
 * @value: Unused selector value.
 *
 * Return: false for every attempted port write.
 */
static bool RejectPortWrite(void* context, unsigned short port, unsigned char value)
{
    struct legion_test_registers* registers = context;

    (void)port;
    (void)value;

    ++registers->PortWrites;

    return false;
}

/**
 * TestLenovoLegionEcKernel - Exercises the C implementation with fake register callbacks.
 *
 * Return: Zero on success or one if any check fails.
 */
int TestLenovoLegionEcKernel(void)
{
    // Arrange two two-point fan tables with raw temperature/tachometer values for the C register reader.
    struct legion_test_registers      registers = { 0 };
    struct legion_ec_register_access  access    = { &registers, ReadRegister, WriteRegister };
    struct legion_ec_session          session   = { 0 };
    struct legion_ec_packet           packet    = { 0 };

    registers.Values[0x2000] = 0x82;
    registers.Values[0x2001] = 0x27;
    registers.Values[0xC535] = 2;
    registers.Values[0xC540] = 10;
    registers.Values[0xC541] = 40;
    registers.Values[0xC550] = 12;
    registers.Values[0xC551] = 48;
    registers.Values[0xC5E0] = 0xFE;
    registers.Values[0xC5E1] = 0xFF;
    registers.Values[0xC5E6] = 254;

    // Act and assert: check unmodified register words/bytes returned by the C implementation.
    if (sizeof(packet) != 40
     || LegionEcQuery(&access, &session, &packet) != LEGION_EC_SUCCESS
     || packet.Fan1Raw != 0xFFFE
     || packet.CpuTemperature != 254
     || session.Active)
    {
        fputs("Legion C core: raw query or packet layout failed.\n", stderr);

        return 1;
    }

    // Act and assert: write one literal target, then restore the saved original table.
    if (LegionEcSetTarget(&access, &session, 0, 17, 40) != LEGION_EC_SUCCESS
     || registers.Values[0xC540] != 17
     || registers.Values[0xC541] != 40
     || !session.Active
     || LegionEcRelease(&access, &session) != LEGION_EC_SUCCESS
     || registers.Values[0xC540] != 10
     || session.Active)
    {
        fputs("Legion C core: target write or original-table restoration failed.\n", stderr);

        return 1;
    }

    // Assert that a false transport result stops address selection after its first port write.
    if (LegionEcSelectAddress(&registers, RejectPortWrite, 0xC540) || registers.PortWrites != 1)
    {
        fputs("Legion C core: selector failure did not stop port writes.\n", stderr);

        return 1;
    }

    return 0;
}
