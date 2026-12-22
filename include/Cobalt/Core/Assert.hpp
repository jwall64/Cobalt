#pragma once

#include <Cobalt/Core/Api.hpp>

#if defined(NDEBUG)

namespace co {

/**
 * \brief Internal function that is called when an assertion fails. This should not be called directly.
 * \see CO_ASSERT
 */
void CO_API _assertionFailed(const char* message) noexcept;

}

/**
 * \brief Macro for asserting that a given expression is true. If the expression evaluates to false, an error message is logged and the program exits with exit code 255.
 * \param expression The expression to assert, which should evaluate to a boolean value. 
 */
#define CO_ASSERT(expression) if(expression) {} else [[unlikely]] { co::_assertionFailed(#expression); }

#else

namespace co {

/**
 * \brief Internal function that is called when an assertion fails. This should not be called directly.
 * \see CO_ASSERT
 */
void CO_API _assertionFailed(const char* message, const char* file = nullptr, int line = 0) noexcept;

}

/**
 * \brief Macro for asserting that a given expression is true. If the expression evaluates to false, an error message is logged and a debug breakpoint is triggered.
 * \param expression The expression to assert, which should evaluate to a boolean value.
 */
#define CO_ASSERT(expression) if(expression) {} else [[unlikely]] { co::_assertionFailed(#expression, __FILE__, __LINE__); }

#endif
