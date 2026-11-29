#pragma once

#include "src/construct_bridge.hpp"
#include "src/construct_translations.hpp"

#include <arcstd/execution/scope_factory.hpp>
#include <arcstd/util/scope_guard.hpp>

#include <QGuiApplication>

namespace verselens
{

///
/// Start the system tray. Its entries are named through the translations and follow the
/// language they are displayed in, their callbacks run in a scope of \p scope_factory.
/// \return guard removing the tray when it goes out of scope
///
[[nodiscard]] auto construct_tray(
  QGuiApplication& app,
  bridge_instance& bridge,
  translations_instance& translations,
  arcstd::execution::scope_factory& scope_factory
) -> arcstd::util::shared_scope_guard;

} // namespace verselens
