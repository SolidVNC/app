// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include "app_data.h"

#include <utility>

#include "solidvnc/base/files.h"

namespace solidvnc::mobile {

AppData::AppData(const std::string& directory)
    : computers_(joinPath(directory, "computers.txt")), pictures_(joinPath(directory, "thumbnails")),
      settings_(directory), trustPath_(joinPath(directory, "known-servers.txt")) {
    makeDirectory(directory);
    computers_.reload();
}

std::string AppData::target(std::string_view text) const {
    const viewer::SavedConnection* const computer = computers_.guess(text);
    return computer == nullptr ? std::string(text) : computer->name;
}

void AppData::put(viewer::SavedConnection computer, std::string_view oldName) {
    const viewer::SavedConnection* const old = computers_.find(oldName);
    // The picture belongs to the address, thus a new address makes it incorrect.
    const std::string oldAddress = old == nullptr ? "" : old->address;
    const viewer::SavedConnection& saved = computers_.put(std::move(computer), oldName);
    if (!oldAddress.empty() && (oldAddress != saved.address || !saved.options.preview)) pictures_.remove(oldAddress);
}

void AppData::remove(std::string_view name) {
    const viewer::SavedConnection* const computer = computers_.find(name);
    if (computer == nullptr) return;
    pictures_.remove(computer->address);
    computers_.remove(std::string(name));
}

viewer::SavedConnection AppData::connection(std::string_view target) const {
    if (const viewer::SavedConnection* const saved = computers_.find(target)) return *saved;
    return {std::string(target), settings_.defaults()};
}

std::vector<std::string> AppData::recent() const {
    std::vector<std::string> result;
    for (const std::string& item : settings_.recent()) {
        if (computers_.find(item) == nullptr) result.push_back(item);
    }
    return result;
}

void AppData::savePicture(const viewer::SavedConnection& target, const Framebuffer& picture) const {
    if (target.options.preview && picture.size().area() > 0 && computers_.find(target.label()) != nullptr) {
        pictures_.save(target.address, picture);
    }
}

}  // namespace solidvnc::mobile
