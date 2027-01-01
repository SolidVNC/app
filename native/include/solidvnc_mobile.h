// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
//
// The functions of SolidVNC for the two apps. Swift and the JNI code of
// Android use this C interface. docs/architecture.md tells how it works.
//
// All texts are UTF-8. If a function returns an error, the text is for a
// person, and the caller releases it with sv_free().
#ifndef SOLIDVNC_MOBILE_H
#define SOLIDVNC_MOBILE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** The files of the app. */
typedef struct sv_app sv_app;

/** One connection. */
typedef struct sv_viewer sv_viewer;

/** The settings of a saved computer. Join them with the | operator. */
enum {
    SV_VIEW_ONLY = 1,
    SV_CLIPBOARD = 2,
    SV_SOUND = 4,
    SV_REQUIRE_256_BIT = 8,
    SV_PREVIEW = 16,
    SV_VIDEO = 32,
    SV_DEFAULT_OPTIONS = SV_CLIPBOARD | SV_SOUND | SV_PREVIEW | SV_VIDEO
};

/** A saved computer. */
typedef struct {
    const char* name;
    const char* address;
    const char* group;  ///< It is empty for a computer without a group.
    uint32_t options;
} sv_computer;

/** Release a text. @param text  The text, or null. */
void sv_free(char* text);

/** Get the version of the app. */
const char* sv_version(void);

/** Get the license notices of the parts that other projects made. */
const char* sv_notices(void);

/** Get examples of addresses for a person. */
const char* sv_address_examples(void);

/**
 * Examine an address.
 * @param address  The address.
 * @return Null if it is correct, or an error.
 */
char* sv_check_address(const char* address);

/**
 * Read a link, for example "vnc://office-pc:5901". Any web page can have a
 * link, thus ask the user before you connect.
 * @param link   The link.
 * @param error  Receives an error.
 * @return The address, or null after an error. Release it with sv_free().
 */
char* sv_parse_link(const char* link, char** error);

/**
 * Open the files of the app.
 * @param directory  The directory for the files.
 * @param error      Receives an error.
 * @return The files, or null after an error.
 */
sv_app* sv_app_open(const char* directory, char** error);

/** Close the files. Close all connections before. @param app  The files. */
void sv_app_close(sv_app* app);

/**
 * Find saved computers.
 * @param app   The files.
 * @param text  The words to find. An empty text finds all of them.
 * @return The number of computers for sv_app_computer().
 */
size_t sv_app_find(sv_app* app, const char* text);

/**
 * Get a computer of the last sv_app_find().
 * @param app    The files.
 * @param index  The index.
 * @return The computer. The texts are correct until the next call that changes or finds computers.
 */
sv_computer sv_app_computer(const sv_app* app, size_t index);

/**
 * Find the computer that a person wants, from the text in the search box.
 * @param app   The files.
 * @param text  A name, an address or a search text.
 * @return The name of a saved computer, or the text if it is a different address. It is correct until the next call.
 */
const char* sv_app_target(sv_app* app, const char* text);

/**
 * Add or change a computer.
 * @param app       The files.
 * @param computer  The new values.
 * @param old_name  The name of the computer to replace, or an empty text for a new one.
 * @return Null, or an error.
 */
char* sv_app_put(sv_app* app, const sv_computer* computer, const char* old_name);

/**
 * Delete a computer.
 * @param app   The files.
 * @param name  The name.
 * @return Null, or an error.
 */
char* sv_app_remove(sv_app* app, const char* name);

/**
 * Get one of the last addresses. The newest one has the index 0.
 * @param app    The files.
 * @param index  The index.
 * @return The address until the next call, or null after the last one.
 */
const char* sv_app_recent(sv_app* app, size_t index);

/** Delete the last addresses. @param app  The files. @return Null, or an error. */
char* sv_app_clear_recent(sv_app* app);

/** The size of the small pictures. */
enum { SV_PICTURE_WIDTH = 192, SV_PICTURE_HEIGHT = 108 };

/**
 * Get the small picture of a computer.
 * @param app      The files.
 * @param address  The address of the computer.
 * @param pixels   Receives SV_PICTURE_WIDTH * SV_PICTURE_HEIGHT values 0xFFRRGGBB.
 * @return False if there is no picture.
 */
bool sv_app_picture(const sv_app* app, const char* address, uint32_t* pixels);

/** The functions that a connection calls. */
typedef struct {
    void* context;                ///< The first parameter of the functions.
    void (*wake)(void* context);  ///< Call sv_viewer_next_event() and draw. The call comes from a different thread.
    void (*held)(void* context);  ///< A finger was down for a long time. The telephone can vibrate.
} sv_callbacks;

/**
 * Connect to a computer.
 * @param app        The files.
 * @param target     The name of a saved computer, or an address.
 * @param width      The width of the screen in 1/160 inch.
 * @param height     The height of the screen in 1/160 inch.
 * @param callbacks  The functions of the app. There are no calls after sv_viewer_close().
 * @param error      Receives an error.
 * @return The connection, or null after an error.
 */
sv_viewer* sv_viewer_open(sv_app* app, const char* target, int width, int height, sv_callbacks callbacks,
                          char** error);

/** End a connection. @param viewer  The connection, or null. */
void sv_viewer_close(sv_viewer* viewer);

/** The types of sv_event. */
typedef enum {
    SV_EVENT_NONE,
    SV_EVENT_CONNECTED,
    /**
     * Answer with sv_viewer_answer_trust(). text has the explanation. value
     * is 1 if this can be an attack. sv_viewer_security() has the catchphrase.
     */
    SV_EVENT_TRUST,
    SV_EVENT_CREDENTIALS,  ///< Answer with sv_viewer_sign_in(). value is 1 if the server wants a user name.
    SV_EVENT_QUESTIONS,    ///< Answer with sv_viewer_answer_questions(). text is above the questions.
    SV_EVENT_NAME,         ///< text is the name of the computer.
    SV_EVENT_SIZE,         ///< The remote picture has a new size.
    SV_EVENT_CURSOR,       ///< Call sv_viewer_cursor().
    SV_EVENT_CLIPBOARD,    ///< text is the new text.
    SV_EVENT_RECORDING,    ///< value is 1 while the other computer records. Show this all of the time.
    SV_EVENT_BELL,
    SV_EVENT_ENDED  ///< The last event. text is the reason, or empty if the user ended the connection.
} sv_event_kind;

/** One event. The texts are correct until the next call of sv_viewer_next_event(). */
typedef struct {
    sv_event_kind kind;
    int value;
    const char* text;
    const char* const* questions;  ///< The texts of SV_EVENT_QUESTIONS. Show that they come from the server.
    const bool* secret;            ///< Tells for each question to hide the answer.
    size_t question_count;
} sv_event;

/**
 * Get the next event.
 * @param viewer  The connection.
 * @param event   Receives the event.
 * @return False if there are no more events.
 */
bool sv_viewer_next_event(sv_viewer* viewer, sv_event* event);

/** How a connection is protected. The texts are correct until the next event. */
typedef struct {
    const char* method;       ///< The name of the method. It is empty until the server answers.
    int bits;                 ///< The key size, or 0 without encryption.
    const char* catchphrase;  ///< The words that two persons can compare, or an empty text.
    const char* fingerprint;
} sv_security;

/** Get the protection of a connection. @param viewer  The connection. */
sv_security sv_viewer_security(const sv_viewer* viewer);

/** Answer SV_EVENT_TRUST. @param viewer  The connection. @param accept  True to continue. */
void sv_viewer_answer_trust(sv_viewer* viewer, bool accept);

/**
 * Answer SV_EVENT_CREDENTIALS.
 * @param viewer    The connection.
 * @param user      The user name.
 * @param password  The password, or null to stop.
 */
void sv_viewer_sign_in(sv_viewer* viewer, const char* user, const char* password);

/**
 * Answer SV_EVENT_QUESTIONS.
 * @param viewer   The connection.
 * @param answers  One answer for each question, or null to stop.
 * @param count    The number of answers.
 */
void sv_viewer_answer_questions(sv_viewer* viewer, const char* const* answers, size_t count);

/** Set the view-only mode. @param viewer  The connection. @param on  True to send no input. */
void sv_viewer_set_view_only(sv_viewer* viewer, bool on);

/** Tell if the settings of the computer have an option. @param viewer  The connection. @param option  The option. */
bool sv_viewer_option(const sv_viewer* viewer, uint32_t option);

/** Give text to the remote clipboard. @param viewer  The connection. @param text  The text. */
void sv_viewer_send_clipboard(sv_viewer* viewer, const char* text);

/** A rectangle in pixels. */
typedef struct {
    int x;
    int y;
    int width;
    int height;
} sv_rect;

/**
 * Receives the remote picture.
 * @param context  The value from sv_viewer_draw().
 * @param pixels   The pixels 0x00RRGGBB in rows, without padding.
 * @param width    The width of the picture.
 * @param height   The height of the picture.
 * @param changes  The areas that changed.
 * @param count    The number of areas.
 */
typedef void (*sv_draw)(void* context, const uint32_t* pixels, int width, int height, const sv_rect* changes,
                        size_t count);

/**
 * Get the areas of the picture that changed after the last call. The thread
 * that draws can call this function.
 * @param viewer   The connection.
 * @param all      True to get the full picture, for example for a new texture.
 * @param draw     Receives the picture, if there is a change. The network waits until it returns.
 * @param context  The first parameter of draw.
 */
void sv_viewer_draw(sv_viewer* viewer, bool all, sv_draw draw, void* context);

/** The shape of the mouse pointer. */
typedef struct {
    const uint32_t* pixels;  ///< 0xAARRGGBB values, until the next event.
    int width;               ///< 0 to show no pointer.
    int height;
    int hotspot_x;
    int hotspot_y;
} sv_cursor;

/** Get the mouse pointer. @param viewer  The connection. */
sv_cursor sv_viewer_cursor(const sv_viewer* viewer);

/** Where to draw the remote picture. */
typedef struct {
    float scale;  ///< The size of one remote pixel in the view.
    float x;      ///< The left side of the picture in the view.
    float y;      ///< The top of the picture in the view.
    float pointer_x;  ///< The position of the mouse pointer in the remote picture.
    float pointer_y;
} sv_layout;

/** Get the layout. Each touch can change it. @param viewer  The connection. */
sv_layout sv_viewer_layout(sv_viewer* viewer);

/**
 * Set the size of the view.
 * @param viewer   The connection.
 * @param width    The width in pixels.
 * @param height   The height in pixels.
 * @param covered  The height at the bottom that the on-screen keyboard covers.
 * @param unit     The pixels in 1/160 inch.
 */
void sv_viewer_set_view(sv_viewer* viewer, float width, float height, float covered, float unit);

/** Select what one finger does. @param viewer  The connection. @param on  True to move the pointer as a trackpad. */
void sv_viewer_set_trackpad(sv_viewer* viewer, bool on);

/** The steps of a touch. */
typedef enum { SV_TOUCH_DOWN, SV_TOUCH_MOVE, SV_TOUCH_UP, SV_TOUCH_CANCEL } sv_touch_step;

/**
 * Use a touch.
 * @param viewer  The connection.
 * @param step    The step.
 * @param finger  The number of the finger. SV_TOUCH_CANCEL is for all fingers.
 * @param x       The position in the view.
 * @param y       The position in the view.
 * @param time    The time in milliseconds, from any start.
 * @return The delay in milliseconds until the necessary call of sv_viewer_tick(), or -1.
 */
int sv_viewer_touch(sv_viewer* viewer, sv_touch_step step, int64_t finger, float x, float y, int64_t time);

/** Continue a touch that waits. @param viewer  The connection. @param time  The time. @return Refer to sv_viewer_touch(). */
int sv_viewer_tick(sv_viewer* viewer, int64_t time);

/** The buttons of a real mouse. */
enum { SV_LEFT_BUTTON = 1, SV_MIDDLE_BUTTON = 2, SV_RIGHT_BUTTON = 4 };

/**
 * Use a real mouse.
 * @param viewer   The connection.
 * @param x        The position in the view.
 * @param y        The position in the view.
 * @param buttons  The buttons that are down.
 */
void sv_viewer_mouse(sv_viewer* viewer, float x, float y, uint8_t buttons);

/**
 * Turn the mouse wheel.
 * @param viewer  The connection.
 * @param dx      The movement of the contents to the right, in pixels of the view.
 * @param dy      The movement of the contents down.
 */
void sv_viewer_scroll(sv_viewer* viewer, float dx, float dy);

/** Type text. @param viewer  The connection. @param text  The text. */
void sv_viewer_type(sv_viewer* viewer, const char* text);

/** Replace the word that an input method still changes. @param viewer  The connection. @param text  The full word. */
void sv_viewer_compose(sv_viewer* viewer, const char* text);

/** Keep the last word of sv_viewer_compose(). @param viewer  The connection. */
void sv_viewer_end_composition(sv_viewer* viewer);

/** Push and release keys. @param viewer  The connection. @param keys  The names, for example "ctrl+alt+del". */
void sv_viewer_press(sv_viewer* viewer, const char* keys);

/** The buttons on the screen that change other keys. */
typedef enum { SV_SHIFT, SV_CONTROL, SV_ALT, SV_SUPER } sv_modifier;

/**
 * Go to the next condition of a modifier button.
 * @param viewer    The connection.
 * @param modifier  The modifier.
 */
void sv_viewer_toggle(sv_viewer* viewer, sv_modifier modifier);

/**
 * Get the condition of a modifier button. Each key can change it.
 * @param viewer    The connection.
 * @param modifier  The modifier.
 * @return 0 for off, 1 for the next key only, and 2 for all keys.
 */
int sv_viewer_modifier(sv_viewer* viewer, sv_modifier modifier);

/**
 * Use a key of a real keyboard.
 * @param viewer  The connection.
 * @param key     The number of the key.
 * @param name    The name, for example "esc", or the character. It is not used when the key goes up.
 * @param down    True if the key goes down.
 * @return False if the name is not known.
 */
bool sv_viewer_key(sv_viewer* viewer, int key, const char* name, bool down);

/** Release all keys. Use this function when the app loses the keyboard. @param viewer  The connection. */
void sv_viewer_release_keys(sv_viewer* viewer);

#ifdef __cplusplus
}
#endif

#endif
