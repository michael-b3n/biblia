#include "bibstd/workflow/workflow_hotkey.hpp"
#include "bibstd/system/hotkey.hpp"

#include <arcstd/execution/scope.hpp>
#include <arcstd/setting/setting.hpp>
#include <arcstd/util/contains.hpp>
#include <arcstd/util/enum.hpp>

#include <array>
#include <format>
#include <ranges>

namespace bibstd::workflow
{
namespace
{

///
/// Keys a hotkey can be bound to. The mouse buttons the key enum also names are left out, the
/// system registers a hotkey for a key of the keyboard only.
/// \return assignable keys
///
[[nodiscard]] auto assignable_keys() -> std::vector<system::hotkey_common::key>
{
  using enum system::hotkey_common::key;
  static constexpr auto mouse_buttons =
    std::array{vk_left_button, vk_right_button, vk_middle_button, vk_x1_button, vk_x2_button};
  return arcstd::util::enum_values<system::hotkey_common::key>() |
         std::views::filter([](const auto key) { return !arcstd::util::contains(mouse_buttons, key); }) |
         std::ranges::to<std::vector>();
}

///
/// Path of the setting naming the modifier of the hotkey of \p callback_path.
/// \return setting path
///
[[nodiscard]] auto modifier_setting_path(const std::string& callback_path) -> std::string
{
  return std::format("hotkey.{}.modifier", callback_path);
}

///
/// Path of the setting naming the key of the hotkey of \p callback_path.
/// \return setting path
///
[[nodiscard]] auto key_setting_path(const std::string& callback_path) -> std::string
{
  return std::format("hotkey.{}.key", callback_path);
}

} // namespace

///
///
workflow_hotkey::callback_data::callback_data(arcstd::execution::scope_factory& scope_factory)
  : connections{scope_factory}
{
}

///
///
workflow_hotkey::workflow_hotkey(
  std::shared_ptr<arcstd::setting::setting_store> setting_store, arcstd::execution::scope_factory& scope_factory
)
  : setting_store_{std::move(setting_store)}
  , scope_factory_{&scope_factory}
  , scope_{scope_factory.make_scope()}
  , hotkey_guard_{system::hotkey::init()}
{
}

///
///
workflow_hotkey::~workflow_hotkey() noexcept = default;

///
///
auto workflow_hotkey::register_callback(const path_type& path, const key_modifier default_modifier, const key default_key)
  -> shared_sig_type
{
  const auto lock = std::scoped_lock{mtx_};
  if(const auto it = callbacks_.find(path); it != std::cend(callbacks_))
  {
    return it->second.shared_sig;
  }
  auto shared_sig = std::make_shared<arcstd::signal::signal_type<void()>>();

  auto& data = callbacks_.try_emplace(path, *scope_factory_).first->second;
  data.shared_sig = shared_sig;
  data.modifier_setting = setting_store_->create_setting(modifier_setting_path(path), default_modifier);
  data.key_setting = setting_store_->create_setting(
    key_setting_path(path),
    default_key,
    std::make_shared<arcstd::setting::setting_validator_list<hotkey_type::key>>(assignable_keys())
  );
  // data.registered is set in apply_hotkey_impl, which is called below
  data.modifier_setting->connect_queued(
    &arcstd::setting::setting_signals::value_changed,
    [this, path]()
    {
      const auto lock = std::scoped_lock{mtx_};
      apply_hotkey_impl(path);
    },
    data.connections
  );
  data.key_setting->connect_queued(
    &arcstd::setting::setting_signals::value_changed,
    [this, path]()
    {
      const auto lock = std::scoped_lock{mtx_};
      apply_hotkey_impl(path);
    },
    data.connections
  );
  apply_hotkey_impl(path);
  return shared_sig;
}

///
///
auto workflow_hotkey::apply_hotkey_impl(const path_type& path) -> void
{
  const auto it = callbacks_.find(path);
  if(it == std::cend(callbacks_))
  {
    return;
  }
  auto& data = it->second;
  const auto combination = std::pair{data.key_setting->value(), data.modifier_setting->value()};
  if(data.registered != combination)
  {
    if(data.registered)
    {
      system::hotkey::unregister_callback(data.registered->first, data.registered->second);
    }
    // The system holds a combination only once, a registration left over from another path is taken over
    system::hotkey::unregister_callback(combination.first, combination.second);
    system::hotkey::register_callback(
      combination.first,
      combination.second,
      // Called on the thread of the hotkeys, which must not wait for the slots
      [this, sig = std::weak_ptr{data.shared_sig}]()
      {
        const auto emit_signal = [sig]()
        {
          if(auto s = sig.lock())
          {
            (*s)();
          }
        };
        scope_->launch(emit_signal, {});
      }
    );
    data.registered = combination;
  }
}

} // namespace bibstd::workflow
