// SPDX-FileCopyrightText: 2026 LingmoOS Contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "devicewriter.h"

#include "lingmo/files/volume_manager.h"

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sys/stat.h>
#include <unistd.h>

namespace writer {

namespace {

constexpr size_t kBlockSize = 4 * 1024 * 1024; // 4 MiB per dd block

} // namespace

std::vector<Device> listDevices(Lingmo::Files::VolumeManager& volumes)
{
    std::vector<Device> result;
    // Removable drives and optical media are the only safe targets.
    for (const Lingmo::Files::Volume& volume : volumes.volumes()) {
        if (!volume.removable && !volume.optical)
            continue;
        Device device;
        device.id = volume.drive;
        device.device = volume.device;
        device.name = volume.name;
        device.size = volume.size;
        device.removable = volume.removable || volume.optical;
        result.push_back(std::move(device));
    }
    return result;
}

uint64_t imageSize(const std::string& image)
{
    struct stat st;
    if (::stat(image.c_str(), &st) != 0)
        return 0;
    return uint64_t(st.st_size);
}

bool writeImage(const std::string& image, const std::string& device,
                std::function<void(double)> onProgress, const std::atomic_bool& cancelled, std::string* error)
{
    const uint64_t size = imageSize(image);
    if (size == 0) {
        if (error)
            *error = "cannot read the image";
        return false;
    }

    std::ifstream input(image, std::ios::binary);
    if (!input) {
        if (error)
            *error = "cannot open the image";
        return false;
    }

    // The device is opened through dd, invoked via popen so its progress is
    // not needed; we stream the image into dd's stdin instead, which lets us
    // report progress from our own read loop and cancel cleanly.
    const std::string command = "dd of=" + device + " bs=" + std::to_string(kBlockSize) + " conv=fdatasync status=none";
    std::FILE* pipe = ::popen(command.c_str(), "w");
    if (!pipe) {
        if (error)
            *error = "cannot open the device for writing";
        return false;
    }

    std::vector<char> buffer(kBlockSize);
    uint64_t written = 0;
    while (written < size && !cancelled.load()) {
        const size_t want = size_t(std::min<uint64_t>(kBlockSize, size - written));
        input.read(buffer.data(), std::streamsize(want));
        const size_t got = size_t(input.gcount());
        if (got == 0)
            break;
        if (std::fwrite(buffer.data(), 1, got, pipe) != got) {
            if (error)
                *error = "write failed";
            ::pclose(pipe);
            return false;
        }
        written += got;
        if (onProgress)
            onProgress(double(written) / double(size));
    }

    const int status = ::pclose(pipe);
    if (cancelled.load()) {
        if (error)
            *error = "cancelled";
        return false;
    }
    if (status != 0) {
        if (error)
            *error = "dd reported an error";
        return false;
    }
    return true;
}

bool verifyImage(const std::string& image, const std::string& device,
                 std::function<void(double)> onProgress, const std::atomic_bool& cancelled, std::string* error)
{
    const uint64_t size = imageSize(image);
    if (size == 0) {
        if (error)
            *error = "cannot read the image";
        return false;
    }

    std::ifstream source(image, std::ios::binary);
    if (!source) {
        if (error)
            *error = "cannot open the image";
        return false;
    }
    std::ifstream target(device, std::ios::binary);
    if (!target) {
        if (error)
            *error = "cannot open the device for reading";
        return false;
    }

    std::vector<char> expected(kBlockSize);
    std::vector<char> actual(kBlockSize);
    uint64_t compared = 0;
    while (compared < size) {
        if (cancelled.load()) {
            if (error)
                *error = "cancelled";
            return false;
        }
        const size_t want = size_t(std::min<uint64_t>(kBlockSize, size - compared));
        source.read(expected.data(), std::streamsize(want));
        target.read(actual.data(), std::streamsize(want));
        const size_t fromImage = size_t(source.gcount());
        const size_t fromDevice = size_t(target.gcount());
        if (fromImage != want || fromDevice != want) {
            if (error)
                *error = "verification failed: the device is shorter than the image";
            return false;
        }
        if (std::memcmp(expected.data(), actual.data(), want) != 0) {
            if (error)
                *error = "verification failed: the device does not match the image";
            return false;
        }
        compared += want;
        if (onProgress)
            onProgress(double(compared) / double(size));
    }
    return true;
}

} // namespace writer
