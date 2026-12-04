// SPDX-License-Identifier: MPL-2.0

//Attention: this file is shared between both Windows and Linux native backends.

#pragma once

/**
 * FoldAscii - Folds an ASCII uppercase character to lowercase.
 * @value: The character to fold.
 *
 * Return: The lowercase character for ASCII uppercase input, or the original value.
 */
static inline char FoldAscii(char value)
{
    return value >= 'A' && value <= 'Z' ? (char)(value + ('a' - 'A')) : value;
}

/**
 * AsciiEquals - Compares optional NUL-terminated ASCII identifiers.
 * @actual: The first identifier, or null.
 * @expected: The second identifier, or null.
 *
 * Return: Whether both identifiers exist and match, ignoring ASCII case.
 */
static inline bool AsciiEquals(const char* actual, const char* expected)
{
    if (actual == 0 || expected == 0)
    {
        return false;
    }

    // Compare successive folded characters through the shared NUL terminator.
    while (FoldAscii(*actual) == FoldAscii(*expected))
    {
        if (*expected == '\0')
        {
            return true;
        }

        ++actual;
        ++expected;
    }

    return false;
}
