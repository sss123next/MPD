// SPDX-License-Identifier: BSD-2-Clause
// author: Max Kellermann <max.kellermann@gmail.com>

#pragma once

#include "AllocatedArray.hxx"

#include <cstddef>
#include <stdio.h>
#include <string_view>

/**
 * Is this a valid UTF-8 string?
 */
[[gnu::pure]] [[gnu::nonnull]]
bool
ValidateUTF8(const char *p) noexcept;

[[gnu::pure]]
bool
ValidateUTF8(std::string_view s) noexcept;

/**
 * Replace each byte which does not fit a valid UTF-8 sequence with a
 * question mark, keeping the length.  Needed before handing a string to
 * libfmt whose Windows console writer converts via UTF-16 and throws on
 * invalid input (every other platform just writes the bytes).
 *
 * @return the repaired copy, or nullptr if nothing needs repairing
 */
[[gnu::pure]]
AllocatedArray<char>
RepairInvalidUTF8(std::string_view s) noexcept;

/**
 * Write a line to @f, repairing invalid UTF-8 on the way: libfmt throws
 * when it must convert such a string for the Windows console.  This is
 * the single choke-point through which all our own console and log output
 * passes for validation.
 */
void
PrintLineUTF8(FILE *f, std::string_view line) noexcept;

/**
 * @return the number of the sequence beginning with the given
 * character, or 0 if the character is not a valid start byte
 */
[[gnu::const]]
std::size_t
SequenceLengthUTF8(char ch) noexcept;

/**
 * @return the number of the first sequence in the given string, or 0
 * if the sequence is malformed
 */
[[gnu::pure]]
std::size_t
SequenceLengthUTF8(const char *p) noexcept;

/**
 * Check if the string ends with an incomplete or illegal UTF-8
 * multi-byte sequence, and if so, strip it (i.e. all trailing
 * continuation bytes and the non-ASCII leading byte before them).
 * Illegal sequences before that are left as they are.
 *
 * @return the stripped string
 */
[[gnu::pure]]
std::string_view
StripIncompleteUTF8(std::string_view s) noexcept;

/**
 * Convert the specified string from ISO-8859-1 to UTF-8.
 *
 * @return the UTF-8 version of the source string; may return #src if
 * there are no non-ASCII characters; returns nullptr if the destination
 * buffer is too small
 */
[[gnu::pure]]  [[gnu::nonnull]]
const char *
Latin1ToUTF8(const char *src, char *buffer, std::size_t buffer_size) noexcept;

/**
 * Convert the specified Unicode character to UTF-8 and write it to
 * the buffer.  buffer must have a length of at least 6!
 *
 * @return a pointer to the buffer plus the added bytes(s)
 */
[[gnu::nonnull]]
char *
UnicodeToUTF8(unsigned ch, char *buffer) noexcept;

/**
 * Returns the number of characters in the string.  This is different
 * from strlen(), which counts the number of bytes.
 */
[[gnu::pure]] [[gnu::nonnull]]
std::size_t
LengthUTF8(const char *p) noexcept;
