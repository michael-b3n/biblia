#pragma once

#include <arcstd/execution/scope.hpp>
#include <arcstd/execution/scope_factory.hpp>
#include <arcstd/util/non_owning_ptr.hpp>
#include <bibstd/bible/reference_range.hpp>
#include <bibstd/workflow/process_params.hpp>

#include <QObject>
#include <QString>
#include <qtmetamacros.h>
#include <QtQml/qqmlregistration.h>

#include <memory>
#include <vector>

namespace bibstd::workflow
{
class workflow_bible_ref_lookup;
class workflow_scripture;
} // namespace bibstd::workflow

namespace bibqml
{

///
/// QML bridge for workflow_bible_ref_lookup.
/// Opens bible references in the browser.
///
class BridgeBibleRefLookup final : public QObject
{
  Q_OBJECT
  QML_ELEMENT

  Q_PROPERTY(bool running MEMBER running_ NOTIFY runningChanged FINAL)

  // Variables
  const std::shared_ptr<bibstd::workflow::workflow_bible_ref_lookup> workflowBibleRefLookup_;
  const std::shared_ptr<bibstd::workflow::workflow_scripture> workflowScripture_;
  bibstd::workflow::process_id_type processId_;
  bool running_{false};
  std::unique_ptr<arcstd::execution::scope> scope_;

public: // Structors
  explicit BridgeBibleRefLookup(
    std::shared_ptr<bibstd::workflow::workflow_bible_ref_lookup> workflowBibleRefLookup,
    std::shared_ptr<bibstd::workflow::workflow_scripture> workflowScripture,
    arcstd::execution::scope_factory& scopeFactory,
    arcstd::util::non_owning_ptr<QObject> parent = nullptr
  );
  ~BridgeBibleRefLookup() noexcept override;

public: // Modifiers
  ///
  /// Open a bible reference range in the browser.
  ///
  Q_INVOKABLE void lookup(const QString& bookId, int chapterBegin, int verseBegin, int chapterEnd, int verseEnd);

  ///
  /// Open a whole chapter in the browser.
  ///
  Q_INVOKABLE void lookupChapter(const QString& bookId, int chapter);

  ///
  /// This will stop the frontend backend communication.
  ///
  void disconnect();

signals:
  void runningChanged(bool running);

private: // Implementation
  ///
  /// Start the lookup workflow for the provided reference ranges and track the running state.
  ///
  void start(std::vector<bibstd::bible::reference_range>&& ranges);
};

} // namespace bibqml
