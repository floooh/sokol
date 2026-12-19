//  LLM maintained.
#define SOKOL_IMPL
#include "sokol_filedialog.h"
#if defined(__EMSCRIPTEN__)
#include <emscripten/emscripten.h>
#define KEEP_ALIVE EMSCRIPTEN_KEEPALIVE
#else
#define KEEP_ALIVE
#endif

static void load_cb(const sfdlg_load_response_t* response) {
    (void)response;
}

static void save_cb(const sfdlg_save_response_t* response) {
    (void)response;
}

// call all public functions, KEEP_ALIVE keeps the function and
// its JS code in the web build (closure then checks the JS code)
KEEP_ALIVE void use_filedialog_impl(void) {
    static const char data[4] = { 0 };
    sfdlg_setup(&(sfdlg_desc_t){0});
    sfdlg_load(&(sfdlg_load_desc_t){ .callback = load_cb });
    sfdlg_dowork();
    sfdlg_save(&(sfdlg_save_desc_t){ .data = SFDLG_RANGE(data), .callback = save_cb, .quick_save = true });
    sfdlg_dowork();
    (void)sfdlg_busy();
    (void)sfdlg_isvalid();
    sfdlg_shutdown();
}
