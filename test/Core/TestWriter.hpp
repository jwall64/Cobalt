#pragma once

#include <Cobalt/Core/Stream.hpp>
#include <Cobalt/Core/Types.hpp>

#include <string>

namespace co_test {

/**
 * Minimal Writer implementation that appends everything it receives to a string.
 */
struct StringWriter {
    std::string output;

    static co::Result write(void* impl, const void* data, co::usize length, co::usize* bytesWritten) noexcept {
        auto* self = static_cast<StringWriter*>(impl);
        self->output.append(static_cast<const char*>(data), length);
        if (bytesWritten) {
            *bytesWritten = length;
        }
        return co::Result::SUCCESS;
    }

    co::Writer writer() noexcept {
        return co::Writer{ this, &write };
    }

    operator co::Writer() noexcept {
        return writer();
    }
};

} // namespace co_test
