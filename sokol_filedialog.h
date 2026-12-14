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
    SOKOL_FETCH_API_DECL        - public function declaration prefix (default: extern)
    SOKOL_API_DECL              - same as SOKOL_FETCH_API_DECL
    SOKOL_API_IMPL              - public function implementation prefix (default: -)


    FIXME FIXME FIXME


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

/*
    sfdlg_range

    Pointer/size-pair for passing memory regions into sokol-filedialog.
*/
typedef struct sfdlg_range_t {
    const void* ptr;
    size_t size;
};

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

    NOTE: the numeric values are used in the Emscripten JS code. Only
    append to the end!
*/
typedef enum sfdlg_error_t {
    SFDLG_ERROR_NONE = 0,
    SFDLG_ERROR_CANCELLED = 1,               // the user cancelled the dialog (or during sfdlg_shutdown() while dialog is open)
    SFDLG_ERROR_NOT_SUPPORTED = 2,           // no file dialog supported on this platform
    SFDLG_ERROR_NO_USER_ACTIVATION = 3,      // web load: not called from or "near" an input event
    SFDLG_ERROR_DIALOG_FAILED = 4,           // the dialog could not be shown (see log)
    SFDLG_ERROR_PATH_TOO_LONG = 5,           // see FDLG_MAX_PATH_LENGTH
    SFDLG_ERROR_FILE_NOT_FOUND = 6,          // load: the selected file doesn't exist
    SFDLG_ERROR_BUFFER_TOO_SMALL = 7,        // load: buffer too small, file_size is valid
    SFDLG_ERROR_READ_FAILED = 8,             // load: no access, not a regular file (FIFO, device), read error
    SFDLG_ERROR_WRITE_FAILED = 9,            // save: can't create or write the file, not a regular file
    SFDLG_ERROR_NO_BUFFER = 10,              // load: no buffer bound in the 'opened' callback
    _SFDLG_ERROR_FORCE_U32 = 0x7FFFFFFF
} sfdlg_error_t;

/*
    sdlg_load_desc_t

    FIXME FIXME FIXME
*/
typedef struct sfdlg_load_desc_t {
    const char* title;          // optional
    const char* default_folder; // optional, absolute or relative to the current directory (ignored on the web)
    const void* parent_window;  // optional: NSWindow*, HWND or X11 Window (get with sapp_window_handle())
    sfdlg_range_t buffer;       // optional, else bind a buffer in the 'opened' callback,
                                // must stay valid until the 'finished' callback
    void (*callback)(const sfdlg_load_response_t* response);    // required
    void* user_data;            // optional
} sfdlg_load_desc_t;

/*
    sfdlg_load_response_t

    FIXME FIXME FIXME
*/
typedef struct sfdlg_load_response_t {
    bool opened;                // file selected and .file_size is valid
    bool loaded;                // the data is loaded (always set together with .finished)
    bool finished;              // the last callback of this operation
    bool failed;                // .error_code != FDLG_ERROR_NONE (always set together with .finished)
    bool cancelled;             // dialog cancelled or fdlg_shutdown() (always set together with .failed)
    sfdlg_error_t error_code;   // detailed error code when .failed is true
    const char* path;           // UTF-8 path (web: file name), only valid inside the callback
    uint64_t file_size;         // valid from 'opened' on, also for FDLG_ERROR_BUFFER_TOO_SMALL
    sfdlg_range_t data;         // the loaded data (data.ptr == buffer.ptr)
    sfdlg_range_t buffer;       // the buffer from the desc or fdlg_bind_buffer()
    void* user_data;            // optional user data
} sfdlg_load_response_t;

/*
    sfdlg_save_desc_t

    FIXME FIXME FIXME
*/
typedef struct sfdlg_save_desc_t {
    const char* title;          // optional
    const char* default_folder; // optional, absolute or relative to the current directory (ignored on the web), see FOLDERS
    const char* default_name;   // optional (web: the suggested or download name, default 'untitled')
    const void* parent_window;  // optional: NSWindow*, HWND or X11 Window (get with sapp_window_handle())
    bool last_file;             // quick-save: no dialog if there is a last loaded/saved file
    sfdlg_range_t data;          // must stay valid until the callback is called
    void (*callback)(const sfdlg_save_response_t* response);    // required
    void* user_data;            // optional user data
} sfdlg_save_desc_t;

/*
    sfdlg_save_response_t

    FIXME FIXME FIXME
*/
typedef struct sfdlg_save_response_t {
    bool saved;                 // the data was successfully written
    bool failed;                // .error_code != FDLG_ERROR_NONE (also when cancelled)
    bool cancelled;             // dialog cancelled or sfdlg_shutdown() (always set together with .failed)
    sfdlg_error_t error_code;    // detailed error code when .failed is true
    const char* path;           // UTF-8 path (web: file name), only valid inside the callback
    size_t size;                // number of bytes written
    void* user_data;            // optional user data
} sfdlg_save_response_t;

/*
    sfdlg_log_item_t

    Log items are defined in an X-Macro and expanded to an enum
    sfdlg_log_item, and in debug mode only to corresponding strings.

    Used as parameter in the logging callback
*/
#define SFDLG_LOG_ITEMS \
    _SFDLG_LOGITEM_XMACRO(OK, "Ok") \
    _SFDLG_LOGITEM_XMACRO(BUSY, "sfdlg_load()/sfdlg_save(): another operation is in progress") \
    _SFDLG_LOGITEM_XMACRO(CALLED_IN_CALLBACK, "only sfdlg_isvalid(), sfdlg_busy() and sfdlg_bind_buffer() may be called inside a callback") \
    _SFDLG_LOGITEM_XMACRO(BIND_BUFFER_NOT_IN_OPENED_CALLBACK, "sfdlg_bind_buffer() must be called inside the 'opened' load callback") \
    _SFDLG_LOGITEM_XMACRO(PATH_TOO_LONG, "path is too long (see SFDLG_MAX_PATH_LENGTH)") \
    _SFDLG_LOGITEM_XMACRO(NOT_SUPPORTED, "file dialogs are not supported on this platform") \
    _SFDLG_LOGITEM_XMACRO(WEB_NO_USER_ACTIVATION, "sfdlg_load() must be called from (or shortly after) an input event on the web") \
    _SFDLG_LOGITEM_XMACRO(WIN32_TITLE_TOO_LONG, "dialog title too long (max 255 UTF-16 code units)") \
    _SFDLG_LOGITEM_XMACRO(WIN32_CREATE_THREAD_FAILED, "CreateThread() for the dialog thread failed") \
    _SFDLG_LOGITEM_XMACRO(WIN32_SHUTDOWN_TIMEOUT, "dialog thread did not end in sfdlg_shutdown()") \
    _SFDLG_LOGITEM_XMACRO(LINUX_ARGS_TOO_LONG, "zenity/kdialog command line too long (title or default path)") \
    _SFDLG_LOGITEM_XMACRO(LINUX_NO_DIALOG_TOOL, "neither zenity nor kdialog could be started") \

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
        uint32_t line_nr,               // line number in sokol_fetch.h
        const char* filename_or_null,   // source filename, may be nullptr in release mode
        void* user_data);
    void* user_data;
} sfdlg_logger_t;

/*
    sfdlg_desc_t

    FIXME FIXME FIXME
*/
typedef struct sfdlg_desc_t {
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
// call inside 'opened' load callback to bind buffer to load into
SOKOL_FILEDIALOG_API_DECL void sfdlg_bind_buffer(fdlg_range_t buffer);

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
#define SOKOL_FILEDIALOG_INCLUDED (1)

#define _SFDLG_MAX_PATH_LENGTH (4096)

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


#endif // SOKOL_FILEDIALOG_IMPL
