// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#pragma once

#include <filesystem>
#include <random>
#include <string>

namespace solidvnc::test {

/** A directory that the destructor deletes. */
class TemporaryDirectory {
public:
    TemporaryDirectory()
        : path_(std::filesystem::temp_directory_path() / ("solidvnc-" + std::to_string(std::random_device{}()))) {}
    ~TemporaryDirectory() {
        std::error_code ignored;
        std::filesystem::remove_all(path_, ignored);
    }
    TemporaryDirectory(const TemporaryDirectory&) = delete;
    TemporaryDirectory& operator=(const TemporaryDirectory&) = delete;

    /** Get the path. */
    std::string path() const { return path_.string(); }

private:
    std::filesystem::path path_;
};

}  // namespace solidvnc::test
