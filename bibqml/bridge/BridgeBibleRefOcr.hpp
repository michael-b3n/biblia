#pragma once

#include "bibqml/util/ScreenConversion.hpp"

#include <arcstd/execution/scope_factory.hpp>
#include <arcstd/setting/setting_type_erased.hpp>
#include <arcstd/signal/queued_connections.hpp>
#include <arcstd/util/non_owning_ptr.hpp>
#include <bibocr/data/screen_types.hpp>
#include <bibstd/bible/reference_range.hpp>
#include <bibstd/workflow/process_params.hpp>
#include <bibstd/workflow/workflow_hotkey.hpp>

#include <QObject>
#include <QPoint>
#include <QRect>
#include <qtmetamacros.h>
#include <QtQml/qqmlregistration.h>

#include <memory>
#include <mutex>
#include <optional>

namespace bibstd::workflow
{
class workflow_bible_ref_ocr;
class workflow_bible_ref_ocr_auto;
} // namespace bibstd::workflow

namespace bibqml
{

///
/// QML bridge for the two reference searches: runs the manual one and steers the automatic one.
/// Both report their references through the same signals.
///
class BridgeBibleRefOcr final : public QObject
{
  Q_OBJECT
  QML_ELEMENT

  Q_PROPERTY(bool manualSearchRunning MEMBER manualSearchRunning_ NOTIFY manualSearchRunningChanged FINAL)
  Q_PROPERTY(bool autoSearchRunning MEMBER autoSearchRunning_ NOTIFY autoSearchRunningChanged FINAL)
  Q_PROPERTY(QPoint cursorPosition MEMBER cursorPosition_ NOTIFY cursorPositionChanged FINAL)

  // Typedefs
  using AutoSearchSettingType = arcstd::util::non_owning_ptr<arcstd::setting::setting_type_erased<bool>>;

  // Variables
  const std::shared_ptr<bibstd::workflow::workflow_bible_ref_ocr> workflowBibleRefOcr_;
  const std::shared_ptr<bibstd::workflow::workflow_bible_ref_ocr_auto> workflowBibleRefOcrAuto_;
  const bibstd::workflow::workflow_hotkey::shared_sig_type manualSearchSig_;
  const AutoSearchSettingType autoSearchSetting_;

  std::optional<bibstd::workflow::process_id_type> manualSearchProcessId_;
  std::optional<bibqml::CursorPositionPair> manualSearchCursor_;
  std::optional<bibstd::workflow::process_id_type> autoSearchDetectionId_;
  std::optional<bibqml::CursorPositionPair> autoSearchCursor_;
  bool manualSearchRunning_{false};
  bool autoSearchRunning_{false};
  QPoint cursorPosition_{0, 0};
  mutable std::mutex autoSearchMtx_;
  arcstd::signal::queued_connections connections_;

public: // Structors
  explicit BridgeBibleRefOcr(
    std::shared_ptr<bibstd::workflow::workflow_bible_ref_ocr> workflowBibleRefOcr,
    std::shared_ptr<bibstd::workflow::workflow_bible_ref_ocr_auto> workflowBibleRefOcrAuto,
    const std::shared_ptr<bibstd::workflow::workflow_hotkey>& workflowHotkey,
    const std::shared_ptr<arcstd::setting::setting_store>& workflowSettings,
    arcstd::execution::scope_factory& scopeFactory,
    arcstd::util::non_owning_ptr<QObject> parent = nullptr
  );

public: // Modifiers
  ///
  /// Ask the automatic reference search to start or to stop. This only states the intent and
  /// returns immediately, the search itself reports its state by the autoSearchRunning property.
  ///
  Q_INVOKABLE void setAutoSearch(bool enabled);

  ///
  /// Disconnect all signal connections.
  /// This will stop the frontend backend communication.
  ///
  void disconnect();

signals:
  // clang-format off
  void manualSearchRunningChanged(bool manualSearchRunning);
  void autoSearchRunningChanged(bool autoSearchRunning);
  void cursorPositionChanged(const QPoint& cursorPosition);
  void referenceFound(const QString& bookId, int chapter, int verse);
  void referenceRangeFound(const QString& bookId, int chapterBegin, int verseBegin, int chapterEnd, int verseEnd, const QRect& boundingBox);
  // clang-format on

private: // Implementation
  void runManualSearch();
  void applyAutoSearch();
  void setManualSearch(std::optional<bibstd::workflow::process_id_type> processId);
  void notifyManualSearchStarted(bibstd::workflow::process_id_type processId);
  void notifyManualSearchFinished(
    bibstd::workflow::process_id_type processId,
    std::optional<bibstd::bible::reference_range> referenceRange,
    std::optional<bibocr::data::screen_rect_type> boundingBox
  );
  void notifyAutoSearchDetecting(bibstd::workflow::process_id_type detectionId);
  void notifyAutoSearchDetection(
    bibstd::workflow::process_id_type detectionId,
    bibstd::bible::reference_range referenceRange,
    std::optional<bibocr::data::screen_rect_type> boundingBox
  );
  void notifyAutoSearchRunning(bool running);
  void emitCursorPosition(const std::optional<bibqml::CursorPositionPair>& cursor);
  void emitReference(
    const bibstd::bible::reference_range& referenceRange,
    const std::optional<bibocr::data::screen_rect_type>& boundingBox,
    const std::optional<bibqml::CursorPositionPair>& cursor
  );
};

} // namespace bibqml
