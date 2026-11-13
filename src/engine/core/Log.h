#pragma once

/// Log mínimo com prefixo de nível. Sem dependência de <format> para
/// manter o build simples em GCC e MSVC antigos.
namespace ue::log {

void info(const char* fmt, ...);
void warn(const char* fmt, ...);
void error(const char* fmt, ...);

} // namespace ue::log
