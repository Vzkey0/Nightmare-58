#pragma once

#include <exception>

#include <godot_cpp/variant/utility_functions.hpp>

// Exception boundary required by docs/Convenciones.md §9:
// DeSiGNAR containers throw std::exception subclasses on invalid operations;
// none may cross the GDExtension C ABI boundary into Godot (which calls std::terminate).
namespace N58
{
template <class Fn>
void safe_call(const char * context, Fn && fn) noexcept
{
  try
  {
    fn();
  }
  catch (const std::exception & ex)
  {
    godot::UtilityFunctions::push_error("Nightmare58 [", context, "]: ", ex.what());
  }
  catch (...)
  {
    godot::UtilityFunctions::push_error("Nightmare58 [", context, "]: unknown C++ exception");
  }
}

template <class Ret, class Fn>
Ret safe_call_or(const char * context, Ret fallback, Fn && fn) noexcept
{
  try
  {
    return fn();
  }
  catch (const std::exception & ex)
  {
    godot::UtilityFunctions::push_error("Nightmare58 [", context, "]: ", ex.what());
    return fallback;
  }
  catch (...)
  {
    godot::UtilityFunctions::push_error("Nightmare58 [", context, "]: unknown C++ exception");
    return fallback;
  }
}
}
