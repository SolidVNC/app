// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include "viewer.h"

#include <algorithm>
#include <exception>
#include <iterator>
#include <stdexcept>
#include <utility>

#include "viewer/server_address.h"

namespace solidvnc::mobile {
namespace {

/** The telephones have no Kerberos tickets, and the apps do not open account services yet. */
class NoSingleSignOn final : public viewer::SingleSignOn {
public:
    std::shared_ptr<TokenExchange> kerberosTokens(const std::string&, const SignInBinding&) override { return nullptr; }
    sso::HttpClient* http() override { return nullptr; }
};

/**
 * Get the settings of a computer without the functions that the apps do not have yet.
 * @param target  The computer.
 * @throws std::invalid_argument  Refer to checkAddress().
 */
viewer::SavedConnection supported(viewer::SavedConnection target) {
    checkAddress(target.address);
    target.options.chat = false;
    target.options.files = false;
    target.options.printing = false;
    target.options.singleSignOn = false;
    return target;
}

/**
 * Get a screen size for the servers that make a new screen for each user.
 * @param screen  The size of the screen of the telephone.
 * @return A wide size that is large enough for a desktop.
 */
Size desktopSize(Size screen) {
    constexpr Size kSmallest = viewer::ViewerConnection::kUsualScreen;
    return {std::max({screen.width, screen.height, kSmallest.width}),
            std::max(std::min(screen.width, screen.height), kSmallest.height)};
}

/** Make an arrow for the time before the server sends its own mouse pointer. */
CursorImage arrow() {
    constexpr int kWidth = 12;
    constexpr const char* kRows[] = {"#", "##", "#.#", "#..#", "#...#", "#....#", "#.....#", "#......#", "#.......#",
                                     "#........#", "#.....#####", "#..#..#", "#.# #..#", "##  #..#", "#    #..#",
                                     "     #..#", "      ##"};
    CursorImage image{{kWidth, static_cast<int>(std::size(kRows))}, {0, 0}, {}};
    image.pixels.resize(image.size.area());
    auto row = image.pixels.begin();
    for (const std::string_view text : kRows) {
        std::ranges::transform(text, row, [](char c) { return c == '#' ? 0xFF000000 : c == '.' ? 0xFFFFFFFF : 0; });
        row += kWidth;
    }
    return image;
}

}  // namespace

void checkAddress(std::string_view address) {
    if (viewer::parseServerAddress(address).protocol == viewer::Protocol::Code) {
        throw std::invalid_argument("This version of the app cannot connect with a code. Type the address of the computer.");
    }
}

Viewer::Viewer(AppData& data, std::string_view target, Size screen, Callbacks callbacks)
    : data_(data), target_(supported(data.connection(target))), callbacks_(std::move(callbacks)), cursor_(arrow()),
      touch_(viewport_, *this), keys_([this](std::uint32_t symbol, bool down) { connection_.sendKey(symbol, down); }),
      connection_(target_, data.trust(),
                  [this] {
                      // The network can be much faster than the screen. One call is sufficient for all changes.
                      if (!awake_.exchange(true)) callbacks_.wake();
                  },
                  desktopSize(screen), {.signOn = std::make_shared<NoSingleSignOn>()}) {}

Viewer::~Viewer() {
    if (!connected_) return;
    try {
        picture().read([this](const Framebuffer& picture) { data_.savePicture(target_, picture); });
    } catch (const std::exception&) {
        // A full disk must not prevent the end of the connection.
    }
}

std::vector<viewer::Event> Viewer::takeEvents() {
    namespace event = viewer::event;
    awake_ = false;
    std::vector<viewer::Event> events = connection_.takeEvents();
    std::erase_if(events, [this](viewer::Event& item) {
        if (auto* const security = std::get_if<event::SecurityKnown>(&item)) {
            security_ = std::move(security->security);
            return true;
        }
        if (auto* const identity = std::get_if<event::IdentityKnown>(&item)) {
            identity_ = std::move(identity->identity);
            return true;
        }
        if (auto* const cursor = std::get_if<event::CursorChanged>(&item)) {
            cursor_ = std::move(cursor->cursor);
            return false;  // The app draws it again.
        }
        if (const auto* const size = std::get_if<event::SizeChanged>(&item)) {
            if (size->size != remote_) {
                remote_ = size->size;
                viewport_.setRemote(remote_);
                touch_.center(remote_);
            }
            return false;
        }
        if (std::holds_alternative<event::ClipboardChanged>(item)) return !target_.options.clipboard;
        if (std::holds_alternative<event::Connected>(item)) {
            connected_ = true;
            data_.connected(target_);
        }
        return false;
    });
    return events;
}

void Viewer::sendClipboard(std::string text) {
    if (target_.options.clipboard) connection_.sendClipboard(std::move(text));
}

}  // namespace solidvnc::mobile
