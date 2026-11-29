#pragma once

#include "src/construct_backend.hpp"

#include <bibqml/translation/Translations.hpp>

#include <arcstd/execution/scope_factory.hpp>
#include <arcstd/setting/setting.hpp>
#include <arcstd/signal/queued_connections.hpp>
#include <arcstd/util/non_owning_ptr.hpp>

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace verselens
{

///
/// Read the language the display names are written in from the settings file in \p data_folder. The file is only
/// read, which lets an instance owning no settings display the language of the one that does.
/// \return language, std::nullopt if the file holds none
///
[[nodiscard]] auto read_language_setting(const std::filesystem::path& data_folder) -> std::optional<std::string>;

///
/// Translations of the application: owns the QML translations singleton and keeps its language in sync with the
/// language setting.
///
class translations_instance final
{
  // Variables
  const std::unique_ptr<bibqml::Translations> translations_;
  const arcstd::util::non_owning_ptr<arcstd::setting::setting<std::string>> language_setting_;
  std::optional<arcstd::signal::queued_connections> connections_;

public: // Typedefs
  using language_setting_type = decltype(language_setting_);

public: // Constants
  static constexpr auto language_setting_path = std::string_view{"ui.language"};

public: // Structors
  ///
  /// Construct the translations instance, following the language setting in a scope of \p scope_factory.
  /// If no setting is provided, the display names stay in their default language.
  ///
  translations_instance(
    std::unique_ptr<bibqml::Translations> translations,
    language_setting_type language_setting,
    arcstd::execution::scope_factory& scope_factory
  );

  ///
  /// Construct the translations instance without a setting to follow.
  /// The display names are written in the given language and never change afterwards.
  ///
  translations_instance(std::unique_ptr<bibqml::Translations> translations, const std::optional<std::string>& language);

  ~translations_instance() noexcept;

public: // Modifiers
  ///
  /// Disconnect all signal connections.
  /// This will stop the frontend backend communication.
  ///
  auto disconnect() -> void;
};

///
/// Initialize the translations compiled into the application, in the language of the language setting, which they
/// follow in a scope of \p scope_factory.
/// \return translations instance, holding no display names if they could not be loaded
///
[[nodiscard]] auto construct_translations(backend_instance& backend, arcstd::execution::scope_factory& scope_factory)
  -> translations_instance;

///
/// Initialize the translations of an application that owns no settings.
/// The display names are written in \p language, in the default language if not set.
/// \return translations instance, holding no display names if they could not be loaded
///
[[nodiscard]] auto construct_translations(const std::optional<std::string>& language) -> translations_instance;

} // namespace verselens
