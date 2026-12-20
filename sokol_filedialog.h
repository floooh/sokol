#if defined(SOKOL_IMPL) && !defined(SOKOL_FILEDIALOG_IMPL)
#define SOKOL_FILEDIALOG_IMPL
#endif
#ifndef SOKOL_FILEDIALOG_INCLUDED
/*
    sokol_filedialog.h -- native cross-platform file dialog with integrated load/save

    Project URL: https://github.com/floooh/sokol

    Do this:
        #define SOKOL_IMPL or
        #define SOKOL_FILEDIALOG_IMPL
    before you include this file in *one* C or C++ file to create the
    implementation.

    Optionally provide the following defines with your own implementations:

    SOKOL_ASSERT(c)             - your own assert macro (default: assert(c))
    SOKOL_UNREACHABLE()         - a guard macro for unreachable code (default: assert(false))
    SOKOL_FILEDIALOG_API_DECL   - public function declaration prefix (default: extern)
    SOKOL_API_DECL              - same as SOKOL_FILEDIALOG_API_DECL
    SOKOL_API_IMPL              - public function implementation prefix (default: -)

    If sokol_filedialog.h is compiled as a DLL, define the following before
    including the declaration or implementation:

    SOKOL_DLL

    On Windows, SOKOL_DLL will define SOKOL_FILEDIALOG_API_DECL as __declspec(dllexport)
    or __declspec(dllimport) as needed.

    On macOS, the implementation must be compiled as Objective-C.

    EXAMPLE:
    ========
    See https://floooh.github.io/sokol-html5/player.html?name=filedialog
    for example usage.

    DESIGN COMPROMISES:
    ===================
    The library has some design compromises in order to support the web platform
    and to keep the code and usage simple:

    - the actual load and save operations are integrated with the file selection
      (unlike typical file picker libraries which only provide a file system
      path), this design decision was dictated by web browser limitations
    - the library makes a heap snapshot of the loaded and saved data and
      doesn't support streaming load and save operations, this means it shouldn't
      be used with large files
    - the max file size is restricted by `size_t` (e.g. on 32-bit platforms
      and regular WASM, the max file size is restricted to 4 GB)
    - on the web, the full feature set is only supported on Chromium based
      browsers, Firefox and Safari have 'best effort' fallback paths though
      (for details see the doc section 'PLATFORM IMPLEMENTATION DETAILS')


    STARTUP, DOWORK AND SHUTDOWN
    ============================
    First call `sfdlg_setup()`:

        sfdlg_setup(&(sfdlg_desc_t){
            .logger.func = slog_func,
        });

    You should at least provide a logging function, otherwise sokol_filedialog.h
    will be completely silent on errors (usually you'd just plug in the
    slog_func provided by sokol_log.h). Additionally you can provide your
    own memory allocator:

        sfdlg_setup(&(sfdlg_desc_t){
            .logger.func = slog_func,
            .allocator = {
                .alloc_fn = my_alloc,
                .free_fn = my_free,
                .user_data = my_user_data,
            },
        });

    Next add a call to `sfdlg_dowork()` in your frame callback (or otherwise
    call that function frequently):

        static void frame(void) {
            sfdlg_dowork();
            // ...
        }

    The `sfdlg_dowork()` function is needed because the load and save functions
    are asynchronous and return immediately. Your application keeps rendering
    while the file dialog is open, completion is signalled via callbacks.

    The function `sfdlg_busy()` can be called to check if a load or save operation
    is currently in flight (e.g. its associated completion callback hasn't been
    called yet), only one operation can be in flight at a time.

    To tear down sokol_filedialog.h, call:

        sfdlg_shutdown();

    If a file dialog is still open when the shutdown function is called
    it will be 'cancelled'.


    LOADING A FILE INTO MEMORY
    ==========================
    A typical `sfdlg_load()` call might look like this:

        bool res = sfdlg_load(&(sfdlg_load_desc_t){
            .title = "Load File",
            .parent_window = sapp_get_platform_window(),
            .max_size = max_accepted_file_size,
            .callback = load_callback,
        });
        // a false result means some other operation is still in flight
        if (!res) {
            log("sokol_filedialog.h is busy");
        }

    The `.parent_window` handle is optional. When provided, some platforms
    open the file dialog as a modal popup which prevents any input to the
    application window. If you don't use sokol_app.h, the parent window handle
    is:
        - on Windows: a HWND
        - on macOS: an NSWindow* bridge-casted to a void pointer via
          (__bridge const void*)
        - on Linux: an X11 Window handle

    The `.max_size` sets an artificial file size limit so that the user
    can't accidentally load a file that's larger than your application
    is ready to handle (the default is 64 MBytes). Trying to load a bigger
    file will fail with `SFDLG_ERROR_FILE_TOO_BIG`.

    Additionally you can provide the following load parameters:

        - `.default_folder`: when provided, the file dialog starts in this
          filesystem folder
        - `.user_data`: an optional user_data pointer which will be passed into
          the callback
        - `.quick_slot`: a save-slot number between 0 and `SFDLG_NUM_QUICKSLOTS`,
          See the doc section 'ABOUT QUICK SAVE' for details.

    The completion `.callback` function is called on success or failure, a typical
    load callback looks like this:

        static void load_callback(const sfdlg_load_response_t* response) {
            if (response->success) {
                // loading was successful, the loaded data is available
                // via a ptr/size pair in .data and only valid during
                // the callback
                const void* ptr = response->data.ptr;
                const size_t num_bytes = response->data.size;
                // ...
            } else if (response->cancelled) {
                // the user has cancelled the file dialog
                log("load operation was cancelled");
            } else if (response->failed) {
                // some other failure, the .error_code item has more details
                log("load operation failed with %s", err_to_str(response->error_code));
            }
        }

    The sfdlg_load_response_t struct also contains the following items:

        - `.path`: the selected filesystem path, the pointer is valid
          only during the callback and may point to an empty string
        - `.user_data`: the user_data arg passed into `sfdlg_load()`

    NOTE: The loaded data is guaranteed to have a trailing zero sentinel (which is
    *not* included in `.data.size`). This means that if you're loading
    text data, it's safe to treat `.data.ptr` as a C string.

    SAVING A FILE TO DISK
    =====================
    To save a chunk of memory to disk you'd typically call `sfdlg_save()`
    like this:

        bool res = sfdlg_save(&(sfdlg_save_desc_t){
            .title = "Save File",
            .parent_window = sapp_get_platform_window(),
            .default_name = "my_file.txt",
            .data = {
                .ptr = ...,
                .size = ...,
            },
            .callback = save_callback,
        });
        // a false result means that a previous operation hasn't finished
        if (!res) {
            log("sokol_filedialog.h is busy");
        }

    NOTE: saving empty data is allowed by providing `.data.size = 0`, but you
    still need to provide a valid pointer `.data.ptr` in that case!

    The `sfdlg_save()` function will make a heap snapshot of the data you provided,
    that means you can safely change or discard provided data right after `sfdlg_save()`
    returns.

    The save-callback function is optional and only needed if you're interested
    in the completion of the save operation, whether the dialog was cancelled,
    or an error occured:

        static void save_callback(const sfdlg_save_response_t* response) {
            if (response->success) {
                log("File '%s' saved successfully!", response->path);
            } else if (response->cancelled) {
                log("Save dialog was cancelled");
            } else if (response->failed) {
                log("Save operation failed with %s", err_to_str(response->error_code));
            }
        }


    ABOUT QUICK SAVE
    ================
    Quick save means saving a file to an already known path without opening
    the file dialog (e.g. think of "Save As..." vs "Save" menu items). To initiate a
    quick-save, set the `.quick_save` flag to true in the `sfdlg_save()` call:

        sfdlg_save(&(sfdlg_save_desc_t){
            .quick_save = true,
            // ...
        });

    Now if sokol-filedialog already knows the path to save to from a previous
    operation it will save to the known filesystem path without opening
    the save dialog, otherwise it will fall back to a regular 'save as' via
    the file dialog.

    To avoid 'cross-pollution' in applicatons that have multiple 'save contexts'
    (like saving a 3d model vs saving a texture), sokol-filedialog offers up
    to 8 'quick slots' for remembering multiple quick-save file system paths.

    For instance 3D models might be saved through slot 0:

        sfdlg_save(&(sfdlg_save_desc_t){
            .quick_slot = 0,
            // ...
        });

    ...while textures might be saved through slot 1:

        sfdlg_save(&(sfdlg_save_desc_t){
            .quick_slot = 1,
            // ...
        });

    Make sure to set the correct `.quick_slot` value across all
    `sfdlg_save()` and `sfdlg_load()` calls!

    ABOUT MEMORY MANAGEMENT
    =======================
    Currently sokol-filedialog prefers convenience over efficiency:

    When loading a file, the entire file content is loaded into a heap-allocated
    memory buffer before the completion callback is called, and likewise when saving
    a file, a complete snapshot of the data to be saved is stored in a heap-
    allocated memory buffer. The library remains owner of its heap allocations
    (e.g. you never free any data you get from sokol-filedialog).

    This means you shouldn't use sokol-filedialog for loading large files.

    To prevent accidentally loading files larger than your application can handle,
    use the `.max_size` item in the `sfdlg_load()` call. If the file picked by the
    user is bigger than `.max_size`, loading will fail with a
    `SFDLG_ERROR_FILE_TOO_BIG` error.

    PLATFORM IMPLEMENTATION DETAILS
    ===============================
    - all platforms:
        - an actual load- or save-operation starts in the next
          `sfdlg_dowork()` call after the file dialog is closed
        - on native platforms, the actual load and save runs synchronously
          on the main thread (e.g. you might get a short stutter in your
          frame rate)
    - macOS:
        - the sokol_filedialog.h implementation must be compiled with Objective-C
        - uses `NSOpenPanel` and `NSSavePanel`
        - if .parent_window is set, the panels are opened as modal sheets
          (e.g. input to the application window is blocked)
        - macOS remembers the last picked folder across application starts
          (unless the application explicitly sets .default_folder)
    - Windows:
        - uses `IFileOpenDialog` / `IFileSaveDialog` running in a separate thread
          (because those dialogs are blocking)
        - if .parent_window is set, the dialog is modal (input to the application
          window is blocked)
        - Windows automatically remembers the last used folder after restart
          (unless the application explicitly sets .default_folder)
    - Linux/X11:
        - spawns external tools in their own process (kdialog or zenity)
        - kdialog is tried first when the env variable `XDG_CURRENT_DESKTOP` contains
          the string 'KDE', otherwise `zenity` is tried first. If either fails
          to start, the other is tried as fallback. If nothing works, the error
          `SFDLG_ERROR_NOT_SUPPORTED` is reported
    - Web (all browsers):
        - `.path` in the response is only a filename
        - `.title`, `.default_folder` and `.parent_window` are ignored
    - Web/Chromium:
        - uses the Chromium specific `showOpenFilePicker` and `showSaveFilePicker`
          feature, those functions do *not* work in 'cross-origin iframes'. In
          that case the Firefox/Safari fallback paths are used.
        - `sfdlg_load()` and `sfdlg_save()` may be called outside an event handler,
          but still while the page has 'user activation' (e.g. the calls must
          happen 'close' to an input event)
        - when `sfdlg_save()` is called outside the 'user activation window',
          a download will be started instead of showing the file picker
        - quick-save works as expected, but the first quick-save to a specific
          file requires user confirmation
    - Web/Firefox+Safari:
        - loading goes through a hidden `<input type="file">` HTML element,
          and saving goes through a direct download without showing a dialog
          (there's no save picker in Firefox and Safari)
        - `sfdlg_load()` may be called outside an event handler, but still
          while the page has 'user activation'
        - quick-save is ignored
    - iOS/Android: `sfdlg_load()` and `sfdlg_save()` fail with `SFDLG_ERROR_NOT_SUPPORTED`

    LICENSE
    =======
    zlib/libpng license

    Copyright (c) 2026 Andre Weissflog

    This software is provided 'as-is', without any express or implied warranty.
    In no event will the authors be held liable for any damages arising from the
    use of this software.

    Permission is granted to anyone to use this software for any purpose,
    including commercial applications, and to alter it and redistribute it
    freely, subject to the following restrictions:

        1. The origin of this software must not be misrepresented; you must not
        claim that you wrote the original software. If you use this software in a
        product, an acknowledgment in the product documentation would be
        appreciated but is not required.

        2. Altered source versions must be plainly marked as such, and must not
        be misrepresented as being the original software.

        3. This notice may not be removed or altered from any source
        distribution.
*/
#define SOKOL_FILEDIALOG_INCLUDED (1)
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

#if defined(SOKOL_API_DECL) && !defined(SOKOL_FILEDIALOG_API_DECL)
#define SOKOL_FILEDIALOG_API_DECL SOKOL_API_DECL
#endif
#ifndef SOKOL_FILEDIALOG_API_DECL
#if defined(_WIN32) && defined(SOKOL_DLL) && defined(SOKOL_FILEDIALOG_IMPL)
#define SOKOL_FILEDIALOG_API_DECL __declspec(dllexport)
#elif defined(_WIN32) && defined(SOKOL_DLL)
#define SOKOL_FILEDIALOG_API_DECL __declspec(dllimport)
#else
#define SOKOL_FILEDIALOG_API_DECL extern
#endif
#endif

#ifdef __cplusplus
extern "C" {
#endif

// public constants
enum {
    SFDLG_MAX_PATH_LENGTH = 4096,
    SFDLG_NUM_QUICKSLOTS = 8,
};

/*
    sfdlg_range

    Pointer/size-pair for passing memory regions in and out of sokol-filedialog.
*/
typedef struct sfdlg_range_t {
    const void* ptr;
    size_t size;
} sfdlg_range_t;

// NOTE: disabling these warnings for every includer isn't great, but the warnings are also quite pointless
#if defined(_MSC_VER)
#pragma warning(disable:4221)   // /W4 only: nonstandard extension used: 'x': cannot be initialized using address of automatic variable 'y'
#pragma warning(disable:4204)   // VS2015: nonstandard extension used: non-constant aggregate initializer
#endif
#if defined(__cplusplus)
#define SFDLG_RANGE(x) sfdlg_range_t{ &x, sizeof(x) }
#define SFDLG_RANGE_REF(x) sfdlg_range_t{ &x, sizeof(x) }
#else
#define SFDLG_RANGE(x) (sfdlg_range_t){ &x, sizeof(x) }
#define SFDLG_RANGE_REF(x) &(sfdlg_range_t){ &x, sizeof(x) }
#endif

/*
    sfdlg_error_t

    Used in sfdlg_load_response_t and sfdlg_save_response_t.
*/
typedef enum sfdlg_error_t {
    SFDLG_ERROR_NONE = 0,
    SFDLG_ERROR_CANCELLED,                  // the user cancelled the dialog (or during sfdlg_shutdown() while dialog is open)
    SFDLG_ERROR_NOT_SUPPORTED,              // no file dialog supported on this platform
    SFDLG_ERROR_NO_USER_ACTIVATION,         // web load: not called from or "near" an input event
    SFDLG_ERROR_DIALOG_FAILED,              // the dialog could not be shown (see log)
    SFDLG_ERROR_PATH_TOO_LONG,              // see SFDLG_MAX_PATH_LENGTH
    SFDLG_ERROR_FILE_NOT_FOUND,             // load: the selected file doesn't exist
    SFDLG_ERROR_READ_FAILED,                // load: no access, not a regular file (FIFO, device), read error
    SFDLG_ERROR_WRITE_FAILED,               // save: can't create or write the file, not a regular file
    SFDLG_ERROR_FILE_TOO_BIG,               // load: file size exceeds sfdlg_load_desc_t.max_size
    _SFDLG_ERROR_FORCE_U32 = 0x7FFFFFFF
} sfdlg_error_t;

/*
    sfdlg_load_response_t

    Passed to the completion callback of sfdlg_load(). When `.success` is true,
    `.data.ptr` points to the loaded data of size `.data.size`. Note that the
    data is only valid inside the completion callback, so either process the
    data immediately or make a copy for later.

    The .path pointer is never null, but may point to an empty string in some
    error situations.
    On native platforms, .path is an absolute path, while on the web
    it's only the filename.
*/
typedef struct sfdlg_load_response_t {
    bool success;               // the data is loaded
    bool failed;                // .error_code != SFDLG_ERROR_NONE
    bool cancelled;             // dialog cancelled or sfdlg_shutdown() (always set together with .failed)
    sfdlg_error_t error_code;   // detailed error code when .failed is true
    const char* path;           // UTF-8 path (web: file name), only valid inside the callback
    sfdlg_range_t data;         // the loaded data, only valid until callback returns
    void* user_data;            // optional user data
} sfdlg_load_response_t;

/*
    sfdlg_load_desc_t

    Passed as argument to sfdlg_load().
*/
typedef struct sfdlg_load_desc_t {
    uint32_t quick_slot;        // quick slot index where the picked path will be stored
    size_t max_size;            // max accepted file size (otherwise SFDLG_ERROR_FILE_TOO_BIG), default: 64 MB
    const char* title;          // optional
    const char* default_folder; // optional, absolute or relative to the current directory (ignored on the web)
    const void* parent_window;  // optional: NSWindow*, HWND or X11 Window (e.g. use sapp_get_platform_window())
    void (*callback)(const sfdlg_load_response_t* response);    // required
    void* user_data;            // optional
} sfdlg_load_desc_t;

/*
    sfdlg_save_response_t

    Passed to the completion callback of sfdlg_save() to indicate success or failure.

    The .path pointer is never null, but may point to an empty string in some
    error situations.
    On native platforms, .path is an absolute path, while on the web
    it's only the filename.
*/
typedef struct sfdlg_save_response_t {
    bool success;               // the data was successfully written
    bool failed;                // .error_code != SFDLG_ERROR_NONE (also when cancelled)
    bool cancelled;             // dialog cancelled or sfdlg_shutdown() (always set together with .failed)
    sfdlg_error_t error_code;   // detailed error code when .failed is true
    const char* path;           // UTF-8 path (web: file name), only valid inside the callback
    void* user_data;            // optional user data
} sfdlg_save_response_t;

/*
    sfdlg_save_desc_t

    Passed as argument to sfdlg_save().
*/
typedef struct sfdlg_save_desc_t {
    uint32_t quick_slot;        // slot to use for quick-save path
    bool quick_save;            // when true, skip save-dialog if quick-slot has a path
    const char* title;          // optional
    const char* default_folder; // optional, absolute or relative to the current directory (ignored on the web)
    const char* default_name;   // optional (web: the suggested or download name, default 'untitled')
    const void* parent_window;  // optional: NSWindow*, HWND or X11 Window (e.g. use sapp_get_platform_window())
    sfdlg_range_t data;         // data to save, will be copied in sfdlg_save call
    void (*callback)(const sfdlg_save_response_t* response);    // optional
    void* user_data;            // optional user data
} sfdlg_save_desc_t;

/*
    sfdlg_log_item_t

    Log items are defined in an X-Macro and expanded to an enum
    sfdlg_log_item, and in debug mode only to corresponding strings.

    Used as parameter in the logging callback
*/
#define _SFDLG_LOG_ITEMS \
    _SFDLG_LOGITEM_XMACRO(OK, "Ok") \
    _SFDLG_LOGITEM_XMACRO(MALLOC_FAILED, "memory allocation failed") \
    _SFDLG_LOGITEM_XMACRO(BUSY, "sfdlg_load()/sfdlg_save(): another operation is in progress") \
    _SFDLG_LOGITEM_XMACRO(PATH_TOO_LONG, "path is too long (see SFDLG_MAX_PATH_LENGTH)") \
    _SFDLG_LOGITEM_XMACRO(NOT_SUPPORTED, "file dialogs are not supported on this platform") \
    _SFDLG_LOGITEM_XMACRO(WEB_NO_USER_ACTIVATION, "sfdlg_load() must be called from (or shortly after) an input event on the web") \
    _SFDLG_LOGITEM_XMACRO(WIN32_TITLE_TOO_LONG, "dialog title too long (max 255 UTF-16 code units)") \
    _SFDLG_LOGITEM_XMACRO(WIN32_CREATE_THREAD_FAILED, "CreateThread() for the dialog thread failed") \
    _SFDLG_LOGITEM_XMACRO(WIN32_SHUTDOWN_TIMEOUT, "dialog thread did not end in sfdlg_shutdown()") \
    _SFDLG_LOGITEM_XMACRO(LINUX_ARGS_TOO_LONG, "zenity/kdialog command line too long (title or default path)") \
    _SFDLG_LOGITEM_XMACRO(LINUX_NO_DIALOG_TOOL, "neither zenity nor kdialog could be started") \
    _SFDLG_LOGITEM_XMACRO(INVALID_QUICK_SLOT, ".quick_slot is out of range (SFDLG_NUM_QUICKSLOTS)") \

#define _SFDLG_LOGITEM_XMACRO(item,msg) SFDLG_LOGITEM_##item,
typedef enum sfdlg_log_item_t {
    _SFDLG_LOG_ITEMS
} sfdlg_log_item_t;
#undef _SFDLG_LOGITEM_XMACRO

/*
    sfdlg_logger_t

    Used in sfdlg_desc_t to provide a custom logging and error reporting
    callback to sokol-filedialog.
*/
typedef struct sfdlg_logger_t {
    void (*func)(
        const char* tag,                // always "sfdlg"
        uint32_t log_level,             // 0=panic, 1=error, 2=warning, 3=info
        uint32_t log_item_id,           // SFDLG_LOGITEM_*
        const char* message_or_null,    // a message string, may be nullptr in release mode
        uint32_t line_nr,               // line number in sokol_filedialog.h
        const char* filename_or_null,   // source filename, may be nullptr in release mode
        void* user_data);
    void* user_data;
} sfdlg_logger_t;

/*
    sfdlg_allocator_t

    Optional user-provided memory allocator.
*/
typedef struct sfdlg_allocator_t {
    void* (*alloc_fn)(size_t size, void* user_data);
    void (*free_fn)(void* ptr, void* user_data);
    void* user_data;
} sfdlg_allocator_t;

/*
    sfdlg_desc_t

    Passed as argument to sfdlg_setup. Both the allocator and logger
    are optional, but be aware that sokol-filedialog will be silent
    when no logger is set.
*/
typedef struct sfdlg_desc_t {
    sfdlg_allocator_t allocator;
    sfdlg_logger_t logger;
} sfdlg_desc_t;

// setup sokol-filedialog
SOKOL_FILEDIALOG_API_DECL void sfdlg_setup(const sfdlg_desc_t* desc);
// shutdown sokol-filedialog, closes open dialog (may call associated callback)
SOKOL_FILEDIALOG_API_DECL void sfdlg_shutdown(void);
// true between setup and shutdown
SOKOL_FILEDIALOG_API_DECL bool sfdlg_isvalid(void);
// must be called frequently (for instance once per frame, callbacks will be called from here)
SOKOL_FILEDIALOG_API_DECL void sfdlg_dowork(void);
// open file dialog in load mode, and load file, returns false if an operation is in progress
SOKOL_FILEDIALOG_API_DECL bool sfdlg_load(const sfdlg_load_desc_t* desc);
// open file dialog in save mode, and save to file, returns false if an operation is in progress
SOKOL_FILEDIALOG_API_DECL bool sfdlg_save(const sfdlg_save_desc_t* desc);
// return true while an operation is in progress
SOKOL_FILEDIALOG_API_DECL bool sfdlg_busy(void);

#ifdef __cplusplus
} // extern "C"

// reference based C++ overloads
inline void sfdlg_setup(const sfdlg_desc_t& desc) { return sfdlg_setup(&desc); }
inline bool sfdlg_load(const sfdlg_load_desc_t& desc) { return sfdlg_load(&desc); }
inline bool sfdlg_save(const sfdlg_save_desc_t& desc) { return sfdlg_save(&desc); }

#endif // __cplusplus
#endif // SOKOL_FILEDIALOG_INCLUDED

//==============================================================================
//>>implementation
#ifdef SOKOL_FILEDIALOG_IMPL
#define SOKOL_FILEDIALOG_IMPL_INCLUDED (1)

#if defined(_MSC_VER)
#pragma warning(push)
#pragma warning(disable:4505)   // unreferenced local function has been removed
#endif

#include <stdlib.h>
#include <string.h>

#define _SFDLG_MAX_TITLE_LENGTH (256)
#define _SFDLG_INIT_TAG (0xABCD5678)
#define _SFDLG_IO_CHUNK_SIZE (0x40000000)  // 1 GB
#define _SFDLG_DEFAULT_MAX_SIZE (64 * 1024 * 1024)   // 64 MB

#ifndef SOKOL_API_IMPL
    #define SOKOL_API_IMPL
#endif
#ifndef SOKOL_DEBUG
    #ifndef NDEBUG
        #define SOKOL_DEBUG
    #endif
#endif
#ifndef SOKOL_ASSERT
    #include <assert.h>
    #define SOKOL_ASSERT(c) assert(c)
#endif

#ifndef _SOKOL_PRIVATE
    #if defined(__GNUC__) || defined(__clang__)
        #define _SOKOL_PRIVATE __attribute__((unused)) static
    #else
        #define _SOKOL_PRIVATE static
    #endif
#endif

#ifndef _SOKOL_UNUSED
    #define _SOKOL_UNUSED(x) (void)(x)
#endif

#if defined(__EMSCRIPTEN__)
    #define _SFDLG_EMSCRIPTEN (1)
#elif defined(_WIN32)
    #define _SFDLG_WINDOWS (1)
#elif defined(__APPLE__)
    #include <TargetConditionals.h>
    #if defined(TARGET_OS_OSX) && TARGET_OS_OSX
        #define _SFDLG_MACOS (1)
        #define _SFDLG_POSIX (1)
    #else
        #define _SFDLG_DUMMY (1)
    #endif
#elif defined(__linux__) && !defined(__ANDROID__)
    #define _SFDLG_LINUX (1)
    #define _SFDLG_POSIX (1)
#else
    #define _SFDLG_DUMMY (1)
#endif

#if defined(_SFDLG_EMSCRIPTEN)
    #include <emscripten/emscripten.h>
#endif
#if defined(_SFDLG_WINDOWS)
    #ifndef WIN32_LEAN_AND_MEAN
    #define WIN32_LEAN_AND_MEAN
    #endif
    #ifndef NOMINMAX
    #define NOMINMAX
    #endif
    #include <windows.h>
    #include <objbase.h>
    #include <shobjidl.h>
    #if defined(_MSC_VER)
    #pragma comment(lib, "ole32")
    #pragma comment(lib, "shell32")
    #pragma comment(lib, "user32")
    #endif
#endif
#if defined(_SFDLG_POSIX)
    #include <sys/types.h>
    #include <sys/stat.h>
    #include <fcntl.h>
    #include <unistd.h>
    #include <errno.h>
#endif
#if defined(_SFDLG_MACOS)
    #if !defined(__OBJC__)
    #error "The sokol_filedialog.h implementation must be compiled as Objective-C on macOS"
    #endif
    #import <Cocoa/Cocoa.h>
#endif
#if defined(_SFDLG_LINUX)
    #include <time.h>
    #include <spawn.h>
    #include <signal.h>
    #include <sys/wait.h>
    extern char** environ;  // needed for posix_spawnp()
#endif

#if defined(_SFDLG_MACOS)
    // this is ARC compatible
    #if defined(__cplusplus)
        #define _SFDLG_CLEAR_ARC_STRUCT(type, item) { item = type(); }
    #else
        #define _SFDLG_CLEAR_ARC_STRUCT(type, item) { item = (type) { 0 }; }
    #endif
    #if __has_feature(objc_arc)
        #define _SFDLG_OBJC_RELEASE(obj) { obj = nil; }
        #define _SFDLG_OBJC_RETAIN(obj) (obj)
    #else
        #define _SFDLG_OBJC_RELEASE(obj) { [obj release]; obj = nil; }
        #define _SFDLG_OBJC_RETAIN(obj) [obj retain]
    #endif
#else
    #define _SFDLG_CLEAR_ARC_STRUCT(type, item) { _sfdlg_clear(&item, sizeof(item)); }
#endif

#define _sfdlg_def(val, def) (((val) == 0) ? (def) : (val))

// >>structs
#if defined(_SFDLG_MACOS)
typedef struct {
    NSSavePanel* panel;
} _sfdlg_macos_t;
#endif

#if defined(_SFDLG_WINDOWS)
typedef struct {
    struct {
        HANDLE handle;
        bool save;
        HWND parent_window;
        wchar_t title[_SFDLG_MAX_TITLE_LENGTH];
        wchar_t default_folder[SFDLG_MAX_PATH_LENGTH];
        wchar_t default_name[SFDLG_MAX_PATH_LENGTH];
    } thread;
    sfdlg_error_t error;
    wchar_t result[SFDLG_MAX_PATH_LENGTH];
    // main thread scratch buffer for file io
    wchar_t io_path[SFDLG_MAX_PATH_LENGTH];
} _sfdlg_win32_t;
#endif

#if defined(_SFDLG_LINUX)
#define _SFDLG_LINUX_MAX_ARGS (32)
typedef struct {
    bool active;    // dialog process is running
    pid_t pid;
    int fd;         // dialog process stdout pipe handle
    char args[3 * SFDLG_MAX_PATH_LENGTH];
    const char* argv[_SFDLG_LINUX_MAX_ARGS + 1];
} _sfdlg_linux_t;
#endif

// dialog parameters
typedef struct {
    bool save;
    const char* title;
    const char* default_folder;
    const char* default_name;       // save-mode only
    const void* parent_window;
} _sfdlg_show_params_t;

// current state of a load or save operation
typedef struct {
    bool active;            // from sfdlg_load/save until the response callback
    bool is_save;
    bool dialog_done;       // the backend has a dialog result
    bool io_pending;        // web: async load/save started
    bool io_done;           // web: async load/save finished
    uint64_t file_size;     // web: file size from the open dialog
    uint32_t quick_slot;
    size_t max_size;        // load: max accepted file size
    sfdlg_error_t error;
    sfdlg_range_t buffer;   // loaded data, or snapshot of data to save
    void (*load_callback)(const sfdlg_load_response_t*);
    void (*save_callback)(const sfdlg_save_response_t*);
    void* user_data;
    char path[SFDLG_MAX_PATH_LENGTH];
} _sfdlg_op_t;

typedef struct {
    uint32_t init_tag;
    bool in_shutdown;
    bool in_callback;
    sfdlg_desc_t desc;
    _sfdlg_op_t op;
    #if defined(_SFDLG_MACOS)
    _sfdlg_macos_t macos;
    #elif defined(_SFDLG_WINDOWS)
    _sfdlg_win32_t win32;
    #elif defined(_SFDLG_LINUX)
    _sfdlg_linux_t lnx;     // 'linux' is a reserved macro
    #endif
    #if !defined(_SFDLG_EMSCRIPTEN)
    struct {
        char path[SFDLG_MAX_PATH_LENGTH];
    } quick_slots[SFDLG_NUM_QUICKSLOTS];
    #endif
} _sfdlg_t;

static _sfdlg_t _sfdlg;

// unique 'session counter' incremented in sfdlg_setup() and not cleared in sfdlg_shutdown()
// used as marker for async completions to detect whether the async op belongs to the current
// session.
static uint32_t _sfdlg_session;

// >>logging
#if defined(SOKOL_DEBUG)
#define _SFDLG_LOGITEM_XMACRO(item,msg) #item ": " msg,
static const char* _sfdlg_log_messages[] = {
    _SFDLG_LOG_ITEMS
};
#undef _SFDLG_LOGITEM_XMACRO
#endif // SOKOL_DEBUG

#define _SFDLG_PANIC(code) _sfdlg_log(SFDLG_LOGITEM_ ##code, 0, __LINE__)
#define _SFDLG_ERROR(code) _sfdlg_log(SFDLG_LOGITEM_ ##code, 1, __LINE__)
#define _SFDLG_WARN(code) _sfdlg_log(SFDLG_LOGITEM_ ##code, 2, __LINE__)
#define _SFDLG_INFO(code) _sfdlg_log(SFDLG_LOGITEM_ ##code, 3, __LINE__)

_SOKOL_PRIVATE void _sfdlg_log(sfdlg_log_item_t log_item, uint32_t log_level, uint32_t line_nr) {
    if (_sfdlg.desc.logger.func) {
        #if defined(SOKOL_DEBUG)
            const char* filename = __FILE__;
            const char* message = _sfdlg_log_messages[log_item];
        #else
            const char* filename = 0;
            const char* message = 0;
        #endif
        _sfdlg.desc.logger.func("sfdlg", log_level, (uint32_t)log_item, message, line_nr, filename, _sfdlg.desc.logger.user_data);
    } else {
        // for log level PANIC it would be 'undefined behaviour' to continue
        if (log_level == 0) {
            abort();
        }
    }
}

// >>memory
_SOKOL_PRIVATE void _sfdlg_clear(void* ptr, size_t size) {
    SOKOL_ASSERT(ptr && (size > 0));
    memset(ptr, 0, size);
}

_SOKOL_PRIVATE void* _sfdlg_malloc(size_t size) {
    SOKOL_ASSERT(size > 0);
    void* ptr;
    if (_sfdlg.desc.allocator.alloc_fn) {
        ptr = _sfdlg.desc.allocator.alloc_fn(size, _sfdlg.desc.allocator.user_data);
    } else {
        ptr = malloc(size);
    }
    if (0 == ptr) {
        _SFDLG_PANIC(MALLOC_FAILED);
    }
    return ptr;
}

_SOKOL_PRIVATE void _sfdlg_free(void* ptr) {
    if (_sfdlg.desc.allocator.free_fn) {
        _sfdlg.desc.allocator.free_fn(ptr, _sfdlg.desc.allocator.user_data);
    } else {
        free(ptr);
    }
}

_SOKOL_PRIVATE sfdlg_range_t _sfdlg_malloc_range(size_t size) {
    sfdlg_range_t res;
    res.ptr = _sfdlg_malloc(size);
    res.size = size;
    return res;
}

// allocates an extra zero sentinel, returns size without sentinel
_SOKOL_PRIVATE sfdlg_range_t _sfdlg_malloc_range_with_terminating_zero(size_t size) {
    sfdlg_range_t res;
    res.ptr = _sfdlg_malloc(size + 1);
    ((uint8_t*)res.ptr)[size] = 0;
    res.size = size;
    return res;
}

_SOKOL_PRIVATE void _sfdlg_free_range(sfdlg_range_t* data) {
    SOKOL_ASSERT(data);
    if (data->ptr) {
        _sfdlg_free((void*)data->ptr);
    }
    data->ptr = 0;
    data->size = 0;
}

_SOKOL_PRIVATE sfdlg_range_t _sfdlg_malloc_copy(sfdlg_range_t data) {
    SOKOL_ASSERT(data.ptr);
    // NOTE: always allocate at least one byte so that we get a valid
    // allocation even for 'empty' data
    sfdlg_range_t res = _sfdlg_malloc_range_with_terminating_zero(data.size);
    if (data.size > 0) {
        memcpy((void*)res.ptr, data.ptr, data.size);
    }
    return res;
}

_SOKOL_PRIVATE bool _sfdlg_strcpy(const char* src, char* dst, size_t dst_size) {
    const size_t len = strlen(src);
    if (len >= dst_size) {
        dst[0] = 0;
        return false;
    }
    memcpy(dst, src, len + 1);
    return true;
}

// >>common
_SOKOL_PRIVATE bool _sfdlg_valid(void) {
    return _sfdlg.init_tag == _SFDLG_INIT_TAG;
}

_SOKOL_PRIVATE void _sfdlg_bump_session(void) {
    _sfdlg_session += 1;
    if (_sfdlg_session == 0) {
        _sfdlg_session = 1;
    }
}

_SOKOL_PRIVATE bool _sfdlg_file_too_big(uint64_t file_size) {
    // NOTE on the SIZE_MAX thing: size_t is 32 bits on wasm32, can't handle files >= 4 GB
    return (file_size > (uint64_t)_sfdlg.op.max_size) || (file_size >= (uint64_t)SIZE_MAX);
}

_SOKOL_PRIVATE bool _sfdlg_dialog_open(void) {
    return _sfdlg.op.active && !_sfdlg.op.dialog_done && !_sfdlg.op.io_pending;
}

// NOTE: this function may be called from a different thread on Windows
_SOKOL_PRIVATE bool _sfdlg_current_session(uint32_t session) {
    return _sfdlg_valid() && !_sfdlg.in_shutdown && (session == _sfdlg_session);
}

_SOKOL_PRIVATE void _sfdlg_dialog_done(sfdlg_error_t error) {
    _sfdlg.op.error = error;
    _sfdlg.op.dialog_done = true;
}

_SOKOL_PRIVATE void _sfdlg_dialog_done_path(const char* path) {
    SOKOL_ASSERT(path);
    if (_sfdlg_strcpy(path, _sfdlg.op.path, sizeof(_sfdlg.op.path))) {
        _sfdlg_dialog_done(SFDLG_ERROR_NONE);
    } else {
        _SFDLG_ERROR(PATH_TOO_LONG);
        _sfdlg_dialog_done(SFDLG_ERROR_PATH_TOO_LONG);
    }
}

_SOKOL_PRIVATE bool _sfdlg_quick_valid(uint32_t quick_slot) {
    if (quick_slot >= SFDLG_NUM_QUICKSLOTS) {
        _SFDLG_ERROR(INVALID_QUICK_SLOT);
        return false;
    }
    return true;
}

// >>dummy
#if defined(_SFDLG_DUMMY)
_SOKOL_PRIVATE void _sfdlg_dummy_setup(void) {
    // nothing to do
}

_SOKOL_PRIVATE void _sfdlg_dummy_shutdown(void) {
    // nothind to do
}

_SOKOL_PRIVATE void _sfdlg_dummy_show(const _sfdlg_show_params_t* params) {
    _SOKOL_UNUSED(params);
    _SFDLG_ERROR(NOT_SUPPORTED);
    _sfdlg_dialog_done(SFDLG_ERROR_NOT_SUPPORTED);
}

_SOKOL_PRIVATE void _sfdlg_dummy_poll(void) {
    // nothing to do
}
#endif // dummy

// >>native
#if !defined(_SFDLG_EMSCRIPTEN)
_SOKOL_PRIVATE bool _sfdlg_native_quick_begin(uint32_t quick_slot) {
    SOKOL_ASSERT(quick_slot < SFDLG_NUM_QUICKSLOTS);
    const char* path = _sfdlg.quick_slots[quick_slot].path;
    if (path[0]) {
        return _sfdlg_strcpy(path, _sfdlg.op.path, sizeof(_sfdlg.op.path));
    } else {
        return false;
    }
}

_SOKOL_PRIVATE void _sfdlg_native_quick_store(uint32_t quick_slot) {
    SOKOL_ASSERT(quick_slot < SFDLG_NUM_QUICKSLOTS);
    _sfdlg_strcpy(_sfdlg.op.path, _sfdlg.quick_slots[quick_slot].path, SFDLG_MAX_PATH_LENGTH);
}
#endif // native

// >>macos
#if defined(_SFDLG_MACOS)

_SOKOL_PRIVATE void _sfdlg_macos_setup(void) {
    SOKOL_ASSERT(nil == _sfdlg.macos.panel);
}

_SOKOL_PRIVATE void _sfdlg_macos_shutdown(void) {
    if (_sfdlg.macos.panel) {
        [_sfdlg.macos.panel cancel:nil];
        _SFDLG_OBJC_RELEASE(_sfdlg.macos.panel);
    }
}

_SOKOL_PRIVATE void _sfdlg_macos_done(uint32_t session, NSModalResponse result) {
    if (!_sfdlg_current_session(session) || !_sfdlg_dialog_open()) {
        return;
    }
    NSURL* url = _sfdlg.macos.panel.URL;
    const char* path = url ? url.fileSystemRepresentation : 0;
    if ((result == NSModalResponseOK) && path) {
        _sfdlg_dialog_done_path(path);
    } else if (result == NSModalResponseOK) {
        _sfdlg_dialog_done(SFDLG_ERROR_DIALOG_FAILED);
    } else {
        _sfdlg_dialog_done(SFDLG_ERROR_CANCELLED);
    }
    _SFDLG_OBJC_RELEASE(_sfdlg.macos.panel);
}

_SOKOL_PRIVATE void _sfdlg_macos_show(const _sfdlg_show_params_t* params) {
    SOKOL_ASSERT(params);
    SOKOL_ASSERT([NSThread isMainThread]);
    @autoreleasepool {
        NSSavePanel* panel = nil;
        if (params->save) {
            panel = [NSSavePanel savePanel];
            if (params->default_name) {
                NSString* name = [NSString stringWithUTF8String:params->default_name];
                if (name) {
                    panel.nameFieldStringValue = name;
                }
            }
        } else {
            NSOpenPanel* open_panel = [NSOpenPanel openPanel];
            open_panel.canChooseFiles = YES;
            open_panel.canChooseDirectories = NO;
            open_panel.allowsMultipleSelection = NO;
            panel = open_panel;
        }
        panel.canCreateDirectories = YES;
        if (params->title) {
            NSString* title = [NSString stringWithUTF8String:params->title];
            if (title) {
                panel.title = title;
                panel.message = title;
            }
        }
        if (params->default_folder) {
            NSString* folder = [NSString stringWithUTF8String:params->default_folder];
            if (folder) {
                panel.directoryURL = [NSURL fileURLWithPath:folder isDirectory:YES];
            }
        }
        _sfdlg.macos.panel = _SFDLG_OBJC_RETAIN(panel);
        const uint32_t session = _sfdlg_session;
        void (^handler)(NSModalResponse) = ^(NSModalResponse result) {
            _sfdlg_macos_done(session, result);
        };
        if (params->parent_window) {
            [panel beginSheetModalForWindow:(__bridge NSWindow*)params->parent_window completionHandler:handler];
        } else {
            [panel beginWithCompletionHandler:handler];
        }
    }
}

_SOKOL_PRIVATE void _sfdlg_macos_poll(void) {
    // nothing to do, completion handler is called from macos runloop
}
#endif // macos

// >>windows
// >>win32
#if defined(_SFDLG_WINDOWS)

#if defined(__cplusplus)
#define _sfdlg_win32_com(obj, method, ...) ((obj)->method(__VA_ARGS__))
#define _sfdlg_win32_com0(obj, method) ((obj)->method())
#define _sfdlg_win32_refiid(iid) iid
#else
#define _sfdlg_win32_com(obj, method, ...) ((obj)->lpVtbl->method((obj), __VA_ARGS__))
#define _sfdlg_win32_com0(obj, method) ((obj)->lpVtbl->method(obj))
#define _sfdlg_win32_refiid(iid) &iid
#endif

static const CLSID _sfdlg_win32_clsid_file_open_dialog = { 0xDC1C5A9C, 0xE88A, 0x4DDE, { 0xA5, 0xA1, 0x60, 0xF8, 0x2A, 0x20, 0xAE, 0xF7 } };
static const CLSID _sfdlg_win32_clsid_file_save_dialog = { 0xC0B4E2F3, 0xBA21, 0x4773, { 0x8D, 0xBA, 0x33, 0x5E, 0xC9, 0x46, 0xEB, 0x8B } };
static const IID _sfdlg_win32_iid_file_dialog          = { 0x42F85136, 0xDB7E, 0x439C, { 0x85, 0xF1, 0xE4, 0x07, 0x5D, 0x13, 0x5F, 0xC8 } };
static const IID _sfdlg_win32_iid_shell_item           = { 0x43826D1E, 0xE718, 0x42EE, { 0xBC, 0x55, 0xA1, 0xE2, 0x61, 0xC3, 0x7B, 0xFE } };

static inline HRESULT _sfdlg_win32_dlg_GetOptions(IFileDialog* self, FILEOPENDIALOGOPTIONS* pfos) {
    return _sfdlg_win32_com(self, GetOptions, pfos);
}

static inline HRESULT _sfdlg_win32_dlg_SetOptions(IFileDialog* self, FILEOPENDIALOGOPTIONS fos) {
    return _sfdlg_win32_com(self, SetOptions, fos);
}

static inline HRESULT _sfdlg_win32_dlg_SetFileName(IFileDialog* self, LPCWSTR pszName) {
    return _sfdlg_win32_com(self, SetFileName, pszName);
}

static inline HRESULT _sfdlg_win32_dlg_SetTitle(IFileDialog* self, LPCWSTR pszTitle) {
    return _sfdlg_win32_com(self, SetTitle, pszTitle);
}

static inline HRESULT _sfdlg_win32_dlg_SetFolder(IFileDialog* self, IShellItem* psi) {
    return _sfdlg_win32_com(self, SetFolder, psi);
}

static inline HRESULT _sfdlg_win32_dlg_Show(IFileDialog* self, HWND hwndOwner) {
    return _sfdlg_win32_com(self, Show, hwndOwner);
}

static inline HRESULT _sfdlg_win32_dlg_GetResult(IFileDialog* self, IShellItem** ppsi) {
    return _sfdlg_win32_com(self, GetResult, ppsi);
}

static inline void _sfdlg_win32_dlg_Release(IFileDialog* self) {
    _sfdlg_win32_com0(self, Release);
}

static inline HRESULT _sfdlg_win32_item_GetDisplayName(IShellItem* self, SIGDN sigdnName, LPWSTR* ppszName) {
    return _sfdlg_win32_com(self, GetDisplayName, sigdnName, ppszName);
}

static inline void _sfdlg_win32_item_Release(IShellItem* self) {
    _sfdlg_win32_com0(self, Release);
}

_SOKOL_PRIVATE bool _sfdlg_win32_utf8_to_wide(const char* src, wchar_t* dst, int dst_num) {
    if (0 == MultiByteToWideChar(CP_UTF8, 0, src, -1, dst, dst_num)) {
        dst[0] = 0;
        return false;
    }
    return true;
}

_SOKOL_PRIVATE bool _sfdlg_win32_wide_to_utf8(const wchar_t* src, char* dst, size_t dst_size) {
    if (0 == WideCharToMultiByte(CP_UTF8, 0, src, -1, dst, (int)dst_size, NULL, NULL)) {
        dst[0] = 0;
        return false;
    }
    return true;
}

_SOKOL_PRIVATE sfdlg_error_t _sfdlg_win32_open_error(sfdlg_error_t other) {
    const DWORD err = GetLastError();
    if ((err == ERROR_FILE_NOT_FOUND) || (err == ERROR_PATH_NOT_FOUND)) {
        return SFDLG_ERROR_FILE_NOT_FOUND;
    }
    return other;
}

_SOKOL_PRIVATE sfdlg_error_t _sfdlg_win32_read_file(HANDLE h, sfdlg_range_t* out_data) {
    LARGE_INTEGER size;
    if (!GetFileSizeEx(h, &size)) {
        return SFDLG_ERROR_READ_FAILED;
    }
    if (_sfdlg_file_too_big((uint64_t)size.QuadPart)) {
        return SFDLG_ERROR_FILE_TOO_BIG;
    }
    *out_data = _sfdlg_malloc_range_with_terminating_zero((size_t)size.QuadPart);
    uint8_t* dst = (uint8_t*)out_data->ptr;
    size_t remaining = out_data->size;
    while (remaining > 0) {
        const DWORD chunk_size = (DWORD)((remaining > _SFDLG_IO_CHUNK_SIZE) ? _SFDLG_IO_CHUNK_SIZE : remaining);
        DWORD bytes_read = 0;
        if (!ReadFile(h, dst, chunk_size, &bytes_read, NULL)) {
            return SFDLG_ERROR_READ_FAILED;
        }
        if (bytes_read != chunk_size) {
            return SFDLG_ERROR_READ_FAILED;
        }
        dst += bytes_read;
        remaining -= bytes_read;
    }
    return SFDLG_ERROR_NONE;
}

_SOKOL_PRIVATE sfdlg_error_t _sfdlg_win32_load(const char* path, sfdlg_range_t* out_data) {
    SOKOL_ASSERT(path);
    SOKOL_ASSERT(out_data && (0 == out_data->ptr) && (0 == out_data->size));
    wchar_t* wpath = _sfdlg.win32.io_path;
    if (!_sfdlg_win32_utf8_to_wide(path, wpath, SFDLG_MAX_PATH_LENGTH)) {
        return SFDLG_ERROR_PATH_TOO_LONG;
    }
    const DWORD share = FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE;
    HANDLE h = CreateFileW(wpath, GENERIC_READ, share, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) {
        return _sfdlg_win32_open_error(SFDLG_ERROR_READ_FAILED);
    }
    const sfdlg_error_t err = _sfdlg_win32_read_file(h, out_data);
    CloseHandle(h);
    if (err != SFDLG_ERROR_NONE) {
        _sfdlg_free_range(out_data);
    }
    return err;
}

_SOKOL_PRIVATE sfdlg_error_t _sfdlg_win32_write_file(HANDLE h, sfdlg_range_t data) {
    const uint8_t* src = (const uint8_t*)data.ptr;
    size_t remaining = data.size;
    while (remaining > 0) {
        const DWORD chunk_size = (DWORD)((remaining > _SFDLG_IO_CHUNK_SIZE) ? _SFDLG_IO_CHUNK_SIZE : remaining);
        DWORD bytes_written = 0;
        if (!WriteFile(h, src, chunk_size, &bytes_written, NULL)) {
            return SFDLG_ERROR_WRITE_FAILED;
        }
        if (bytes_written != chunk_size) {
            return SFDLG_ERROR_WRITE_FAILED;
        }
        src += bytes_written;
        remaining -= bytes_written;
    }
    return SFDLG_ERROR_NONE;
}

_SOKOL_PRIVATE sfdlg_error_t _sfdlg_win32_save(const char* path, sfdlg_range_t data) {
    SOKOL_ASSERT(path);
    SOKOL_ASSERT(data.ptr);
    wchar_t* wpath = _sfdlg.win32.io_path;
    if (!_sfdlg_win32_utf8_to_wide(path, wpath, SFDLG_MAX_PATH_LENGTH)) {
        return SFDLG_ERROR_PATH_TOO_LONG;
    }
    // NOTE: CREATE_ALWAYS fails on existing hidden or system files
    HANDLE h = CreateFileW(wpath, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) {
        return SFDLG_ERROR_WRITE_FAILED;
    }
    sfdlg_error_t err = _sfdlg_win32_write_file(h, data);
    if (!CloseHandle(h)) {
        err = SFDLG_ERROR_WRITE_FAILED;
    }
    return err;
}

// get selected path after a Show() (runs in dialog thread)
_SOKOL_PRIVATE sfdlg_error_t _sfdlg_win32_thread_get_result(IFileDialog* dlg, wchar_t* result, int result_num) {
    SOKOL_ASSERT(dlg && result && (result_num > 1));
    IShellItem* item = 0;
    HRESULT hr = _sfdlg_win32_dlg_GetResult(dlg, &item);
    if (FAILED(hr)) {
        return SFDLG_ERROR_DIALOG_FAILED;
    }
    PWSTR wpath = 0;
    hr = _sfdlg_win32_item_GetDisplayName(item, SIGDN_FILESYSPATH, &wpath);
    _sfdlg_win32_item_Release(item);
    if (FAILED(hr)) {
        return SFDLG_ERROR_DIALOG_FAILED;
    }
    const size_t len = wcslen(wpath);
    sfdlg_error_t err = SFDLG_ERROR_NONE;
    if (len < (size_t)result_num) {
        memcpy(result, wpath, (len + 1) * sizeof(wchar_t));
    } else {
        err = SFDLG_ERROR_PATH_TOO_LONG;
    }
    CoTaskMemFree(wpath);
    return err;
}

_SOKOL_PRIVATE sfdlg_error_t _sfdlg_win32_thread_run_dialog(wchar_t* result, int result_num) {
    SOKOL_ASSERT(result && (result_num > 1));
    const CLSID* clsid = _sfdlg.win32.thread.save ? &_sfdlg_win32_clsid_file_save_dialog : &_sfdlg_win32_clsid_file_open_dialog;
    IFileDialog* dlg = 0;
    HRESULT hr = CoCreateInstance(_sfdlg_win32_refiid(*clsid),
        NULL,
        CLSCTX_INPROC_SERVER,
        _sfdlg_win32_refiid(_sfdlg_win32_iid_file_dialog),
        (void**)&dlg);
    if (FAILED(hr)) {
        return SFDLG_ERROR_DIALOG_FAILED;
    }
    SOKOL_ASSERT(dlg);
    FILEOPENDIALOGOPTIONS opts = 0;
    _sfdlg_win32_dlg_GetOptions(dlg, &opts);
    opts |= FOS_FORCEFILESYSTEM | FOS_NOCHANGEDIR | FOS_PATHMUSTEXIST;
    opts |= _sfdlg.win32.thread.save ? FOS_OVERWRITEPROMPT : FOS_FILEMUSTEXIST;
    _sfdlg_win32_dlg_SetOptions(dlg, opts);
    if (_sfdlg.win32.thread.default_name[0]) {
        _sfdlg_win32_dlg_SetFileName(dlg, _sfdlg.win32.thread.default_name);
    }
    if (_sfdlg.win32.thread.title[0]) {
        _sfdlg_win32_dlg_SetTitle(dlg, _sfdlg.win32.thread.title);
    }
    if (_sfdlg.win32.thread.default_folder[0]) {
        IShellItem* folder = 0;
        hr = SHCreateItemFromParsingName(_sfdlg.win32.thread.default_folder,
            NULL,
            _sfdlg_win32_refiid(_sfdlg_win32_iid_shell_item),
            (void**)&folder);
        if (SUCCEEDED(hr)) {
            _sfdlg_win32_dlg_SetFolder(dlg, folder);
            _sfdlg_win32_item_Release(folder);
        }
    }
    // blocks until dialog is closed
    hr = _sfdlg_win32_dlg_Show(dlg, _sfdlg.win32.thread.parent_window);
    sfdlg_error_t error = SFDLG_ERROR_NONE;
    if (SUCCEEDED(hr)) {
        error = _sfdlg_win32_thread_get_result(dlg, result, result_num);
    } else if (hr == HRESULT_FROM_WIN32(ERROR_CANCELLED)) {
        error = SFDLG_ERROR_CANCELLED;
    } else {
        error = SFDLG_ERROR_DIALOG_FAILED;
    }
    _sfdlg_win32_dlg_Release(dlg);
    return error;
}

// on Windows, the dialog window runs in its own thread (because it is blocking)
_SOKOL_PRIVATE DWORD WINAPI _sfdlg_win32_thread_func(LPVOID args) {
    const uint32_t session = (uint32_t)(uintptr_t)args;
    wchar_t result[SFDLG_MAX_PATH_LENGTH];
    result[0] = 0;
    sfdlg_error_t error = SFDLG_ERROR_DIALOG_FAILED;
    if (SUCCEEDED(CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE))) {
        error = _sfdlg_win32_thread_run_dialog(result, SFDLG_MAX_PATH_LENGTH);
        CoUninitialize();
    }
    // make sure we're not writing into another session's data (after a shutdown+setup)
    if (_sfdlg_current_session(session)) {
        _sfdlg.win32.error = error;
        SOKOL_ASSERT(sizeof(_sfdlg.win32.result) == sizeof(result));
        memcpy(_sfdlg.win32.result, result, sizeof(result));
    }
    return 0;
}

_SOKOL_PRIVATE sfdlg_error_t _sfdlg_win32_init_thread_args(const _sfdlg_show_params_t* params) {
    _sfdlg.win32.thread.save = params->save;
    _sfdlg.win32.thread.parent_window = (HWND)params->parent_window;
    _sfdlg.win32.thread.title[0] = 0;
    _sfdlg.win32.thread.default_folder[0] = 0;
    _sfdlg.win32.thread.default_name[0] = 0;
    if (params->title) {
        if (!_sfdlg_win32_utf8_to_wide(params->title, _sfdlg.win32.thread.title, _SFDLG_MAX_TITLE_LENGTH)) {
            _SFDLG_ERROR(WIN32_TITLE_TOO_LONG);
            return SFDLG_ERROR_DIALOG_FAILED;
        }
    }
    if (params->default_name) {
        if (!_sfdlg_win32_utf8_to_wide(params->default_name, _sfdlg.win32.thread.default_name, SFDLG_MAX_PATH_LENGTH)) {
            _SFDLG_ERROR(PATH_TOO_LONG);
            return SFDLG_ERROR_PATH_TOO_LONG;
        }
    }
    if (params->default_folder) {
        if (!_sfdlg_win32_utf8_to_wide(params->default_folder, _sfdlg.win32.io_path, SFDLG_MAX_PATH_LENGTH)) {
            _SFDLG_ERROR(PATH_TOO_LONG);
            return SFDLG_ERROR_PATH_TOO_LONG;
        }
        // convert into absolute path with backslashes, this is needed for SHCreateItemFromParsingName func
        const DWORD len = GetFullPathNameW(_sfdlg.win32.io_path, SFDLG_MAX_PATH_LENGTH, _sfdlg.win32.thread.default_folder, NULL);
        if (0 == len) {
            // invalid path, fall back to the dialog's default folder
            _sfdlg.win32.thread.default_folder[0] = 0;
        } else if (len >= SFDLG_MAX_PATH_LENGTH) {
            _sfdlg.win32.thread.default_folder[0] = 0;
            _SFDLG_ERROR(PATH_TOO_LONG);
            return SFDLG_ERROR_PATH_TOO_LONG;
        }
    }
    return SFDLG_ERROR_NONE;
}

_SOKOL_PRIVATE void _sfdlg_win32_setup(void) {
    SOKOL_ASSERT(0 == _sfdlg.win32.thread.handle);
}

_SOKOL_PRIVATE void _sfdlg_win32_show(const _sfdlg_show_params_t* params) {
    SOKOL_ASSERT(params);
    SOKOL_ASSERT(0 == _sfdlg.win32.thread.handle);
    const sfdlg_error_t err = _sfdlg_win32_init_thread_args(params);
    if (err != SFDLG_ERROR_NONE) {
        _sfdlg_dialog_done(err);
        return;
    }
    _sfdlg.win32.error = SFDLG_ERROR_DIALOG_FAILED;
    _sfdlg.win32.result[0] = 0;
    _sfdlg.win32.thread.handle = CreateThread(NULL, 0, _sfdlg_win32_thread_func, (LPVOID)(uintptr_t)_sfdlg_session, 0, NULL);
    if (0 == _sfdlg.win32.thread.handle) {
        _SFDLG_ERROR(WIN32_CREATE_THREAD_FAILED);
        _sfdlg_dialog_done(SFDLG_ERROR_DIALOG_FAILED);
    }
}

_SOKOL_PRIVATE void _sfdlg_win32_poll(void) {
    if (0 == _sfdlg.win32.thread.handle) {
        return;
    }
    if (WaitForSingleObject(_sfdlg.win32.thread.handle, 0) != WAIT_OBJECT_0) {
        return; // dialog is still open
    }
    // dialog thread has ended
    CloseHandle(_sfdlg.win32.thread.handle);
    _sfdlg.win32.thread.handle = 0;
    if (!_sfdlg_dialog_open()) {
        return;
    }
    if (_sfdlg.win32.error != SFDLG_ERROR_NONE) {
        _sfdlg_dialog_done(_sfdlg.win32.error);
        return;
    }
    if (!_sfdlg_win32_wide_to_utf8(_sfdlg.win32.result, _sfdlg.op.path, SFDLG_MAX_PATH_LENGTH)) {
        _SFDLG_ERROR(PATH_TOO_LONG);
        _sfdlg_dialog_done(SFDLG_ERROR_PATH_TOO_LONG);
        return;
    }
    _sfdlg_dialog_done(SFDLG_ERROR_NONE);
}

_SOKOL_PRIVATE BOOL CALLBACK _sfdlg_win32_close_window(HWND hwnd, LPARAM lparam) {
    _SOKOL_UNUSED(lparam);
    PostMessage(hwnd, WM_CLOSE, 0, 0);
    return TRUE;
}

_SOKOL_PRIVATE void _sfdlg_win32_shutdown(void) {
    if (0 == _sfdlg.win32.thread.handle) {
        return;
    }
    // dialog thread is still running, do a graceful shutdown by closing its window with a 2 second timeout
    EnumThreadWindows(GetThreadId(_sfdlg.win32.thread.handle), _sfdlg_win32_close_window, 0);
    if (WaitForSingleObject(_sfdlg.win32.thread.handle, 2000) != WAIT_OBJECT_0) {
        _SFDLG_WARN(WIN32_SHUTDOWN_TIMEOUT);
    }
    CloseHandle(_sfdlg.win32.thread.handle);
    _sfdlg.win32.thread.handle = 0;
}
#endif // windows

// >>linux
#if defined(_SFDLG_LINUX)

// a cmdline args builder helper
typedef struct {
    size_t pos;
    int argc;
    bool overflow;
} _sfdlg_linux_argv_t;

_SOKOL_PRIVATE void _sfdlg_linux_argv_putc(_sfdlg_linux_argv_t* a, char c) {
    if (a->pos < sizeof(_sfdlg.lnx.args)) {
        _sfdlg.lnx.args[a->pos++] = c;
    } else {
        a->overflow = true;
    }
}

_SOKOL_PRIVATE void _sfdlg_linux_argv_puts(_sfdlg_linux_argv_t* a, const char* str) {
    while (*str) {
        _sfdlg_linux_argv_putc(a, *str++);
    }
}

// unsigned integer as hex (used for the window id cmdline param)
_SOKOL_PRIVATE void _sfdlg_linux_argv_putux(_sfdlg_linux_argv_t* a, uint64_t val) {
    char digits[16];
    int num = 0;
    do {
        digits[num++] = "0123456789abcdef"[val & 0xF];
        val >>= 4;
    } while (val > 0);
    while (num > 0) {
        _sfdlg_linux_argv_putc(a, digits[--num]);
    }
}

_SOKOL_PRIVATE void _sfdlg_linux_argv_begin(_sfdlg_linux_argv_t* a) {
    if (a->argc < _SFDLG_LINUX_MAX_ARGS) {
        _sfdlg.lnx.argv[a->argc++] = &_sfdlg.lnx.args[a->pos];
    } else {
        a->overflow = true;
    }
}

_SOKOL_PRIVATE void _sfdlg_linux_argv_end(_sfdlg_linux_argv_t* a) {
    _sfdlg_linux_argv_putc(a, 0);
}

_SOKOL_PRIVATE void _sfdlg_linux_argv_arg(_sfdlg_linux_argv_t* a, const char* str) {
    _sfdlg_linux_argv_begin(a);
    _sfdlg_linux_argv_puts(a, str);
    _sfdlg_linux_argv_end(a);
}

// kdialog and zenity don't remember the last used folder (like on macos or windows),
// instead use the last file loaded or saved with this quickslot
_SOKOL_PRIVATE const char* _sfdlg_linux_last_path(const _sfdlg_show_params_t* params) {
    const bool has_folder = params->default_folder && params->default_folder[0];
    const uint32_t slot = _sfdlg.op.quick_slot;
    if (has_folder || (slot >= SFDLG_NUM_QUICKSLOTS)) {
        return 0;
    }
    const char* path = _sfdlg.quick_slots[slot].path;
    return (path[0] == '/') ? path : 0;
}

// put the absolute start path for kdialog or zenity into the argv builder
_SOKOL_PRIVATE void _sfdlg_linux_argv_put_start_path(_sfdlg_linux_argv_t* a, const _sfdlg_show_params_t* params) {
    SOKOL_ASSERT(a && params);
    const char* last_path = _sfdlg_linux_last_path(params);
    if (last_path) {
        // folder of last file including trailing slash
        const char* last_slash = strrchr(last_path, '/');
        for (const char* p = last_path; p <= last_slash; p++) {
            _sfdlg_linux_argv_putc(a, *p);
        }
    } else {
        const char* folder = params->default_folder ? params->default_folder : "";
        if (folder[0] != '/') {
            // relative or no folder: relative to the current directory
            char cwd[SFDLG_MAX_PATH_LENGTH];
            if (getcwd(cwd, sizeof(cwd))) {
                _sfdlg_linux_argv_puts(a, cwd);
                if (cwd[strlen(cwd) - 1] != '/') {
                    _sfdlg_linux_argv_putc(a, '/');
                }
            }
        }
        const size_t len = strlen(folder);
        if (len > 0) {
            _sfdlg_linux_argv_puts(a, folder);
            if (folder[len - 1] != '/') {
                _sfdlg_linux_argv_putc(a, '/');
            }
        }
    }
    if (params->save && params->default_name) {
        _sfdlg_linux_argv_puts(a, params->default_name);
    }
}

// build the zenity cmdline args
// zenity --file-selection [--save --confirm-overwrite] [--title=TITLE] [--filename=START] [--modal --attach=0xXID]
_SOKOL_PRIVATE void _sfdlg_linux_zenity_args(_sfdlg_linux_argv_t* a, const _sfdlg_show_params_t* params) {
    _sfdlg_linux_argv_arg(a, "zenity");
    _sfdlg_linux_argv_arg(a, "--file-selection");
    if (params->save) {
        _sfdlg_linux_argv_arg(a, "--save");
        // NOTE: deprecated in zentity 4
        _sfdlg_linux_argv_arg(a, "--confirm-overwrite");
    }
    if (params->title) {
        _sfdlg_linux_argv_begin(a);
        _sfdlg_linux_argv_puts(a, "--title=");
        _sfdlg_linux_argv_puts(a, params->title);
        _sfdlg_linux_argv_end(a);
    }
    const bool has_name = params->save && params->default_name;
    if (params->default_folder || has_name || _sfdlg_linux_last_path(params)) {
        _sfdlg_linux_argv_begin(a);
        _sfdlg_linux_argv_puts(a, "--filename=");
        _sfdlg_linux_argv_put_start_path(a, params);
        _sfdlg_linux_argv_end(a);
    }
    if (params->parent_window) {
        // NOTE: --attach needs zenity 3.6 and is a deprecated no-op in zenity 4
        _sfdlg_linux_argv_arg(a, "--modal");
        _sfdlg_linux_argv_begin(a);
        _sfdlg_linux_argv_puts(a, "--attach=0x");
        _sfdlg_linux_argv_putux(a, (uint64_t)(uintptr_t)params->parent_window);
        _sfdlg_linux_argv_end(a);
    }
}

// build the kdialog cmdline args
// kdialog [--title TITLE] [--attach XID] --getopenfilename|--getsavefilename START
_SOKOL_PRIVATE void _sfdlg_linux_kdialog_args(_sfdlg_linux_argv_t* a, const _sfdlg_show_params_t* params) {
    _sfdlg_linux_argv_arg(a, "kdialog");
    if (params->title) {
        _sfdlg_linux_argv_arg(a, "--title");
        _sfdlg_linux_argv_arg(a, params->title);
    }
    if (params->parent_window) {
        _sfdlg_linux_argv_arg(a, "--attach");
        _sfdlg_linux_argv_begin(a);
        _sfdlg_linux_argv_puts(a, "0x");
        _sfdlg_linux_argv_putux(a, (uint64_t)(uintptr_t)params->parent_window);
        _sfdlg_linux_argv_end(a);
    }
    _sfdlg_linux_argv_arg(a, params->save ? "--getsavefilename" : "--getopenfilename");
    _sfdlg_linux_argv_begin(a);
    _sfdlg_linux_argv_put_start_path(a, params);
    _sfdlg_linux_argv_end(a);
}

_SOKOL_PRIVATE bool _sfdlg_linux_build_argv(const _sfdlg_show_params_t* params, bool kdialog) {
    _sfdlg_linux_argv_t argv;
    _sfdlg_clear(&argv, sizeof(argv));
    if (kdialog) {
        _sfdlg_linux_kdialog_args(&argv, params);
    } else {
        _sfdlg_linux_zenity_args(&argv, params);
    }
    _sfdlg.lnx.argv[argv.argc] = 0;
    return !argv.overflow;
}

// start kdialog or zenity process with stdout redirected into a pipe
_SOKOL_PRIVATE bool _sfdlg_linux_spawn(const _sfdlg_show_params_t* params, bool kdialog) {
    if (!_sfdlg_linux_build_argv(params, kdialog)) {
        _SFDLG_ERROR(LINUX_ARGS_TOO_LONG);
        _sfdlg_dialog_done(SFDLG_ERROR_DIALOG_FAILED);
        return true;    // not a bug
    }
    int fds[2];
    if (0 != pipe(fds)) {
        _sfdlg_dialog_done(SFDLG_ERROR_DIALOG_FAILED);
        return true;    // not a bug
    }
    posix_spawn_file_actions_t actions;
    posix_spawn_file_actions_init(&actions);
    posix_spawn_file_actions_adddup2(&actions, fds[1], STDOUT_FILENO);
    posix_spawn_file_actions_addclose(&actions, fds[0]);
    posix_spawn_file_actions_addclose(&actions, fds[1]);
    posix_spawn_file_actions_addopen(&actions, STDERR_FILENO, "/dev/null", O_WRONLY, 0);
    pid_t pid = 0;
    const int res = posix_spawnp(&pid, _sfdlg.lnx.argv[0], &actions, 0, (char* const*)_sfdlg.lnx.argv, environ);
    posix_spawn_file_actions_destroy(&actions);
    close(fds[1]);
    if (res != 0) {
        close(fds[0]);
        return false;
    }
    // set stdout pipe to non-blocking
    fcntl(fds[0], F_SETFL, fcntl(fds[0], F_GETFL) | O_NONBLOCK);
    _sfdlg.lnx.active = true;
    _sfdlg.lnx.pid = pid;
    _sfdlg.lnx.fd = fds[0];
    return true;
}

_SOKOL_PRIVATE void _sfdlg_linux_read_output(char* buf, size_t buf_size) {
    const ssize_t num_bytes = read(_sfdlg.lnx.fd, buf, buf_size - 1);
    size_t len = (num_bytes > 0) ? (size_t)num_bytes : 0;
    // remove trailing newline
    while ((len > 0) && ((buf[len - 1] == '\n') || (buf[len -1] == '\r'))) {
        len -= 1;
    }
    buf[len] = 0;
}

_SOKOL_PRIVATE int _sfdlg_linux_exit_code(pid_t waitpid_result, int status, const char* path) {
    SOKOL_ASSERT(path);
    if (waitpid_result == _sfdlg.lnx.pid) {
        return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
    }
    return path[0] ? 0 : 1;
}

_SOKOL_PRIVATE void _sfdlg_linux_dialog_done(int exit_code, const char* path) {
    SOKOL_ASSERT(path);
    SOKOL_ASSERT(_sfdlg_dialog_open());
    if (exit_code == 1) {
        _sfdlg_dialog_done(SFDLG_ERROR_CANCELLED);
    } else if ((exit_code != 0) || (path[0] == 0)) {
        _sfdlg_dialog_done(SFDLG_ERROR_DIALOG_FAILED);
    } else {
        // path-too-long detection happens in _sfdlg_dialog_done_path()
        _sfdlg_dialog_done_path(path);
    }
}

_SOKOL_PRIVATE void _sfdlg_linux_setup(void) {
    SOKOL_ASSERT(!_sfdlg.lnx.active);
}

_SOKOL_PRIVATE void _sfdlg_linux_show(const _sfdlg_show_params_t* params) {
    SOKOL_ASSERT(params);
    SOKOL_ASSERT(!_sfdlg.lnx.active);
    // prefer kdialog on KDE and zenity everywhere else
    const char* desktop = getenv("XDG_CURRENT_DESKTOP");
    const bool kde = desktop && (0 != strstr(desktop, "KDE"));
    if (_sfdlg_linux_spawn(params, kde)) {
        return;
    }
    // didn't work fallback to the other option
    if (_sfdlg_linux_spawn(params, !kde)) {
        return;
    }
    // neither kdialog nor zenity worked
    _SFDLG_ERROR(LINUX_NO_DIALOG_TOOL);
    _sfdlg_dialog_done(SFDLG_ERROR_NOT_SUPPORTED);
}

_SOKOL_PRIVATE void _sfdlg_linux_poll(void) {
    if (!_sfdlg.lnx.active) {
        return;
    }
    int status = 0;
    const pid_t res = waitpid(_sfdlg.lnx.pid, &status, WNOHANG);
    if (res == 0) {
        // dialog still open
        return;
    }
    // extra room for newline and detecting 'path too long'
    char path_buf[SFDLG_MAX_PATH_LENGTH + 8];
    _sfdlg_linux_read_output(path_buf, sizeof(path_buf));
    close(_sfdlg.lnx.fd);
    _sfdlg.lnx.active = false;
    _sfdlg_linux_dialog_done(_sfdlg_linux_exit_code(res, status, path_buf), path_buf);
}

_SOKOL_PRIVATE void _sfdlg_linux_shutdown(void) {
    if (!_sfdlg.lnx.active) {
        return;
    }
    // dialog still open, terminate the dialog process with a 1 second timeout
    kill(_sfdlg.lnx.pid, SIGKILL);
    for (int i = 0; i < 100; i++) {
        if (waitpid(_sfdlg.lnx.pid, 0, WNOHANG) != 0) {
            break;
        }
        const struct timespec ts = { 0, 10 * 1000 * 1000 };
        nanosleep(&ts, 0);
    }
    close(_sfdlg.lnx.fd);
    _sfdlg.lnx.active = false;
}
#endif // linux

// >>emscripten
#if defined(_SFDLG_EMSCRIPTEN)

#if defined(EM_JS_DEPS)
EM_JS_DEPS(sfdlg, "$stringToUTF8,$lengthBytesUTF8,$UTF8ToString")
#endif

_SOKOL_PRIVATE bool _sfdlg_io_running(void) {
    return _sfdlg.op.active && _sfdlg.op.io_pending && !_sfdlg.op.io_done;
}

#ifdef __cplusplus
extern "C" {
#endif

// called from JS when the dialog has a result (filename was written into _sfdlg.op.path)
EMSCRIPTEN_KEEPALIVE void _sfdlg_emsc_dialog_done(uint32_t session, int error, double file_size) {
    if (!_sfdlg_current_session(session) || !_sfdlg_dialog_open()) {
        return;
    }
    if (error == SFDLG_ERROR_NO_USER_ACTIVATION) {
        _SFDLG_ERROR(WEB_NO_USER_ACTIVATION);
    }
    _sfdlg.op.file_size = (uint64_t)file_size;
    _sfdlg_dialog_done((sfdlg_error_t)error);
}

// called from JS when the async load or save has finished
EMSCRIPTEN_KEEPALIVE void _sfdlg_emsc_io_done(uint32_t session, int error) {
    if (!_sfdlg_current_session(session) || !_sfdlg_io_running()) {
        return;
    }
    _sfdlg.op.error = (sfdlg_error_t)error;
    _sfdlg.op.io_done = true;
}
#ifdef __cplusplus
} // extern "C"
#endif

EM_JS(void, sfdlg_js_setup, (uint32_t session, int err_cancelled, int err_no_activation, int err_path_too_long, int err_not_found, int err_read_failed, int err_write_failed), {
    Module.sfdlg = {
        session: session,
        err: {
            cancelled: err_cancelled,
            no_activation: err_no_activation,
            path_too_long: err_path_too_long,
            not_found: err_not_found,
            read_failed: err_read_failed,
            write_failed: err_write_failed,
        },
        input: null,
        file: null,
        load_handle: null,
        save_handle: null,
        quick_handles: [],
    };
})

// INTENDED: don't set Module.sfdlg to null, and don't clear the error mappings
EM_JS(void, sfdlg_js_shutdown, (void), {
    const state = Module.sfdlg;
    state.session = 0;
    if (state.input) {
        state.input.onchange = null;
        state.input.oncancel = null;
        state.input.remove();
        state.input = null;
    }
    state.file = null;
    state.load_handle = null;
    state.save_handle = null;
    state.quick_handles = [];
})

EM_JS(void, sfdlg_js_open_dialog, (uint32_t session, char* path_buf, int path_buf_size), {
    const err = Module.sfdlg.err;
    const activated = () => !navigator.userActivation || navigator.userActivation.isActive;
    if (!activated()) {
        __sfdlg_emsc_dialog_done(session, err.no_activation, 0);
        return;
    }
    Module.sfdlg.file = null;
    Module.sfdlg.load_handle = null;
    const buf = Number(path_buf);

    // common exit for both picker variants, file === null means cancelled
    const finish = (file, handle) => {
        if (Module.sfdlg.session !== session) {
            return;
        }
        if (!file) {
            __sfdlg_emsc_dialog_done(session, err.cancelled, 0);
        } else if ((lengthBytesUTF8(file.name) + 1) > path_buf_size) {
            __sfdlg_emsc_dialog_done(session, err.path_too_long, 0);
        } else {
            Module.sfdlg.file = file;
            Module.sfdlg.load_handle = handle;
            stringToUTF8(file.name, buf, path_buf_size);
            __sfdlg_emsc_dialog_done(session, 0, file.size);
        }
    };

    const open_with_input = () => {
        // NOTE: input.click() without user activation is silently ignored and
        // never fires a change or cancel event
        if (!activated()) {
            __sfdlg_emsc_dialog_done(session, err.no_activation, 0);
            return;
        }
        let input = Module.sfdlg.input;
        if (!input) {
            input = document.createElement('input');
            input.type = 'file';
            input.style.display = 'none';
            document.body.appendChild(input);
            Module.sfdlg.input = input;
        }
        input.value = "";   // otherwise selecting the same file will give no change event
        input.onchange = () => {
            finish((input.files && (input.files.length > 0)) ? input.files[0] : null, null);
        };
        input.oncancel = () => {
            finish(null, null);
        };
        // prefer input.showPicker because it throws without user activation,
        // while input.click() just fails silently (should work since Safari 16)
        if (typeof input.showPicker === 'function') {
            try {
                input.showPicker();
            } catch (e) {
                console.warn('sokol_filedialog.h: input.showPicker failed with', e);
                __sfdlg_emsc_dialog_done(session, err.no_activation, 0);
            }
        } else {
            // worst case: fall back to input.click
            input.click();
        }
    };

    // use open picker if available (Chromium), otherwise fall back to input element
    // using the open picker allows the quick_save feature to also work after a load action
    if (typeof window.showOpenFilePicker === 'function') {
        window.showOpenFilePicker({ multiple: false }).then((handles) => {
            const handle = handles[0];
            handle.getFile().then(
                (file) => finish(file, handle),
                (e) => {
                    console.error('sokol_filedialog.h: getFile() failed with', e);
                    if (Module.sfdlg.session === session) {
                        __sfdlg_emsc_dialog_done(session, err.read_failed, 0);
                    }
                });
        }).catch((e) => {
            if (e.name === 'AbortError') {
                finish(null, null);
            } else {
                // e.g. SecurityError in cross-origin iframes
                console.warn('sokol_filedialog.h: showOpenFilePicker() failed with', e);
                // fallback to regular input element
                if (Module.sfdlg.session === session) {
                    open_with_input();
                }
            }
        });
    } else {
        // Firefox/Safari: open with input element
        open_with_input();
    }
})

EM_JS(void, sfdlg_js_save_dialog, (uint32_t session, const char* name_cstr, char* path_buf, int path_buf_size), {
    const err = Module.sfdlg.err;
    const name = UTF8ToString(Number(name_cstr));
    const buf = Number(path_buf);
    Module.sfdlg.save_handle = null;    // a download has no handle
    const finish = (error, fname) => {
        if (Module.sfdlg.session !== session) {
            return;
        }
        if (error === 0) {
            if ((lengthBytesUTF8(fname) + 1) > path_buf_size) {
                error = err.path_too_long;
            } else {
                stringToUTF8(fname, buf, path_buf_size);
            }
        }
        __sfdlg_emsc_dialog_done(session, error, 0);
    };
    // use save picker if available (Chromium), otherwise start a download
    const activated = !navigator.userActivation || navigator.userActivation.isActive;
    if ((typeof window.showSaveFilePicker === 'function') && activated) {
        window.showSaveFilePicker({ suggestedName: name }).then((handle) => {
            if (Module.sfdlg.session === session) {
                Module.sfdlg.save_handle = handle;
                finish(0, handle.name);
            }
        }).catch((e) => {
            if (e.name === 'AbortError') {
                finish(err.cancelled, "");
            } else {
                // e.g. cross-origin iframe SecurityError
                console.warn('sokol_filedialog.h: showSaveFilePicker() failed with', e);
                finish(0, name);
            }
        });
    } else {
        finish(0, name);
    }
})

EM_JS(void, sfdlg_js_load, (uint32_t session, void* buf_ptr, double buf_size), {
    const err = Module.sfdlg.err;
    const file = Module.sfdlg.file;
    Module.sfdlg.file = null;
    if (!file) {
        __sfdlg_emsc_io_done(session, err.not_found);
        return;
    }
    file.arrayBuffer().then((data) => {
        if (Module.sfdlg.session !== session) {
            return; // sfdlg_shutdown has freed the buffer
        }
        if (data.byteLength !== buf_size) {
            __sfdlg_emsc_io_done(session, err.read_failed);
        } else {
            HEAPU8.set(new Uint8Array(data), Number(buf_ptr));
            __sfdlg_emsc_io_done(session, 0);
        }
    }).catch((e) => {
        console.error('sokol_filedialog.h: reading', file.name, 'failed with', e);
        if (Module.sfdlg.session === session) {
            __sfdlg_emsc_io_done(session, err.read_failed);
        }
    });
})

EM_JS(void, sfdlg_js_save, (uint32_t session, const char* path_cstr, const void* data_ptr, double data_size), {
    const err = Module.sfdlg.err;
    const path = UTF8ToString(Number(path_cstr));
    const ptr = Number(data_ptr);
    const bytes = HEAPU8.slice(ptr, ptr + data_size);
    const handle = Module.sfdlg.save_handle;
    if (handle) {
        // NOTE: Chromium writes into a temporary '.crswap' file. If the
        // write fails, the stream must be aborted, otherwise the temp
        // file stays until garbage collection
        let stream = null;
        handle.createWritable().then(async (s) => {
            stream = s;
            await s.write(bytes);
            stream = null;
            await s.close();
        }).then(() => {
            if (Module.sfdlg.session === session) {
                __sfdlg_emsc_io_done(session, 0);
            }
        }).catch((e) => {
            console.error('sokol_filedialog.h: writing', path, 'failed with', e);
            if (stream) {
                stream.abort().catch(() => {});
            }
            if (Module.sfdlg.session === session) {
                __sfdlg_emsc_io_done(session, err.write_failed);
            }
        });
    } else {
        // download fallback
        const url = URL.createObjectURL(new Blob([bytes], { type: 'application/octet-stream' }));
        const a = document.createElement('a');
        a.href = url;
        a.download = path;
        a.style.display = 'none';
        document.body.appendChild(a);
        a.click();
        a.remove();
        setTimeout(() => URL.revokeObjectURL(url), 10000);
        __sfdlg_emsc_io_done(session, 0);
    }
})

EM_JS(int, sfdlg_js_quick_begin, (uint32_t slot, char* path_buf, int path_buf_size), {
    const handle = Module.sfdlg.quick_handles[slot];
    if (!handle || ((lengthBytesUTF8(handle.name) + 1) > path_buf_size)) {
        return 0;
    }
    Module.sfdlg.save_handle = handle;
    stringToUTF8(handle.name, Number(path_buf), path_buf_size);
    return 1;
})

EM_JS(void, sfdlg_js_quick_store, (uint32_t slot, int is_save), {
    Module.sfdlg.quick_handles[slot] = is_save ? Module.sfdlg.save_handle : Module.sfdlg.load_handle;
})

_SOKOL_PRIVATE void _sfdlg_emsc_setup(void) {
    sfdlg_js_setup(_sfdlg_session,
        SFDLG_ERROR_CANCELLED,
        SFDLG_ERROR_NO_USER_ACTIVATION,
        SFDLG_ERROR_PATH_TOO_LONG,
        SFDLG_ERROR_FILE_NOT_FOUND,
        SFDLG_ERROR_READ_FAILED,
        SFDLG_ERROR_WRITE_FAILED);
}

_SOKOL_PRIVATE void _sfdlg_emsc_shutdown(void) {
    sfdlg_js_shutdown();
}

_SOKOL_PRIVATE void _sfdlg_emsc_show(const _sfdlg_show_params_t* params) {
    SOKOL_ASSERT(params);
    if (params->save) {
        const char* name = params->default_name ? params->default_name : "untitled";
        sfdlg_js_save_dialog(_sfdlg_session, name, _sfdlg.op.path, SFDLG_MAX_PATH_LENGTH);
    } else {
        sfdlg_js_open_dialog(_sfdlg_session, _sfdlg.op.path, SFDLG_MAX_PATH_LENGTH);
    }
}

_SOKOL_PRIVATE void _sfdlg_emsc_poll(void) {
    // nothing to do, results come in via _sfdlg_emsc_[dialog|io]_done()
}

_SOKOL_PRIVATE void _sfdlg_emsc_load(void) {
    SOKOL_ASSERT(!_sfdlg.op.buffer.ptr && (_sfdlg.op.buffer.size == 0));
    _sfdlg.op.io_pending = true;
    if (_sfdlg_file_too_big(_sfdlg.op.file_size)) {
        _sfdlg_emsc_io_done(_sfdlg_session, SFDLG_ERROR_FILE_TOO_BIG);
        return;
    }
    _sfdlg.op.buffer = _sfdlg_malloc_range_with_terminating_zero((size_t)_sfdlg.op.file_size);
    sfdlg_js_load(_sfdlg_session, (void*)_sfdlg.op.buffer.ptr, (double)_sfdlg.op.buffer.size);
}

_SOKOL_PRIVATE void _sfdlg_emsc_save(void) {
    SOKOL_ASSERT(_sfdlg.op.buffer.ptr);
    _sfdlg.op.io_pending = true;
    sfdlg_js_save(_sfdlg_session, _sfdlg.op.path, _sfdlg.op.buffer.ptr, (double)_sfdlg.op.buffer.size);
}

_SOKOL_PRIVATE bool _sfdlg_emsc_quick_begin(uint32_t quick_slot) {
    return 0 != sfdlg_js_quick_begin(quick_slot, _sfdlg.op.path, SFDLG_MAX_PATH_LENGTH);
}

_SOKOL_PRIVATE void _sfdlg_emsc_quick_store(uint32_t quick_slot) {
    sfdlg_js_quick_store(quick_slot, _sfdlg.op.is_save ? 1 : 0);
}
#endif // emscripten

// >>posix
#if defined(_SFDLG_POSIX)
_SOKOL_PRIVATE sfdlg_error_t _sfdlg_posix_open_error(sfdlg_error_t other) {
    if ((errno == ENOENT) || (errno == ENOTDIR)) {
        return SFDLG_ERROR_FILE_NOT_FOUND;
    }
    return other;
}

_SOKOL_PRIVATE sfdlg_error_t _sfdlg_posix_read_file(int fd, size_t file_size, sfdlg_range_t* out_data) {
    *out_data = _sfdlg_malloc_range_with_terminating_zero(file_size);
    uint8_t* dst = (uint8_t*)out_data->ptr;
    // read in a loop because various platforms have read size limitations
    size_t remaining = out_data->size;
    while (remaining > 0) {
        const size_t chunk_size = (remaining > _SFDLG_IO_CHUNK_SIZE) ? _SFDLG_IO_CHUNK_SIZE : remaining;
        const ssize_t bytes_read = read(fd, dst, chunk_size);
        if (bytes_read <= 0) {
            return SFDLG_ERROR_READ_FAILED;
        }
        dst += bytes_read;
        remaining -= (size_t)bytes_read;
    }
    return SFDLG_ERROR_NONE;
}

_SOKOL_PRIVATE sfdlg_error_t _sfdlg_posix_load(const char* path, sfdlg_range_t* out_data) {
    SOKOL_ASSERT(path);
    SOKOL_ASSERT(out_data && (0 == out_data->ptr) && (0 == out_data->size));
    // only accept regular files
    struct stat st;
    if (0 != stat(path, &st)) {
        return _sfdlg_posix_open_error(SFDLG_ERROR_READ_FAILED);
    }
    if (!S_ISREG(st.st_mode)) {
        return SFDLG_ERROR_READ_FAILED;
    }
    if (_sfdlg_file_too_big((uint64_t)st.st_size)) {
        return SFDLG_ERROR_FILE_TOO_BIG;
    }
    const int fd = open(path, O_RDONLY | O_CLOEXEC);
    if (fd < 0) {
        return _sfdlg_posix_open_error(SFDLG_ERROR_READ_FAILED);
    }
    const sfdlg_error_t err = _sfdlg_posix_read_file(fd, (size_t)st.st_size, out_data);
    close(fd);
    if (err != SFDLG_ERROR_NONE) {
        _sfdlg_free_range(out_data);
    }
    return err;
}

_SOKOL_PRIVATE sfdlg_error_t _sfdlg_posix_write_file(int fd, sfdlg_range_t data) {
    const uint8_t* src = (const uint8_t*)data.ptr;
    size_t remaining = data.size;
    while (remaining > 0) {
        const size_t chunk_size = (remaining > _SFDLG_IO_CHUNK_SIZE) ? _SFDLG_IO_CHUNK_SIZE : remaining;
        const ssize_t bytes_written = write(fd, src, chunk_size);
        if (bytes_written <= 0) {
            return SFDLG_ERROR_WRITE_FAILED;
        }
        src += bytes_written;
        remaining -= (size_t)bytes_written;
    }
    return SFDLG_ERROR_NONE;
}

_SOKOL_PRIVATE sfdlg_error_t _sfdlg_posix_save(const char* path, sfdlg_range_t data) {
    SOKOL_ASSERT(path);
    SOKOL_ASSERT(data.ptr);
    // if the file exists it must be a regular file (otherwise open creates the file)
    struct stat st;
    if (0 == stat(path, &st)) {
        if (!S_ISREG(st.st_mode)) {
            return SFDLG_ERROR_WRITE_FAILED;
        }
    }
    const int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0666);
    if (fd < 0) {
        return SFDLG_ERROR_WRITE_FAILED;
    }
    sfdlg_error_t err = _sfdlg_posix_write_file(fd, data);
    if (0 != close(fd)) {
        err = SFDLG_ERROR_WRITE_FAILED;
    }
    return err;
}
#endif // posix

_SOKOL_PRIVATE void _sfdlg_setup(void) {
    #if defined(_SFDLG_MACOS)
    _sfdlg_macos_setup();
    #elif defined(_SFDLG_WINDOWS)
    _sfdlg_win32_setup();
    #elif defined(_SFDLG_LINUX)
    _sfdlg_linux_setup();
    #elif defined(_SFDLG_EMSCRIPTEN)
    _sfdlg_emsc_setup();
    #else
    _sfdlg_dummy_setup();
    #endif
}

_SOKOL_PRIVATE void _sfdlg_shutdown(void) {
    #if defined(_SFDLG_MACOS)
    _sfdlg_macos_shutdown();
    #elif defined(_SFDLG_WINDOWS)
    _sfdlg_win32_shutdown();
    #elif defined(_SFDLG_LINUX)
    _sfdlg_linux_shutdown();
    #elif defined(_SFDLG_EMSCRIPTEN)
    _sfdlg_emsc_shutdown();
    #else
    _sfdlg_dummy_shutdown();
    #endif
}

_SOKOL_PRIVATE void _sfdlg_show(const _sfdlg_show_params_t* params) {
    #if defined(_SFDLG_MACOS)
    _sfdlg_macos_show(params);
    #elif defined(_SFDLG_WINDOWS)
    _sfdlg_win32_show(params);
    #elif defined(_SFDLG_LINUX)
    _sfdlg_linux_show(params);
    #elif defined(_SFDLG_EMSCRIPTEN)
    _sfdlg_emsc_show(params);
    #else
    _sfdlg_dummy_show(params);
    #endif
}

_SOKOL_PRIVATE void _sfdlg_poll(void) {
    #if defined(_SFDLG_MACOS)
    _sfdlg_macos_poll();
    #elif defined(_SFDLG_WINDOWS)
    _sfdlg_win32_poll();
    #elif defined(_SFDLG_LINUX)
    _sfdlg_linux_poll();
    #elif defined(_SFDLG_EMSCRIPTEN)
    _sfdlg_emsc_poll();
    #else
    _sfdlg_dummy_poll();
    #endif
}

_SOKOL_PRIVATE bool _sfdlg_quick_begin(uint32_t quick_slot) {
    SOKOL_ASSERT(quick_slot < SFDLG_NUM_QUICKSLOTS);
    #if defined(_SFDLG_EMSCRIPTEN)
    return _sfdlg_emsc_quick_begin(quick_slot);
    #else
    return _sfdlg_native_quick_begin(quick_slot);
    #endif
}

_SOKOL_PRIVATE void _sfdlg_quick_store(uint32_t quick_slot) {
    SOKOL_ASSERT(quick_slot < SFDLG_NUM_QUICKSLOTS);
    #if defined(_SFDLG_EMSCRIPTEN)
    _sfdlg_emsc_quick_store(quick_slot);
    #else
    _sfdlg_native_quick_store(quick_slot);
    #endif
}

_SOKOL_PRIVATE void _sfdlg_finish(sfdlg_error_t error) {
    const bool failed = SFDLG_ERROR_NONE != error;
    if (!failed && _sfdlg_quick_valid(_sfdlg.op.quick_slot)) {
        _sfdlg_quick_store(_sfdlg.op.quick_slot);
    }
    _sfdlg.in_callback = true;
    if (_sfdlg.op.is_save) {
        if (_sfdlg.op.save_callback) {
            sfdlg_save_response_t resp;
            _sfdlg_clear(&resp, sizeof(resp));
            resp.success = !failed;
            resp.failed = failed;
            resp.cancelled = (error == SFDLG_ERROR_CANCELLED);
            resp.error_code = error;
            resp.path = _sfdlg.op.path;
            resp.user_data = _sfdlg.op.user_data;
            _sfdlg.op.save_callback(&resp);
        }
    } else {
        SOKOL_ASSERT(_sfdlg.op.load_callback);
        sfdlg_load_response_t resp;
        _sfdlg_clear(&resp, sizeof(resp));
        resp.success = !failed;
        resp.failed = failed;
        resp.cancelled = (error == SFDLG_ERROR_CANCELLED);
        resp.error_code = error;
        resp.path = _sfdlg.op.path;
        if (!failed) {
            // NOTE: file may be empty (size == 0)
            SOKOL_ASSERT(_sfdlg.op.buffer.ptr);
            resp.data.ptr = _sfdlg.op.buffer.ptr;
            resp.data.size = _sfdlg.op.buffer.size;
        }
        resp.user_data = _sfdlg.op.user_data;
        _sfdlg.op.load_callback(&resp);
    }
    _sfdlg.in_callback = false;
    _sfdlg_free_range(&_sfdlg.op.buffer);
    _sfdlg_clear(&_sfdlg.op, sizeof(_sfdlg.op));
}

_SOKOL_PRIVATE bool _sfdlg_begin(bool is_save) {
    SOKOL_ASSERT(!_sfdlg.in_callback);
    if (_sfdlg.op.active) {
        _SFDLG_WARN(BUSY);
        return false;
    }
    SOKOL_ASSERT(0 == _sfdlg.op.buffer.ptr);
    _sfdlg_clear(&_sfdlg.op, sizeof(_sfdlg.op));
    _sfdlg.op.active = true;
    _sfdlg.op.is_save = is_save;
    return true;
}

_SOKOL_PRIVATE void _sfdlg_start_save(void) {
    SOKOL_ASSERT(_sfdlg.op.buffer.ptr);
    #if defined(_SFDLG_EMSCRIPTEN)
        _sfdlg_emsc_save();
    #elif defined(_SFDLG_WINDOWS)
        _sfdlg_finish(_sfdlg_win32_save(_sfdlg.op.path, _sfdlg.op.buffer));
    #elif defined(_SFDLG_POSIX)
        _sfdlg_finish(_sfdlg_posix_save(_sfdlg.op.path, _sfdlg.op.buffer));
    #else
        _sfdlg_finish(SFDLG_ERROR_NOT_SUPPORTED);
    #endif
}

_SOKOL_PRIVATE void _sfdlg_start_load(void) {
    SOKOL_ASSERT(!_sfdlg.op.buffer.ptr && (_sfdlg.op.buffer.size == 0));
    #if defined(_SFDLG_EMSCRIPTEN)
        _sfdlg_emsc_load();
    #elif defined(_SFDLG_WINDOWS)
        _sfdlg_finish(_sfdlg_win32_load(_sfdlg.op.path, &_sfdlg.op.buffer));
    #elif defined(_SFDLG_POSIX)
        _sfdlg_finish(_sfdlg_posix_load(_sfdlg.op.path, &_sfdlg.op.buffer));
    #else
        _sfdlg_finish(SFDLG_ERROR_NOT_SUPPORTED);
    #endif
}

// >>public
SOKOL_API_IMPL void sfdlg_setup(const sfdlg_desc_t* desc) {
    SOKOL_ASSERT(!_sfdlg_valid());
    SOKOL_ASSERT(desc);
    SOKOL_ASSERT((desc->allocator.alloc_fn && desc->allocator.free_fn) || (!desc->allocator.alloc_fn && !desc->allocator.free_fn));
    _sfdlg_bump_session();
    _SFDLG_CLEAR_ARC_STRUCT(_sfdlg_t, _sfdlg);
    _sfdlg.init_tag = _SFDLG_INIT_TAG;
    _sfdlg.desc = *desc;
    _sfdlg_setup();
}

SOKOL_API_IMPL void sfdlg_shutdown(void) {
    SOKOL_ASSERT(_sfdlg_valid());
    SOKOL_ASSERT(!_sfdlg.in_callback);
    _sfdlg.in_shutdown = true;
    _sfdlg_shutdown();
    if (_sfdlg.op.active) {
        _sfdlg_finish(SFDLG_ERROR_CANCELLED);
    }
    _SFDLG_CLEAR_ARC_STRUCT(_sfdlg_t, _sfdlg);
}

SOKOL_API_IMPL bool sfdlg_isvalid(void) {
    return _sfdlg_valid();
}

SOKOL_API_IMPL bool sfdlg_busy(void) {
    SOKOL_ASSERT(_sfdlg_valid());
    return _sfdlg.op.active;
}

SOKOL_API_IMPL bool sfdlg_load(const sfdlg_load_desc_t* desc) {
    SOKOL_ASSERT(_sfdlg_valid());
    SOKOL_ASSERT(!_sfdlg.in_callback);
    SOKOL_ASSERT(desc);
    SOKOL_ASSERT(desc->callback);
    if (!_sfdlg_begin(false)) {
        return false;
    }
    SOKOL_ASSERT((_sfdlg.op.buffer.ptr == 0) && (_sfdlg.op.buffer.size == 0));
    _sfdlg.op.max_size = _sfdlg_def(desc->max_size, _SFDLG_DEFAULT_MAX_SIZE);
    _sfdlg.op.load_callback = desc->callback;
    _sfdlg.op.user_data = desc->user_data;
    _sfdlg.op.quick_slot = desc->quick_slot;
    _sfdlg_show_params_t show_params;
    _sfdlg_clear(&show_params, sizeof(show_params));
    show_params.title = desc->title;
    show_params.default_folder = desc->default_folder;
    show_params.parent_window = desc->parent_window;
    _sfdlg_show(&show_params);
    return true;
}

SOKOL_API_IMPL bool sfdlg_save(const sfdlg_save_desc_t* desc) {
    SOKOL_ASSERT(_sfdlg_valid());
    SOKOL_ASSERT(!_sfdlg.in_callback);
    SOKOL_ASSERT(desc);
    // NOTE: we allow 'empty data' to be saved but still require a
    // valid pointer, this is not a bug or oversight
    SOKOL_ASSERT(desc->data.ptr);
    if (!_sfdlg_begin(true)) {
        return false;
    }
    SOKOL_ASSERT((_sfdlg.op.buffer.ptr == 0) && (_sfdlg.op.buffer.size == 0));
    _sfdlg.op.buffer = _sfdlg_malloc_copy(desc->data);
    _sfdlg.op.save_callback = desc->callback;
    _sfdlg.op.user_data = desc->user_data;
    _sfdlg.op.quick_slot = desc->quick_slot;
    if (desc->quick_save && _sfdlg_quick_valid(desc->quick_slot) && _sfdlg_quick_begin(desc->quick_slot)) {
        // quick-save without save dialog
        // NOTE: the actual save-operation happens in sfdlg_dowork()!
        _sfdlg_dialog_done(SFDLG_ERROR_NONE);
    } else {
        // regular save, show save dialog
        _sfdlg_show_params_t show_params;
        _sfdlg_clear(&show_params, sizeof(show_params));
        show_params.save = true;
        show_params.title = desc->title;
        show_params.default_folder = desc->default_folder;
        show_params.default_name = desc->default_name;
        show_params.parent_window = desc->parent_window;
        _sfdlg_show(&show_params);
    }
    return true;
}

SOKOL_API_IMPL void sfdlg_dowork(void) {
    SOKOL_ASSERT(_sfdlg_valid());
    SOKOL_ASSERT(!_sfdlg.in_callback);
    _sfdlg_poll();
    if (!_sfdlg.op.active) {
        return;
    }
    if (_sfdlg.op.io_pending) {
        if (_sfdlg.op.io_done) {
            _sfdlg_finish(_sfdlg.op.error);
        }
    } else if (_sfdlg.op.dialog_done) {
        if (_sfdlg.op.error != SFDLG_ERROR_NONE) {
            _sfdlg_finish(_sfdlg.op.error);
        } else if (_sfdlg.op.is_save) {
            _sfdlg_start_save();
        } else {
            _sfdlg_start_load();
        }
    }
}

#if defined(_MSC_VER)
#pragma warning(pop)
#endif
#endif // SOKOL_FILEDIALOG_IMPL
