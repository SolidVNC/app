// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include <doctest/doctest.h>

#include <fstream>
#include <stdexcept>

#include "app_data.h"
#include "temporary_directory.h"

using namespace solidvnc;
using mobile::AppData;

TEST_CASE("The app keeps its computers after a new start") {
    const test::TemporaryDirectory directory;
    {
        AppData data(directory.path());
        data.put({"office-pc:1", {}, "Office", "Work"}, "");
        data.put({"10.0.0.5", {}, "", ""}, "");
        CHECK_THROWS_AS(data.put({"x", {}, "office", ""}, ""), std::invalid_argument);
    }
    AppData data(directory.path());
    CHECK(data.find("").size() == 2);
    REQUIRE(data.find("work").size() == 1);
    CHECK(data.find("work").front()->address == "office-pc:1");
    data.put({"office-pc:2", {}, "Desk", "Work"}, "Office");
    CHECK(data.find("office").size() == 1);
    CHECK(data.find("").size() == 2);
    data.remove("Desk");
    CHECK(data.find("").size() == 1);
}

TEST_CASE("The pictures belong to the saved computers") {
    const test::TemporaryDirectory directory;
    AppData data(directory.path());
    Framebuffer picture;
    picture.resize({192, 108});
    picture.fill({0, 0, 192, 108}, 0x123456);
    data.savePicture({"office-pc", {}}, picture);
    CHECK_FALSE(data.picture("office-pc"));

    data.put({"office-pc", {}, "Office", ""}, "");
    data.savePicture(data.connection("Office"), picture);
    REQUIRE(data.picture("office-pc"));
    CHECK(data.picture("office-pc")->row(50)[90] == 0x123456);
    SUBCASE("A new address removes the picture") { data.put({"other-pc", {}, "Office", ""}, "Office"); }
    SUBCASE("The user does not want a picture anymore") {
        viewer::ViewerOptions options;
        options.preview = false;
        data.put({"office-pc", options, "Office", ""}, "Office");
    }
    SUBCASE("The user deletes the computer") { data.remove("Office"); }
    CHECK_FALSE(data.picture("office-pc"));
}

TEST_CASE("The last addresses do not repeat the saved computers") {
    const test::TemporaryDirectory directory;
    AppData data(directory.path());
    data.put({"office-pc", {}, "Office", ""}, "");
    data.connected(data.connection("Office"));
    data.connected(data.connection("10.0.0.5"));
    CHECK(data.recent() == std::vector<std::string>{"10.0.0.5"});
    data.clearRecent();
    CHECK(data.recent().empty());
}

TEST_CASE("A damaged file gives an error") {
    const test::TemporaryDirectory directory;
    { const AppData data(directory.path()); }
    std::ofstream(directory.path() + "/computers.txt") << "???";
    CHECK_THROWS_AS(AppData(directory.path()), std::runtime_error);
}
