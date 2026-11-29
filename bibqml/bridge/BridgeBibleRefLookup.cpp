#include "bibqml/bridge/BridgeBibleRefLookup.hpp"
#include "bibqml/util/ScriptureAccess.hpp"

#include <arcstd/execution/scope.hpp>
#include <arcstd/util/exception.hpp>
#include <arcstd/util/format.hpp>
#include <arcstd/util/log.hpp>
#include <bibstd/workflow/workflow_bible_ref_lookup.hpp>
#include <bibstd/workflow/workflow_scripture.hpp>

#include <QMetaObject>

#include <exception>

namespace bibqml
{

///
///
BridgeBibleRefLookup::BridgeBibleRefLookup(
  std::shared_ptr<bibstd::workflow::workflow_bible_ref_lookup> workflowBibleRefLookup,
  std::shared_ptr<bibstd::workflow::workflow_scripture> workflowScripture,
  arcstd::execution::scope_factory& scopeFactory,
  const arcstd::util::non_owning_ptr<QObject> parent
)
  : QObject{parent}
  , workflowBibleRefLookup_{std::move(workflowBibleRefLookup)}
  , workflowScripture_{std::move(workflowScripture)}
  , scope_{scopeFactory.make_scope()}
{
}

///
///
BridgeBibleRefLookup::~BridgeBibleRefLookup() noexcept = default;

///
///
void BridgeBibleRefLookup::lookup(
  const QString& bookId, const int chapterBegin, const int verseBegin, const int chapterEnd, const int verseEnd
)
{
  using params = bibstd::workflow::workflow_scripture::scripture_params::value_type;
  const auto versification = workflowScripture_->versification_or_fallback(params{});

  if(const auto range = toReferenceRange(versification.get(), bookId, chapterBegin, verseBegin, chapterEnd, verseEnd))
  {
    start({*range});
  }
}

///
///
void BridgeBibleRefLookup::lookupChapter(const QString& bookId, const int chapter)
{
  using params = bibstd::workflow::workflow_scripture::scripture_params::value_type;
  const auto versification = workflowScripture_->versification_or_fallback(params{});
  const auto first = toReference(versification.get(), bookId, chapter, 1);
  if(!first)
  {
    return;
  }
  const auto verseCount = versification.get().verse_count(first->book(), first->chapter());
  const auto last = bibstd::bible::reference::create(first->book(), chapter, verseCount, versification.get());
  start({
    bibstd::bible::reference_range{*first, last.value_or(*first)}
  });
}

///
///
void BridgeBibleRefLookup::disconnect()
{
  scope_->stop();
}

///
///
void BridgeBibleRefLookup::start(std::vector<bibstd::bible::reference_range>&& ranges)
{
  const auto params = bibstd::workflow::workflow_bible_ref_lookup::params{{std::move(ranges)}};
  processId_ = params.process_id();
  if(!running_)
  {
    running_ = true;
    emit runningChanged(running_);
  }
  LOG_DEBUG("start bible reference lookup: references=[{}]", arcstd::util::format::join(params->references, ", "));
  auto finish = [this, processId = params.process_id()]()
  {
    // A newer lookup took over in the meantime, only its end is of interest.
    if(processId_ == processId && running_)
    {
      running_ = false;
      emit runningChanged(running_);
    }
  };
  auto lookup = [this, params, finish]() mutable
  {
    workflowBibleRefLookup_->lookup(params);
    QMetaObject::invokeMethod(this, std::move(finish), Qt::QueuedConnection);
  };
  auto failed = [this, finish](const std::exception_ptr& error) mutable
  {
    LOG_ERROR("bible reference lookup failed: {}", arcstd::util::exception_report(error));
    QMetaObject::invokeMethod(this, std::move(finish), Qt::QueuedConnection);
  };
  scope_->launch(std::move(lookup), std::move(failed));
}

} // namespace bibqml
