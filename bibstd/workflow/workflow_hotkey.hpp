#pragma once

#include "bibstd/system/hotkey_common.hpp"
#include "bibstd/workflow/workflow_base.hpp"

#include <arcstd/execution/scope.hpp>
#include <arcstd/execution/scope_factory.hpp>
#include <arcstd/setting/setting_store.hpp>
#include <arcstd/signal/common.hpp>
#include <arcstd/signal/queued_connections.hpp>
#include <arcstd/util/non_owning_ptr.hpp>
#include <arcstd/util/scope_guard.hpp>

#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>

namespace bibstd::workflow
{

///
/// Workflow hotkey. This workflow manages the registration of a hotkey.
/// Callbacks shall be registered using a path and connecting to the
/// returned signal. The hotkey can be changed by the user via workflow settings.
///
class workflow_hotkey final : public workflow_base<void>
{
  // Typedefs
  using hotkey_type = system::hotkey_common;
  template<typename T>
  using setting_type = arcstd::setting::setting_store::setting_non_owning_ptr_type<T>;

  struct callback_data final
  {
    explicit callback_data(arcstd::execution::scope_factory& scope_factory);

    std::shared_ptr<arcstd::signal::signal_type<void()>> shared_sig;

    // Created on registration. A change registers the hotkey anew on another thread, so not at once.
    setting_type<hotkey_type::key_modifier> modifier_setting;
    setting_type<hotkey_type::key> key_setting;

    std::optional<std::pair<hotkey_type::key, hotkey_type::key_modifier>> registered;
    arcstd::signal::queued_connections connections;
  };

  // Variables
  const std::shared_ptr<arcstd::setting::setting_store> setting_store_;
  const arcstd::util::non_owning_ptr<arcstd::execution::scope_factory> scope_factory_;
  const std::unique_ptr<arcstd::execution::scope> scope_;
  const arcstd::util::shared_scope_guard hotkey_guard_;
  mutable std::mutex mtx_;
  std::unordered_map<std::string, callback_data> callbacks_;

public: // Typedefs
  using path_type = std::string;
  using key = hotkey_type::key;
  using key_modifier = hotkey_type::key_modifier;
  using shared_sig_type = decltype(callback_data::shared_sig);

public: // Structors
  workflow_hotkey(
    std::shared_ptr<arcstd::setting::setting_store> setting_store, arcstd::execution::scope_factory& scope_factory
  );
  ~workflow_hotkey() noexcept override;

public: // Modifiers
  ///
  /// Register a callback at \p path, bound to \p default_modifier and \p default_key until the user chooses another
  /// hotkey in the settings created for it.
  /// \return the shared signal of the path
  ///
  [[nodiscard]] auto register_callback(const path_type& path, key_modifier default_modifier, key default_key)
    -> shared_sig_type;

private: // Implementation
  auto apply_hotkey_impl(const path_type& path) -> void;
};

} // namespace bibstd::workflow
