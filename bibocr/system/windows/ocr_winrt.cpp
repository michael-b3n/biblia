#include "bibocr/system/ocr.hpp"
#include "bibocr/system/windows/language_tag.hpp"
#include "bibocr/txt/ocr_engine.hpp"
#include "bibocr/util/language.hpp"

#include <arcstd/math/coordinates.hpp>
#include <arcstd/meta/lossless_conversion.hpp>
#include <arcstd/util/exception.hpp>
#include <arcstd/util/log.hpp>
#include <arcstd/util/numeric_cast.hpp>

#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Globalization.h>
#include <winrt/Windows.Graphics.Imaging.h>
#include <winrt/Windows.Media.Ocr.h>

#include <algorithm>
#include <cassert>
#include <memory>
#include <ranges>
#include <variant>

namespace bibocr::system
{
namespace
{

namespace winrt_ocr = winrt::Windows::Media::Ocr;
namespace winrt_imaging = winrt::Windows::Graphics::Imaging;
namespace winrt_globalization = winrt::Windows::Globalization;

///
/// Map bibocr::util::language to Windows BCP-47 language tag.
/// \return BCP-47 language tag corresponding to the given language
///
auto to_language_tag(const bibocr::util::language language) -> winrt::hstring
{
  return winrt::hstring{bibocr::system::language_wtag_map.at(language)};
}

///
/// Windows OCR engine implementation using Windows.Media.Ocr WinRT API.
/// \see base class ocr::engine
///
class ocr_engine_windows final : public bibocr::txt::ocr_engine<bibocr::txt::ocr_engine_tag_plain>
{
  // Variables
  winrt_ocr::OcrEngine engine_{nullptr};
  std::optional<winrt_imaging::SoftwareBitmap> bitmap_;
  mutable recognition_data recognition_data_;

public: // Structors
  explicit ocr_engine_windows(bibocr::util::language language);

public: // Accessors
  ///
  /// Check if the OCR engine was successfully created and is available for use.
  /// \return true if the OCR engine is initialized and ready, false otherwise
  ///
  auto initialized() const -> bool;

public: // Overrides$
  ///
  /// \see ocr::ocr_engine::name
  ///
  auto name() const -> name_type override;

  ///
  /// \see ocr::engine::set_image
  ///
  auto initialize(pixel_plane_view_type image, std::optional<pixel_plane_view_type::area_type> subarea) -> void override;

  ///
  /// \see ocr::engine::recognize
  ///
  auto recognize() const -> recognition_data override;

private: // Implementation
  auto create_bitmap(pixel_plane_view_type image, std::optional<pixel_plane_view_type::area_type> subarea) -> void;
  static auto compute_line_bounding_box(const std::vector<word>& words) -> bounding_box_type;
};

///
///
ocr_engine_windows::ocr_engine_windows(const bibocr::util::language language)
{
  const auto tag = to_language_tag(language);
  const auto lang = winrt_globalization::Language(tag);
  if(
    winrt_ocr::OcrEngine::IsLanguageSupported(lang) &&
    bibocr::util::language_direction_map.at(language) == bibocr::util::language_direction::ltr
  )
  {
    engine_ = winrt_ocr::OcrEngine::TryCreateFromLanguage(lang);
  }
}

///
///
auto ocr_engine_windows::initialized() const -> bool
{
  return static_cast<bool>(engine_);
}

///
///
auto ocr_engine_windows::name() const -> name_type
{
  return name_type{"System (Windows)"};
}

///
///
auto ocr_engine_windows::initialize(
  const pixel_plane_view_type image, const std::optional<pixel_plane_view_type::area_type> subarea
) -> void
{
  create_bitmap(image, subarea);
  recognition_data_.clear();
}

///
///
auto ocr_engine_windows::recognize() const -> recognition_data
{
  if(!engine_)
  {
    throw arcstd::util::exception{"Windows OCR engine is not initialized"};
  }
  if(!bitmap_)
  {
    LOG_WARN("Windows OCR: bitmap empty");
    return {};
  }
  try
  {
    const auto result = engine_.RecognizeAsync(*bitmap_).get();
    recognition_data_.clear();

    // The offset for converting Windows OCR coordinates back to image coordinates
    const auto to_word_data = [](const auto& w)
    {
      const auto rect = w.BoundingRect();
      const auto origin = arcstd::math::coordinates{
        arcstd::util::numeric_cast_rt<std::int32_t>(rect.X), arcstd::util::numeric_cast_rt<std::int32_t>(rect.Y)
      };
      const auto corner = arcstd::math::coordinates{
        origin.x() + arcstd::util::numeric_cast_rt<std::int32_t>(rect.Width),
        origin.y() + arcstd::util::numeric_cast_rt<std::int32_t>(rect.Height)
      };
      return word{winrt::to_string(w.Text()), bounding_box_type(origin, corner)};
    };

    for(const auto& l : result.Lines())
    {
      auto words_data = l.Words() | std::views::transform(to_word_data) | std::ranges::to<std::vector>();
      auto combined_bounding_box = compute_line_bounding_box(words_data);
      auto line_data = line{.text = winrt::to_string(l.Text()), .bounding_box = combined_bounding_box};
      const auto to_recognition_data = [&](auto&& word_data)
      { return recognition_data::value_type{.word_data = std::move(word_data), .line_data = line_data}; };
      recognition_data_.append_range(words_data | std::views::as_rvalue | std::views::transform(to_recognition_data));
    }

    return recognition_data_;
  }
  catch(const winrt::hresult_error& e)
  {
    LOG_ERROR("Windows OCR recognition failed: {}", winrt::to_string(e.message()));
    return {};
  }
  catch(...)
  {
    LOG_ERROR("unknown exception in Windows OCR recognition: {}", arcstd::util::exception_report());
    return {};
  }
}

///
///
auto ocr_engine_windows::create_bitmap(
  const pixel_plane_view_type image, const std::optional<pixel_plane_view_type::area_type> subarea
) -> void
{
  const auto [width, height] = [&]
  {
    using area_type = decltype(subarea)::value_type;
    using size_type = std::uint64_t;
    if(subarea)
    {
      const auto overlap =
        arcstd::math::overlap(*subarea, area_type(arcstd::math::coordinates{0, 0}, image.width(), image.height()));
      return overlap ? std::pair{arcstd::math::size(overlap->horizontal_range()), arcstd::math::size(overlap->vertical_range())}
                     : std::pair{size_type{0}, size_type{0}};
    }
    else
    {
      static_assert(arcstd::meta::is_lossless_conversion_v<decltype(image.width()), size_type>);
      static_assert(arcstd::meta::is_lossless_conversion_v<decltype(image.height()), size_type>);
      return std::pair{static_cast<size_type>(image.width()), static_cast<size_type>(image.height())};
    }
  }();

  // Create SoftwareBitmap with Bgra8 format (alpha ignored since screen captures have no alpha)
  bitmap_ = winrt_imaging::SoftwareBitmap(
    winrt_imaging::BitmapPixelFormat::Bgra8,
    arcstd::util::numeric_cast_rt<int>(width),
    arcstd::util::numeric_cast_rt<int>(height),
    winrt_imaging::BitmapAlphaMode::Ignore
  );

  // Copy pixel data. The pixel_plane is stored top-down (compatible with Tesseract/Leptonica),
  // and SoftwareBitmap also expects top-down, so no row flipping is needed.

  auto buffer = bitmap_.value().LockBuffer(winrt_imaging::BitmapBufferAccessMode::Write);
  auto reference = buffer.CreateReference();

  auto [dst_data, dst_capacity] = [&]
  {
    std::uint8_t* ptr = nullptr;
    std::uint32_t cap = 0;
    auto byte_access = reference.as<winrt::impl::IMemoryBufferByteAccess>();
    byte_access->GetBuffer(&ptr, &cap);
    return std::pair{ptr, cap};
  }();

  const auto for_each_pixel = [&](const auto& p)
  {
    const auto& [i, pixel] = p;
    // pixel is RGBA, SoftwareBitmap expects BGRA. Alpha is set to 255 (opaque)
    // because screen captures do not set the alpha channel.
    dst_data[(i * 4) + 0] = pixel.blue;
    dst_data[(i * 4) + 1] = pixel.green;
    dst_data[(i * 4) + 2] = pixel.red;
    dst_data[(i * 4) + 3] = 255;
  };

  if(subarea)
  {
    std::ranges::for_each(image.data_view(*subarea) | std::views::enumerate, for_each_pixel);
  }
  else
  {
    std::ranges::for_each(image | std::views::enumerate, for_each_pixel);
  }
  reference.Close();
  buffer.Close();
}

///
///
auto ocr_engine_windows::compute_line_bounding_box(const std::vector<word>& words) -> bounding_box_type
{
  auto rect = bounding_box_type(arcstd::math::coordinates{0, 0}, 0u, 0u);
  std::ranges::for_each(words, [&rect](const auto& word) { rect = arcstd::math::surrounding_rect(rect, word.bounding_box); });
  return rect;
}

} // namespace

///
///
auto ocr::create(const bibocr::util::language language) -> bibocr::txt::ocr_engine_uptr_variant_type
{
  using return_type = std::unique_ptr<bibocr::txt::ocr_engine<bibocr::txt::ocr_engine_tag_plain>>;
  return_type engine = std::make_unique<ocr_engine_windows>(language);
  if(!static_cast<ocr_engine_windows&>(*engine).initialized())
  {
    LOG_ERROR("failed to initialize Windows OCR engine");
    return std::monostate{};
  }
  return engine;
}

} // namespace bibocr::system
