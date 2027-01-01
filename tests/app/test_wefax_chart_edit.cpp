// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kristijonas Adomaitis and OnAir contributors

#include "../../app/marine/wefax_chart_edit.h"
#include <iterator>

namespace fs = std::filesystem;
using wefaxgal::StagedChart;

static std::string readBytes(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), {});
}

static bool checkChartPixels() {
    const uint8_t rgba[] = {0, 1, 2, 255, 3, 4, 5, 128};
    std::vector<uint32_t> pixels;
    if (!wefaxgal::chartPixels(2, 1, rgba, pixels) || pixels.size() != 2) return false;
    const auto bytes = std::as_bytes(std::span(pixels));
    const auto expected = std::as_bytes(std::span(rgba));
    if (!std::equal(bytes.begin(), bytes.end(), expected.begin(), expected.end())) return false;
    const auto before = pixels;
    if (wefaxgal::chartPixels(2, 1, std::span(rgba).first(7), pixels)) return false;
    if (wefaxgal::chartPixels(1, 1, std::span(rgba).first(5), pixels)) return false;
    if (wefaxgal::chartPixels(0, 1, {}, pixels) || wefaxgal::chartPixels(1, -1, {}, pixels)) return false;
    return pixels == before;
}

static bool exercise(const fs::path& dir) {
    const auto target = dir / "chart.png";
    const std::string original("original\0bytes", 14);
    dect2::SaveStream(target, std::ios::binary) << original;
#if !defined(_WIN32) && !defined(__EMSCRIPTEN__)
    if (chmod(target.c_str(), 0600)) return false;
#endif
    {
        StagedChart first(dir);
        if (first.file.empty()) return false;
#if !defined(_WIN32) && !defined(__EMSCRIPTEN__)
        if ((fs::status(first.file.parent_path()).permissions() & (fs::perms::group_all | fs::perms::others_all)) != fs::perms::none) return false;
#endif
#if !defined(__EMSCRIPTEN__)
        StagedChart second(dir);
        if (!second.file.empty()) return false;
#endif
        dect2::SaveStream(first.file, std::ios::binary) << "edited";
        fs::path previous;
        if (!first.exchange(target, previous) || readBytes(target) != "edited") return false;
#if !defined(__EMSCRIPTEN__)
#if !defined(_WIN32)
        if (fs::status(target).permissions() != (fs::perms::owner_read | fs::perms::owner_write)) return false;
#endif
        if (previous.empty() || readBytes(previous) != original) return false;
#endif
    }
    StagedChart undo(dir);
    if (undo.file.empty()) return false;
    dect2::SaveStream(undo.file, std::ios::binary) << original;
    // Another editor wins the race between the final read and the exchange.
    dect2::SaveStream(target, std::ios::binary) << "external";
    fs::path previous;
    if (!undo.exchange(target, previous) || readBytes(target) != original) return false;
#if !defined(__EMSCRIPTEN__)
    if (readBytes(previous) != "external") return false;
#endif
    return true;
}

int main() {
    if (!checkChartPixels()) return 1;
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto dir = fs::temp_directory_path() / ("wefax-edit-test-" + std::to_string(stamp));
    if (!fs::create_directory(dir)) return 1;
    const bool ok = exercise(dir);
    std::error_code ec;
    dect2::saveRemoveAll(dir, ec);
    return ok && !ec ? 0 : 1;
}
