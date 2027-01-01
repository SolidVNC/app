// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "viewer/computer_list.h"
#include "viewer/connection_file.h"
#include "viewer/server_trust.h"
#include "viewer/thumbnail.h"

namespace solidvnc::mobile {

/**
 * The files of the app: the saved computers, their pictures, the last
 * addresses and the certificates that the user accepted. The formats are
 * those of the desktop client.
 */
class AppData {
public:
    /**
     * Read the files.
     * @param directory  The UTF-8 path of the directory for the files.
     * @throws std::runtime_error  A file is damaged.
     */
    explicit AppData(const std::string& directory);

    /**
     * Find saved computers.
     * @param text  The words to find. An empty text finds all of them.
     * @return The computers in the sequence of their names. Each change makes the pointers invalid.
     */
    std::vector<const viewer::SavedConnection*> find(std::string_view text) const { return computers_.search(text); }

    /**
     * Find the computer that a person wants, from the text in the search box.
     * @param text  A name, an address or a search text.
     * @return The name of a saved computer, or the text if it is a different address.
     */
    std::string target(std::string_view text) const;

    /**
     * Add or change a computer.
     * @param computer  The computer.
     * @param oldName   The name of the computer to replace, or empty for a new one.
     * @throws std::invalid_argument  A value is not correct. The message is for a person.
     */
    void put(viewer::SavedConnection computer, std::string_view oldName);

    /**
     * Delete a computer and its picture.
     * @param name  The name.
     */
    void remove(std::string_view name);

    /**
     * Get the settings to connect to a computer.
     * @param target  The name of a saved computer, or an address.
     */
    viewer::SavedConnection connection(std::string_view target) const;

    /** Get the last addresses that are not saved computers. The first one is the newest. */
    std::vector<std::string> recent() const;

    /** Delete the last addresses. */
    void clearRecent() { settings_.clearRecent(); }

    /**
     * Remember a successful connection.
     * @param target  The computer.
     */
    void connected(const viewer::SavedConnection& target) { settings_.addRecent(target.label()); }

    /**
     * Keep the last picture of a saved computer, if its settings permit it.
     * @param target   The computer.
     * @param picture  The picture.
     */
    void savePicture(const viewer::SavedConnection& target, const Framebuffer& picture) const;

    /**
     * Get the small picture of a computer.
     * @param address  The address.
     */
    std::optional<Framebuffer> picture(std::string_view address) const { return pictures_.load(address); }

    /** Read the certificates that the user accepted. */
    viewer::ServerTrust trust() const { return viewer::ServerTrust(trustPath_); }

private:
    viewer::ComputerList computers_;
    viewer::ThumbnailStore pictures_;
    viewer::SettingsStore settings_;
    std::string trustPath_;
};

}  // namespace solidvnc::mobile
