// SPDX-License-Identifier: MPL-2.0

/// <summary>
/// Checks shared strings, identity matching and embedded-controller command policy.
/// </summary>
/// <returns>Whether every shared policy assertion passed.</returns>
bool TestEcCommandPolicy();

/// <summary>
/// Checks the shared Legion controller core in C++ with simulated registers.
/// </summary>
/// <returns>Whether every C++ controller assertion passed.</returns>
bool TestLenovoLegionEc();

/// <summary>
/// Checks the kernel-compatible Legion C implementation with simulated registers.
/// </summary>
/// <returns>Zero when every C controller assertion passed.</returns>
extern "C" int TestLenovoLegionEcKernel(void);

/// <summary>
/// Checks HAWK firmware identity parsing with simulated SMBIOS records.
/// </summary>
/// <returns>Whether every firmware assertion passed.</returns>
bool TestHawkFirmware();

/// <summary>
/// Checks Linux backend context lifetimes with simulated descriptor operations.
/// </summary>
/// <returns>Whether every descriptor assertion passed.</returns>
bool TestBackendContext();

/// <summary>
/// Checks shared IPMI protocol handling and firmware parsing with simulated data.
/// </summary>
/// <returns>Whether every IPMI assertion passed.</returns>
bool run_ipmi_protocol_tests();

/// <summary>
/// Checks ITE bridge recovery with simulated configuration registers.
/// </summary>
/// <returns>Whether every recovery assertion passed.</returns>
bool TestIte8883BridgeRecovery();

/// <summary>
/// Runs each shared policy or platform-fixture group.
/// </summary>
/// <returns>Zero when every group passes, or one when a group fails.</returns>
int main()
{
    bool succeeded = true;

    // Execute each group even when an earlier group has failed.
    succeeded = TestEcCommandPolicy() && succeeded;
    succeeded = TestLenovoLegionEc() && succeeded;
    succeeded = TestLenovoLegionEcKernel() == 0 && succeeded;
    succeeded = TestHawkFirmware() && succeeded;
    succeeded = TestBackendContext() && succeeded;
    succeeded = run_ipmi_protocol_tests() && succeeded;
    succeeded = TestIte8883BridgeRecovery() && succeeded;

    return succeeded ? 0 : 1;
}
