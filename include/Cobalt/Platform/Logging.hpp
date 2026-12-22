#pragma once

#include <Cobalt/Core/Types.hpp>
#include <Cobalt/Core/String.hpp>
#include <Cobalt/Core/Stream.hpp>

#include <utility>


#ifndef CO_LOG_LEVEL
#ifdef NDEBUG
#define CO_LOG_LEVEL 2
#else
#define CO_LOG_LEVEL 1
#endif
#endif



namespace co {

enum class LogLevel : usize {
    TRACE = 0,
    DEBUG = 1,
    INFO  = 2,
    WARN  = 3,
    ERROR = 4,
    FATAL = 5
};

thread_local static u8 _LOG_BUFFER[4096]{};
constexpr static const char* _LOG_PREFIXES[6]{
    "\x1B[2m[TRACE] ",
    "\x1B[34m[DEBUG] ",
    "[INFO] ",
    "\x1B[33m[WARN] ",
    "\x1B[31m[ERROR] ",
    "\x1B[38;5;160m[FATAL] "
};

inline bool operator>(LogLevel l1, usize val) noexcept {
    return static_cast<usize>(l1) > val;
}

inline bool operator<(LogLevel l1, usize val) noexcept {
    return static_cast<usize>(l1) < val;
}

void CO_API printStdout(StringView data) noexcept ;
void CO_API printStderr(StringView data) noexcept ;

Writer CO_API stdoutWriter() noexcept;
Writer CO_API stderrWriter() noexcept;


/**
 * \brief Logs a message at a specified log level. This function takes a log level and a variadic list of arguments, converts the arguments to their string representations, and writes the log message to the standard output stream with a colored prefix indicating the log level. The log message is only logged if the specified log level is greater than or equal to the configured log level threshold (CO_LOG_LEVEL).
 * \tparam Args The types of the arguments to be logged.
 * \param level The log level at which to log the message.
 * \param args The variadic list of arguments to be logged, which will be converted to their string representations and included in the log message.
 */
template<typename... Args>
inline void log(LogLevel level, Args&&... args) noexcept {

    if(level < CO_LOG_LEVEL || level > LogLevel::FATAL) {
        return;
    }

    BufferedWriter bufferedWriter(stdoutWriter(), _LOG_BUFFER, 4096);
    Writer out = bufferedWriter;

    out.writeString(_LOG_PREFIXES[static_cast<usize>(level)]);
    (void(write(std::forward<Args>(args), out)), ...);
    out.writeString("\n\x1B[0m");

    bufferedWriter.flush();
}

#define CO_TRACE(...) co::log(co::LogLevel::TRACE, __VA_ARGS__);
#define CO_DEBUG(...) co::log(co::LogLevel::DEBUG, __VA_ARGS__);
#define CO_INFO(...) co::log(co::LogLevel::INFO, __VA_ARGS__);
#define CO_WARN(...) co::log(co::LogLevel::WARN, __VA_ARGS__);
#define CO_ERROR(...) co::log(co::LogLevel::ERROR, __VA_ARGS__);
#define CO_FATAL(...) co::log(co::LogLevel::FATAL, __VA_ARGS__);

}
