// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
//
// The remote computer for the tests of the two apps. It writes its input to
// the standard output. The password is "secret". The key "é" starts a video.
//
// Parameters: PICTURE.ppm PORT
#include <atomic>
#include <cstdio>
#include <exception>
#include <fstream>
#include <stdexcept>
#include <string>
#include <thread>

#include "test_desktop.h"

using namespace solidvnc;

namespace {

/**
 * Read a binary PPM picture.
 * @param path  The path of the file.
 */
Framebuffer readPicture(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    std::string magic;
    Size size;
    int max = 0;
    file >> magic >> size.width >> size.height >> max;
    file.get();
    if (!file || magic != "P6" || max != 255) throw std::runtime_error("Cannot read the picture " + path + ".");
    Framebuffer picture;
    picture.resize(size);
    for (int y = 0; y < size.height; ++y) {
        for (int x = 0; x < size.width; ++x) {
            unsigned char rgb[3]{};
            file.read(reinterpret_cast<char*>(rgb), 3);
            picture.row(y)[x] = Pixel{rgb[0]} << 16 | Pixel{rgb[1]} << 8 | rgb[2];
        }
    }
    return picture;
}

}  // namespace

/**
 * Start the server. It operates until its standard input ends.
 * @param count   The number of arguments.
 * @param values  The arguments.
 */
int main(int count, char** values) {
    if (count != 3) {
        std::fputs("usage: test_server PICTURE.ppm PORT\n", stderr);
        return 2;
    }
    try {
        const auto print = [](const std::string& line) {
            std::puts(line.c_str());
            std::fflush(stdout);
        };
        test::TestDesktop desktop(readPicture(values[1]), static_cast<std::uint16_t>(std::stoi(values[2])), false,
                                        print);
        print("catchphrase " + desktop.catchphrase());
        std::atomic<bool> ended = false;
        std::thread video([&] {
            while (!ended && !desktop.waitFor("key e9 up")) {}
            if (!ended) desktop.playVideo(90);
        });
        while (std::getchar() != EOF) {}
        ended = true;
        video.join();
        return 0;
    } catch (const std::exception& error) {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
}
