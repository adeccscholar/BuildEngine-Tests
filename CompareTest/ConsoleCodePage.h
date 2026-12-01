// SPDX-FileCopyrightText: 2026 adecc Systemhaus GmbH
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0

#pragma once

#include <climits>
#include <string_view>

// The benchmark deliberately uses CP1252 bytes, independent of source encoding.
// Fixed-width octal escapes encode one byte even with a UTF-8 execution charset.
static_assert(CHAR_BIT == 8, "CompareTest requires eight-bit bytes.");
static_assert(sizeof("\344") == 2, "CompareTest requires single-byte umlauts.");
static_assert(static_cast<unsigned char>('\344') == 0xE4u,
   "CompareTest requires CP1252 umlauts.");
static_assert(static_cast<unsigned char>('\260') == 0xB0u,
   "CompareTest requires the CP1252 degree sign.");
static_assert(std::string_view("\326\344\304\361\374\347\334\350\337\366\341\351").size() == 12u,
   "CompareTest requires single-byte transliteration keys.");

// The test data and console diagnostics use Windows ANSI (CP1252).
// Set only the console output code page; do not transcode file contents.
#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

inline void ConfigureConsoleCodePage() noexcept {
#if defined(_WIN32)
   SetConsoleOutputCP(1252u);
#endif
}
