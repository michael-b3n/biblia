#include "test_utils/files.hpp"
#include "test_utils/scripts.hpp"
#include "test_utils/temp_folder.hpp"
#include "test_utils/wait_until.hpp"

#include <arcstd/lua/lua_engine.hpp>
#include <bibstd/execution/parallel_scope_factory.hpp>
#include <bibstd/lua/bundled_scripts.hpp>
#include <bibstd/system/locale.hpp>
#include <bibstd/workflow/workflow_bible_ref_lookup.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

namespace bibstd::workflow
{
namespace
{

// Offers the translations AAA and BBB
constexpr auto lookup_script = R"(
  return {
    name = "Mine",
    description = "",
    node = "mine",
    ["lookup.translations"] = function(input)
      return {names = {"AAA", "BBB"}, defaults = {"BBB", "CCC"}}
    end,
    ["lookup.url"] = function() return {url = "https://example.com"} end,
  }
)";

// Offers no translations
constexpr auto plain_script = R"(
  return {
    name = "Plain",
    description = "",
    node = "plain",
    ["lookup.translations"] = function() return {names = {}} end,
    ["lookup.url"] = function() return {url = "https://example.com"} end,
  }
)";

///
/// Script and lookup workflow with the user scripts \p scripts by file name. \p script and \p translations are the
/// settings of a former run.
///
struct lookup_fixture final
{
  bibstd::execution::parallel_scope_factory scope_factory;
  arcstd::test_utils::temp_folder folder;
  std::shared_ptr<arcstd::lua::lua_engine> script;
  std::shared_ptr<workflow_bible_ref_lookup> lookup;

  explicit lookup_fixture(
    std::string_view name,
    const std::map<std::string, std::string>& scripts = {},
    const std::string& selected = {},
    const std::vector<std::string>& translations = {}
  );
};

///
///
lookup_fixture::lookup_fixture(
  const std::string_view name,
  const std::map<std::string, std::string>& scripts,
  const std::string& selected,
  const std::vector<std::string>& translations
)
  : folder{name}
{
  const auto scripts_folder = folder.path() / "scripts";
  std::filesystem::create_directories(scripts_folder);
  std::ranges::for_each(
    scripts, [&](const auto& entry) { arcstd::test_utils::write_file(scripts_folder / entry.first, entry.second); }
  );
  if(!selected.empty())
  {
    const auto writer = std::make_shared<arcstd::setting::setting_store>(folder.path());
    const auto settings = workflow_bible_ref_lookup_settings{writer};
    std::ignore = settings.script->value(selected);
    std::ignore = settings.translations->value(translations);
  }
  const auto settings = arcstd::test_utils::make_script_settings(folder.path(), !scripts.empty());
  script = std::make_shared<arcstd::lua::lua_engine>(settings, lua::bundled::all);
  lookup = std::make_shared<workflow_bible_ref_lookup>(settings, script, scope_factory);
  // Last, as the app does
  arcstd::test_utils::load_scripts(*script);
}

///
/// \return the values \p setting can be chosen from
///
template<typename T>
[[nodiscard]] auto available(const T& setting)
{
  using value_type = std::remove_cvref_t<decltype(setting->value())>;
  return std::get<typename arcstd::setting::setting_validator_list<value_type>::sptr_type>(setting->validator)->available();
}

///
/// \return the translations bibleserver.com shows by default, by the language of the user
///
[[nodiscard]] auto default_translations() -> std::vector<std::string>
{
  using result_type = std::vector<std::string>;
  return bibstd::system::locale::preferred_language() == bibocr::util::language::german
           ? result_type{"Neue Genfer Übersetzung", "Elberfelder Bibel"}
           : result_type{"New International Version", "English Standard Version"};
}

} // namespace

TEST_CASE("workflow_bible_ref_lookup_chooses_the_bundled_script", "[workflow]")
{
  const auto fixture = lookup_fixture{"workflow_bible_ref_lookup_chooses_the_bundled_script"};
  const auto& settings = fixture.lookup->settings();
  // Loaded although the scripts of the user are not, with the translations of the language
  REQUIRE(arcstd::test_utils::wait_until([&]() { return settings.translations->value() == default_translations(); }));
  CHECK(settings.script->value() == "Bibleserver");
  CHECK(available(settings.script) == std::vector<std::string>{"Bible.com", "Bibleserver"});
  CHECK(available(settings.translations).size() == 17);
}

TEST_CASE("workflow_bible_ref_lookup_follows_the_chosen_script", "[workflow]")
{
  const auto fixture = lookup_fixture{
    "workflow_bible_ref_lookup_follows_the_chosen_script", {{"mine.lua", lookup_script}, {"other.lua", "return 1"}}
  };
  const auto& settings = fixture.lookup->settings();
  REQUIRE(arcstd::test_utils::wait_until([&]() { return settings.translations->value() == default_translations(); }));
  // Only scripts offering the lookup, the chosen one stays
  CHECK(available(settings.script) == std::vector<std::string>{"Bible.com", "Bibleserver", "Mine"});
  CHECK(settings.script->value() == "Bibleserver");

  // Another script has other translations, the defaults it offers are chosen
  REQUIRE(settings.script->value("Mine"));
  REQUIRE(arcstd::test_utils::wait_until([&]() { return settings.translations->value() == std::vector<std::string>{"BBB"}; }));
  CHECK(available(settings.translations) == std::vector<std::string>{"AAA", "BBB"});
  // The other bundled script, with the translation of the language
  const auto german = bibstd::system::locale::preferred_language() == bibocr::util::language::german;
  REQUIRE(settings.script->value("Bible.com"));
  REQUIRE(arcstd::test_utils::wait_until([&]() { return available(settings.translations).size() == 12; }));
  const auto translation = std::vector<std::string>{german ? "Elberfelder 1905" : "New International Version"};
  CHECK(arcstd::test_utils::wait_until([&]() { return settings.translations->value() == translation; }));
  REQUIRE(settings.script->value("Mine"));
  REQUIRE(arcstd::test_utils::wait_until([&]() { return settings.translations->value() == std::vector<std::string>{"BBB"}; }));

  // The script is gone, the lookup is the one of the script offering the most translations, not of the first one
  std::filesystem::remove(fixture.folder.path() / "scripts" / "mine.lua");
  arcstd::test_utils::load_scripts(*fixture.script);
  REQUIRE(arcstd::test_utils::wait_until([&]() { return settings.script->value() == "Bibleserver"; }));
  CHECK(arcstd::test_utils::wait_until([&]() { return settings.translations->value() == default_translations(); }));
}

TEST_CASE("workflow_bible_ref_lookup_keeps_the_settings_of_a_former_run", "[workflow]")
{
  SECTION("of a script of the user")
  {
    const auto fixture = lookup_fixture{
      "workflow_bible_ref_lookup_keeps_the_settings_of_a_script", {{"mine.lua", lookup_script}}, "Mine", {"AAA"}
    };
    const auto& settings = fixture.lookup->settings();
    REQUIRE(arcstd::test_utils::wait_until([&]() { return available(settings.translations).size() == 2; }));
    CHECK(settings.script->value() == "Mine");
    CHECK(settings.translations->value() == std::vector<std::string>{"AAA"});
  }

  SECTION("but no translation the script does not offer")
  {
    // The names of the translations of former versions next to one of this
    const auto former = std::vector<std::string>{"ngu", "LUT", "Lutherbibel"};
    const auto fixture = lookup_fixture{"workflow_bible_ref_lookup_keeps_no_unknown_translation", {}, "Bibleserver", former};
    const auto& settings = fixture.lookup->settings();
    REQUIRE(arcstd::test_utils::wait_until([&]() { return !available(settings.translations).empty(); }));
    CHECK(
      arcstd::test_utils::wait_until([&]()
                                     { return settings.translations->value() == std::vector<std::string>{"Lutherbibel"}; })
    );
  }

  SECTION("but no script that is gone")
  {
    const auto fixture = lookup_fixture{"workflow_bible_ref_lookup_keeps_no_script_gone", {}, "Mine", {"AAA"}};
    const auto& settings = fixture.lookup->settings();
    REQUIRE(arcstd::test_utils::wait_until([&]() { return settings.script->value() == "Bibleserver"; }));
    CHECK(arcstd::test_utils::wait_until([&]() { return settings.translations->value() == default_translations(); }));
  }
}

TEST_CASE("workflow_bible_ref_lookup_takes_a_script_without_translations", "[workflow]")
{
  const auto fixture = lookup_fixture{
    "workflow_bible_ref_lookup_takes_a_script_without_translations", {{"plain.lua", plain_script}}, "Plain", {"NIV"}
  };
  const auto& settings = fixture.lookup->settings();
  // None to choose from, none is chosen
  REQUIRE(arcstd::test_utils::wait_until([&]() { return settings.translations->value().empty(); }));
  CHECK(settings.script->value() == "Plain");
  CHECK(available(settings.translations).empty());
}

} // namespace bibstd::workflow
