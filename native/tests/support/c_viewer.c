/* SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
 *
 * A viewer in C. It shows that C can read the header file, and it tests the
 * interface with a VNC server of a different project.
 *
 * Parameters: DIRECTORY ADDRESS PASSWORD TEXT
 * It taps, types TEXT and a Return, and writes the name and the size of the screen. */
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "solidvnc_mobile.h"

/* The program asks for the events again and again, thus it ignores the call. */
static void ignore(void* context) { (void)context; }

/* Write the size of the picture when it has the white terminal at the position of the tap. Before that, the server
 * is not ready for input. Refer to sv_draw for the parameters. */
static void show_size(void* context, const uint32_t* pixels, int width, int height, const sv_rect* changes,
                      size_t count) {
    (void)changes, (void)count;
    if (*(int*)context != 0 || width <= 300 || height <= 300) return;
    if ((pixels[300 * width + 300] & 0xF0F0F0) != 0xF0F0F0) return;  /* With 16 bits, white is not exact. */
    printf("size %d %d\n", width, height);
    *(int*)context = 1;
}

/* Write an error, and end the program. */
static int fail(const char* text) {
    fprintf(stderr, "error: %s\n", text);
    return 1;
}

int main(int count, char** values) {
    if (count != 5) return fail("usage: c_viewer DIRECTORY ADDRESS PASSWORD TEXT");
    char* error = NULL;
    sv_app* app = sv_app_open(values[1], &error);
    if (app == NULL) return fail(error);
    sv_callbacks callbacks = {NULL, ignore, ignore};
    sv_viewer* viewer = sv_viewer_open(app, values[2], 800, 400, callbacks, &error);
    if (viewer == NULL) return fail(error);

    int drawn = 0, typed = 0;
    for (int step = 0; step < 300; ++step) {
        sv_event event;
        while (sv_viewer_next_event(viewer, &event)) {
            if (event.kind == SV_EVENT_TRUST) sv_viewer_answer_trust(viewer, true);
            if (event.kind == SV_EVENT_CREDENTIALS) sv_viewer_sign_in(viewer, "sydney", values[3]);
            if (event.kind == SV_EVENT_NAME) printf("name %s\n", event.text);
            if (event.kind == SV_EVENT_ENDED) return fail(event.text);
        }
        sv_viewer_draw(viewer, false, show_size, &drawn);
        if (drawn && !typed) {
            /* Without a window manager, the window below the pointer gets the keys. */
            sv_viewer_set_view(viewer, 1000, 700, 0, 1);
            sv_viewer_touch(viewer, SV_TOUCH_DOWN, 1, 300, 300, 0);
            sv_viewer_touch(viewer, SV_TOUCH_UP, 1, 300, 300, 50);
            sv_viewer_type(viewer, values[4]);
            sv_viewer_press(viewer, "enter");
            typed = step;
        }
        if (typed && step > typed + 20) break;
        usleep(50000);
    }
    sv_viewer_close(viewer);
    sv_app_close(app);
    return typed ? 0 : fail("There was no picture.");
}
