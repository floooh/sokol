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
KEEP_ALIVE void use_filedialog_impl() {
    static const char data[4] = { 0 };
    sfdlg_setup(sfdlg_desc_t{});
    sfdlg_load_desc_t load_desc = {};
    load_desc.callback = load_cb;
    sfdlg_load(load_desc);
    sfdlg_dowork();
    sfdlg_save_desc_t save_desc = {};
    save_desc.data = SFDLG_RANGE(data);
    save_desc.callback = save_cb;
    save_desc.quick_save = true;
    sfdlg_save(save_desc);
    sfdlg_dowork();
    (void)sfdlg_busy();
    (void)sfdlg_isvalid();
    sfdlg_shutdown();
}
