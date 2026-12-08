// SPDX-FileCopyrightText: 2026 LingmoOS Contributors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The image writer's backend: the removable devices an image can be written
// to (from UDisks2), and writing an image to one through `dd` with progress
// and cancellation. Writing overwrites the whole device, so the UI must
// confirm the target first and never offer a system disk.

#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace Lingmo::Files {
class VolumeManager;
}

namespace writer {

// A removable device an image can be written to.
struct Device
{
    std::string id;      // the drive's UDisks object path
    std::string device;  // /dev/sdX
    std::string name;    // model or vendor name
    uint64_t size = 0;   // bytes
    bool removable = false;
};

// Lists the removable devices (USB drives and optical media) an image can be
// written to. Excludes internal/system disks, which a user must never select.
std::vector<Device> listDevices(Lingmo::Files::VolumeManager& volumes);

// Writes `image` to `device` (e.g. /dev/sdX) with `dd`, streaming the image
// in blocks and reporting progress. `onProgress` gets the fraction 0..1.
// `cancelled`, when set, stops the write at the next block. Returns true on
// success, false with a message on failure or cancellation.
//
// This is destructive: it overwrites the whole device. Callers must confirm
// the target with the user first and ensure `device` is removable.
bool writeImage(const std::string& image, const std::string& device,
                std::function<void(double)> onProgress, const std::atomic_bool& cancelled, std::string* error);

// Reads the device back and compares it with the image, up to the image's
// length, reporting the fraction 0..1 through `onProgress`. `cancelled`, when
// set, stops the comparison at the next block. Returns true when every byte
// matches; false with a message when the device is shorter or differs.
bool verifyImage(const std::string& image, const std::string& device,
                 std::function<void(double)> onProgress, const std::atomic_bool& cancelled, std::string* error);

// The size of the image file, or 0 when it cannot be read.
uint64_t imageSize(const std::string& image);

} // namespace writer
