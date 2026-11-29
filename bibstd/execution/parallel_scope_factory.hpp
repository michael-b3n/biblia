#pragma once

#include <arcstd/execution/scope.hpp>
#include <arcstd/execution/scope_factory.hpp>

#include <memory>

namespace bibstd::execution
{

///
/// Scope factory of the application. Its scopes run their work on the parallel scheduler of
/// std::execution, the thread pool of the executable.
///
class parallel_scope_factory final : public arcstd::execution::scope_factory
{
public: // Modifiers
  ///
  /// \return a new scope on the parallel scheduler
  ///
  [[nodiscard]] auto make_scope() -> std::unique_ptr<arcstd::execution::scope> override;
};

} // namespace bibstd::execution
