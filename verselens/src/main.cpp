///
/// Main file.
///
#include "res/version.hpp"
#include "src/app_already_running.hpp"
#include "src/construct_backend.hpp"
#include "src/construct_bridge.hpp"
#include "src/construct_translations.hpp"
#include "src/construct_tray.hpp"
#include "src/data_folder.hpp"
#include "src/qml_application.hpp"

#ifdef VERSELENS_VELOPACK
  #include "src/windows/app_velopack_startup.hpp"
  #include "src/windows/app_velopack_updater.hpp"
  #include "src/windows/construct_velopack_updater.hpp"
#endif

#include <arcstd/system/filesystem.hpp>
#include <arcstd/util/log.hpp>
#include <bibstd/execution/parallel_scope_factory.hpp>
#include <bibstd/system/screen.hpp>
#include <bibstd/system/single_instance.hpp>

#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QtQml/QQmlExtensionPlugin>

#include <cstdlib>
#include <format>

Q_IMPORT_QML_PLUGIN(ArcQmlPlugin)
Q_IMPORT_QML_PLUGIN(BibQmlPlugin)

///
/// Main function.
///
int main(int argc, char** argv)
{
#ifdef VERSELENS_VELOPACK
  // Velopack hooks end the process in here, the updater's download process right after
  const auto velopack = verselens::app_velopack_startup{};
  if(const auto exit_code = verselens::run_update_download(argc, argv); exit_code.has_value())
  {
    return *exit_code;
  }
  constexpr auto updater_name = "velopack";
#else
  // A store install gets its updates from the store
  constexpr auto updater_name = "none";
#endif

  const auto data_folder = verselens::data_folder();

  // The instance check runs before the logger, a second instance would truncate the log of the running one.
  const auto instance =
    bibstd::system::single_instance::claim(data_folder, std::string{verselens::version::data_folder_name});
  if(!instance.is_owner())
  {
    return verselens::show_already_running(argc, argv, data_folder);
  }

  const auto logger = arcstd::util::logger(
    data_folder,
    std::format(
      "executable: {}\nversion: {}\ncommit_hash: {}\ncommit_date: {}\nupdater: {}\n",
      arcstd::system::filesystem::executable_location().string(),
      verselens::version::version_string,
      verselens::version::commit_hash,
      verselens::version::commit_date,
      updater_name
    )
  );
  if(const auto& single_instance_error = instance.error(); single_instance_error.has_value())
  {
    LOG_WARN("single instance guard inactive: {}", *single_instance_error);
  }

#ifdef VERSELENS_VELOPACK
  // An update downloaded by an earlier run restarts the application into the new version
  if(velopack.install_pending_update())
  {
    return EXIT_SUCCESS;
  }
#endif

  if(!bibstd::system::screen::init())
  {
    LOG_ERROR("failed to initialize screen settings");
    return EXIT_FAILURE;
  }

  // The scopes of the backend, the bridges and the tray, which all go before it.
  auto scope_factory = bibstd::execution::parallel_scope_factory{};

  // Init backend components.
  auto backend = verselens::construct_backend(data_folder, scope_factory);

  // Initialize Qt application.
  verselens::configure_qml_layer();
  QGuiApplication app(argc, argv);

  // Note bridge and translations must be declared before engine so they outlive QML objects
  auto bridge = verselens::construct_bridge(app, backend, scope_factory);
  verselens::connect_bridge(bridge);

  // Init the display names of the frontend. The backend deals with identifiers only.
  auto translations = verselens::construct_translations(backend, scope_factory);

#ifdef VERSELENS_VELOPACK
  // Keeps the installed app up to date
  const auto updater = verselens::construct_velopack_updater(app, bridge, translations);
#endif

  QQmlApplicationEngine engine;

  verselens::connect_engine(engine, app, bridge);

  // Start system tray.
  const auto tray_guard = verselens::construct_tray(app, bridge, translations, scope_factory);

  const auto reval = QGuiApplication::exec();

  verselens::shutdown_backend(backend);
  LOG_INFO("exit application: {}", reval);
  return reval;
}
