#include <arcstd/execution/scope.hpp>
#include <arcstd/util/exception.hpp>
#include <bibstd/execution/parallel_scope_factory.hpp>

#include <catch2/catch_test_macros.hpp>

#include <atomic>
#include <chrono>
#include <exception>
#include <stdexcept>
#include <string>
#include <thread>

namespace bibstd::execution
{

TEST_CASE("parallel_scope_factory_runs_launched_work_on_another_thread", "[execution]")
{
  auto thread = std::thread::id{};
  auto ran = std::atomic_bool{false};
  auto factory = parallel_scope_factory{};
  const auto work = factory.make_scope();
  work->launch(
    [&]
    {
      thread = std::this_thread::get_id();
      ran = true;
      ran.notify_all();
    },
    {}
  );
  ran.wait(false);
  CHECK(thread != std::this_thread::get_id());
}

TEST_CASE("parallel_scope_factory_hands_the_exception_of_work_to_its_handler", "[execution]")
{
  auto report = std::string{};
  auto handled = std::atomic_bool{false};
  auto factory = parallel_scope_factory{};
  const auto work = factory.make_scope();
  work->launch(
    [] { throw std::runtime_error{"expected by the test"}; },
    [&](const std::exception_ptr& error)
    {
      report = arcstd::util::exception_report(error);
      handled = true;
      handled.notify_all();
    }
  );
  handled.wait(false);
  CHECK(report == "expected by the test");
}

TEST_CASE("parallel_scope_factory_survives_failing_work", "[execution]")
{
  auto ran = std::atomic_bool{false};
  auto factory = parallel_scope_factory{};
  const auto work = factory.make_scope();
  // Logged, without a handler and with one that fails too
  work->launch([] { throw std::runtime_error{"expected by the test"}; }, {});
  work->launch(
    [] { throw std::runtime_error{"expected by the test"}; },
    [](const std::exception_ptr&) { throw std::runtime_error{"expected by the test"}; }
  );
  work->launch(
    [&]
    {
      ran = true;
      ran.notify_all();
    },
    {}
  );
  ran.wait(false);
  CHECK(ran);
}

TEST_CASE("parallel_scope_factory_stop_waits_for_running_work", "[execution]")
{
  auto started = std::atomic_bool{false};
  auto finished = std::atomic_bool{false};
  auto factory = parallel_scope_factory{};
  const auto work = factory.make_scope();
  work->launch(
    [&]
    {
      started = true;
      started.notify_all();
      std::this_thread::sleep_for(std::chrono::milliseconds{50});
      finished = true;
    },
    {}
  );
  started.wait(false);
  work->stop();
  CHECK(finished);
}

TEST_CASE("parallel_scope_factory_stops_from_two_threads_at_once", "[execution]")
{
  auto started = std::atomic_bool{false};
  auto finished = std::atomic_bool{false};
  auto finished_for_other = std::atomic_bool{false};
  auto factory = parallel_scope_factory{};
  const auto work = factory.make_scope();
  work->launch(
    [&]
    {
      started = true;
      started.notify_all();
      std::this_thread::sleep_for(std::chrono::milliseconds{50});
      finished = true;
    },
    {}
  );
  started.wait(false);
  auto other = std::jthread{[&]
                            {
                              work->stop();
                              finished_for_other = finished.load();
                            }};
  work->stop();
  other.join();
  CHECK(finished);
  CHECK(finished_for_other);
}

TEST_CASE("parallel_scope_factory_drops_work_launched_after_stop", "[execution]")
{
  auto ran = std::atomic_bool{false};
  auto factory = parallel_scope_factory{};
  const auto work = factory.make_scope();
  work->stop();
  work->launch([&] { ran = true; }, {});
  std::this_thread::sleep_for(std::chrono::milliseconds{20});
  CHECK_FALSE(ran);
}

} // namespace bibstd::execution
