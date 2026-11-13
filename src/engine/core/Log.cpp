#include "engine/core/Log.h"

#include <cstdarg>
#include <cstdio>

namespace ue::log {
namespace {

void emit(const char* level, const char* fmt, va_list args) {
    std::fprintf(stderr, "[%s] ", level);
    std::vfprintf(stderr, fmt, args);
    std::fputc('\n', stderr);
}

} // namespace

void info(const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    emit("info", fmt, args);
    va_end(args);
}

void warn(const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    emit("warn", fmt, args);
    va_end(args);
}

void error(const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    emit("error", fmt, args);
    va_end(args);
}

} // namespace ue::log
