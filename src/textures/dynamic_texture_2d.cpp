/*
===========================================================================
  VGLX https://vglx.org
  Copyright © 2024 - Present, Shlomi Nissan
===========================================================================
*/

#include "vglx/textures/dynamic_texture_2d.hpp"

#include "utilities/logger.hpp"

#include <algorithm>
#include <bit>
#include <utility>

namespace vglx {

DynamicTexture2D::DynamicTexture2D(const Parameters& params) :
    width(params.width),
    height(params.height),
    mips(params.mips)
{
    format = params.format;
    color_space = params.color_space;
    row_alignment = RowAlignment::OneByte;
    generate_mipmaps = false;
    min_filter = MinFilter::Nearest;
    mag_filter = MagFilter::Nearest;
}

auto DynamicTexture2D::ValidateMipChain() const -> bool {
    const auto max_mips = std::bit_width(static_cast<unsigned>(std::max(width, height)));
    if (width > 0 && height > 0 && mips > 0 && std::cmp_less_equal(mips, max_mips)) {
        return true;
    }

    Logger::LogOnce(
        LogLevel::Error, "Invalid dynamic texture {}: {} x {} with {} mip levels",
        DisplayName(), width, height, mips
    );

    return false;
}

auto DynamicTexture2D::UpdateSubregion(
    unsigned int mip_level,
    int x,
    int y,
    int w,
    int h,
    std::span<const std::uint8_t> data
) -> void {
    if (!ValidateMipChain()) return;

    if (mip_level >= mips) {
        Logger::Log(
            LogLevel::Error,
            "UpdateSubregion failed for texture {}: mip level {} is out of range (max {})",
            DisplayName(), mip_level, mips - 1
        );
        return;
    }

    if (w <= 0 || h <= 0) {
        Logger::Log(
            LogLevel::Error,
            "UpdateSubregion failed for texture {}: invalid subregion size ({} x {})",
            DisplayName(), w, h
        );
        return;
    }

    const auto mip_width = std::max(1, width >> mip_level);
    const auto mip_height = std::max(1, height >> mip_level);
    if (x < 0 || y < 0 || x > mip_width - w || y > mip_height - h) {
        Logger::Log(
            LogLevel::Error,
            "UpdateSubregion failed for texture {}: subregion exceeds mip {} dimensions ({} x {})",
            DisplayName(), mip_level, mip_width, mip_height
        );
        return;
    }

    const auto bpp = bytes_per_pixel(format);
    const auto pixels = static_cast<std::uint64_t>(w) * h;
    if (data.size() % bpp != 0 || data.size() / bpp != pixels) {
        Logger::Log(
            LogLevel::Error,
            "UpdateSubregion failed for texture {}: got {} bytes for {} pixels at {} bytes per pixel",
            DisplayName(), data.size(), pixels, bpp
        );
        return;
    }

    pending_.emplace_back(PendingUpdate {
        .mip_level = mip_level,
        .x = x,
        .y = y,
        .w = w,
        .h = h,
        .bytes = {data.begin(), data.end()}
    });
}

}
