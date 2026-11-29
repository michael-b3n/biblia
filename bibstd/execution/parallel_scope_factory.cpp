#include "bibstd/execution/parallel_scope_factory.hpp"
#include "bibstd/execution/execution.hpp"

#include <arcstd/util/exception.hpp>
#include <arcstd/util/log.hpp>

#include <exception>
#include <memory>
#include <utility>

namespace bibstd::execution
{
namespace
{

///
/// Scope on the parallel scheduler. Destroyed, it requests a stop and waits for the work.
///
class parallel_scope final : public arcstd::execution::scope
{
  // Variables
  ex::counting_scope scope_;

public: // Structors
  parallel_scope() = default;
  ~parallel_scope() noexcept override;

  parallel_scope(const parallel_scope&) = delete;
  auto operator=(const parallel_scope&) -> parallel_scope& = delete;

public: // Modifiers
  ///
  /// Run \p work on the parallel scheduler, its exception goes to \p on_error, without a handler it
  /// is logged.
  ///
  auto launch(work_type work, error_handler_type on_error) -> void override;

  ///
  /// Request a stop and wait for the launched work.
  ///
  auto stop() noexcept -> void override;
};

///
///
parallel_scope::~parallel_scope() noexcept
{
  stop();
}

///
///
auto parallel_scope::launch(work_type work, error_handler_type on_error) -> void
{
  auto handle_error = [on_error = std::move(on_error)](const std::exception_ptr& error) mutable noexcept
  {
    try
    {
      if(on_error)
      {
        on_error(error);
      }
      else
      {
        LOG_ERROR("launched work failed: {}", arcstd::util::exception_report(error));
      }
    }
    catch(...)
    {
      LOG_ERROR("error handler of launched work failed: {}", arcstd::util::exception_report());
    }
  };
  ex::spawn(
    ex::schedule(ex::get_parallel_scheduler()) | ex::then(std::move(work)) | ex::upon_error(std::move(handle_error)),
    scope_.get_token()
  );
}

///
///
auto parallel_scope::stop() noexcept -> void
{
  try
  {
    scope_.request_stop();
    ex::sync_wait(scope_.join());
  }
  catch(...)
  {
    LOG_ERROR("scope exception: {}", arcstd::util::exception_report());
  }
}

} // namespace

///
///
auto parallel_scope_factory::make_scope() -> std::unique_ptr<arcstd::execution::scope>
{
  return std::make_unique<parallel_scope>();
}

} // namespace bibstd::execution
