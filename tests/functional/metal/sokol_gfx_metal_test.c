//------------------------------------------------------------------------------
//  LLM maintained.
//
//  sokol_gfx_metal_test.c
//  Tests for the sokol_gfx.h Metal backend, run against the Metal mock library
//  in tests/mocks/metal. The tests aim for code coverage of the _sg_mtl_*
//  functions, assertions concentrate on the observable Metal API effects.
//
//  Rough coverage map (referenced sokol_gfx.h symbol on the right):
//    - backend setup, caps, storage mode   _sg_mtl_setup_backend / _sg_mtl_init_caps
//    - resource pool and deferred release  _sg_mtl_add_resource / _sg_mtl_release_resource
//    - buffer creation and updates         _sg_mtl_create_buffer / _sg_mtl_write_buffer_*
//    - buffer usage combinations           _sg_mtl_buffer_resource_options
//    - managed storage flush               _sg_mtl_commit_buffer_write_range
//    - image creation and updates          _sg_mtl_create_image / _sg_mtl_write_miplevel_data
//    - buffer and image copies             _sg_mtl_copy_buffer_to_buffer / _sg_mtl_copy_buffer_to_image
//    - blit encoder lifetime               _sg_mtl_acquire_blit_cmd_encoder / _sg_mtl_finish_blit_cmd_encoder
//    - pixel format mapping                _sg_mtl_pixel_format / _sg_mtl_texture_type
//    - sampler creation                    _sg_mtl_create_sampler / _sg_mtl_address_mode / ...
//    - shader creation                     _sg_mtl_create_shader / _sg_mtl_compile_library
//    - MSL bind slot ranges                _sg_mtl_ensure_msl_bindslot_ranges
//    - render pipeline creation            _sg_mtl_create_pipeline / _sg_mtl_vertex_format / ...
//    - compute pipeline creation           _sg_mtl_create_pipeline
//    - texture views                       _sg_mtl_create_view
//    - swapchain and offscreen passes      _sg_mtl_begin_pass / _sg_mtl_begin_render_pass
//    - compute passes                      _sg_mtl_begin_compute_pass
//    - render state                        _sg_mtl_apply_viewport / _sg_mtl_apply_scissor_rect
//    - resource bindings                   _sg_mtl_apply_pipeline / _sg_mtl_apply_bindings
//    - dynamic stencil ref, blend color    _sg_mtl_apply_stencil_ref / _sg_mtl_apply_blend_color
//    - uniform updates                     _sg_mtl_apply_uniforms / _sg_mtl_bind_uniform_buffers
//    - draws and dispatches                _sg_mtl_draw_ex / _sg_mtl_dispatch
//    - indirect draws and dispatches       _sg_mtl_draw_indirect / _sg_mtl_dispatch_indirect
//    - debug groups                        _sg_mtl_push_debug_group / _sg_mtl_pop_debug_group
//    - frame end and garbage collection    _sg_mtl_commit / _sg_mtl_garbage_collect
//    - CPU/GPU hazards (issue #1675)       _sg_mtl_acquire_cmd_buffer / _sg_mtl_commit
//
//  All tests run with deferred command buffer completion: a committed command
//  buffer stays in flight until sokol-gfx waits on the inflight-frame semaphore.
//  teardown() fails a test if the mock saw a CPU write to, or a release of, a
//  resource which an in-flight command buffer uses.
//------------------------------------------------------------------------------
#define SOKOL_IMPL
#include "metal_mock.h"
#include "sokol_gfx.h"
#include "utest.h"
#include <stdio.h>
#include <string.h>

#define T(b) EXPECT_TRUE(b)
// debug labels are only set in debug builds
#if defined(SOKOL_DEBUG)
#define T_LABEL(v, s) T(0 == strcmp(v, s))
#else
#define T_LABEL(v, s) do { (void)(v); (void)(s); } while (0)
#endif

// Metal vertex buffer bind slots start after the uniform- and storage-buffer slots
#define MTL_VB_SLOT(n) (23 + (n))

// the storage mode bits of MTLResourceOptions (MTLResourceStorageModeShared is 0)
#define MTL_STORAGE_MODE_MASK ((MTLResourceOptions)0xF0)

//== test harness ==============================================================
#define MAX_LOG_ITEMS (64)
static sg_log_item log_items[MAX_LOG_ITEMS];
static int num_log_items;

static void reset_log(void) {
    num_log_items = 0;
    memset(log_items, 0, sizeof(log_items));
}

static void capture_log(const char* tag, uint32_t log_level, uint32_t log_item_id, const char* msg, uint32_t line_nr, const char* file, void* user_data) {
    (void)tag; (void)log_level; (void)msg; (void)line_nr; (void)file; (void)user_data;
    if (num_log_items < MAX_LOG_ITEMS) {
        log_items[num_log_items++] = (sg_log_item)log_item_id;
    }
}

static bool logged(sg_log_item item) {
    for (int i = 0; i < num_log_items; i++) {
        if (log_items[i] == item) {
            return true;
        }
    }
    return false;
}

typedef struct {
    bool non_apple_gpu;             // let supportsFamily:MTLGPUFamilyApple1 return NO
    bool no_border_color;           // let all border-color families return NO
    bool force_managed_storage_mode;
    bool disable_validation;
    bool retained_cmd_buffer;
    bool sync_completion;           // complete command buffers in -commit
} setup_desc_t;

static void setup_with(setup_desc_t s) {
    reset_log();
    metal_mock_setup();
    metal_mock_set_deferred_completion(!s.sync_completion);
    if (s.non_apple_gpu) {
        metal_mock_set_supports_family(MTLGPUFamilyApple1, false);
    }
    if (s.no_border_color) {
        metal_mock_set_supports_family(MTLGPUFamilyApple7, false);
        metal_mock_set_supports_family(MTLGPUFamilyMac2, false);
        metal_mock_set_supports_family(MTLGPUFamilyMetal3, false);
    }
    sg_setup(&(sg_desc){
        .environment.metal.device = metal_mock_device(),
        .metal = {
            .force_managed_storage_mode = s.force_managed_storage_mode,
            .use_command_buffer_with_retained_references = s.retained_cmd_buffer,
        },
        .disable_validation = s.disable_validation,
        .logger.func = capture_log,
    });
}

static void setup(void) {
    setup_with((setup_desc_t){0});
}

static void print_hazards(void) {
    for (int i = 0; i < metal_mock_num_hazards(); i++) {
        const metal_mock_hazard_t* h = metal_mock_hazard(i);
        if (h) {
            fprintf(stderr, "  hazard: %s, func: %s, label: '%s'\n",
                metal_mock_hazard_kind_name(h->kind),
                metal_mock_func_name(h->func),
                h->label);
        }
    }
}

// teardown() and teardown_after_shutdown() are macros so the checks can
// report through utest
#define teardown() teardown_impl(utest_result)
#define teardown_after_shutdown() teardown_after_shutdown_impl(utest_result)

// for tests which call sg_shutdown() themselves
static void teardown_after_shutdown_impl(int* utest_result) {
    // a truncated call log makes the call counts of a test meaningless
    T(!metal_mock_call_log_overflow());
    // no CPU write to or release of a resource which the GPU still uses
    print_hazards();
    T(metal_mock_num_hazards() == 0);
    // no wait on the inflight-frame semaphore which never returns
    T(metal_mock_num_deadlocks() == 0);
    // sokol-gfx must return the device with the refcount it got it with,
    // the mock owns the only other reference
    T(metal_mock_retain_count(metal_mock_device()) == 1);
    metal_mock_drain_pool();
    metal_mock_shutdown();
}

static void teardown_impl(int* utest_result) {
    // completion handlers of uncommitted command buffers must run, otherwise
    // sg_shutdown() blocks forever on the inflight-frame semaphore
    metal_mock_complete_pending();
    sg_shutdown();
    teardown_after_shutdown_impl(utest_result);
}

//== helpers ===================================================================
static uint8_t scratch[64 * 64 * 16];

typedef struct {
    int width, height, sample_count;
    sg_pixel_format depth_format;
    const void* drawable;
    const void* depth_tex;
    const void* msaa_tex;
} swapchain_t;

static swapchain_t make_swapchain(int w, int h, int sample_count, bool with_depth) {
    swapchain_t sc = {
        .width = w,
        .height = h,
        .sample_count = sample_count,
        .depth_format = with_depth ? SG_PIXELFORMAT_DEPTH_STENCIL : SG_PIXELFORMAT_NONE,
        .drawable = metal_mock_create_drawable(w, h, MTLPixelFormatBGRA8Unorm),
    };
    if (with_depth) {
        sc.depth_tex = metal_mock_create_texture(w, h, MTLPixelFormatDepth32Float_Stencil8, sample_count);
    }
    if (sample_count > 1) {
        sc.msaa_tex = metal_mock_create_texture(w, h, MTLPixelFormatBGRA8Unorm, sample_count);
    }
    return sc;
}

static void discard_swapchain(swapchain_t* sc) {
    if (sc->drawable) { metal_mock_release(sc->drawable); }
    if (sc->depth_tex) { metal_mock_release(sc->depth_tex); }
    if (sc->msaa_tex) { metal_mock_release(sc->msaa_tex); }
    memset(sc, 0, sizeof(*sc));
}

static sg_swapchain swapchain(const swapchain_t* sc) {
    return (sg_swapchain){
        .width = sc->width,
        .height = sc->height,
        .sample_count = sc->sample_count,
        .color_format = SG_PIXELFORMAT_BGRA8,
        .depth_format = sc->depth_format,
        .metal = {
            .current_drawable = sc->drawable,
            .depth_stencil_texture = sc->depth_tex,
            .msaa_color_texture = sc->msaa_tex,
        },
    };
}

static sg_shader make_shader(void) {
    return sg_make_shader(&(sg_shader_desc){
        .vertex_func.source = "vs_source",
        .fragment_func.source = "fs_source",
        .label = "shd",
    });
}

static sg_shader make_compute_shader(void) {
    return sg_make_shader(&(sg_shader_desc){
        .compute_func.source = "cs_source",
        .mtl_threads_per_threadgroup = { .x = 32, .y = 1, .z = 1 },
        .label = "cs",
    });
}

// minimal pipeline matching the default swapchain (BGRA8 + depth-stencil)
static sg_pipeline make_pipeline(sg_shader shd) {
    return sg_make_pipeline(&(sg_pipeline_desc){
        .shader = shd,
        .layout.attrs[0].format = SG_VERTEXFORMAT_FLOAT3,
        .depth.pixel_format = SG_PIXELFORMAT_DEPTH_STENCIL,
        .colors[0].pixel_format = SG_PIXELFORMAT_BGRA8,
        .label = "pip",
    });
}

static sg_buffer make_vbuf(void) {
    return sg_make_buffer(&(sg_buffer_desc){
        .usage.vertex_buffer = true,
        .data = { .ptr = scratch, .size = 128 },
        .label = "vbuf",
    });
}

static sg_image make_2d_image(void) {
    return sg_make_image(&(sg_image_desc){
        .width = 16,
        .height = 16,
        .pixel_format = SG_PIXELFORMAT_RGBA8,
        .data = { .ptr = scratch, .size = 16 * 16 * 4 },
        .label = "img",
    });
}

static sg_view make_texture_view(sg_image img) {
    return sg_make_view(&(sg_view_desc){ .texture.image = img, .label = "texview" });
}

//== backend setup, caps and storage mode ======================================
UTEST(sokol_gfx_metal, setup_shutdown) {
    setup();
    T(sg_isvalid());
    T(sg_query_backend() == SG_BACKEND_METAL_MACOS);
    // one command queue and SG_NUM_INFLIGHT_FRAMES uniform buffers
    T(metal_mock_count_calls(METAL_MOCK_FUNC_newCommandQueue) == 1);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_newBufferWithLength) == SG_NUM_INFLIGHT_FRAMES);
    T(metal_mock_num_created(METAL_MOCK_OBJ_COMMAND_QUEUE) == 1);
    teardown();
    T(!sg_isvalid());
}

UTEST(sokol_gfx_metal, init_caps) {
    setup();
    const sg_features f = sg_query_features();
    T(f.origin_top_left);
    T(f.mrt_independent_blend_state);
    T(f.mrt_independent_write_mask);
    T(f.compute);
    T(f.msaa_texture_bindings);
    T(f.draw_base_vertex);
    T(f.draw_base_instance);
    T(f.dual_source_blending);
    T(f.vertexformat_int10_n2);
    T(f.image_clamp_to_border);
    T(f.copy_buffer_to_image_relaxed_buffer_type);
    T(f.copy_buffer_to_image_relaxed_bytes_per_row);
    T(!f.separate_buffer_types);
    const sg_limits l = sg_query_limits();
    T(l.max_image_size_2d == 16384);
    T(l.max_image_size_cube == 16384);
    T(l.max_image_size_3d == 2048);
    T(l.max_image_array_layers == 2048);
    T(l.max_color_attachments == SG_MAX_COLOR_ATTACHMENTS);
    T(l.max_vertex_attrs == SG_MAX_VERTEX_ATTRIBUTES);
    T(sg_query_pixelformat(SG_PIXELFORMAT_BGRA8).render);
    T(sg_query_pixelformat(SG_PIXELFORMAT_DEPTH_STENCIL).depth);
    teardown();
}

UTEST(sokol_gfx_metal, init_caps_no_border_color) {
    setup_with((setup_desc_t){ .no_border_color = true });
    T(!sg_query_features().image_clamp_to_border);
    teardown();
}

UTEST(sokol_gfx_metal, shared_storage_mode) {
    setup();
    sg_buffer buf = sg_make_buffer(&(sg_buffer_desc){
        .usage.vertex_buffer = true,
        .data = { .ptr = scratch, .size = 64 },
    });
    T(sg_query_buffer_state(buf) == SG_RESOURCESTATE_VALID);
    metal_mock_buffer_info_t info = {0};
    T(metal_mock_buffer_info(sg_mtl_query_buffer_info(buf).buf[0], &info));
    T((info.options & MTL_STORAGE_MODE_MASK) == MTLResourceStorageModeShared);
    teardown();
}

UTEST(sokol_gfx_metal, managed_storage_mode) {
    setup_with((setup_desc_t){ .non_apple_gpu = true });
    T(metal_mock_count_calls(METAL_MOCK_FUNC_supportsFamily) > 0);
    sg_buffer buf = sg_make_buffer(&(sg_buffer_desc){
        .usage = { .vertex_buffer = true, .write_unsealed = true },
        .size = 64,
    });
    metal_mock_buffer_info_t info = {0};
    T(metal_mock_buffer_info(sg_mtl_query_buffer_info(buf).buf[0], &info));
    T((info.options & MTL_STORAGE_MODE_MASK) == MTLResourceStorageModeManaged);
    // sealing a managed buffer must flush the modified range
    sg_write_buffer_unsealed(&(sg_write_buffer_desc){
        .src.data = { .ptr = scratch, .size = 32 },
        .dst.buffer = buf,
    });
    sg_seal_buffer(buf);
    T(metal_mock_buffer_info(sg_mtl_query_buffer_info(buf).buf[0], &info));
    T(info.num_did_modify_range == 1);
    T(info.last_modified_offset == 0);
    T(info.last_modified_length == 32);
    teardown();
}

UTEST(sokol_gfx_metal, force_managed_storage_mode) {
    setup_with((setup_desc_t){ .force_managed_storage_mode = true });
    sg_buffer buf = sg_make_buffer(&(sg_buffer_desc){
        .usage = { .vertex_buffer = true, .write_transient = true },
        .size = 64,
    });
    metal_mock_buffer_info_t info = {0};
    T(metal_mock_buffer_info(sg_mtl_query_buffer_info(buf).buf[0], &info));
    T((info.options & MTL_STORAGE_MODE_MASK) == MTLResourceStorageModeManaged);
    teardown();
}

//== buffers ===================================================================
UTEST(sokol_gfx_metal, create_buffer_with_data) {
    setup();
    sg_buffer buf = sg_make_buffer(&(sg_buffer_desc){
        .usage.vertex_buffer = true,
        .data = { .ptr = scratch, .size = 128 },
        .label = "immutable-buf",
    });
    T(sg_query_buffer_state(buf) == SG_RESOURCESTATE_VALID);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_newBufferWithBytes) == 1);
    metal_mock_buffer_info_t info = {0};
    T(metal_mock_buffer_info(sg_mtl_query_buffer_info(buf).buf[0], &info));
    T(info.with_bytes);
    T(info.length == 128);
    T_LABEL(info.label, "immutable-buf.0");
    teardown();
}

UTEST(sokol_gfx_metal, create_buffer_without_data) {
    setup();
    const int num_before = metal_mock_count_calls(METAL_MOCK_FUNC_newBufferWithLength);
    sg_buffer buf = sg_make_buffer(&(sg_buffer_desc){
        .usage = { .vertex_buffer = true, .write_transient = true },
        .size = 256,
    });
    T(sg_query_buffer_state(buf) == SG_RESOURCESTATE_VALID);
    // write-transient buffers have one MTLBuffer per inflight frame
    T(metal_mock_count_calls(METAL_MOCK_FUNC_newBufferWithLength) == (num_before + SG_NUM_INFLIGHT_FRAMES));
    metal_mock_buffer_info_t info = {0};
    T(metal_mock_buffer_info(sg_mtl_query_buffer_info(buf).buf[0], &info));
    T(!info.with_bytes);
    T(info.length == 256);
    T((info.options & MTLResourceCPUCacheModeWriteCombined) == MTLResourceCPUCacheModeWriteCombined);
    teardown();
}

UTEST(sokol_gfx_metal, create_buffer_injected) {
    setup();
    sg_buffer src = sg_make_buffer(&(sg_buffer_desc){
        .usage.vertex_buffer = true,
        .data = { .ptr = scratch, .size = 64 },
    });
    const void* mtl_buf = sg_mtl_query_buffer_info(src).buf[0];
    const int rc = metal_mock_retain_count(mtl_buf);
    metal_mock_clear_calls();
    sg_buffer buf = sg_make_buffer(&(sg_buffer_desc){
        .usage.vertex_buffer = true,
        .size = 64,
        .mtl_buffer = mtl_buf,
    });
    T(sg_query_buffer_state(buf) == SG_RESOURCESTATE_VALID);
    T(sg_mtl_query_buffer_info(buf).buf[0] == mtl_buf);
    // sokol-gfx must retain the injected buffer instead of taking the reference
    // of the caller
    T(metal_mock_retain_count(mtl_buf) == (rc + 1));
    // no new MTLBuffer is created for the injected slot
    T(metal_mock_count_calls(METAL_MOCK_FUNC_newBufferWithBytes) == 0);
    sg_destroy_buffer(buf);
    teardown();
}

UTEST(sokol_gfx_metal, create_image_injected) {
    setup();
    const void* mtl_tex = metal_mock_create_texture(16, 16, MTLPixelFormatRGBA8Unorm, 1);
    metal_mock_clear_calls();
    sg_image img = sg_make_image(&(sg_image_desc){
        .width = 16,
        .height = 16,
        .pixel_format = SG_PIXELFORMAT_RGBA8,
        .mtl_texture = mtl_tex,
    });
    T(sg_query_image_state(img) == SG_RESOURCESTATE_VALID);
    // sokol-gfx must retain the injected texture instead of taking the
    // reference of the caller, so the test can drop its own reference
    T(metal_mock_retain_count(mtl_tex) == 2);
    metal_mock_release(mtl_tex);
    T(sg_mtl_query_image_info(img).tex[0] == mtl_tex);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_newTextureWithDescriptor) == 0);
    sg_destroy_image(img);
    teardown();
}

UTEST(sokol_gfx_metal, create_sampler_injected) {
    setup();
    sg_sampler src = sg_make_sampler(&(sg_sampler_desc){0});
    const void* mtl_smp = sg_mtl_query_sampler_info(src).smp;
    const int rc = metal_mock_retain_count(mtl_smp);
    metal_mock_clear_calls();
    sg_sampler smp = sg_make_sampler(&(sg_sampler_desc){ .mtl_sampler = mtl_smp });
    T(sg_query_sampler_state(smp) == SG_RESOURCESTATE_VALID);
    T(sg_mtl_query_sampler_info(smp).smp == mtl_smp);
    // sokol-gfx must retain the injected sampler instead of taking the
    // reference of the caller
    T(metal_mock_retain_count(mtl_smp) == (rc + 1));
    T(metal_mock_count_calls(METAL_MOCK_FUNC_newSamplerStateWithDescriptor) == 0);
    sg_destroy_sampler(smp);
    teardown();
}

UTEST(sokol_gfx_metal, create_buffer_failed) {
    setup();
    metal_mock_fail_next(METAL_MOCK_OBJ_BUFFER, 1);
    sg_buffer buf = sg_make_buffer(&(sg_buffer_desc){
        .usage.vertex_buffer = true,
        .data = { .ptr = scratch, .size = 64 },
    });
    T(sg_query_buffer_state(buf) == SG_RESOURCESTATE_FAILED);
    T(logged(SG_LOGITEM_METAL_CREATE_BUFFER_FAILED));
    teardown();
}

UTEST(sokol_gfx_metal, write_buffer_transient) {
    setup();
    sg_buffer buf = sg_make_buffer(&(sg_buffer_desc){
        .usage = { .vertex_buffer = true, .write_transient = true },
        .size = 256,
    });
    metal_mock_clear_calls();
    sg_write_buffer_transient(&(sg_write_buffer_desc){
        .src.data = { .ptr = scratch, .size = 64 },
        .dst = { .buffer = buf, .offset = 0 },
        .size = 64,
    });
    T(metal_mock_count_calls(METAL_MOCK_FUNC_contents) == 1);
    teardown();
}

UTEST(sokol_gfx_metal, write_buffer_unsealed) {
    setup_with((setup_desc_t){ .non_apple_gpu = true });
    sg_buffer buf = sg_make_buffer(&(sg_buffer_desc){
        .usage = { .vertex_buffer = true, .write_unsealed = true },
        .size = 256,
    });
    const void* mtl_buf = sg_mtl_query_buffer_info(buf).buf[0];
    metal_mock_clear_calls();
    sg_write_buffer_unsealed(&(sg_write_buffer_desc){
        .src.data = { .ptr = scratch, .size = 64 },
        .dst = { .buffer = buf, .offset = 128 },
        .size = 64,
    });
    metal_mock_buffer_info_t info = {0};
    T(metal_mock_buffer_info(mtl_buf, &info));
    T(info.num_did_modify_range == 0);
    // sealing flushes the recorded dirty range
    sg_seal_buffer(buf);
    T(sg_query_buffer_state(buf) == SG_RESOURCESTATE_VALID);
    T(metal_mock_buffer_info(mtl_buf, &info));
    T(info.num_did_modify_range == 1);
    // the flushed range must cover the written range. It is intentionally not
    // checked for an exact match: the unsealed path leaves write_range.start at
    // 0, so the flush is a superset of the written range. That is correct, just
    // more work for managed storage, so don't tighten this check.
    T(info.last_modified_offset <= 128);
    T((info.last_modified_offset + info.last_modified_length) >= 192);
    teardown();
}

UTEST(sokol_gfx_metal, discard_buffer_deferred_release) {
    setup();
    sg_buffer buf = make_vbuf();
    T(metal_mock_live_objects(METAL_MOCK_OBJ_BUFFER) > SG_NUM_INFLIGHT_FRAMES);
    sg_destroy_buffer(buf);
    teardown();
    // everything is force-collected in _sg_mtl_discard_backend
    T(metal_mock_live_objects(METAL_MOCK_OBJ_BUFFER) == 0);
}

UTEST(sokol_gfx_metal, storage_buffer) {
    setup();
    sg_buffer buf = sg_make_buffer(&(sg_buffer_desc){
        .usage.storage_buffer = true,
        .data = { .ptr = scratch, .size = 256 },
    });
    T(sg_query_buffer_state(buf) == SG_RESOURCESTATE_VALID);
    sg_view view = sg_make_view(&(sg_view_desc){ .storage_buffer.buffer = buf });
    T(sg_query_view_state(view) == SG_RESOURCESTATE_VALID);
    teardown();
}

//== buffer usage combinations =================================================
typedef struct {
    sg_buffer_usage usage;
    bool with_data;
    int num_slots;
    bool write_combined;
} buffer_usage_case_t;

static const buffer_usage_case_t buffer_usage_cases[] = {
    { .usage = { 0 }, .with_data = true, .num_slots = 1 },     // defaults to vertex_buffer
    { .usage = { .vertex_buffer = true }, .with_data = true, .num_slots = 1 },
    { .usage = { .index_buffer = true }, .with_data = true, .num_slots = 1 },
    { .usage = { .storage_buffer = true }, .with_data = true, .num_slots = 1 },
    { .usage = { .vertex_buffer = true, .write_transient = true }, .num_slots = SG_NUM_INFLIGHT_FRAMES, .write_combined = true },
    { .usage = { .index_buffer = true, .write_transient = true }, .num_slots = SG_NUM_INFLIGHT_FRAMES, .write_combined = true },
    { .usage = { .storage_buffer = true, .write_transient = true }, .num_slots = SG_NUM_INFLIGHT_FRAMES, .write_combined = true },
    { .usage = { .vertex_buffer = true, .write_unsealed = true }, .num_slots = 1, .write_combined = true },
    { .usage = { .storage_buffer = true, .write_unsealed = true, .copy_src = true }, .num_slots = 1, .write_combined = true },
    { .usage = { .vertex_buffer = true, .copy_src = true }, .with_data = true, .num_slots = 1 },
    { .usage = { .vertex_buffer = true, .copy_dst = true }, .num_slots = 1 },
    { .usage = { .storage_buffer = true, .copy_src = true, .copy_dst = true }, .num_slots = 1 },
    { .usage = { .staging_buffer = true, .copy_src = true, .write_transient = true }, .num_slots = SG_NUM_INFLIGHT_FRAMES, .write_combined = true },
    { .usage = { .staging_index_buffer = true, .write_transient = true, .copy_src = true }, .num_slots = SG_NUM_INFLIGHT_FRAMES, .write_combined = true },
    { .usage = { .indirect_buffer = true }, .with_data = true, .num_slots = 1 },
    { .usage = { .indirect_buffer = true, .storage_buffer = true }, .num_slots = 1 },
    { .usage = { .indirect_buffer = true, .write_transient = true }, .num_slots = SG_NUM_INFLIGHT_FRAMES, .write_combined = true },
    { .usage = { .indirect_buffer = true, .write_unsealed = true }, .num_slots = 1, .write_combined = true },
};

static void check_buffer_usage_cases(int* utest_result, MTLResourceOptions expected_storage_mode) {
    const int num_cases = (int)(sizeof(buffer_usage_cases) / sizeof(buffer_usage_cases[0]));
    for (int i = 0; i < num_cases; i++) {
        const buffer_usage_case_t* c = &buffer_usage_cases[i];
        metal_mock_clear_calls();
        sg_buffer buf = sg_make_buffer(&(sg_buffer_desc){
            .usage = c->usage,
            .size = 64,
            .data = c->with_data ? (sg_range){ .ptr = scratch, .size = 64 } : (sg_range){ 0 },
            .label = "buf",
        });
        // write-unsealed buffers start in UNSEALED state until sg_seal_buffer()
        const sg_resource_state expected_state = c->usage.write_unsealed ? SG_RESOURCESTATE_UNSEALED : SG_RESOURCESTATE_VALID;
        T(sg_query_buffer_state(buf) == expected_state);
        // one MTLBuffer per slot, created with or without initial bytes
        const int num_with_bytes = metal_mock_count_calls(METAL_MOCK_FUNC_newBufferWithBytes);
        const int num_with_length = metal_mock_count_calls(METAL_MOCK_FUNC_newBufferWithLength);
        T(num_with_bytes == (c->with_data ? c->num_slots : 0));
        T(num_with_length == (c->with_data ? 0 : c->num_slots));
        const sg_mtl_buffer_info mtl_info = sg_mtl_query_buffer_info(buf);
        T(mtl_info.active_slot == 0);
        for (int slot = 0; slot < SG_NUM_INFLIGHT_FRAMES; slot++) {
            if (slot >= c->num_slots) {
                T(mtl_info.buf[slot] == 0);
                continue;
            }
            metal_mock_buffer_info_t info = {0};
            T(metal_mock_buffer_info(mtl_info.buf[slot], &info));
            T(info.length == 64);
            T(info.with_bytes == c->with_data);
            T((info.options & MTL_STORAGE_MODE_MASK) == expected_storage_mode);
            T(((info.options & MTLResourceCPUCacheModeWriteCombined) != 0) == c->write_combined);
            T_LABEL(info.label, slot == 0 ? "buf.0" : "buf.1");
        }
        sg_destroy_buffer(buf);
    }
}

UTEST(sokol_gfx_metal, buffer_usage_resource_options_shared) {
    setup();
    check_buffer_usage_cases(utest_result, MTLResourceStorageModeShared);
    teardown();
}

UTEST(sokol_gfx_metal, buffer_usage_resource_options_managed) {
    setup_with((setup_desc_t){ .non_apple_gpu = true });
    check_buffer_usage_cases(utest_result, MTLResourceStorageModeManaged);
    teardown();
}

UTEST(sokol_gfx_metal, buffer_usage_resource_options_force_managed) {
    setup_with((setup_desc_t){ .force_managed_storage_mode = true });
    check_buffer_usage_cases(utest_result, MTLResourceStorageModeManaged);
    teardown();
}

//== buffer writes =============================================================
static uint8_t pattern[1024];

static void fill_pattern(uint8_t seed) {
    for (size_t i = 0; i < sizeof(pattern); i++) {
        pattern[i] = (uint8_t)(seed + i);
    }
}

UTEST(sokol_gfx_metal, write_buffer_transient_rotation) {
    setup();
    sg_buffer buf = sg_make_buffer(&(sg_buffer_desc){
        .usage = { .vertex_buffer = true, .write_transient = true },
        .size = 64,
    });
    const sg_mtl_buffer_info mtl_info = sg_mtl_query_buffer_info(buf);
    T(mtl_info.active_slot == 0);
    // the first write in a frame rotates to the next slot
    fill_pattern(1);
    metal_mock_clear_calls();
    sg_write_buffer_transient(&(sg_write_buffer_desc){
        .src.data = { .ptr = pattern, .size = 16 },
        .dst.buffer = buf,
    });
    T(sg_mtl_query_buffer_info(buf).active_slot == 1);
    const metal_mock_call_t* call = metal_mock_last_call(METAL_MOCK_FUNC_contents);
    T(call && (call->obj == mtl_info.buf[1]));
    T(0 == memcmp(metal_mock_buffer_data(mtl_info.buf[1]), pattern, 16));
    // a second write in the same frame goes into the same slot, with a source offset
    sg_write_buffer_transient(&(sg_write_buffer_desc){
        .src = { .data = { .ptr = pattern, .size = 64 }, .offset = 8 },
        .dst = { .buffer = buf, .offset = 32 },
        .size = 16,
    });
    T(sg_mtl_query_buffer_info(buf).active_slot == 1);
    T(0 == memcmp((const uint8_t*)metal_mock_buffer_data(mtl_info.buf[1]) + 32, pattern + 8, 16));
    // the other slot stays untouched
    const uint8_t* slot0 = (const uint8_t*)metal_mock_buffer_data(mtl_info.buf[0]);
    T(slot0[0] == 0 && slot0[32] == 0);
    // the next frame rotates back to slot 0
    sg_commit();
    fill_pattern(100);
    sg_write_buffer_transient(&(sg_write_buffer_desc){
        .src.data = { .ptr = pattern, .size = 64 },
        .dst.buffer = buf,
    });
    T(sg_mtl_query_buffer_info(buf).active_slot == 0);
    T(0 == memcmp(metal_mock_buffer_data(mtl_info.buf[0]), pattern, 64));
    // shared storage never needs a flush
    metal_mock_buffer_info_t info = {0};
    T(metal_mock_buffer_info(mtl_info.buf[0], &info));
    T(info.num_did_modify_range == 0);
    teardown();
}

UTEST(sokol_gfx_metal, write_buffer_unsealed_shared) {
    setup();
    sg_buffer buf = sg_make_buffer(&(sg_buffer_desc){
        .usage = { .storage_buffer = true, .write_unsealed = true },
        .size = 128,
    });
    T(sg_query_buffer_state(buf) == SG_RESOURCESTATE_UNSEALED);
    const void* mtl_buf = sg_mtl_query_buffer_info(buf).buf[0];
    fill_pattern(7);
    sg_write_buffer_unsealed(&(sg_write_buffer_desc){
        .src.data = { .ptr = pattern, .size = 64 },
        .dst = { .buffer = buf, .offset = 64 },
    });
    sg_write_buffer_unsealed(&(sg_write_buffer_desc){
        .src.data = { .ptr = pattern + 64, .size = 64 },
        .dst = { .buffer = buf, .offset = 0 },
    });
    T(sg_query_buffer_state(buf) == SG_RESOURCESTATE_UNSEALED);
    // unsealed writes never rotate the slot
    T(sg_mtl_query_buffer_info(buf).active_slot == 0);
    const uint8_t* data = (const uint8_t*)metal_mock_buffer_data(mtl_buf);
    T(0 == memcmp(data, pattern + 64, 64));
    T(0 == memcmp(data + 64, pattern, 64));
    sg_seal_buffer(buf);
    T(sg_query_buffer_state(buf) == SG_RESOURCESTATE_VALID);
    // no didModifyRange in shared storage mode
    T(metal_mock_count_calls(METAL_MOCK_FUNC_didModifyRange) == 0);
    teardown();
}

UTEST(sokol_gfx_metal, seal_buffer_without_writes) {
    setup_with((setup_desc_t){ .non_apple_gpu = true });
    sg_buffer buf = sg_make_buffer(&(sg_buffer_desc){
        .usage = { .vertex_buffer = true, .write_unsealed = true },
        .size = 64,
    });
    metal_mock_clear_calls();
    sg_seal_buffer(buf);
    T(sg_query_buffer_state(buf) == SG_RESOURCESTATE_VALID);
    // an empty dirty range is not flushed
    T(metal_mock_count_calls(METAL_MOCK_FUNC_didModifyRange) == 0);
    teardown();
}

UTEST(sokol_gfx_metal, managed_flush_at_bind_time) {
    setup_with((setup_desc_t){ .non_apple_gpu = true });
    swapchain_t sc = make_swapchain(64, 32, 1, true);
    sg_shader shd = sg_make_shader(&(sg_shader_desc){
        .vertex_func.source = "vs",
        .fragment_func.source = "fs",
        .views[0].storage_buffer = {
            .stage = SG_SHADERSTAGE_FRAGMENT, .readonly = true, .msl_buffer_n = 8,
        },
    });
    sg_pipeline pip = sg_make_pipeline(&(sg_pipeline_desc){
        .shader = shd,
        .layout.attrs[0].format = SG_VERTEXFORMAT_FLOAT3,
        .index_type = SG_INDEXTYPE_UINT16,
        .depth.pixel_format = SG_PIXELFORMAT_DEPTH_STENCIL,
        .colors[0].pixel_format = SG_PIXELFORMAT_BGRA8,
    });
    sg_buffer vbuf = sg_make_buffer(&(sg_buffer_desc){
        .usage = { .vertex_buffer = true, .write_transient = true },
        .size = 128,
    });
    sg_buffer ibuf = sg_make_buffer(&(sg_buffer_desc){
        .usage = { .index_buffer = true, .write_transient = true },
        .size = 64,
    });
    sg_buffer sbuf = sg_make_buffer(&(sg_buffer_desc){
        .usage = { .storage_buffer = true, .write_transient = true },
        .size = 256,
    });
    sg_view sview = sg_make_view(&(sg_view_desc){ .storage_buffer.buffer = sbuf });
    for (int frame = 0; frame < 2; frame++) {
        sg_write_buffer_transient(&(sg_write_buffer_desc){
            .src.data = { .ptr = scratch, .size = 48 },
            .dst = { .buffer = vbuf, .offset = 16 },
        });
        sg_write_buffer_transient(&(sg_write_buffer_desc){
            .src.data = { .ptr = scratch, .size = 32 },
            .dst.buffer = ibuf,
        });
        sg_write_buffer_transient(&(sg_write_buffer_desc){
            .src.data = { .ptr = scratch, .size = 64 },
            .dst = { .buffer = sbuf, .offset = 128 },
        });
        sg_begin_pass(&(sg_pass){ .swapchain = swapchain(&sc) });
        sg_apply_pipeline(pip);
        metal_mock_clear_calls();
        sg_apply_bindings(&(sg_bindings){ .vertex_buffers[0] = vbuf, .index_buffer = ibuf, .views[0] = sview });
        // each written buffer flushes exactly its dirty range on its active slot
        T(metal_mock_count_calls(METAL_MOCK_FUNC_didModifyRange) == 3);
        const void* mtl_vbuf = sg_mtl_query_buffer_info(vbuf).buf[sg_mtl_query_buffer_info(vbuf).active_slot];
        const void* mtl_ibuf = sg_mtl_query_buffer_info(ibuf).buf[sg_mtl_query_buffer_info(ibuf).active_slot];
        const void* mtl_sbuf = sg_mtl_query_buffer_info(sbuf).buf[sg_mtl_query_buffer_info(sbuf).active_slot];
        for (int i = 0; i < metal_mock_num_calls(); i++) {
            const metal_mock_call_t* call = metal_mock_call(i);
            if (call->func != METAL_MOCK_FUNC_didModifyRange) {
                continue;
            }
            if (call->obj == mtl_vbuf) {
                T(call->args[0].u == 16 && call->args[1].u == 48);
            } else if (call->obj == mtl_ibuf) {
                T(call->args[0].u == 0 && call->args[1].u == 32);
            } else {
                T(call->obj == mtl_sbuf);
                T(call->args[0].u == 128 && call->args[1].u == 64);
            }
        }
        // rebinding in the same frame doesn't flush again
        sg_apply_bindings(&(sg_bindings){ .vertex_buffers[0] = vbuf, .index_buffer = ibuf, .views[0] = sview });
        T(metal_mock_count_calls(METAL_MOCK_FUNC_didModifyRange) == 3);
        sg_end_pass();
        sg_commit();
    }
    // a frame without writes doesn't flush at bind time
    sg_begin_pass(&(sg_pass){ .swapchain = swapchain(&sc) });
    sg_apply_pipeline(pip);
    metal_mock_clear_calls();
    sg_apply_bindings(&(sg_bindings){ .vertex_buffers[0] = vbuf, .index_buffer = ibuf, .views[0] = sview });
    T(metal_mock_count_calls(METAL_MOCK_FUNC_didModifyRange) == 0);
    sg_end_pass();
    sg_commit();
    teardown();
    discard_swapchain(&sc);
}

UTEST(sokol_gfx_metal, managed_flush_at_bind_time_compute) {
    setup_with((setup_desc_t){ .non_apple_gpu = true });
    sg_shader shd = sg_make_shader(&(sg_shader_desc){
        .compute_func.source = "cs",
        .mtl_threads_per_threadgroup = { .x = 32, .y = 1, .z = 1 },
        .views[0].storage_buffer = {
            .stage = SG_SHADERSTAGE_COMPUTE, .readonly = true, .msl_buffer_n = 8,
        },
    });
    sg_pipeline pip = sg_make_pipeline(&(sg_pipeline_desc){ .compute = true, .shader = shd });
    sg_buffer sbuf = sg_make_buffer(&(sg_buffer_desc){
        .usage = { .storage_buffer = true, .write_transient = true },
        .size = 256,
    });
    sg_view sview = sg_make_view(&(sg_view_desc){ .storage_buffer.buffer = sbuf });
    sg_write_buffer_transient(&(sg_write_buffer_desc){
        .src.data = { .ptr = scratch, .size = 32 },
        .dst = { .buffer = sbuf, .offset = 64 },
    });
    sg_begin_pass(&(sg_pass){ .compute = true });
    sg_apply_pipeline(pip);
    metal_mock_clear_calls();
    sg_apply_bindings(&(sg_bindings){ .views[0] = sview });
    const sg_mtl_buffer_info mtl_info = sg_mtl_query_buffer_info(sbuf);
    T(num_log_items == 0);
    const metal_mock_call_t* call = metal_mock_last_call(METAL_MOCK_FUNC_didModifyRange);
    T(call && (call->obj == mtl_info.buf[mtl_info.active_slot]));
    T(call && (call->args[0].u == 64) && (call->args[1].u == 32));
    // the flush must happen before the buffer is bound
    T(metal_mock_find_call(METAL_MOCK_FUNC_didModifyRange, 0) < metal_mock_find_call(METAL_MOCK_FUNC_setBuffer, 0));
    T(metal_mock_compute_encoder_state()->buffers[8].buffer == mtl_info.buf[mtl_info.active_slot]);
    sg_end_pass();
    sg_commit();
    teardown();
}

UTEST(sokol_gfx_metal, create_buffer_injected_copy_dst) {
    setup();
    sg_buffer src = sg_make_buffer(&(sg_buffer_desc){
        .usage = { .vertex_buffer = true, .copy_dst = true },
        .size = 64,
    });
    const void* mtl_buf = sg_mtl_query_buffer_info(src).buf[0];
    metal_mock_clear_calls();
    sg_buffer buf = sg_make_buffer(&(sg_buffer_desc){
        .usage = { .vertex_buffer = true, .copy_dst = true },
        .size = 64,
        .mtl_buffer = mtl_buf,
    });
    T(sg_query_buffer_state(buf) == SG_RESOURCESTATE_VALID);
    const sg_mtl_buffer_info mtl_info = sg_mtl_query_buffer_info(buf);
    T(mtl_info.buf[0] == mtl_buf);
    T(mtl_info.buf[1] == 0);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_newBufferWithLength) == 0);
    // the injected buffer can be a copy destination
    sg_buffer staging = sg_make_buffer(&(sg_buffer_desc){
        .usage = { .staging_buffer = true, .copy_src = true, .write_transient = true },
        .size = 64,
    });
    fill_pattern(33);
    sg_write_buffer_transient(&(sg_write_buffer_desc){
        .src.data = { .ptr = pattern, .size = 64 },
        .dst.buffer = staging,
    });
    sg_copy_buffer_to_buffer(&(sg_copy_buffer_to_buffer_desc){
        .src.buffer = staging,
        .dst.buffer = buf,
        .size = 64,
    });
    const metal_mock_call_t* call = metal_mock_last_call(METAL_MOCK_FUNC_copyFromBufferToBuffer);
    T(call && (call->args[2].p == mtl_buf));
    T(0 == memcmp(metal_mock_buffer_data(mtl_buf), pattern, 64));
    sg_commit();
    sg_destroy_buffer(buf);
    teardown();
}

//== images ====================================================================
UTEST(sokol_gfx_metal, create_image_2d) {
    setup();
    sg_image img = sg_make_image(&(sg_image_desc){
        .width = 16,
        .height = 16,
        .num_mipmaps = 2,
        .pixel_format = SG_PIXELFORMAT_RGBA8,
        .data = { .ptr = scratch, .size = 16 * 16 * 4 + 8 * 8 * 4 },
        .label = "img2d",
    });
    T(sg_query_image_state(img) == SG_RESOURCESTATE_VALID);
    metal_mock_texture_info_t info = {0};
    T(metal_mock_texture_info(sg_mtl_query_image_info(img).tex[0], &info));
    T(info.texture_type == MTLTextureType2D);
    T(info.pixel_format == MTLPixelFormatRGBA8Unorm);
    T(info.width == 16);
    T(info.height == 16);
    T(info.mipmap_level_count == 2);
    T(info.usage & MTLTextureUsageShaderRead);
    T(info.num_replace_region == 2);
    T_LABEL(info.label, "img2d.0");
    teardown();
}

UTEST(sokol_gfx_metal, create_image_3d) {
    setup();
    sg_image img = sg_make_image(&(sg_image_desc){
        .type = SG_IMAGETYPE_3D,
        .width = 8,
        .height = 8,
        .num_slices = 4,
        .pixel_format = SG_PIXELFORMAT_RGBA8,
        .data = { .ptr = scratch, .size = 8 * 8 * 4 * 4 },
    });
    T(sg_query_image_state(img) == SG_RESOURCESTATE_VALID);
    metal_mock_texture_info_t info = {0};
    T(metal_mock_texture_info(sg_mtl_query_image_info(img).tex[0], &info));
    T(info.texture_type == MTLTextureType3D);
    T(info.depth == 4);
    // 3D images upload all slices in a single replaceRegion with bytesPerImage set
    T(info.num_replace_region == 1);
    const metal_mock_call_t* call = metal_mock_last_call(METAL_MOCK_FUNC_replaceRegion);
    T(call != 0);
    T(call->args[7].u == 8 * 8 * 4);
    teardown();
}

UTEST(sokol_gfx_metal, create_image_cube) {
    setup();
    sg_image img = sg_make_image(&(sg_image_desc){
        .type = SG_IMAGETYPE_CUBE,
        .width = 8,
        .height = 8,
        .pixel_format = SG_PIXELFORMAT_RGBA8,
        .data = { .ptr = scratch, .size = 6 * 8 * 8 * 4 },
    });
    T(sg_query_image_state(img) == SG_RESOURCESTATE_VALID);
    metal_mock_texture_info_t info = {0};
    T(metal_mock_texture_info(sg_mtl_query_image_info(img).tex[0], &info));
    T(info.texture_type == MTLTextureTypeCube);
    T(info.num_replace_region == 6);
    teardown();
}

UTEST(sokol_gfx_metal, create_image_array) {
    setup();
    sg_image img = sg_make_image(&(sg_image_desc){
        .type = SG_IMAGETYPE_ARRAY,
        .width = 8,
        .height = 8,
        .num_slices = 3,
        .pixel_format = SG_PIXELFORMAT_RGBA8,
        .data = { .ptr = scratch, .size = 3 * 8 * 8 * 4 },
    });
    T(sg_query_image_state(img) == SG_RESOURCESTATE_VALID);
    metal_mock_texture_info_t info = {0};
    T(metal_mock_texture_info(sg_mtl_query_image_info(img).tex[0], &info));
    T(info.texture_type == MTLTextureType2DArray);
    T(info.array_length == 3);
    T(info.num_replace_region == 3);
    teardown();
}

UTEST(sokol_gfx_metal, create_image_msaa_attachment) {
    setup();
    sg_image img = sg_make_image(&(sg_image_desc){
        .width = 16,
        .height = 16,
        .sample_count = 4,
        .pixel_format = SG_PIXELFORMAT_RGBA8,
        .usage = { .color_attachment = true },
    });
    T(sg_query_image_state(img) == SG_RESOURCESTATE_VALID);
    metal_mock_texture_info_t info = {0};
    T(metal_mock_texture_info(sg_mtl_query_image_info(img).tex[0], &info));
    T(info.texture_type == MTLTextureType2DMultisample);
    T(info.sample_count == 4);
    T(info.usage & MTLTextureUsageRenderTarget);
    T((info.resource_options & MTLResourceStorageModePrivate) == MTLResourceStorageModePrivate);
    teardown();
}

UTEST(sokol_gfx_metal, create_image_storage) {
    setup();
    sg_image img = sg_make_image(&(sg_image_desc){
        .width = 16,
        .height = 16,
        .pixel_format = SG_PIXELFORMAT_RGBA8,
        .usage = { .storage_image = true },
    });
    T(sg_query_image_state(img) == SG_RESOURCESTATE_VALID);
    metal_mock_texture_info_t info = {0};
    T(metal_mock_texture_info(sg_mtl_query_image_info(img).tex[0], &info));
    T(info.usage & MTLTextureUsageShaderWrite);
    teardown();
}

UTEST(sokol_gfx_metal, create_image_failed) {
    setup();
    metal_mock_fail_next(METAL_MOCK_OBJ_TEXTURE, 1);
    sg_image img = sg_make_image(&(sg_image_desc){
        .width = 16,
        .height = 16,
        .pixel_format = SG_PIXELFORMAT_RGBA8,
        .usage.write_transient = true,
    });
    T(sg_query_image_state(img) == SG_RESOURCESTATE_FAILED);
    T(logged(SG_LOGITEM_METAL_CREATE_TEXTURE_FAILED));
    teardown();
}

UTEST(sokol_gfx_metal, pixelformat_sweep) {
    setup();
    int num_created = 0;
    for (int i = SG_PIXELFORMAT_NONE + 1; i < _SG_PIXELFORMAT_NUM; i++) {
        const sg_pixel_format fmt = (sg_pixel_format)i;
        const sg_pixelformat_info fmt_info = sg_query_pixelformat(fmt);
        sg_image_desc desc = { .width = 32, .height = 32, .pixel_format = fmt };
        if (fmt_info.depth) {
            desc.usage.depth_stencil_attachment = true;
        } else if (!fmt_info.sample) {
            continue;
        } else if (fmt_info.compressed) {
            const int size = sg_query_surface_pitch(fmt, 32, 32, 1);
            if ((size <= 0) || ((size_t)size > sizeof(scratch))) {
                continue;
            }
            desc.data = (sg_range){ .ptr = scratch, .size = (size_t)size };
        } else {
            desc.usage.write_transient = true;
        }
        sg_image img = sg_make_image(&desc);
        T(sg_query_image_state(img) == SG_RESOURCESTATE_VALID);
        sg_destroy_image(img);
        num_created++;
    }
    T(num_created > 20);
    teardown();
}

UTEST(sokol_gfx_metal, write_image_transient_defaults) {
    setup();
    sg_image img = sg_make_image(&(sg_image_desc){
        .width = 16,
        .height = 16,
        .pixel_format = SG_PIXELFORMAT_RGBA8,
        .usage.write_transient = true,
    });
    metal_mock_clear_calls();
    // zero-initialized pitches and sizes default to the whole mip level
    sg_write_image_transient(&(sg_write_image_desc){
        .src.data = { .ptr = scratch, .size = 16 * 16 * 4 },
        .dst.image = img,
    });
    T(metal_mock_count_calls(METAL_MOCK_FUNC_replaceRegion) == 1);
    const metal_mock_call_t* call = metal_mock_last_call(METAL_MOCK_FUNC_replaceRegion);
    T(call->args[2].u == 16);   // region width
    T(call->args[3].u == 16);   // region height
    T(call->args[6].u == 16 * 4);
    teardown();
}

UTEST(sokol_gfx_metal, write_image_transient) {
    setup();
    sg_image img = sg_make_image(&(sg_image_desc){
        .width = 16,
        .height = 16,
        .pixel_format = SG_PIXELFORMAT_RGBA8,
        .usage.write_transient = true,
    });
    metal_mock_clear_calls();
    sg_write_image_transient(&(sg_write_image_desc){
        .src = {
            .data = { .ptr = scratch, .size = 8 * 8 * 4 },
            .bytes_per_row = 8 * 4,
            .bytes_per_slice = 8 * 8 * 4,
        },
        .dst = { .image = img, .x = 4, .y = 4 },
        .size = { .width = 8, .height = 8, .num_slices = 1 },
    });
    const metal_mock_call_t* call = metal_mock_last_call(METAL_MOCK_FUNC_replaceRegion);
    T(call != 0);
    T(call->args[0].u == 4);
    T(call->args[1].u == 4);
    T(call->args[2].u == 8);
    T(call->args[3].u == 8);
    teardown();
}

UTEST(sokol_gfx_metal, write_image_unsealed) {
    setup();
    sg_image img = sg_make_image(&(sg_image_desc){
        .width = 16,
        .height = 16,
        .pixel_format = SG_PIXELFORMAT_RGBA8,
        .usage.write_unsealed = true,
    });
    metal_mock_clear_calls();
    sg_write_image_unsealed(&(sg_write_image_desc){
        .src = { .data = { .ptr = scratch, .size = 16 * 16 * 4 }, .bytes_per_row = 16 * 4 },
        .dst = { .image = img },
        .size = { .width = 16, .height = 16, .num_slices = 1 },
    });
    T(metal_mock_count_calls(METAL_MOCK_FUNC_replaceRegion) == 1);
    sg_seal_image(img);
    T(sg_query_image_state(img) == SG_RESOURCESTATE_VALID);
    teardown();
}

//== samplers ==================================================================
UTEST(sokol_gfx_metal, create_sampler_default) {
    setup();
    sg_sampler smp = sg_make_sampler(&(sg_sampler_desc){ .label = "smp" });
    T(sg_query_sampler_state(smp) == SG_RESOURCESTATE_VALID);
    metal_mock_sampler_info_t info = {0};
    T(metal_mock_sampler_info(sg_mtl_query_sampler_info(smp).smp, &info));
    T(info.min_filter == MTLSamplerMinMagFilterNearest);
    T(info.mag_filter == MTLSamplerMinMagFilterNearest);
    T(info.s_address_mode == MTLSamplerAddressModeRepeat);
    T(info.normalized_coordinates);
    T_LABEL(info.label, "smp");
    teardown();
}

UTEST(sokol_gfx_metal, create_sampler_sweep) {
    setup();
    const sg_wrap wraps[4] = {
        SG_WRAP_REPEAT, SG_WRAP_CLAMP_TO_EDGE, SG_WRAP_CLAMP_TO_BORDER, SG_WRAP_MIRRORED_REPEAT,
    };
    const sg_border_color borders[3] = {
        SG_BORDERCOLOR_TRANSPARENT_BLACK, SG_BORDERCOLOR_OPAQUE_BLACK, SG_BORDERCOLOR_OPAQUE_WHITE,
    };
    for (int i = 0; i < 4; i++) {
        sg_sampler smp = sg_make_sampler(&(sg_sampler_desc){
            .min_filter = SG_FILTER_LINEAR,
            .mag_filter = SG_FILTER_LINEAR,
            .mipmap_filter = SG_FILTER_LINEAR,
            .wrap_u = wraps[i],
            .wrap_v = wraps[(i + 1) % 4],
            .wrap_w = wraps[(i + 2) % 4],
            .border_color = borders[i % 3],
            .min_lod = 0.0f,
            .max_lod = 8.0f,
            .max_anisotropy = 4,
        });
        T(sg_query_sampler_state(smp) == SG_RESOURCESTATE_VALID);
        metal_mock_sampler_info_t info = {0};
        T(metal_mock_sampler_info(sg_mtl_query_sampler_info(smp).smp, &info));
        T(info.min_filter == MTLSamplerMinMagFilterLinear);
        T(info.mip_filter == MTLSamplerMipFilterLinear);
        T(info.max_anisotropy == 4);
        T(info.lod_max_clamp == 8.0f);
        sg_destroy_sampler(smp);
    }
    // comparison sampler
    sg_sampler cmp_smp = sg_make_sampler(&(sg_sampler_desc){
        .compare = SG_COMPAREFUNC_LESS_EQUAL,
    });
    metal_mock_sampler_info_t info = {0};
    T(metal_mock_sampler_info(sg_mtl_query_sampler_info(cmp_smp).smp, &info));
    T(info.compare_function == MTLCompareFunctionLessEqual);
    teardown();
}

UTEST(sokol_gfx_metal, create_sampler_failed) {
    setup();
    metal_mock_fail_next(METAL_MOCK_OBJ_SAMPLER, 1);
    sg_sampler smp = sg_make_sampler(&(sg_sampler_desc){0});
    T(sg_query_sampler_state(smp) == SG_RESOURCESTATE_FAILED);
    T(logged(SG_LOGITEM_METAL_CREATE_SAMPLER_FAILED));
    teardown();
}

//== shaders ===================================================================
UTEST(sokol_gfx_metal, shader_texture_without_sampler) {
    setup();
    sg_shader shd = sg_make_shader(&(sg_shader_desc){
        .vertex_func.source = "vs_source",
        .fragment_func.source = "fs_source",
        .views[0].texture = { .stage = SG_SHADERSTAGE_FRAGMENT, .image_type = SG_IMAGETYPE_2D,
            .sample_type = SG_IMAGESAMPLETYPE_UNFILTERABLE_FLOAT, .msl_texture_n = 0 },
    });
    T(sg_query_shader_state(shd) == SG_RESOURCESTATE_VALID);
    T(!logged(SG_LOGITEM_VALIDATION_FAILED));
    teardown();
}

UTEST(sokol_gfx_metal, create_shader_from_source) {
    setup();
    sg_shader shd = make_shader();
    T(sg_query_shader_state(shd) == SG_RESOURCESTATE_VALID);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_newLibraryWithSource) == 2);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_newFunctionWithName) == 2);
    metal_mock_library_info_t lib_info = {0};
    T(metal_mock_library_info(sg_mtl_query_shader_info(shd).vertex_lib, &lib_info));
    T(!lib_info.from_bytecode);
    T(0 == strcmp(lib_info.source, "vs_source"));
    metal_mock_function_info_t func_info = {0};
    T(metal_mock_function_info(sg_mtl_query_shader_info(shd).vertex_func, &func_info));
    T(0 == strcmp(func_info.name, "_main"));
    teardown();
}

UTEST(sokol_gfx_metal, create_shader_from_bytecode) {
    setup();
    static const uint8_t vs_bytes[16] = {1};
    static const uint8_t fs_bytes[24] = {2};
    sg_shader shd = sg_make_shader(&(sg_shader_desc){
        .vertex_func = { .bytecode = SG_RANGE(vs_bytes), .entry = "vs_main" },
        .fragment_func = { .bytecode = SG_RANGE(fs_bytes), .entry = "fs_main" },
    });
    T(sg_query_shader_state(shd) == SG_RESOURCESTATE_VALID);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_newLibraryWithData) == 2);
    metal_mock_library_info_t lib_info = {0};
    T(metal_mock_library_info(sg_mtl_query_shader_info(shd).vertex_lib, &lib_info));
    T(lib_info.from_bytecode);
    metal_mock_function_info_t func_info = {0};
    T(metal_mock_function_info(sg_mtl_query_shader_info(shd).vertex_func, &func_info));
    T(0 == strcmp(func_info.name, "vs_main"));
    teardown();
}

UTEST(sokol_gfx_metal, create_shader_compilation_failed) {
    setup();
    metal_mock_fail_next(METAL_MOCK_OBJ_LIBRARY, 2);
    sg_shader shd = make_shader();
    T(sg_query_shader_state(shd) == SG_RESOURCESTATE_FAILED);
    T(logged(SG_LOGITEM_METAL_SHADER_COMPILATION_FAILED));
    teardown();
}

UTEST(sokol_gfx_metal, create_shader_creation_failed) {
    setup();
    static const uint8_t bytes[16] = {1};
    metal_mock_fail_next(METAL_MOCK_OBJ_LIBRARY, 2);
    sg_shader shd = sg_make_shader(&(sg_shader_desc){
        .vertex_func.bytecode = SG_RANGE(bytes),
        .fragment_func.bytecode = SG_RANGE(bytes),
    });
    T(sg_query_shader_state(shd) == SG_RESOURCESTATE_FAILED);
    T(logged(SG_LOGITEM_METAL_SHADER_CREATION_FAILED));
    teardown();
}

UTEST(sokol_gfx_metal, create_shader_entry_not_found) {
    setup();
    metal_mock_fail_next(METAL_MOCK_OBJ_FUNCTION, 2);
    sg_shader shd = make_shader();
    T(sg_query_shader_state(shd) == SG_RESOURCESTATE_FAILED);
    T(logged(SG_LOGITEM_METAL_SHADER_ENTRY_NOT_FOUND));
    // a library without a function is released right away, it never reaches the id pool
    T(metal_mock_live_objects(METAL_MOCK_OBJ_LIBRARY) == 0);
    teardown();
}

UTEST(sokol_gfx_metal, create_shader_partial_failure_library) {
    setup();
    // let the vertex func succeed and the fragment lib fail, the vertex lib and
    // func are already in the id pool at that point
    metal_mock_fail_next_after(METAL_MOCK_OBJ_LIBRARY, 1, 1);
    sg_shader shd = make_shader();
    T(sg_query_shader_state(shd) == SG_RESOURCESTATE_FAILED);
    T(logged(SG_LOGITEM_METAL_SHADER_COMPILATION_FAILED));
    T(metal_mock_num_created(METAL_MOCK_OBJ_LIBRARY) == 1);
    T(metal_mock_live_objects(METAL_MOCK_OBJ_LIBRARY) == 1);
    T(metal_mock_live_objects(METAL_MOCK_OBJ_FUNCTION) == 1);
    // the objects of the vertex func must be released exactly once, discarding
    // the failed shader must not release the id pool slots a second time
    teardown();
    T(metal_mock_live_objects(METAL_MOCK_OBJ_LIBRARY) == 0);
    T(metal_mock_live_objects(METAL_MOCK_OBJ_FUNCTION) == 0);
}

UTEST(sokol_gfx_metal, create_shader_partial_failure_function) {
    setup();
    // same as above, but the fragment lib compiles and only its entry lookup fails
    metal_mock_fail_next_after(METAL_MOCK_OBJ_FUNCTION, 1, 1);
    sg_shader shd = make_shader();
    T(sg_query_shader_state(shd) == SG_RESOURCESTATE_FAILED);
    T(logged(SG_LOGITEM_METAL_SHADER_ENTRY_NOT_FOUND));
    T(metal_mock_num_created(METAL_MOCK_OBJ_LIBRARY) == 2);
    // the fragment lib is released right away, only the vertex lib is in the id pool
    T(metal_mock_live_objects(METAL_MOCK_OBJ_LIBRARY) == 1);
    T(metal_mock_live_objects(METAL_MOCK_OBJ_FUNCTION) == 1);
    teardown();
    T(metal_mock_live_objects(METAL_MOCK_OBJ_LIBRARY) == 0);
    T(metal_mock_live_objects(METAL_MOCK_OBJ_FUNCTION) == 0);
}

UTEST(sokol_gfx_metal, create_compute_shader) {
    setup();
    sg_shader shd = make_compute_shader();
    T(sg_query_shader_state(shd) == SG_RESOURCESTATE_VALID);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_newLibraryWithSource) == 1);
    teardown();
}

UTEST(sokol_gfx_metal, shader_msl_bindslot_out_of_range) {
    // the MSL bind slot range checks are backend code, not validation layer code
    setup_with((setup_desc_t){ .disable_validation = true });
    sg_shader shd0 = sg_make_shader(&(sg_shader_desc){
        .vertex_func.source = "vs",
        .fragment_func.source = "fs",
        .uniform_blocks[0] = { .stage = SG_SHADERSTAGE_VERTEX, .size = 16, .msl_buffer_n = 100 },
    });
    T(sg_query_shader_state(shd0) == SG_RESOURCESTATE_FAILED);
    T(logged(SG_LOGITEM_METAL_UNIFORMBLOCK_MSL_BUFFER_SLOT_OUT_OF_RANGE));

    sg_shader shd1 = sg_make_shader(&(sg_shader_desc){
        .vertex_func.source = "vs",
        .fragment_func.source = "fs",
        .views[0].storage_buffer = { .stage = SG_SHADERSTAGE_VERTEX, .readonly = true, .msl_buffer_n = 100 },
    });
    T(sg_query_shader_state(shd1) == SG_RESOURCESTATE_FAILED);
    T(logged(SG_LOGITEM_METAL_STORAGEBUFFER_MSL_BUFFER_SLOT_OUT_OF_RANGE));

    sg_shader shd2 = sg_make_shader(&(sg_shader_desc){
        .vertex_func.source = "vs",
        .fragment_func.source = "fs",
        .views[0].texture = {
            .stage = SG_SHADERSTAGE_FRAGMENT,
            .image_type = SG_IMAGETYPE_2D,
            .sample_type = SG_IMAGESAMPLETYPE_FLOAT,
            .msl_texture_n = 100,
        },
    });
    T(sg_query_shader_state(shd2) == SG_RESOURCESTATE_FAILED);
    T(logged(SG_LOGITEM_METAL_IMAGE_MSL_TEXTURE_SLOT_OUT_OF_RANGE));

    sg_shader shd3 = sg_make_shader(&(sg_shader_desc){
        .vertex_func.source = "vs",
        .fragment_func.source = "fs",
        .samplers[0] = {
            .stage = SG_SHADERSTAGE_FRAGMENT,
            .sampler_type = SG_SAMPLERTYPE_FILTERING,
            .msl_sampler_n = 100,
        },
    });
    T(sg_query_shader_state(shd3) == SG_RESOURCESTATE_FAILED);
    T(logged(SG_LOGITEM_METAL_SAMPLER_MSL_SAMPLER_SLOT_OUT_OF_RANGE));

    sg_shader shd4 = sg_make_shader(&(sg_shader_desc){
        .compute_func.source = "cs",
        .mtl_threads_per_threadgroup = { .x = 32, .y = 1, .z = 1 },
        .views[0].storage_image = {
            .stage = SG_SHADERSTAGE_COMPUTE,
            .image_type = SG_IMAGETYPE_2D,
            .access_format = SG_PIXELFORMAT_RGBA8,
            .writeonly = true,
            .msl_texture_n = 100,
        },
    });
    T(sg_query_shader_state(shd4) == SG_RESOURCESTATE_FAILED);
    T(logged(SG_LOGITEM_METAL_STORAGEIMAGE_MSL_TEXTURE_SLOT_OUT_OF_RANGE));
    teardown();
}

//== pipelines =================================================================
UTEST(sokol_gfx_metal, create_render_pipeline) {
    setup();
    sg_shader shd = make_shader();
    sg_pipeline pip = sg_make_pipeline(&(sg_pipeline_desc){
        .shader = shd,
        .layout = {
            .buffers[0].stride = 20,
            .attrs = {
                [0] = { .format = SG_VERTEXFORMAT_FLOAT3, .offset = 0, .buffer_index = 0 },
                [1] = { .format = SG_VERTEXFORMAT_UBYTE4N, .offset = 12, .buffer_index = 0 },
                [2] = { .format = SG_VERTEXFORMAT_SHORT2N, .offset = 16, .buffer_index = 0 },
            },
        },
        .cull_mode = SG_CULLMODE_BACK,
        .face_winding = SG_FACEWINDING_CCW,
        .depth = {
            .pixel_format = SG_PIXELFORMAT_DEPTH_STENCIL,
            .compare = SG_COMPAREFUNC_LESS_EQUAL,
            .write_enabled = true,
            .bias = 1.0f,
            .bias_slope_scale = 2.0f,
            .bias_clamp = 3.0f,
        },
        .colors[0].pixel_format = SG_PIXELFORMAT_BGRA8,
        .label = "render-pip",
    });
    T(sg_query_pipeline_state(pip) == SG_RESOURCESTATE_VALID);
    metal_mock_render_pipeline_info_t info = {0};
    T(metal_mock_render_pipeline_info(sg_mtl_query_pipeline_info(pip).rps, &info));
    T(info.has_vertex_descriptor);
    T(info.raster_sample_count == 1);
    T(info.rasterization_enabled);
    T(info.depth_attachment_pixel_format == MTLPixelFormatDepth32Float_Stencil8);
    T(info.stencil_attachment_pixel_format == MTLPixelFormatDepth32Float_Stencil8);
    T(info.color_attachments[0].pixel_format == MTLPixelFormatBGRA8Unorm);
    T(info.color_attachments[0].write_mask == MTLColorWriteMaskAll);
    T(!info.color_attachments[0].blending_enabled);
    T(info.vertex_attrs[0].format == MTLVertexFormatFloat3);
    T(info.vertex_attrs[0].buffer_index == MTL_VB_SLOT(0));
    T(info.vertex_attrs[1].format == MTLVertexFormatUChar4Normalized);
    T(info.vertex_attrs[1].offset == 12);
    T(info.vertex_attrs[2].format == MTLVertexFormatShort2Normalized);
    T(info.vertex_layouts[MTL_VB_SLOT(0)].stride == 20);
    T(info.vertex_layouts[MTL_VB_SLOT(0)].step_function == MTLVertexStepFunctionPerVertex);
    T_LABEL(info.label, "render-pip");

    metal_mock_depth_stencil_info_t ds_info = {0};
    T(metal_mock_depth_stencil_info(sg_mtl_query_pipeline_info(pip).dss, &ds_info));
    T(ds_info.depth_compare_function == MTLCompareFunctionLessEqual);
    T(ds_info.depth_write_enabled);
    T(!ds_info.has_front_stencil);
    teardown();
}

UTEST(sokol_gfx_metal, pipeline_vertex_format_sweep) {
    setup();
    sg_shader shd = make_shader();
    for (int i = 1; i < _SG_VERTEXFORMAT_NUM; i++) {
        sg_pipeline pip = sg_make_pipeline(&(sg_pipeline_desc){
            .shader = shd,
            .layout.attrs[0].format = (sg_vertex_format)i,
            .depth.pixel_format = SG_PIXELFORMAT_DEPTH_STENCIL,
            .colors[0].pixel_format = SG_PIXELFORMAT_BGRA8,
        });
        T(sg_query_pipeline_state(pip) == SG_RESOURCESTATE_VALID);
        sg_destroy_pipeline(pip);
    }
    teardown();
}

UTEST(sokol_gfx_metal, pipeline_blend_sweep) {
    setup();
    sg_shader shd = make_shader();
    for (int i = 1; i < _SG_BLENDFACTOR_NUM; i++) {
        sg_pipeline pip = sg_make_pipeline(&(sg_pipeline_desc){
            .shader = shd,
            .layout.attrs[0].format = SG_VERTEXFORMAT_FLOAT3,
            .depth.pixel_format = SG_PIXELFORMAT_DEPTH_STENCIL,
            .colors[0] = {
                .pixel_format = SG_PIXELFORMAT_BGRA8,
                .write_mask = SG_COLORMASK_RGB,
                .blend = {
                    .enabled = true,
                    .src_factor_rgb = (sg_blend_factor)i,
                    .dst_factor_rgb = (sg_blend_factor)i,
                    .op_rgb = SG_BLENDOP_ADD,
                    .src_factor_alpha = (sg_blend_factor)i,
                    .dst_factor_alpha = (sg_blend_factor)i,
                    .op_alpha = SG_BLENDOP_SUBTRACT,
                },
            },
        });
        T(sg_query_pipeline_state(pip) == SG_RESOURCESTATE_VALID);
        metal_mock_render_pipeline_info_t info = {0};
        T(metal_mock_render_pipeline_info(sg_mtl_query_pipeline_info(pip).rps, &info));
        T(info.color_attachments[0].blending_enabled);
        T(info.color_attachments[0].op_rgb == MTLBlendOperationAdd);
        T(info.color_attachments[0].op_alpha == MTLBlendOperationSubtract);
        T(info.color_attachments[0].write_mask == (MTLColorWriteMaskRed|MTLColorWriteMaskGreen|MTLColorWriteMaskBlue));
        sg_destroy_pipeline(pip);
    }
    // min/max blend ops require ONE/ONE factors
    const sg_blend_op ops[2] = { SG_BLENDOP_MIN, SG_BLENDOP_MAX };
    for (int i = 0; i < 2; i++) {
        sg_pipeline pip = sg_make_pipeline(&(sg_pipeline_desc){
            .shader = shd,
            .layout.attrs[0].format = SG_VERTEXFORMAT_FLOAT3,
            .depth.pixel_format = SG_PIXELFORMAT_DEPTH_STENCIL,
            .colors[0] = {
                .pixel_format = SG_PIXELFORMAT_BGRA8,
                .write_mask = SG_COLORMASK_NONE,
                .blend = {
                    .enabled = true,
                    .src_factor_rgb = SG_BLENDFACTOR_ONE,
                    .dst_factor_rgb = SG_BLENDFACTOR_ONE,
                    .op_rgb = ops[i],
                    .src_factor_alpha = SG_BLENDFACTOR_ONE,
                    .dst_factor_alpha = SG_BLENDFACTOR_ONE,
                    .op_alpha = ops[i],
                },
            },
        });
        T(sg_query_pipeline_state(pip) == SG_RESOURCESTATE_VALID);
        metal_mock_render_pipeline_info_t info = {0};
        T(metal_mock_render_pipeline_info(sg_mtl_query_pipeline_info(pip).rps, &info));
        T(info.color_attachments[0].write_mask == MTLColorWriteMaskNone);
        sg_destroy_pipeline(pip);
    }
    teardown();
}

UTEST(sokol_gfx_metal, pipeline_stencil) {
    setup();
    sg_shader shd = make_shader();
    sg_pipeline pip = sg_make_pipeline(&(sg_pipeline_desc){
        .shader = shd,
        .layout.attrs[0].format = SG_VERTEXFORMAT_FLOAT3,
        .depth.pixel_format = SG_PIXELFORMAT_DEPTH_STENCIL,
        .colors[0].pixel_format = SG_PIXELFORMAT_BGRA8,
        .stencil = {
            .enabled = true,
            .front = {
                .compare = SG_COMPAREFUNC_GREATER,
                .fail_op = SG_STENCILOP_KEEP,
                .depth_fail_op = SG_STENCILOP_INCR_CLAMP,
                .pass_op = SG_STENCILOP_REPLACE,
            },
            .back = {
                .compare = SG_COMPAREFUNC_NOT_EQUAL,
                .fail_op = SG_STENCILOP_ZERO,
                .depth_fail_op = SG_STENCILOP_DECR_WRAP,
                .pass_op = SG_STENCILOP_INVERT,
            },
            .read_mask = 0xF0,
            .write_mask = 0x0F,
            .ref = 0x42,
        },
    });
    T(sg_query_pipeline_state(pip) == SG_RESOURCESTATE_VALID);
    metal_mock_depth_stencil_info_t info = {0};
    T(metal_mock_depth_stencil_info(sg_mtl_query_pipeline_info(pip).dss, &info));
    T(info.has_front_stencil);
    T(info.has_back_stencil);
    T(info.front.compare_function == MTLCompareFunctionGreater);
    T(info.front.depth_fail_op == MTLStencilOperationIncrementClamp);
    T(info.front.pass_op == MTLStencilOperationReplace);
    T(info.back.compare_function == MTLCompareFunctionNotEqual);
    T(info.back.fail_op == MTLStencilOperationZero);
    T(info.back.depth_fail_op == MTLStencilOperationDecrementWrap);
    T(info.back.pass_op == MTLStencilOperationInvert);
    T(info.front.read_mask == 0xF0);
    T(info.front.write_mask == 0x0F);
    teardown();
}

UTEST(sokol_gfx_metal, pipeline_instanced_layout) {
    setup();
    sg_shader shd = make_shader();
    sg_pipeline pip = sg_make_pipeline(&(sg_pipeline_desc){
        .shader = shd,
        .layout = {
            .buffers = {
                [0] = { .stride = 12, .step_func = SG_VERTEXSTEP_PER_VERTEX },
                [1] = { .stride = 16, .step_func = SG_VERTEXSTEP_PER_INSTANCE, .step_rate = 1 },
            },
            .attrs = {
                [0] = { .format = SG_VERTEXFORMAT_FLOAT3, .buffer_index = 0 },
                [1] = { .format = SG_VERTEXFORMAT_FLOAT4, .buffer_index = 1 },
            },
        },
        .depth.pixel_format = SG_PIXELFORMAT_DEPTH_STENCIL,
        .colors[0].pixel_format = SG_PIXELFORMAT_BGRA8,
        .primitive_type = SG_PRIMITIVETYPE_TRIANGLE_STRIP,
        .index_type = SG_INDEXTYPE_UINT32,
    });
    T(sg_query_pipeline_state(pip) == SG_RESOURCESTATE_VALID);
    metal_mock_render_pipeline_info_t info = {0};
    T(metal_mock_render_pipeline_info(sg_mtl_query_pipeline_info(pip).rps, &info));
    T(info.vertex_layouts[MTL_VB_SLOT(0)].step_function == MTLVertexStepFunctionPerVertex);
    T(info.vertex_layouts[MTL_VB_SLOT(1)].step_function == MTLVertexStepFunctionPerInstance);
    T(info.vertex_layouts[MTL_VB_SLOT(1)].stride == 16);
    T(info.vertex_layouts[MTL_VB_SLOT(1)].step_rate == 1);
    teardown();
}

UTEST(sokol_gfx_metal, pipeline_mrt) {
    setup();
    sg_shader shd = make_shader();
    sg_pipeline pip = sg_make_pipeline(&(sg_pipeline_desc){
        .shader = shd,
        .layout.attrs[0].format = SG_VERTEXFORMAT_FLOAT3,
        .color_count = 3,
        .colors = {
            [0] = { .pixel_format = SG_PIXELFORMAT_RGBA8, .write_mask = SG_COLORMASK_R },
            [1] = { .pixel_format = SG_PIXELFORMAT_RGBA8, .write_mask = SG_COLORMASK_RG },
            [2] = { .pixel_format = SG_PIXELFORMAT_RGBA32F, .write_mask = SG_COLORMASK_RGBA },
        },
        .depth.pixel_format = SG_PIXELFORMAT_NONE,
        .sample_count = 1,
    });
    T(sg_query_pipeline_state(pip) == SG_RESOURCESTATE_VALID);
    metal_mock_render_pipeline_info_t info = {0};
    T(metal_mock_render_pipeline_info(sg_mtl_query_pipeline_info(pip).rps, &info));
    T(info.color_attachments[0].write_mask == MTLColorWriteMaskRed);
    T(info.color_attachments[1].write_mask == (MTLColorWriteMaskRed|MTLColorWriteMaskGreen));
    T(info.color_attachments[2].pixel_format == MTLPixelFormatRGBA32Float);
    T(info.depth_attachment_pixel_format == MTLPixelFormatInvalid);
    teardown();
}

UTEST(sokol_gfx_metal, create_pipeline_rps_failed) {
    setup();
    sg_shader shd = make_shader();
    metal_mock_fail_next(METAL_MOCK_OBJ_RENDER_PIPELINE, 1);
    sg_pipeline pip = make_pipeline(shd);
    T(sg_query_pipeline_state(pip) == SG_RESOURCESTATE_FAILED);
    T(logged(SG_LOGITEM_METAL_CREATE_RPS_FAILED));
    teardown();
}

UTEST(sokol_gfx_metal, create_pipeline_dss_failed) {
    setup();
    sg_shader shd = make_shader();
    metal_mock_fail_next(METAL_MOCK_OBJ_DEPTH_STENCIL, 1);
    sg_pipeline pip = make_pipeline(shd);
    T(sg_query_pipeline_state(pip) == SG_RESOURCESTATE_FAILED);
    T(logged(SG_LOGITEM_METAL_CREATE_DSS_FAILED));
    teardown();
}

UTEST(sokol_gfx_metal, create_render_pipeline_storage_buffer_mutability) {
    setup();
    sg_shader shd = sg_make_shader(&(sg_shader_desc){
        .vertex_func.source = "vs_source",
        .fragment_func.source = "fs_source",
        .views[0].storage_buffer = {
            .stage = SG_SHADERSTAGE_VERTEX, .readonly = true, .msl_buffer_n = 8,
        },
        .views[1].storage_buffer = {
            .stage = SG_SHADERSTAGE_FRAGMENT, .readonly = true, .msl_buffer_n = 9,
        },
        .views[2].storage_buffer = {
            .stage = SG_SHADERSTAGE_FRAGMENT, .readonly = false, .msl_buffer_n = 10,
        },
    });
    sg_pipeline pip = make_pipeline(shd);
    T(sg_query_pipeline_state(pip) == SG_RESOURCESTATE_VALID);
    metal_mock_render_pipeline_info_t info = {0};
    T(metal_mock_render_pipeline_info(sg_mtl_query_pipeline_info(pip).rps, &info));
    T(info.vertex_buffer_mutability[MTL_VB_SLOT(0)] == MTLMutabilityImmutable);
    T(info.vertex_buffer_mutability[8] == MTLMutabilityImmutable);
    T(info.fragment_buffer_mutability[9] == MTLMutabilityImmutable);
    // read/write storage buffers in the fragment stage must stay mutable
    T(info.fragment_buffer_mutability[10] == MTLMutabilityDefault);
    teardown();
}

UTEST(sokol_gfx_metal, create_compute_pipeline) {
    setup();
    sg_shader shd = sg_make_shader(&(sg_shader_desc){
        .compute_func.source = "cs_source",
        .mtl_threads_per_threadgroup = { .x = 32, .y = 1, .z = 1 },
        .views[0].storage_buffer = {
            .stage = SG_SHADERSTAGE_COMPUTE, .readonly = true, .msl_buffer_n = 8,
        },
        .views[1].storage_buffer = {
            .stage = SG_SHADERSTAGE_COMPUTE, .readonly = false, .msl_buffer_n = 9,
        },
    });
    sg_pipeline pip = sg_make_pipeline(&(sg_pipeline_desc){
        .compute = true,
        .shader = shd,
        .label = "compute-pip",
    });
    T(sg_query_pipeline_state(pip) == SG_RESOURCESTATE_VALID);
    // the MTLComputePipelineState is not exposed by the public query API, get
    // it from the compute encoder after binding the pipeline
    sg_begin_pass(&(sg_pass){ .compute = true });
    sg_apply_pipeline(pip);
    metal_mock_compute_pipeline_info_t info = {0};
    T(metal_mock_compute_pipeline_info(metal_mock_compute_encoder_state()->pipeline_state, &info));
    T(info.threadgroup_size_is_multiple_of_thread_execution_width);
    T(info.buffer_mutability[8] == MTLMutabilityImmutable);
    T(info.buffer_mutability[9] == MTLMutabilityDefault);
    T_LABEL(info.label, "compute-pip");
    sg_end_pass();
    sg_commit();
    teardown();
}

UTEST(sokol_gfx_metal, create_compute_pipeline_failed) {
    setup();
    sg_shader shd = make_compute_shader();
    metal_mock_fail_next(METAL_MOCK_OBJ_COMPUTE_PIPELINE, 1);
    sg_pipeline pip = sg_make_pipeline(&(sg_pipeline_desc){ .compute = true, .shader = shd });
    T(sg_query_pipeline_state(pip) == SG_RESOURCESTATE_FAILED);
    T(logged(SG_LOGITEM_METAL_CREATE_CPS_FAILED));
    teardown();
}

//== views =====================================================================
UTEST(sokol_gfx_metal, create_texture_view) {
    setup();
    sg_image img = sg_make_image(&(sg_image_desc){
        .type = SG_IMAGETYPE_ARRAY,
        .width = 8,
        .height = 8,
        .num_slices = 4,
        .num_mipmaps = 2,
        .pixel_format = SG_PIXELFORMAT_RGBA8,
        .data = { .ptr = scratch, .size = 4 * 8 * 8 * 4 + 4 * 4 * 4 * 4 },
    });
    metal_mock_clear_calls();
    sg_view view = sg_make_view(&(sg_view_desc){
        .texture = {
            .image = img,
            .mip_levels = { .base = 1, .count = 1 },
            .slices = { .base = 2, .count = 2 },
        },
    });
    T(sg_query_view_state(view) == SG_RESOURCESTATE_VALID);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_newTextureViewWithPixelFormat) == 1);
    const metal_mock_call_t* call = metal_mock_last_call(METAL_MOCK_FUNC_newTextureViewWithPixelFormat);
    T(call->args[0].u == MTLPixelFormatRGBA8Unorm);
    T(call->args[1].u == MTLTextureType2DArray);
    T(call->args[2].u == 1);    // mip level base
    T(call->args[3].u == 1);    // mip level count
    T(call->args[4].u == 2);    // slice base
    T(call->args[5].u == 2);    // slice count
    // a texture view is tracked as its own object kind
    T(metal_mock_live_objects(METAL_MOCK_OBJ_TEXTURE_VIEW) == 1);
    teardown();
}

UTEST(sokol_gfx_metal, create_texture_view_failed) {
    setup();
    sg_image img = sg_make_image(&(sg_image_desc){
        .width = 16,
        .height = 16,
        .pixel_format = SG_PIXELFORMAT_RGBA8,
        .data = { .ptr = scratch, .size = 16 * 16 * 4 },
    });
    metal_mock_clear_calls();
    metal_mock_fail_next(METAL_MOCK_OBJ_TEXTURE_VIEW, 1);
    sg_view view = sg_make_view(&(sg_view_desc){ .texture.image = img });
    T(sg_query_view_state(view) == SG_RESOURCESTATE_FAILED);
    T(logged(SG_LOGITEM_METAL_CREATE_TEXTUREVIEW_FAILED));
    T(metal_mock_count_calls(METAL_MOCK_FUNC_newTextureViewWithPixelFormat) == 1);
    T(metal_mock_num_created(METAL_MOCK_OBJ_TEXTURE_VIEW) == 0);
    teardown();
    T(metal_mock_live_objects(METAL_MOCK_OBJ_TEXTURE_VIEW) == 0);
}

UTEST(sokol_gfx_metal, create_texture_view_failed_second_slot) {
    setup();
    // a write_transient image has one MTLTexture per inflight frame, so
    // _sg_mtl_create_view() creates one texture view per slot
    sg_image img = sg_make_image(&(sg_image_desc){
        .width = 16,
        .height = 16,
        .pixel_format = SG_PIXELFORMAT_RGBA8,
        .usage.write_transient = true,
    });
    metal_mock_clear_calls();
    // let the second slot fail, the view of the first slot is already created
    metal_mock_fail_next_after(METAL_MOCK_OBJ_TEXTURE_VIEW, 1, 1);
    sg_view view = sg_make_view(&(sg_view_desc){ .texture.image = img });
    T(sg_query_view_state(view) == SG_RESOURCESTATE_FAILED);
    T(logged(SG_LOGITEM_METAL_CREATE_TEXTUREVIEW_FAILED));
    T(metal_mock_count_calls(METAL_MOCK_FUNC_newTextureViewWithPixelFormat) == 2);
    // only the view of the first slot was actually created
    T(metal_mock_num_created(METAL_MOCK_OBJ_TEXTURE_VIEW) == 1);
    T(metal_mock_live_objects(METAL_MOCK_OBJ_TEXTURE_VIEW) == 1);
    teardown();
    // the view of the first slot must be released exactly once
    T(metal_mock_live_objects(METAL_MOCK_OBJ_TEXTURE_VIEW) == 0);
}

UTEST(sokol_gfx_metal, create_storage_image_view) {
    setup();
    sg_image img = sg_make_image(&(sg_image_desc){
        .width = 16,
        .height = 16,
        .pixel_format = SG_PIXELFORMAT_RGBA8,
        .usage = { .storage_image = true },
    });
    metal_mock_clear_calls();
    sg_view view = sg_make_view(&(sg_view_desc){ .storage_image.image = img });
    T(sg_query_view_state(view) == SG_RESOURCESTATE_VALID);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_newTextureViewWithPixelFormat) == 1);
    teardown();
}

UTEST(sokol_gfx_metal, create_attachment_view_no_mtl_object) {
    setup();
    sg_image img = sg_make_image(&(sg_image_desc){
        .width = 16,
        .height = 16,
        .pixel_format = SG_PIXELFORMAT_RGBA8,
        .usage = { .color_attachment = true },
    });
    metal_mock_clear_calls();
    sg_view view = sg_make_view(&(sg_view_desc){ .color_attachment.image = img });
    T(sg_query_view_state(view) == SG_RESOURCESTATE_VALID);
    // attachment views reuse the image's MTLTexture, no texture view is created
    T(metal_mock_count_calls(METAL_MOCK_FUNC_newTextureViewWithPixelFormat) == 0);
    T(metal_mock_live_objects(METAL_MOCK_OBJ_TEXTURE_VIEW) == 0);
    teardown();
}

//== passes ====================================================================
UTEST(sokol_gfx_metal, swapchain_pass) {
    setup();
    swapchain_t sc = make_swapchain(64, 32, 1, true);
    metal_mock_clear_calls();
    sg_begin_pass(&(sg_pass){
        .action = {
            .colors[0] = { .load_action = SG_LOADACTION_CLEAR, .clear_value = { 0.25f, 0.5f, 0.75f, 1.0f } },
            .depth = { .load_action = SG_LOADACTION_CLEAR, .clear_value = 0.5f },
            .stencil = { .load_action = SG_LOADACTION_CLEAR, .clear_value = 7 },
        },
        .swapchain = swapchain(&sc),
    });
    T(metal_mock_count_calls(METAL_MOCK_FUNC_commandBufferWithUnretainedReferences) == 1);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_enqueue) == 1);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_addCompletedHandler) == 1);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_renderCommandEncoderWithDescriptor) == 1);
    const metal_mock_render_pass_info_t* pass = metal_mock_last_render_pass();
    T(pass->num_color_attachments == 1);
    T(pass->color_attachments[0].load_action == MTLLoadActionClear);
    T(pass->color_attachments[0].store_action == MTLStoreActionStore);
    T(pass->color_attachments[0].clear_color.red == 0.25);
    T(pass->color_attachments[0].resolve_texture == 0);
    T(pass->has_depth_attachment);
    T(pass->depth_attachment.texture == sc.depth_tex);
    T(pass->depth_attachment.clear_depth == 0.5);
    T(pass->has_stencil_attachment);
    T(pass->stencil_attachment.clear_stencil == 7);
    T(sg_mtl_render_command_encoder() != 0);
    sg_end_pass();
    T(metal_mock_count_calls(METAL_MOCK_FUNC_endEncoding) == 1);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_presentDrawable) == 1);
    sg_commit();
    T(metal_mock_count_calls(METAL_MOCK_FUNC_commit) == 1);
    teardown();
    discard_swapchain(&sc);
}

UTEST(sokol_gfx_metal, swapchain_pass_retained_cmd_buffer) {
    setup_with((setup_desc_t){ .retained_cmd_buffer = true });
    swapchain_t sc = make_swapchain(64, 32, 1, true);
    sg_begin_pass(&(sg_pass){ .swapchain = swapchain(&sc) });
    T(metal_mock_count_calls(METAL_MOCK_FUNC_commandBuffer) == 1);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_commandBufferWithUnretainedReferences) == 0);
    sg_end_pass();
    sg_commit();
    teardown();
    discard_swapchain(&sc);
}

UTEST(sokol_gfx_metal, swapchain_pass_msaa) {
    setup();
    swapchain_t sc = make_swapchain(64, 32, 4, true);
    metal_mock_clear_calls();
    sg_begin_pass(&(sg_pass){ .swapchain = swapchain(&sc) });
    const metal_mock_render_pass_info_t* pass = metal_mock_last_render_pass();
    T(pass->color_attachments[0].texture == sc.msaa_tex);
    T(pass->color_attachments[0].resolve_texture != 0);
    T(pass->color_attachments[0].store_action == MTLStoreActionMultisampleResolve);
    sg_end_pass();
    sg_commit();
    teardown();
    discard_swapchain(&sc);
}

UTEST(sokol_gfx_metal, swapchain_pass_no_depth) {
    setup();
    swapchain_t sc = make_swapchain(64, 32, 1, false);
    metal_mock_clear_calls();
    sg_begin_pass(&(sg_pass){
        .action.colors[0] = { .load_action = SG_LOADACTION_DONTCARE },
        .swapchain = swapchain(&sc),
    });
    const metal_mock_render_pass_info_t* pass = metal_mock_last_render_pass();
    T(!pass->has_depth_attachment);
    T(pass->color_attachments[0].load_action == MTLLoadActionDontCare);
    sg_end_pass();
    sg_commit();
    teardown();
    discard_swapchain(&sc);
}

UTEST(sokol_gfx_metal, swapchain_pass_no_drawable) {
    // a null drawable is rejected by the validation layer, test the backend bail-out path
    setup_with((setup_desc_t){ .disable_validation = true });
    metal_mock_clear_calls();
    sg_begin_pass(&(sg_pass){
        .swapchain = {
            .width = 64, .height = 32, .sample_count = 1,
            .color_format = SG_PIXELFORMAT_BGRA8,
            .depth_format = SG_PIXELFORMAT_NONE,
        },
    });
    T(metal_mock_count_calls(METAL_MOCK_FUNC_renderCommandEncoderWithDescriptor) == 0);
    sg_end_pass();
    sg_commit();
    teardown();
}

UTEST(sokol_gfx_metal, swapchain_pass_encoder_failed) {
    setup();
    swapchain_t sc = make_swapchain(64, 32, 1, true);
    metal_mock_fail_next(METAL_MOCK_OBJ_RENDER_ENCODER, 1);
    sg_begin_pass(&(sg_pass){ .swapchain = swapchain(&sc) });
    T(sg_mtl_render_command_encoder() == 0);
    sg_end_pass();
    sg_commit();
    teardown();
    discard_swapchain(&sc);
}

UTEST(sokol_gfx_metal, offscreen_pass_load_store_actions) {
    setup();
    sg_image color_img = sg_make_image(&(sg_image_desc){
        .width = 32, .height = 32,
        .pixel_format = SG_PIXELFORMAT_RGBA8,
        .usage = { .color_attachment = true },
    });
    sg_image depth_img = sg_make_image(&(sg_image_desc){
        .width = 32, .height = 32,
        .pixel_format = SG_PIXELFORMAT_DEPTH_STENCIL,
        .usage = { .depth_stencil_attachment = true },
    });
    sg_view color_view = sg_make_view(&(sg_view_desc){ .color_attachment.image = color_img });
    sg_view ds_view = sg_make_view(&(sg_view_desc){ .depth_stencil_attachment.image = depth_img });

    const sg_load_action loads[3] = { SG_LOADACTION_CLEAR, SG_LOADACTION_LOAD, SG_LOADACTION_DONTCARE };
    const MTLLoadAction expected_loads[3] = { MTLLoadActionClear, MTLLoadActionLoad, MTLLoadActionDontCare };
    const sg_store_action stores[2] = { SG_STOREACTION_STORE, SG_STOREACTION_DONTCARE };
    const MTLStoreAction expected_stores[2] = { MTLStoreActionStore, MTLStoreActionDontCare };
    for (int l = 0; l < 3; l++) {
        for (int s = 0; s < 2; s++) {
            sg_begin_pass(&(sg_pass){
                .action = {
                    .colors[0] = { .load_action = loads[l], .store_action = stores[s] },
                    .depth = { .load_action = loads[l], .store_action = stores[s] },
                    .stencil = { .load_action = loads[l], .store_action = stores[s] },
                },
                .attachments = { .colors[0] = color_view, .depth_stencil = ds_view },
            });
            const metal_mock_render_pass_info_t* pass = metal_mock_last_render_pass();
            T(pass->color_attachments[0].load_action == expected_loads[l]);
            T(pass->color_attachments[0].store_action == expected_stores[s]);
            T(pass->has_depth_attachment);
            T(pass->depth_attachment.load_action == expected_loads[l]);
            T(pass->has_stencil_attachment);
            sg_end_pass();
        }
    }
    // no drawable in an offscreen pass
    T(metal_mock_count_calls(METAL_MOCK_FUNC_presentDrawable) == 0);
    sg_commit();
    teardown();
}

// depth and stencil store actions must be independent
UTEST(sokol_gfx_metal, offscreen_pass_depth_stencil_store_actions) {
    setup();
    sg_image depth_img = sg_make_image(&(sg_image_desc){
        .width = 32, .height = 32,
        .pixel_format = SG_PIXELFORMAT_DEPTH_STENCIL,
        .usage = { .depth_stencil_attachment = true },
    });
    sg_view ds_view = sg_make_view(&(sg_view_desc){ .depth_stencil_attachment.image = depth_img });
    const sg_store_action stores[2] = { SG_STOREACTION_STORE, SG_STOREACTION_DONTCARE };
    const MTLStoreAction expected_stores[2] = { MTLStoreActionStore, MTLStoreActionDontCare };
    for (int d = 0; d < 2; d++) {
        for (int s = 0; s < 2; s++) {
            sg_begin_pass(&(sg_pass){
                .action = {
                    .depth = { .load_action = SG_LOADACTION_CLEAR, .store_action = stores[d] },
                    .stencil = { .load_action = SG_LOADACTION_CLEAR, .store_action = stores[s] },
                },
                .attachments = { .depth_stencil = ds_view },
            });
            const metal_mock_render_pass_info_t* pass = metal_mock_last_render_pass();
            T(pass->has_depth_attachment);
            T(pass->has_stencil_attachment);
            T(pass->depth_attachment.store_action == expected_stores[d]);
            T(pass->stencil_attachment.store_action == expected_stores[s]);
            sg_end_pass();
        }
    }
    sg_commit();
    teardown();
}

UTEST(sokol_gfx_metal, offscreen_pass_msaa_resolve) {
    setup();
    sg_image msaa_img = sg_make_image(&(sg_image_desc){
        .width = 32, .height = 32, .sample_count = 4,
        .pixel_format = SG_PIXELFORMAT_RGBA8,
        .usage = { .color_attachment = true },
    });
    sg_image resolve_img = sg_make_image(&(sg_image_desc){
        .width = 32, .height = 32, .sample_count = 1,
        .pixel_format = SG_PIXELFORMAT_RGBA8,
        .usage = { .resolve_attachment = true },
    });
    sg_view color_view = sg_make_view(&(sg_view_desc){ .color_attachment.image = msaa_img });
    sg_view resolve_view = sg_make_view(&(sg_view_desc){ .resolve_attachment.image = resolve_img });
    sg_begin_pass(&(sg_pass){
        .attachments = { .colors[0] = color_view, .resolves[0] = resolve_view },
    });
    const metal_mock_render_pass_info_t* pass = metal_mock_last_render_pass();
    T(pass->color_attachments[0].texture == sg_mtl_query_image_info(msaa_img).tex[0]);
    T(pass->color_attachments[0].resolve_texture == sg_mtl_query_image_info(resolve_img).tex[0]);
    // default store action is 'store', which resolves and stores
    T(pass->color_attachments[0].store_action == MTLStoreActionStoreAndMultisampleResolve);
    sg_end_pass();
    // ...and 'dontcare' only resolves
    sg_begin_pass(&(sg_pass){
        .attachments = { .colors[0] = color_view, .resolves[0] = resolve_view },
        .action.colors[0].store_action = SG_STOREACTION_DONTCARE,
    });
    pass = metal_mock_last_render_pass();
    T(pass->color_attachments[0].store_action == MTLStoreActionMultisampleResolve);
    sg_end_pass();
    sg_commit();
    teardown();
}

UTEST(sokol_gfx_metal, offscreen_pass_cube_slice) {
    setup();
    sg_image img = sg_make_image(&(sg_image_desc){
        .type = SG_IMAGETYPE_CUBE,
        .width = 16, .height = 16,
        .pixel_format = SG_PIXELFORMAT_RGBA8,
        .usage = { .color_attachment = true },
    });
    sg_view view = sg_make_view(&(sg_view_desc){
        .color_attachment = { .image = img, .slice = 3 },
    });
    sg_begin_pass(&(sg_pass){ .attachments.colors[0] = view });
    const metal_mock_render_pass_info_t* pass = metal_mock_last_render_pass();
    T(pass->color_attachments[0].slice == 3);
    T(pass->color_attachments[0].depth_plane == 0);
    sg_end_pass();
    sg_commit();
    teardown();
}

UTEST(sokol_gfx_metal, offscreen_pass_3d_depth_plane) {
    setup();
    sg_image img = sg_make_image(&(sg_image_desc){
        .type = SG_IMAGETYPE_3D,
        .width = 16, .height = 16, .num_slices = 4,
        .pixel_format = SG_PIXELFORMAT_RGBA8,
        .usage = { .color_attachment = true },
    });
    // NOTE: the validation layer only allows slice 0 on 3D attachment views, so
    // depthPlane can never be anything but 0 here. This is a known restriction
    // tracked in https://github.com/floooh/sokol/issues/1302, not a bug to report.
    sg_view view = sg_make_view(&(sg_view_desc){
        .color_attachment = { .image = img },
    });
    sg_begin_pass(&(sg_pass){ .attachments.colors[0] = view });
    const metal_mock_render_pass_info_t* pass = metal_mock_last_render_pass();
    T(pass->color_attachments[0].depth_plane == 0);
    T(pass->color_attachments[0].slice == 0);
    sg_end_pass();
    sg_commit();
    teardown();
}

UTEST(sokol_gfx_metal, offscreen_pass_mrt) {
    setup();
    sg_view views[3];
    for (int i = 0; i < 3; i++) {
        sg_image img = sg_make_image(&(sg_image_desc){
            .width = 16, .height = 16,
            .pixel_format = SG_PIXELFORMAT_RGBA8,
            .usage = { .color_attachment = true },
        });
        views[i] = sg_make_view(&(sg_view_desc){ .color_attachment.image = img });
    }
    sg_begin_pass(&(sg_pass){
        .attachments.colors = { views[0], views[1], views[2] },
    });
    const metal_mock_render_pass_info_t* pass = metal_mock_last_render_pass();
    T(pass->num_color_attachments == 3);
    T(pass->color_attachments[2].texture != 0);
    sg_end_pass();
    sg_commit();
    teardown();
}

UTEST(sokol_gfx_metal, compute_pass) {
    setup();
    metal_mock_clear_calls();
    sg_begin_pass(&(sg_pass){ .compute = true, .label = "compute-pass" });
    T(metal_mock_count_calls(METAL_MOCK_FUNC_computeCommandEncoder) == 1);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_renderCommandEncoderWithDescriptor) == 0);
    T(sg_mtl_compute_command_encoder() != 0);
    sg_end_pass();
    T(metal_mock_count_calls(METAL_MOCK_FUNC_endEncoding) == 1);
    sg_commit();
    teardown();
}

UTEST(sokol_gfx_metal, compute_pass_encoder_failed) {
    setup();
    metal_mock_fail_next(METAL_MOCK_OBJ_COMPUTE_ENCODER, 1);
    sg_begin_pass(&(sg_pass){ .compute = true });
    T(sg_mtl_compute_command_encoder() == 0);
    sg_end_pass();
    sg_commit();
    teardown();
}

UTEST(sokol_gfx_metal, multiple_frames) {
    setup();
    swapchain_t sc = make_swapchain(64, 32, 1, true);
    for (int i = 0; i < 4; i++) {
        sg_begin_pass(&(sg_pass){ .swapchain = swapchain(&sc) });
        sg_end_pass();
        sg_commit();
    }
    T(metal_mock_count_calls(METAL_MOCK_FUNC_commit) == 4);
    teardown();
    discard_swapchain(&sc);
}

//== render state, bindings, draws =============================================
UTEST(sokol_gfx_metal, apply_viewport_and_scissor) {
    setup();
    swapchain_t sc = make_swapchain(64, 32, 1, true);
    sg_begin_pass(&(sg_pass){ .swapchain = swapchain(&sc) });
    sg_apply_viewport(4, 8, 16, 12, true);
    sg_apply_scissor_rect(2, 4, 8, 6, true);
    const metal_mock_render_encoder_state_t* state = metal_mock_render_encoder_state();
    T(state->viewport.originX == 4.0);
    T(state->viewport.originY == 8.0);
    T(state->viewport.width == 16.0);
    T(state->viewport.height == 12.0);
    T(state->viewport.znear == 0.0);
    T(state->viewport.zfar == 1.0);
    T(state->scissor_rect.x == 2);
    T(state->scissor_rect.y == 4);
    T(state->scissor_rect.width == 8);
    T(state->scissor_rect.height == 6);
    // origin-bottom-left flips the y coordinate
    sg_apply_viewport(4, 8, 16, 12, false);
    T(state->viewport.originY == (32.0 - (8.0 + 12.0)));
    sg_end_pass();
    sg_commit();
    teardown();
    discard_swapchain(&sc);
}

UTEST(sokol_gfx_metal, apply_pipeline) {
    setup();
    swapchain_t sc = make_swapchain(64, 32, 1, true);
    sg_shader shd = make_shader();
    sg_pipeline pip = sg_make_pipeline(&(sg_pipeline_desc){
        .shader = shd,
        .layout.attrs[0].format = SG_VERTEXFORMAT_FLOAT3,
        .colors[0].pixel_format = SG_PIXELFORMAT_BGRA8,
        .cull_mode = SG_CULLMODE_FRONT,
        .face_winding = SG_FACEWINDING_CW,
        .depth = { .pixel_format = SG_PIXELFORMAT_DEPTH_STENCIL, .bias = 1.0f, .bias_slope_scale = 2.0f, .bias_clamp = 3.0f },
        .stencil = { .enabled = true, .ref = 0x7F },
        .blend_color = { 0.1f, 0.2f, 0.3f, 0.4f },
    });
    sg_begin_pass(&(sg_pass){ .swapchain = swapchain(&sc) });
    sg_apply_pipeline(pip);
    const metal_mock_render_encoder_state_t* state = metal_mock_render_encoder_state();
    T(state->pipeline_state == sg_mtl_query_pipeline_info(pip).rps);
    T(state->depth_stencil_state == sg_mtl_query_pipeline_info(pip).dss);
    T(state->cull_mode == MTLCullModeFront);
    T(state->winding == MTLWindingClockwise);
    T(state->stencil_ref == 0x7F);
    T(state->blend_color[0] == 0.1f);
    T(state->depth_bias == 1.0f);
    T(state->depth_bias_slope_scale == 2.0f);
    T(state->depth_bias_clamp == 3.0f);
    // re-applying the same pipeline is filtered by the frontend state cache
    const int num_calls = metal_mock_count_calls(METAL_MOCK_FUNC_setRenderPipelineState);
    sg_apply_pipeline(pip);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_setRenderPipelineState) == num_calls);
    sg_end_pass();
    sg_commit();
    teardown();
    discard_swapchain(&sc);
}

static sg_pipeline make_dyn_state_pipeline(sg_shader shd, uint8_t stencil_ref, sg_color blend_color) {
    return sg_make_pipeline(&(sg_pipeline_desc){
        .shader = shd,
        .layout.attrs[0].format = SG_VERTEXFORMAT_FLOAT3,
        .colors[0].pixel_format = SG_PIXELFORMAT_BGRA8,
        .depth.pixel_format = SG_PIXELFORMAT_DEPTH_STENCIL,
        .stencil = { .enabled = true, .ref = stencil_ref },
        .blend_color = blend_color,
    });
}

static bool mtl_blend_color_is(sg_color c) {
    const float* bc = metal_mock_render_encoder_state()->blend_color;
    return (bc[0] == c.r) && (bc[1] == c.g) && (bc[2] == c.b) && (bc[3] == c.a);
}

UTEST(sokol_gfx_metal, apply_stencil_ref) {
    setup();
    swapchain_t sc = make_swapchain(64, 32, 1, true);
    sg_shader shd = make_shader();
    sg_pipeline pip = make_dyn_state_pipeline(shd, 3, (sg_color){0});
    sg_begin_pass(&(sg_pass){ .swapchain = swapchain(&sc) });
    sg_apply_pipeline(pip);
    const metal_mock_render_encoder_state_t* state = metal_mock_render_encoder_state();
    T(state->stencil_ref == 3);
    metal_mock_clear_calls();
    sg_apply_stencil_ref(0x42);
    T(state->stencil_ref == 0x42);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_setStencilReferenceValue) == 1);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_setRenderPipelineState) == 0);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_setDepthStencilState) == 0);
    T(sg_query_stats().cur_frame.metal.pipeline.num_set_stencil_reference_value > 0);
    // a draw after the call uses the current ref
    sg_apply_bindings(&(sg_bindings){ .vertex_buffers[0] = make_vbuf() });
    sg_draw(0, 3, 1);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_drawPrimitives) == 1);
    T(state->stencil_ref == 0x42);
    // the same pipeline again is not filtered and restores the ref of the pipeline
    sg_apply_pipeline(pip);
    T(state->stencil_ref == 3);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_setRenderPipelineState) == 1);
    // after that the frontend state cache works again
    sg_apply_pipeline(pip);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_setRenderPipelineState) == 1);
    sg_end_pass();
    sg_commit();
    T(num_log_items == 0);
    teardown();
    discard_swapchain(&sc);
}

UTEST(sokol_gfx_metal, apply_blend_color) {
    setup();
    const sg_color c0 = { 0.1f, 0.2f, 0.3f, 0.4f };
    const sg_color c1 = { 0.5f, 0.6f, 0.7f, 0.8f };
    swapchain_t sc = make_swapchain(64, 32, 1, true);
    sg_shader shd = make_shader();
    sg_pipeline pip = make_dyn_state_pipeline(shd, 0, c0);
    sg_begin_pass(&(sg_pass){ .swapchain = swapchain(&sc) });
    sg_apply_pipeline(pip);
    T(mtl_blend_color_is(c0));
    metal_mock_clear_calls();
    sg_apply_blend_color(c1);
    T(mtl_blend_color_is(c1));
    T(metal_mock_count_calls(METAL_MOCK_FUNC_setBlendColor) == 1);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_setRenderPipelineState) == 0);
    T(sg_query_stats().cur_frame.metal.pipeline.num_set_blend_color > 0);
    // a draw after the call uses the current blend color
    sg_apply_bindings(&(sg_bindings){ .vertex_buffers[0] = make_vbuf() });
    sg_draw(0, 3, 1);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_drawPrimitives) == 1);
    T(mtl_blend_color_is(c1));
    // the same pipeline again is not filtered and restores the blend color of the pipeline
    sg_apply_pipeline(pip);
    T(mtl_blend_color_is(c0));
    T(metal_mock_count_calls(METAL_MOCK_FUNC_setRenderPipelineState) == 1);
    sg_apply_pipeline(pip);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_setRenderPipelineState) == 1);
    sg_end_pass();
    sg_commit();
    T(num_log_items == 0);
    teardown();
    discard_swapchain(&sc);
}

// calls which fail validation or are skipped don't reach the Metal backend
UTEST(sokol_gfx_metal, apply_stencil_ref_blend_color_validation_skips_backend) {
    setup();
    swapchain_t sc = make_swapchain(64, 32, 1, true);
    sg_shader shd = make_shader();
    sg_pipeline pip = make_dyn_state_pipeline(shd, 3, (sg_color){0});
    sg_pipeline failed_pip = sg_alloc_pipeline();
    sg_fail_pipeline(failed_pip);
    sg_pipeline cpip = sg_make_pipeline(&(sg_pipeline_desc){ .shader = make_compute_shader(), .compute = true });
    metal_mock_clear_calls();
    // outside a pass
    sg_apply_stencil_ref(1);
    sg_apply_blend_color((sg_color){ 1.0f, 1.0f, 1.0f, 1.0f });
    T(num_log_items == 0);
    sg_begin_pass(&(sg_pass){ .swapchain = swapchain(&sc) });
    // no pipeline applied
    sg_apply_stencil_ref(1);
    T(logged(SG_LOGITEM_VALIDATE_ASREF_NO_PIPELINE));
    sg_apply_blend_color((sg_color){ 1.0f, 1.0f, 1.0f, 1.0f });
    T(logged(SG_LOGITEM_VALIDATE_ABC_NO_PIPELINE));
    T(metal_mock_count_calls(METAL_MOCK_FUNC_setStencilReferenceValue) == 0);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_setBlendColor) == 0);
    // a failed pipeline after a valid pipeline
    sg_apply_pipeline(pip);
    sg_apply_pipeline(failed_pip);
    metal_mock_clear_calls();
    reset_log();
    sg_apply_stencil_ref(2);
    sg_apply_blend_color((sg_color){ 1.0f, 1.0f, 1.0f, 1.0f });
    T(num_log_items == 0);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_setStencilReferenceValue) == 0);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_setBlendColor) == 0);
    // a destroyed pipeline
    sg_apply_pipeline(pip);
    sg_destroy_pipeline(pip);
    metal_mock_clear_calls();
    sg_apply_stencil_ref(2);
    T(logged(SG_LOGITEM_VALIDATE_ASREF_PIPELINE_ALIVE));
    sg_apply_blend_color((sg_color){ 1.0f, 1.0f, 1.0f, 1.0f });
    T(logged(SG_LOGITEM_VALIDATE_ABC_PIPELINE_ALIVE));
    T(metal_mock_count_calls(METAL_MOCK_FUNC_setStencilReferenceValue) == 0);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_setBlendColor) == 0);
    sg_end_pass();
    // in a compute pass
    sg_begin_pass(&(sg_pass){ .compute = true });
    sg_apply_pipeline(cpip);
    reset_log();
    sg_apply_stencil_ref(2);
    T(logged(SG_LOGITEM_VALIDATE_ASREF_RENDERPASS_EXPECTED));
    sg_apply_blend_color((sg_color){ 1.0f, 1.0f, 1.0f, 1.0f });
    T(logged(SG_LOGITEM_VALIDATE_ABC_RENDERPASS_EXPECTED));
    T(metal_mock_count_calls(METAL_MOCK_FUNC_setStencilReferenceValue) == 0);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_setBlendColor) == 0);
    sg_end_pass();
    sg_commit();
    teardown();
    discard_swapchain(&sc);
}

UTEST(sokol_gfx_metal, apply_bindings_vertex_and_index_buffers) {
    setup();
    swapchain_t sc = make_swapchain(64, 32, 1, true);
    sg_shader shd = make_shader();
    sg_pipeline pip = sg_make_pipeline(&(sg_pipeline_desc){
        .shader = shd,
        .layout = {
            .buffers = { [0].stride = 12, [1].stride = 16 },
            .attrs = {
                [0] = { .format = SG_VERTEXFORMAT_FLOAT3, .buffer_index = 0 },
                [1] = { .format = SG_VERTEXFORMAT_FLOAT4, .buffer_index = 1 },
            },
        },
        .index_type = SG_INDEXTYPE_UINT16,
        .depth.pixel_format = SG_PIXELFORMAT_DEPTH_STENCIL,
        .colors[0].pixel_format = SG_PIXELFORMAT_BGRA8,
    });
    sg_buffer vbuf0 = make_vbuf();
    sg_buffer vbuf1 = make_vbuf();
    sg_buffer ibuf = sg_make_buffer(&(sg_buffer_desc){
        .usage.index_buffer = true,
        .data = { .ptr = scratch, .size = 64 },
    });
    sg_begin_pass(&(sg_pass){ .swapchain = swapchain(&sc) });
    sg_apply_pipeline(pip);
    metal_mock_clear_calls();
    sg_apply_bindings(&(sg_bindings){
        .vertex_buffers = { vbuf0, vbuf1 },
        .vertex_buffer_offsets = { 0, 16 },
        .index_buffer = ibuf,
    });
    const metal_mock_render_encoder_state_t* state = metal_mock_render_encoder_state();
    T(state->vertex_buffers[MTL_VB_SLOT(0)].buffer == sg_mtl_query_buffer_info(vbuf0).buf[0]);
    T(state->vertex_buffers[MTL_VB_SLOT(0)].offset == 0);
    T(state->vertex_buffers[MTL_VB_SLOT(1)].buffer == sg_mtl_query_buffer_info(vbuf1).buf[0]);
    T(state->vertex_buffers[MTL_VB_SLOT(1)].offset == 16);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_setVertexBuffer) == 2);
    // same buffers, new offsets: only the offsets are updated
    metal_mock_clear_calls();
    sg_apply_bindings(&(sg_bindings){
        .vertex_buffers = { vbuf0, vbuf1 },
        .vertex_buffer_offsets = { 8, 32 },
        .index_buffer = ibuf,
    });
    T(metal_mock_count_calls(METAL_MOCK_FUNC_setVertexBuffer) == 0);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_setVertexBufferOffset) == 2);
    T(state->vertex_buffers[MTL_VB_SLOT(0)].offset == 8);
    T(state->vertex_buffers[MTL_VB_SLOT(1)].offset == 32);
    sg_end_pass();
    sg_commit();
    teardown();
    discard_swapchain(&sc);
}

UTEST(sokol_gfx_metal, apply_bindings_textures_and_samplers) {
    setup();
    swapchain_t sc = make_swapchain(64, 32, 1, true);
    sg_shader shd = sg_make_shader(&(sg_shader_desc){
        .vertex_func.source = "vs",
        .fragment_func.source = "fs",
        .views = {
            [0].texture = {
                .stage = SG_SHADERSTAGE_VERTEX,
                .image_type = SG_IMAGETYPE_2D,
                .sample_type = SG_IMAGESAMPLETYPE_FLOAT,
                .msl_texture_n = 0,
            },
            [1].texture = {
                .stage = SG_SHADERSTAGE_FRAGMENT,
                .image_type = SG_IMAGETYPE_2D,
                .sample_type = SG_IMAGESAMPLETYPE_FLOAT,
                .msl_texture_n = 1,
            },
        },
        .samplers = {
            [0] = { .stage = SG_SHADERSTAGE_VERTEX, .sampler_type = SG_SAMPLERTYPE_FILTERING, .msl_sampler_n = 0 },
            [1] = { .stage = SG_SHADERSTAGE_FRAGMENT, .sampler_type = SG_SAMPLERTYPE_FILTERING, .msl_sampler_n = 1 },
        },
        .texture_sampler_pairs = {
            [0] = { .stage = SG_SHADERSTAGE_VERTEX, .view_slot = 0, .sampler_slot = 0 },
            [1] = { .stage = SG_SHADERSTAGE_FRAGMENT, .view_slot = 1, .sampler_slot = 1 },
        },
    });
    sg_pipeline pip = make_pipeline(shd);
    sg_image img = make_2d_image();
    sg_view view0 = make_texture_view(img);
    sg_view view1 = make_texture_view(img);
    sg_sampler smp = sg_make_sampler(&(sg_sampler_desc){
        .min_filter = SG_FILTER_LINEAR, .mag_filter = SG_FILTER_LINEAR,
    });
    sg_begin_pass(&(sg_pass){ .swapchain = swapchain(&sc) });
    sg_apply_pipeline(pip);
    metal_mock_clear_calls();
    sg_apply_bindings(&(sg_bindings){
        .vertex_buffers[0] = make_vbuf(),
        .views = { view0, view1 },
        .samplers = { smp, smp },
    });
    const metal_mock_render_encoder_state_t* state = metal_mock_render_encoder_state();
    T(state->vertex_textures[0] != 0);
    T(state->fragment_textures[1] != 0);
    T(state->vertex_samplers[0] == sg_mtl_query_sampler_info(smp).smp);
    T(state->fragment_samplers[1] == sg_mtl_query_sampler_info(smp).smp);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_setVertexTexture) == 1);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_setFragmentTexture) == 1);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_setVertexSamplerState) == 1);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_setFragmentSamplerState) == 1);
    // identical bindings are filtered by the Metal backend's binding cache
    metal_mock_clear_calls();
    sg_apply_bindings(&(sg_bindings){
        .vertex_buffers[0] = make_vbuf(),
        .views = { view0, view1 },
        .samplers = { smp, smp },
    });
    T(metal_mock_count_calls(METAL_MOCK_FUNC_setVertexTexture) == 0);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_setFragmentSamplerState) == 0);
    sg_end_pass();
    sg_commit();
    teardown();
    discard_swapchain(&sc);
}

UTEST(sokol_gfx_metal, apply_bindings_storage_buffer) {
    setup();
    swapchain_t sc = make_swapchain(64, 32, 1, true);
    sg_shader shd = sg_make_shader(&(sg_shader_desc){
        .vertex_func.source = "vs",
        .fragment_func.source = "fs",
        .views[0].storage_buffer = {
            .stage = SG_SHADERSTAGE_VERTEX, .readonly = true, .msl_buffer_n = 8,
        },
    });
    sg_pipeline pip = make_pipeline(shd);
    sg_buffer sbuf = sg_make_buffer(&(sg_buffer_desc){
        .usage.storage_buffer = true,
        .data = { .ptr = scratch, .size = 256 },
    });
    sg_view sview = sg_make_view(&(sg_view_desc){ .storage_buffer.buffer = sbuf });
    sg_begin_pass(&(sg_pass){ .swapchain = swapchain(&sc) });
    sg_apply_pipeline(pip);
    metal_mock_clear_calls();
    sg_apply_bindings(&(sg_bindings){
        .vertex_buffers[0] = make_vbuf(),
        .views[0] = sview,
    });
    const metal_mock_render_encoder_state_t* state = metal_mock_render_encoder_state();
    T(state->vertex_buffers[8].buffer == sg_mtl_query_buffer_info(sbuf).buf[0]);
    sg_end_pass();
    sg_commit();
    teardown();
    discard_swapchain(&sc);
}

UTEST(sokol_gfx_metal, apply_uniforms) {
    setup();
    swapchain_t sc = make_swapchain(64, 32, 1, true);
    sg_shader shd = sg_make_shader(&(sg_shader_desc){
        .vertex_func.source = "vs",
        .fragment_func.source = "fs",
        .uniform_blocks = {
            [0] = { .stage = SG_SHADERSTAGE_VERTEX, .size = 64, .msl_buffer_n = 0 },
            [1] = { .stage = SG_SHADERSTAGE_FRAGMENT, .size = 32, .msl_buffer_n = 1 },
        },
    });
    sg_pipeline pip = make_pipeline(shd);
    sg_begin_pass(&(sg_pass){ .swapchain = swapchain(&sc) });
    // the uniform buffer is bound to all uniform block slots at pass start
    T(metal_mock_count_calls(METAL_MOCK_FUNC_setVertexBuffer) >= 8);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_setFragmentBuffer) >= 8);
    sg_apply_pipeline(pip);
    sg_apply_bindings(&(sg_bindings){ .vertex_buffers[0] = make_vbuf() });
    metal_mock_clear_calls();
    sg_apply_uniforms(0, &(sg_range){ .ptr = scratch, .size = 64 });
    sg_apply_uniforms(1, &(sg_range){ .ptr = scratch, .size = 32 });
    T(metal_mock_count_calls(METAL_MOCK_FUNC_setVertexBufferOffset) == 1);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_setFragmentBufferOffset) == 1);
    const metal_mock_call_t* vs_call = metal_mock_last_call(METAL_MOCK_FUNC_setVertexBufferOffset);
    T(vs_call->args[1].u == 0);     // uniform block 0 -> MSL buffer slot 0
    const metal_mock_call_t* fs_call = metal_mock_last_call(METAL_MOCK_FUNC_setFragmentBufferOffset);
    T(fs_call->args[1].u == 1);     // uniform block 1 -> MSL buffer slot 1
    T(fs_call->args[0].u >= 64);    // second block is behind the first, 256-byte aligned
    sg_end_pass();
    sg_commit();
    teardown();
    discard_swapchain(&sc);
}

UTEST(sokol_gfx_metal, draw_variants) {
    setup();
    swapchain_t sc = make_swapchain(64, 32, 1, true);
    sg_shader shd = make_shader();
    sg_pipeline pip = sg_make_pipeline(&(sg_pipeline_desc){
        .shader = shd,
        .layout.attrs[0].format = SG_VERTEXFORMAT_FLOAT3,
        .primitive_type = SG_PRIMITIVETYPE_TRIANGLE_STRIP,
        .depth.pixel_format = SG_PIXELFORMAT_DEPTH_STENCIL,
        .colors[0].pixel_format = SG_PIXELFORMAT_BGRA8,
    });
    sg_begin_pass(&(sg_pass){ .swapchain = swapchain(&sc) });
    sg_apply_pipeline(pip);
    sg_apply_bindings(&(sg_bindings){ .vertex_buffers[0] = make_vbuf() });
    metal_mock_clear_calls();
    // non-indexed
    sg_draw(0, 3, 1);
    const metal_mock_call_t* call = metal_mock_last_call(METAL_MOCK_FUNC_drawPrimitives);
    T(call != 0);
    T(call->args[0].u == MTLPrimitiveTypeTriangleStrip);
    T(call->args[1].u == 0);
    T(call->args[2].u == 3);
    T(call->args[3].u == 1);
    // non-indexed with base instance
    sg_draw_ex(0, 3, 2, 0, 1);
    call = metal_mock_last_call(METAL_MOCK_FUNC_drawPrimitivesBaseInstance);
    T(call != 0);
    T(call->args[3].u == 2);
    T(call->args[4].u == 1);
    // zero-element draw is a no-op
    const int num_draws = metal_mock_count_calls(METAL_MOCK_FUNC_drawPrimitives);
    sg_draw(0, 0, 1);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_drawPrimitives) == num_draws);
    sg_end_pass();
    sg_commit();
    teardown();
    discard_swapchain(&sc);
}

UTEST(sokol_gfx_metal, draw_indexed) {
    setup();
    swapchain_t sc = make_swapchain(64, 32, 1, true);
    sg_shader shd = make_shader();
    sg_pipeline pip = sg_make_pipeline(&(sg_pipeline_desc){
        .shader = shd,
        .layout.attrs[0].format = SG_VERTEXFORMAT_FLOAT3,
        .index_type = SG_INDEXTYPE_UINT16,
        .depth.pixel_format = SG_PIXELFORMAT_DEPTH_STENCIL,
        .colors[0].pixel_format = SG_PIXELFORMAT_BGRA8,
    });
    sg_buffer ibuf = sg_make_buffer(&(sg_buffer_desc){
        .usage.index_buffer = true,
        .data = { .ptr = scratch, .size = 64 },
    });
    sg_begin_pass(&(sg_pass){ .swapchain = swapchain(&sc) });
    sg_apply_pipeline(pip);
    sg_apply_bindings(&(sg_bindings){
        .vertex_buffers[0] = make_vbuf(),
        .index_buffer = ibuf,
        .index_buffer_offset = 8,
    });
    metal_mock_clear_calls();
    sg_draw(3, 6, 1);
    const metal_mock_call_t* call = metal_mock_last_call(METAL_MOCK_FUNC_drawIndexedPrimitives);
    T(call != 0);
    T(call->args[1].u == 6);
    T(call->args[2].u == MTLIndexTypeUInt16);
    T(call->args[3].p == sg_mtl_query_buffer_info(ibuf).buf[0]);
    T(call->args[4].u == (8 + 3 * 2));
    T(call->args[5].u == 1);
    // base vertex / base instance
    sg_draw_ex(3, 6, 2, 4, 5);
    call = metal_mock_last_call(METAL_MOCK_FUNC_drawIndexedPrimitivesBaseVertex);
    T(call != 0);
    T(call->args[6].i == 4);
    T(call->args[7].u == 5);
    sg_end_pass();
    sg_commit();
    teardown();
    discard_swapchain(&sc);
}

UTEST(sokol_gfx_metal, dispatch) {
    setup();
    sg_shader shd = sg_make_shader(&(sg_shader_desc){
        .compute_func.source = "cs",
        .mtl_threads_per_threadgroup = { .x = 8, .y = 4, .z = 1 },
        .views[0].storage_image = {
            .stage = SG_SHADERSTAGE_COMPUTE,
            .image_type = SG_IMAGETYPE_2D,
            .access_format = SG_PIXELFORMAT_RGBA8,
            .writeonly = true,
            .msl_texture_n = 0,
        },
    });
    sg_pipeline pip = sg_make_pipeline(&(sg_pipeline_desc){ .compute = true, .shader = shd });
    sg_image img = sg_make_image(&(sg_image_desc){
        .width = 16, .height = 16,
        .pixel_format = SG_PIXELFORMAT_RGBA8,
        .usage = { .storage_image = true },
    });
    sg_view view = sg_make_view(&(sg_view_desc){ .storage_image.image = img });
    sg_begin_pass(&(sg_pass){ .compute = true });
    sg_apply_pipeline(pip);
    sg_apply_bindings(&(sg_bindings){ .views[0] = view });
    const metal_mock_compute_encoder_state_t* state = metal_mock_compute_encoder_state();
    T(metal_mock_is_object(METAL_MOCK_OBJ_COMPUTE_PIPELINE, state->pipeline_state));
    T(state->textures[0] != 0);
    sg_dispatch(2, 3, 1);
    T(state->num_dispatches == 1);
    T(state->last_threadgroups_per_grid.width == 2);
    T(state->last_threadgroups_per_grid.height == 3);
    T(state->last_threads_per_threadgroup.width == 8);
    T(state->last_threads_per_threadgroup.height == 4);
    sg_end_pass();
    sg_commit();
    teardown();
}

//== indirect draws and dispatches =============================================
// non-indexed render pipeline, matches the default swapchain
static sg_pipeline make_strip_pipeline(void) {
    return sg_make_pipeline(&(sg_pipeline_desc){
        .shader = make_shader(),
        .layout.attrs[0].format = SG_VERTEXFORMAT_FLOAT3,
        .primitive_type = SG_PRIMITIVETYPE_TRIANGLE_STRIP,
        .depth.pixel_format = SG_PIXELFORMAT_DEPTH_STENCIL,
        .colors[0].pixel_format = SG_PIXELFORMAT_BGRA8,
    });
}

// compute pipeline with one storage buffer at MSL buffer slot 8
static sg_pipeline make_sbuf_compute_pipeline(bool readonly) {
    return sg_make_pipeline(&(sg_pipeline_desc){
        .compute = true,
        .shader = sg_make_shader(&(sg_shader_desc){
            .compute_func.source = "cs",
            .mtl_threads_per_threadgroup = { .x = 8, .y = 4, .z = 1 },
            .views[0].storage_buffer = { .stage = SG_SHADERSTAGE_COMPUTE, .readonly = readonly, .msl_buffer_n = 8 },
        }),
    });
}

UTEST(sokol_gfx_metal, draw_indirect) {
    setup();
    swapchain_t sc = make_swapchain(64, 32, 1, true);
    sg_pipeline pip = make_strip_pipeline();
    sg_buffer args = sg_make_buffer(&(sg_buffer_desc){
        .usage.indirect_buffer = true,
        .data = { .ptr = scratch, .size = 64 },
    });
    sg_begin_pass(&(sg_pass){ .swapchain = swapchain(&sc) });
    sg_apply_pipeline(pip);
    sg_apply_bindings(&(sg_bindings){ .vertex_buffers[0] = make_vbuf() });
    metal_mock_clear_calls();
    sg_draw_indirect(args, 16);
    const metal_mock_call_t* call = metal_mock_last_call(METAL_MOCK_FUNC_drawPrimitivesIndirect);
    T(call != 0);
    T(call->args[0].u == MTLPrimitiveTypeTriangleStrip);
    T(call->args[1].p == sg_mtl_query_buffer_info(args).buf[0]);
    T(call->args[2].u == 16);
    // the last item in the buffer
    sg_draw_indirect(args, 64 - (int)sizeof(sg_draw_indirect_args));
    T(metal_mock_count_calls(METAL_MOCK_FUNC_drawPrimitivesIndirect) == 2);
    call = metal_mock_last_call(METAL_MOCK_FUNC_drawPrimitivesIndirect);
    T(call->args[2].u == 48);
    // no direct or indexed draws
    T(metal_mock_count_calls(METAL_MOCK_FUNC_drawPrimitives) == 0);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_drawPrimitivesBaseInstance) == 0);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_drawIndexedPrimitivesIndirect) == 0);
    sg_end_pass();
    sg_commit();
    T(num_log_items == 0);
    teardown();
    discard_swapchain(&sc);
}

UTEST(sokol_gfx_metal, draw_indirect_indexed) {
    setup();
    swapchain_t sc = make_swapchain(64, 32, 1, true);
    sg_pipeline pip = sg_make_pipeline(&(sg_pipeline_desc){
        .shader = make_shader(),
        .layout.attrs[0].format = SG_VERTEXFORMAT_FLOAT3,
        .index_type = SG_INDEXTYPE_UINT32,
        .depth.pixel_format = SG_PIXELFORMAT_DEPTH_STENCIL,
        .colors[0].pixel_format = SG_PIXELFORMAT_BGRA8,
    });
    sg_buffer ibuf = sg_make_buffer(&(sg_buffer_desc){
        .usage.index_buffer = true,
        .data = { .ptr = scratch, .size = 64 },
    });
    sg_buffer args = sg_make_buffer(&(sg_buffer_desc){
        .usage.indirect_buffer = true,
        .data = { .ptr = scratch, .size = 64 },
    });
    sg_begin_pass(&(sg_pass){ .swapchain = swapchain(&sc) });
    sg_apply_pipeline(pip);
    sg_apply_bindings(&(sg_bindings){
        .vertex_buffers[0] = make_vbuf(),
        .index_buffer = ibuf,
        .index_buffer_offset = 8,
    });
    metal_mock_clear_calls();
    sg_draw_indirect(args, 20);
    const metal_mock_call_t* call = metal_mock_last_call(METAL_MOCK_FUNC_drawIndexedPrimitivesIndirect);
    T(call != 0);
    T(call->args[0].u == MTLPrimitiveTypeTriangle);
    T(call->args[1].u == MTLIndexTypeUInt32);
    T(call->args[2].p == sg_mtl_query_buffer_info(ibuf).buf[0]);
    // only the bind offset, the first index comes from the indirect args
    T(call->args[3].u == 8);
    T(call->args[4].p == sg_mtl_query_buffer_info(args).buf[0]);
    T(call->args[5].u == 20);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_drawPrimitivesIndirect) == 0);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_drawIndexedPrimitives) == 0);
    sg_end_pass();
    sg_commit();
    T(num_log_items == 0);
    teardown();
    discard_swapchain(&sc);
}

// failed validation or a skipped draw must not reach Metal
UTEST(sokol_gfx_metal, draw_indirect_rejected) {
    setup();
    swapchain_t sc = make_swapchain(64, 32, 1, true);
    sg_pipeline pip = make_strip_pipeline();
    sg_buffer args = sg_make_buffer(&(sg_buffer_desc){
        .usage.indirect_buffer = true,
        .data = { .ptr = scratch, .size = 32 },
    });
    sg_buffer failed_vbuf = sg_alloc_buffer();
    sg_fail_buffer(failed_vbuf);
    sg_begin_pass(&(sg_pass){ .swapchain = swapchain(&sc) });
    sg_apply_pipeline(pip);
    sg_apply_bindings(&(sg_bindings){ .vertex_buffers[0] = make_vbuf() });
    metal_mock_clear_calls();
    reset_log();
    sg_draw_indirect(args, 2);                              // not a multiple of 4
    T(logged(SG_LOGITEM_VALIDATE_DRAW_INDIRECT_OFFSET_MULTIPLE_4));
    sg_draw_indirect(args, 20);                             // out of range
    T(logged(SG_LOGITEM_VALIDATE_DRAW_INDIRECT_OFFSET_RANGE));
    sg_draw_indirect(make_vbuf(), 0);                       // no indirect usage
    T(logged(SG_LOGITEM_VALIDATE_DRAW_INDIRECT_BUFFER_USAGE));
    // skipped draw because of a failed vertex buffer
    sg_apply_bindings(&(sg_bindings){ .vertex_buffers[0] = failed_vbuf });
    sg_draw_indirect(args, 0);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_drawPrimitivesIndirect) == 0);
    sg_end_pass();
    sg_commit();
    teardown();
    discard_swapchain(&sc);
}

// a write_transient indirect buffer rotates through its slots, the draw
// must use the MTLBuffer of the current slot
UTEST(sokol_gfx_metal, draw_indirect_write_transient_slot) {
    setup();
    swapchain_t sc = make_swapchain(64, 32, 1, true);
    sg_pipeline pip = make_strip_pipeline();
    sg_buffer vbuf = make_vbuf();
    sg_buffer args = sg_make_buffer(&(sg_buffer_desc){
        .usage = { .indirect_buffer = true, .write_transient = true },
        .size = 32,
    });
    const sg_mtl_buffer_info mtl_info = sg_mtl_query_buffer_info(args);
    T(mtl_info.buf[0] != 0 && mtl_info.buf[1] != 0 && mtl_info.buf[0] != mtl_info.buf[1]);
    const void* used[2] = {0};
    for (int frame = 0; frame < 2; frame++) {
        const sg_draw_indirect_args draw_args = { .num_elements = 3, .num_instances = 1 };
        sg_write_buffer_transient(&(sg_write_buffer_desc){
            .src.data = SG_RANGE(draw_args),
            .dst.buffer = args,
        });
        const int slot = sg_mtl_query_buffer_info(args).active_slot;
        sg_begin_pass(&(sg_pass){ .swapchain = swapchain(&sc) });
        sg_apply_pipeline(pip);
        sg_apply_bindings(&(sg_bindings){ .vertex_buffers[0] = vbuf });
        metal_mock_clear_calls();
        sg_draw_indirect(args, 0);
        const metal_mock_call_t* call = metal_mock_last_call(METAL_MOCK_FUNC_drawPrimitivesIndirect);
        T(call != 0);
        T(call->args[1].p == mtl_info.buf[slot]);
        used[frame] = call->args[1].p;
        // the recorded args are in the MTLBuffer the draw reads from
        T(0 == memcmp(metal_mock_buffer_data(mtl_info.buf[slot]), &draw_args, sizeof(draw_args)));
        sg_end_pass();
        sg_commit();
    }
    T(used[0] != used[1]);
    T(num_log_items == 0);
    teardown();
    discard_swapchain(&sc);
}

// with managed storage, CPU-written indirect args must be flushed with
// didModifyRange before the GPU reads them (vertex/index/storage buffers
// are flushed in sg_apply_bindings(), indirect buffers are never bound)
UTEST(sokol_gfx_metal, draw_indirect_managed_flush) {
    setup_with((setup_desc_t){ .force_managed_storage_mode = true });
    swapchain_t sc = make_swapchain(64, 32, 1, true);
    sg_pipeline pip = make_strip_pipeline();
    sg_buffer args = sg_make_buffer(&(sg_buffer_desc){
        .usage = { .indirect_buffer = true, .write_transient = true },
        .size = 32,
    });
    const sg_draw_indirect_args draw_args = { .num_elements = 3, .num_instances = 1 };
    sg_write_buffer_transient(&(sg_write_buffer_desc){
        .src.data = SG_RANGE(draw_args),
        .dst = { .buffer = args, .offset = 16 },
    });
    const sg_mtl_buffer_info mtl_info = sg_mtl_query_buffer_info(args);
    const void* mtl_buf = mtl_info.buf[mtl_info.active_slot];
    sg_begin_pass(&(sg_pass){ .swapchain = swapchain(&sc) });
    sg_apply_pipeline(pip);
    sg_apply_bindings(&(sg_bindings){ .vertex_buffers[0] = make_vbuf() });
    metal_mock_clear_calls();
    sg_draw_indirect(args, 16);
    // the flush must happen before the draw
    const int flush_idx = metal_mock_find_call(METAL_MOCK_FUNC_didModifyRange, 0);
    const int draw_idx = metal_mock_find_call(METAL_MOCK_FUNC_drawPrimitivesIndirect, 0);
    T(flush_idx >= 0);
    T(draw_idx >= 0);
    T(flush_idx < draw_idx);
    metal_mock_buffer_info_t info = {0};
    T(metal_mock_buffer_info(mtl_buf, &info));
    T(info.num_did_modify_range == 1);
    T(info.last_modified_offset == 16);
    T(info.last_modified_length == sizeof(draw_args));
    // a second draw in the same frame doesn't flush again
    sg_draw_indirect(args, 16);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_didModifyRange) == 1);
    sg_end_pass();
    sg_commit();
    teardown();
    discard_swapchain(&sc);
}

UTEST(sokol_gfx_metal, dispatch_indirect) {
    setup();
    sg_pipeline pip = make_sbuf_compute_pipeline(true);
    sg_buffer sbuf = sg_make_buffer(&(sg_buffer_desc){ .usage.storage_buffer = true, .size = 64 });
    sg_view sview = sg_make_view(&(sg_view_desc){ .storage_buffer.buffer = sbuf });
    sg_buffer args = sg_make_buffer(&(sg_buffer_desc){
        .usage = { .indirect_buffer = true, .storage_buffer = true },
        .size = 32,
    });
    sg_begin_pass(&(sg_pass){ .compute = true });
    sg_apply_pipeline(pip);
    sg_apply_bindings(&(sg_bindings){ .views[0] = sview });
    metal_mock_clear_calls();
    sg_dispatch_indirect(args, 12);
    const metal_mock_call_t* call = metal_mock_last_call(METAL_MOCK_FUNC_dispatchThreadgroupsIndirect);
    T(call != 0);
    T(call->args[0].p == sg_mtl_query_buffer_info(args).buf[0]);
    T(call->args[1].u == 12);
    // threads-per-threadgroup come from the shader desc
    T(call->args[2].u == 8);
    T(call->args[3].u == 4);
    T(call->args[4].u == 1);
    // the last item in the buffer
    sg_dispatch_indirect(args, 32 - (int)sizeof(sg_dispatch_indirect_args));
    const metal_mock_compute_encoder_state_t* state = metal_mock_compute_encoder_state();
    T(state->num_indirect_dispatches == 2);
    T(state->num_dispatches == 0);
    T(state->last_threads_per_threadgroup.width == 8);
    T(state->last_threads_per_threadgroup.height == 4);
    sg_end_pass();
    sg_commit();
    T(num_log_items == 0);
    teardown();
}

// a compute dispatch writes the args through a storage buffer view, the
// next dispatch in the same compute encoder reads them as indirect args
UTEST(sokol_gfx_metal, dispatch_indirect_after_storage_write) {
    setup();
    sg_pipeline rw_pip = make_sbuf_compute_pipeline(false);
    sg_pipeline ro_pip = make_sbuf_compute_pipeline(true);
    sg_buffer args = sg_make_buffer(&(sg_buffer_desc){
        .usage = { .indirect_buffer = true, .storage_buffer = true },
        .size = 16,
    });
    sg_view args_view = sg_make_view(&(sg_view_desc){ .storage_buffer.buffer = args });
    sg_buffer sbuf = sg_make_buffer(&(sg_buffer_desc){ .usage.storage_buffer = true, .size = 64 });
    sg_view sview = sg_make_view(&(sg_view_desc){ .storage_buffer.buffer = sbuf });
    const void* mtl_args = sg_mtl_query_buffer_info(args).buf[0];
    const int num_encoders = metal_mock_num_created(METAL_MOCK_OBJ_COMPUTE_ENCODER);
    sg_begin_pass(&(sg_pass){ .compute = true });
    metal_mock_clear_calls();
    sg_apply_pipeline(rw_pip);
    sg_apply_bindings(&(sg_bindings){ .views[0] = args_view });
    T(metal_mock_compute_encoder_state()->buffers[8].buffer == mtl_args);
    sg_dispatch(1, 1, 1);
    sg_apply_pipeline(ro_pip);
    sg_apply_bindings(&(sg_bindings){ .views[0] = sview });
    sg_dispatch_indirect(args, 0);
    const int dispatch_idx = metal_mock_find_call(METAL_MOCK_FUNC_dispatchThreadgroups, 0);
    const int indirect_idx = metal_mock_find_call(METAL_MOCK_FUNC_dispatchThreadgroupsIndirect, 0);
    T(dispatch_idx >= 0);
    T(indirect_idx > dispatch_idx);
    T(metal_mock_call(indirect_idx)->args[0].p == mtl_args);
    // both dispatches are recorded into the same compute encoder
    T(metal_mock_call(indirect_idx)->obj == metal_mock_call(dispatch_idx)->obj);
    sg_end_pass();
    T(metal_mock_num_created(METAL_MOCK_OBJ_COMPUTE_ENCODER) == (num_encoders + 1));
    sg_commit();
    T(num_log_items == 0);
    teardown();
}

UTEST(sokol_gfx_metal, dispatch_indirect_managed_flush) {
    setup_with((setup_desc_t){ .force_managed_storage_mode = true });
    sg_pipeline pip = make_sbuf_compute_pipeline(true);
    sg_buffer sbuf = sg_make_buffer(&(sg_buffer_desc){ .usage.storage_buffer = true, .size = 64 });
    sg_view sview = sg_make_view(&(sg_view_desc){ .storage_buffer.buffer = sbuf });
    sg_buffer args = sg_make_buffer(&(sg_buffer_desc){
        .usage = { .indirect_buffer = true, .write_transient = true },
        .size = 16,
    });
    const sg_dispatch_indirect_args dispatch_args = { .num_groups_x = 4, .num_groups_y = 2, .num_groups_z = 1 };
    sg_write_buffer_transient(&(sg_write_buffer_desc){
        .src.data = SG_RANGE(dispatch_args),
        .dst.buffer = args,
    });
    const sg_mtl_buffer_info mtl_info = sg_mtl_query_buffer_info(args);
    const void* mtl_buf = mtl_info.buf[mtl_info.active_slot];
    sg_begin_pass(&(sg_pass){ .compute = true });
    sg_apply_pipeline(pip);
    sg_apply_bindings(&(sg_bindings){ .views[0] = sview });
    metal_mock_clear_calls();
    sg_dispatch_indirect(args, 0);
    const int flush_idx = metal_mock_find_call(METAL_MOCK_FUNC_didModifyRange, 0);
    const int dispatch_idx = metal_mock_find_call(METAL_MOCK_FUNC_dispatchThreadgroupsIndirect, 0);
    T(flush_idx >= 0);
    T(dispatch_idx >= 0);
    T(flush_idx < dispatch_idx);
    metal_mock_buffer_info_t info = {0};
    T(metal_mock_buffer_info(mtl_buf, &info));
    T(info.num_did_modify_range == 1);
    T(info.last_modified_offset == 0);
    T(info.last_modified_length == sizeof(dispatch_args));
    sg_end_pass();
    sg_commit();
    teardown();
}

// an unwritten write_transient indirect buffer must not reach Metal, the
// GPU would read stale args from another frame's slot
UTEST(sokol_gfx_metal, draw_indirect_transient_not_written) {
    setup();
    swapchain_t sc = make_swapchain(64, 32, 1, true);
    sg_pipeline pip = make_strip_pipeline();
    sg_buffer vbuf = make_vbuf();
    sg_buffer args = sg_make_buffer(&(sg_buffer_desc){
        .usage = { .indirect_buffer = true, .write_transient = true },
        .size = 32,
    });
    // frame 1: written and drawn
    const sg_draw_indirect_args draw_args = { .num_elements = 3, .num_instances = 1 };
    sg_write_buffer_transient(&(sg_write_buffer_desc){ .src.data = SG_RANGE(draw_args), .dst.buffer = args });
    sg_begin_pass(&(sg_pass){ .swapchain = swapchain(&sc) });
    sg_apply_pipeline(pip);
    sg_apply_bindings(&(sg_bindings){ .vertex_buffers[0] = vbuf });
    sg_draw_indirect(args, 0);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_drawPrimitivesIndirect) == 1);
    sg_end_pass();
    sg_commit();
    T(num_log_items == 0);
    // frame 2: not written, rejected
    sg_begin_pass(&(sg_pass){ .swapchain = swapchain(&sc) });
    sg_apply_pipeline(pip);
    sg_apply_bindings(&(sg_bindings){ .vertex_buffers[0] = vbuf });
    metal_mock_clear_calls();
    reset_log();
    sg_draw_indirect(args, 0);
    T(logged(SG_LOGITEM_VALIDATE_DRAW_INDIRECT_BUFFER_WRITE_BUFFER_TRANSIENT_MISSING));
    T(metal_mock_count_calls(METAL_MOCK_FUNC_drawPrimitivesIndirect) == 0);
    sg_end_pass();
    sg_commit();
    teardown();
    discard_swapchain(&sc);
}

UTEST(sokol_gfx_metal, dispatch_indirect_transient_not_written) {
    setup();
    sg_pipeline pip = make_sbuf_compute_pipeline(true);
    sg_buffer sbuf = sg_make_buffer(&(sg_buffer_desc){ .usage.storage_buffer = true, .size = 64 });
    sg_view sview = sg_make_view(&(sg_view_desc){ .storage_buffer.buffer = sbuf });
    sg_buffer args = sg_make_buffer(&(sg_buffer_desc){
        .usage = { .indirect_buffer = true, .write_transient = true },
        .size = 16,
    });
    sg_begin_pass(&(sg_pass){ .compute = true });
    sg_apply_pipeline(pip);
    sg_apply_bindings(&(sg_bindings){ .views[0] = sview });
    metal_mock_clear_calls();
    reset_log();
    sg_dispatch_indirect(args, 0);
    T(logged(SG_LOGITEM_VALIDATE_DISPATCH_INDIRECT_BUFFER_WRITE_BUFFER_TRANSIENT_MISSING));
    T(metal_mock_count_calls(METAL_MOCK_FUNC_dispatchThreadgroupsIndirect) == 0);
    T(metal_mock_compute_encoder_state()->num_indirect_dispatches == 0);
    sg_end_pass();
    sg_commit();
    teardown();
}

// managed storage: a write_transient buffer which is bound as storage buffer
// and used as indirect buffer is flushed once at bind time, not again at dispatch
UTEST(sokol_gfx_metal, dispatch_indirect_managed_flush_bound_and_indirect) {
    setup_with((setup_desc_t){ .force_managed_storage_mode = true });
    sg_pipeline pip = make_sbuf_compute_pipeline(true);
    sg_buffer args = sg_make_buffer(&(sg_buffer_desc){
        .usage = { .indirect_buffer = true, .storage_buffer = true, .write_transient = true },
        .size = 16,
    });
    sg_view args_view = sg_make_view(&(sg_view_desc){ .storage_buffer.buffer = args });
    const sg_dispatch_indirect_args dispatch_args = { .num_groups_x = 1, .num_groups_y = 1, .num_groups_z = 1 };
    sg_write_buffer_transient(&(sg_write_buffer_desc){ .src.data = SG_RANGE(dispatch_args), .dst.buffer = args });
    const sg_mtl_buffer_info mtl_info = sg_mtl_query_buffer_info(args);
    const void* mtl_buf = mtl_info.buf[mtl_info.active_slot];
    sg_begin_pass(&(sg_pass){ .compute = true });
    sg_apply_pipeline(pip);
    metal_mock_clear_calls();
    sg_apply_bindings(&(sg_bindings){ .views[0] = args_view });
    sg_dispatch_indirect(args, 0);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_didModifyRange) == 1);
    const int flush_idx = metal_mock_find_call(METAL_MOCK_FUNC_didModifyRange, 0);
    const int dispatch_idx = metal_mock_find_call(METAL_MOCK_FUNC_dispatchThreadgroupsIndirect, 0);
    T(flush_idx >= 0);
    T(dispatch_idx > flush_idx);
    T(metal_mock_call(flush_idx)->obj == mtl_buf);
    T(metal_mock_call(dispatch_idx)->args[0].p == mtl_buf);
    sg_end_pass();
    sg_commit();
    T(num_log_items == 0);
    teardown();
}

// managed storage: a write_unsealed indirect buffer is flushed when sealed,
// the draw doesn't flush it again
UTEST(sokol_gfx_metal, draw_indirect_managed_unsealed_no_flush) {
    setup_with((setup_desc_t){ .force_managed_storage_mode = true });
    swapchain_t sc = make_swapchain(64, 32, 1, true);
    sg_pipeline pip = make_strip_pipeline();
    sg_buffer args = sg_make_buffer(&(sg_buffer_desc){
        .usage = { .indirect_buffer = true, .write_unsealed = true },
        .size = 32,
    });
    const sg_draw_indirect_args draw_args = { .num_elements = 3, .num_instances = 1 };
    sg_write_buffer_unsealed(&(sg_write_buffer_desc){ .src.data = SG_RANGE(draw_args), .dst.buffer = args });
    metal_mock_clear_calls();
    sg_seal_buffer(args);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_didModifyRange) == 1);
    sg_begin_pass(&(sg_pass){ .swapchain = swapchain(&sc) });
    sg_apply_pipeline(pip);
    sg_apply_bindings(&(sg_bindings){ .vertex_buffers[0] = make_vbuf() });
    metal_mock_clear_calls();
    sg_draw_indirect(args, 0);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_drawPrimitivesIndirect) == 1);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_didModifyRange) == 0);
    sg_end_pass();
    sg_commit();
    T(num_log_items == 0);
    teardown();
    discard_swapchain(&sc);
}

// a write after an indirect draw in the same frame is rejected and must not
// change the args which the already recorded draw reads
UTEST(sokol_gfx_metal, draw_indirect_write_after_use_rejected) {
    setup();
    swapchain_t sc = make_swapchain(64, 32, 1, true);
    sg_pipeline pip = make_strip_pipeline();
    sg_buffer args = sg_make_buffer(&(sg_buffer_desc){
        .usage = { .indirect_buffer = true, .write_transient = true },
        .size = 32,
    });
    const sg_draw_indirect_args draw_args = { .num_elements = 3, .num_instances = 1 };
    sg_write_buffer_transient(&(sg_write_buffer_desc){ .src.data = SG_RANGE(draw_args), .dst.buffer = args });
    const sg_mtl_buffer_info mtl_info = sg_mtl_query_buffer_info(args);
    const void* mtl_buf = mtl_info.buf[mtl_info.active_slot];
    sg_begin_pass(&(sg_pass){ .swapchain = swapchain(&sc) });
    sg_apply_pipeline(pip);
    sg_apply_bindings(&(sg_bindings){ .vertex_buffers[0] = make_vbuf() });
    sg_draw_indirect(args, 0);
    T(metal_mock_last_call(METAL_MOCK_FUNC_drawPrimitivesIndirect)->args[1].p == mtl_buf);
    metal_mock_clear_calls();
    reset_log();
    const sg_draw_indirect_args other_args = { .num_elements = 6, .num_instances = 2 };
    sg_write_buffer_transient(&(sg_write_buffer_desc){ .src.data = SG_RANGE(other_args), .dst.buffer = args });
    T(logged(SG_LOGITEM_VALIDATE_WRITEBUFFERTRANSIENT_WRITE_BEFORE_INDIRECT));
    // no slot rotation, no CPU access to the MTLBuffer, args unchanged
    T(sg_mtl_query_buffer_info(args).active_slot == mtl_info.active_slot);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_contents) == 0);
    T(0 == memcmp(metal_mock_buffer_data(mtl_buf), &draw_args, sizeof(draw_args)));
    sg_end_pass();
    sg_commit();
    teardown();
    discard_swapchain(&sc);
}

UTEST(sokol_gfx_metal, dispatch_indirect_write_after_use_rejected) {
    setup();
    sg_pipeline pip = make_sbuf_compute_pipeline(true);
    sg_buffer sbuf = sg_make_buffer(&(sg_buffer_desc){ .usage.storage_buffer = true, .size = 64 });
    sg_view sview = sg_make_view(&(sg_view_desc){ .storage_buffer.buffer = sbuf });
    sg_buffer args = sg_make_buffer(&(sg_buffer_desc){
        .usage = { .indirect_buffer = true, .write_transient = true },
        .size = 16,
    });
    const sg_dispatch_indirect_args dispatch_args = { .num_groups_x = 4, .num_groups_y = 2, .num_groups_z = 1 };
    sg_write_buffer_transient(&(sg_write_buffer_desc){ .src.data = SG_RANGE(dispatch_args), .dst.buffer = args });
    const sg_mtl_buffer_info mtl_info = sg_mtl_query_buffer_info(args);
    const void* mtl_buf = mtl_info.buf[mtl_info.active_slot];
    sg_begin_pass(&(sg_pass){ .compute = true });
    sg_apply_pipeline(pip);
    sg_apply_bindings(&(sg_bindings){ .views[0] = sview });
    sg_dispatch_indirect(args, 0);
    T(metal_mock_compute_encoder_state()->num_indirect_dispatches == 1);
    sg_end_pass();
    // also rejected after the compute pass, the GPU hasn't run the dispatch yet
    metal_mock_clear_calls();
    reset_log();
    const sg_dispatch_indirect_args other_args = { .num_groups_x = 8, .num_groups_y = 8, .num_groups_z = 8 };
    sg_write_buffer_transient(&(sg_write_buffer_desc){ .src.data = SG_RANGE(other_args), .dst.buffer = args });
    T(logged(SG_LOGITEM_VALIDATE_WRITEBUFFERTRANSIENT_WRITE_BEFORE_INDIRECT));
    T(metal_mock_count_calls(METAL_MOCK_FUNC_contents) == 0);
    T(0 == memcmp(metal_mock_buffer_data(mtl_buf), &dispatch_args, sizeof(dispatch_args)));
    // the next frame writes into the other slot
    sg_commit();
    reset_log();
    sg_write_buffer_transient(&(sg_write_buffer_desc){ .src.data = SG_RANGE(other_args), .dst.buffer = args });
    T(num_log_items == 0);
    const int new_slot = sg_mtl_query_buffer_info(args).active_slot;
    T(new_slot != mtl_info.active_slot);
    T(0 == memcmp(metal_mock_buffer_data(mtl_info.buf[new_slot]), &other_args, sizeof(other_args)));
    T(0 == memcmp(metal_mock_buffer_data(mtl_buf), &dispatch_args, sizeof(dispatch_args)));
    teardown();
}

UTEST(sokol_gfx_metal, debug_groups) {
    setup();
    swapchain_t sc = make_swapchain(64, 32, 1, true);
    // outside a pass the debug group calls are dropped
    sg_push_debug_group("outside");
    sg_pop_debug_group();
    T(metal_mock_count_calls(METAL_MOCK_FUNC_pushDebugGroup) == 0);
    sg_begin_pass(&(sg_pass){ .swapchain = swapchain(&sc) });
    sg_push_debug_group("render-group");
    const metal_mock_call_t* call = metal_mock_last_call(METAL_MOCK_FUNC_pushDebugGroup);
    T(call != 0);
    T(0 == strcmp((const char*)call->args[0].p, "render-group"));
    T(metal_mock_render_encoder_state()->debug_group_depth == 1);
    sg_pop_debug_group();
    T(metal_mock_render_encoder_state()->debug_group_depth == 0);
    sg_end_pass();
    sg_commit();
    // the logged string is a copy and survives a pool drain
    metal_mock_drain_pool();
    call = metal_mock_last_call(METAL_MOCK_FUNC_pushDebugGroup);
    T(0 == strcmp((const char*)call->args[0].p, "render-group"));
    // and in a compute pass
    sg_begin_pass(&(sg_pass){ .compute = true });
    sg_push_debug_group("compute-group");
    T(metal_mock_compute_encoder_state()->debug_group_depth == 1);
    sg_pop_debug_group();
    sg_end_pass();
    sg_commit();
    teardown();
    discard_swapchain(&sc);
}

//== copies and the blit encoder ===============================================
// a staging buffer filled with the current 'pattern' via a transient write
static sg_buffer make_staging_buffer(size_t size) {
    sg_buffer buf = sg_make_buffer(&(sg_buffer_desc){
        .usage = { .staging_buffer = true, .copy_src = true, .write_transient = true },
        .size = size,
        .label = "staging",
    });
    sg_write_buffer_transient(&(sg_write_buffer_desc){
        .src.data = { .ptr = pattern, .size = size },
        .dst.buffer = buf,
    });
    return buf;
}

static const void* active_mtl_buf(sg_buffer buf) {
    const sg_mtl_buffer_info info = sg_mtl_query_buffer_info(buf);
    return info.buf[info.active_slot];
}

static const void* active_mtl_tex(sg_image img) {
    const sg_mtl_image_info info = sg_mtl_query_image_info(img);
    return info.tex[info.active_slot];
}

static sg_image make_copy_dst_image(sg_image_type type, int width, int height, int num_slices, int num_mipmaps) {
    return sg_make_image(&(sg_image_desc){
        .type = type,
        .width = width,
        .height = height,
        .num_slices = num_slices,
        .num_mipmaps = num_mipmaps,
        .pixel_format = SG_PIXELFORMAT_RGBA8,
        .usage.copy_dst = true,
        .label = "copy-dst",
    });
}

UTEST(sokol_gfx_metal, copy_buffer_to_buffer) {
    setup();
    fill_pattern(17);
    sg_buffer src = make_staging_buffer(256);
    sg_buffer dst = sg_make_buffer(&(sg_buffer_desc){
        .usage = { .storage_buffer = true, .copy_dst = true },
        .size = 256,
    });
    const void* mtl_src = active_mtl_buf(src);
    const void* mtl_dst = active_mtl_buf(dst);
    T(sg_mtl_query_buffer_info(src).active_slot == 1);
    // the staging write has acquired the frame's command buffer already
    const metal_mock_call_t* enqueue_call = metal_mock_last_call(METAL_MOCK_FUNC_enqueue);
    T(enqueue_call != 0);
    const void* cmd_buf = enqueue_call ? enqueue_call->obj : 0;
    metal_mock_clear_calls();
    sg_copy_buffer_to_buffer(&(sg_copy_buffer_to_buffer_desc){
        .src = { .buffer = src, .offset = 16 },
        .dst = { .buffer = dst, .offset = 64 },
        .size = 128,
    });
    // outside a pass: blit encoder in the existing command buffer, then the copy
    const int i_blit = metal_mock_find_call(METAL_MOCK_FUNC_blitCommandEncoder, 0);
    const int i_copy = metal_mock_find_call(METAL_MOCK_FUNC_copyFromBufferToBuffer, 0);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_commandBufferWithUnretainedReferences) == 0);
    T(i_blit == 0);
    T(i_blit < i_copy);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_blitCommandEncoder) == 1);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_endEncoding) == 0);
    // shared storage: no flush of the source range
    T(metal_mock_count_calls(METAL_MOCK_FUNC_didModifyRange) == 0);
    const metal_mock_call_t* call = metal_mock_call(i_copy);
    const void* blit_enc = call->obj;
    T(metal_mock_is_object(METAL_MOCK_OBJ_BLIT_ENCODER, blit_enc));
    T(metal_mock_call(i_blit)->obj == cmd_buf);
    T(call->args[0].p == mtl_src);
    T(call->args[1].u == 16);
    T(call->args[2].p == mtl_dst);
    T(call->args[3].u == 64);
    T(call->args[4].u == 128);
    T(0 == memcmp((const uint8_t*)metal_mock_buffer_data(mtl_dst) + 64, pattern + 16, 128));
    T(metal_mock_blit_encoder_state()->num_buffer_copies == 1);
    // a second copy in the same frame reuses the command buffer and blit encoder
    sg_copy_buffer_to_buffer(&(sg_copy_buffer_to_buffer_desc){
        .src.buffer = src,
        .dst.buffer = dst,
        .size = 4,
    });
    T(metal_mock_count_calls(METAL_MOCK_FUNC_commandBufferWithUnretainedReferences) == 0);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_blitCommandEncoder) == 1);
    T(metal_mock_last_call(METAL_MOCK_FUNC_copyFromBufferToBuffer)->obj == blit_enc);
    T(metal_mock_blit_encoder_state()->num_buffer_copies == 2);
    // commit ends the blit encoder before committing the command buffer
    sg_commit();
    const int i_end = metal_mock_find_call(METAL_MOCK_FUNC_endEncoding, 0);
    const int i_commit = metal_mock_find_call(METAL_MOCK_FUNC_commit, 0);
    T(i_end >= 0 && i_end < i_commit);
    T(metal_mock_call(i_end)->obj == blit_enc);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_endEncoding) == 1);
    T(metal_mock_blit_encoder_state()->ended);
    // the autoreleased blit encoder dies with the pool
    metal_mock_complete_pending();
    metal_mock_drain_pool();
    T(metal_mock_live_objects(METAL_MOCK_OBJ_BLIT_ENCODER) == 0);
    // a frame without copies doesn't create a blit encoder
    metal_mock_clear_calls();
    sg_commit();
    T(metal_mock_count_calls(METAL_MOCK_FUNC_blitCommandEncoder) == 0);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_endEncoding) == 0);
    teardown();
}

UTEST(sokol_gfx_metal, copy_buffer_to_buffer_retained_cmd_buffer) {
    setup_with((setup_desc_t){ .retained_cmd_buffer = true });
    fill_pattern(3);
    // the staging write and the copy share one command buffer
    metal_mock_clear_calls();
    sg_buffer src = make_staging_buffer(64);
    sg_buffer dst = sg_make_buffer(&(sg_buffer_desc){
        .usage = { .vertex_buffer = true, .copy_dst = true },
        .size = 64,
    });
    sg_copy_buffer_to_buffer(&(sg_copy_buffer_to_buffer_desc){
        .src.buffer = src, .dst.buffer = dst, .size = 64,
    });
    T(metal_mock_count_calls(METAL_MOCK_FUNC_commandBuffer) == 1);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_commandBufferWithUnretainedReferences) == 0);
    T(0 == memcmp(metal_mock_buffer_data(active_mtl_buf(dst)), pattern, 64));
    sg_commit();
    teardown();
}

UTEST(sokol_gfx_metal, copy_buffer_to_buffer_managed_flush) {
    setup_with((setup_desc_t){ .non_apple_gpu = true });
    fill_pattern(9);
    sg_buffer src = sg_make_buffer(&(sg_buffer_desc){
        .usage = { .staging_buffer = true, .copy_src = true, .write_transient = true },
        .size = 256,
    });
    sg_write_buffer_transient(&(sg_write_buffer_desc){
        .src.data = { .ptr = pattern, .size = 64 },
        .dst = { .buffer = src, .offset = 32 },
    });
    sg_buffer dst = sg_make_buffer(&(sg_buffer_desc){
        .usage = { .vertex_buffer = true, .copy_dst = true },
        .size = 256,
    });
    metal_mock_clear_calls();
    sg_copy_buffer_to_buffer(&(sg_copy_buffer_to_buffer_desc){
        .src = { .buffer = src, .offset = 32 },
        .dst.buffer = dst,
        .size = 64,
    });
    // the dirty range of the managed source buffer is flushed before the copy
    const int i_flush = metal_mock_find_call(METAL_MOCK_FUNC_didModifyRange, 0);
    const int i_copy = metal_mock_find_call(METAL_MOCK_FUNC_copyFromBufferToBuffer, 0);
    T(i_flush >= 0 && i_flush < i_copy);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_didModifyRange) == 1);
    const metal_mock_call_t* call = metal_mock_call(i_flush);
    T(call->obj == active_mtl_buf(src));
    T(call->args[0].u == 32);
    T(call->args[1].u == 64);
    // the range is reset after the flush, a second copy doesn't flush again
    sg_copy_buffer_to_buffer(&(sg_copy_buffer_to_buffer_desc){
        .src = { .buffer = src, .offset = 32 },
        .dst = { .buffer = dst, .offset = 128 },
        .size = 64,
    });
    T(metal_mock_count_calls(METAL_MOCK_FUNC_didModifyRange) == 1);
    T(0 == memcmp((const uint8_t*)metal_mock_buffer_data(active_mtl_buf(dst)) + 128, pattern, 64));
    sg_commit();
    teardown();
}

UTEST(sokol_gfx_metal, copy_buffer_to_buffer_from_vertex_buffer) {
    setup();
    fill_pattern(21);
    // a non-staging immutable buffer with copy_src can be a copy source too
    sg_buffer src = sg_make_buffer(&(sg_buffer_desc){
        .usage = { .vertex_buffer = true, .copy_src = true },
        .data = { .ptr = pattern, .size = 64 },
    });
    sg_buffer dst = sg_make_buffer(&(sg_buffer_desc){
        .usage = { .storage_buffer = true, .copy_dst = true },
        .size = 64,
    });
    sg_copy_buffer_to_buffer(&(sg_copy_buffer_to_buffer_desc){
        .src.buffer = src, .dst.buffer = dst, .size = 64,
    });
    T(0 == memcmp(metal_mock_buffer_data(active_mtl_buf(dst)), pattern, 64));
    sg_commit();
    teardown();
}

UTEST(sokol_gfx_metal, copy_buffer_to_buffer_validation_skips_backend) {
    setup();
    sg_buffer src = make_staging_buffer(64);
    sg_buffer dst = sg_make_buffer(&(sg_buffer_desc){
        .usage = { .vertex_buffer = true, .copy_dst = true },
        .size = 64,
    });
    metal_mock_clear_calls();
    // zero size fails validation, no Metal calls must happen
    sg_copy_buffer_to_buffer(&(sg_copy_buffer_to_buffer_desc){
        .src.buffer = src, .dst.buffer = dst, .size = 0,
    });
    T(logged(SG_LOGITEM_VALIDATE_COPYBUFFERTOBUFFER_ZERO_SIZE));
    T(metal_mock_num_calls() == 0);
    sg_commit();
    teardown();
}

UTEST(sokol_gfx_metal, blit_encoder_ended_before_render_pass) {
    setup();
    swapchain_t sc = make_swapchain(64, 32, 1, true);
    fill_pattern(5);
    // the staging write acquires the command buffer for the whole frame
    metal_mock_clear_calls();
    sg_buffer src = make_staging_buffer(64);
    sg_buffer dst = sg_make_buffer(&(sg_buffer_desc){
        .usage = { .vertex_buffer = true, .copy_dst = true },
        .size = 64,
    });
    sg_copy_buffer_to_buffer(&(sg_copy_buffer_to_buffer_desc){
        .src.buffer = src, .dst.buffer = dst, .size = 64,
    });
    const void* blit_enc = metal_mock_last_call(METAL_MOCK_FUNC_copyFromBufferToBuffer)->obj;
    // debug groups are dropped while only the blit encoder is active
    sg_push_debug_group("blit-group");
    sg_pop_debug_group();
    T(metal_mock_count_calls(METAL_MOCK_FUNC_pushDebugGroup) == 0);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_popDebugGroup) == 0);
    sg_begin_pass(&(sg_pass){ .swapchain = swapchain(&sc) });
    // the blit encoder is ended before the render encoder is created, and the
    // pass is recorded into the same command buffer
    const int i_end = metal_mock_find_call(METAL_MOCK_FUNC_endEncoding, 0);
    const int i_render = metal_mock_find_call(METAL_MOCK_FUNC_renderCommandEncoderWithDescriptor, 0);
    T(i_end >= 0 && i_end < i_render);
    T(metal_mock_call(i_end)->obj == blit_enc);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_commandBufferWithUnretainedReferences) == 1);
    T(metal_mock_blit_encoder_state()->ended);
    sg_end_pass();
    // a copy after the pass creates a new blit encoder in the same command buffer
    sg_copy_buffer_to_buffer(&(sg_copy_buffer_to_buffer_desc){
        .src.buffer = src, .dst.buffer = dst, .size = 32,
    });
    T(metal_mock_count_calls(METAL_MOCK_FUNC_blitCommandEncoder) == 2);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_commandBufferWithUnretainedReferences) == 1);
    T(!metal_mock_blit_encoder_state()->ended);
    const void* blit_enc2 = metal_mock_last_call(METAL_MOCK_FUNC_copyFromBufferToBuffer)->obj;
    sg_commit();
    // endEncoding: blit, render, blit
    T(metal_mock_count_calls(METAL_MOCK_FUNC_endEncoding) == 3);
    const metal_mock_call_t* last_end = metal_mock_last_call(METAL_MOCK_FUNC_endEncoding);
    T(last_end->obj == blit_enc2);
    T(metal_mock_find_call(METAL_MOCK_FUNC_commit, 0) > metal_mock_find_call(METAL_MOCK_FUNC_presentDrawable, 0));
    T(metal_mock_blit_encoder_state()->ended);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_commit) == 1);
    teardown();
    discard_swapchain(&sc);
}

UTEST(sokol_gfx_metal, blit_encoder_ended_before_compute_pass) {
    setup();
    fill_pattern(6);
    // the staging write acquires the command buffer for the whole frame
    metal_mock_clear_calls();
    sg_buffer src = make_staging_buffer(64);
    sg_buffer dst = sg_make_buffer(&(sg_buffer_desc){
        .usage = { .storage_buffer = true, .copy_dst = true },
        .size = 64,
    });
    sg_copy_buffer_to_buffer(&(sg_copy_buffer_to_buffer_desc){
        .src.buffer = src, .dst.buffer = dst, .size = 64,
    });
    sg_begin_pass(&(sg_pass){ .compute = true });
    const int i_end = metal_mock_find_call(METAL_MOCK_FUNC_endEncoding, 0);
    const int i_compute = metal_mock_find_call(METAL_MOCK_FUNC_computeCommandEncoder, 0);
    T(i_end >= 0 && i_end < i_compute);
    T(metal_mock_is_object(METAL_MOCK_OBJ_BLIT_ENCODER, metal_mock_call(i_end)->obj));
    T(metal_mock_count_calls(METAL_MOCK_FUNC_commandBufferWithUnretainedReferences) == 1);
    sg_end_pass();
    sg_commit();
    // blit + compute encoders, no extra endEncoding at commit
    T(metal_mock_count_calls(METAL_MOCK_FUNC_endEncoding) == 2);
    teardown();
}

UTEST(sokol_gfx_metal, copy_buffer_to_image_2d) {
    setup();
    fill_pattern(40);
    sg_buffer src = make_staging_buffer(1024);
    sg_image img = make_copy_dst_image(SG_IMAGETYPE_2D, 16, 16, 1, 1);
    T(sg_query_image_state(img) == SG_RESOURCESTATE_VALID);
    metal_mock_clear_calls();
    sg_copy_buffer_to_image(&(sg_copy_buffer_to_image_desc){
        .src = { .buffer = src, .offset = 64, .bytes_per_row = 8 * 4, .bytes_per_slice = 8 * 8 * 4 },
        .dst = { .image = img, .x = 4, .y = 2 },
        .size = { .width = 8, .height = 8, .num_slices = 1 },
    });
    T(metal_mock_count_calls(METAL_MOCK_FUNC_blitCommandEncoder) == 1);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_copyFromBufferToTexture) == 1);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_replaceRegion) == 0);
    T(metal_mock_find_call(METAL_MOCK_FUNC_blitCommandEncoder, 0) < metal_mock_find_call(METAL_MOCK_FUNC_copyFromBufferToTexture, 0));
    const metal_mock_call_t* call = metal_mock_last_call(METAL_MOCK_FUNC_copyFromBufferToTexture);
    T(metal_mock_is_object(METAL_MOCK_OBJ_BLIT_ENCODER, call->obj));
    T(call->args[0].p == active_mtl_buf(src));
    T(call->args[1].u == 64);       // source offset
    T(call->args[2].u == 8 * 4);    // bytes per row
    T(call->args[3].u == 0);        // bytes per image, only for 3D
    T(call->args[4].u == 8 && call->args[5].u == 8 && call->args[6].u == 1);
    T(call->args[7].p == active_mtl_tex(img));
    T(call->args[8].u == 0);        // slice
    T(call->args[9].u == 0);        // mip level
    T(call->args[10].u == 4 && call->args[11].u == 2 && call->args[12].u == 0);
    metal_mock_texture_info_t info = {0};
    T(metal_mock_texture_info(active_mtl_tex(img), &info));
    T(info.num_copy_from_buffer == 1);
    T(info.num_replace_region == 0);
    T(metal_mock_blit_encoder_state()->num_texture_copies == 1);
    sg_commit();
    T(metal_mock_find_call(METAL_MOCK_FUNC_endEncoding, 0) < metal_mock_find_call(METAL_MOCK_FUNC_commit, 0));
    teardown();
}

UTEST(sokol_gfx_metal, copy_buffer_to_image_non_staging_source) {
    setup();
    // Metal doesn't restrict the source buffer type, nor the row pitch alignment
    sg_buffer src = sg_make_buffer(&(sg_buffer_desc){ .usage = { .vertex_buffer = true, .write_transient = true, .copy_src = true }, .size = 1024 });
    // write_transient copy sources must be written in the current frame
    sg_write_buffer_transient(&(sg_write_buffer_desc){ .src.data = { .ptr = pattern, .size = 1024 }, .dst.buffer = src });
    sg_image img = make_copy_dst_image(SG_IMAGETYPE_2D, 16, 16, 1, 1);     // 64 byte row pitch
    T(sg_query_buffer_state(src) == SG_RESOURCESTATE_VALID);
    T(sg_query_image_state(img) == SG_RESOURCESTATE_VALID);
    reset_log();
    metal_mock_clear_calls();
    sg_copy_buffer_to_image(&(sg_copy_buffer_to_image_desc){ .src.buffer = src, .dst.image = img });
    T(!logged(SG_LOGITEM_VALIDATION_FAILED));
    T(metal_mock_count_calls(METAL_MOCK_FUNC_copyFromBufferToTexture) == 1);
    const metal_mock_call_t* call = metal_mock_last_call(METAL_MOCK_FUNC_copyFromBufferToTexture);
    ASSERT_TRUE(call != 0);
    T(call->args[0].p == active_mtl_buf(src));
    T(call->args[2].u == 16 * 4);
    teardown();
}

UTEST(sokol_gfx_metal, copy_buffer_to_image_rejects_staging_index_buffer) {
    setup();
    sg_buffer src = sg_make_buffer(&(sg_buffer_desc){ .usage = { .staging_index_buffer = true, .write_transient = true, .copy_src = true }, .size = 1024 });
    sg_image img = make_copy_dst_image(SG_IMAGETYPE_2D, 16, 16, 1, 1);
    T(sg_query_buffer_state(src) == SG_RESOURCESTATE_VALID);
    T(sg_query_image_state(img) == SG_RESOURCESTATE_VALID);
    reset_log();
    metal_mock_clear_calls();
    sg_copy_buffer_to_image(&(sg_copy_buffer_to_image_desc){ .src.buffer = src, .dst.image = img });
    T(logged(SG_LOGITEM_VALIDATE_COPYBUFFERTOIMAGE_SRC_STAGING_INDEX_BUFFER));
    T(logged(SG_LOGITEM_VALIDATION_FAILED));
    T(metal_mock_count_calls(METAL_MOCK_FUNC_copyFromBufferToTexture) == 0);
    teardown();
}

UTEST(sokol_gfx_metal, copy_buffer_to_image_defaults) {
    setup();
    sg_buffer src = make_staging_buffer(1024);
    sg_image img = make_copy_dst_image(SG_IMAGETYPE_2D, 16, 16, 1, 1);
    metal_mock_clear_calls();
    // zero-initialized pitches and sizes default to the whole mip level
    sg_copy_buffer_to_image(&(sg_copy_buffer_to_image_desc){
        .src.buffer = src,
        .dst.image = img,
    });
    const metal_mock_call_t* call = metal_mock_last_call(METAL_MOCK_FUNC_copyFromBufferToTexture);
    T(call != 0);
    T(call->args[1].u == 0);
    T(call->args[2].u == 16 * 4);
    T(call->args[4].u == 16 && call->args[5].u == 16 && call->args[6].u == 1);
    T(call->args[10].u == 0 && call->args[11].u == 0);
    sg_commit();
    teardown();
}

UTEST(sokol_gfx_metal, copy_buffer_to_image_array) {
    setup();
    sg_buffer src = make_staging_buffer(1024);
    sg_image img = make_copy_dst_image(SG_IMAGETYPE_ARRAY, 8, 8, 4, 1);
    metal_mock_clear_calls();
    // array images get one copy per slice, with the source advancing by bytes_per_slice
    sg_copy_buffer_to_image(&(sg_copy_buffer_to_image_desc){
        .src = { .buffer = src, .offset = 16, .bytes_per_row = 4 * 4, .bytes_per_slice = 4 * 4 * 4 },
        .dst = { .image = img, .x = 2, .y = 1, .slice = 1 },
        .size = { .width = 4, .height = 4, .num_slices = 3 },
    });
    T(metal_mock_count_calls(METAL_MOCK_FUNC_blitCommandEncoder) == 1);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_copyFromBufferToTexture) == 3);
    int n = 0;
    for (int i = 0; i < metal_mock_num_calls(); i++) {
        const metal_mock_call_t* call = metal_mock_call(i);
        if (call->func != METAL_MOCK_FUNC_copyFromBufferToTexture) {
            continue;
        }
        T(call->args[1].u == (uint64_t)(16 + n * 64));
        T(call->args[2].u == 16);
        T(call->args[3].u == 0);
        T(call->args[4].u == 4 && call->args[5].u == 4 && call->args[6].u == 1);
        T(call->args[7].p == active_mtl_tex(img));
        T(call->args[8].u == (uint64_t)(1 + n));
        T(call->args[9].u == 0);
        T(call->args[10].u == 2 && call->args[11].u == 1 && call->args[12].u == 0);
        n++;
    }
    T(n == 3);
    sg_commit();
    teardown();
}

UTEST(sokol_gfx_metal, copy_buffer_to_image_3d) {
    setup();
    sg_buffer src = make_staging_buffer(1024);
    sg_image img = make_copy_dst_image(SG_IMAGETYPE_3D, 8, 8, 4, 1);
    metal_mock_clear_calls();
    // 3D images get a single copy with depth = num_slices and the slice as origin.z
    sg_copy_buffer_to_image(&(sg_copy_buffer_to_image_desc){
        .src = { .buffer = src, .offset = 4, .bytes_per_row = 4 * 4, .bytes_per_slice = 4 * 4 * 4 },
        .dst = { .image = img, .x = 4, .y = 4, .slice = 1 },
        .size = { .width = 4, .height = 4, .num_slices = 2 },
    });
    T(metal_mock_count_calls(METAL_MOCK_FUNC_copyFromBufferToTexture) == 1);
    const metal_mock_call_t* call = metal_mock_last_call(METAL_MOCK_FUNC_copyFromBufferToTexture);
    T(call->args[1].u == 4);
    T(call->args[2].u == 16);
    T(call->args[3].u == 64);       // bytes per image
    T(call->args[4].u == 4 && call->args[5].u == 4 && call->args[6].u == 2);
    T(call->args[8].u == 0);        // destination slice is always 0 for 3D
    T(call->args[10].u == 4 && call->args[11].u == 4 && call->args[12].u == 1);
    sg_commit();
    teardown();
}

UTEST(sokol_gfx_metal, copy_buffer_to_image_mip_level) {
    setup();
    sg_buffer src = make_staging_buffer(1024);
    sg_image img = make_copy_dst_image(SG_IMAGETYPE_2D, 16, 16, 1, 3);
    metal_mock_clear_calls();
    // defaults are taken from the 4x4 mip level 2
    sg_copy_buffer_to_image(&(sg_copy_buffer_to_image_desc){
        .src.buffer = src,
        .dst = { .image = img, .mip_level = 2 },
    });
    const metal_mock_call_t* call = metal_mock_last_call(METAL_MOCK_FUNC_copyFromBufferToTexture);
    T(call != 0);
    T(call->args[2].u == 4 * 4);
    T(call->args[4].u == 4 && call->args[5].u == 4 && call->args[6].u == 1);
    T(call->args[9].u == 2);
    sg_commit();
    teardown();
}

UTEST(sokol_gfx_metal, copy_buffer_to_image_managed_flush) {
    setup_with((setup_desc_t){ .non_apple_gpu = true });
    sg_buffer src = make_staging_buffer(1024);
    sg_image img = make_copy_dst_image(SG_IMAGETYPE_2D, 16, 16, 1, 1);
    metal_mock_clear_calls();
    sg_copy_buffer_to_image(&(sg_copy_buffer_to_image_desc){
        .src.buffer = src,
        .dst.image = img,
    });
    const int i_flush = metal_mock_find_call(METAL_MOCK_FUNC_didModifyRange, 0);
    const int i_copy = metal_mock_find_call(METAL_MOCK_FUNC_copyFromBufferToTexture, 0);
    T(i_flush >= 0 && i_flush < i_copy);
    const metal_mock_call_t* call = metal_mock_call(i_flush);
    T(call->obj == active_mtl_buf(src));
    T(call->args[0].u == 0 && call->args[1].u == 1024);
    sg_commit();
    teardown();
}

UTEST(sokol_gfx_metal, copy_buffer_to_image_and_buffer_share_encoder) {
    setup();
    swapchain_t sc = make_swapchain(64, 32, 1, true);
    sg_buffer src = make_staging_buffer(1024);
    sg_buffer dst = sg_make_buffer(&(sg_buffer_desc){
        .usage = { .vertex_buffer = true, .copy_dst = true },
        .size = 256,
    });
    sg_image img = make_copy_dst_image(SG_IMAGETYPE_2D, 16, 16, 1, 1);
    metal_mock_clear_calls();
    sg_copy_buffer_to_buffer(&(sg_copy_buffer_to_buffer_desc){
        .src.buffer = src, .dst.buffer = dst, .size = 256,
    });
    sg_copy_buffer_to_image(&(sg_copy_buffer_to_image_desc){
        .src.buffer = src, .dst.image = img,
    });
    T(metal_mock_count_calls(METAL_MOCK_FUNC_blitCommandEncoder) == 1);
    T(metal_mock_last_call(METAL_MOCK_FUNC_copyFromBufferToBuffer)->obj == metal_mock_last_call(METAL_MOCK_FUNC_copyFromBufferToTexture)->obj);
    T(metal_mock_blit_encoder_state()->num_buffer_copies == 1);
    T(metal_mock_blit_encoder_state()->num_texture_copies == 1);
    // the image can be sampled in the following pass of the same frame
    sg_begin_pass(&(sg_pass){ .swapchain = swapchain(&sc) });
    T(metal_mock_find_call(METAL_MOCK_FUNC_endEncoding, 0) < metal_mock_find_call(METAL_MOCK_FUNC_renderCommandEncoderWithDescriptor, 0));
    sg_end_pass();
    sg_commit();
    T(metal_mock_count_calls(METAL_MOCK_FUNC_commit) == 1);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_endEncoding) == 2);
    teardown();
    discard_swapchain(&sc);
}

//------------------------------------------------------------------------------
//  sg_copy_image_to_image (=> copyFromTexture:...toTexture:)
//------------------------------------------------------------------------------
static sg_image make_copy_src_image(sg_image_type type, int width, int height, int num_slices, int num_mipmaps) {
    return sg_make_image(&(sg_image_desc){
        .type = type,
        .width = width,
        .height = height,
        .num_slices = num_slices,
        .num_mipmaps = num_mipmaps,
        .pixel_format = SG_PIXELFORMAT_RGBA8,
        .usage = { .copy_src = true, .copy_dst = true },
        .label = "copy-src",
    });
}

UTEST(sokol_gfx_metal, copy_image_to_image_features) {
    setup();
    T(sg_query_features().copy_image_to_image_relaxed_pixel_format);
    teardown();
}

UTEST(sokol_gfx_metal, copy_image_to_image_2d) {
    setup();
    sg_image src = make_copy_src_image(SG_IMAGETYPE_2D, 16, 16, 1, 1);
    sg_image dst = make_copy_dst_image(SG_IMAGETYPE_2D, 32, 32, 1, 1);
    T(sg_query_image_state(src) == SG_RESOURCESTATE_VALID);
    T(sg_query_image_state(dst) == SG_RESOURCESTATE_VALID);
    metal_mock_clear_calls();
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){
        .src = { .image = src, .x = 2, .y = 3 },
        .dst = { .image = dst, .x = 10, .y = 20 },
        .size = { .width = 8, .height = 4 },
    });
    T(!logged(SG_LOGITEM_VALIDATION_FAILED));
    T(metal_mock_count_calls(METAL_MOCK_FUNC_blitCommandEncoder) == 1);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_copyFromTextureToTexture) == 1);
    T(metal_mock_find_call(METAL_MOCK_FUNC_blitCommandEncoder, 0) < metal_mock_find_call(METAL_MOCK_FUNC_copyFromTextureToTexture, 0));
    const metal_mock_call_t* call = metal_mock_last_call(METAL_MOCK_FUNC_copyFromTextureToTexture);
    T(metal_mock_is_object(METAL_MOCK_OBJ_BLIT_ENCODER, call->obj));
    T(call->args[0].p == active_mtl_tex(src));
    T(call->args[1].u == 0 && call->args[2].u == 0);     // src slice, level
    T(call->args[3].u == 2 && call->args[4].u == 3 && call->args[5].u == 0);
    T(call->args[6].u == 8 && call->args[7].u == 4 && call->args[8].u == 1);
    T(call->args[9].p == active_mtl_tex(dst));
    T(call->args[10].u == 0 && call->args[11].u == 0);   // dst slice, level
    T(call->args[12].u == 10 && call->args[13].u == 20 && call->args[14].u == 0);
    metal_mock_texture_info_t info = {0};
    T(metal_mock_texture_info(active_mtl_tex(dst), &info));
    T(info.num_copy_from_texture == 1);
    T(metal_mock_texture_info(active_mtl_tex(src), &info));
    T(info.num_copy_from_texture == 0);
    T(metal_mock_blit_encoder_state()->num_texture_to_texture_copies == 1);
    sg_commit();
    T(metal_mock_find_call(METAL_MOCK_FUNC_endEncoding, 0) < metal_mock_find_call(METAL_MOCK_FUNC_commit, 0));
    teardown();
}

UTEST(sokol_gfx_metal, copy_image_to_image_defaults) {
    setup();
    sg_image src = make_copy_src_image(SG_IMAGETYPE_2D, 16, 16, 1, 3);
    sg_image dst = make_copy_dst_image(SG_IMAGETYPE_2D, 8, 8, 1, 1);
    metal_mock_clear_calls();
    // size defaults to the src mip level size minus the src offset
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){
        .src = { .image = src, .mip_level = 1, .x = 2, .y = 4 },
        .dst.image = dst,
    });
    T(!logged(SG_LOGITEM_VALIDATION_FAILED));
    const metal_mock_call_t* call = metal_mock_last_call(METAL_MOCK_FUNC_copyFromTextureToTexture);
    T(call != 0);
    T(call->args[2].u == 1);
    T(call->args[3].u == 2 && call->args[4].u == 4);
    T(call->args[6].u == 6 && call->args[7].u == 4 && call->args[8].u == 1);
    T(call->args[12].u == 0 && call->args[13].u == 0);
    sg_commit();
    teardown();
}

UTEST(sokol_gfx_metal, copy_image_to_image_array_slices) {
    setup();
    sg_image src = make_copy_src_image(SG_IMAGETYPE_ARRAY, 8, 8, 4, 2);
    sg_image dst = make_copy_dst_image(SG_IMAGETYPE_ARRAY, 4, 4, 3, 1);
    metal_mock_clear_calls();
    // array images get one copy per slice
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){
        .src = { .image = src, .mip_level = 1, .slice = 1 },
        .dst = { .image = dst, .slice = 1 },
        .size = { .num_slices = 2 },
    });
    T(!logged(SG_LOGITEM_VALIDATION_FAILED));
    T(metal_mock_count_calls(METAL_MOCK_FUNC_blitCommandEncoder) == 1);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_copyFromTextureToTexture) == 2);
    int n = 0;
    for (int i = 0; i < metal_mock_num_calls(); i++) {
        const metal_mock_call_t* call = metal_mock_call(i);
        if (call->func != METAL_MOCK_FUNC_copyFromTextureToTexture) {
            continue;
        }
        T(call->args[0].p == active_mtl_tex(src));
        T(call->args[1].u == (uint64_t)(1 + n));
        T(call->args[2].u == 1);
        T(call->args[5].u == 0);
        T(call->args[6].u == 4 && call->args[7].u == 4 && call->args[8].u == 1);
        T(call->args[9].p == active_mtl_tex(dst));
        T(call->args[10].u == (uint64_t)(1 + n));
        T(call->args[11].u == 0);
        T(call->args[14].u == 0);
        n++;
    }
    T(n == 2);
    sg_commit();
    teardown();
}

UTEST(sokol_gfx_metal, copy_image_to_image_cube_to_array) {
    setup();
    sg_image src = make_copy_src_image(SG_IMAGETYPE_CUBE, 8, 8, 6, 1);
    sg_image dst = make_copy_dst_image(SG_IMAGETYPE_ARRAY, 8, 8, 6, 1);
    metal_mock_clear_calls();
    // cube faces map to slices
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){
        .src = { .image = src, .slice = 4 },
        .dst = { .image = dst, .slice = 0 },
        .size = { .num_slices = 2 },
    });
    T(!logged(SG_LOGITEM_VALIDATION_FAILED));
    T(metal_mock_count_calls(METAL_MOCK_FUNC_copyFromTextureToTexture) == 2);
    const metal_mock_call_t* call = metal_mock_last_call(METAL_MOCK_FUNC_copyFromTextureToTexture);
    T(call->args[1].u == 5 && call->args[10].u == 1);
    sg_commit();
    teardown();
}

UTEST(sokol_gfx_metal, copy_image_to_image_3d) {
    setup();
    sg_image src = make_copy_src_image(SG_IMAGETYPE_3D, 8, 8, 8, 2);
    sg_image dst = make_copy_dst_image(SG_IMAGETYPE_3D, 8, 8, 4, 1);
    metal_mock_clear_calls();
    // 3D images get a single copy with depth = num_slices and the slice as origin.z
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){
        .src = { .image = src, .mip_level = 1, .x = 1, .slice = 1 },
        .dst = { .image = dst, .x = 2, .y = 3, .slice = 2 },
        .size = { .width = 3, .height = 4, .num_slices = 2 },
    });
    T(!logged(SG_LOGITEM_VALIDATION_FAILED));
    T(metal_mock_count_calls(METAL_MOCK_FUNC_copyFromTextureToTexture) == 1);
    const metal_mock_call_t* call = metal_mock_last_call(METAL_MOCK_FUNC_copyFromTextureToTexture);
    T(call->args[1].u == 0 && call->args[2].u == 1);     // slice index is always 0 for 3D
    T(call->args[3].u == 1 && call->args[4].u == 0 && call->args[5].u == 1);
    T(call->args[6].u == 3 && call->args[7].u == 4 && call->args[8].u == 2);
    T(call->args[10].u == 0 && call->args[11].u == 0);
    T(call->args[12].u == 2 && call->args[13].u == 3 && call->args[14].u == 2);
    sg_commit();
    teardown();
}

UTEST(sokol_gfx_metal, copy_image_to_image_depth) {
    setup();
    sg_image src = sg_make_image(&(sg_image_desc){
        .width = 16, .height = 16, .pixel_format = SG_PIXELFORMAT_DEPTH_STENCIL,
        .usage = { .depth_stencil_attachment = true, .copy_src = true },
    });
    sg_image dst = sg_make_image(&(sg_image_desc){
        .width = 16, .height = 16, .pixel_format = SG_PIXELFORMAT_DEPTH_STENCIL,
        .usage.copy_dst = true,
    });
    T(sg_query_image_state(src) == SG_RESOURCESTATE_VALID);
    T(sg_query_image_state(dst) == SG_RESOURCESTATE_VALID);
    metal_mock_clear_calls();
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){ .src.image = src, .dst.image = dst });
    T(!logged(SG_LOGITEM_VALIDATION_FAILED));
    const metal_mock_call_t* call = metal_mock_last_call(METAL_MOCK_FUNC_copyFromTextureToTexture);
    T(call != 0);
    T(call->args[0].p == active_mtl_tex(src) && call->args[9].p == active_mtl_tex(dst));
    T(call->args[6].u == 16 && call->args[7].u == 16 && call->args[8].u == 1);
    // depth images can only be copied as whole mip levels
    metal_mock_clear_calls();
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){ .src.image = src, .dst.image = dst, .size = { .width = 8, .height = 8 } });
    T(logged(SG_LOGITEM_VALIDATE_COPYIMAGETOIMAGE_WHOLE_MIPLEVEL));
    T(metal_mock_count_calls(METAL_MOCK_FUNC_copyFromTextureToTexture) == 0);
    sg_commit();
    teardown();
}

// write_transient images are multi-buffered, the copy must read the active slot
UTEST(sokol_gfx_metal, copy_image_to_image_uses_active_slot) {
    setup();
    sg_image src = sg_make_image(&(sg_image_desc){
        .width = 8, .height = 8, .pixel_format = SG_PIXELFORMAT_RGBA8,
        .usage = { .write_transient = true, .copy_src = true },
    });
    sg_image dst = make_copy_dst_image(SG_IMAGETYPE_2D, 8, 8, 1, 1);
    T(sg_query_image_state(src) == SG_RESOURCESTATE_VALID);
    const sg_mtl_image_info info0 = sg_mtl_query_image_info(src);
    sg_write_image_transient(&(sg_write_image_desc){
        .src.data = { .ptr = scratch, .size = 8 * 8 * 4 },
        .dst.image = src,
    });
    const sg_mtl_image_info info1 = sg_mtl_query_image_info(src);
    T(info1.active_slot != info0.active_slot);
    metal_mock_clear_calls();
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){ .src.image = src, .dst.image = dst });
    T(!logged(SG_LOGITEM_VALIDATION_FAILED));
    const metal_mock_call_t* call = metal_mock_last_call(METAL_MOCK_FUNC_copyFromTextureToTexture);
    T(call != 0);
    T(call->args[0].p == info1.tex[info1.active_slot]);
    T(call->args[0].p != info0.tex[info0.active_slot]);
    // a write after the copy in the same frame is rejected
    sg_write_image_transient(&(sg_write_image_desc){
        .src.data = { .ptr = scratch, .size = 8 * 8 * 4 },
        .dst.image = src,
    });
    T(logged(SG_LOGITEM_VALIDATE_WRITEIMAGETRANSIENT_WRITE_BEFORE_COPY));
    sg_commit();
    teardown();
}

UTEST(sokol_gfx_metal, copy_image_to_image_and_buffer_to_image_share_encoder) {
    setup();
    fill_pattern(7);
    // the staging write acquires the command buffer for the whole frame
    metal_mock_clear_calls();
    sg_buffer buf = make_staging_buffer(1024);
    sg_image src = make_copy_src_image(SG_IMAGETYPE_2D, 16, 16, 1, 1);
    sg_image dst = make_copy_dst_image(SG_IMAGETYPE_2D, 16, 16, 1, 1);
    sg_copy_buffer_to_image(&(sg_copy_buffer_to_image_desc){ .src.buffer = buf, .dst.image = src });
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){ .src.image = src, .dst.image = dst });
    T(!logged(SG_LOGITEM_VALIDATION_FAILED));
    T(metal_mock_count_calls(METAL_MOCK_FUNC_blitCommandEncoder) == 1);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_commandBufferWithUnretainedReferences) == 1);
    T(metal_mock_last_call(METAL_MOCK_FUNC_copyFromBufferToTexture)->obj == metal_mock_last_call(METAL_MOCK_FUNC_copyFromTextureToTexture)->obj);
    T(metal_mock_find_call(METAL_MOCK_FUNC_copyFromBufferToTexture, 0) < metal_mock_find_call(METAL_MOCK_FUNC_copyFromTextureToTexture, 0));
    T(metal_mock_blit_encoder_state()->num_texture_copies == 1);
    T(metal_mock_blit_encoder_state()->num_texture_to_texture_copies == 1);
    sg_commit();
    T(metal_mock_count_calls(METAL_MOCK_FUNC_endEncoding) == 1);
    teardown();
}

UTEST(sokol_gfx_metal, copy_image_to_image_validation_skips_backend) {
    setup();
    swapchain_t sc = make_swapchain(64, 32, 1, true);
    sg_image src = make_copy_src_image(SG_IMAGETYPE_2D, 16, 16, 1, 1);
    sg_image dst = make_copy_dst_image(SG_IMAGETYPE_2D, 16, 16, 1, 1);
    sg_image msaa = sg_make_image(&(sg_image_desc){
        .width = 16, .height = 16, .sample_count = 4, .pixel_format = SG_PIXELFORMAT_RGBA8,
        .usage = { .color_attachment = true, .copy_src = true },
    });
    // MSAA images cannot have copy_src usage
    T(sg_query_image_state(msaa) == SG_RESOURCESTATE_FAILED);
    T(logged(SG_LOGITEM_VALIDATE_IMAGEDESC_ATTACHMENT_MSAA_VS_COPY));
    reset_log();
    metal_mock_clear_calls();
    // src has no copy_src usage
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){ .src.image = dst, .dst.image = src });
    T(logged(SG_LOGITEM_VALIDATE_COPYIMAGETOIMAGE_COPY_SRC));
    reset_log();
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){ .src.image = msaa, .dst.image = dst });
    T(logged(SG_LOGITEM_COPY_IMAGE_TO_IMAGE_SRC_VALID));
    reset_log();
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){ .src.image = src, .dst = { .image = dst, .y = 4 } });
    T(logged(SG_LOGITEM_VALIDATE_COPYIMAGETOIMAGE_DST_HEIGHT_OVERFLOW));
    reset_log();
    sg_begin_pass(&(sg_pass){ .swapchain = swapchain(&sc) });
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){ .src.image = src, .dst.image = dst });
    T(logged(SG_LOGITEM_VALIDATE_COPYIMAGETOIMAGE_INSIDE_PASS));
    sg_end_pass();
    T(metal_mock_count_calls(METAL_MOCK_FUNC_copyFromTextureToTexture) == 0);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_blitCommandEncoder) == 0);
    sg_commit();
    teardown();
    discard_swapchain(&sc);
}

UTEST(sokol_gfx_metal, create_image_copy_dst) {
    setup_with((setup_desc_t){ .non_apple_gpu = true });
    metal_mock_clear_calls();
    sg_image img = make_copy_dst_image(SG_IMAGETYPE_2D, 16, 16, 1, 1);
    T(sg_query_image_state(img) == SG_RESOURCESTATE_VALID);
    // copy-dst images live in private storage, even in managed storage mode
    metal_mock_texture_info_t info = {0};
    T(metal_mock_texture_info(sg_mtl_query_image_info(img).tex[0], &info));
    T((info.resource_options & MTL_STORAGE_MODE_MASK) == MTLResourceStorageModePrivate);
    T(info.usage == MTLTextureUsageShaderRead);
    T(sg_mtl_query_image_info(img).active_slot == 0);
    T_LABEL(info.label, "copy-dst.0");
    // copy-dst images have a single slot
    T(metal_mock_count_calls(METAL_MOCK_FUNC_newTextureWithDescriptor) == 1);
    teardown();
}

UTEST(sokol_gfx_metal, create_image_injected_copy_dst) {
    setup();
    const void* mtl_tex = metal_mock_create_texture(16, 16, MTLPixelFormatRGBA8Unorm, 1);
    metal_mock_clear_calls();
    sg_image img = sg_make_image(&(sg_image_desc){
        .width = 16,
        .height = 16,
        .pixel_format = SG_PIXELFORMAT_RGBA8,
        .usage.copy_dst = true,
        .mtl_texture = mtl_tex,
    });
    T(sg_query_image_state(img) == SG_RESOURCESTATE_VALID);
    T(sg_query_image_info(img).num_slots == 1);
    T(sg_mtl_query_image_info(img).tex[0] == mtl_tex);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_newTextureWithDescriptor) == 0);
    sg_destroy_image(img);
    metal_mock_release(mtl_tex);
    teardown();
}

UTEST(sokol_gfx_metal, write_image_transient_array_and_3d) {
    setup();
    sg_image arr = sg_make_image(&(sg_image_desc){
        .type = SG_IMAGETYPE_ARRAY,
        .width = 8, .height = 8, .num_slices = 4,
        .pixel_format = SG_PIXELFORMAT_RGBA8,
        .usage.write_transient = true,
    });
    sg_image vol = sg_make_image(&(sg_image_desc){
        .type = SG_IMAGETYPE_3D,
        .width = 8, .height = 8, .num_slices = 4,
        .pixel_format = SG_PIXELFORMAT_RGBA8,
        .usage.write_transient = true,
    });
    metal_mock_clear_calls();
    sg_write_image_transient(&(sg_write_image_desc){
        .src.data = { .ptr = scratch, .size = 8 * 8 * 4 * 2 },
        .dst = { .image = arr, .slice = 2 },
        .size.num_slices = 2,
    });
    // array images: one replaceRegion per slice into the active slot
    T(sg_mtl_query_image_info(arr).active_slot == 1);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_replaceRegion) == 2);
    const metal_mock_call_t* call = metal_mock_last_call(METAL_MOCK_FUNC_replaceRegion);
    T(call->obj == active_mtl_tex(arr));
    T(call->args[5].u == 3);        // slice
    T(call->args[8].u == 0);        // origin.z
    T(call->args[9].u == 1);        // depth
    T(call->args[10].p == scratch + 8 * 8 * 4);
    metal_mock_clear_calls();
    sg_write_image_transient(&(sg_write_image_desc){
        .src.data = { .ptr = scratch, .size = 8 * 8 * 4 * 3 },
        .dst = { .image = vol, .slice = 1 },
        .size.num_slices = 3,
    });
    // 3D images: a single replaceRegion with depth = num_slices
    T(metal_mock_count_calls(METAL_MOCK_FUNC_replaceRegion) == 1);
    call = metal_mock_last_call(METAL_MOCK_FUNC_replaceRegion);
    T(call->obj == active_mtl_tex(vol));
    T(call->args[5].u == 0);
    T(call->args[7].u == 8 * 8 * 4);  // bytes per image
    T(call->args[8].u == 1);
    T(call->args[9].u == 3);
    teardown();
}

UTEST(sokol_gfx_metal, write_image_unsealed_3d) {
    setup();
    sg_image vol = sg_make_image(&(sg_image_desc){
        .type = SG_IMAGETYPE_3D,
        .width = 8, .height = 8, .num_slices = 4,
        .pixel_format = SG_PIXELFORMAT_RGBA8,
        .usage.write_unsealed = true,
    });
    T(sg_query_image_state(vol) == SG_RESOURCESTATE_UNSEALED);
    metal_mock_clear_calls();
    sg_write_image_unsealed(&(sg_write_image_desc){
        .src.data = { .ptr = scratch, .size = 8 * 8 * 4 * 4 },
        .dst.image = vol,
    });
    T(metal_mock_count_calls(METAL_MOCK_FUNC_replaceRegion) == 1);
    const metal_mock_call_t* call = metal_mock_last_call(METAL_MOCK_FUNC_replaceRegion);
    T(call->obj == sg_mtl_query_image_info(vol).tex[0]);
    T(call->args[8].u == 0);
    T(call->args[9].u == 4);
    sg_seal_image(vol);
    T(sg_query_image_state(vol) == SG_RESOURCESTATE_VALID);
    teardown();
}

//== remaining binding and pass paths ==========================================
UTEST(sokol_gfx_metal, sampler_clamp_to_border_fallback) {
    // without border color support, clamp-to-border falls back to clamp-to-edge
    setup_with((setup_desc_t){ .no_border_color = true });
    sg_sampler smp = sg_make_sampler(&(sg_sampler_desc){
        .wrap_u = SG_WRAP_CLAMP_TO_BORDER,
        .wrap_v = SG_WRAP_REPEAT,
        .wrap_w = SG_WRAP_MIRRORED_REPEAT,
    });
    metal_mock_sampler_info_t info = {0};
    T(metal_mock_sampler_info(sg_mtl_query_sampler_info(smp).smp, &info));
    T(info.s_address_mode == MTLSamplerAddressModeClampToEdge);
    T(info.t_address_mode == MTLSamplerAddressModeRepeat);
    T(info.r_address_mode == MTLSamplerAddressModeMirrorRepeat);
    smp = sg_make_sampler(&(sg_sampler_desc){ .wrap_u = SG_WRAP_CLAMP_TO_EDGE });
    T(metal_mock_sampler_info(sg_mtl_query_sampler_info(smp).smp, &info));
    T(info.s_address_mode == MTLSamplerAddressModeClampToEdge);
    teardown();
}

UTEST(sokol_gfx_metal, render_pass_label_and_reset_state_cache) {
    setup();
    swapchain_t sc = make_swapchain(64, 32, 1, true);
    sg_pipeline pip = make_pipeline(make_shader());
    sg_buffer vbuf = make_vbuf();
    sg_begin_pass(&(sg_pass){ .swapchain = swapchain(&sc), .label = "render-pass" });
    T_LABEL(metal_mock_render_encoder_state()->label, "render-pass");
    sg_apply_pipeline(pip);
    sg_apply_bindings(&(sg_bindings){ .vertex_buffers[0] = vbuf });
    metal_mock_clear_calls();
    sg_apply_bindings(&(sg_bindings){ .vertex_buffers[0] = vbuf });
    T(metal_mock_count_calls(METAL_MOCK_FUNC_setVertexBuffer) == 0);
    // after resetting the state cache, the same binding is applied again
    sg_reset_state_cache();
    sg_apply_pipeline(pip);
    sg_apply_bindings(&(sg_bindings){ .vertex_buffers[0] = vbuf });
    T(metal_mock_count_calls(METAL_MOCK_FUNC_setVertexBuffer) == 1);
    sg_end_pass();
    sg_commit();
    teardown();
    discard_swapchain(&sc);
}

UTEST(sokol_gfx_metal, storage_buffer_view_offsets) {
    setup();
    swapchain_t sc = make_swapchain(64, 32, 1, true);
    sg_shader shd = sg_make_shader(&(sg_shader_desc){
        .vertex_func.source = "vs",
        .fragment_func.source = "fs",
        .views = {
            [0].storage_buffer = { .stage = SG_SHADERSTAGE_VERTEX, .readonly = true, .msl_buffer_n = 8 },
            [1].storage_buffer = { .stage = SG_SHADERSTAGE_FRAGMENT, .readonly = true, .msl_buffer_n = 9 },
        },
    });
    sg_pipeline pip = make_pipeline(shd);
    sg_buffer sbuf = sg_make_buffer(&(sg_buffer_desc){
        .usage.storage_buffer = true,
        .data = { .ptr = scratch, .size = 512 },
    });
    sg_view view0 = sg_make_view(&(sg_view_desc){ .storage_buffer = { .buffer = sbuf, .offset = 0 } });
    sg_view view1 = sg_make_view(&(sg_view_desc){ .storage_buffer = { .buffer = sbuf, .offset = 256 } });
    sg_buffer vbuf = make_vbuf();
    sg_begin_pass(&(sg_pass){ .swapchain = swapchain(&sc) });
    sg_apply_pipeline(pip);
    sg_apply_bindings(&(sg_bindings){ .vertex_buffers[0] = vbuf, .views = { view0, view0 } });
    // same buffer, different view offset: only the offsets are updated
    metal_mock_clear_calls();
    sg_apply_bindings(&(sg_bindings){ .vertex_buffers[0] = vbuf, .views = { view1, view1 } });
    T(metal_mock_count_calls(METAL_MOCK_FUNC_setVertexBuffer) == 0);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_setFragmentBuffer) == 0);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_setVertexBufferOffset) == 1);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_setFragmentBufferOffset) == 1);
    const metal_mock_render_encoder_state_t* state = metal_mock_render_encoder_state();
    T(state->vertex_buffers[8].offset == 256);
    T(state->fragment_buffers[9].offset == 256);
    // identical bindings are skipped
    metal_mock_clear_calls();
    sg_apply_bindings(&(sg_bindings){ .vertex_buffers[0] = vbuf, .views = { view1, view1 } });
    T(metal_mock_count_calls(METAL_MOCK_FUNC_setVertexBufferOffset) == 0);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_setFragmentBufferOffset) == 0);
    sg_end_pass();
    sg_commit();
    teardown();
    discard_swapchain(&sc);
}

UTEST(sokol_gfx_metal, compute_bindings_and_uniforms) {
    setup();
    sg_shader shd = sg_make_shader(&(sg_shader_desc){
        .compute_func.source = "cs",
        .mtl_threads_per_threadgroup = { .x = 8, .y = 8, .z = 1 },
        .uniform_blocks[0] = { .stage = SG_SHADERSTAGE_COMPUTE, .size = 16, .msl_buffer_n = 0 },
        .views = {
            [0].storage_buffer = { .stage = SG_SHADERSTAGE_COMPUTE, .readonly = true, .msl_buffer_n = 8 },
            [1].texture = {
                .stage = SG_SHADERSTAGE_COMPUTE,
                .image_type = SG_IMAGETYPE_2D,
                .sample_type = SG_IMAGESAMPLETYPE_FLOAT,
                .msl_texture_n = 0,
            },
        },
        .samplers[0] = { .stage = SG_SHADERSTAGE_COMPUTE, .sampler_type = SG_SAMPLERTYPE_FILTERING, .msl_sampler_n = 0 },
        .texture_sampler_pairs[0] = { .stage = SG_SHADERSTAGE_COMPUTE, .view_slot = 1, .sampler_slot = 0 },
    });
    sg_pipeline pip = sg_make_pipeline(&(sg_pipeline_desc){ .compute = true, .shader = shd });
    sg_buffer sbuf = sg_make_buffer(&(sg_buffer_desc){
        .usage.storage_buffer = true,
        .data = { .ptr = scratch, .size = 512 },
    });
    sg_view sview0 = sg_make_view(&(sg_view_desc){ .storage_buffer = { .buffer = sbuf, .offset = 0 } });
    sg_view sview1 = sg_make_view(&(sg_view_desc){ .storage_buffer = { .buffer = sbuf, .offset = 256 } });
    sg_view tview = make_texture_view(make_2d_image());
    sg_sampler smp = sg_make_sampler(&(sg_sampler_desc){0});
    sg_begin_pass(&(sg_pass){ .compute = true });
    sg_apply_pipeline(pip);
    metal_mock_clear_calls();
    sg_apply_bindings(&(sg_bindings){ .views = { sview0, tview }, .samplers[0] = smp });
    const metal_mock_compute_encoder_state_t* state = metal_mock_compute_encoder_state();
    T(state->buffers[8].buffer == sg_mtl_query_buffer_info(sbuf).buf[0]);
    T(state->textures[0] != 0);
    T(state->samplers[0] == sg_mtl_query_sampler_info(smp).smp);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_setSamplerState) == 1);
    // new storage buffer offset only, texture and sampler are skipped
    metal_mock_clear_calls();
    sg_apply_bindings(&(sg_bindings){ .views = { sview1, tview }, .samplers[0] = smp });
    T(metal_mock_count_calls(METAL_MOCK_FUNC_setBuffer) == 0);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_setBufferOffset) == 1);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_setTexture) == 0);
    T(metal_mock_count_calls(METAL_MOCK_FUNC_setSamplerState) == 0);
    T(state->buffers[8].offset == 256);
    // fully redundant bindings
    metal_mock_clear_calls();
    sg_apply_bindings(&(sg_bindings){ .views = { sview1, tview }, .samplers[0] = smp });
    T(metal_mock_count_calls(METAL_MOCK_FUNC_setBufferOffset) == 0);
    // compute uniforms only update the uniform buffer offset
    metal_mock_clear_calls();
    sg_apply_uniforms(0, &(sg_range){ .ptr = scratch, .size = 16 });
    T(metal_mock_count_calls(METAL_MOCK_FUNC_setBufferOffset) == 1);
    const metal_mock_call_t* call = metal_mock_last_call(METAL_MOCK_FUNC_setBufferOffset);
    T(call->args[1].u == 0);
    sg_dispatch(1, 1, 1);
    sg_end_pass();
    sg_commit();
    teardown();
}

UTEST(sokol_gfx_metal, offscreen_pass_array_slices) {
    setup();
    // MSAA resolve into an array slice
    sg_image msaa_img = sg_make_image(&(sg_image_desc){
        .width = 32, .height = 32, .sample_count = 4,
        .pixel_format = SG_PIXELFORMAT_RGBA8,
        .usage = { .color_attachment = true },
    });
    sg_image resolve_img = sg_make_image(&(sg_image_desc){
        .type = SG_IMAGETYPE_ARRAY,
        .width = 32, .height = 32, .num_slices = 3,
        .pixel_format = SG_PIXELFORMAT_RGBA8,
        .usage = { .resolve_attachment = true },
    });
    sg_view msaa_view = sg_make_view(&(sg_view_desc){ .color_attachment.image = msaa_img });
    sg_view resolve_view = sg_make_view(&(sg_view_desc){ .resolve_attachment = { .image = resolve_img, .slice = 1 } });
    sg_begin_pass(&(sg_pass){ .attachments = { .colors[0] = msaa_view, .resolves[0] = resolve_view } });
    const metal_mock_render_pass_info_t* pass = metal_mock_last_render_pass();
    T(pass->color_attachments[0].resolve_texture == sg_mtl_query_image_info(resolve_img).tex[0]);
    T(pass->color_attachments[0].resolve_slice == 1);
    sg_end_pass();
    // depth-stencil attachment on an array slice
    sg_image color_img = sg_make_image(&(sg_image_desc){
        .width = 32, .height = 32,
        .pixel_format = SG_PIXELFORMAT_RGBA8,
        .usage = { .color_attachment = true },
    });
    sg_image depth_img = sg_make_image(&(sg_image_desc){
        .type = SG_IMAGETYPE_ARRAY,
        .width = 32, .height = 32, .num_slices = 3,
        .pixel_format = SG_PIXELFORMAT_DEPTH_STENCIL,
        .usage = { .depth_stencil_attachment = true },
    });
    sg_view color_view = sg_make_view(&(sg_view_desc){ .color_attachment.image = color_img });
    sg_view depth_view = sg_make_view(&(sg_view_desc){ .depth_stencil_attachment = { .image = depth_img, .slice = 2 } });
    sg_begin_pass(&(sg_pass){ .attachments = { .colors[0] = color_view, .depth_stencil = depth_view } });
    pass = metal_mock_last_render_pass();
    T(pass->has_depth_attachment && (pass->depth_attachment.slice == 2));
    T(pass->has_stencil_attachment && (pass->stencil_attachment.slice == 2));
    sg_end_pass();
    sg_commit();
    T(num_log_items == 0);
    teardown();
}

//== CPU/GPU hazards (issue #1675) =============================================
// The mock keeps committed command buffers in flight until sokol-gfx waits on
// the inflight-frame semaphore, see "GPU timeline and hazard tracking" in
// metal_mock.h. teardown() also checks for hazards, the tests below check
// explicitly to document the intent.

// one swapchain pass which draws with the given bindings
static void draw_frame(const swapchain_t* sc, sg_pipeline pip, const sg_bindings* bnd, const sg_range* uniforms) {
    sg_begin_pass(&(sg_pass){ .swapchain = swapchain(sc) });
    sg_apply_pipeline(pip);
    sg_apply_bindings(bnd);
    if (uniforms) {
        sg_apply_uniforms(0, uniforms);
    }
    sg_draw(0, 3, 1);
    sg_end_pass();
}

// a fragment-stage texture with sampler
static sg_shader make_fs_texture_shader(void) {
    return sg_make_shader(&(sg_shader_desc){
        .vertex_func.source = "vs",
        .fragment_func.source = "fs",
        .views[0].texture = {
            .stage = SG_SHADERSTAGE_FRAGMENT,
            .image_type = SG_IMAGETYPE_2D,
            .sample_type = SG_IMAGESAMPLETYPE_FLOAT,
            .msl_texture_n = 0,
        },
        .samplers[0] = { .stage = SG_SHADERSTAGE_FRAGMENT, .sampler_type = SG_SAMPLERTYPE_FILTERING, .msl_sampler_n = 0 },
        .texture_sampler_pairs[0] = { .stage = SG_SHADERSTAGE_FRAGMENT, .view_slot = 0, .sampler_slot = 0 },
    });
}

// mock self-test: a CPU write to a buffer which an in-flight command buffer uses
UTEST(sokol_gfx_metal, hazard_detection_cpu_write) {
    setup();
    swapchain_t sc = make_swapchain(64, 32, 1, true);
    sg_pipeline pip = make_pipeline(make_shader());
    sg_buffer vbuf = make_vbuf();
    draw_frame(&sc, pip, &(sg_bindings){ .vertex_buffers[0] = vbuf }, 0);
    sg_commit();
    // nothing waits on the frame, so it stays in flight
    T(metal_mock_num_inflight() == 1);
    const void* mtl_vbuf = sg_mtl_query_buffer_info(vbuf).buf[0];
    (void)[(__bridge id<MTLBuffer>)mtl_vbuf contents];
    T(metal_mock_num_hazards() == 1);
    const metal_mock_hazard_t* h = metal_mock_hazard(0);
    T(h != 0);
    if (h) {
        T(h->kind == METAL_MOCK_HAZARD_CPU_WRITE);
        T(h->func == METAL_MOCK_FUNC_contents);
        T(h->obj == mtl_vbuf);
        T_LABEL(h->label, "vbuf.0");
    }
    // no hazard after the command buffer has completed
    metal_mock_clear_hazards();
    T(metal_mock_complete_oldest());
    T(metal_mock_num_inflight() == 0);
    (void)[(__bridge id<MTLBuffer>)mtl_vbuf contents];
    T(metal_mock_num_hazards() == 0);
    teardown();
    discard_swapchain(&sc);
}

// mock self-test: free a texture which an in-flight command buffer uses, the
// test records the command buffer itself (sokol-gfx keeps its own resources alive)
UTEST(sokol_gfx_metal, hazard_detection_release) {
    setup();
    const void* src_tex = metal_mock_create_texture(16, 16, MTLPixelFormatRGBA8Unorm, 1);
    const void* dst_tex = metal_mock_create_texture(16, 16, MTLPixelFormatRGBA8Unorm, 1);
    id<MTLCommandQueue> queue = (__bridge id<MTLCommandQueue>)sg_mtl_command_queue();
    id<MTLCommandBuffer> cmd_buf = [queue commandBufferWithUnretainedReferences];
    id<MTLBlitCommandEncoder> enc = [cmd_buf blitCommandEncoder];
    [enc copyFromTexture:(__bridge id<MTLTexture>)src_tex
        sourceSlice:0
        sourceLevel:0
        sourceOrigin:MTLOriginMake(0, 0, 0)
        sourceSize:MTLSizeMake(16, 16, 1)
        toTexture:(__bridge id<MTLTexture>)dst_tex
        destinationSlice:0
        destinationLevel:0
        destinationOrigin:MTLOriginMake(0, 0, 0)];
    [enc endEncoding];
    [cmd_buf commit];
    T(metal_mock_num_inflight() == 1);
    // a CPU write to the copy destination is a hazard too
    [(__bridge id<MTLTexture>)dst_tex replaceRegion:MTLRegionMake2D(0, 0, 4, 4)
        mipmapLevel:0
        slice:0
        withBytes:scratch
        bytesPerRow:16
        bytesPerImage:0];
    T(metal_mock_num_hazards() == 1);
    metal_mock_release(src_tex);
    T(metal_mock_num_hazards() == 2);
    const metal_mock_hazard_t* h0 = metal_mock_hazard(0);
    const metal_mock_hazard_t* h1 = metal_mock_hazard(1);
    T(h0 && (h0->kind == METAL_MOCK_HAZARD_CPU_WRITE) && (h0->func == METAL_MOCK_FUNC_replaceRegion) && (h0->obj == dst_tex));
    T(h1 && (h1->kind == METAL_MOCK_HAZARD_RELEASE) && (h1->obj == src_tex));
    // no hazard after the command buffer has completed
    T(metal_mock_complete_oldest());
    metal_mock_release(dst_tex);
    T(metal_mock_num_hazards() == 2);
    metal_mock_clear_hazards();
    teardown();
}

// the reproducer from issue #1675: write a transient buffer before the
// frame's first pass, while the GPU still reads older frames
UTEST(sokol_gfx_metal, hazard_write_buffer_transient_before_pass) {
    setup();
    swapchain_t sc = make_swapchain(64, 32, 1, true);
    sg_pipeline pip = make_pipeline(make_shader());
    sg_buffer vbuf = sg_make_buffer(&(sg_buffer_desc){
        .usage = { .vertex_buffer = true, .write_transient = true },
        .size = 64,
        .label = "vbuf",
    });
    for (int frame = 0; frame < 3 * SG_NUM_INFLIGHT_FRAMES; frame++) {
        fill_pattern((uint8_t)frame);
        sg_write_buffer_transient(&(sg_write_buffer_desc){
            .src.data = { .ptr = pattern, .size = 64 },
            .dst.buffer = vbuf,
        });
        // the write must wait until the GPU has released the slot
        T(metal_mock_num_inflight() < SG_NUM_INFLIGHT_FRAMES);
        draw_frame(&sc, pip, &(sg_bindings){ .vertex_buffers[0] = vbuf }, 0);
        sg_commit();
    }
    print_hazards();
    T(metal_mock_num_hazards() == 0);
    teardown();
    discard_swapchain(&sc);
}

// same as above with sg_write_image_transient()
UTEST(sokol_gfx_metal, hazard_write_image_transient_before_pass) {
    setup();
    swapchain_t sc = make_swapchain(64, 32, 1, true);
    sg_pipeline pip = make_pipeline(make_fs_texture_shader());
    sg_buffer vbuf = make_vbuf();
    sg_image img = sg_make_image(&(sg_image_desc){
        .width = 16,
        .height = 16,
        .pixel_format = SG_PIXELFORMAT_RGBA8,
        .usage.write_transient = true,
        .label = "img",
    });
    sg_view view = make_texture_view(img);
    sg_sampler smp = sg_make_sampler(&(sg_sampler_desc){0});
    for (int frame = 0; frame < 3 * SG_NUM_INFLIGHT_FRAMES; frame++) {
        sg_write_image_transient(&(sg_write_image_desc){
            .src.data = { .ptr = scratch, .size = 16 * 16 * 4 },
            .dst.image = img,
        });
        T(metal_mock_num_inflight() < SG_NUM_INFLIGHT_FRAMES);
        draw_frame(&sc, pip, &(sg_bindings){
            .vertex_buffers[0] = vbuf,
            .views[0] = view,
            .samplers[0] = smp,
        }, 0);
        sg_commit();
    }
    print_hazards();
    T(metal_mock_num_hazards() == 0);
    teardown();
    discard_swapchain(&sc);
}

// frames which only write must also count as frames in flight
UTEST(sokol_gfx_metal, hazard_write_buffer_transient_frames_without_pass) {
    setup();
    swapchain_t sc = make_swapchain(64, 32, 1, true);
    sg_pipeline pip = make_pipeline(make_shader());
    sg_buffer vbuf = sg_make_buffer(&(sg_buffer_desc){
        .usage = { .vertex_buffer = true, .write_transient = true },
        .size = 64,
        .label = "vbuf",
    });
    for (int frame = 0; frame < 4 * SG_NUM_INFLIGHT_FRAMES; frame++) {
        sg_write_buffer_transient(&(sg_write_buffer_desc){
            .src.data = { .ptr = pattern, .size = 64 },
            .dst.buffer = vbuf,
        });
        T(metal_mock_num_inflight() < SG_NUM_INFLIGHT_FRAMES);
        // only every other frame draws
        if (0 == (frame & 1)) {
            draw_frame(&sc, pip, &(sg_bindings){ .vertex_buffers[0] = vbuf }, 0);
        }
        sg_commit();
    }
    print_hazards();
    T(metal_mock_num_hazards() == 0);
    teardown();
    discard_swapchain(&sc);
}

// write a staging buffer before a copy, every frame
UTEST(sokol_gfx_metal, hazard_staging_write_before_copy) {
    setup();
    sg_buffer dst = sg_make_buffer(&(sg_buffer_desc){
        .usage = { .storage_buffer = true, .copy_dst = true },
        .size = 64,
    });
    sg_buffer src = sg_make_buffer(&(sg_buffer_desc){
        .usage = { .staging_buffer = true, .copy_src = true, .write_transient = true },
        .size = 64,
        .label = "staging",
    });
    for (int frame = 0; frame < 3 * SG_NUM_INFLIGHT_FRAMES; frame++) {
        sg_write_buffer_transient(&(sg_write_buffer_desc){
            .src.data = { .ptr = pattern, .size = 64 },
            .dst.buffer = src,
        });
        T(metal_mock_num_inflight() < SG_NUM_INFLIGHT_FRAMES);
        sg_copy_buffer_to_buffer(&(sg_copy_buffer_to_buffer_desc){
            .src.buffer = src, .dst.buffer = dst, .size = 64,
        });
        sg_commit();
    }
    print_hazards();
    T(metal_mock_num_hazards() == 0);
    teardown();
}

// A frame without passes or copies commits no command buffer. The next
// frame must not reuse a uniform buffer which the GPU still reads.
UTEST(sokol_gfx_metal, hazard_uniforms_after_empty_frame) {
    setup();
    swapchain_t sc = make_swapchain(64, 32, 1, true);
    sg_pipeline pip = make_pipeline(sg_make_shader(&(sg_shader_desc){
        .vertex_func.source = "vs",
        .fragment_func.source = "fs",
        .uniform_blocks[0] = { .stage = SG_SHADERSTAGE_VERTEX, .size = 64, .msl_buffer_n = 0 },
    }));
    sg_buffer vbuf = make_vbuf();
    for (int frame = 0; frame < 4 * SG_NUM_INFLIGHT_FRAMES; frame++) {
        if (0 == (frame & 1)) {
            draw_frame(&sc, pip, &(sg_bindings){ .vertex_buffers[0] = vbuf }, &(sg_range){ .ptr = scratch, .size = 64 });
        }
        sg_commit();
    }
    print_hazards();
    T(metal_mock_num_hazards() == 0);
    metal_mock_clear_hazards();
    teardown();
    discard_swapchain(&sc);
}

// A destroyed buffer must stay alive while the GPU uses it, also when the
// following frames commit no command buffer.
UTEST(sokol_gfx_metal, hazard_release_after_empty_frames) {
    setup();
    swapchain_t sc = make_swapchain(64, 32, 1, true);
    sg_pipeline pip = make_pipeline(make_shader());
    sg_buffer vbuf = make_vbuf();
    draw_frame(&sc, pip, &(sg_bindings){ .vertex_buffers[0] = vbuf }, 0);
    sg_destroy_buffer(vbuf);
    sg_commit();
    for (int frame = 0; frame < 2 * SG_NUM_INFLIGHT_FRAMES; frame++) {
        sg_commit();
    }
    print_hazards();
    T(metal_mock_num_hazards() == 0);
    metal_mock_clear_hazards();
    teardown();
    discard_swapchain(&sc);
}

// sg_shutdown() without sg_commit() after a transient write: the write has
// acquired a command buffer, sg_shutdown() must not wait forever for it
UTEST(sokol_gfx_metal, shutdown_after_uncommitted_write) {
    setup();
    sg_buffer buf = sg_make_buffer(&(sg_buffer_desc){
        .usage = { .storage_buffer = true, .write_transient = true },
        .size = 64,
    });
    sg_write_buffer_transient(&(sg_write_buffer_desc){
        .src.data = { .ptr = pattern, .size = 64 },
        .dst.buffer = buf,
    });
    // unlike teardown(), don't run the completion handlers first
    sg_shutdown();
    T(metal_mock_num_deadlocks() == 0);
    // drop a never committed command buffer before its handler can run,
    // the handler would signal the destroyed semaphore
    metal_mock_drain_pool();
    teardown_after_shutdown();
}

//== leak check ================================================================
UTEST(sokol_gfx_metal, no_leaks_full_lifecycle) {
    setup();
    swapchain_t sc = make_swapchain(64, 32, 1, true);
    sg_shader shd = make_shader();
    sg_pipeline pip = make_pipeline(shd);
    sg_buffer vbuf = make_vbuf();
    sg_image img = make_2d_image();
    sg_view view = make_texture_view(img);
    sg_sampler smp = sg_make_sampler(&(sg_sampler_desc){0});
    for (int i = 0; i < 3; i++) {
        sg_begin_pass(&(sg_pass){ .swapchain = swapchain(&sc) });
        sg_apply_pipeline(pip);
        sg_apply_bindings(&(sg_bindings){ .vertex_buffers[0] = vbuf });
        sg_draw(0, 3, 1);
        sg_end_pass();
        sg_commit();
    }
    sg_destroy_view(view);
    sg_destroy_sampler(smp);
    sg_destroy_image(img);
    sg_destroy_buffer(vbuf);
    sg_destroy_pipeline(pip);
    sg_destroy_shader(shd);
    teardown();
    discard_swapchain(&sc);
    T(metal_mock_live_objects_total() == 0);
}

UTEST_MAIN()
