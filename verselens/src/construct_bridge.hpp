#pragma once

#include "src/construct_backend.hpp"

#include <QGuiApplication>
#include <QQmlApplicationEngine>

namespace arcqml
{
class BridgeScript;
class BridgeSettings;
class SettingsListModel;
} // namespace arcqml

namespace bibqml
{
class BridgeApplication;
class BridgeBibleRefCopy;
class BridgeBibleRefLookup;
class BridgeBibleRefOcr;
class BridgeScripture;
class ScriptureListModel;
} // namespace bibqml

namespace verselens
{

struct bridge_instance final
{
  // Structors
  ~bridge_instance() noexcept;

  // Variables
  std::unique_ptr<bibqml::BridgeApplication> bridge_application;
  std::unique_ptr<arcqml::BridgeSettings> bridge_settings;
  std::unique_ptr<arcqml::SettingsListModel> settings_list_model;
  std::unique_ptr<bibqml::BridgeBibleRefOcr> bridge_bible_ref_ocr;
  std::unique_ptr<bibqml::BridgeBibleRefLookup> bridge_bible_ref_lookup;
  std::unique_ptr<bibqml::BridgeBibleRefCopy> bridge_bible_ref_copy;
  std::unique_ptr<bibqml::ScriptureListModel> scripture_list_model;
  std::unique_ptr<bibqml::BridgeScripture> bridge_scripture;
  std::unique_ptr<arcqml::BridgeScript> bridge_script;
};

///
/// Disconnect all signal connections and perform necessary cleanup for the bridge instance.
/// This will stop the frontend backend communication.
///
auto disconnect_bridge(bridge_instance& instance) -> void;

///
/// Initialize the bridge instances, their work runs in scopes of \p scope_factory.
/// \return bridge instance
///
[[nodiscard]] auto construct_bridge(
  QGuiApplication& app, backend_instance& backend, arcstd::execution::scope_factory& scope_factory
) -> bridge_instance;

///
/// Connect internal signals between bridge components.
///
auto connect_bridge(bridge_instance& instance) -> void;

///
/// Connect the QML engine to the bridge instances and load the main QML file.
///
auto connect_engine(QQmlApplicationEngine& engine, QGuiApplication& app, bridge_instance& bridge) -> void;

} // namespace verselens
