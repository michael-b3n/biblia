#include "src/construct_translations.hpp"

#include <arcstd/setting/setting_store.hpp>
#include <arcstd/setting/setting_validator.hpp>
#include <arcstd/util/enum.hpp>
#include <arcstd/util/exception.hpp>
#include <arcstd/util/log.hpp>
#include <bibstd/system/locale.hpp>

#include <QMetaObject>

#include <boost/property_tree/ptree.hpp>
#include <boost/property_tree/xml_parser.hpp>

#include <algorithm>
#include <filesystem>
#include <format>
#include <memory>
#include <span>
#include <utility>
#include <vector>

// #embed is standard in C++26, clang still calls it an extension
#ifdef __clang__
  #pragma clang diagnostic ignored "-Wc23-extensions"
#endif

// NOLINTNEXTLINE(modernize-avoid-c-arrays) #embed fills an array of the size of the file
constexpr unsigned char display_names[] = {
#embed "../res/display_names.csv"
};
const auto display_names_view = std::as_bytes(std::span{display_names});

namespace verselens
{
namespace
{

///
/// The validator of the language setting lists what the document offers.
/// \return languages of the translations
///
[[nodiscard]] auto available_languages(const bibqml::Translations& translations) -> std::vector<std::string>
{
  const auto languages = translations.availableLanguages();
  auto result = std::vector<std::string>{};
  result.reserve(static_cast<std::size_t>(languages.size()));
  std::ranges::transform(languages, std::back_inserter(result), [](const auto& l) { return l.toStdString(); });
  return result;
}

///
/// Translations naming every key after itself, for a start that could not read the document.
/// \return translations holding no names
///
[[nodiscard]] auto no_translations() -> std::unique_ptr<bibqml::Translations>
{
  return std::make_unique<bibqml::Translations>(std::span<const std::byte>{});
}

} // anonymous namespace

///
///
translations_instance::translations_instance(
  std::unique_ptr<bibqml::Translations> translations,
  const language_setting_type language_setting,
  arcstd::execution::scope_factory& scope_factory
)
  : translations_{std::move(translations)}
  , language_setting_{language_setting}
{
  if(language_setting_ == nullptr)
  {
    // Without a language setting the translations stay in their default language.
    return;
  }
  connections_.emplace(scope_factory);
  translations_->setLanguage(QString::fromStdString(language_setting_->value()));
  language_setting_->connect_queued(
    &arcstd::setting::setting_signals::value_changed,
    [this]()
    {
      QMetaObject::invokeMethod(
        translations_.get(),
        [this]() { translations_->setLanguage(QString::fromStdString(language_setting_->value())); },
        Qt::QueuedConnection
      );
    },
    *connections_
  );
}

///
///
translations_instance::translations_instance(
  std::unique_ptr<bibqml::Translations> translations, const std::optional<std::string>& language
)
  : translations_{std::move(translations)}
  , language_setting_{nullptr}
{
  if(language.has_value())
  {
    translations_->setLanguage(QString::fromStdString(*language));
  }
}

///
///
translations_instance::~translations_instance() noexcept = default;

///
///
auto translations_instance::disconnect() -> void
{
  if(connections_)
  {
    connections_->disconnect();
  }
}

///
///
auto read_language_setting(const std::filesystem::path& data_folder) -> std::optional<std::string>
{
  try
  {
    auto tree = boost::property_tree::ptree{};
    boost::property_tree::read_xml(
      arcstd::setting::setting_store::settings_file_path(data_folder).generic_string(), tree
    );
    const auto language = tree.get_optional<std::string>(
      std::format("{}.{}", arcstd::setting::setting_store::settings_root_name, translations_instance::language_setting_path)
    );
    return language ? std::optional{*language} : std::nullopt;
  }
  catch(...)
  {
    return std::nullopt;
  }
}

///
///
auto construct_translations(backend_instance& backend, arcstd::execution::scope_factory& scope_factory) -> translations_instance
{
  try
  {
    auto translations = std::make_unique<bibqml::Translations>(display_names_view);
    const auto languages = available_languages(*translations);
    const auto preferred_language = std::string{arcstd::util::enum_name(bibstd::system::locale::preferred_language())};
    auto* const language_setting = backend.setting_store->create_setting(
      std::string{translations_instance::language_setting_path},
      std::ranges::contains(languages, preferred_language) ? preferred_language : languages.front(),
      std::make_shared<arcstd::setting::setting_validator_list<std::string>>(languages)
    );
    return translations_instance{std::move(translations), language_setting, scope_factory};
  }
  catch(...)
  {
    LOG_ERROR("construct translations failed: {}", arcstd::util::exception_report());
    return translations_instance{no_translations(), std::nullopt};
  }
}

///
///
auto construct_translations(const std::optional<std::string>& language) -> translations_instance
{
  try
  {
    return translations_instance{std::make_unique<bibqml::Translations>(display_names_view), language};
  }
  catch(...)
  {
    LOG_ERROR("construct translations failed: {}", arcstd::util::exception_report());
    return translations_instance{no_translations(), std::nullopt};
  }
}

} // namespace verselens
