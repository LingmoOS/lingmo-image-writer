// SPDX-FileCopyrightText: 2026 LingmoOS Contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The writer's read-back verification against regular files: a matching
// device, a differing byte, a short device, a write/verify round trip and
// cancellation.

#include "devicewriter.h"

#include <atomic>
#include <cassert>
#include <filesystem>
#include <fstream>
#include <string>

namespace fs = std::filesystem;
using writer::verifyImage;
using writer::writeImage;

namespace {

void writeFile(const fs::path& path, const std::string& data)
{
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out.write(data.data(), std::streamsize(data.size()));
}

} // namespace

int main()
{
    const fs::path dir = fs::temp_directory_path() / "lingmo-image-writer-test";
    fs::remove_all(dir);
    fs::create_directories(dir);
    const fs::path image = dir / "image.bin";
    const fs::path device = dir / "device.bin";

    std::string data(3 * 1024 * 1024 + 123, '\0');
    for (size_t i = 0; i < data.size(); ++i) data[i] = char((i * 37) & 0xFF);
    writeFile(image, data);
    writeFile(device, data);

    std::atomic_bool cancelled{false};
    std::string error;
    double progress = 0;
    int updates = 0;
    assert(verifyImage(image.string(), device.string(),
                       [&](double fraction) {
                           progress = fraction;
                           ++updates;
                       },
                       cancelled, &error));
    assert(progress == 1.0);
    assert(updates > 0);
    assert(error.empty());

    // One different byte fails the comparison.
    {
        std::fstream out(device, std::ios::binary | std::ios::in | std::ios::out);
        out.seekp(1024);
        out.put('X');
    }
    error.clear();
    assert(!verifyImage(image.string(), device.string(), {}, cancelled, &error));
    assert(error.find("does not match") != std::string::npos);

    // A device shorter than the image fails rather than matching a prefix.
    writeFile(device, data.substr(0, 100));
    error.clear();
    assert(!verifyImage(image.string(), device.string(), {}, cancelled, &error));
    assert(error.find("shorter") != std::string::npos);

    // A read-back after a real write matches the image.
    fs::remove(device);
    error.clear();
    assert(writeImage(image.string(), device.string(), {}, cancelled, &error));
    error.clear();
    assert(verifyImage(image.string(), device.string(), {}, cancelled, &error));

    // Cancellation stops the comparison.
    cancelled.store(true);
    error.clear();
    assert(!verifyImage(image.string(), device.string(), {}, cancelled, &error));
    assert(error == "cancelled");

    fs::remove_all(dir);
    return 0;
}
