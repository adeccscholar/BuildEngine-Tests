#pragma once
#include <ggml.h>
#include <chrono>
#include <cstdio>

namespace videodubb {
/** \brief Retain native warnings and errors, suppress informational tracing. */
inline void NativeLog(ggml_log_level aLevel, char const* szText, void*) noexcept {
   if(szText && (aLevel == GGML_LOG_LEVEL_WARN || aLevel == GGML_LOG_LEVEL_ERROR ||
      aLevel == GGML_LOG_LEVEL_CONT)) std::fputs(szText, stderr);
   }
}
