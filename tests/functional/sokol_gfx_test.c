//------------------------------------------------------------------------------
//  sokol-gfx-test.c
//
//  LLM maintained.
//
//  NOTE: this is not only testing the public API behaviour, but also
//  accesses private functions and data. It may make sense to split
//  these into two separate tests.
//------------------------------------------------------------------------------
#include "force_dummy_backend.h"
#define SOKOL_IMPL
#define SOKOL_TRACE_HOOKS
#include "sokol_gfx.h"
#include "utest.h"
#include <limits.h>     // INT_MAX
#include <math.h>       // NAN, INFINITY

#define T(b) EXPECT_TRUE(b)

#define MAX_LOGITEMS (32)
static int num_log_called = 0;
static sg_log_item log_items[MAX_LOGITEMS];

static void test_logger(const char* tag, uint32_t log_level, uint32_t log_item_id, const char* message_or_null, uint32_t line_nr, const char* filename_or_null, void* user_data) {
    (void)tag;
    (void)log_level;
    (void)message_or_null;
    (void)line_nr;
    (void)filename_or_null;
    (void)user_data;
    if (num_log_called < MAX_LOGITEMS) {
        log_items[num_log_called++] = log_item_id;
    }
}

static void reset_log_items(void) {
    num_log_called = 0;
    memset(log_items, 0, sizeof(log_items));
}

static void setup(const sg_desc* desc) {
    reset_log_items();
    sg_desc desc_with_logger = *desc;
    desc_with_logger.logger.func = test_logger;
    sg_setup(&desc_with_logger);
}

static sg_buffer create_buffer(void) {
    static const float data[] = { 1, 2, 3, 4 };
    return sg_make_buffer(&(sg_buffer_desc){ .data = SG_RANGE(data) });
}

static sg_image create_image(void) {
    return sg_make_image(&(sg_image_desc){
        .usage.color_attachment = true,
        .width = 256,
        .height = 128
    });
}

static sg_shader create_shader(void) {
    return sg_make_shader(&(sg_shader_desc){0});
}

static sg_pipeline create_pipeline(void) {
    return sg_make_pipeline(&(sg_pipeline_desc){
        .layout = {
            .attrs[0].format = SG_VERTEXFORMAT_FLOAT3
        },
        .shader = sg_make_shader(&(sg_shader_desc){0})
    });
}

static sg_view create_view(void) {
    return sg_make_view(&(sg_view_desc){
        .color_attachment.image = sg_make_image(&(sg_image_desc){
            .usage.color_attachment = true,
            .width = 128,
            .height = 128,
        })
    });
}

UTEST(sokol_gfx, init_shutdown) {
    setup(&(sg_desc){0});
    T(sg_isvalid());
    sg_shutdown();
    T(!sg_isvalid());
}

UTEST(sokol_gfx, query_desc) {
    setup(&(sg_desc){
        .buffer_pool_size = 1024,
        .sampler_pool_size = 8,
        .shader_pool_size = 128,
        .view_pool_size = 64,
    });
    const sg_desc desc = sg_query_desc();
    T(desc.buffer_pool_size == 1024);
    T(desc.image_pool_size == _SG_DEFAULT_IMAGE_POOL_SIZE);
    T(desc.sampler_pool_size == 8);
    T(desc.shader_pool_size == 128);
    T(desc.pipeline_pool_size == _SG_DEFAULT_PIPELINE_POOL_SIZE);
    T(desc.view_pool_size == 64);
    T(desc.uniform_buffer_size == _SG_DEFAULT_UB_SIZE);
    sg_shutdown();
}

UTEST(sokol_gfx, query_backend) {
    setup(&(sg_desc){0});
    T(sg_query_backend() == SG_BACKEND_DUMMY);
    sg_shutdown();
}

UTEST(sokol_gfx, pool_size) {
    setup(&(sg_desc){
        .buffer_pool_size = 1024,
        .image_pool_size = 2048,
        .shader_pool_size = 128,
        .pipeline_pool_size = 256,
        .view_pool_size = 64,
    });
    T(sg_isvalid());
    /* pool slot 0 is reserved (this is the "invalid slot") */
    T(_sg.pools.buffer_pool.size == 1025);
    T(_sg.pools.image_pool.size == 2049);
    T(_sg.pools.shader_pool.size == 129);
    T(_sg.pools.pipeline_pool.size == 257);
    T(_sg.pools.view_pool.size == 65);
    T(_sg.pools.buffer_pool.queue_top == 1024);
    T(_sg.pools.image_pool.queue_top == 2048);
    T(_sg.pools.shader_pool.queue_top == 128);
    T(_sg.pools.pipeline_pool.queue_top == 256);
    T(_sg.pools.view_pool.queue_top == 64);
    sg_shutdown();
}

UTEST(sokol_gfx, alloc_fail_destroy_buffers) {
    setup(&(sg_desc){
        .buffer_pool_size = 3
    });
    T(sg_isvalid());

    sg_buffer buf[3] = { {0} };
    for (int i = 0; i < 3; i++) {
        buf[i] = sg_alloc_buffer();
        T(buf[i].id != SG_INVALID_ID);
        T((2-i) == _sg.pools.buffer_pool.queue_top);
        T(sg_query_buffer_state(buf[i]) == SG_RESOURCESTATE_ALLOC);
    }
    /* the next alloc will fail because the pool is exhausted */
    sg_buffer b3 = sg_alloc_buffer();
    T(b3.id == SG_INVALID_ID);
    T(sg_query_buffer_state(b3) == SG_RESOURCESTATE_INVALID);

    /* before destroying, the resources must be either in valid or failed state */
    for (int i = 0; i < 3; i++) {
        sg_fail_buffer(buf[i]);
        T(sg_query_buffer_state(buf[i]) == SG_RESOURCESTATE_FAILED);
    }
    for (int i = 0; i < 3; i++) {
        sg_destroy_buffer(buf[i]);
        T(sg_query_buffer_state(buf[i]) == SG_RESOURCESTATE_INVALID);
        T((i+1) == _sg.pools.buffer_pool.queue_top);
    }
    sg_shutdown();
}

UTEST(sokol_gfx, alloc_fail_destroy_images) {
    setup(&(sg_desc){
        .image_pool_size = 3
    });
    T(sg_isvalid());

    sg_image img[3] = { {0} };
    for (int i = 0; i < 3; i++) {
        img[i] = sg_alloc_image();
        T(img[i].id != SG_INVALID_ID);
        T((2-i) == _sg.pools.image_pool.queue_top);
        T(sg_query_image_state(img[i]) == SG_RESOURCESTATE_ALLOC);
    }
    /* the next alloc will fail because the pool is exhausted */
    sg_image i3 = sg_alloc_image();
    T(i3.id == SG_INVALID_ID);
    T(sg_query_image_state(i3) == SG_RESOURCESTATE_INVALID);

    /* before destroying, the resources must be either in valid or failed state */
    for (int i = 0; i < 3; i++) {
        sg_fail_image(img[i]);
        T(sg_query_image_state(img[i]) == SG_RESOURCESTATE_FAILED);
    }
    for (int i = 0; i < 3; i++) {
        sg_destroy_image(img[i]);
        T(sg_query_image_state(img[i]) == SG_RESOURCESTATE_INVALID);
        T((i+1) == _sg.pools.image_pool.queue_top);
    }
    sg_shutdown();
}

UTEST(sokol_gfx, alloc_fail_destroy_samplers) {
    setup(&(sg_desc){
        .sampler_pool_size = 3,
    });

    sg_sampler smp[3] = { {0} };
    for (int i = 0; i < 3; i++) {
        smp[i] = sg_alloc_sampler();
        T(smp[i].id != SG_INVALID_ID);
        T((2-i) == _sg.pools.sampler_pool.queue_top);
        T(sg_query_sampler_state(smp[i]) == SG_RESOURCESTATE_ALLOC);
    }
    // the next alloc will fail because the pool is exhausted
    sg_sampler s3 = sg_alloc_sampler();
    T(s3.id == SG_INVALID_ID);
    T(sg_query_sampler_state(s3) == SG_RESOURCESTATE_INVALID);

    // before destroying, the resources must be either in valid or failed state
    for (int i = 0; i < 3; i++) {
        sg_fail_sampler(smp[i]);
        T(sg_query_sampler_state(smp[i]) == SG_RESOURCESTATE_FAILED);
    }
    for (int i = 0; i < 3; i++) {
        sg_destroy_sampler(smp[i]);
        T(sg_query_sampler_state(smp[i]) == SG_RESOURCESTATE_INVALID);
        T((i+1) == _sg.pools.sampler_pool.queue_top);
    }
    sg_shutdown();
}

UTEST(sokol_gfx, alloc_fail_destroy_shaders) {
    setup(&(sg_desc){
        .shader_pool_size = 3
    });
    T(sg_isvalid());

    sg_shader shd[3] = { {0} };
    for (int i = 0; i < 3; i++) {
        shd[i] = sg_alloc_shader();
        T(shd[i].id != SG_INVALID_ID);
        T((2-i) == _sg.pools.shader_pool.queue_top);
        T(sg_query_shader_state(shd[i]) == SG_RESOURCESTATE_ALLOC);
    }
    /* the next alloc will fail because the pool is exhausted */
    sg_shader s3 = sg_alloc_shader();
    T(s3.id == SG_INVALID_ID);
    T(sg_query_shader_state(s3) == SG_RESOURCESTATE_INVALID);

    /* before destroying, the resources must be either in valid or failed state */
    for (int i = 0; i < 3; i++) {
        sg_fail_shader(shd[i]);
        T(sg_query_shader_state(shd[i]) == SG_RESOURCESTATE_FAILED);
    }
    for (int i = 0; i < 3; i++) {
        sg_destroy_shader(shd[i]);
        T(sg_query_shader_state(shd[i]) == SG_RESOURCESTATE_INVALID);
        T((i+1) == _sg.pools.shader_pool.queue_top);
    }
    sg_shutdown();
}

UTEST(sokol_gfx, alloc_fail_destroy_pipelines) {
    setup(&(sg_desc){
        .pipeline_pool_size = 3
    });
    T(sg_isvalid());

    sg_pipeline pip[3] = { {0} };
    for (int i = 0; i < 3; i++) {
        pip[i] = sg_alloc_pipeline();
        T(pip[i].id != SG_INVALID_ID);
        T((2-i) == _sg.pools.pipeline_pool.queue_top);
        T(sg_query_pipeline_state(pip[i]) == SG_RESOURCESTATE_ALLOC);
    }

    /* the next alloc will fail because the pool is exhausted */
    sg_pipeline p3 = sg_alloc_pipeline();
    T(p3.id == SG_INVALID_ID);
    T(sg_query_pipeline_state(p3) == SG_RESOURCESTATE_INVALID);

    /* before destroying, the resources must be either in valid or failed state */
    for (int i = 0; i < 3; i++) {
        sg_fail_pipeline(pip[i]);
        T(sg_query_pipeline_state(pip[i]) == SG_RESOURCESTATE_FAILED);
    }
    for (int i = 0; i < 3; i++) {
        sg_destroy_pipeline(pip[i]);
        T(sg_query_pipeline_state(pip[i]) == SG_RESOURCESTATE_INVALID);
        T((i+1) == _sg.pools.pipeline_pool.queue_top);
    }
    sg_shutdown();
}

UTEST(sokol_gfx, alloc_fail_destroy_views) {
    setup(&(sg_desc){
        .view_pool_size = 3
    });
    T(sg_isvalid());

    sg_view views[3] = { {0} };
    for (int i = 0; i < 3; i++) {
        views[i] = sg_alloc_view();
        T(views[i].id != SG_INVALID_ID);
        T((2-i) == _sg.pools.view_pool.queue_top);
        T(sg_query_view_state(views[i]) == SG_RESOURCESTATE_ALLOC);
    }
    // the next alloc will fail because the pool is exhausted
    sg_view v3 = sg_alloc_view();
    T(v3.id == SG_INVALID_ID);
    T(sg_query_view_state(v3) == SG_RESOURCESTATE_INVALID);

    // before destroying, the resources must be either in valid or failed state
    for (int i = 0; i < 3; i++) {
        sg_fail_view(views[i]);
        T(sg_query_view_state(views[i]) == SG_RESOURCESTATE_FAILED);
    }
    for (int i = 0; i < 3; i++) {
        sg_destroy_view(views[i]);
        T(sg_query_view_state(views[i]) == SG_RESOURCESTATE_INVALID);
        T((i+1) == _sg.pools.view_pool.queue_top);
    }
    sg_shutdown();
}

UTEST(sokol_gfx, make_destroy_buffers) {
    setup(&(sg_desc){
        .buffer_pool_size = 3
    });
    T(sg_isvalid());

    float data[] = { 1.0f, 2.0f, 3.0f, 4.0f };

    sg_buffer buf[3] = { {0} };
    sg_buffer_desc desc = { .data = SG_RANGE(data) };
    for (int i = 0; i < 3; i++) {
        buf[i] = sg_make_buffer(&desc);
        T(buf[i].id != SG_INVALID_ID);
        T((2-i) == _sg.pools.buffer_pool.queue_top);
        T(sg_query_buffer_state(buf[i]) == SG_RESOURCESTATE_VALID);
        const _sg_buffer_t* bufptr = _sg_lookup_buffer(buf[i].id);
        T(bufptr);
        T(bufptr->slot.id == buf[i].id);
        T(bufptr->slot.state == SG_RESOURCESTATE_VALID);
        T(bufptr->cmn.size == sizeof(data));
        T(bufptr->cmn.usage.vertex_buffer);
        T(!bufptr->cmn.usage.write_transient);
        T(!bufptr->cmn.usage.copy_dst);
        T(bufptr->cmn.validate.bind_frame_index == 0);
        T(bufptr->cmn.validate.copy_src_frame_index == 0);
        T(bufptr->cmn.write_transient_frame_index == 0);
        T(bufptr->cmn.num_slots == 1);
        T(bufptr->cmn.active_slot == 0);
    }
    /* trying to create another one fails because pool is exhausted */
    T(sg_make_buffer(&desc).id == SG_INVALID_ID);

    for (int i = 0; i < 3; i++) {
        sg_destroy_buffer(buf[i]);
        T(sg_query_buffer_state(buf[i]) == SG_RESOURCESTATE_INVALID);
        T((i+1) == _sg.pools.buffer_pool.queue_top);
    }
    sg_shutdown();
}

UTEST(sokol_gfx, make_destroy_images) {
    setup(&(sg_desc){
        .image_pool_size = 3
    });
    T(sg_isvalid());

    uint32_t data[8*8] = { 0 };

    sg_image img[3] = { {0} };
    sg_image_desc desc = {
        .width = 8,
        .height = 8,
        .data = SG_RANGE(data)
    };
    for (int i = 0; i < 3; i++) {
        img[i] = sg_make_image(&desc);
        T(img[i].id != SG_INVALID_ID);
        T((2-i) == _sg.pools.image_pool.queue_top);
        T(sg_query_image_state(img[i]) == SG_RESOURCESTATE_VALID);
        const _sg_image_t* imgptr = _sg_lookup_image(img[i].id);
        T(imgptr);
        T(imgptr->slot.id == img[i].id);
        T(imgptr->slot.state == SG_RESOURCESTATE_VALID);
        T(imgptr->cmn.type == SG_IMAGETYPE_2D);
        T(!imgptr->cmn.usage.color_attachment);
        T(imgptr->cmn.width == 8);
        T(imgptr->cmn.height == 8);
        T(imgptr->cmn.num_slices == 1);
        T(imgptr->cmn.num_mipmaps == 1);
        T(imgptr->cmn.pixel_format == SG_PIXELFORMAT_RGBA8);
        T(imgptr->cmn.sample_count == 1);
        T(imgptr->cmn.num_slots == 1);
        T(imgptr->cmn.active_slot == 0);
    }
    // trying to create another one fails because pool is exhausted
    T(sg_make_image(&desc).id == SG_INVALID_ID);

    for (int i = 0; i < 3; i++) {
        sg_destroy_image(img[i]);
        T(sg_query_image_state(img[i]) == SG_RESOURCESTATE_INVALID);
        T((i+1) == _sg.pools.image_pool.queue_top);
    }
    sg_shutdown();
}

UTEST(sokol_gfx, make_destroy_samplers) {
    setup(&(sg_desc){
        .sampler_pool_size = 3
    });
    T(sg_isvalid());

    sg_sampler smp[3] = { {0} };
    sg_sampler_desc desc = { 0 };
    for (int i = 0; i < 3; i++) {
        smp[i] = sg_make_sampler(&desc);
        T(smp[i].id != SG_INVALID_ID);
        T((2-i) == _sg.pools.sampler_pool.queue_top);
        T(sg_query_sampler_state(smp[i]) == SG_RESOURCESTATE_VALID);
        const _sg_sampler_t* smpptr = _sg_lookup_sampler(smp[i].id);
        T(smpptr);
        T(smpptr->slot.id == smp[i].id);
        T(smpptr->slot.state == SG_RESOURCESTATE_VALID);
        T(smpptr->cmn.min_filter == SG_FILTER_NEAREST);
        T(smpptr->cmn.mag_filter == SG_FILTER_NEAREST);
        T(smpptr->cmn.mipmap_filter == SG_FILTER_NEAREST);
        T(smpptr->cmn.wrap_u == SG_WRAP_REPEAT);
        T(smpptr->cmn.wrap_v == SG_WRAP_REPEAT);
        T(smpptr->cmn.wrap_w == SG_WRAP_REPEAT);
        T(smpptr->cmn.min_lod == 0.0f);
        T(smpptr->cmn.max_lod == FLT_MAX);
        T(smpptr->cmn.border_color == SG_BORDERCOLOR_OPAQUE_BLACK);
        T(smpptr->cmn.compare == SG_COMPAREFUNC_NEVER);
        T(smpptr->cmn.max_anisotropy == 1);
    }
    // trying to create another one fails because pool is exhausted
    T(sg_make_sampler(&desc).id == SG_INVALID_ID);

    for (int i = 0; i < 3; i++) {
        sg_destroy_sampler(smp[i]);
        T(sg_query_sampler_state(smp[i]) == SG_RESOURCESTATE_INVALID);
        T((i+1) == _sg.pools.sampler_pool.queue_top);
    }
    sg_shutdown();
}

UTEST(sokol_gfx, shader_texture_without_sampler) {
    setup(&(sg_desc){0});
    sg_shader shd = sg_make_shader(&(sg_shader_desc){
        .views[0].texture = { .stage = SG_SHADERSTAGE_VERTEX, .image_type = SG_IMAGETYPE_2D,
            .sample_type = SG_IMAGESAMPLETYPE_UNFILTERABLE_FLOAT },
        .views[1].texture = { .stage = SG_SHADERSTAGE_FRAGMENT, .image_type = SG_IMAGETYPE_ARRAY,
            .sample_type = SG_IMAGESAMPLETYPE_UINT },
    });
    T(sg_query_shader_state(shd) == SG_RESOURCESTATE_VALID);
    const _sg_shader_t* shader = _sg_lookup_shader(shd.id);
    T(shader->cmn.views[0].view_type == SG_VIEWTYPE_TEXTURE);
    T(shader->cmn.views[1].view_type == SG_VIEWTYPE_TEXTURE);
    T(num_log_called == 0);
    sg_shutdown();
}

UTEST(sokol_gfx, shader_texture_load_and_sample) {
    setup(&(sg_desc){0});
    sg_shader_desc desc = {
        .views[0].texture = { .stage = SG_SHADERSTAGE_FRAGMENT, .image_type = SG_IMAGETYPE_2D,
            .sample_type = SG_IMAGESAMPLETYPE_UNFILTERABLE_FLOAT },
        .views[1].texture = { .stage = SG_SHADERSTAGE_FRAGMENT, .image_type = SG_IMAGETYPE_2D,
            .sample_type = SG_IMAGESAMPLETYPE_FLOAT },
        .samplers[0] = { .stage = SG_SHADERSTAGE_FRAGMENT, .sampler_type = SG_SAMPLERTYPE_FILTERING },
        .texture_sampler_pairs[0] = { .stage = SG_SHADERSTAGE_FRAGMENT, .view_slot = 1, .sampler_slot = 0 },
    };
    sg_shader shd = sg_make_shader(&desc);
    T(sg_query_shader_state(shd) == SG_RESOURCESTATE_VALID);
    T(num_log_called == 0);
    sg_destroy_shader(shd);
    // Sampling the unfilterable texture must still fail.
    desc.texture_sampler_pairs[0].view_slot = 0;
    shd = sg_make_shader(&desc);
    T(sg_query_shader_state(shd) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_SHADERDESC_NONFILTERING_SAMPLER_REQUIRED);
    sg_shutdown();
}

UTEST(sokol_gfx, shader_unused_sampler_rejected) {
    setup(&(sg_desc){0});
    sg_shader shd = sg_make_shader(&(sg_shader_desc){
        .views[0].texture = { .stage = SG_SHADERSTAGE_FRAGMENT, .image_type = SG_IMAGETYPE_2D },
        .samplers[0] = { .stage = SG_SHADERSTAGE_FRAGMENT, .sampler_type = SG_SAMPLERTYPE_FILTERING },
    });
    T(sg_query_shader_state(shd) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_SHADERDESC_SAMPLER_NOT_REFERENCED_BY_TEXTURE_SAMPLER_PAIRS);
    sg_shutdown();
}

UTEST(sokol_gfx, make_destroy_shaders) {
    setup(&(sg_desc){
        .shader_pool_size = 3
    });
    T(sg_isvalid());

    sg_shader shd[3] = { {0} };
    sg_shader_desc desc = {
        .uniform_blocks[0] = {
            .stage = SG_SHADERSTAGE_VERTEX,
            .size = 16
        }
    };
    for (int i = 0; i < 3; i++) {
        shd[i] = sg_make_shader(&desc);
        T(shd[i].id != SG_INVALID_ID);
        T((2-i) == _sg.pools.shader_pool.queue_top);
        T(sg_query_shader_state(shd[i]) == SG_RESOURCESTATE_VALID);
        const _sg_shader_t* shdptr = _sg_lookup_shader(shd[i].id);
        T(shdptr);
        T(shdptr->slot.id == shd[i].id);
        T(shdptr->slot.state == SG_RESOURCESTATE_VALID);
        T(shdptr->cmn.uniform_blocks[0].stage == SG_SHADERSTAGE_VERTEX);
        T(shdptr->cmn.uniform_blocks[0].size == 16);
    }
    /* trying to create another one fails because pool is exhausted */
    T(sg_make_shader(&desc).id == SG_INVALID_ID);

    for (int i = 0; i < 3; i++) {
        sg_destroy_shader(shd[i]);
        T(sg_query_shader_state(shd[i]) == SG_RESOURCESTATE_INVALID);
        T((i+1) == _sg.pools.shader_pool.queue_top);
    }
    sg_shutdown();
}

UTEST(sokol_gfx, make_destroy_pipelines) {
    setup(&(sg_desc){
        .pipeline_pool_size = 3
    });
    T(sg_isvalid());

    sg_pipeline pip[3] = { {0} };
    sg_pipeline_desc desc = {
        .shader = sg_make_shader(&(sg_shader_desc){ 0 }),
        .layout = {
            .attrs = {
                [0] = { .format=SG_VERTEXFORMAT_FLOAT3 },
                [1] = { .format=SG_VERTEXFORMAT_FLOAT4 }
            }
        },
    };
    for (int i = 0; i < 3; i++) {
        pip[i] = sg_make_pipeline(&desc);
        T(pip[i].id != SG_INVALID_ID);
        T((2-i) == _sg.pools.pipeline_pool.queue_top);
        T(sg_query_pipeline_state(pip[i]) == SG_RESOURCESTATE_VALID);
        const _sg_pipeline_t* pipptr = _sg_lookup_pipeline(pip[i].id);
        T(pipptr);
        T(pipptr->slot.id == pip[i].id);
        T(pipptr->slot.state == SG_RESOURCESTATE_VALID);
        T(pipptr->cmn.shader.sref.id == desc.shader.id);
        T(pipptr->cmn.color_count == 1);
        T(pipptr->cmn.colors[0].pixel_format == SG_PIXELFORMAT_RGBA8);
        T(pipptr->cmn.depth.pixel_format == SG_PIXELFORMAT_DEPTH_STENCIL);
        T(pipptr->cmn.sample_count == 1);
        T(pipptr->cmn.index_type == SG_INDEXTYPE_NONE);
        T(pipptr->cmn.vertex_buffer_layout_active[0]);
        T(!pipptr->cmn.vertex_buffer_layout_active[1]);
    }
    /* trying to create another one fails because pool is exhausted */
    T(sg_make_pipeline(&desc).id == SG_INVALID_ID);

    for (int i = 0; i < 3; i++) {
        sg_destroy_pipeline(pip[i]);
        T(sg_query_pipeline_state(pip[i]) == SG_RESOURCESTATE_INVALID);
        T((i+1) == _sg.pools.pipeline_pool.queue_top);
    }
    sg_shutdown();
}

UTEST(sokol_gfx, make_destroy_views) {
    setup(&(sg_desc){
        .view_pool_size = 3
    });
    T(sg_isvalid());

    sg_view views[3] = { {0} };

    sg_image img = sg_make_image(&(sg_image_desc){
        .usage.color_attachment = true,
        .width = 128,
        .height = 128,
    });
    const sg_view_desc view_desc = { .color_attachment.image = img };
    for (int i = 0; i < 3; i++) {
        views[i] = sg_make_view(&view_desc);
        T(views[i].id != SG_INVALID_ID);
        T((2-i) == _sg.pools.view_pool.queue_top);
        T(sg_query_view_state(views[i]) == SG_RESOURCESTATE_VALID);
        const _sg_view_t* viewptr = _sg_lookup_view(views[i].id);
        T(viewptr);
        T(viewptr->slot.id == views[i].id);
        T(viewptr->slot.state == SG_RESOURCESTATE_VALID);
    }
    // trying to create another one fails because pool is exhausted
    T(sg_make_view(&view_desc).id == SG_INVALID_ID);

    for (int i = 0; i < 3; i++) {
        sg_destroy_view(views[i]);
        T(sg_query_view_state(views[i]) == SG_RESOURCESTATE_INVALID);
        T((i+1) == _sg.pools.view_pool.queue_top);
    }
    sg_shutdown();
}

UTEST(sokol_gfx, generation_counter) {
    setup(&(sg_desc){
        .buffer_pool_size = 1,
    });

    static float data[] = { 1.0f, 2.0f, 3.0f, 4.0f };
    for (int i = 0; i < 64; i++) {
        sg_buffer buf = sg_make_buffer(&(sg_buffer_desc){ .data = SG_RANGE(data) });
        T(buf.id != SG_INVALID_ID);
        T(sg_query_buffer_state(buf) == SG_RESOURCESTATE_VALID);
        T((buf.id >> 16) == (uint32_t)(i + 1));   /* this is the generation counter */
        T(_sg_slot_index(buf.id) == 1); /* slot index should remain the same */
        sg_destroy_buffer(buf);
        T(sg_query_buffer_state(buf) == SG_RESOURCESTATE_INVALID);
    }
    sg_shutdown();
}

UTEST(sokol_gfx, query_buffer_defaults) {
    setup(&(sg_desc){0});
    sg_buffer_desc desc;
    desc = sg_query_buffer_defaults(&(sg_buffer_desc){0});
    T(desc.usage.vertex_buffer);
    T(!desc.usage.write_transient);
    T(!desc.usage.copy_dst);
    desc = sg_query_buffer_defaults(&(sg_buffer_desc){ .usage.index_buffer = true });
    T(desc.usage.index_buffer);
    T(!desc.usage.vertex_buffer);
    desc = sg_query_buffer_defaults(&(sg_buffer_desc){ .usage = { .staging_buffer = true, .copy_src = true } });
    T(desc.usage.staging_buffer);
    T(desc.usage.copy_src);
    T(!desc.usage.vertex_buffer);
    desc = sg_query_buffer_defaults(&(sg_buffer_desc){ .usage.write_transient = true });
    T(desc.usage.vertex_buffer);
    T(desc.usage.write_transient);
    sg_shutdown();
}

UTEST(sokol_gfx, query_image_defaults) {
    setup(&(sg_desc){0});
    const sg_image_desc desc = sg_query_image_defaults(&(sg_image_desc){0});
    T(desc.type == SG_IMAGETYPE_2D);
    T(!desc.usage.color_attachment);
    T(!desc.usage.resolve_attachment);
    T(!desc.usage.depth_stencil_attachment);
    T(!desc.usage.copy_dst);
    T(!desc.usage.write_transient);
    T(!desc.usage.write_unsealed);
    T(desc.num_mipmaps == 1);
    T(desc.pixel_format == SG_PIXELFORMAT_RGBA8);
    T(desc.sample_count == 1);
    sg_shutdown();
}

UTEST(sokol_gfx, query_sampler_defaults) {
    setup(&(sg_desc){0});
    const sg_sampler_desc desc = sg_query_sampler_defaults(&(sg_sampler_desc){0});
    T(desc.min_filter == SG_FILTER_NEAREST);
    T(desc.mag_filter == SG_FILTER_NEAREST);
    T(desc.mipmap_filter == SG_FILTER_NEAREST);
    T(desc.wrap_u == SG_WRAP_REPEAT);
    T(desc.wrap_v == SG_WRAP_REPEAT);
    T(desc.wrap_w == SG_WRAP_REPEAT);
    T(desc.min_lod == 0.0f);
    T(desc.max_lod == FLT_MAX);
    T(desc.border_color == SG_BORDERCOLOR_OPAQUE_BLACK);
    T(desc.compare == SG_COMPAREFUNC_NEVER);
    T(desc.max_anisotropy == 1);
    sg_shutdown();
}

UTEST(sokol_gfx, query_shader_defaults) {
    setup(&(sg_desc){0});
    const sg_shader_desc desc = sg_query_shader_defaults(&(sg_shader_desc){0});
    T(0 == strcmp(desc.vertex_func.entry, "main"));
    T(0 == strcmp(desc.fragment_func.entry, "main"));
    sg_shutdown();
}

UTEST(sokol_gfx, query_pipeline_defaults) {
    setup(&(sg_desc){0});
    const sg_pipeline_desc desc = sg_query_pipeline_defaults(&(sg_pipeline_desc){
        .layout.attrs = {
            [0].format = SG_VERTEXFORMAT_FLOAT3,
            [1].format = SG_VERTEXFORMAT_FLOAT4
        }
    });
    T(desc.layout.buffers[0].stride == 28);
    T(desc.layout.buffers[0].step_rate == 1);
    T(desc.layout.buffers[0].step_func == SG_VERTEXSTEP_PER_VERTEX);
    T(desc.layout.attrs[0].offset == 0);
    T(desc.layout.attrs[0].buffer_index == 0);
    T(desc.layout.attrs[0].format == SG_VERTEXFORMAT_FLOAT3);
    T(desc.layout.attrs[1].offset == 12);
    T(desc.layout.attrs[1].buffer_index == 0);
    T(desc.layout.attrs[1].format == SG_VERTEXFORMAT_FLOAT4);
    T(desc.stencil.front.fail_op == SG_STENCILOP_KEEP);
    T(desc.stencil.front.depth_fail_op == SG_STENCILOP_KEEP);
    T(desc.stencil.front.pass_op == SG_STENCILOP_KEEP);
    T(desc.stencil.front.compare == SG_COMPAREFUNC_ALWAYS);
    T(desc.stencil.back.fail_op == SG_STENCILOP_KEEP);
    T(desc.stencil.back.depth_fail_op == SG_STENCILOP_KEEP);
    T(desc.stencil.back.pass_op == SG_STENCILOP_KEEP);
    T(desc.stencil.back.compare == SG_COMPAREFUNC_ALWAYS);
    T(desc.stencil.enabled == false);
    T(desc.stencil.read_mask == 0);
    T(desc.stencil.write_mask == 0);
    T(desc.stencil.ref == 0);
    T(desc.depth.pixel_format == SG_PIXELFORMAT_DEPTH_STENCIL);
    T(desc.depth.compare == SG_COMPAREFUNC_ALWAYS);
    T(desc.depth.write_enabled == false);
    T(desc.depth.bias == 0);
    T(desc.depth.bias_slope_scale == 0);
    T(desc.depth.bias_clamp == 0);
    T(desc.color_count == 1);
    T(desc.colors[0].pixel_format == SG_PIXELFORMAT_RGBA8);
    T(desc.colors[0].write_mask == 0xF);
    T(desc.colors[0].blend.enabled == false);
    T(desc.colors[0].blend.src_factor_rgb == SG_BLENDFACTOR_ONE);
    T(desc.colors[0].blend.dst_factor_rgb == SG_BLENDFACTOR_ZERO);
    T(desc.colors[0].blend.op_rgb == SG_BLENDOP_ADD);
    T(desc.colors[0].blend.src_factor_alpha == SG_BLENDFACTOR_ONE);
    T(desc.colors[0].blend.dst_factor_alpha == SG_BLENDFACTOR_ZERO);
    T(desc.colors[0].blend.op_alpha == SG_BLENDOP_ADD);
    T(desc.alpha_to_coverage_enabled == false);
    T(desc.primitive_type == SG_PRIMITIVETYPE_TRIANGLES);
    T(desc.index_type == SG_INDEXTYPE_NONE);
    T(desc.cull_mode == SG_CULLMODE_NONE);
    T(desc.face_winding == SG_FACEWINDING_CW);
    T(desc.sample_count == 1);
    sg_shutdown();
}

// test that color attachment defaults are set in all attachments
UTEST(sokol_gfx, query_mrt_pipeline_defaults) {
    setup(&(sg_desc){0});
    const sg_pipeline_desc desc = sg_query_pipeline_defaults(&(sg_pipeline_desc){
        .color_count = 3,
    });
    T(desc.color_count == 3);
    for (int i = 0; i < desc.color_count; i++) {
        T(desc.colors[i].pixel_format == SG_PIXELFORMAT_RGBA8);
        T(desc.colors[i].write_mask == 0xF);
        T(desc.colors[i].blend.enabled == false);
        T(desc.colors[i].blend.src_factor_rgb == SG_BLENDFACTOR_ONE);
        T(desc.colors[i].blend.dst_factor_rgb == SG_BLENDFACTOR_ZERO);
        T(desc.colors[i].blend.op_rgb == SG_BLENDOP_ADD);
        T(desc.colors[i].blend.src_factor_alpha == SG_BLENDFACTOR_ONE);
        T(desc.colors[i].blend.dst_factor_alpha == SG_BLENDFACTOR_ZERO);
        T(desc.colors[i].blend.op_alpha == SG_BLENDOP_ADD);
    };
    sg_shutdown();
}

// test that first color attachment values are duplicated to other attachments
UTEST(sokol_gfx, multiple_color_state) {
    setup(&(sg_desc){0});
    const sg_pipeline_desc desc = sg_query_pipeline_defaults(&(sg_pipeline_desc){
        .color_count = 3,
        .colors = {
            [0] = {
                .pixel_format = SG_PIXELFORMAT_R8,
                .write_mask = SG_COLORMASK_BA,
                .blend = {
                    .enabled = true,
                    .src_factor_rgb = SG_BLENDFACTOR_SRC_COLOR,
                    .dst_factor_rgb = SG_BLENDFACTOR_DST_COLOR,
                    .op_rgb = SG_BLENDOP_SUBTRACT,
                    .src_factor_alpha = SG_BLENDFACTOR_SRC_ALPHA,
                    .dst_factor_alpha = SG_BLENDFACTOR_DST_ALPHA,
                    .op_alpha = SG_BLENDOP_REVERSE_SUBTRACT
                }
            },
            [2] = {
                .pixel_format = SG_PIXELFORMAT_RG8,
                .write_mask = SG_COLORMASK_GA,
                .blend = {
                    .enabled = true,
                    .src_factor_rgb = SG_BLENDFACTOR_DST_COLOR,
                    .dst_factor_rgb = SG_BLENDFACTOR_SRC_COLOR,
                    .op_rgb = SG_BLENDOP_REVERSE_SUBTRACT,
                    .src_factor_alpha = SG_BLENDFACTOR_DST_ALPHA,
                    .dst_factor_alpha = SG_BLENDFACTOR_SRC_ALPHA,
                    .op_alpha = SG_BLENDOP_SUBTRACT
                }
            },
        }
    });
    T(desc.color_count == 3);

    T(desc.colors[0].pixel_format == SG_PIXELFORMAT_R8);
    T(desc.colors[0].write_mask == SG_COLORMASK_BA);
    T(desc.colors[0].blend.enabled == true);
    T(desc.colors[0].blend.src_factor_rgb == SG_BLENDFACTOR_SRC_COLOR);
    T(desc.colors[0].blend.dst_factor_rgb == SG_BLENDFACTOR_DST_COLOR);
    T(desc.colors[0].blend.op_rgb == SG_BLENDOP_SUBTRACT);
    T(desc.colors[0].blend.src_factor_alpha == SG_BLENDFACTOR_SRC_ALPHA);
    T(desc.colors[0].blend.dst_factor_alpha == SG_BLENDFACTOR_DST_ALPHA);
    T(desc.colors[0].blend.op_alpha == SG_BLENDOP_REVERSE_SUBTRACT);

    T(desc.colors[1].pixel_format == SG_PIXELFORMAT_RGBA8);
    T(desc.colors[1].write_mask == SG_COLORMASK_RGBA);
    T(desc.colors[1].blend.enabled == false);
    T(desc.colors[1].blend.src_factor_rgb == SG_BLENDFACTOR_ONE);
    T(desc.colors[1].blend.dst_factor_rgb == SG_BLENDFACTOR_ZERO);
    T(desc.colors[1].blend.op_rgb == SG_BLENDOP_ADD);
    T(desc.colors[1].blend.src_factor_alpha == SG_BLENDFACTOR_ONE);
    T(desc.colors[1].blend.dst_factor_alpha == SG_BLENDFACTOR_ZERO);
    T(desc.colors[1].blend.op_alpha == SG_BLENDOP_ADD);

    T(desc.colors[2].pixel_format == SG_PIXELFORMAT_RG8);
    T(desc.colors[2].write_mask == SG_COLORMASK_GA);
    T(desc.colors[2].blend.enabled == true);
    T(desc.colors[2].blend.src_factor_rgb == SG_BLENDFACTOR_DST_COLOR);
    T(desc.colors[2].blend.dst_factor_rgb == SG_BLENDFACTOR_SRC_COLOR);
    T(desc.colors[2].blend.op_rgb == SG_BLENDOP_REVERSE_SUBTRACT);
    T(desc.colors[2].blend.src_factor_alpha == SG_BLENDFACTOR_DST_ALPHA);
    T(desc.colors[2].blend.dst_factor_alpha == SG_BLENDFACTOR_SRC_ALPHA);
    T(desc.colors[2].blend.op_alpha == SG_BLENDOP_SUBTRACT);

    sg_shutdown();
}

UTEST(sokol_gfx, query_view_defaults) {
    setup(&(sg_desc){0});
    const sg_view_desc desc = sg_query_view_defaults(&(sg_view_desc){0});
    T(desc.texture.image.id == SG_INVALID_ID);
    T(desc.texture.mip_levels.count == 0);
    sg_shutdown();
}

UTEST(sokol_gfx, query_buffer_info) {
    setup(&(sg_desc){0});
    sg_buffer buf = sg_make_buffer(&(sg_buffer_desc){
        .size = 256,
        .usage = {
            .vertex_buffer = true,
            .write_transient = true,
        },
    });
    T(buf.id != SG_INVALID_ID);
    const sg_buffer_info info = sg_query_buffer_info(buf);
    T(info.slot.state == SG_RESOURCESTATE_VALID);
    T(info.slot.res_id == buf.id);
    sg_shutdown();
}

UTEST(sokol_gfx, query_image_info) {
    setup(&(sg_desc){0});
    sg_image img = sg_make_image(&(sg_image_desc){
        .usage.color_attachment = true,
        .width = 256,
        .height = 128
    });
    T(img.id != SG_INVALID_ID);
    const sg_image_info info = sg_query_image_info(img);
    T(info.slot.state == SG_RESOURCESTATE_VALID);
    T(info.slot.res_id == img.id);
    T(info.num_slots == 1);
    sg_shutdown();
}

UTEST(sokoL_gfx, query_sampler_info) {
    setup(&(sg_desc){0});
    sg_sampler smp = sg_make_sampler(&(sg_sampler_desc){ 0 });
    T(smp.id != SG_INVALID_ID);
    const sg_sampler_info info = sg_query_sampler_info(smp);
    T(info.slot.state == SG_RESOURCESTATE_VALID);
    T(info.slot.res_id == smp.id);
    sg_shutdown();
}

UTEST(sokol_gfx, query_shader_info) {
    setup(&(sg_desc){0});
    sg_shader shd = sg_make_shader(&(sg_shader_desc){
        .attrs = {
            [0] = { .glsl_name = "pos" }
        },
        .vertex_func.source = "bla",
        .fragment_func.source = "blub"
    });
    const sg_shader_info info = sg_query_shader_info(shd);
    T(info.slot.state == SG_RESOURCESTATE_VALID);
    T(info.slot.res_id == shd.id);
    sg_shutdown();
}

UTEST(sokol_gfx, query_pipeline_info) {
    setup(&(sg_desc){0});
    sg_pipeline pip = sg_make_pipeline(&(sg_pipeline_desc){
        .layout = {
            .attrs[0].format = SG_VERTEXFORMAT_FLOAT3
        },
        .shader = sg_make_shader(&(sg_shader_desc){
            .attrs = {
                [0] = { .glsl_name = "pos" }
            },
            .vertex_func.source = "bla",
            .fragment_func.source = "blub"
        })
    });
    const sg_pipeline_info info = sg_query_pipeline_info(pip);
    T(info.slot.state == SG_RESOURCESTATE_VALID);
    T(info.slot.res_id == pip.id);
    sg_shutdown();
}

UTEST(sokol_gfx, query_view_info) {
    setup(&(sg_desc){0});
    const sg_image img = sg_make_image(&(sg_image_desc){
        .usage.color_attachment = true,
        .width = 128,
        .height = 128,
    });
    sg_view view = sg_make_view(&(sg_view_desc){
        .color_attachment.image = img,
    });
    const sg_view_info info = sg_query_view_info(view);
    T(info.slot.state == SG_RESOURCESTATE_VALID);
    T(info.slot.res_id == view.id);
    sg_shutdown();
}

UTEST(sokol_gfx, query_buffer_desc) {
    setup(&(sg_desc){0});

    sg_buffer b0 = sg_make_buffer(&(sg_buffer_desc){
        .size = 32,
        .usage.write_transient = true,
        .label = "bla",
    });
    const sg_buffer_desc b0_desc = sg_query_buffer_desc(b0);
    T(b0_desc.size == 32);
    T(b0_desc.usage.vertex_buffer);
    T(b0_desc.usage.write_transient);
    T(b0_desc.data.ptr == 0);
    T(b0_desc.data.size == 0);
    T(b0_desc.gl_buffer == 0);
    T(b0_desc.mtl_buffer == 0);
    T(b0_desc.d3d11_buffer == 0);
    T(b0_desc.wgpu_buffer == 0);
    T(sg_query_buffer_size(b0) == 32);
    T(sg_query_buffer_usage(b0).write_transient);

    float vtx_data[16];
    sg_buffer b1 = sg_make_buffer(&(sg_buffer_desc){
        .data = SG_RANGE(vtx_data)
    });
    const sg_buffer_desc b1_desc = sg_query_buffer_desc(b1);
    T(b1_desc.size == sizeof(vtx_data));
    T(b1_desc.usage.vertex_buffer);
    T(!b1_desc.usage.write_transient);
    T(!b1_desc.usage.copy_dst);
    T(b1_desc.data.ptr == 0);
    T(b1_desc.data.size == 0);
    T(sg_query_buffer_size(b1) == sizeof(vtx_data));
    T(sg_query_buffer_usage(b1).vertex_buffer);
    T(!sg_query_buffer_usage(b1).write_transient);

    uint16_t idx_data[8];
    sg_buffer b2 = sg_make_buffer(&(sg_buffer_desc){
        .usage.index_buffer = true,
        .data = SG_RANGE(idx_data),
    });
    const sg_buffer_desc b2_desc = sg_query_buffer_desc(b2);
    T(b2_desc.size == sizeof(idx_data));
    T(b2_desc.usage.index_buffer);
    T(!b2_desc.usage.write_transient);
    T(!b2_desc.usage.copy_dst);
    T(b2_desc.data.ptr == 0);
    T(b2_desc.data.size == 0);
    T(sg_query_buffer_size(b2) == sizeof(idx_data));
    T(sg_query_buffer_usage(b2).index_buffer);
    T(!sg_query_buffer_usage(b2).write_transient);

    // invalid buffer (returns zeroed desc)
    sg_buffer b3 = sg_make_buffer(&(sg_buffer_desc){
        .size = 32,
        .usage.write_transient = true,
        .label = "bla",
    });
    sg_destroy_buffer(b3);
    const sg_buffer_desc b3_desc = sg_query_buffer_desc(b3);
    T(b3_desc.size == 0);
    T(!b3_desc.usage.write_transient);
    T(sg_query_buffer_size(b3) == 0);
    T(!sg_query_buffer_usage(b3).write_transient);
    sg_shutdown();
}

UTEST(sokol_gfx, query_image_desc) {
    setup(&(sg_desc){0});

    sg_image i0 = sg_make_image(&(sg_image_desc){
        .width = 256,
        .height = 512,
        .pixel_format = SG_PIXELFORMAT_R8,
        .usage.copy_dst = true,
    });
    const sg_image_desc i0_desc = sg_query_image_desc(i0);
    T(i0_desc.type == SG_IMAGETYPE_2D);
    T(!i0_desc.usage.color_attachment);
    T(!i0_desc.usage.resolve_attachment);
    T(!i0_desc.usage.depth_stencil_attachment);
    T(i0_desc.usage.copy_dst);
    T(i0_desc.width == 256);
    T(i0_desc.height == 512);
    T(i0_desc.num_slices == 1);
    T(i0_desc.num_mipmaps == 1);
    T(i0_desc.pixel_format == SG_PIXELFORMAT_R8);
    T(i0_desc.sample_count == 1);
    T(i0_desc.data.ptr == 0);
    T(i0_desc.data.size == 0);
    T(i0_desc.gl_texture == 0);
    T(i0_desc.gl_texture_target == 0);
    T(i0_desc.mtl_texture == 0);
    T(i0_desc.d3d11_texture == 0);
    T(i0_desc.wgpu_texture == 0);
    T(sg_query_image_type(i0) == SG_IMAGETYPE_2D);
    T(sg_query_image_width(i0) == 256);
    T(sg_query_image_height(i0) == 512);
    T(sg_query_image_num_slices(i0) == 1);
    T(sg_query_image_num_mipmaps(i0) == 1);
    T(sg_query_image_pixelformat(i0) == SG_PIXELFORMAT_R8);
    T(sg_query_image_sample_count(i0) == 1);
    sg_destroy_image(i0);
    const sg_image_desc i0_desc_x = sg_query_image_desc(i0);
    T(i0_desc_x.type == 0);
    T(!i0_desc_x.usage.color_attachment);
    T(!i0_desc_x.usage.resolve_attachment);
    T(!i0_desc_x.usage.depth_stencil_attachment);
    T(!i0_desc_x.usage.copy_dst);
    T(i0_desc_x.width == 0);
    T(i0_desc_x.height == 0);
    T(i0_desc_x.num_slices == 0);
    T(i0_desc_x.num_mipmaps == 0);
    T(i0_desc_x.pixel_format == 0);
    T(i0_desc_x.sample_count == 0);
    T(sg_query_image_type(i0) == _SG_IMAGETYPE_DEFAULT);
    T(sg_query_image_width(i0) == 0);
    T(sg_query_image_height(i0) == 0);
    T(sg_query_image_num_slices(i0) == 0);
    T(sg_query_image_num_mipmaps(i0) == 0);
    T(sg_query_image_pixelformat(i0) == _SG_PIXELFORMAT_DEFAULT);
    T(sg_query_image_sample_count(i0) == 0);

    sg_shutdown();
}

UTEST(sokol_gfx, query_sampler_desc) {
    setup(&(sg_desc){0});
    sg_sampler s0 = sg_make_sampler(&(sg_sampler_desc){
        .min_filter = SG_FILTER_LINEAR,
        .mag_filter = SG_FILTER_LINEAR,
        .mipmap_filter = SG_FILTER_LINEAR,
        .wrap_v = SG_WRAP_MIRRORED_REPEAT,
        .max_anisotropy = 8,
        .border_color = SG_BORDERCOLOR_TRANSPARENT_BLACK,
        .compare = SG_COMPAREFUNC_GREATER,
    });
    const sg_sampler_desc s0_desc = sg_query_sampler_desc(s0);
    T(s0_desc.min_filter == SG_FILTER_LINEAR);
    T(s0_desc.mag_filter == SG_FILTER_LINEAR);
    T(s0_desc.mipmap_filter == SG_FILTER_LINEAR);
    T(s0_desc.wrap_u == SG_WRAP_REPEAT);
    T(s0_desc.wrap_v == SG_WRAP_MIRRORED_REPEAT);
    T(s0_desc.wrap_w == SG_WRAP_REPEAT);
    T(s0_desc.min_lod == 0.0f);
    T(s0_desc.max_lod == FLT_MAX);
    T(s0_desc.border_color == SG_BORDERCOLOR_TRANSPARENT_BLACK);
    T(s0_desc.compare == SG_COMPAREFUNC_GREATER);
    T(s0_desc.max_anisotropy == 8);

    sg_destroy_sampler(s0);
    const sg_sampler_desc s0_desc_x = sg_query_sampler_desc(s0);
    T(s0_desc_x.min_filter == 0);
    T(s0_desc_x.compare == 0);

    sg_shutdown();
}

UTEST(sokol_gfx, query_shader_desc) {
    setup(&(sg_desc){0});

    sg_shader s0 = sg_make_shader(&(sg_shader_desc){
        .attrs = {
            [0] = { .glsl_name = "pos", .hlsl_sem_name = "POS", .hlsl_sem_index = 1 },
        },
        .vertex_func.source = "vs_source",
        .fragment_func.source = "fs_source",
        .uniform_blocks = {
            [0] = {
                .stage = SG_SHADERSTAGE_VERTEX,
                .size = 128,
                .layout = SG_UNIFORMLAYOUT_STD140,
                .glsl_uniforms = {
                    [0] = { .glsl_name = "blub", .type = SG_UNIFORMTYPE_FLOAT4, .array_count = 1 },
                    [1] = { .glsl_name = "blob", .type = SG_UNIFORMTYPE_FLOAT2, .array_count = 1 },
                }
            }
        },
        .views[0].texture = { .stage = SG_SHADERSTAGE_VERTEX, .image_type = SG_IMAGETYPE_2D, .sample_type = SG_IMAGESAMPLETYPE_FLOAT, .multisampled = true },
        .views[1].texture = { .stage = SG_SHADERSTAGE_VERTEX, .image_type = SG_IMAGETYPE_3D, .sample_type = SG_IMAGESAMPLETYPE_DEPTH },
        .views[2].texture = { .stage = SG_SHADERSTAGE_FRAGMENT, .image_type = SG_IMAGETYPE_ARRAY, .sample_type = SG_IMAGESAMPLETYPE_DEPTH },
        .views[3].texture = { .stage = SG_SHADERSTAGE_FRAGMENT, .image_type = SG_IMAGETYPE_CUBE, .sample_type = SG_IMAGESAMPLETYPE_UNFILTERABLE_FLOAT },
        .samplers[0] = { .stage = SG_SHADERSTAGE_VERTEX, .sampler_type = SG_SAMPLERTYPE_FILTERING },
        .samplers[1] = { .stage = SG_SHADERSTAGE_VERTEX, .sampler_type = SG_SAMPLERTYPE_COMPARISON },
        .samplers[2] = { .stage = SG_SHADERSTAGE_FRAGMENT, .sampler_type = SG_SAMPLERTYPE_COMPARISON },
        .samplers[3] = { .stage = SG_SHADERSTAGE_FRAGMENT, .sampler_type = SG_SAMPLERTYPE_NONFILTERING },
        .texture_sampler_pairs[0] = { .stage = SG_SHADERSTAGE_VERTEX, .view_slot = 0, .sampler_slot = 0, .glsl_name = "img0" },
        .texture_sampler_pairs[1] = { .stage = SG_SHADERSTAGE_VERTEX, .view_slot = 1, .sampler_slot = 1, .glsl_name = "img1" },
        .texture_sampler_pairs[2] = { .stage = SG_SHADERSTAGE_FRAGMENT, .view_slot = 2, .sampler_slot = 2, .glsl_name = "img3" },
        .texture_sampler_pairs[3] = { .stage = SG_SHADERSTAGE_FRAGMENT, .view_slot = 3, .sampler_slot = 3, .glsl_name = "img4" },
        .label = "label",
    });
    const sg_shader_desc s0_desc = sg_query_shader_desc(s0);
    T(s0_desc.attrs[0].glsl_name == 0);
    T(s0_desc.attrs[0].hlsl_sem_name == 0);
    T(s0_desc.attrs[0].hlsl_sem_index == 0);
    T(s0_desc.vertex_func.source == 0);
    T(s0_desc.fragment_func.source == 0);
    T(s0_desc.uniform_blocks[0].size == 128);
    T(s0_desc.uniform_blocks[0].layout == 0);
    T(s0_desc.uniform_blocks[0].glsl_uniforms[0].glsl_name == 0);
    T(s0_desc.uniform_blocks[0].glsl_uniforms[0].type == 0);
    T(s0_desc.uniform_blocks[0].glsl_uniforms[0].array_count == 0);
    T(s0_desc.views[0].texture.stage == SG_SHADERSTAGE_VERTEX);
    T(s0_desc.views[0].texture.image_type == SG_IMAGETYPE_2D);
    T(s0_desc.views[0].texture.sample_type == SG_IMAGESAMPLETYPE_FLOAT);
    T(s0_desc.views[0].texture.multisampled);
    T(s0_desc.views[1].texture.stage == SG_SHADERSTAGE_VERTEX);
    T(s0_desc.views[1].texture.image_type == SG_IMAGETYPE_3D);
    T(s0_desc.views[1].texture.sample_type == SG_IMAGESAMPLETYPE_DEPTH);
    T(s0_desc.views[1].texture.multisampled == false);
    T(s0_desc.views[2].texture.stage == SG_SHADERSTAGE_FRAGMENT);
    T(s0_desc.views[2].texture.image_type == SG_IMAGETYPE_ARRAY);
    T(s0_desc.views[2].texture.sample_type == SG_IMAGESAMPLETYPE_DEPTH);
    T(s0_desc.views[2].texture.multisampled == false);
    T(s0_desc.views[3].texture.stage == SG_SHADERSTAGE_FRAGMENT);
    T(s0_desc.views[3].texture.image_type == SG_IMAGETYPE_CUBE);
    T(s0_desc.views[3].texture.sample_type == SG_IMAGESAMPLETYPE_UNFILTERABLE_FLOAT);
    T(s0_desc.views[3].texture.multisampled == false);
    T(s0_desc.samplers[0].stage == SG_SHADERSTAGE_VERTEX);
    T(s0_desc.samplers[0].sampler_type == SG_SAMPLERTYPE_FILTERING);
    T(s0_desc.samplers[1].stage == SG_SHADERSTAGE_VERTEX);
    T(s0_desc.samplers[1].sampler_type == SG_SAMPLERTYPE_COMPARISON);
    T(s0_desc.samplers[2].stage == SG_SHADERSTAGE_FRAGMENT);
    T(s0_desc.samplers[2].sampler_type == SG_SAMPLERTYPE_COMPARISON);
    T(s0_desc.samplers[3].stage == SG_SHADERSTAGE_FRAGMENT);
    T(s0_desc.samplers[3].sampler_type == SG_SAMPLERTYPE_NONFILTERING);
    T(s0_desc.texture_sampler_pairs[0].stage == SG_SHADERSTAGE_VERTEX);
    T(s0_desc.texture_sampler_pairs[0].view_slot == 0);
    T(s0_desc.texture_sampler_pairs[0].sampler_slot == 0);
    T(s0_desc.texture_sampler_pairs[0].glsl_name == 0);
    T(s0_desc.texture_sampler_pairs[1].stage == SG_SHADERSTAGE_VERTEX);
    T(s0_desc.texture_sampler_pairs[1].view_slot == 1);
    T(s0_desc.texture_sampler_pairs[1].sampler_slot == 1);
    T(s0_desc.texture_sampler_pairs[1].glsl_name == 0);
    T(s0_desc.texture_sampler_pairs[2].stage == SG_SHADERSTAGE_FRAGMENT);
    T(s0_desc.texture_sampler_pairs[2].view_slot == 2);
    T(s0_desc.texture_sampler_pairs[2].sampler_slot == 2);
    T(s0_desc.texture_sampler_pairs[2].glsl_name == 0);
    T(s0_desc.texture_sampler_pairs[3].stage == SG_SHADERSTAGE_FRAGMENT);
    T(s0_desc.texture_sampler_pairs[3].view_slot == 3);
    T(s0_desc.texture_sampler_pairs[3].sampler_slot == 3);
    T(s0_desc.texture_sampler_pairs[3].glsl_name == 0);

    sg_shutdown();
}

UTEST(sokol_gfx, query_pipeline_desc) {
    setup(&(sg_desc){0});

    sg_shader shd = sg_make_shader(&(sg_shader_desc){0});
    sg_pipeline p0 = sg_make_pipeline(&(sg_pipeline_desc){
        .shader = shd,
        .layout = {
            .attrs = {
                [0] = { .format = SG_VERTEXFORMAT_FLOAT4 },
                [1] = { .format = SG_VERTEXFORMAT_FLOAT2 },
            }
        },
        .label = "p0",
    });

    const sg_pipeline_desc p0_desc = sg_query_pipeline_desc(p0);
    T(p0_desc.shader.id == shd.id);
    T(p0_desc.layout.buffers[0].stride == 24);
    T(p0_desc.layout.buffers[0].step_func == SG_VERTEXSTEP_PER_VERTEX);
    T(p0_desc.layout.buffers[0].step_rate == 1);
    T(p0_desc.layout.buffers[1].stride == 0);
    T(p0_desc.layout.buffers[1].step_func == 0);
    T(p0_desc.layout.buffers[1].step_rate == 0);
    T(p0_desc.layout.attrs[0].format == SG_VERTEXFORMAT_FLOAT4);
    T(p0_desc.layout.attrs[0].offset == 0);
    T(p0_desc.layout.attrs[0].buffer_index == 0);
    T(p0_desc.layout.attrs[1].format == SG_VERTEXFORMAT_FLOAT2);
    T(p0_desc.layout.attrs[1].offset == 16);
    T(p0_desc.layout.attrs[1].buffer_index == 0);
    T(p0_desc.layout.attrs[2].format == 0);
    T(p0_desc.layout.attrs[2].offset == 0);
    T(p0_desc.layout.attrs[2].buffer_index == 0);
    T(p0_desc.depth.pixel_format == SG_PIXELFORMAT_DEPTH_STENCIL);
    T(p0_desc.depth.compare == SG_COMPAREFUNC_ALWAYS);
    T(p0_desc.depth.write_enabled == false);
    T(p0_desc.depth.bias == 0.0f);
    T(p0_desc.depth.bias_slope_scale == 0.0f);
    T(p0_desc.depth.bias_clamp == 0.0f);
    T(p0_desc.stencil.enabled == false);
    T(p0_desc.stencil.front.compare == SG_COMPAREFUNC_ALWAYS);
    T(p0_desc.stencil.front.fail_op == SG_STENCILOP_KEEP);
    T(p0_desc.stencil.front.depth_fail_op == SG_STENCILOP_KEEP);
    T(p0_desc.stencil.front.pass_op == SG_STENCILOP_KEEP);
    T(p0_desc.stencil.back.compare == SG_COMPAREFUNC_ALWAYS);
    T(p0_desc.stencil.back.fail_op == SG_STENCILOP_KEEP);
    T(p0_desc.stencil.back.depth_fail_op == SG_STENCILOP_KEEP);
    T(p0_desc.stencil.back.pass_op == SG_STENCILOP_KEEP);
    T(p0_desc.stencil.read_mask == 0);
    T(p0_desc.stencil.write_mask == 0);
    T(p0_desc.stencil.ref == 0);
    T(p0_desc.color_count == 1);
    T(p0_desc.colors[0].pixel_format == SG_PIXELFORMAT_RGBA8);
    T(p0_desc.colors[0].write_mask == SG_COLORMASK_RGBA);
    T(p0_desc.colors[0].blend.enabled == false);
    T(p0_desc.colors[0].blend.src_factor_rgb == SG_BLENDFACTOR_ONE);
    T(p0_desc.colors[0].blend.dst_factor_rgb == SG_BLENDFACTOR_ZERO);
    T(p0_desc.colors[0].blend.op_rgb == SG_BLENDOP_ADD);
    T(p0_desc.colors[0].blend.src_factor_alpha == SG_BLENDFACTOR_ONE);
    T(p0_desc.colors[0].blend.dst_factor_alpha == SG_BLENDFACTOR_ZERO);
    T(p0_desc.colors[0].blend.op_alpha == SG_BLENDOP_ADD);
    T(p0_desc.primitive_type == SG_PRIMITIVETYPE_TRIANGLES);
    T(p0_desc.index_type == SG_INDEXTYPE_NONE);
    T(p0_desc.cull_mode == SG_CULLMODE_NONE);
    T(p0_desc.face_winding == SG_FACEWINDING_CW);
    T(p0_desc.sample_count == 1);
    T(p0_desc.blend_color.r == 0.0f);
    T(p0_desc.blend_color.g == 0.0f);
    T(p0_desc.blend_color.b == 0.0f);
    T(p0_desc.blend_color.a == 0.0f);
    T(p0_desc.alpha_to_coverage_enabled == false);
    T(p0_desc.label == 0);
    sg_shutdown();
}

UTEST(sokol_gfx, query_view_desc) {
    setup(&(sg_desc){0});

    const sg_image_desc color_img_desc = {
        .usage.color_attachment = true,
        .width = 128,
        .height = 128,
    };
    const sg_image_desc depth_img_desc = {
        .usage.depth_stencil_attachment = true,
        .width = 128,
        .height = 128,
        .pixel_format = SG_PIXELFORMAT_DEPTH,
    };
    sg_image color_img = sg_make_image(&color_img_desc);
    sg_image depth_img = sg_make_image(&depth_img_desc);
    sg_view color_view = sg_make_view(&(sg_view_desc){ .color_attachment.image = color_img });
    sg_view depth_view = sg_make_view(&(sg_view_desc){ .depth_stencil_attachment.image = depth_img });

    const sg_view_desc color_view_desc = sg_query_view_desc(color_view);
    T(color_view_desc.color_attachment.image.id == color_img.id);
    T(color_view_desc.color_attachment.mip_level == 0);
    T(color_view_desc.color_attachment.slice == 0);
    const sg_view_desc depth_view_desc = sg_query_view_desc(depth_view);
    T(depth_view_desc.depth_stencil_attachment.image.id == depth_img.id);
    T(depth_view_desc.depth_stencil_attachment.mip_level == 0);
    T(depth_view_desc.depth_stencil_attachment.slice == 0);

    sg_shutdown();
}

UTEST(sokol_gfx, buffer_resource_states) {
    setup(&(sg_desc){0});
    sg_buffer buf = sg_alloc_buffer();
    T(sg_query_buffer_state(buf) == SG_RESOURCESTATE_ALLOC);
    sg_init_buffer(buf, &(sg_buffer_desc){ .usage.write_transient = true, .size = 128 });
    T(sg_query_buffer_state(buf) == SG_RESOURCESTATE_VALID);
    sg_uninit_buffer(buf);
    T(sg_query_buffer_state(buf) == SG_RESOURCESTATE_ALLOC);
    sg_dealloc_buffer(buf);
    T(sg_query_buffer_state(buf) == SG_RESOURCESTATE_INVALID);
    sg_shutdown();
}

UTEST(sokol_gfx, image_resource_states) {
    setup(&(sg_desc){0});
    sg_image img = sg_alloc_image();
    T(sg_query_image_state(img) == SG_RESOURCESTATE_ALLOC);
    sg_init_image(img, &(sg_image_desc){ .usage.color_attachment = true, .width = 16, .height = 16 });
    T(sg_query_image_state(img) == SG_RESOURCESTATE_VALID);
    sg_uninit_image(img);
    T(sg_query_image_state(img) == SG_RESOURCESTATE_ALLOC);
    sg_dealloc_image(img);
    T(sg_query_image_state(img) == SG_RESOURCESTATE_INVALID);
    sg_shutdown();
}

UTEST(sokol_gfx, sampler_resource_states) {
    setup(&(sg_desc){0});
    sg_sampler smp = sg_alloc_sampler();
    T(sg_query_sampler_state(smp) == SG_RESOURCESTATE_ALLOC);
    sg_init_sampler(smp, &(sg_sampler_desc){ .min_filter = SG_FILTER_LINEAR, .mag_filter = SG_FILTER_LINEAR });
    T(sg_query_sampler_state(smp) == SG_RESOURCESTATE_VALID);
    sg_uninit_sampler(smp);
    T(sg_query_sampler_state(smp) == SG_RESOURCESTATE_ALLOC);
    sg_dealloc_sampler(smp);
    T(sg_query_sampler_state(smp) == SG_RESOURCESTATE_INVALID);
    sg_shutdown();
}

UTEST(sokol_gfx, shader_resource_states) {
    setup(&(sg_desc){0});
    sg_shader shd = sg_alloc_shader();
    T(sg_query_shader_state(shd) == SG_RESOURCESTATE_ALLOC);
    sg_init_shader(shd, &(sg_shader_desc){0});
    T(sg_query_shader_state(shd) == SG_RESOURCESTATE_VALID);
    sg_uninit_shader(shd);
    T(sg_query_shader_state(shd) == SG_RESOURCESTATE_ALLOC);
    sg_dealloc_shader(shd);
    T(sg_query_shader_state(shd) == SG_RESOURCESTATE_INVALID);
    sg_shutdown();
}

UTEST(sokol_gfx, pipeline_resource_states) {
    setup(&(sg_desc){0});
    sg_pipeline pip = sg_alloc_pipeline();
    T(sg_query_pipeline_state(pip) == SG_RESOURCESTATE_ALLOC);
    sg_init_pipeline(pip, &(sg_pipeline_desc){
        .shader = sg_make_shader(&(sg_shader_desc){0}),
        .layout.attrs[0].format = SG_VERTEXFORMAT_FLOAT3
    });
    T(sg_query_pipeline_state(pip) == SG_RESOURCESTATE_VALID);
    sg_uninit_pipeline(pip);
    T(sg_query_pipeline_state(pip) == SG_RESOURCESTATE_ALLOC);
    sg_dealloc_pipeline(pip);
    T(sg_query_pipeline_state(pip) == SG_RESOURCESTATE_INVALID);
    sg_shutdown();
}

UTEST(sokol_gfx, view_resource_states) {
    setup(&(sg_desc){0});
    sg_view view = sg_alloc_view();
    T(sg_query_view_state(view) == SG_RESOURCESTATE_ALLOC);
    sg_init_view(view, &(sg_view_desc){
        .color_attachment.image = sg_make_image(&(sg_image_desc){ .usage.color_attachment = true, .width = 16, .height = 16 }),
    });
    T(sg_query_view_state(view) == SG_RESOURCESTATE_VALID);
    sg_uninit_view(view);
    T(sg_query_view_state(view) == SG_RESOURCESTATE_ALLOC);
    sg_dealloc_view(view);
    T(sg_query_view_state(view) == SG_RESOURCESTATE_INVALID);
    sg_shutdown();
}

UTEST(sokol_gfx, buffer_uninit_count) {
    setup(&(sg_desc){0});
    const sg_buffer_desc desc = { .usage.write_transient = true, .size = 128 };
    sg_buffer buf = sg_make_buffer(&desc);
    T(sg_query_buffer_info(buf).slot.uninit_count == 0);
    sg_uninit_buffer(buf);
    T(sg_query_buffer_info(buf).slot.uninit_count == 1);
    sg_init_buffer(buf, &desc);
    T(sg_query_buffer_info(buf).slot.uninit_count == 1);
    sg_uninit_buffer(buf);
    T(sg_query_buffer_info(buf).slot.uninit_count == 2);
    sg_dealloc_buffer(buf);
    T(sg_query_buffer_info(buf).slot.uninit_count == 0);
    sg_shutdown();
}

UTEST(sokol_gfx, image_uninit_count) {
    setup(&(sg_desc){0});
    const sg_image_desc desc = { .usage.color_attachment = true, .width = 128, .height = 128 };
    sg_image img = sg_make_image(&desc);
    T(sg_query_image_info(img).slot.uninit_count == 0);
    sg_uninit_image(img);
    T(sg_query_image_info(img).slot.uninit_count == 1);
    sg_init_image(img, &desc);
    T(sg_query_image_info(img).slot.uninit_count == 1);
    sg_uninit_image(img);
    T(sg_query_image_info(img).slot.uninit_count == 2);
    sg_dealloc_image(img);
    T(sg_query_image_info(img).slot.uninit_count == 0);
    sg_shutdown();
}

UTEST(sokol_gfx, shader_uninit_count) {
    setup(&(sg_desc){0});
    const sg_shader_desc desc = {0};
    sg_shader shd = sg_make_shader(&desc);
    T(sg_query_shader_info(shd).slot.uninit_count == 0);
    sg_uninit_shader(shd);
    T(sg_query_shader_info(shd).slot.uninit_count == 1);
    sg_init_shader(shd, &desc);
    T(sg_query_shader_info(shd).slot.uninit_count == 1);
    sg_uninit_shader(shd);
    T(sg_query_shader_info(shd).slot.uninit_count == 2);
    sg_dealloc_shader(shd);
    T(sg_query_shader_info(shd).slot.uninit_count == 0);
    sg_shutdown();
}

UTEST(sokol_gfx, pipeline_uninit_count) {
    setup(&(sg_desc){0});
    const sg_pipeline_desc desc = { .shader = sg_make_shader(&(sg_shader_desc){0}) };
    sg_pipeline pip = sg_make_pipeline(&desc);
    T(sg_query_pipeline_info(pip).slot.uninit_count == 0);
    sg_uninit_pipeline(pip);
    T(sg_query_pipeline_info(pip).slot.uninit_count == 1);
    sg_init_pipeline(pip, &desc);
    T(sg_query_pipeline_info(pip).slot.uninit_count == 1);
    sg_uninit_pipeline(pip);
    T(sg_query_pipeline_info(pip).slot.uninit_count == 2);
    sg_dealloc_pipeline(pip);
    T(sg_query_pipeline_info(pip).slot.uninit_count == 0);
    sg_shutdown();
}

UTEST(sokol_gfx, view_uninit_count) {
    setup(&(sg_desc){0});
    const sg_image img = sg_make_image(&(sg_image_desc){
        .width = 128,
        .height = 128,
    });
    const sg_view_desc desc = { .texture.image = img };
    sg_view view = sg_make_view(&desc);
    T(sg_query_view_info(view).slot.uninit_count == 0);
    sg_uninit_view(view);
    T(sg_query_view_info(view).slot.uninit_count == 1);
    sg_init_view(view, &desc);
    T(sg_query_view_info(view).slot.uninit_count == 1);
    sg_uninit_view(view);
    T(sg_query_view_info(view).slot.uninit_count == 2);
    sg_dealloc_view(view);
    T(sg_query_view_info(view).slot.uninit_count == 0);
    sg_shutdown();
}

// copy sources with write_transient usage must be written in the current frame
static sg_buffer write_transient_once(sg_buffer buf) {
    if (sg_query_buffer_state(buf) == SG_RESOURCESTATE_VALID) {
        const uint32_t data = 0;
        sg_write_buffer_transient(&(sg_write_buffer_desc){ .src.data = SG_RANGE(data), .dst.buffer = buf, .size = sizeof(data) });
    }
    return buf;
}

static sg_buffer create_staging_buffer(size_t size) {
    return write_transient_once(sg_make_buffer(&(sg_buffer_desc){
        .size = size,
        .usage = { .staging_buffer = true, .write_transient = true, .copy_src = true },
    }));
}

static sg_buffer create_copy_dst_buffer(size_t size) {
    return sg_make_buffer(&(sg_buffer_desc){
        .size = size,
        .usage = { .vertex_buffer = true, .copy_dst = true },
    });
}

UTEST(sokol_gfx, copy_buffer_to_buffer_ok) {
    setup(&(sg_desc){0});
    sg_buffer src = create_staging_buffer(64);
    sg_buffer dst = create_copy_dst_buffer(64);
    T(sg_query_buffer_state(src) == SG_RESOURCESTATE_VALID);
    T(sg_query_buffer_state(dst) == SG_RESOURCESTATE_VALID);
    reset_log_items();
    sg_copy_buffer_to_buffer(&(sg_copy_buffer_to_buffer_desc){
        .src = { .buffer = src, .offset = 16 },
        .dst = { .buffer = dst, .offset = 32 },
        .size = 32,
    });
    T(num_log_called == 0);
    T(_sg_lookup_buffer(src.id)->cmn.validate.copy_src_frame_index == _sg.frame_index);
    sg_shutdown();
}

UTEST(sokol_gfx, copy_buffer_to_buffer_validate_usage) {
    setup(&(sg_desc){0});
    sg_buffer src = create_buffer();
    sg_buffer dst = create_buffer();
    T(sg_query_buffer_state(src) == SG_RESOURCESTATE_VALID);
    T(sg_query_buffer_state(dst) == SG_RESOURCESTATE_VALID);
    reset_log_items();
    sg_copy_buffer_to_buffer(&(sg_copy_buffer_to_buffer_desc){
        .src.buffer = src,
        .dst.buffer = dst,
        .size = 16,
    });
    T(log_items[0] == SG_LOGITEM_VALIDATE_COPYBUFFERTOBUFFER_COPY_SRC);
    T(log_items[1] == SG_LOGITEM_VALIDATE_COPYBUFFERTOBUFFER_COPY_DST);
    T(log_items[2] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 3);
    sg_shutdown();
}

UTEST(sokol_gfx, copy_buffer_to_buffer_validate_same_buffer) {
    setup(&(sg_desc){0});
    sg_buffer buf = sg_make_buffer(&(sg_buffer_desc){
        .size = 64,
        .usage = { .vertex_buffer = true, .copy_src = true, .copy_dst = true },
    });
    reset_log_items();
    sg_copy_buffer_to_buffer(&(sg_copy_buffer_to_buffer_desc){
        .src = { .buffer = buf, .offset = 0 },
        .dst = { .buffer = buf, .offset = 32 },
        .size = 16,
    });
    T(log_items[0] == SG_LOGITEM_VALIDATE_COPYBUFFERTOBUFFER_SRC_VS_DST_BUFFER);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_shutdown();
}

UTEST(sokol_gfx, copy_buffer_to_buffer_validate_size_and_offsets) {
    setup(&(sg_desc){0});
    sg_buffer src = create_staging_buffer(64);
    sg_buffer dst = create_copy_dst_buffer(32);
    reset_log_items();
    sg_copy_buffer_to_buffer(&(sg_copy_buffer_to_buffer_desc){
        .src = { .buffer = src, .offset = 2 },
        .dst = { .buffer = dst, .offset = 1 },
        .size = 0,
    });
    T(log_items[0] == SG_LOGITEM_VALIDATE_COPYBUFFERTOBUFFER_ZERO_SIZE);
    T(log_items[1] == SG_LOGITEM_VALIDATE_COPYBUFFERTOBUFFER_SRC_OFFSET_ALIGNMENT);
    T(log_items[2] == SG_LOGITEM_VALIDATE_COPYBUFFERTOBUFFER_DST_OFFSET_ALIGNMENT);
    T(log_items[3] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 4);
    reset_log_items();
    sg_copy_buffer_to_buffer(&(sg_copy_buffer_to_buffer_desc){
        .src = { .buffer = src, .offset = 32 },
        .dst = { .buffer = dst, .offset = 16 },
        .size = 32,
    });
    T(log_items[0] == SG_LOGITEM_VALIDATE_COPYBUFFERTOBUFFER_DST_OVERFLOW);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    reset_log_items();
    sg_copy_buffer_to_buffer(&(sg_copy_buffer_to_buffer_desc){
        .src = { .buffer = src, .offset = 48 },
        .dst = { .buffer = dst, .offset = 0 },
        .size = 32,
    });
    T(log_items[0] == SG_LOGITEM_VALIDATE_COPYBUFFERTOBUFFER_SRC_OVERFLOW);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_shutdown();
}

static sg_buffer create_copy_src_buffer(sg_buffer_usage usage, size_t size) {
    usage.copy_src = true;
    usage.write_transient = true;
    return write_transient_once(sg_make_buffer(&(sg_buffer_desc){ .size = size, .usage = usage }));
}

static sg_image create_copy_dst_image(int width, int height) {
    return sg_make_image(&(sg_image_desc){
        .width = width,
        .height = height,
        .pixel_format = SG_PIXELFORMAT_RGBA8,
        .usage.copy_dst = true,
    });
}

// override backend features after resource creation to test the validation rules in isolation
static void set_copy_buffer_to_image_features(bool relaxed_buffer_type, bool relaxed_bytes_per_row, bool separate_buffer_types) {
    _sg.features.copy_buffer_to_image_relaxed_buffer_type = relaxed_buffer_type;
    _sg.features.copy_buffer_to_image_relaxed_bytes_per_row = relaxed_bytes_per_row;
    _sg.features.separate_buffer_types = separate_buffer_types;
}

UTEST(sokol_gfx, copy_buffer_to_image_ok) {
    setup(&(sg_desc){0});
    sg_buffer src = create_staging_buffer(1024);
    sg_image dst = create_copy_dst_image(16, 16);
    T(sg_query_buffer_state(src) == SG_RESOURCESTATE_VALID);
    T(sg_query_image_state(dst) == SG_RESOURCESTATE_VALID);
    // staging source must pass with all restrictive features, 16x16 RGBA8 has a 64 byte row pitch
    set_copy_buffer_to_image_features(false, false, true);
    sg_copy_buffer_to_image(&(sg_copy_buffer_to_image_desc){ .src.buffer = src, .dst.image = dst });
    T(num_log_called == 0);
    sg_shutdown();
}

UTEST(sokol_gfx, copy_buffer_to_image_src_staging_index_buffer) {
    setup(&(sg_desc){0});
    sg_buffer src = create_copy_src_buffer((sg_buffer_usage){ .staging_index_buffer = true }, 1024);
    sg_image dst = create_copy_dst_image(16, 16);
    T(sg_query_buffer_state(src) == SG_RESOURCESTATE_VALID);
    T(sg_query_image_state(dst) == SG_RESOURCESTATE_VALID);
    // rejected independent of any backend feature
    for (int i = 0; i < 2; i++) {
        const bool relaxed = (i == 1);
        set_copy_buffer_to_image_features(relaxed, relaxed, false);
        reset_log_items();
        sg_copy_buffer_to_image(&(sg_copy_buffer_to_image_desc){ .src.buffer = src, .dst.image = dst });
        T(log_items[0] == SG_LOGITEM_VALIDATE_COPYBUFFERTOIMAGE_SRC_STAGING_INDEX_BUFFER);
        if (relaxed) {
            T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
            T(num_log_called == 2);
        } else {
            // additionally fails the staging-buffer-only and 256-byte-row checks
            T(log_items[1] == SG_LOGITEM_VALIDATE_COPYBUFFERTOIMAGE_SRC_STAGING_BUFFER);
            T(log_items[2] == SG_LOGITEM_VALIDATE_COPYBUFFERTOIMAGE_BYTESPERROW_MULTIPLE_256);
            T(log_items[3] == SG_LOGITEM_VALIDATION_FAILED);
            T(num_log_called == 4);
        }
    }
    sg_shutdown();
}

UTEST(sokol_gfx, copy_buffer_to_image_relaxed_buffer_type) {
    setup(&(sg_desc){0});
    sg_buffer vtx = create_copy_src_buffer((sg_buffer_usage){ .vertex_buffer = true }, 1024);
    sg_buffer idx = create_copy_src_buffer((sg_buffer_usage){ .index_buffer = true }, 1024);
    sg_image dst = create_copy_dst_image(16, 16);
    T(sg_query_buffer_state(vtx) == SG_RESOURCESTATE_VALID);
    T(sg_query_buffer_state(idx) == SG_RESOURCESTATE_VALID);
    T(sg_query_image_state(dst) == SG_RESOURCESTATE_VALID);

    // relaxed: any buffer type is accepted as source
    set_copy_buffer_to_image_features(true, true, false);
    sg_copy_buffer_to_image(&(sg_copy_buffer_to_image_desc){ .src.buffer = vtx, .dst.image = dst });
    sg_copy_buffer_to_image(&(sg_copy_buffer_to_image_desc){ .src.buffer = idx, .dst.image = dst });
    T(num_log_called == 0);

    // not relaxed (D3D11): only .staging_buffer is accepted
    set_copy_buffer_to_image_features(false, true, false);
    sg_copy_buffer_to_image(&(sg_copy_buffer_to_image_desc){ .src.buffer = vtx, .dst.image = dst });
    T(log_items[0] == SG_LOGITEM_VALIDATE_COPYBUFFERTOIMAGE_SRC_STAGING_BUFFER);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    reset_log_items();
    sg_copy_buffer_to_image(&(sg_copy_buffer_to_image_desc){ .src.buffer = idx, .dst.image = dst });
    T(log_items[0] == SG_LOGITEM_VALIDATE_COPYBUFFERTOIMAGE_SRC_STAGING_BUFFER);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_shutdown();
}

UTEST(sokol_gfx, copy_buffer_to_image_relaxed_bytes_per_row) {
    setup(&(sg_desc){0});
    sg_buffer vtx = create_copy_src_buffer((sg_buffer_usage){ .vertex_buffer = true }, 8192);
    sg_buffer stg = create_staging_buffer(4096);
    sg_image small = create_copy_dst_image(16, 16);     // 64 byte row pitch
    sg_image wide = create_copy_dst_image(64, 16);      // 256 byte row pitch
    T(sg_query_buffer_state(vtx) == SG_RESOURCESTATE_VALID);
    T(sg_query_buffer_state(stg) == SG_RESOURCESTATE_VALID);
    T(sg_query_image_state(small) == SG_RESOURCESTATE_VALID);
    T(sg_query_image_state(wide) == SG_RESOURCESTATE_VALID);

    // relaxed: any row pitch is fine
    set_copy_buffer_to_image_features(true, true, false);
    sg_copy_buffer_to_image(&(sg_copy_buffer_to_image_desc){ .src.buffer = vtx, .dst.image = small });
    T(num_log_called == 0);

    // not relaxed (WebGPU): non-staging source needs a 256 byte multiple row pitch
    set_copy_buffer_to_image_features(true, false, false);
    sg_copy_buffer_to_image(&(sg_copy_buffer_to_image_desc){ .src.buffer = vtx, .dst.image = small });
    T(log_items[0] == SG_LOGITEM_VALIDATE_COPYBUFFERTOIMAGE_BYTESPERROW_MULTIPLE_256);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    reset_log_items();
    // explicit bytes_per_row which is a multiple of the pixel size but not of 256
    sg_copy_buffer_to_image(&(sg_copy_buffer_to_image_desc){
        .src = { .buffer = vtx, .bytes_per_row = 320, .bytes_per_slice = 320 * 16 },
        .dst.image = wide,
    });
    T(log_items[0] == SG_LOGITEM_VALIDATE_COPYBUFFERTOIMAGE_BYTESPERROW_MULTIPLE_256);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    reset_log_items();
    // 256 byte multiple row pitch passes
    sg_copy_buffer_to_image(&(sg_copy_buffer_to_image_desc){ .src.buffer = vtx, .dst.image = wide });
    T(num_log_called == 0);
    // staging source is exempt from the 256 byte rule
    sg_copy_buffer_to_image(&(sg_copy_buffer_to_image_desc){ .src.buffer = stg, .dst.image = small });
    T(num_log_called == 0);
    sg_shutdown();
}

UTEST(sokol_gfx, copy_buffer_to_image_webgl2_index_buffer) {
    setup(&(sg_desc){0});
    sg_buffer idx = create_copy_src_buffer((sg_buffer_usage){ .index_buffer = true }, 1024);
    sg_buffer vtx = create_copy_src_buffer((sg_buffer_usage){ .vertex_buffer = true }, 1024);
    sg_buffer stg = create_staging_buffer(1024);
    sg_image dst = create_copy_dst_image(16, 16);
    T(sg_query_buffer_state(idx) == SG_RESOURCESTATE_VALID);
    T(sg_query_buffer_state(vtx) == SG_RESOURCESTATE_VALID);
    T(sg_query_buffer_state(stg) == SG_RESOURCESTATE_VALID);
    T(sg_query_image_state(dst) == SG_RESOURCESTATE_VALID);

    // separate buffer types (WebGL2): index buffers can't be a source
    set_copy_buffer_to_image_features(true, true, true);
    sg_copy_buffer_to_image(&(sg_copy_buffer_to_image_desc){ .src.buffer = idx, .dst.image = dst });
    T(log_items[0] == SG_LOGITEM_VALIDATE_COPYBUFFERTOIMAGE_WEBGL2_INDEX_BUFFER);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    reset_log_items();
    // ...but vertex and staging buffers are fine
    sg_copy_buffer_to_image(&(sg_copy_buffer_to_image_desc){ .src.buffer = vtx, .dst.image = dst });
    sg_copy_buffer_to_image(&(sg_copy_buffer_to_image_desc){ .src.buffer = stg, .dst.image = dst });
    T(num_log_called == 0);

    // without separate buffer types an index buffer source is fine
    set_copy_buffer_to_image_features(true, true, false);
    sg_copy_buffer_to_image(&(sg_copy_buffer_to_image_desc){ .src.buffer = idx, .dst.image = dst });
    T(num_log_called == 0);
    sg_shutdown();
}

static void copy_buffer_16_bytes(sg_buffer src, sg_buffer dst) {
    sg_copy_buffer_to_buffer(&(sg_copy_buffer_to_buffer_desc){ .src.buffer = src, .dst.buffer = dst, .size = 16 });
}

// WebGL2 can only copy between two index buffers or two non-index buffers
UTEST(sokol_gfx, copy_buffer_to_buffer_webgl2_index_buffer) {
    setup(&(sg_desc){0});
    sg_buffer src_stg = create_staging_buffer(64);
    sg_buffer src_stg_idx = create_copy_src_buffer((sg_buffer_usage){ .staging_index_buffer = true }, 64);
    sg_buffer src_vtx = create_copy_src_buffer((sg_buffer_usage){ .vertex_buffer = true }, 64);
    sg_buffer src_idx = create_copy_src_buffer((sg_buffer_usage){ .index_buffer = true }, 64);
    sg_buffer dst_vtx = create_copy_dst_buffer(64);
    sg_buffer dst_idx = sg_make_buffer(&(sg_buffer_desc){
        .size = 64,
        .usage = { .index_buffer = true, .copy_dst = true },
    });
    T(sg_query_buffer_state(src_stg) == SG_RESOURCESTATE_VALID);
    T(sg_query_buffer_state(src_stg_idx) == SG_RESOURCESTATE_VALID);
    T(sg_query_buffer_state(src_vtx) == SG_RESOURCESTATE_VALID);
    T(sg_query_buffer_state(src_idx) == SG_RESOURCESTATE_VALID);
    T(sg_query_buffer_state(dst_vtx) == SG_RESOURCESTATE_VALID);
    T(sg_query_buffer_state(dst_idx) == SG_RESOURCESTATE_VALID);
    const sg_buffer invalid_pairs[4][2] = {
        { src_stg, dst_idx },
        { src_vtx, dst_idx },
        { src_stg_idx, dst_vtx },
        { src_idx, dst_vtx },
    };

    // separate buffer types (WebGL2): index-to-index and non-index-to-non-index is fine...
    _sg.features.separate_buffer_types = true;
    reset_log_items();
    copy_buffer_16_bytes(src_stg_idx, dst_idx);
    copy_buffer_16_bytes(src_idx, dst_idx);
    copy_buffer_16_bytes(src_stg, dst_vtx);
    copy_buffer_16_bytes(src_vtx, dst_vtx);
    T(num_log_called == 0);
    // ...but mixing index and non-index buffers in either direction is not
    for (int i = 0; i < 4; i++) {
        reset_log_items();
        copy_buffer_16_bytes(invalid_pairs[i][0], invalid_pairs[i][1]);
        T(log_items[0] == SG_LOGITEM_VALIDATE_COPYBUFFERTOBUFFER_WEBGL2_INDEX_BUFFER);
        T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
        T(num_log_called == 2);
    }

    // without separate buffer types, mixing is fine
    _sg.features.separate_buffer_types = false;
    reset_log_items();
    for (int i = 0; i < 4; i++) {
        copy_buffer_16_bytes(invalid_pairs[i][0], invalid_pairs[i][1]);
    }
    T(num_log_called == 0);
    sg_shutdown();
}

UTEST(sokol_gfx, copy_buffer_to_image_src_overflow) {
    setup(&(sg_desc){0});
    sg_buffer full_ok = create_staging_buffer(1024);
    sg_buffer full_small = create_staging_buffer(1020);
    sg_buffer sub_ok = create_staging_buffer(144);
    sg_buffer sub_small = create_staging_buffer(140);
    sg_image dst = create_copy_dst_image(16, 16);   // 64 byte row pitch, 1024 byte slice pitch
    T(sg_query_buffer_state(full_ok) == SG_RESOURCESTATE_VALID);
    T(sg_query_buffer_state(full_small) == SG_RESOURCESTATE_VALID);
    T(sg_query_buffer_state(sub_ok) == SG_RESOURCESTATE_VALID);
    T(sg_query_buffer_state(sub_small) == SG_RESOURCESTATE_VALID);
    T(sg_query_image_state(dst) == SG_RESOURCESTATE_VALID);

    // whole image with default pitches requires exactly 1024 bytes
    sg_copy_buffer_to_image(&(sg_copy_buffer_to_image_desc){ .src.buffer = full_ok, .dst.image = dst });
    T(num_log_called == 0);
    sg_copy_buffer_to_image(&(sg_copy_buffer_to_image_desc){ .src.buffer = full_small, .dst.image = dst });
    T(log_items[0] == SG_LOGITEM_VALIDATE_COPYBUFFERTOIMAGE_SRC_OVERFLOW);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    reset_log_items();

    // 4x2 sub-region with a one-row source offset: only the bytes actually
    // read are required, e.g. no padding after the last row or slice:
    //  64 (offset) + 64 (first row incl. padding) + 16 (last row) = 144
    const sg_copy_buffer_to_image_desc sub_desc = {
        .src = { .offset = 64, .bytes_per_row = 64, .bytes_per_slice = 128 },
        .dst = { .image = dst, .x = 2, .y = 4 },
        .size = { .width = 4, .height = 2 },
    };
    sg_copy_buffer_to_image_desc desc = sub_desc;
    desc.src.buffer = sub_ok;
    sg_copy_buffer_to_image(&desc);
    T(num_log_called == 0);
    desc.src.buffer = sub_small;
    sg_copy_buffer_to_image(&desc);
    T(log_items[0] == SG_LOGITEM_VALIDATE_COPYBUFFERTOIMAGE_SRC_OVERFLOW);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    reset_log_items();
    // a bigger offset pushes the same copy over the end
    desc.src.buffer = sub_ok;
    desc.src.offset = 68;
    sg_copy_buffer_to_image(&desc);
    T(log_items[0] == SG_LOGITEM_VALIDATE_COPYBUFFERTOIMAGE_SRC_OVERFLOW);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_shutdown();
}

UTEST(sokol_gfx, copy_buffer_to_image_src_overflow_array) {
    setup(&(sg_desc){0});
    sg_buffer src_ok = create_staging_buffer(1104);
    sg_buffer src_small = create_staging_buffer(1100);
    sg_image dst = sg_make_image(&(sg_image_desc){
        .type = SG_IMAGETYPE_ARRAY,
        .width = 16,
        .height = 16,
        .num_slices = 3,
        .pixel_format = SG_PIXELFORMAT_RGBA8,
        .usage.copy_dst = true,
    });
    T(sg_query_buffer_state(src_ok) == SG_RESOURCESTATE_VALID);
    T(sg_query_buffer_state(src_small) == SG_RESOURCESTATE_VALID);
    T(sg_query_image_state(dst) == SG_RESOURCESTATE_VALID);

    // 4x2 region into slices 1 and 2 with default pitches (64 and 1024 bytes):
    //  1024 (first slice incl. padding) + 64 (first row of last slice) + 16 (last row) = 1104
    sg_copy_buffer_to_image(&(sg_copy_buffer_to_image_desc){
        .src.buffer = src_ok,
        .dst = { .image = dst, .slice = 1 },
        .size = { .width = 4, .height = 2, .num_slices = 2 },
    });
    T(num_log_called == 0);
    sg_copy_buffer_to_image(&(sg_copy_buffer_to_image_desc){
        .src.buffer = src_small,
        .dst = { .image = dst, .slice = 1 },
        .size = { .width = 4, .height = 2, .num_slices = 2 },
    });
    T(log_items[0] == SG_LOGITEM_VALIDATE_COPYBUFFERTOIMAGE_SRC_OVERFLOW);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_shutdown();
}

UTEST(sokol_gfx, copy_buffer_to_image_bytes_per_row_too_small) {
    setup(&(sg_desc){0});
    sg_buffer src = create_staging_buffer(1024);
    sg_image dst = create_copy_dst_image(16, 16);
    T(sg_query_buffer_state(src) == SG_RESOURCESTATE_VALID);
    T(sg_query_image_state(dst) == SG_RESOURCESTATE_VALID);

    // 16 pixel wide copy needs at least 64 bytes per row
    sg_copy_buffer_to_image(&(sg_copy_buffer_to_image_desc){
        .src = { .buffer = src, .bytes_per_row = 32, .bytes_per_slice = 32 * 16 },
        .dst.image = dst,
        .size = { .width = 16, .height = 16 },
    });
    T(log_items[0] == SG_LOGITEM_VALIDATE_COPYBUFFERTOIMAGE_BYTESPERROW_TOO_SMALL);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    reset_log_items();
    // ...but a 32 byte row pitch is enough for an 8 pixel wide copy
    sg_copy_buffer_to_image(&(sg_copy_buffer_to_image_desc){
        .src = { .buffer = src, .bytes_per_row = 32, .bytes_per_slice = 32 * 16 },
        .dst.image = dst,
        .size = { .width = 8, .height = 16 },
    });
    T(num_log_called == 0);
    sg_shutdown();
}

UTEST(sokol_gfx, copy_buffer_to_image_bytes_per_slice_too_small) {
    setup(&(sg_desc){0});
    sg_buffer src = create_staging_buffer(1024);
    sg_image dst = create_copy_dst_image(16, 16);
    T(sg_query_buffer_state(src) == SG_RESOURCESTATE_VALID);
    T(sg_query_image_state(dst) == SG_RESOURCESTATE_VALID);

    // 16 rows with 64 bytes per row need at least 1024 bytes per slice
    sg_copy_buffer_to_image(&(sg_copy_buffer_to_image_desc){
        .src = { .buffer = src, .bytes_per_row = 64, .bytes_per_slice = 64 * 8 },
        .dst.image = dst,
        .size = { .width = 16, .height = 16 },
    });
    T(log_items[0] == SG_LOGITEM_VALIDATE_COPYBUFFERTOIMAGE_BYTESPERSLICE_TOO_SMALL);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    reset_log_items();
    // ...but 512 bytes per slice are enough for an 8 row copy
    sg_copy_buffer_to_image(&(sg_copy_buffer_to_image_desc){
        .src = { .buffer = src, .bytes_per_row = 64, .bytes_per_slice = 64 * 8 },
        .dst.image = dst,
        .size = { .width = 16, .height = 8 },
    });
    T(num_log_called == 0);
    sg_shutdown();
}

UTEST(sokol_gfx, copy_buffer_to_image_compressed_sizes) {
    setup(&(sg_desc){0});
    // 16x16 BC1: 4x4 blocks of 8 bytes, 32 byte row pitch, 128 byte slice pitch
    sg_buffer src_ok = create_staging_buffer(48);
    sg_buffer src_small = create_staging_buffer(40);
    sg_image dst = sg_make_image(&(sg_image_desc){
        .width = 16,
        .height = 16,
        .pixel_format = SG_PIXELFORMAT_BC1_RGBA,
        .usage.copy_dst = true,
    });
    T(sg_query_buffer_state(src_ok) == SG_RESOURCESTATE_VALID);
    T(sg_query_buffer_state(src_small) == SG_RESOURCESTATE_VALID);
    T(sg_query_image_state(dst) == SG_RESOURCESTATE_VALID);

    // 8x8 pixel region is 2x2 blocks: 32 (first block-row incl. padding) + 16 (last block-row) = 48
    sg_copy_buffer_to_image_desc desc = {
        .src = { .buffer = src_ok, .bytes_per_row = 32, .bytes_per_slice = 128 },
        .dst = { .image = dst, .x = 4, .y = 4 },
        .size = { .width = 8, .height = 8 },
    };
    sg_copy_buffer_to_image(&desc);
    T(num_log_called == 0);
    desc.src.buffer = src_small;
    sg_copy_buffer_to_image(&desc);
    T(log_items[0] == SG_LOGITEM_VALIDATE_COPYBUFFERTOIMAGE_SRC_OVERFLOW);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    reset_log_items();

    // one block (8 bytes) per row is too small for a 2 block wide copy
    desc.src.buffer = src_ok;
    desc.src.bytes_per_row = 8;
    sg_copy_buffer_to_image(&desc);
    T(log_items[0] == SG_LOGITEM_VALIDATE_COPYBUFFERTOIMAGE_BYTESPERROW_TOO_SMALL);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    reset_log_items();

    // a slice pitch of one block-row is too small for a 2 block-row copy
    desc.src.bytes_per_row = 32;
    desc.src.bytes_per_slice = 32;
    sg_copy_buffer_to_image(&desc);
    T(log_items[0] == SG_LOGITEM_VALIDATE_COPYBUFFERTOIMAGE_BYTESPERSLICE_TOO_SMALL);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    reset_log_items();

    // copy size must be a multiple of the block dimensions
    desc.src.bytes_per_slice = 128;
    desc.size.width = 6;
    sg_copy_buffer_to_image(&desc);
    T(log_items[0] == SG_LOGITEM_VALIDATE_COPYBUFFERTOIMAGE_DST_WIDTH_MULTIPLE);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    reset_log_items();
    desc.size.width = 8;
    desc.size.height = 6;
    sg_copy_buffer_to_image(&desc);
    T(log_items[0] == SG_LOGITEM_VALIDATE_COPYBUFFERTOIMAGE_DST_HEIGHT_MULTIPLE);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    reset_log_items();

    // source offset must be a multiple of the block size (single block copy)
    desc.size.width = 4;
    desc.size.height = 4;
    desc.src.offset = 4;
    sg_copy_buffer_to_image(&desc);
    T(log_items[0] == SG_LOGITEM_VALIDATE_COPYBUFFERTOIMAGE_SRC_OFFSET_ALIGNMENT);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    reset_log_items();
    desc.src.offset = 8;
    sg_copy_buffer_to_image(&desc);
    T(num_log_called == 0);
    sg_shutdown();
}

UTEST(sokol_gfx, copy_buffer_to_image_compressed_small_mips) {
    setup(&(sg_desc){0});
    // 24x24 BC1 with miplevels 24, 12, 6, 3, 1
    sg_buffer src = create_staging_buffer(1024);
    sg_image dst = sg_make_image(&(sg_image_desc){
        .width = 24,
        .height = 24,
        .num_mipmaps = 5,
        .pixel_format = SG_PIXELFORMAT_BC1_RGBA,
        .usage.copy_dst = true,
    });
    T(sg_query_buffer_state(src) == SG_RESOURCESTATE_VALID);
    T(sg_query_image_state(dst) == SG_RESOURCESTATE_VALID);

    // default-sized copies into miplevels smaller than one block are allowed
    sg_copy_buffer_to_image(&(sg_copy_buffer_to_image_desc){ .src.buffer = src, .dst = { .image = dst, .mip_level = 3 } });
    sg_copy_buffer_to_image(&(sg_copy_buffer_to_image_desc){ .src.buffer = src, .dst = { .image = dst, .mip_level = 4 } });
    T(num_log_called == 0);

    // a non-block-multiple size is allowed when the copy reaches the miplevel edge (6x6 miplevel)
    sg_copy_buffer_to_image_desc desc = {
        .src.buffer = src,
        .dst = { .image = dst, .mip_level = 2, .x = 4, .y = 4 },
        .size = { .width = 2, .height = 2 },
    };
    sg_copy_buffer_to_image(&desc);
    T(num_log_called == 0);
    desc.dst.x = 0;
    desc.dst.y = 0;
    desc.size = (sg_image_extent){ .width = 6, .height = 6 };
    sg_copy_buffer_to_image(&desc);
    T(num_log_called == 0);

    // ...but not when the copy ends inside the miplevel
    desc.size = (sg_image_extent){ .width = 2, .height = 6 };
    sg_copy_buffer_to_image(&desc);
    T(log_items[0] == SG_LOGITEM_VALIDATE_COPYBUFFERTOIMAGE_DST_WIDTH_MULTIPLE);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    reset_log_items();
    desc.size = (sg_image_extent){ .width = 6, .height = 2 };
    sg_copy_buffer_to_image(&desc);
    T(log_items[0] == SG_LOGITEM_VALIDATE_COPYBUFFERTOIMAGE_DST_HEIGHT_MULTIPLE);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    reset_log_items();

    // the same rules in the 3x3 miplevel
    desc.dst.mip_level = 3;
    desc.size = (sg_image_extent){ .width = 3, .height = 3 };
    sg_copy_buffer_to_image(&desc);
    T(num_log_called == 0);
    desc.size = (sg_image_extent){ .width = 2, .height = 2 };
    sg_copy_buffer_to_image(&desc);
    T(log_items[0] == SG_LOGITEM_VALIDATE_COPYBUFFERTOIMAGE_DST_WIDTH_MULTIPLE);
    T(log_items[1] == SG_LOGITEM_VALIDATE_COPYBUFFERTOIMAGE_DST_HEIGHT_MULTIPLE);
    T(log_items[2] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 3);
    sg_shutdown();
}

UTEST(sokol_gfx, copy_buffer_to_image_compressed_dst_alignment) {
    setup(&(sg_desc){0});
    sg_buffer src = create_staging_buffer(1024);
    sg_image dst = sg_make_image(&(sg_image_desc){
        .width = 16,
        .height = 16,
        .pixel_format = SG_PIXELFORMAT_BC1_RGBA,
        .usage.copy_dst = true,
    });
    T(sg_query_buffer_state(src) == SG_RESOURCESTATE_VALID);
    T(sg_query_image_state(dst) == SG_RESOURCESTATE_VALID);

    // block-aligned destination offsets are fine
    sg_copy_buffer_to_image_desc desc = {
        .src.buffer = src,
        .dst = { .image = dst, .x = 4, .y = 8 },
        .size = { .width = 4, .height = 4 },
    };
    sg_copy_buffer_to_image(&desc);
    T(num_log_called == 0);

    // unaligned destination offsets are rejected, even when the copy reaches the miplevel edge
    desc.dst.x = 2;
    sg_copy_buffer_to_image(&desc);
    T(log_items[0] == SG_LOGITEM_VALIDATE_COPYBUFFERTOIMAGE_DST_X_ALIGNMENT);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    reset_log_items();
    desc.dst.x = 4;
    desc.dst.y = 6;
    desc.size.height = 10;
    sg_copy_buffer_to_image(&desc);
    T(log_items[0] == SG_LOGITEM_VALIDATE_COPYBUFFERTOIMAGE_DST_Y_ALIGNMENT);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_shutdown();
}

UTEST(sokol_gfx, copy_buffer_to_image_uncompressed_unaligned_ok) {
    setup(&(sg_desc){0});
    // the block alignment rules don't apply to uncompressed formats
    sg_buffer src = create_staging_buffer(1024);
    sg_image dst = create_copy_dst_image(16, 16);
    T(sg_query_buffer_state(src) == SG_RESOURCESTATE_VALID);
    T(sg_query_image_state(dst) == SG_RESOURCESTATE_VALID);
    sg_copy_buffer_to_image(&(sg_copy_buffer_to_image_desc){
        .src.buffer = src,
        .dst = { .image = dst, .x = 3, .y = 5 },
        .size = { .width = 7, .height = 9 },
    });
    T(num_log_called == 0);
    sg_shutdown();
}

UTEST(sokol_gfx, copy_buffer_to_image_dst_range_with_default_size) {
    setup(&(sg_desc){0});
    sg_buffer src = create_staging_buffer(1024);
    sg_image dst = create_copy_dst_image(16, 16);
    T(sg_query_buffer_state(src) == SG_RESOURCESTATE_VALID);
    T(sg_query_image_state(dst) == SG_RESOURCESTATE_VALID);

    // a destination offset at the edge of the miplevel defaults the copy size to zero,
    // this must only trigger the size and range checks (and not any of the source size checks)
    sg_copy_buffer_to_image(&(sg_copy_buffer_to_image_desc){ .src.buffer = src, .dst = { .image = dst, .x = 16 } });
    T(log_items[0] == SG_LOGITEM_VALIDATE_COPYBUFFERTOIMAGE_DST_WIDTH);
    T(log_items[1] == SG_LOGITEM_VALIDATE_COPYBUFFERTOIMAGE_DST_X_RANGE);
    T(log_items[2] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 3);
    reset_log_items();
    sg_copy_buffer_to_image(&(sg_copy_buffer_to_image_desc){ .src.buffer = src, .dst = { .image = dst, .y = 16 } });
    T(log_items[0] == SG_LOGITEM_VALIDATE_COPYBUFFERTOIMAGE_DST_HEIGHT);
    T(log_items[1] == SG_LOGITEM_VALIDATE_COPYBUFFERTOIMAGE_DST_Y_RANGE);
    T(log_items[2] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 3);
    reset_log_items();
    sg_copy_buffer_to_image(&(sg_copy_buffer_to_image_desc){ .src.buffer = src, .dst = { .image = dst, .slice = 1 } });
    T(log_items[0] == SG_LOGITEM_VALIDATE_COPYBUFFERTOIMAGE_DST_NUMSLICES);
    T(log_items[1] == SG_LOGITEM_VALIDATE_COPYBUFFERTOIMAGE_DST_SLICE_RANGE);
    T(log_items[2] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 3);
    reset_log_items();

    // a destination offset beyond the edge defaults to a negative copy size (must not assert)
    sg_copy_buffer_to_image(&(sg_copy_buffer_to_image_desc){ .src.buffer = src, .dst = { .image = dst, .x = 20 } });
    T(log_items[0] == SG_LOGITEM_VALIDATE_COPYBUFFERTOIMAGE_DST_WIDTH);
    T(log_items[1] == SG_LOGITEM_VALIDATE_COPYBUFFERTOIMAGE_DST_X_RANGE);
    T(log_items[2] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 3);
    reset_log_items();
    sg_copy_buffer_to_image(&(sg_copy_buffer_to_image_desc){ .src.buffer = src, .dst = { .image = dst, .y = 20 } });
    T(log_items[0] == SG_LOGITEM_VALIDATE_COPYBUFFERTOIMAGE_DST_HEIGHT);
    T(log_items[1] == SG_LOGITEM_VALIDATE_COPYBUFFERTOIMAGE_DST_Y_RANGE);
    T(log_items[2] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 3);
    reset_log_items();
    sg_copy_buffer_to_image(&(sg_copy_buffer_to_image_desc){ .src.buffer = src, .dst = { .image = dst, .slice = 2 } });
    T(log_items[0] == SG_LOGITEM_VALIDATE_COPYBUFFERTOIMAGE_DST_NUMSLICES);
    T(log_items[1] == SG_LOGITEM_VALIDATE_COPYBUFFERTOIMAGE_DST_SLICE_RANGE);
    T(log_items[2] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 3);
    reset_log_items();

    // the default copy size covers the rest of the miplevel and the source is sized for that
    sg_copy_buffer_to_image(&(sg_copy_buffer_to_image_desc){ .src.buffer = src, .dst = { .image = dst, .x = 15, .y = 15 } });
    T(num_log_called == 0);
    sg_shutdown();
}

UTEST(sokol_gfx, copy_buffer_to_image_stats) {
    setup(&(sg_desc){0});
    sg_buffer src = create_staging_buffer(1024);
    sg_buffer src_small = create_staging_buffer(1020);
    sg_image dst = create_copy_dst_image(16, 16);
    T(sg_query_buffer_state(src) == SG_RESOURCESTATE_VALID);
    T(sg_query_buffer_state(src_small) == SG_RESOURCESTATE_VALID);
    T(sg_query_image_state(dst) == SG_RESOURCESTATE_VALID);
    sg_enable_stats();

    // whole image with default pitches
    sg_copy_buffer_to_image(&(sg_copy_buffer_to_image_desc){ .src.buffer = src, .dst.image = dst });
    T(num_log_called == 0);
    sg_stats stats = sg_query_stats();
    T(stats.cur_frame.num_copy_buffer_to_image == 1);
    T(stats.cur_frame.size_copy_buffer_to_image == 1024);

    // 4x2 sub-region only counts the bytes actually read: 64 (first row incl. padding) + 16 (last row)
    sg_copy_buffer_to_image(&(sg_copy_buffer_to_image_desc){
        .src = { .buffer = src, .bytes_per_row = 64, .bytes_per_slice = 128 },
        .dst = { .image = dst, .x = 2, .y = 4 },
        .size = { .width = 4, .height = 2 },
    });
    T(num_log_called == 0);
    stats = sg_query_stats();
    T(stats.cur_frame.num_copy_buffer_to_image == 2);
    T(stats.cur_frame.size_copy_buffer_to_image == 1104);

    // a copy rejected by validation is counted, but doesn't add to the copied size
    sg_copy_buffer_to_image(&(sg_copy_buffer_to_image_desc){ .src.buffer = src_small, .dst.image = dst });
    T(log_items[0] == SG_LOGITEM_VALIDATE_COPYBUFFERTOIMAGE_SRC_OVERFLOW);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    stats = sg_query_stats();
    T(stats.cur_frame.num_copy_buffer_to_image == 3);
    T(stats.cur_frame.size_copy_buffer_to_image == 1104);
    sg_shutdown();
}

// copy resources must be in VALID state, this is checked outside the validation layer,
// and before the copy desc defaults are resolved (which require a valid image pixel format)
static void test_copy_buffer_to_image_resource_state(int* utest_result) {
    sg_buffer src = create_staging_buffer(1024);
    sg_image dst = create_copy_dst_image(16, 16);
    sg_buffer alloc_buf = sg_alloc_buffer();
    sg_buffer failed_buf = sg_alloc_buffer();
    sg_fail_buffer(failed_buf);
    sg_image alloc_img = sg_alloc_image();
    sg_image failed_img = sg_alloc_image();
    sg_fail_image(failed_img);
    T(sg_query_buffer_state(src) == SG_RESOURCESTATE_VALID);
    T(sg_query_image_state(dst) == SG_RESOURCESTATE_VALID);
    T(sg_query_buffer_state(alloc_buf) == SG_RESOURCESTATE_ALLOC);
    T(sg_query_buffer_state(failed_buf) == SG_RESOURCESTATE_FAILED);
    T(sg_query_image_state(alloc_img) == SG_RESOURCESTATE_ALLOC);
    T(sg_query_image_state(failed_img) == SG_RESOURCESTATE_FAILED);
    reset_log_items();

    sg_copy_buffer_to_image(&(sg_copy_buffer_to_image_desc){ .src.buffer = alloc_buf, .dst.image = dst });
    T(log_items[0] == SG_LOGITEM_COPY_BUFFER_TO_IMAGE_SRC_VALID);
    T(num_log_called == 1);
    reset_log_items();
    sg_copy_buffer_to_image(&(sg_copy_buffer_to_image_desc){ .src.buffer = failed_buf, .dst.image = dst });
    T(log_items[0] == SG_LOGITEM_COPY_BUFFER_TO_IMAGE_SRC_VALID);
    T(num_log_called == 1);
    reset_log_items();
    sg_copy_buffer_to_image(&(sg_copy_buffer_to_image_desc){ .src.buffer = src, .dst.image = alloc_img });
    T(log_items[0] == SG_LOGITEM_COPY_BUFFER_TO_IMAGE_DST_VALID);
    T(num_log_called == 1);
    reset_log_items();
    sg_copy_buffer_to_image(&(sg_copy_buffer_to_image_desc){ .src.buffer = src, .dst.image = failed_img });
    T(log_items[0] == SG_LOGITEM_COPY_BUFFER_TO_IMAGE_DST_VALID);
    T(num_log_called == 1);
    reset_log_items();
    // only the first error is reported
    sg_copy_buffer_to_image(&(sg_copy_buffer_to_image_desc){ .src.buffer = alloc_buf, .dst.image = failed_img });
    T(log_items[0] == SG_LOGITEM_COPY_BUFFER_TO_IMAGE_SRC_VALID);
    T(num_log_called == 1);
    reset_log_items();
    // a rejected copy is counted, but doesn't add to the copied size
    sg_enable_stats();
    const sg_frame_stats stats_before = sg_query_stats().cur_frame;
    sg_copy_buffer_to_image(&(sg_copy_buffer_to_image_desc){ .src.buffer = src, .dst.image = failed_img });
    T(num_log_called == 1);
    const sg_frame_stats stats_after = sg_query_stats().cur_frame;
    T(stats_after.num_copy_buffer_to_image == (stats_before.num_copy_buffer_to_image + 1));
    T(stats_after.size_copy_buffer_to_image == stats_before.size_copy_buffer_to_image);
}

UTEST(sokol_gfx, copy_buffer_to_image_resource_state) {
    setup(&(sg_desc){0});
    test_copy_buffer_to_image_resource_state(utest_result);
    sg_shutdown();
}

// ...and the same must happen with validation disabled
UTEST(sokol_gfx, copy_buffer_to_image_resource_state_no_validation) {
    setup(&(sg_desc){ .disable_validation = true });
    test_copy_buffer_to_image_resource_state(utest_result);
    sg_shutdown();
}

// destroyed resources are reported as errors outside the validation layer
UTEST(sokol_gfx, copy_buffer_to_image_resource_alive) {
    setup(&(sg_desc){0});
    sg_buffer src = create_staging_buffer(1024);
    sg_image dst = create_copy_dst_image(16, 16);
    sg_buffer dead_buf = create_staging_buffer(1024);
    sg_image dead_img = create_copy_dst_image(16, 16);
    sg_destroy_buffer(dead_buf);
    sg_destroy_image(dead_img);
    T(sg_query_buffer_state(src) == SG_RESOURCESTATE_VALID);
    T(sg_query_image_state(dst) == SG_RESOURCESTATE_VALID);
    T(sg_query_buffer_state(dead_buf) == SG_RESOURCESTATE_INVALID);
    T(sg_query_image_state(dead_img) == SG_RESOURCESTATE_INVALID);
    reset_log_items();
    sg_copy_buffer_to_image(&(sg_copy_buffer_to_image_desc){ .src.buffer = dead_buf, .dst.image = dst });
    T(log_items[0] == SG_LOGITEM_COPY_BUFFER_TO_IMAGE_SRC_ALIVE);
    T(num_log_called == 1);
    reset_log_items();
    sg_copy_buffer_to_image(&(sg_copy_buffer_to_image_desc){ .src.buffer = src, .dst.image = dead_img });
    T(log_items[0] == SG_LOGITEM_COPY_BUFFER_TO_IMAGE_DST_ALIVE);
    T(num_log_called == 1);
    sg_shutdown();
}

UTEST(sokol_gfx, copy_buffer_to_image_negative_bytes_per_row) {
    setup(&(sg_desc){0});
    sg_buffer src = create_staging_buffer(1024);
    sg_image dst = create_copy_dst_image(16, 16);
    T(sg_query_buffer_state(src) == SG_RESOURCESTATE_VALID);
    T(sg_query_image_state(dst) == SG_RESOURCESTATE_VALID);
    // must be rejected by validation, and not assert in the bytes-per-slice multiple check
    sg_copy_buffer_to_image(&(sg_copy_buffer_to_image_desc){
        .src = { .buffer = src, .bytes_per_row = -64, .bytes_per_slice = 1024 },
        .dst.image = dst,
    });
    // NOTE: SRC_OVERFLOW is skipped for invalid pitches
    T(log_items[0] == SG_LOGITEM_VALIDATE_COPYBUFFERTOIMAGE_BYTESPERROW_MULTIPLE_BLOCKSIZE);
    T(log_items[1] == SG_LOGITEM_VALIDATE_COPYBUFFERTOIMAGE_BYTESPERSLICE);
    T(log_items[2] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 3);
    sg_shutdown();
}

// copy resources must be in VALID state, this is checked outside the validation layer
static void test_copy_buffer_to_buffer_resource_state(int* utest_result) {
    sg_buffer src = create_staging_buffer(64);
    sg_buffer dst = create_copy_dst_buffer(64);
    sg_buffer alloc_buf = sg_alloc_buffer();
    sg_buffer failed_buf = sg_alloc_buffer();
    sg_fail_buffer(failed_buf);
    T(sg_query_buffer_state(src) == SG_RESOURCESTATE_VALID);
    T(sg_query_buffer_state(dst) == SG_RESOURCESTATE_VALID);
    T(sg_query_buffer_state(alloc_buf) == SG_RESOURCESTATE_ALLOC);
    T(sg_query_buffer_state(failed_buf) == SG_RESOURCESTATE_FAILED);
    reset_log_items();

    sg_copy_buffer_to_buffer(&(sg_copy_buffer_to_buffer_desc){ .src.buffer = alloc_buf, .dst.buffer = dst, .size = 32 });
    T(log_items[0] == SG_LOGITEM_COPY_BUFFER_TO_BUFFER_SRC_VALID);
    T(num_log_called == 1);
    reset_log_items();
    sg_copy_buffer_to_buffer(&(sg_copy_buffer_to_buffer_desc){ .src.buffer = failed_buf, .dst.buffer = dst, .size = 32 });
    T(log_items[0] == SG_LOGITEM_COPY_BUFFER_TO_BUFFER_SRC_VALID);
    T(num_log_called == 1);
    reset_log_items();
    sg_copy_buffer_to_buffer(&(sg_copy_buffer_to_buffer_desc){ .src.buffer = src, .dst.buffer = alloc_buf, .size = 32 });
    T(log_items[0] == SG_LOGITEM_COPY_BUFFER_TO_BUFFER_DST_VALID);
    T(num_log_called == 1);
    reset_log_items();
    sg_copy_buffer_to_buffer(&(sg_copy_buffer_to_buffer_desc){ .src.buffer = src, .dst.buffer = failed_buf, .size = 32 });
    T(log_items[0] == SG_LOGITEM_COPY_BUFFER_TO_BUFFER_DST_VALID);
    T(num_log_called == 1);
    reset_log_items();
    // only the first error is reported
    sg_copy_buffer_to_buffer(&(sg_copy_buffer_to_buffer_desc){ .src.buffer = alloc_buf, .dst.buffer = failed_buf, .size = 32 });
    T(log_items[0] == SG_LOGITEM_COPY_BUFFER_TO_BUFFER_SRC_VALID);
    T(num_log_called == 1);
    reset_log_items();
    // a rejected copy is counted, but doesn't add to the copied size
    sg_enable_stats();
    const sg_frame_stats stats_before = sg_query_stats().cur_frame;
    sg_copy_buffer_to_buffer(&(sg_copy_buffer_to_buffer_desc){ .src.buffer = src, .dst.buffer = failed_buf, .size = 32 });
    T(num_log_called == 1);
    const sg_frame_stats stats_after = sg_query_stats().cur_frame;
    T(stats_after.num_copy_buffer_to_buffer == (stats_before.num_copy_buffer_to_buffer + 1));
    T(stats_after.size_copy_buffer_to_buffer == stats_before.size_copy_buffer_to_buffer);
}

UTEST(sokol_gfx, copy_buffer_to_buffer_resource_state) {
    setup(&(sg_desc){0});
    test_copy_buffer_to_buffer_resource_state(utest_result);
    sg_shutdown();
}

// ...and the same must happen with validation disabled
UTEST(sokol_gfx, copy_buffer_to_buffer_resource_state_no_validation) {
    setup(&(sg_desc){ .disable_validation = true });
    test_copy_buffer_to_buffer_resource_state(utest_result);
    sg_shutdown();
}

// destroyed resources are reported as errors outside the validation layer
UTEST(sokol_gfx, copy_buffer_to_buffer_resource_alive) {
    setup(&(sg_desc){0});
    sg_buffer src = create_staging_buffer(64);
    sg_buffer dst = create_copy_dst_buffer(64);
    sg_buffer dead_buf = create_staging_buffer(64);
    sg_destroy_buffer(dead_buf);
    T(sg_query_buffer_state(src) == SG_RESOURCESTATE_VALID);
    T(sg_query_buffer_state(dst) == SG_RESOURCESTATE_VALID);
    T(sg_query_buffer_state(dead_buf) == SG_RESOURCESTATE_INVALID);
    reset_log_items();
    sg_copy_buffer_to_buffer(&(sg_copy_buffer_to_buffer_desc){ .src.buffer = dead_buf, .dst.buffer = dst, .size = 32 });
    T(log_items[0] == SG_LOGITEM_COPY_BUFFER_TO_BUFFER_SRC_ALIVE);
    T(num_log_called == 1);
    reset_log_items();
    sg_copy_buffer_to_buffer(&(sg_copy_buffer_to_buffer_desc){ .src.buffer = src, .dst.buffer = dead_buf, .size = 32 });
    T(log_items[0] == SG_LOGITEM_COPY_BUFFER_TO_BUFFER_DST_ALIVE);
    T(num_log_called == 1);
    sg_shutdown();
}

UTEST(sokol_gfx, copy_buffer_to_buffer_stats) {
    setup(&(sg_desc){0});
    sg_buffer src = create_staging_buffer(64);
    sg_buffer dst = create_copy_dst_buffer(64);
    T(sg_query_buffer_state(src) == SG_RESOURCESTATE_VALID);
    T(sg_query_buffer_state(dst) == SG_RESOURCESTATE_VALID);
    sg_enable_stats();
    sg_copy_buffer_to_buffer(&(sg_copy_buffer_to_buffer_desc){ .src.buffer = src, .dst.buffer = dst, .size = 32 });
    T(num_log_called == 0);
    sg_stats stats = sg_query_stats();
    T(stats.cur_frame.num_copy_buffer_to_buffer == 1);
    T(stats.cur_frame.size_copy_buffer_to_buffer == 32);
    // a copy rejected by validation is counted, but doesn't add to the copied size
    sg_copy_buffer_to_buffer(&(sg_copy_buffer_to_buffer_desc){ .src = { .buffer = src, .offset = 48 }, .dst.buffer = dst, .size = 32 });
    T(log_items[0] == SG_LOGITEM_VALIDATE_COPYBUFFERTOBUFFER_SRC_OVERFLOW);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    stats = sg_query_stats();
    T(stats.cur_frame.num_copy_buffer_to_buffer == 2);
    T(stats.cur_frame.size_copy_buffer_to_buffer == 32);
    sg_shutdown();
}

// copy-image-to-image tests

// images with copy_src and copy_dst usage, copy_dst removes the need for initial data
static sg_image create_copy_image(sg_image_desc desc) {
    desc.usage.copy_src = true;
    desc.usage.copy_dst = true;
    if (desc.pixel_format == _SG_PIXELFORMAT_DEFAULT) {
        desc.pixel_format = SG_PIXELFORMAT_RGBA8;
    }
    return sg_make_image(&desc);
}

static sg_image create_copy_image_2d(int width, int height) {
    return create_copy_image((sg_image_desc){ .width = width, .height = height });
}

// override backend feature after resource creation (dummy backend: false)
static void set_copy_image_to_image_relaxed_pixel_format(bool relaxed) {
    _sg.features.copy_image_to_image_relaxed_pixel_format = relaxed;
}

// expect exactly the given validation errors, followed by VALIDATION_FAILED
#define T_COPYIMG_ERRORS(...) { \
    const sg_log_item expected[] = { __VA_ARGS__ }; \
    const int num_expected = (int)(sizeof(expected) / sizeof(expected[0])); \
    T(num_log_called == (num_expected + 1)); \
    for (int log_idx = 0; log_idx < num_expected; log_idx++) { \
        T(log_items[log_idx] == expected[log_idx]); \
    } \
    T(log_items[num_expected] == SG_LOGITEM_VALIDATION_FAILED); \
}

UTEST(sokol_gfx, copy_image_to_image_ok) {
    setup(&(sg_desc){0});
    sg_image src = create_copy_image_2d(16, 16);
    sg_image dst = create_copy_image_2d(16, 16);
    T(sg_query_image_state(src) == SG_RESOURCESTATE_VALID);
    T(sg_query_image_state(dst) == SG_RESOURCESTATE_VALID);
    reset_log_items();
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){
        .src = { .image = src, .x = 4, .y = 4 },
        .dst = { .image = dst, .x = 8, .y = 0 },
        .size = { .width = 8, .height = 8, .num_slices = 1 },
    });
    T(num_log_called == 0);
    T(_sg_lookup_image(src.id)->cmn.validate.copy_src_frame_index == _sg.frame_index);
    sg_shutdown();
}

// a copy-only src image (no copy_dst) must also work
UTEST(sokol_gfx, copy_image_to_image_src_attachment_ok) {
    setup(&(sg_desc){0});
    sg_image src = sg_make_image(&(sg_image_desc){
        .usage = { .color_attachment = true, .copy_src = true },
        .width = 16,
        .height = 16,
        .pixel_format = SG_PIXELFORMAT_RGBA8,
    });
    sg_image dst = create_copy_dst_image(16, 16);
    T(sg_query_image_state(src) == SG_RESOURCESTATE_VALID);
    T(sg_query_image_state(dst) == SG_RESOURCESTATE_VALID);
    reset_log_items();
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){ .src.image = src, .dst.image = dst });
    T(num_log_called == 0);
    sg_shutdown();
}

// missing size items default to the rest of the src mip level (checked via the copied size in stats)
UTEST(sokol_gfx, copy_image_to_image_default_size) {
    setup(&(sg_desc){0});
    sg_image src_2d = create_copy_image((sg_image_desc){ .width = 16, .height = 16, .num_mipmaps = 4 });
    sg_image dst_2d = create_copy_image_2d(32, 32);
    sg_image src_arr = create_copy_image((sg_image_desc){ .type = SG_IMAGETYPE_ARRAY, .width = 16, .height = 16, .num_slices = 4 });
    sg_image dst_arr = create_copy_image((sg_image_desc){ .type = SG_IMAGETYPE_ARRAY, .width = 16, .height = 16, .num_slices = 4 });
    sg_image src_3d = create_copy_image((sg_image_desc){ .type = SG_IMAGETYPE_3D, .width = 8, .height = 8, .num_slices = 8, .num_mipmaps = 2 });
    sg_image dst_3d = create_copy_image((sg_image_desc){ .type = SG_IMAGETYPE_3D, .width = 8, .height = 8, .num_slices = 8 });
    T(sg_query_image_state(src_2d) == SG_RESOURCESTATE_VALID);
    T(sg_query_image_state(dst_2d) == SG_RESOURCESTATE_VALID);
    T(sg_query_image_state(src_arr) == SG_RESOURCESTATE_VALID);
    T(sg_query_image_state(dst_arr) == SG_RESOURCESTATE_VALID);
    T(sg_query_image_state(src_3d) == SG_RESOURCESTATE_VALID);
    T(sg_query_image_state(dst_3d) == SG_RESOURCESTATE_VALID);
    reset_log_items();
    sg_enable_stats();
    uint32_t expected_size = 0;

    // whole mip 0: 16*16*4
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){ .src.image = src_2d, .dst.image = dst_2d });
    expected_size += 16 * 16 * 4;
    T(num_log_called == 0);
    T(sg_query_stats().cur_frame.size_copy_buffer_to_image == 0);
    T(sg_query_stats().cur_frame.size_copy_image_to_image == expected_size);

    // rest of mip 0 from src offset: 12*8*4
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){ .src = { .image = src_2d, .x = 4, .y = 8 }, .dst.image = dst_2d });
    expected_size += 12 * 8 * 4;
    T(num_log_called == 0);
    T(sg_query_stats().cur_frame.size_copy_image_to_image == expected_size);

    // whole mip 2: 4*4*4
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){ .src = { .image = src_2d, .mip_level = 2 }, .dst.image = dst_2d });
    expected_size += 4 * 4 * 4;
    T(num_log_called == 0);
    T(sg_query_stats().cur_frame.size_copy_image_to_image == expected_size);

    // array slices 1..3: 16*16*4*3
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){ .src = { .image = src_arr, .slice = 1 }, .dst.image = dst_arr });
    expected_size += 16 * 16 * 4 * 3;
    T(num_log_called == 0);
    T(sg_query_stats().cur_frame.size_copy_image_to_image == expected_size);

    // 3D mip 1, depth shrinks per mip: 4*4*4*4
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){ .src = { .image = src_3d, .mip_level = 1 }, .dst.image = dst_3d });
    expected_size += 4 * 4 * 4 * 4;
    T(num_log_called == 0);
    T(sg_query_stats().cur_frame.size_copy_image_to_image == expected_size);
    T(sg_query_stats().cur_frame.num_copy_image_to_image == 5);
    sg_shutdown();
}

UTEST(sokol_gfx, copy_image_to_image_validate_same_image) {
    setup(&(sg_desc){0});
    sg_image img = create_copy_image_2d(16, 16);
    reset_log_items();
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){
        .src = { .image = img, .x = 0 },
        .dst = { .image = img, .x = 8 },
        .size = { .width = 8, .height = 8, .num_slices = 1 },
    });
    T_COPYIMG_ERRORS(SG_LOGITEM_VALIDATE_COPYIMAGETOIMAGE_SRC_VS_DST_IMAGE);
    sg_shutdown();
}

UTEST(sokol_gfx, copy_image_to_image_validate_usage) {
    setup(&(sg_desc){0});
    // src without copy_src, dst without copy_dst
    sg_image src = create_copy_dst_image(16, 16);
    sg_image dst = sg_make_image(&(sg_image_desc){
        .usage = { .color_attachment = true, .copy_src = true },
        .width = 16,
        .height = 16,
        .pixel_format = SG_PIXELFORMAT_RGBA8,
    });
    T(sg_query_image_state(src) == SG_RESOURCESTATE_VALID);
    T(sg_query_image_state(dst) == SG_RESOURCESTATE_VALID);
    reset_log_items();
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){ .src.image = src, .dst.image = dst });
    T_COPYIMG_ERRORS(
        SG_LOGITEM_VALIDATE_COPYIMAGETOIMAGE_COPY_SRC,
        SG_LOGITEM_VALIDATE_COPYIMAGETOIMAGE_COPY_DST);
    sg_shutdown();
}

UTEST(sokol_gfx, copy_image_to_image_validate_inside_pass) {
    setup(&(sg_desc){0});
    sg_image src = create_copy_image_2d(16, 16);
    sg_image dst = create_copy_image_2d(16, 16);
    reset_log_items();
    sg_begin_pass(&(sg_pass){
        .swapchain = { .width = 64, .height = 64, .sample_count = 1, .color_format = SG_PIXELFORMAT_RGBA8 },
    });
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){ .src.image = src, .dst.image = dst });
    T_COPYIMG_ERRORS(SG_LOGITEM_VALIDATE_COPYIMAGETOIMAGE_INSIDE_PASS);
    sg_end_pass();
    sg_commit();
    // ...and ok outside a pass
    reset_log_items();
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){ .src.image = src, .dst.image = dst });
    T(num_log_called == 0);
    sg_shutdown();
}

UTEST(sokol_gfx, copy_image_to_image_validate_3d_vs_other) {
    setup(&(sg_desc){0});
    sg_image img_2d = create_copy_image_2d(8, 8);
    sg_image img_arr = create_copy_image((sg_image_desc){ .type = SG_IMAGETYPE_ARRAY, .width = 8, .height = 8, .num_slices = 4 });
    sg_image img_3d = create_copy_image((sg_image_desc){ .type = SG_IMAGETYPE_3D, .width = 8, .height = 8, .num_slices = 4 });
    T(sg_query_image_state(img_2d) == SG_RESOURCESTATE_VALID);
    T(sg_query_image_state(img_arr) == SG_RESOURCESTATE_VALID);
    T(sg_query_image_state(img_3d) == SG_RESOURCESTATE_VALID);
    const sg_image others[2] = { img_2d, img_arr };
    for (int i = 0; i < 2; i++) {
        reset_log_items();
        sg_copy_image_to_image(&(sg_copy_image_to_image_desc){
            .src.image = img_3d,
            .dst.image = others[i],
            .size.num_slices = 1,
        });
        T_COPYIMG_ERRORS(SG_LOGITEM_VALIDATE_COPYIMAGETOIMAGE_3D_VS_OTHER);
        reset_log_items();
        sg_copy_image_to_image(&(sg_copy_image_to_image_desc){
            .src.image = others[i],
            .dst.image = img_3d,
            .size.num_slices = 1,
        });
        T_COPYIMG_ERRORS(SG_LOGITEM_VALIDATE_COPYIMAGETOIMAGE_3D_VS_OTHER);
    }
    sg_shutdown();
}

// copies between 2D, array and cube images are allowed
UTEST(sokol_gfx, copy_image_to_image_2d_array_cube_ok) {
    setup(&(sg_desc){0});
    sg_image img_2d = create_copy_image_2d(8, 8);
    sg_image img_arr = create_copy_image((sg_image_desc){ .type = SG_IMAGETYPE_ARRAY, .width = 8, .height = 8, .num_slices = 4 });
    sg_image img_cube = create_copy_image((sg_image_desc){ .type = SG_IMAGETYPE_CUBE, .width = 8, .height = 8, .num_slices = 6 });
    T(sg_query_image_state(img_2d) == SG_RESOURCESTATE_VALID);
    T(sg_query_image_state(img_arr) == SG_RESOURCESTATE_VALID);
    T(sg_query_image_state(img_cube) == SG_RESOURCESTATE_VALID);
    reset_log_items();
    // array slices 1..3 => cube faces 2..4
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){
        .src = { .image = img_arr, .slice = 1 },
        .dst = { .image = img_cube, .slice = 2 },
    });
    // cube face 5 => 2D
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){
        .src = { .image = img_cube, .slice = 5 },
        .dst.image = img_2d,
    });
    // 2D => array slice 3
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){
        .src.image = img_2d,
        .dst = { .image = img_arr, .slice = 3 },
    });
    T(num_log_called == 0);
    sg_shutdown();
}

UTEST(sokol_gfx, copy_image_to_image_validate_format) {
    setup(&(sg_desc){0});
    sg_image src = create_copy_image_2d(16, 16);
    sg_image dst_r8 = create_copy_image((sg_image_desc){ .width = 16, .height = 16, .pixel_format = SG_PIXELFORMAT_R8 });
    sg_image dst_srgb = create_copy_image((sg_image_desc){ .width = 16, .height = 16, .pixel_format = SG_PIXELFORMAT_SRGB8A8 });
    T(sg_query_image_state(src) == SG_RESOURCESTATE_VALID);
    T(sg_query_image_state(dst_r8) == SG_RESOURCESTATE_VALID);
    T(sg_query_image_state(dst_srgb) == SG_RESOURCESTATE_VALID);
    reset_log_items();
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){ .src.image = src, .dst.image = dst_r8 });
    T_COPYIMG_ERRORS(SG_LOGITEM_VALIDATE_COPYIMAGETOIMAGE_SRC_VS_DST_FORMAT);
    // also SRGB vs non-SRGB variant
    reset_log_items();
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){ .src.image = src, .dst.image = dst_srgb });
    T_COPYIMG_ERRORS(SG_LOGITEM_VALIDATE_COPYIMAGETOIMAGE_SRC_VS_DST_FORMAT);
    sg_shutdown();
}

// MSAA images cannot have copy_src usage, so they can't be copy sources
UTEST(sokol_gfx, copy_image_to_image_msaa_src_not_valid) {
    setup(&(sg_desc){0});
    sg_image src = sg_make_image(&(sg_image_desc){
        .usage = { .color_attachment = true, .copy_src = true },
        .width = 16,
        .height = 16,
        .pixel_format = SG_PIXELFORMAT_RGBA8,
        .sample_count = 4,
    });
    sg_image dst = create_copy_dst_image(16, 16);
    T(sg_query_image_state(src) == SG_RESOURCESTATE_FAILED);
    T(sg_query_image_state(dst) == SG_RESOURCESTATE_VALID);
    reset_log_items();
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){ .src.image = src, .dst.image = dst });
    T(num_log_called == 1);
    T(log_items[0] == SG_LOGITEM_COPY_IMAGE_TO_IMAGE_SRC_VALID);
    sg_shutdown();
}

// the copy validation also rejects MSAA sources (bypass sg_make_image validation to reach it)
UTEST(sokol_gfx, copy_image_to_image_validate_msaa) {
    setup(&(sg_desc){0});
    sg_image src = sg_make_image(&(sg_image_desc){
        .usage.color_attachment = true,
        .width = 16,
        .height = 16,
        .pixel_format = SG_PIXELFORMAT_RGBA8,
        .sample_count = 4,
    });
    sg_image dst = create_copy_dst_image(16, 16);
    T(sg_query_image_state(src) == SG_RESOURCESTATE_VALID);
    T(sg_query_image_state(dst) == SG_RESOURCESTATE_VALID);
    _sg_image_t* src_img = _sg_lookup_image(src.id);
    ASSERT_TRUE(src_img != 0);
    src_img->cmn.usage.copy_src = true;
    reset_log_items();
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){ .src.image = src, .dst.image = dst });
    T_COPYIMG_ERRORS(SG_LOGITEM_VALIDATE_COPYIMAGETOIMAGE_MSAA);
    // relaxed copies don't lift the MSAA restriction, and MSAA has no whole mip level rule
    set_copy_image_to_image_relaxed_pixel_format(true);
    reset_log_items();
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){
        .src.image = src,
        .dst.image = dst,
        .size = { .width = 8, .height = 8 },
    });
    T_COPYIMG_ERRORS(SG_LOGITEM_VALIDATE_COPYIMAGETOIMAGE_MSAA);
    sg_shutdown();
}

// non-renderable formats (e.g. compressed) need relaxed copies
UTEST(sokol_gfx, copy_image_to_image_validate_renderable) {
    setup(&(sg_desc){0});
    sg_image src = create_copy_image((sg_image_desc){ .width = 16, .height = 16, .pixel_format = SG_PIXELFORMAT_BC1_RGBA });
    sg_image dst = create_copy_image((sg_image_desc){ .width = 16, .height = 16, .pixel_format = SG_PIXELFORMAT_BC1_RGBA });
    T(sg_query_image_state(src) == SG_RESOURCESTATE_VALID);
    T(sg_query_image_state(dst) == SG_RESOURCESTATE_VALID);
    T(!sg_query_pixelformat(SG_PIXELFORMAT_BC1_RGBA).render);
    reset_log_items();
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){ .src.image = src, .dst.image = dst });
    T_COPYIMG_ERRORS(SG_LOGITEM_VALIDATE_COPYIMAGETOIMAGE_RENDERABLE);
    set_copy_image_to_image_relaxed_pixel_format(true);
    reset_log_items();
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){ .src.image = src, .dst.image = dst });
    T(num_log_called == 0);
    sg_shutdown();
}

UTEST(sokol_gfx, copy_image_to_image_validate_compressed_alignment) {
    setup(&(sg_desc){0});
    sg_image src = create_copy_image((sg_image_desc){ .width = 16, .height = 16, .pixel_format = SG_PIXELFORMAT_BC1_RGBA });
    sg_image dst = create_copy_image((sg_image_desc){ .width = 16, .height = 16, .pixel_format = SG_PIXELFORMAT_BC1_RGBA });
    T(sg_query_image_state(src) == SG_RESOURCESTATE_VALID);
    T(sg_query_image_state(dst) == SG_RESOURCESTATE_VALID);
    set_copy_image_to_image_relaxed_pixel_format(true);

    // block aligned offsets and sizes
    reset_log_items();
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){
        .src = { .image = src, .x = 4, .y = 8 },
        .dst = { .image = dst, .x = 8, .y = 4 },
        .size = { .width = 8, .height = 4 },
    });
    T(num_log_called == 0);

    // offsets not block aligned
    reset_log_items();
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){
        .src = { .image = src, .x = 2, .y = 2 },
        .dst = { .image = dst, .x = 6, .y = 6 },
        .size = { .width = 4, .height = 4 },
    });
    T_COPYIMG_ERRORS(
        SG_LOGITEM_VALIDATE_COPYIMAGETOIMAGE_SRC_X_ALIGNMENT,
        SG_LOGITEM_VALIDATE_COPYIMAGETOIMAGE_DST_X_ALIGNMENT,
        SG_LOGITEM_VALIDATE_COPYIMAGETOIMAGE_SRC_Y_ALIGNMENT,
        SG_LOGITEM_VALIDATE_COPYIMAGETOIMAGE_DST_Y_ALIGNMENT);

    // size not a multiple of the block size
    reset_log_items();
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){
        .src.image = src,
        .dst.image = dst,
        .size = { .width = 6, .height = 6 },
    });
    T_COPYIMG_ERRORS(
        SG_LOGITEM_VALIDATE_COPYIMAGETOIMAGE_SRC_WIDTH_MULTIPLE,
        SG_LOGITEM_VALIDATE_COPYIMAGETOIMAGE_SRC_HEIGHT_MULTIPLE,
        SG_LOGITEM_VALIDATE_COPYIMAGETOIMAGE_DST_WIDTH_MULTIPLE,
        SG_LOGITEM_VALIDATE_COPYIMAGETOIMAGE_DST_HEIGHT_MULTIPLE);
    sg_shutdown();
}

// partial blocks are allowed when the copy region ends at the mip level edge
UTEST(sokol_gfx, copy_image_to_image_compressed_small_mips) {
    setup(&(sg_desc){0});
    sg_image src = create_copy_image((sg_image_desc){ .width = 16, .height = 16, .num_mipmaps = 4, .pixel_format = SG_PIXELFORMAT_BC1_RGBA });
    sg_image dst = create_copy_image((sg_image_desc){ .width = 16, .height = 16, .num_mipmaps = 4, .pixel_format = SG_PIXELFORMAT_BC1_RGBA });
    T(sg_query_image_state(src) == SG_RESOURCESTATE_VALID);
    T(sg_query_image_state(dst) == SG_RESOURCESTATE_VALID);
    set_copy_image_to_image_relaxed_pixel_format(true);

    // whole 2x2 mip 3 => 2x2 mip 3
    reset_log_items();
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){
        .src = { .image = src, .mip_level = 3 },
        .dst = { .image = dst, .mip_level = 3 },
    });
    T(num_log_called == 0);

    // 2x2 mip 3 => mip 0 doesn't end at the dst mip level edge
    reset_log_items();
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){
        .src = { .image = src, .mip_level = 3 },
        .dst = { .image = dst, .mip_level = 0 },
    });
    T_COPYIMG_ERRORS(
        SG_LOGITEM_VALIDATE_COPYIMAGETOIMAGE_DST_WIDTH_MULTIPLE,
        SG_LOGITEM_VALIDATE_COPYIMAGETOIMAGE_DST_HEIGHT_MULTIPLE);
    sg_shutdown();
}

UTEST(sokol_gfx, copy_image_to_image_depth) {
    setup(&(sg_desc){0});
    const sg_pixel_format fmts[4] = { SG_PIXELFORMAT_DEPTH, SG_PIXELFORMAT_DEPTH_STENCIL, SG_PIXELFORMAT_DEPTH16, SG_PIXELFORMAT_DEPTH32F };
    for (int i = 0; i < 4; i++) {
        sg_image src = sg_make_image(&(sg_image_desc){
            .usage = { .depth_stencil_attachment = true, .copy_src = true },
            .width = 16,
            .height = 16,
            .num_mipmaps = 2,
            .pixel_format = fmts[i],
        });
        sg_image dst_16 = sg_make_image(&(sg_image_desc){ .usage.copy_dst = true, .width = 16, .height = 16, .pixel_format = fmts[i] });
        sg_image dst_8 = sg_make_image(&(sg_image_desc){ .usage.copy_dst = true, .width = 8, .height = 8, .pixel_format = fmts[i] });
        sg_image dst_32 = sg_make_image(&(sg_image_desc){ .usage.copy_dst = true, .width = 32, .height = 32, .pixel_format = fmts[i] });
        T(sg_query_image_state(src) == SG_RESOURCESTATE_VALID);
        T(sg_query_image_state(dst_16) == SG_RESOURCESTATE_VALID);
        T(sg_query_image_state(dst_8) == SG_RESOURCESTATE_VALID);
        T(sg_query_image_state(dst_32) == SG_RESOURCESTATE_VALID);

        // whole mip level ok
        reset_log_items();
        sg_copy_image_to_image(&(sg_copy_image_to_image_desc){ .src.image = src, .dst.image = dst_16 });
        T(num_log_called == 0);
        // src mip 1 => dst mip 0 with same size ok
        sg_copy_image_to_image(&(sg_copy_image_to_image_desc){ .src = { .image = src, .mip_level = 1 }, .dst.image = dst_8 });
        T(num_log_called == 0);

        // sub-region
        reset_log_items();
        sg_copy_image_to_image(&(sg_copy_image_to_image_desc){
            .src.image = src,
            .dst.image = dst_16,
            .size = { .width = 8, .height = 8 },
        });
        T_COPYIMG_ERRORS(SG_LOGITEM_VALIDATE_COPYIMAGETOIMAGE_WHOLE_MIPLEVEL);

        // whole src mip level into a bigger dst mip level
        reset_log_items();
        sg_copy_image_to_image(&(sg_copy_image_to_image_desc){ .src.image = src, .dst.image = dst_32 });
        T_COPYIMG_ERRORS(SG_LOGITEM_VALIDATE_COPYIMAGETOIMAGE_SRC_VS_DST_SIZE);
    }
    sg_shutdown();
}

UTEST(sokol_gfx, copy_image_to_image_validate_miplevel) {
    setup(&(sg_desc){0});
    sg_image src = create_copy_image((sg_image_desc){ .width = 16, .height = 16, .num_mipmaps = 2 });
    sg_image dst = create_copy_image((sg_image_desc){ .width = 16, .height = 16, .num_mipmaps = 2 });
    T(sg_query_image_state(src) == SG_RESOURCESTATE_VALID);
    T(sg_query_image_state(dst) == SG_RESOURCESTATE_VALID);

    // src mip 1 => dst mip 0 ok
    reset_log_items();
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){
        .src = { .image = src, .mip_level = 1 },
        .dst = { .image = dst, .x = 8, .y = 8 },
    });
    T(num_log_called == 0);

    reset_log_items();
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){
        .src = { .image = src, .mip_level = 2 },
        .dst.image = dst,
        .size = { .width = 4, .height = 4 },
    });
    T_COPYIMG_ERRORS(SG_LOGITEM_VALIDATE_COPYIMAGETOIMAGE_SRC_MIPLEVEL);

    reset_log_items();
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){
        .src.image = src,
        .dst = { .image = dst, .mip_level = 2 },
        .size = { .width = 4, .height = 4 },
    });
    T_COPYIMG_ERRORS(SG_LOGITEM_VALIDATE_COPYIMAGETOIMAGE_DST_MIPLEVEL);
    sg_shutdown();
}

UTEST(sokol_gfx, copy_image_to_image_validate_size) {
    setup(&(sg_desc){0});
    sg_image img_8 = create_copy_image_2d(8, 8);
    sg_image img_16 = create_copy_image_2d(16, 16);
    sg_image img_16b = create_copy_image_2d(16, 16);
    T(sg_query_image_state(img_8) == SG_RESOURCESTATE_VALID);
    T(sg_query_image_state(img_16) == SG_RESOURCESTATE_VALID);
    T(sg_query_image_state(img_16b) == SG_RESOURCESTATE_VALID);

    // negative size
    reset_log_items();
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){
        .src.image = img_16,
        .dst.image = img_16b,
        .size = { .width = -1, .height = -1, .num_slices = -1 },
    });
    T_COPYIMG_ERRORS(
        SG_LOGITEM_VALIDATE_COPYIMAGETOIMAGE_SRC_WIDTH,
        SG_LOGITEM_VALIDATE_COPYIMAGETOIMAGE_DST_WIDTH,
        SG_LOGITEM_VALIDATE_COPYIMAGETOIMAGE_SRC_HEIGHT,
        SG_LOGITEM_VALIDATE_COPYIMAGETOIMAGE_DST_HEIGHT,
        SG_LOGITEM_VALIDATE_COPYIMAGETOIMAGE_SRC_NUMSLICES,
        SG_LOGITEM_VALIDATE_COPYIMAGETOIMAGE_DST_NUMSLICES);

    // default size (whole src mip) too big for dst
    reset_log_items();
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){ .src.image = img_16, .dst.image = img_8 });
    T_COPYIMG_ERRORS(
        SG_LOGITEM_VALIDATE_COPYIMAGETOIMAGE_DST_WIDTH,
        SG_LOGITEM_VALIDATE_COPYIMAGETOIMAGE_DST_HEIGHT,
        SG_LOGITEM_VALIDATE_COPYIMAGETOIMAGE_DST_WIDTH_OVERFLOW,
        SG_LOGITEM_VALIDATE_COPYIMAGETOIMAGE_DST_HEIGHT_OVERFLOW);

    // explicit size too big for src
    reset_log_items();
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){
        .src.image = img_8,
        .dst.image = img_16,
        .size = { .width = 16, .height = 16 },
    });
    T_COPYIMG_ERRORS(
        SG_LOGITEM_VALIDATE_COPYIMAGETOIMAGE_SRC_WIDTH,
        SG_LOGITEM_VALIDATE_COPYIMAGETOIMAGE_SRC_HEIGHT,
        SG_LOGITEM_VALIDATE_COPYIMAGETOIMAGE_SRC_WIDTH_OVERFLOW,
        SG_LOGITEM_VALIDATE_COPYIMAGETOIMAGE_SRC_HEIGHT_OVERFLOW);
    sg_shutdown();
}

UTEST(sokol_gfx, copy_image_to_image_validate_offsets) {
    setup(&(sg_desc){0});
    sg_image src = create_copy_image_2d(16, 16);
    sg_image dst = create_copy_image_2d(16, 16);
    T(sg_query_image_state(src) == SG_RESOURCESTATE_VALID);
    T(sg_query_image_state(dst) == SG_RESOURCESTATE_VALID);

    // src offset outside mip level
    reset_log_items();
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){
        .src = { .image = src, .x = 16, .y = 16 },
        .dst.image = dst,
        .size = { .width = 1, .height = 1 },
    });
    T_COPYIMG_ERRORS(
        SG_LOGITEM_VALIDATE_COPYIMAGETOIMAGE_SRC_X_RANGE,
        SG_LOGITEM_VALIDATE_COPYIMAGETOIMAGE_SRC_Y_RANGE,
        SG_LOGITEM_VALIDATE_COPYIMAGETOIMAGE_SRC_WIDTH_OVERFLOW,
        SG_LOGITEM_VALIDATE_COPYIMAGETOIMAGE_SRC_HEIGHT_OVERFLOW);

    // dst offset outside mip level
    reset_log_items();
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){
        .src.image = src,
        .dst = { .image = dst, .x = 16, .y = 16 },
        .size = { .width = 1, .height = 1 },
    });
    T_COPYIMG_ERRORS(
        SG_LOGITEM_VALIDATE_COPYIMAGETOIMAGE_DST_X_RANGE,
        SG_LOGITEM_VALIDATE_COPYIMAGETOIMAGE_DST_Y_RANGE,
        SG_LOGITEM_VALIDATE_COPYIMAGETOIMAGE_DST_WIDTH_OVERFLOW,
        SG_LOGITEM_VALIDATE_COPYIMAGETOIMAGE_DST_HEIGHT_OVERFLOW);

    // negative offsets
    reset_log_items();
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){
        .src = { .image = src, .x = -1 },
        .dst = { .image = dst, .y = -1 },
        .size = { .width = 4, .height = 4 },
    });
    T_COPYIMG_ERRORS(
        SG_LOGITEM_VALIDATE_COPYIMAGETOIMAGE_SRC_X_RANGE,
        SG_LOGITEM_VALIDATE_COPYIMAGETOIMAGE_DST_Y_RANGE);

    // region crosses mip level edge
    reset_log_items();
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){
        .src = { .image = src, .x = 12 },
        .dst = { .image = dst, .y = 10 },
        .size = { .width = 8, .height = 8 },
    });
    T_COPYIMG_ERRORS(
        SG_LOGITEM_VALIDATE_COPYIMAGETOIMAGE_SRC_WIDTH_OVERFLOW,
        SG_LOGITEM_VALIDATE_COPYIMAGETOIMAGE_DST_HEIGHT_OVERFLOW);

    // default size comes from src, and may not fit into dst
    reset_log_items();
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){
        .src = { .image = src, .x = 12 },
        .dst = { .image = dst, .x = 14 },
    });
    T_COPYIMG_ERRORS(SG_LOGITEM_VALIDATE_COPYIMAGETOIMAGE_DST_WIDTH_OVERFLOW);
    sg_shutdown();
}

UTEST(sokol_gfx, copy_image_to_image_validate_array_slices) {
    setup(&(sg_desc){0});
    sg_image src = create_copy_image((sg_image_desc){ .type = SG_IMAGETYPE_ARRAY, .width = 8, .height = 8, .num_slices = 4 });
    sg_image dst = create_copy_image((sg_image_desc){ .type = SG_IMAGETYPE_ARRAY, .width = 8, .height = 8, .num_slices = 2 });
    T(sg_query_image_state(src) == SG_RESOURCESTATE_VALID);
    T(sg_query_image_state(dst) == SG_RESOURCESTATE_VALID);

    // src slices 2..3 => dst slices 0..1 ok
    reset_log_items();
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){
        .src = { .image = src, .slice = 2 },
        .dst = { .image = dst, .slice = 0 },
    });
    T(num_log_called == 0);

    // default num_slices (all 4 src slices) too big for dst
    reset_log_items();
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){ .src.image = src, .dst.image = dst });
    T_COPYIMG_ERRORS(
        SG_LOGITEM_VALIDATE_COPYIMAGETOIMAGE_DST_NUMSLICES,
        SG_LOGITEM_VALIDATE_COPYIMAGETOIMAGE_DST_NUMSLICES_OVERFLOW);

    // src slice out of range
    reset_log_items();
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){
        .src = { .image = src, .slice = 4 },
        .dst.image = dst,
        .size.num_slices = 1,
    });
    T_COPYIMG_ERRORS(
        SG_LOGITEM_VALIDATE_COPYIMAGETOIMAGE_SRC_SLICE_RANGE,
        SG_LOGITEM_VALIDATE_COPYIMAGETOIMAGE_SRC_NUMSLICES_OVERFLOW);

    // negative slices
    reset_log_items();
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){
        .src = { .image = src, .slice = -1 },
        .dst = { .image = dst, .slice = -1 },
        .size.num_slices = 1,
    });
    T_COPYIMG_ERRORS(
        SG_LOGITEM_VALIDATE_COPYIMAGETOIMAGE_SRC_SLICE_RANGE,
        SG_LOGITEM_VALIDATE_COPYIMAGETOIMAGE_DST_SLICE_RANGE);

    // dst slice range overflow
    reset_log_items();
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){
        .src.image = src,
        .dst = { .image = dst, .slice = 1 },
        .size.num_slices = 2,
    });
    T_COPYIMG_ERRORS(SG_LOGITEM_VALIDATE_COPYIMAGETOIMAGE_DST_NUMSLICES_OVERFLOW);
    sg_shutdown();
}

// the depth of 3D images shrinks per mip level
UTEST(sokol_gfx, copy_image_to_image_validate_3d_slices) {
    setup(&(sg_desc){0});
    sg_image src = create_copy_image((sg_image_desc){ .type = SG_IMAGETYPE_3D, .width = 8, .height = 8, .num_slices = 8, .num_mipmaps = 2 });
    sg_image dst = create_copy_image((sg_image_desc){ .type = SG_IMAGETYPE_3D, .width = 8, .height = 8, .num_slices = 8, .num_mipmaps = 2 });
    T(sg_query_image_state(src) == SG_RESOURCESTATE_VALID);
    T(sg_query_image_state(dst) == SG_RESOURCESTATE_VALID);

    // whole 4x4x4 src mip 1 => dst mip 0
    reset_log_items();
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){
        .src = { .image = src, .mip_level = 1 },
        .dst = { .image = dst, .x = 4, .y = 4, .slice = 4 },
    });
    T(num_log_called == 0);

    // src mip 1 only has 4 slices
    reset_log_items();
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){
        .src = { .image = src, .mip_level = 1, .slice = 4 },
        .dst.image = dst,
        .size.num_slices = 1,
    });
    T_COPYIMG_ERRORS(
        SG_LOGITEM_VALIDATE_COPYIMAGETOIMAGE_SRC_SLICE_RANGE,
        SG_LOGITEM_VALIDATE_COPYIMAGETOIMAGE_SRC_NUMSLICES_OVERFLOW);

    // dst mip 1 only has 4 slices
    reset_log_items();
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){
        .src.image = src,
        .dst = { .image = dst, .mip_level = 1, .slice = 3 },
        .size = { .width = 4, .height = 4, .num_slices = 2 },
    });
    T_COPYIMG_ERRORS(SG_LOGITEM_VALIDATE_COPYIMAGETOIMAGE_DST_NUMSLICES_OVERFLOW);

    // default num_slices (8) too big for dst mip 1
    reset_log_items();
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){
        .src.image = src,
        .dst = { .image = dst, .mip_level = 1 },
        .size = { .width = 4, .height = 4 },
    });
    T_COPYIMG_ERRORS(
        SG_LOGITEM_VALIDATE_COPYIMAGETOIMAGE_DST_NUMSLICES,
        SG_LOGITEM_VALIDATE_COPYIMAGETOIMAGE_DST_NUMSLICES_OVERFLOW);
    sg_shutdown();
}

UTEST(sokol_gfx, copy_image_to_image_stats) {
    setup(&(sg_desc){0});
    sg_image src = create_copy_image_2d(16, 16);
    sg_image dst = create_copy_image_2d(16, 16);
    sg_image src_arr = create_copy_image((sg_image_desc){ .type = SG_IMAGETYPE_ARRAY, .width = 8, .height = 8, .num_slices = 4 });
    sg_image dst_arr = create_copy_image((sg_image_desc){ .type = SG_IMAGETYPE_ARRAY, .width = 8, .height = 8, .num_slices = 4 });
    sg_image src_bc1 = create_copy_image((sg_image_desc){ .width = 8, .height = 8, .pixel_format = SG_PIXELFORMAT_BC1_RGBA });
    sg_image dst_bc1 = create_copy_image((sg_image_desc){ .width = 8, .height = 8, .pixel_format = SG_PIXELFORMAT_BC1_RGBA });
    set_copy_image_to_image_relaxed_pixel_format(true);
    sg_enable_stats();

    // whole image
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){ .src.image = src, .dst.image = dst });
    T(num_log_called == 0);
    sg_stats stats = sg_query_stats();
    T(stats.cur_frame.num_copy_image_to_image == 1);
    T(stats.cur_frame.size_copy_image_to_image == 1024);

    // 4x2 sub-region
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){
        .src = { .image = src, .x = 2, .y = 4 },
        .dst = { .image = dst, .x = 8, .y = 8 },
        .size = { .width = 4, .height = 2 },
    });
    T(num_log_called == 0);
    stats = sg_query_stats();
    T(stats.cur_frame.num_copy_image_to_image == 2);
    T(stats.cur_frame.size_copy_image_to_image == 1024 + 32);

    // 3 array slices
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){
        .src = { .image = src_arr, .slice = 1 },
        .dst.image = dst_arr,
    });
    T(num_log_called == 0);
    stats = sg_query_stats();
    T(stats.cur_frame.num_copy_image_to_image == 3);
    T(stats.cur_frame.size_copy_image_to_image == 1024 + 32 + 768);

    // 8x8 BC1 is 2x2 blocks of 8 bytes
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){ .src.image = src_bc1, .dst.image = dst_bc1 });
    T(num_log_called == 0);
    stats = sg_query_stats();
    T(stats.cur_frame.num_copy_image_to_image == 4);
    T(stats.cur_frame.size_copy_image_to_image == 1024 + 32 + 768 + 32);

    // a copy rejected by validation is counted, but doesn't add to the copied size
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){ .src.image = src, .dst.image = src });
    T_COPYIMG_ERRORS(SG_LOGITEM_VALIDATE_COPYIMAGETOIMAGE_SRC_VS_DST_IMAGE);
    stats = sg_query_stats();
    T(stats.cur_frame.num_copy_image_to_image == 5);
    T(stats.cur_frame.size_copy_image_to_image == 1024 + 32 + 768 + 32);
    sg_shutdown();
}

// copy resources must be in VALID state, this is checked outside the validation layer,
// and before the copy desc defaults are resolved (which require a valid image)
static void test_copy_image_to_image_resource_state(int* utest_result) {
    sg_image src = create_copy_image_2d(16, 16);
    sg_image dst = create_copy_image_2d(16, 16);
    sg_image alloc_img = sg_alloc_image();
    sg_image failed_img = sg_alloc_image();
    sg_fail_image(failed_img);
    T(sg_query_image_state(src) == SG_RESOURCESTATE_VALID);
    T(sg_query_image_state(dst) == SG_RESOURCESTATE_VALID);
    T(sg_query_image_state(alloc_img) == SG_RESOURCESTATE_ALLOC);
    T(sg_query_image_state(failed_img) == SG_RESOURCESTATE_FAILED);
    reset_log_items();

    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){ .src.image = alloc_img, .dst.image = dst });
    T(log_items[0] == SG_LOGITEM_COPY_IMAGE_TO_IMAGE_SRC_VALID);
    T(num_log_called == 1);
    reset_log_items();
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){ .src.image = failed_img, .dst.image = dst });
    T(log_items[0] == SG_LOGITEM_COPY_IMAGE_TO_IMAGE_SRC_VALID);
    T(num_log_called == 1);
    reset_log_items();
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){ .src.image = src, .dst.image = alloc_img });
    T(log_items[0] == SG_LOGITEM_COPY_IMAGE_TO_IMAGE_DST_VALID);
    T(num_log_called == 1);
    reset_log_items();
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){ .src.image = src, .dst.image = failed_img });
    T(log_items[0] == SG_LOGITEM_COPY_IMAGE_TO_IMAGE_DST_VALID);
    T(num_log_called == 1);
    reset_log_items();
    // only the first error is reported
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){ .src.image = alloc_img, .dst.image = failed_img });
    T(log_items[0] == SG_LOGITEM_COPY_IMAGE_TO_IMAGE_SRC_VALID);
    T(num_log_called == 1);
    reset_log_items();
    // a rejected copy is counted, but doesn't add to the copied size
    sg_enable_stats();
    const sg_frame_stats stats_before = sg_query_stats().cur_frame;
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){ .src.image = src, .dst.image = failed_img });
    T(num_log_called == 1);
    const sg_frame_stats stats_after = sg_query_stats().cur_frame;
    T(stats_after.num_copy_image_to_image == (stats_before.num_copy_image_to_image + 1));
    T(stats_after.size_copy_image_to_image == stats_before.size_copy_image_to_image);
}

UTEST(sokol_gfx, copy_image_to_image_resource_state) {
    setup(&(sg_desc){0});
    test_copy_image_to_image_resource_state(utest_result);
    sg_shutdown();
}

// ...and the same must happen with validation disabled
UTEST(sokol_gfx, copy_image_to_image_resource_state_no_validation) {
    setup(&(sg_desc){ .disable_validation = true });
    test_copy_image_to_image_resource_state(utest_result);
    sg_shutdown();
}

// destroyed resources are reported as errors outside the validation layer
UTEST(sokol_gfx, copy_image_to_image_resource_alive) {
    setup(&(sg_desc){0});
    sg_image src = create_copy_image_2d(16, 16);
    sg_image dst = create_copy_image_2d(16, 16);
    sg_image dead_img = create_copy_image_2d(16, 16);
    sg_destroy_image(dead_img);
    T(sg_query_image_state(src) == SG_RESOURCESTATE_VALID);
    T(sg_query_image_state(dst) == SG_RESOURCESTATE_VALID);
    T(sg_query_image_state(dead_img) == SG_RESOURCESTATE_INVALID);
    reset_log_items();
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){ .src.image = dead_img, .dst.image = dst });
    T(log_items[0] == SG_LOGITEM_COPY_IMAGE_TO_IMAGE_SRC_ALIVE);
    T(num_log_called == 1);
    reset_log_items();
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){ .src.image = src, .dst.image = dead_img });
    T(log_items[0] == SG_LOGITEM_COPY_IMAGE_TO_IMAGE_DST_ALIVE);
    T(num_log_called == 1);
    sg_shutdown();
}

typedef struct {
    int num_called;
    sg_copy_image_to_image_desc desc;
    void* user_data;
} copy_image_to_image_trace_t;

static void trace_copy_image_to_image(const sg_copy_image_to_image_desc* desc, void* user_data) {
    copy_image_to_image_trace_t* trace = (copy_image_to_image_trace_t*)user_data;
    trace->num_called++;
    trace->desc = *desc;
    trace->user_data = user_data;
}

// the trace hook gets the desc as passed in (without defaults), also for rejected copies
UTEST(sokol_gfx, copy_image_to_image_trace_hook) {
    setup(&(sg_desc){0});
    copy_image_to_image_trace_t trace = {0};
    sg_install_trace_hooks(&(sg_trace_hooks){
        .user_data = &trace,
        .copy_image_to_image = trace_copy_image_to_image,
    });
    sg_image src = create_copy_image_2d(16, 16);
    sg_image dst = create_copy_image_2d(16, 16);
    sg_image dead_img = create_copy_image_2d(16, 16);
    sg_destroy_image(dead_img);
    reset_log_items();
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){
        .src = { .image = src, .x = 4 },
        .dst = { .image = dst, .x = 4 },
    });
    T(num_log_called == 0);
    T(trace.num_called == 1);
    T(trace.user_data == &trace);
    T(trace.desc.src.image.id == src.id);
    T(trace.desc.src.x == 4);
    T(trace.desc.dst.image.id == dst.id);
    T(trace.desc.dst.x == 4);
    T(trace.desc.size.width == 0);
    T(trace.desc.size.height == 0);
    T(trace.desc.size.num_slices == 0);
    // rejected by validation
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){ .src.image = src, .dst.image = src });
    T(num_log_called == 2);
    T(trace.num_called == 2);
    T(trace.desc.dst.image.id == src.id);
    // not called when a resource is not alive
    reset_log_items();
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){ .src.image = dead_img, .dst.image = dst });
    T(num_log_called == 1);
    T(trace.num_called == 2);
    sg_shutdown();
}

// sg_write_image_transient() is not allowed after the image was used as copy source in the same frame
UTEST(sokol_gfx, write_image_transient_after_copy_to_image) {
    setup(&(sg_desc){0});
    sg_image src = sg_make_image(&(sg_image_desc){
        .usage = { .write_transient = true, .copy_src = true },
        .width = 8,
        .height = 8,
        .pixel_format = SG_PIXELFORMAT_RGBA8,
    });
    sg_image dst = create_copy_dst_image(8, 8);
    T(sg_query_image_state(src) == SG_RESOURCESTATE_VALID);
    T(sg_query_image_state(dst) == SG_RESOURCESTATE_VALID);
    const uint32_t pixels[8*8] = {0};
    const sg_write_image_desc wr = { .src.data = SG_RANGE(pixels), .dst.image = src };
    for (int frame = 0; frame < 2; frame++) {
        reset_log_items();
        sg_write_image_transient(&wr);
        sg_write_image_transient(&wr);
        // multiple copies are ok
        sg_copy_image_to_image(&(sg_copy_image_to_image_desc){ .src.image = src, .dst.image = dst });
        sg_copy_image_to_image(&(sg_copy_image_to_image_desc){ .src.image = src, .dst.image = dst });
        T(num_log_called == 0);
        // a write after the first copy is an error
        sg_write_image_transient(&wr);
        T(log_items[0] == SG_LOGITEM_VALIDATE_WRITEIMAGETRANSIENT_WRITE_BEFORE_COPY);
        T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
        T(num_log_called == 2);
        sg_commit();
    }
    sg_shutdown();
}

static struct {
    uintptr_t userdata;
    int num_called;
} commit_listener;
static void reset_commit_listener(void) {
    commit_listener.userdata = 0;
    commit_listener.num_called = 0;
}
static void commit_listener_func(void* ud) {
    commit_listener.userdata = (uintptr_t)ud;
    commit_listener.num_called++;
}

UTEST(sokol_gfx, commit_listener_called) {
    reset_commit_listener();
    setup(&(sg_desc){0});
    const bool added = sg_add_commit_listener((sg_commit_listener){
        .func = commit_listener_func,
        .user_data = (void*)23,
    });
    T(added);
    T(_sg.commit_listeners.upper == 1);
    sg_commit();
    T(23 == commit_listener.userdata);
    T(1 == commit_listener.num_called);
    sg_shutdown();
}

UTEST(sokol_gfx, commit_listener_add_twice) {
    reset_commit_listener();
    setup(&(sg_desc){0});
    const sg_commit_listener listener = {
        .func = commit_listener_func,
        .user_data = (void*)23,
    };
    T(sg_add_commit_listener(listener));
    T(_sg.commit_listeners.upper == 1);
    T(!sg_add_commit_listener(listener));
    T(_sg.commit_listeners.upper == 1);
    sg_commit();
    T(23 == commit_listener.userdata);
    T(1 == commit_listener.num_called);
    sg_shutdown();
}

UTEST(sokol_gfx, commit_listener_same_func_diff_ud) {
    reset_commit_listener();
    setup(&(sg_desc){0});
    T(sg_add_commit_listener((sg_commit_listener){
        .func = commit_listener_func,
        .user_data = (void*)23,
    }));
    T(_sg.commit_listeners.upper == 1);
    T(sg_add_commit_listener((sg_commit_listener){
        .func = commit_listener_func,
        .user_data = (void*)25,
    }));
    T(_sg.commit_listeners.upper == 2);
    sg_commit();
    T(2 == commit_listener.num_called);
    sg_shutdown();
}

UTEST(sokol_gfx, commit_listener_add_remove_add) {
    reset_commit_listener();
    setup(&(sg_desc){0});
    const sg_commit_listener listener = {
        .func = commit_listener_func,
        .user_data = (void*)23,
    };
    T(sg_add_commit_listener(listener));
    T(_sg.commit_listeners.upper == 1);
    T(sg_remove_commit_listener(listener));
    T(_sg.commit_listeners.upper == 1);
    sg_commit();
    T(0 == commit_listener.num_called);
    T(sg_add_commit_listener(listener));
    T(_sg.commit_listeners.upper == 1);
    sg_commit();
    T(1 == commit_listener.num_called);
    T(23 == commit_listener.userdata);
    sg_shutdown();
}

UTEST(sokol_gfx, commit_listener_remove_non_existent) {
    reset_commit_listener();
    setup(&(sg_desc){0});
    const sg_commit_listener l0 = {
        .func = commit_listener_func,
        .user_data = (void*)23,
    };
    const sg_commit_listener l1 = {
        .func = commit_listener_func,
        .user_data = (void*)46,
    };
    const sg_commit_listener l2 = {
        .func = commit_listener_func,
        .user_data = (void*)256,
    };
    T(sg_add_commit_listener(l0));
    T(sg_add_commit_listener(l1));
    T(_sg.commit_listeners.upper == 2);
    T(!sg_remove_commit_listener(l2));
    T(_sg.commit_listeners.upper == 2);
    sg_shutdown();
}

UTEST(sokol_gfx, commit_listener_multi_add_remove) {
    reset_commit_listener();
    setup(&(sg_desc){0});
    const sg_commit_listener l0 = {
        .func = commit_listener_func,
        .user_data = (void*)23,
    };
    const sg_commit_listener l1 = {
        .func = commit_listener_func,
        .user_data = (void*)46,
    };
    T(sg_add_commit_listener(l0));
    T(sg_add_commit_listener(l1));
    T(_sg.commit_listeners.upper == 2);
    // removing the first listener will just clear its slot
    T(sg_remove_commit_listener(l0));
    T(_sg.commit_listeners.upper == 2);
    sg_commit();
    T(commit_listener.num_called == 1);
    T(commit_listener.userdata == 46);
    commit_listener.num_called = 0;
    // adding the first listener back will fill that same slot again
    T(sg_add_commit_listener(l0));
    T(_sg.commit_listeners.upper == 2);
    sg_commit();
    T(commit_listener.num_called == 2);
    T(commit_listener.userdata == 46);
    commit_listener.num_called = 0;
    // removing the second listener will decrement the upper bound
    T(sg_remove_commit_listener(l1));
    T(_sg.commit_listeners.upper == 2);
    sg_commit();
    T(commit_listener.num_called == 1);
    T(commit_listener.userdata == 23);
    commit_listener.num_called = 0;
    // and finally remove the first listener too
    T(sg_remove_commit_listener(l0));
    T(_sg.commit_listeners.upper == 2);
    sg_commit();
    T(commit_listener.num_called == 0);
    // removing the same listener twice just returns false
    T(!sg_remove_commit_listener(l0));
    T(!sg_remove_commit_listener(l1));
    sg_shutdown();
}

UTEST(sokol_gfx, commit_listener_array_full) {
    reset_commit_listener();
    setup(&(sg_desc){
        .max_commit_listeners = 3,
    });
    const sg_commit_listener l0 = {
        .func = commit_listener_func,
        .user_data = (void*)23,
    };
    const sg_commit_listener l1 = {
        .func = commit_listener_func,
        .user_data = (void*)46,
    };
    const sg_commit_listener l2 = {
        .func = commit_listener_func,
        .user_data = (void*)128,
    };
    const sg_commit_listener l3 = {
        .func = commit_listener_func,
        .user_data = (void*)256,
    };
    T(sg_add_commit_listener(l0));
    T(sg_add_commit_listener(l1));
    T(sg_add_commit_listener(l2));
    T(_sg.commit_listeners.upper == 3);
    // overflow!
    T(!sg_add_commit_listener(l3));
    T(_sg.commit_listeners.upper == 3);
    sg_commit();
    T(commit_listener.num_called == 3);
    T(commit_listener.userdata == 128);
    sg_shutdown();
}

UTEST(sokol_gfx, buffer_double_destroy_is_ok) {
    setup(&(sg_desc){0});
    sg_buffer buf = create_buffer();
    T(sg_query_buffer_state(buf) == SG_RESOURCESTATE_VALID);
    sg_destroy_buffer(buf);
    T(sg_query_buffer_state(buf) == SG_RESOURCESTATE_INVALID);
    sg_destroy_buffer(buf);
    T(sg_query_buffer_state(buf) == SG_RESOURCESTATE_INVALID);
    sg_shutdown();
}

UTEST(sokol_gfx, image_double_destroy_is_ok) {
    setup(&(sg_desc){0});
    sg_image img = create_image();
    T(sg_query_image_state(img) == SG_RESOURCESTATE_VALID);
    sg_destroy_image(img);
    T(sg_query_image_state(img) == SG_RESOURCESTATE_INVALID);
    sg_destroy_image(img);
    T(sg_query_image_state(img) == SG_RESOURCESTATE_INVALID);
    sg_shutdown();
}

UTEST(sokol_gfx, sampler_double_destroy_is_ok) {
    setup(&(sg_desc){0});
    sg_sampler smp = sg_make_sampler(&(sg_sampler_desc){0});
    T(sg_query_sampler_state(smp) == SG_RESOURCESTATE_VALID);
    sg_destroy_sampler(smp);
    T(sg_query_sampler_state(smp) == SG_RESOURCESTATE_INVALID);
    sg_destroy_sampler(smp);
    T(sg_query_sampler_state(smp) == SG_RESOURCESTATE_INVALID);
    sg_shutdown();
}

UTEST(sokol_gfx, shader_double_destroy_is_ok) {
    setup(&(sg_desc){0});
    sg_shader shd = create_shader();
    T(sg_query_shader_state(shd) == SG_RESOURCESTATE_VALID);
    sg_destroy_shader(shd);
    T(sg_query_shader_state(shd) == SG_RESOURCESTATE_INVALID);
    sg_destroy_shader(shd);
    T(sg_query_shader_state(shd) == SG_RESOURCESTATE_INVALID);
    sg_shutdown();
}

UTEST(sokol_gfx, pipeline_double_destroy_is_ok) {
    setup(&(sg_desc){0});
    sg_pipeline pip = create_pipeline();
    T(sg_query_pipeline_state(pip) == SG_RESOURCESTATE_VALID);
    sg_destroy_pipeline(pip);
    T(sg_query_pipeline_state(pip) == SG_RESOURCESTATE_INVALID);
    sg_destroy_pipeline(pip);
    T(sg_query_pipeline_state(pip) == SG_RESOURCESTATE_INVALID);
    sg_shutdown();
}

UTEST(sokoL_gfx, view_double_destroy_is_ok) {
    setup(&(sg_desc){0});
    sg_view view = create_view();
    T(sg_query_view_state(view) == SG_RESOURCESTATE_VALID);
    sg_destroy_view(view);
    T(sg_query_view_state(view) == SG_RESOURCESTATE_INVALID);
    sg_destroy_view(view);
    T(sg_query_view_state(view) == SG_RESOURCESTATE_INVALID);
    sg_shutdown();
}

UTEST(sokol_gfx, make_dealloc_buffer_warns) {
    setup(&(sg_desc){0});
    sg_buffer buf = create_buffer();
    T(sg_query_buffer_state(buf) == SG_RESOURCESTATE_VALID);
    sg_dealloc_buffer(buf);
    T(log_items[0] == SG_LOGITEM_DEALLOC_BUFFER_INVALID_STATE);
    T(num_log_called == 1);
    T(sg_query_buffer_state(buf) == SG_RESOURCESTATE_VALID);
    sg_destroy_buffer(buf);
    T(sg_query_buffer_state(buf) == SG_RESOURCESTATE_INVALID);
    sg_shutdown();
}

UTEST(sokol_gfx, make_dealloc_image_warns) {
    setup(&(sg_desc){0});
    sg_image img = create_image();
    T(sg_query_image_state(img) == SG_RESOURCESTATE_VALID);
    sg_dealloc_image(img);
    T(log_items[0] == SG_LOGITEM_DEALLOC_IMAGE_INVALID_STATE);
    T(num_log_called == 1);
    T(sg_query_image_state(img) == SG_RESOURCESTATE_VALID);
    sg_destroy_image(img);
    T(sg_query_image_state(img) == SG_RESOURCESTATE_INVALID);
    sg_shutdown();
}

UTEST(sokol_gfx, make_dealloc_sampler_warns) {
    setup(&(sg_desc){0});
    sg_sampler smp = sg_make_sampler(&(sg_sampler_desc){0});
    T(sg_query_sampler_state(smp) == SG_RESOURCESTATE_VALID);
    sg_dealloc_sampler(smp);
    T(log_items[0] == SG_LOGITEM_DEALLOC_SAMPLER_INVALID_STATE);
    T(num_log_called == 1);
    T(sg_query_sampler_state(smp) == SG_RESOURCESTATE_VALID);
    sg_destroy_sampler(smp);
    T(sg_query_sampler_state(smp) == SG_RESOURCESTATE_INVALID);
    sg_shutdown();
}

UTEST(sokol_gfx, make_dealloc_shader_warns) {
    setup(&(sg_desc){0});
    sg_shader shd = create_shader();
    T(sg_query_shader_state(shd) == SG_RESOURCESTATE_VALID);
    sg_dealloc_shader(shd);
    T(log_items[0] == SG_LOGITEM_DEALLOC_SHADER_INVALID_STATE);
    T(num_log_called == 1);
    T(sg_query_shader_state(shd) == SG_RESOURCESTATE_VALID);
    sg_destroy_shader(shd);
    T(sg_query_shader_state(shd) == SG_RESOURCESTATE_INVALID);
    sg_shutdown();
}

UTEST(sokol_gfx, make_dealloc_pipeline_warns) {
    setup(&(sg_desc){0});
    sg_pipeline pip = create_pipeline();
    T(sg_query_pipeline_state(pip) == SG_RESOURCESTATE_VALID);
    sg_dealloc_pipeline(pip);
    T(log_items[0] == SG_LOGITEM_DEALLOC_PIPELINE_INVALID_STATE);
    T(num_log_called == 1);
    T(sg_query_pipeline_state(pip) == SG_RESOURCESTATE_VALID);
    sg_destroy_pipeline(pip);
    T(sg_query_pipeline_state(pip) == SG_RESOURCESTATE_INVALID);
    sg_shutdown();
}

UTEST(sokol_gfx, make_dealloc_view_warns) {
    setup(&(sg_desc){0});
    sg_view view = create_view();
    T(sg_query_view_state(view) == SG_RESOURCESTATE_VALID);
    sg_dealloc_view(view);
    T(log_items[0] == SG_LOGITEM_DEALLOC_VIEW_INVALID_STATE);
    T(num_log_called == 1);
    T(sg_query_view_state(view) == SG_RESOURCESTATE_VALID);
    sg_destroy_view(view);
    T(sg_query_view_state(view) == SG_RESOURCESTATE_INVALID);
    sg_shutdown();
}

UTEST(sokol_gfx, alloc_destroy_buffer_is_ok) {
    setup(&(sg_desc){0});
    sg_buffer buf = sg_alloc_buffer();
    T(sg_query_buffer_state(buf) == SG_RESOURCESTATE_ALLOC);
    sg_destroy_buffer(buf);
    T(num_log_called == 0);
    T(sg_query_buffer_state(buf) == SG_RESOURCESTATE_INVALID);
    sg_shutdown();
}

UTEST(sokol_gfx, alloc_destroy_image_is_ok) {
    setup(&(sg_desc){0});
    sg_image img = sg_alloc_image();
    T(sg_query_image_state(img) == SG_RESOURCESTATE_ALLOC);
    sg_destroy_image(img);
    T(num_log_called == 0);
    T(sg_query_image_state(img) == SG_RESOURCESTATE_INVALID);
    sg_shutdown();
}

UTEST(sokol_gfx, alloc_destroy_sampler_is_ok) {
    setup(&(sg_desc){0});
    sg_sampler smp = sg_alloc_sampler();
    T(sg_query_sampler_state(smp) == SG_RESOURCESTATE_ALLOC);
    sg_destroy_sampler(smp);
    T(num_log_called == 0);
    T(sg_query_sampler_state(smp) == SG_RESOURCESTATE_INVALID);
    sg_shutdown();

}

UTEST(sokol_gfx, alloc_destroy_shader_is_ok) {
    setup(&(sg_desc){0});
    sg_shader shd = sg_alloc_shader();
    T(sg_query_shader_state(shd) == SG_RESOURCESTATE_ALLOC);
    sg_destroy_shader(shd);
    T(num_log_called == 0);
    T(sg_query_shader_state(shd) == SG_RESOURCESTATE_INVALID);
    sg_shutdown();
}

UTEST(sokol_gfx, alloc_destroy_pipeline_is_ok) {
    setup(&(sg_desc){0});
    sg_pipeline pip = sg_alloc_pipeline();
    T(sg_query_pipeline_state(pip) == SG_RESOURCESTATE_ALLOC);
    sg_destroy_pipeline(pip);
    T(num_log_called == 0);
    T(sg_query_pipeline_state(pip) == SG_RESOURCESTATE_INVALID);
    sg_shutdown();
}

UTEST(sokol_gfx, alloc_destroy_view_is_ok) {
    setup(&(sg_desc){0});
    sg_view view = sg_alloc_view();
    T(sg_query_view_state(view) == SG_RESOURCESTATE_ALLOC);
    sg_destroy_view(view);
    T(num_log_called == 0);
    T(sg_query_view_state(view) == SG_RESOURCESTATE_INVALID);
    sg_shutdown();
}

UTEST(sokol_gfx, make_pipeline_with_nonvalid_shader) {
    setup(&(sg_desc){
        .disable_validation = true,
    });
    sg_shader shd = sg_alloc_shader();
    T(sg_query_shader_state(shd) == SG_RESOURCESTATE_ALLOC);
    sg_pipeline pip = sg_make_pipeline(&(sg_pipeline_desc){
        .shader = shd,
        .layout = {
            .attrs[0].format = SG_VERTEXFORMAT_FLOAT3
        },
    });
    T(sg_query_pipeline_state(pip) == SG_RESOURCESTATE_FAILED);
    sg_shutdown();
}

UTEST(sokol_gfx, make_view_with_nonvalid_image) {
    setup(&(sg_desc){
        .disable_validation = true,
    });
    sg_view view = sg_make_view(&(sg_view_desc){
        .texture.image = sg_alloc_image(),
    });
    T(sg_query_view_state(view) == SG_RESOURCESTATE_FAILED);
    sg_destroy_view(view);
    T(sg_query_view_state(view) == SG_RESOURCESTATE_INVALID);
    sg_shutdown();
}

UTEST(sokol_gfx, make_buffer_validate_start_canary) {
    setup(&(sg_desc){0});
    const uint32_t data[32] = {0};
    sg_buffer buf = sg_make_buffer(&(sg_buffer_desc){
        ._start_canary = 1234,
        .data = SG_RANGE(data),
    });
    T(sg_query_buffer_state(buf) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_BUFFERDESC_CANARY);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    sg_shutdown();
}

UTEST(sokol_gfx, make_buffer_validate_end_canary) {
    setup(&(sg_desc){0});
    const uint32_t data[32] = {0};
    sg_buffer buf = sg_make_buffer(&(sg_buffer_desc){
        .data = SG_RANGE(data),
        ._end_canary = 1234,
    });
    T(sg_query_buffer_state(buf) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_BUFFERDESC_CANARY);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    sg_shutdown();
}

UTEST(sokol_gfx, make_buffer_validate_immutable_nodata) {
    setup(&(sg_desc){0});
    sg_buffer buf = sg_make_buffer(&(sg_buffer_desc){ 0 });
    T(sg_query_buffer_state(buf) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_BUFFERDESC_EXPECT_NONZERO_SIZE);
    T(log_items[1] == SG_LOGITEM_VALIDATE_BUFFERDESC_EXPECT_DATA);
    T(log_items[2] == SG_LOGITEM_VALIDATION_FAILED);
    sg_shutdown();
}

UTEST(sokol_gfx, make_buffer_validate_size_mismatch) {
    setup(&(sg_desc){0});
    const uint32_t data[16] = { 0 };
    sg_buffer buf = sg_make_buffer(&(sg_buffer_desc){
        .size = 15 * sizeof(uint32_t),
        .data = SG_RANGE(data),
    });
    T(sg_query_buffer_state(buf) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_BUFFERDESC_EXPECT_MATCHING_DATA_SIZE);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    sg_shutdown();
}

UTEST(sokol_gfx, make_buffer_validate_data_ptr_but_no_size) {
    setup(&(sg_desc){0});
    const uint32_t data[16] = {0};
    sg_buffer buf = sg_make_buffer(&(sg_buffer_desc){
        .data.ptr = data,
    });
    T(sg_query_buffer_state(buf) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_BUFFERDESC_EXPECT_NONZERO_SIZE);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    sg_shutdown();
}

UTEST(sokol_gfx, make_buffer_validate_data_ptr_but_no_data_size) {
    setup(&(sg_desc){0});
    const uint32_t data[16] = {0};
    sg_buffer buf = sg_make_buffer(&(sg_buffer_desc){
        .size = sizeof(data),
        .data.ptr = data,
    });
    T(sg_query_buffer_state(buf) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_BUFFERDESC_EXPECT_MATCHING_DATA_SIZE);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    sg_shutdown();
}

UTEST(sokol_gfx, make_buffer_validate_no_data_ptr_but_data_size) {
    setup(&(sg_desc){0});
    const uint32_t data[16] = {0};
    sg_buffer buf = sg_make_buffer(&(sg_buffer_desc){
        .usage.copy_dst = true,
        .size = sizeof(data),
        .data.size = sizeof(data),
    });
    T(sg_query_buffer_state(buf) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_BUFFERDESC_EXPECT_ZERO_DATA_SIZE);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    sg_shutdown();
}

UTEST(sokol_gfx, make_buffer_usage_write_transient_expect_no_data) {
    setup(&(sg_desc){0});
    const uint32_t data[16] = {0};
    sg_buffer buf = sg_make_buffer(&(sg_buffer_desc){
        .usage.write_transient = true,
        .data = SG_RANGE(data),
    });
    T(sg_query_buffer_state(buf) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_BUFFERDESC_WRITETRANSIENT_VS_INITIALDATA);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    sg_shutdown();
}

UTEST(sokol_gfx, make_buffer_usage_write_unsealed_expect_no_data) {
    setup(&(sg_desc){0});
    const uint32_t data[16] = {0};
    sg_buffer buf = sg_make_buffer(&(sg_buffer_desc){
        .usage.write_unsealed = true,
        .data = SG_RANGE(data),
    });
    T(sg_query_buffer_state(buf) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_BUFFERDESC_WRITEUNSEALED_VS_INITIALDATA);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    sg_shutdown();
}

// copy_dst buffers can have initial data
UTEST(sokol_gfx, make_buffer_usage_copy_dst_with_initial_data_ok) {
    setup(&(sg_desc){0});
    const uint32_t data[16] = {0};
    sg_buffer buf = sg_make_buffer(&(sg_buffer_desc){
        .usage.copy_dst = true,
        .data = SG_RANGE(data),
    });
    T(sg_query_buffer_state(buf) == SG_RESOURCESTATE_VALID);
    T(num_log_called == 0);
    sg_shutdown();
}

// copy_dst buffers can be written while unsealed
UTEST(sokol_gfx, make_buffer_usage_write_unsealed_copy_dst_ok) {
    setup(&(sg_desc){0});
    const uint32_t data[16] = {0};
    sg_buffer buf = sg_make_buffer(&(sg_buffer_desc){
        .usage = { .write_unsealed = true, .copy_dst = true },
        .size = sizeof(data),
    });
    T(sg_query_buffer_state(buf) == SG_RESOURCESTATE_UNSEALED);
    sg_write_buffer_unsealed(&(sg_write_buffer_desc){ .src.data = SG_RANGE(data), .dst.buffer = buf });
    sg_seal_buffer(buf);
    T(sg_query_buffer_state(buf) == SG_RESOURCESTATE_VALID);
    T(num_log_called == 0);
    sg_shutdown();
}

UTEST(sokol_gfx, make_buffer_usage_staging_validation) {
    setup(&(sg_desc){0});
    const uint32_t data[16] = {0};
    sg_buffer buf = sg_make_buffer(&(sg_buffer_desc){
        .usage = { .staging_buffer = true, .vertex_buffer = true, .copy_dst = true },
        .data = SG_RANGE(data),
    });
    T(sg_query_buffer_state(buf) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_BUFFERDESC_STAGING_VS_VERTEXBUFFER);
    T(log_items[1] == SG_LOGITEM_VALIDATE_BUFFERDESC_STAGING_VS_COPYDST);
    T(log_items[2] == SG_LOGITEM_VALIDATE_BUFFERDESC_STAGING_COPYSRC);
    T(log_items[3] == SG_LOGITEM_VALIDATE_BUFFERDESC_STAGING_VS_INITIALDATA);
    T(log_items[4] == SG_LOGITEM_VALIDATION_FAILED);
    sg_shutdown();
}

// buffers without initial data must be writable via write_unsealed, write_transient or copy_dst
UTEST(sokol_gfx, make_buffer_validate_expect_data) {
    setup(&(sg_desc){0});
    sg_buffer vbuf = sg_make_buffer(&(sg_buffer_desc){ .usage.vertex_buffer = true, .size = 64 });
    T(sg_query_buffer_state(vbuf) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_BUFFERDESC_EXPECT_DATA);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    reset_log_items();
    sg_buffer ibuf = sg_make_buffer(&(sg_buffer_desc){ .usage.index_buffer = true, .size = 64 });
    T(sg_query_buffer_state(ibuf) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_BUFFERDESC_EXPECT_DATA);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    reset_log_items();
    // a staging buffer without write_transient can never be filled
    sg_buffer sbuf = sg_make_buffer(&(sg_buffer_desc){ .usage = { .staging_buffer = true, .copy_src = true }, .size = 64 });
    T(sg_query_buffer_state(sbuf) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_BUFFERDESC_EXPECT_DATA);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_shutdown();
}

UTEST(sokol_gfx, make_buffer_no_data_writable_ok) {
    setup(&(sg_desc){0});
    sg_buffer unsealed = sg_make_buffer(&(sg_buffer_desc){ .usage.write_unsealed = true, .size = 64 });
    sg_buffer transient = sg_make_buffer(&(sg_buffer_desc){ .usage.write_transient = true, .size = 64 });
    sg_buffer copy_dst = sg_make_buffer(&(sg_buffer_desc){ .usage.copy_dst = true, .size = 64 });
    sg_buffer staging = sg_make_buffer(&(sg_buffer_desc){
        .usage = { .staging_buffer = true, .write_transient = true, .copy_src = true },
        .size = 64,
    });
    sg_buffer staging_index = sg_make_buffer(&(sg_buffer_desc){
        .usage = { .staging_index_buffer = true, .write_transient = true, .copy_src = true },
        .size = 64,
    });
    T(sg_query_buffer_state(unsealed) == SG_RESOURCESTATE_UNSEALED);
    T(sg_query_buffer_state(transient) == SG_RESOURCESTATE_VALID);
    T(sg_query_buffer_state(copy_dst) == SG_RESOURCESTATE_VALID);
    T(sg_query_buffer_state(staging) == SG_RESOURCESTATE_VALID);
    T(sg_query_buffer_state(staging_index) == SG_RESOURCESTATE_VALID);
    T(num_log_called == 0);
    sg_shutdown();
}

// storage buffers can be initialized by compute shaders, so they don't need data
// (the storage buffer feature itself is backend-specific, so only check for the absence of EXPECT_DATA)
UTEST(sokol_gfx, make_buffer_storage_no_data_ok) {
    setup(&(sg_desc){0});
    sg_make_buffer(&(sg_buffer_desc){ .usage.storage_buffer = true, .size = 64 });
    for (int i = 0; i < num_log_called; i++) {
        T(log_items[i] != SG_LOGITEM_VALIDATE_BUFFERDESC_EXPECT_DATA);
    }
    sg_shutdown();
}

// storage buffers can have initial data
UTEST(sokol_gfx, make_buffer_storage_with_initial_data) {
    setup(&(sg_desc){0});
    _sg.features.compute = true;
    const uint32_t data[16] = {0};
    sg_buffer buf = sg_make_buffer(&(sg_buffer_desc){
        .usage.storage_buffer = true,
        .data = SG_RANGE(data),
    });
    T(sg_query_buffer_state(buf) == SG_RESOURCESTATE_VALID);
    T(num_log_called == 0);
    sg_shutdown();
}

// storage buffers can be written while unsealed
UTEST(sokol_gfx, make_buffer_storage_write_unsealed) {
    setup(&(sg_desc){0});
    _sg.features.compute = true;
    const uint32_t data[16] = {0};
    sg_buffer buf = sg_make_buffer(&(sg_buffer_desc){
        .usage = { .storage_buffer = true, .write_unsealed = true },
        .size = sizeof(data),
    });
    T(sg_query_buffer_state(buf) == SG_RESOURCESTATE_UNSEALED);
    sg_write_buffer_unsealed(&(sg_write_buffer_desc){ .src.data = SG_RANGE(data), .dst.buffer = buf });
    sg_seal_buffer(buf);
    T(sg_query_buffer_state(buf) == SG_RESOURCESTATE_VALID);
    T(num_log_called == 0);
    sg_shutdown();
}

// the write_unsealed vs initial data rule also applies to storage buffers
UTEST(sokol_gfx, make_buffer_storage_write_unsealed_expect_no_data) {
    setup(&(sg_desc){0});
    _sg.features.compute = true;
    const uint32_t data[16] = {0};
    sg_buffer buf = sg_make_buffer(&(sg_buffer_desc){
        .usage = { .storage_buffer = true, .write_unsealed = true },
        .data = SG_RANGE(data),
    });
    T(sg_query_buffer_state(buf) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_BUFFERDESC_WRITEUNSEALED_VS_INITIALDATA);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_shutdown();
}

UTEST(sokol_gfx, make_buffer_storagebuffer_not_supported_and_size) {
    setup(&(sg_desc){0});
    const uint8_t data[10] = {0};
    sg_buffer buf = sg_make_buffer(&(sg_buffer_desc){
        .usage.storage_buffer = true,
        .data = SG_RANGE(data),
    });
    T(sg_query_buffer_state(buf) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_BUFFERDESC_STORAGEBUFFER_SUPPORTED);
    T(log_items[1] == SG_LOGITEM_VALIDATE_BUFFERDESC_STORAGEBUFFER_SIZE_MULTIPLE_4);
    T(log_items[2] == SG_LOGITEM_VALIDATION_FAILED);
    sg_shutdown();
}

// indirect buffers with initial data, usage.vertex_buffer must not be set by default
UTEST(sokol_gfx, make_buffer_indirect_with_data_ok) {
    setup(&(sg_desc){0});
    _sg.features.compute = true;
    const uint32_t args[4] = { 3, 1, 0, 0 };
    sg_buffer buf = sg_make_buffer(&(sg_buffer_desc){
        .usage.indirect_buffer = true,
        .data = SG_RANGE(args),
    });
    T(sg_query_buffer_state(buf) == SG_RESOURCESTATE_VALID);
    const sg_buffer_usage usage = sg_query_buffer_usage(buf);
    T(usage.indirect_buffer);
    T(!usage.vertex_buffer);
    T(!usage.index_buffer);
    T(!usage.storage_buffer);
    T(num_log_called == 0);
    sg_shutdown();
}

// indirect buffers can be combined with other buffer types
UTEST(sokol_gfx, make_buffer_indirect_combined_usage_ok) {
    setup(&(sg_desc){0});
    _sg.features.compute = true;
    const uint32_t args[8] = {0};
    sg_buffer buf = sg_make_buffer(&(sg_buffer_desc){
        .usage = { .indirect_buffer = true, .vertex_buffer = true, .index_buffer = true },
        .data = SG_RANGE(args),
    });
    T(sg_query_buffer_state(buf) == SG_RESOURCESTATE_VALID);
    T(sg_query_buffer_usage(buf).indirect_buffer);
    T(sg_query_buffer_usage(buf).vertex_buffer);
    T(sg_query_buffer_usage(buf).index_buffer);
    T(num_log_called == 0);
    sg_shutdown();
}

// indirect + storage buffers can be initialized by compute shaders, so they don't need data
UTEST(sokol_gfx, make_buffer_indirect_storage_no_data_ok) {
    setup(&(sg_desc){0});
    _sg.features.compute = true;
    sg_buffer buf = sg_make_buffer(&(sg_buffer_desc){
        .usage = { .indirect_buffer = true, .storage_buffer = true },
        .size = 64,
    });
    T(sg_query_buffer_state(buf) == SG_RESOURCESTATE_VALID);
    T(num_log_called == 0);
    sg_shutdown();
}

// a writable indirect buffer doesn't need data
UTEST(sokol_gfx, make_buffer_indirect_copy_dst_no_data_ok) {
    setup(&(sg_desc){0});
    _sg.features.compute = true;
    sg_buffer buf = sg_make_buffer(&(sg_buffer_desc){
        .usage = { .indirect_buffer = true, .copy_dst = true },
        .size = 64,
    });
    T(sg_query_buffer_state(buf) == SG_RESOURCESTATE_VALID);
    T(num_log_called == 0);
    sg_shutdown();
}

// an indirect-only buffer without data can't be initialized
UTEST(sokol_gfx, make_buffer_indirect_no_data_expect_data) {
    setup(&(sg_desc){0});
    _sg.features.compute = true;
    sg_buffer buf = sg_make_buffer(&(sg_buffer_desc){
        .usage.indirect_buffer = true,
        .size = 64,
    });
    T(sg_query_buffer_state(buf) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_BUFFERDESC_EXPECT_DATA);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_shutdown();
}

UTEST(sokol_gfx, make_buffer_indirectbuffer_not_supported_and_size) {
    setup(&(sg_desc){0});
    const uint8_t data[10] = {0};
    sg_buffer buf = sg_make_buffer(&(sg_buffer_desc){
        .usage.indirect_buffer = true,
        .data = SG_RANGE(data),
    });
    T(sg_query_buffer_state(buf) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_BUFFERDESC_INDIRECTBUFFER_SUPPORTED);
    T(log_items[1] == SG_LOGITEM_VALIDATE_BUFFERDESC_INDIRECTBUFFER_SIZE_MULTIPLE_4);
    T(log_items[2] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 3);
    sg_shutdown();
}

UTEST(sokol_gfx, make_image_validate_start_canary) {
    setup(&(sg_desc){0});
    const uint32_t pixels[8][8] = {0};
    sg_image img = sg_make_image(&(sg_image_desc){
        ._start_canary = 1234,
        .width = 8,
        .height = 8,
        .data = SG_RANGE(pixels),
    });
    T(sg_query_image_state(img) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_IMAGEDESC_CANARY);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    sg_shutdown();
}

UTEST(sokol_gfx, make_image_validate_end_canary) {
    setup(&(sg_desc){0});
    const uint32_t pixels[8][8] = {0};
    sg_image img = sg_make_image(&(sg_image_desc){
        .width = 8,
        .height = 8,
        .data = SG_RANGE(pixels),
        ._end_canary = 1234,
    });
    T(sg_query_image_state(img) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_IMAGEDESC_CANARY);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    sg_shutdown();
}

UTEST(sokol_gfx, make_image_zero_width_height) {
    setup(&(sg_desc){0});
    const uint32_t pixels[8][8] = {0};
    sg_image img = sg_make_image(&(sg_image_desc){
        .width = 0,
        .height = 0,
        .data = SG_RANGE(pixels),
    });
    T(sg_query_image_state(img) == SG_RESOURCESTATE_FAILED);
    // NOTE: DATA_SIZE is skipped for invalid dimensions
    T(log_items[0] == SG_LOGITEM_VALIDATE_IMAGEDESC_WIDTH);
    T(log_items[1] == SG_LOGITEM_VALIDATE_IMAGEDESC_HEIGHT);
    T(log_items[2] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 3);
    sg_shutdown();
}

UTEST(sokol_gfx, make_image_validate_msaa_no_rt) {
    setup(&(sg_desc){0});
    const uint32_t pixels[8][8] = {0};
    sg_image img = sg_make_image(&(sg_image_desc){
        .width = 8,
        .height = 8,
        .sample_count = 4,
        .data = SG_RANGE(pixels),
    });
    T(sg_query_image_state(img) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_IMAGEDESC_MSAA_BUT_NO_ATTACHMENT);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    sg_shutdown();
}

UTEST(sokol_gfx, make_image_validate_msaa_num_mipmaps) {
    setup(&(sg_desc){0});
    sg_image img = sg_make_image(&(sg_image_desc){
        .usage.color_attachment = true,
        .width = 64,
        .height = 64,
        .sample_count = 4,
        .num_mipmaps = 2,
    });
    T(sg_query_image_state(img) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_IMAGEDESC_ATTACHMENT_MSAA_NUM_MIPMAPS);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    sg_shutdown();
}

UTEST(sokol_gfx, make_image_validate_msaa_3d_image) {
    setup(&(sg_desc){0});
    sg_image img = sg_make_image(&(sg_image_desc){
        .usage.color_attachment = true,
        .type = SG_IMAGETYPE_3D,
        .width = 32,
        .height = 32,
        .num_slices = 32,
        .sample_count = 4,
    });
    T(sg_query_image_state(img) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_IMAGEDESC_ATTACHMENT_MSAA_3D_IMAGE);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    sg_shutdown();
}

UTEST(sokol_gfx, make_image_validate_depth_3d_image_with_depth_format) {
    setup(&(sg_desc){0});
    sg_image img = sg_make_image(&(sg_image_desc){
        .usage.depth_stencil_attachment = true,
        .type = SG_IMAGETYPE_3D,
        .width = 8,
        .height = 8,
        .num_slices = 8,
        .pixel_format = SG_PIXELFORMAT_DEPTH,
    });
    T(sg_query_image_state(img) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_IMAGEDESC_DEPTHFORMAT_3D_IMAGE);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    sg_shutdown();
}

UTEST(sokol_gfx, make_image_validate_copy_dst_depth_3d_image) {
    setup(&(sg_desc){0});
    sg_image img = sg_make_image(&(sg_image_desc){
        .usage.copy_dst = true,
        .type = SG_IMAGETYPE_3D,
        .width = 8,
        .height = 8,
        .num_slices = 8,
        .pixel_format = SG_PIXELFORMAT_DEPTH,
    });
    T(sg_query_image_state(img) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_IMAGEDESC_DEPTHFORMAT_3D_IMAGE);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    sg_shutdown();
}

UTEST(sokol_gfx, make_image_depth_format_copy_dst_ok) {
    setup(&(sg_desc){0});
    sg_image img0 = sg_make_image(&(sg_image_desc){
        .usage.copy_dst = true,
        .width = 8,
        .height = 8,
        .pixel_format = SG_PIXELFORMAT_DEPTH,
    });
    sg_image img1 = sg_make_image(&(sg_image_desc){
        .usage.copy_dst = true,
        .width = 8,
        .height = 8,
        .pixel_format = SG_PIXELFORMAT_DEPTH_STENCIL,
    });
    T(sg_query_image_state(img0) == SG_RESOURCESTATE_VALID);
    T(sg_query_image_state(img1) == SG_RESOURCESTATE_VALID);
    T(num_log_called == 0);
    sg_shutdown();
}

UTEST(sokol_gfx, make_image_validate_depth_format_vs_initial_data) {
    setup(&(sg_desc){0});
    const uint32_t pixels[8][8] = {0};
    sg_image img = sg_make_image(&(sg_image_desc){
        .usage.copy_dst = true,
        .width = 8,
        .height = 8,
        .pixel_format = SG_PIXELFORMAT_DEPTH,
        .data = SG_RANGE(pixels),
    });
    T(sg_query_image_state(img) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_IMAGEDESC_DEPTHFORMAT_VS_INITIALDATA);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_shutdown();
}

UTEST(sokol_gfx, make_image_validate_depth_format_vs_write_unsealed) {
    setup(&(sg_desc){0});
    sg_image img = sg_make_image(&(sg_image_desc){
        .usage = {
            .write_unsealed = true,
            .copy_dst = true,
        },
        .width = 8,
        .height = 8,
        .pixel_format = SG_PIXELFORMAT_DEPTH,
    });
    T(sg_query_image_state(img) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_IMAGEDESC_DEPTHFORMAT_VS_WRITEUNSEALED);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_shutdown();
}

UTEST(sokol_gfx, make_image_validate_depth_format_attachment_or_copy_dst) {
    setup(&(sg_desc){0});
    sg_image img = sg_make_image(&(sg_image_desc){
        .width = 8,
        .height = 8,
        .pixel_format = SG_PIXELFORMAT_DEPTH,
    });
    T(sg_query_image_state(img) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_IMAGEDESC_DEPTHFORMAT_ATTACHMENT_OR_COPYDST);
    T(log_items[1] == SG_LOGITEM_VALIDATE_IMAGEDESC_INITIAL_DATA_REQUIRED);
    T(log_items[2] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 3);
    sg_shutdown();
}

UTEST(sokol_gfx, make_image_validate_msaa_vs_copy_src) {
    setup(&(sg_desc){0});
    sg_image img = sg_make_image(&(sg_image_desc){
        .usage = { .color_attachment = true, .copy_src = true },
        .width = 8,
        .height = 8,
        .sample_count = 4,
    });
    T(sg_query_image_state(img) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_IMAGEDESC_ATTACHMENT_MSAA_VS_COPY);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    // also for depth-stencil attachments
    reset_log_items();
    img = sg_make_image(&(sg_image_desc){
        .usage = { .depth_stencil_attachment = true, .copy_src = true },
        .width = 8,
        .height = 8,
        .pixel_format = SG_PIXELFORMAT_DEPTH_STENCIL,
        .sample_count = 4,
    });
    T(sg_query_image_state(img) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_IMAGEDESC_ATTACHMENT_MSAA_VS_COPY);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    // non-MSAA attachments can have copy_src
    reset_log_items();
    img = sg_make_image(&(sg_image_desc){
        .usage = { .color_attachment = true, .copy_src = true },
        .width = 8,
        .height = 8,
        .sample_count = 1,
    });
    T(sg_query_image_state(img) == SG_RESOURCESTATE_VALID);
    T(num_log_called == 0);
    sg_shutdown();
}

UTEST(sokol_gfx, make_image_validate_msaa_vs_copy_dst) {
    setup(&(sg_desc){0});
    sg_image img = sg_make_image(&(sg_image_desc){
        .usage = { .color_attachment = true, .copy_dst = true },
        .width = 8,
        .height = 8,
        .sample_count = 4,
    });
    T(sg_query_image_state(img) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_IMAGEDESC_ANY_ATTACHMENT_VS_COPYDST);
    T(log_items[1] == SG_LOGITEM_VALIDATE_IMAGEDESC_ATTACHMENT_MSAA_VS_COPY);
    T(log_items[2] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 3);
    sg_shutdown();
}

UTEST(sokol_gfx, make_image_validate_attachment_vs_copy_dst) {
    setup(&(sg_desc){0});
    sg_image img = sg_make_image(&(sg_image_desc){
        .usage = {
            .color_attachment = true,
            .copy_dst = true,
        },
        .width = 8,
        .height = 8,
    });
    T(sg_query_image_state(img) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_IMAGEDESC_ANY_ATTACHMENT_VS_COPYDST);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_shutdown();
}

UTEST(sokol_gfx, make_image_validate_attachment_vs_write_unsealed) {
    setup(&(sg_desc){0});
    sg_image img = sg_make_image(&(sg_image_desc){
        .usage = {
            .resolve_attachment = true,
            .write_unsealed = true,
        },
        .width = 8,
        .height = 8,
    });
    T(sg_query_image_state(img) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_IMAGEDESC_ANY_ATTACHMENT_VS_WRITEUNSEALED);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_shutdown();
}

UTEST(sokol_gfx, make_image_validate_attachment_vs_write_transient) {
    setup(&(sg_desc){0});
    sg_image img = sg_make_image(&(sg_image_desc){
        .usage = {
            .depth_stencil_attachment = true,
            .write_transient = true,
        },
        .width = 8,
        .height = 8,
        .pixel_format = SG_PIXELFORMAT_DEPTH,
    });
    T(sg_query_image_state(img) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_IMAGEDESC_ANY_ATTACHMENT_VS_WRITETRANSIENT);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_shutdown();
}

UTEST(sokol_gfx, make_image_validate_attachment_vs_initial_data) {
    setup(&(sg_desc){0});
    const uint32_t pixels[8][8] = {0};
    sg_image img = sg_make_image(&(sg_image_desc){
        .usage.color_attachment = true,
        .width = 8,
        .height = 8,
        .data = SG_RANGE(pixels),
    });
    T(sg_query_image_state(img) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_IMAGEDESC_ANY_ATTACHMENT_VS_INITIALDATA);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_shutdown();
}

UTEST(sokol_gfx, make_image_validate_attachment_pixelformat) {
    setup(&(sg_desc){0});
    // compressed formats are not renderable in the dummy backend
    sg_image img = sg_make_image(&(sg_image_desc){
        .usage.color_attachment = true,
        .width = 8,
        .height = 8,
        .pixel_format = SG_PIXELFORMAT_BC1_RGBA,
    });
    T(sg_query_image_state(img) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_IMAGEDESC_ATTACHMENT_PIXELFORMAT);
    T(log_items[1] == SG_LOGITEM_VALIDATE_IMAGEDESC_COLOR_ATTACHMENT_PIXELFORMAT);
    T(log_items[2] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 3);
    sg_shutdown();
}

UTEST(sokol_gfx, make_image_validate_color_attachment_pixelformat) {
    setup(&(sg_desc){0});
    sg_image img = sg_make_image(&(sg_image_desc){
        .usage.color_attachment = true,
        .width = 8,
        .height = 8,
        .pixel_format = SG_PIXELFORMAT_DEPTH,
    });
    T(sg_query_image_state(img) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_IMAGEDESC_COLOR_ATTACHMENT_PIXELFORMAT);
    T(log_items[1] == SG_LOGITEM_VALIDATE_IMAGEDESC_DEPTHFORMAT_ATTACHMENT_OR_COPYDST);
    T(log_items[2] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 3);
    sg_shutdown();
}

UTEST(sokol_gfx, make_image_validate_color_attachment_vs_depth_stencil_attachment) {
    setup(&(sg_desc){0});
    sg_image img = sg_make_image(&(sg_image_desc){
        .usage = {
            .color_attachment = true,
            .depth_stencil_attachment = true,
        },
        .width = 8,
        .height = 8,
    });
    T(sg_query_image_state(img) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_IMAGEDESC_COLOR_ATTACHMENT_VS_DEPTHSTENCIL_ATTACHMENT);
    T(log_items[1] == SG_LOGITEM_VALIDATE_IMAGEDESC_DEPTHSTENCIL_ATTACHMENT_PIXELFORMAT);
    T(log_items[2] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 3);
    sg_shutdown();
}

UTEST(sokol_gfx, make_image_validate_resolve_attachment_vs_depth_stencil_attachment) {
    setup(&(sg_desc){0});
    sg_image img = sg_make_image(&(sg_image_desc){
        .usage = {
            .resolve_attachment = true,
            .depth_stencil_attachment = true,
        },
        .width = 8,
        .height = 8,
        .pixel_format = SG_PIXELFORMAT_DEPTH,
    });
    T(sg_query_image_state(img) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_IMAGEDESC_RESOLVE_ATTACHMENT_VS_DEPTHSTENCIL_ATTACHMENT);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_shutdown();
}

UTEST(sokol_gfx, make_image_validate_resolve_attachment_expect_no_msaa) {
    setup(&(sg_desc){0});
    sg_image img = sg_make_image(&(sg_image_desc){
        .usage.resolve_attachment = true,
        .width = 8,
        .height = 8,
        .sample_count = 4,
    });
    T(sg_query_image_state(img) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_IMAGEDESC_RESOLVE_ATTACHMENT_EXPECT_NO_MSAA);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_shutdown();
}

UTEST(sokol_gfx, make_image_validate_depth_stencil_attachment_pixelformat) {
    setup(&(sg_desc){0});
    sg_image img = sg_make_image(&(sg_image_desc){
        .usage.depth_stencil_attachment = true,
        .width = 8,
        .height = 8,
        .pixel_format = SG_PIXELFORMAT_RGBA8,
    });
    T(sg_query_image_state(img) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_IMAGEDESC_DEPTHSTENCIL_ATTACHMENT_PIXELFORMAT);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_shutdown();
}

UTEST(sokol_gfx, make_image_validate_depth_stencil_attachment_vs_storage_image) {
    setup(&(sg_desc){0});
    // dummy backend has no storage image formats
    _sg.formats[SG_PIXELFORMAT_DEPTH].write = true;
    sg_image img = sg_make_image(&(sg_image_desc){
        .usage = {
            .depth_stencil_attachment = true,
            .storage_image = true,
        },
        .width = 8,
        .height = 8,
        .pixel_format = SG_PIXELFORMAT_DEPTH,
    });
    T(sg_query_image_state(img) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_IMAGEDESC_DEPTHSTENCIL_ATTACHMENT_VS_STORAGEIMAGE);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_shutdown();
}

// storage images can have initial data
UTEST(sokol_gfx, make_image_storage_image_with_initial_data) {
    setup(&(sg_desc){0});
    _sg.formats[SG_PIXELFORMAT_RGBA8].write = true;
    const uint32_t pixels[8][8] = {0};
    sg_image img = sg_make_image(&(sg_image_desc){
        .usage.storage_image = true,
        .width = 8,
        .height = 8,
        .data = SG_RANGE(pixels),
    });
    T(sg_query_image_state(img) == SG_RESOURCESTATE_VALID);
    T(num_log_called == 0);
    sg_shutdown();
}

// storage images can be written while unsealed
UTEST(sokol_gfx, make_image_storage_image_write_unsealed) {
    setup(&(sg_desc){0});
    _sg.formats[SG_PIXELFORMAT_RGBA8].write = true;
    const uint32_t pixels[8][8] = {0};
    sg_image img = sg_make_image(&(sg_image_desc){
        .usage = { .storage_image = true, .write_unsealed = true },
        .width = 8,
        .height = 8,
    });
    T(sg_query_image_state(img) == SG_RESOURCESTATE_UNSEALED);
    sg_write_image_unsealed(&(sg_write_image_desc){ .src.data = SG_RANGE(pixels), .dst.image = img });
    sg_seal_image(img);
    T(sg_query_image_state(img) == SG_RESOURCESTATE_VALID);
    T(num_log_called == 0);
    sg_shutdown();
}

UTEST(sokol_gfx, make_image_validate_storage_image_vs_write_transient) {
    setup(&(sg_desc){0});
    _sg.formats[SG_PIXELFORMAT_RGBA8].write = true;
    sg_image img = sg_make_image(&(sg_image_desc){
        .usage = {
            .storage_image = true,
            .write_transient = true,
        },
        .width = 8,
        .height = 8,
    });
    T(sg_query_image_state(img) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_IMAGEDESC_STORAGEIMAGE_VS_WRITETRANSIENT);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_shutdown();
}

UTEST(sokol_gfx, make_image_validate_write_unsealed_vs_write_transient) {
    setup(&(sg_desc){0});
    sg_image img = sg_make_image(&(sg_image_desc){
        .usage = {
            .write_unsealed = true,
            .write_transient = true,
        },
        .width = 8,
        .height = 8,
    });
    T(sg_query_image_state(img) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_IMAGEDESC_WRITEUNSEALED_VS_WRITETRANSIENT);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_shutdown();
}

// copy_dst images can be written while unsealed
UTEST(sokol_gfx, make_image_write_unsealed_copy_dst_ok) {
    setup(&(sg_desc){0});
    const uint32_t pixels[8][8] = {0};
    sg_image img = sg_make_image(&(sg_image_desc){
        .usage = {
            .write_unsealed = true,
            .copy_dst = true,
        },
        .width = 8,
        .height = 8,
    });
    T(sg_query_image_state(img) == SG_RESOURCESTATE_UNSEALED);
    sg_write_image_unsealed(&(sg_write_image_desc){ .src.data = SG_RANGE(pixels), .dst.image = img });
    sg_seal_image(img);
    T(sg_query_image_state(img) == SG_RESOURCESTATE_VALID);
    T(num_log_called == 0);
    sg_shutdown();
}

UTEST(sokol_gfx, make_image_validate_write_unsealed_vs_initial_data) {
    setup(&(sg_desc){0});
    const uint32_t pixels[8][8] = {0};
    sg_image img = sg_make_image(&(sg_image_desc){
        .usage.write_unsealed = true,
        .width = 8,
        .height = 8,
        .data = SG_RANGE(pixels),
    });
    T(sg_query_image_state(img) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_IMAGEDESC_WRITEUNSEALED_VS_INITIALDATA);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_shutdown();
}

UTEST(sokol_gfx, make_image_validate_write_transient_vs_copy_dst) {
    setup(&(sg_desc){0});
    sg_image img = sg_make_image(&(sg_image_desc){
        .usage = {
            .write_transient = true,
            .copy_dst = true,
        },
        .width = 8,
        .height = 8,
    });
    T(sg_query_image_state(img) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_IMAGEDESC_WRITETRANSIENT_VS_COPYDST);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_shutdown();
}

UTEST(sokol_gfx, make_image_validate_write_transient_vs_initial_data) {
    setup(&(sg_desc){0});
    const uint32_t pixels[8][8] = {0};
    sg_image img = sg_make_image(&(sg_image_desc){
        .usage.write_transient = true,
        .width = 8,
        .height = 8,
        .data = SG_RANGE(pixels),
    });
    T(sg_query_image_state(img) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_IMAGEDESC_WRITETRANSIENT_VS_INITIALDATA);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_shutdown();
}

// copy_dst images can have initial data
UTEST(sokol_gfx, make_image_copy_dst_with_initial_data_ok) {
    setup(&(sg_desc){0});
    const uint32_t pixels[8][8] = {0};
    sg_image img = sg_make_image(&(sg_image_desc){
        .usage.copy_dst = true,
        .width = 8,
        .height = 8,
        .data = SG_RANGE(pixels),
    });
    T(sg_query_image_state(img) == SG_RESOURCESTATE_VALID);
    T(num_log_called == 0);
    sg_shutdown();
}

UTEST(sokol_gfx, make_image_validate_injected_expect_no_data) {
    setup(&(sg_desc){0});
    uint32_t pixels[8][8] = {0};
    sg_image img = sg_make_image(&(sg_image_desc){
        .width = 8,
        .height = 8,
        .data = SG_RANGE(pixels),
        .gl_texture = 1,
    });
    T(sg_query_image_state(img) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_IMAGEDESC_INJECTED_EXPECT_NO_DATA);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_shutdown();
}

UTEST(sokol_gfx, make_image_compressed_writable) {
    setup(&(sg_desc){0});
    // compressed images can be copy-dst or write-transient
    sg_image img0 = sg_make_image(&(sg_image_desc){
        .usage.copy_dst = true,
        .width = 8,
        .height = 8,
        .pixel_format = SG_PIXELFORMAT_BC1_RGBA,
    });
    sg_image img1 = sg_make_image(&(sg_image_desc){
        .usage.write_transient = true,
        .width = 8,
        .height = 8,
        .pixel_format = SG_PIXELFORMAT_BC1_RGBA,
    });
    T(sg_query_image_state(img0) == SG_RESOURCESTATE_VALID);
    T(sg_query_image_state(img1) == SG_RESOURCESTATE_VALID);
    T(num_log_called == 0);
    sg_shutdown();
}

UTEST(sokol_gfx, make_image_validate_initial_data_required) {
    setup(&(sg_desc){0});
    sg_image img = sg_make_image(&(sg_image_desc){
        .width = 8,
        .height = 8,
    });
    T(sg_query_image_state(img) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_IMAGEDESC_INITIAL_DATA_REQUIRED);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_shutdown();
}

UTEST(sokol_gfx, make_image_validate_no_data_but_size_set) {
    setup(&(sg_desc){0});
    sg_image img = sg_make_image(&(sg_image_desc){
        .width = 8,
        .height = 8,
        .data.size = 8 * 8 * 4,
    });
    T(sg_query_image_state(img) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_IMAGEDESC_NO_DATA_BUT_SIZE_SET);
    T(log_items[1] == SG_LOGITEM_VALIDATE_IMAGEDESC_INITIAL_DATA_REQUIRED);
    T(log_items[2] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 3);
    sg_shutdown();
}

UTEST(sokol_gfx, make_image_validate_data_size) {
    setup(&(sg_desc){0});
    uint32_t pixels[4][4] = {0};
    sg_image img = sg_make_image(&(sg_image_desc){
        .width = 8,
        .height = 8,
        .data = SG_RANGE(pixels),
    });
    T(sg_query_image_state(img) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_IMAGEDESC_DATA_SIZE);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_shutdown();
}

UTEST(sokol_gfx, make_image_data_size_mipmaps_ok) {
    setup(&(sg_desc){0});
    // all mips tightly packed: 8x8 + 4x4 + 2x2 + 1x1
    uint32_t pixels[8*8 + 4*4 + 2*2 + 1*1] = {0};
    sg_image img = sg_make_image(&(sg_image_desc){
        .width = 8,
        .height = 8,
        .num_mipmaps = 4,
        .data = SG_RANGE(pixels),
    });
    T(sg_query_image_state(img) == SG_RESOURCESTATE_VALID);
    T(num_log_called == 0);
    sg_shutdown();
}

UTEST(sokol_gfx, make_image_validate_missing_mipdata) {
    setup(&(sg_desc){0});
    // last mip is missing
    uint32_t pixels[8*8 + 4*4 + 2*2] = {0};
    sg_image img = sg_make_image(&(sg_image_desc){
        .width = 8,
        .height = 8,
        .num_mipmaps = 4,
        .data = SG_RANGE(pixels),
    });
    T(sg_query_image_state(img) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_IMAGEDESC_DATA_SIZE);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_shutdown();
}

UTEST(sokol_gfx, make_image_data_size_array_ok) {
    setup(&(sg_desc){0});
    // array layers do not shrink with mip levels
    uint32_t pixels[(8*8 + 4*4) * 3] = {0};
    sg_image img = sg_make_image(&(sg_image_desc){
        .type = SG_IMAGETYPE_ARRAY,
        .width = 8,
        .height = 8,
        .num_slices = 3,
        .num_mipmaps = 2,
        .data = SG_RANGE(pixels),
    });
    T(sg_query_image_state(img) == SG_RESOURCESTATE_VALID);
    T(num_log_called == 0);
    sg_shutdown();
}

UTEST(sokol_gfx, make_image_validate_data_size_array) {
    setup(&(sg_desc){0});
    // data for only one array layer
    uint32_t pixels[8*8 + 4*4] = {0};
    sg_image img = sg_make_image(&(sg_image_desc){
        .type = SG_IMAGETYPE_ARRAY,
        .width = 8,
        .height = 8,
        .num_slices = 3,
        .num_mipmaps = 2,
        .data = SG_RANGE(pixels),
    });
    T(sg_query_image_state(img) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_IMAGEDESC_DATA_SIZE);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_shutdown();
}

UTEST(sokol_gfx, make_image_data_size_cube_ok) {
    setup(&(sg_desc){0});
    uint32_t pixels[8*8*6] = {0};
    sg_image img = sg_make_image(&(sg_image_desc){
        .type = SG_IMAGETYPE_CUBE,
        .width = 8,
        .height = 8,
        .num_slices = 6,
        .data = SG_RANGE(pixels),
    });
    T(sg_query_image_state(img) == SG_RESOURCESTATE_VALID);
    T(num_log_called == 0);
    sg_shutdown();
}

UTEST(sokol_gfx, make_image_data_size_3d_ok) {
    setup(&(sg_desc){0});
    // 3D depth shrinks with mip levels: 8x8x8 + 4x4x4 + 2x2x2 + 1x1x1
    uint32_t pixels[8*8*8 + 4*4*4 + 2*2*2 + 1*1*1] = {0};
    sg_image img = sg_make_image(&(sg_image_desc){
        .type = SG_IMAGETYPE_3D,
        .width = 8,
        .height = 8,
        .num_slices = 8,
        .num_mipmaps = 4,
        .data = SG_RANGE(pixels),
    });
    T(sg_query_image_state(img) == SG_RESOURCESTATE_VALID);
    T(num_log_called == 0);
    sg_shutdown();
}

UTEST(sokol_gfx, make_image_validate_data_size_3d) {
    setup(&(sg_desc){0});
    // wrong: depth does not shrink like array layers
    uint32_t pixels[(8*8 + 4*4 + 2*2 + 1*1) * 8] = {0};
    sg_image img = sg_make_image(&(sg_image_desc){
        .type = SG_IMAGETYPE_3D,
        .width = 8,
        .height = 8,
        .num_slices = 8,
        .num_mipmaps = 4,
        .data = SG_RANGE(pixels),
    });
    T(sg_query_image_state(img) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_IMAGEDESC_DATA_SIZE);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_shutdown();
}

UTEST(sokol_gfx, make_image_data_size_compressed_ok) {
    setup(&(sg_desc){0});
    // BC1: 8 bytes per 4x4 block, small mips use one block
    uint8_t pixels[(2*2 + 1 + 1 + 1) * 8] = {0};
    sg_image img = sg_make_image(&(sg_image_desc){
        .width = 8,
        .height = 8,
        .num_mipmaps = 4,
        .pixel_format = SG_PIXELFORMAT_BC1_RGBA,
        .data = SG_RANGE(pixels),
    });
    T(sg_query_image_state(img) == SG_RESOURCESTATE_VALID);
    T(num_log_called == 0);
    sg_shutdown();
}

UTEST(sokol_gfx, make_sampler_validate_start_canary) {
    setup(&(sg_desc){0});
    sg_sampler smp = sg_make_sampler(&(sg_sampler_desc){
        ._start_canary = 1234,
    });
    T(sg_query_sampler_state(smp) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_SAMPLERDESC_CANARY);
    sg_shutdown();
}

UTEST(sokol_gfx, make_sampler_validate_anistropic_requires_linear_filtering) {
    setup(&(sg_desc){0});
    sg_sampler smp;

    smp = sg_make_sampler(&(sg_sampler_desc){
        .max_anisotropy = 2,
        .min_filter = SG_FILTER_LINEAR,
        .mag_filter = SG_FILTER_LINEAR,
        .mipmap_filter = SG_FILTER_NEAREST,
    });
    T(sg_query_sampler_state(smp) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_SAMPLERDESC_ANISTROPIC_REQUIRES_LINEAR_FILTERING);

    reset_log_items();
    smp = sg_make_sampler(&(sg_sampler_desc){
        .max_anisotropy = 2,
        .min_filter = SG_FILTER_LINEAR,
        .mag_filter = SG_FILTER_LINEAR,
        .mipmap_filter = SG_FILTER_NEAREST,
    });
    T(sg_query_sampler_state(smp) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_SAMPLERDESC_ANISTROPIC_REQUIRES_LINEAR_FILTERING);

    reset_log_items();
    smp = sg_make_sampler(&(sg_sampler_desc){
        .max_anisotropy = 2,
        .min_filter = SG_FILTER_NEAREST,
        .mag_filter = SG_FILTER_LINEAR,
        .mipmap_filter = SG_FILTER_LINEAR,
    });
    T(sg_query_sampler_state(smp) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_SAMPLERDESC_ANISTROPIC_REQUIRES_LINEAR_FILTERING);

    reset_log_items();
    smp = sg_make_sampler(&(sg_sampler_desc){
        .max_anisotropy = 2,
        .min_filter = SG_FILTER_LINEAR,
        .mag_filter = SG_FILTER_NEAREST,
        .mipmap_filter = SG_FILTER_LINEAR,
    });
    T(sg_query_sampler_state(smp) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_SAMPLERDESC_ANISTROPIC_REQUIRES_LINEAR_FILTERING);

    reset_log_items();
    smp = sg_make_sampler(&(sg_sampler_desc){
        .max_anisotropy = 2,
        .min_filter = SG_FILTER_LINEAR,
        .mag_filter = SG_FILTER_LINEAR,
        .mipmap_filter = SG_FILTER_LINEAR,
    });
    T(sg_query_sampler_state(smp) == SG_RESOURCESTATE_VALID);

    sg_shutdown();
}

UTEST(sokol_gfx, make_pipeline_depth_only) {
    setup(&(sg_desc){0});
    // a NONE color format in colors[0] selects depth-only rendering, the desc
    // defaults then force color_count to zero, which must pass validation
    sg_pipeline pip = sg_make_pipeline(&(sg_pipeline_desc){
        .shader = create_shader(),
        .colors[0].pixel_format = SG_PIXELFORMAT_NONE,
        .depth = {
            .pixel_format = SG_PIXELFORMAT_DEPTH,
            .write_enabled = true,
            .compare = SG_COMPAREFUNC_LESS_EQUAL,
        },
    });
    T(sg_query_pipeline_state(pip) == SG_RESOURCESTATE_VALID);
    T(sg_query_pipeline_desc(pip).color_count == 0);
    T(num_log_called == 0);
    sg_shutdown();
}

UTEST(sokol_gfx, make_pipeline_validate_color_count) {
    setup(&(sg_desc){0});
    sg_shader shd = create_shader();
    sg_pipeline pip;

    // a negative color count is rejected
    pip = sg_make_pipeline(&(sg_pipeline_desc){
        .shader = shd,
        .color_count = -1,
    });
    T(sg_query_pipeline_state(pip) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_PIPELINEDESC_COLOR_COUNT);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);

    // the maximum color count is valid
    reset_log_items();
    pip = sg_make_pipeline(&(sg_pipeline_desc){
        .shader = shd,
        .color_count = SG_MAX_COLOR_ATTACHMENTS,
    });
    T(sg_query_pipeline_state(pip) == SG_RESOURCESTATE_VALID);
    T(sg_query_pipeline_desc(pip).color_count == SG_MAX_COLOR_ATTACHMENTS);
    T(num_log_called == 0);

    // too many color attachments are clamped by the desc defaults, not rejected
    reset_log_items();
    pip = sg_make_pipeline(&(sg_pipeline_desc){
        .shader = shd,
        .color_count = SG_MAX_COLOR_ATTACHMENTS + 1,
    });
    T(sg_query_pipeline_state(pip) == SG_RESOURCESTATE_VALID);
    T(sg_query_pipeline_desc(pip).color_count == SG_MAX_COLOR_ATTACHMENTS);
    T(num_log_called == 0);

    sg_shutdown();
}

UTEST(sokol_gfx, make_view_validate_start_canary) {
    setup(&(sg_desc){0});
    sg_view view = sg_make_view(&(sg_view_desc){
        ._start_canary = 1234,
        .color_attachment.image = sg_make_image(&(sg_image_desc){
            .usage.color_attachment = true,
            .width = 64,
            .height = 64,
        }),
    });
    T(sg_query_view_state(view) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_VIEWDESC_CANARY);
    sg_shutdown();
}

UTEST(sokol_gfx, make_view_validate_end_canary) {
    setup(&(sg_desc){0});
    sg_view atts = sg_make_view(&(sg_view_desc){
        .color_attachment.image = sg_make_image(&(sg_image_desc){
            .usage.color_attachment = true,
            .width = 64,
            .height = 64,
        }),
        ._end_canary = 1234,
    });
    T(sg_query_view_state(atts) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_VIEWDESC_CANARY);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    sg_shutdown();
}

UTEST(sokol_gfx, make_view_validate_image) {
    setup(&(sg_desc){0});
    const sg_image img = sg_make_image(&(sg_image_desc){
        .usage.color_attachment = true,
        .width = 64,
        .height = 65
    });
    sg_destroy_image(img);
    const sg_view view = sg_make_view(&(sg_view_desc){
        .color_attachment.image = img,
    });
    T(sg_query_view_state(view) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_VIEWDESC_RESOURCE_ALIVE);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    sg_shutdown();
}

UTEST(sokol_gfx, make_view_validate_miplevel) {
    setup(&(sg_desc){0});
    const sg_image img = sg_make_image(&(sg_image_desc){
        .usage.color_attachment = 4,
        .width = 16,
        .height = 16,
        .num_mipmaps = 4,
    });
    const sg_view view = sg_make_view(&(sg_view_desc){
        .color_attachment = { .image = img, .mip_level = 4 }
    });
    T(sg_query_view_state(view) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_VIEWDESC_IMAGE_MIPLEVEL);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    sg_shutdown();
}

UTEST(sokol_gfx, make_view_validate_face) {
    setup(&(sg_desc){0});
    const sg_image img = sg_make_image(&(sg_image_desc){
        .usage.color_attachment = true,
        .type = SG_IMAGETYPE_CUBE,
        .width = 64,
        .height = 64,
    });
    const sg_view view = sg_make_view(&(sg_view_desc){
        .color_attachment = { .image = img, .slice = 6 }
    });
    T(sg_query_view_state(view) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_VIEWDESC_IMAGE_CUBEMAP_SLICE);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    sg_shutdown();
}

UTEST(sokol_gfx, make_view_validate_array_slice) {
    setup(&(sg_desc){0});
    const sg_image img = sg_make_image(&(sg_image_desc){
        .usage.color_attachment = true,
        .type = SG_IMAGETYPE_ARRAY,
        .width = 64,
        .height = 64,
        .num_slices = 4,
    });
    const sg_view view = sg_make_view(&(sg_view_desc){
        .color_attachment = { .image = img, .slice = 5 },
    });
    T(sg_query_view_state(view) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_VIEWDESC_IMAGE_ARRAY_SLICE);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    sg_shutdown();
}

UTEST(sokol_gfx, make_view_validate_3dslice) {
    setup(&(sg_desc){0});
    const sg_image img = sg_make_image(&(sg_image_desc){
        .usage.color_attachment = true,
        .type = SG_IMAGETYPE_3D,
        .width = 64,
        .height = 64,
        .num_slices = 4,
    });
    const sg_view view = sg_make_view(&(sg_view_desc){
        .color_attachment = { .image = img, .slice = 5 },
    });
    T(sg_query_view_state(view) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_VIEWDESC_IMAGE_3D_SLICE);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    sg_shutdown();
}

UTEST(sokol_gfx, make_view_validate_image_no_usage) {
    setup(&(sg_desc){0});
    const sg_image img = sg_make_image(&(sg_image_desc){
        .usage.copy_dst = true,
        .width = 8,
        .height = 8,
    });
    const sg_view view = sg_make_view(&(sg_view_desc){
        .color_attachment.image = img,
    });
    T(sg_query_view_state(view) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_VIEWDESC_COLORATTACHMENT_USAGE);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    sg_shutdown();
}

UTEST(sokol_gfx, query_pixelformat_bytesperpixel) {
    setup(&(sg_desc){0});
    T(sg_query_pixelformat(SG_PIXELFORMAT_R8).bytes_per_pixel == 1);
    T(sg_query_pixelformat(SG_PIXELFORMAT_R8SN).bytes_per_pixel == 1);
    T(sg_query_pixelformat(SG_PIXELFORMAT_R8UI).bytes_per_pixel == 1);
    T(sg_query_pixelformat(SG_PIXELFORMAT_R8SI).bytes_per_pixel == 1);
    T(sg_query_pixelformat(SG_PIXELFORMAT_R16).bytes_per_pixel == 2);
    T(sg_query_pixelformat(SG_PIXELFORMAT_R16SN).bytes_per_pixel == 2);
    T(sg_query_pixelformat(SG_PIXELFORMAT_R16UI).bytes_per_pixel == 2);
    T(sg_query_pixelformat(SG_PIXELFORMAT_R16SI).bytes_per_pixel == 2);
    T(sg_query_pixelformat(SG_PIXELFORMAT_R16F).bytes_per_pixel == 2);
    T(sg_query_pixelformat(SG_PIXELFORMAT_RG8).bytes_per_pixel == 2);
    T(sg_query_pixelformat(SG_PIXELFORMAT_RG8SN).bytes_per_pixel == 2);
    T(sg_query_pixelformat(SG_PIXELFORMAT_RG8UI).bytes_per_pixel == 2);
    T(sg_query_pixelformat(SG_PIXELFORMAT_RG8SI).bytes_per_pixel == 2);
    T(sg_query_pixelformat(SG_PIXELFORMAT_R32UI).bytes_per_pixel == 4);
    T(sg_query_pixelformat(SG_PIXELFORMAT_R32SI).bytes_per_pixel == 4);
    T(sg_query_pixelformat(SG_PIXELFORMAT_R32F).bytes_per_pixel == 4);
    T(sg_query_pixelformat(SG_PIXELFORMAT_RG16).bytes_per_pixel == 4);
    T(sg_query_pixelformat(SG_PIXELFORMAT_RG16SN).bytes_per_pixel == 4);
    T(sg_query_pixelformat(SG_PIXELFORMAT_RG16UI).bytes_per_pixel == 4);
    T(sg_query_pixelformat(SG_PIXELFORMAT_RG16SI).bytes_per_pixel == 4);
    T(sg_query_pixelformat(SG_PIXELFORMAT_RG16F).bytes_per_pixel == 4);
    T(sg_query_pixelformat(SG_PIXELFORMAT_RGBA8).bytes_per_pixel == 4);
    T(sg_query_pixelformat(SG_PIXELFORMAT_SRGB8A8).bytes_per_pixel == 4);
    T(sg_query_pixelformat(SG_PIXELFORMAT_RGBA8SN).bytes_per_pixel == 4);
    T(sg_query_pixelformat(SG_PIXELFORMAT_RGBA8UI).bytes_per_pixel == 4);
    T(sg_query_pixelformat(SG_PIXELFORMAT_RGBA8SI).bytes_per_pixel == 4);
    T(sg_query_pixelformat(SG_PIXELFORMAT_BGRA8).bytes_per_pixel == 4);
    T(sg_query_pixelformat(SG_PIXELFORMAT_RGB10A2).bytes_per_pixel == 4);
    T(sg_query_pixelformat(SG_PIXELFORMAT_RG11B10F).bytes_per_pixel == 4);
    T(sg_query_pixelformat(SG_PIXELFORMAT_RGB9E5).bytes_per_pixel == 4);
    T(sg_query_pixelformat(SG_PIXELFORMAT_RG32UI).bytes_per_pixel == 8);
    T(sg_query_pixelformat(SG_PIXELFORMAT_RG32SI).bytes_per_pixel == 8);
    T(sg_query_pixelformat(SG_PIXELFORMAT_RG32F).bytes_per_pixel == 8);
    T(sg_query_pixelformat(SG_PIXELFORMAT_RGBA16).bytes_per_pixel == 8);
    T(sg_query_pixelformat(SG_PIXELFORMAT_RGBA16SN).bytes_per_pixel == 8);
    T(sg_query_pixelformat(SG_PIXELFORMAT_RGBA16UI).bytes_per_pixel == 8);
    T(sg_query_pixelformat(SG_PIXELFORMAT_RGBA16SI).bytes_per_pixel == 8);
    T(sg_query_pixelformat(SG_PIXELFORMAT_RGBA16F).bytes_per_pixel == 8);
    T(sg_query_pixelformat(SG_PIXELFORMAT_RGBA32UI).bytes_per_pixel == 16);
    T(sg_query_pixelformat(SG_PIXELFORMAT_RGBA32SI).bytes_per_pixel == 16);
    T(sg_query_pixelformat(SG_PIXELFORMAT_RGBA32F).bytes_per_pixel == 16);
    T(sg_query_pixelformat(SG_PIXELFORMAT_DEPTH).bytes_per_pixel == 4);
    T(sg_query_pixelformat(SG_PIXELFORMAT_DEPTH_STENCIL).bytes_per_pixel == 8);
    T(sg_query_pixelformat(SG_PIXELFORMAT_DEPTH16).bytes_per_pixel == 2);
    T(sg_query_pixelformat(SG_PIXELFORMAT_DEPTH32F).bytes_per_pixel == 4);
    T(sg_query_pixelformat(SG_PIXELFORMAT_BC1_RGBA).bytes_per_pixel == 0);
    T(sg_query_pixelformat(SG_PIXELFORMAT_BC2_RGBA).bytes_per_pixel == 0);
    T(sg_query_pixelformat(SG_PIXELFORMAT_BC3_RGBA).bytes_per_pixel == 0);
    T(sg_query_pixelformat(SG_PIXELFORMAT_BC4_R).bytes_per_pixel == 0);
    T(sg_query_pixelformat(SG_PIXELFORMAT_BC4_RSN).bytes_per_pixel == 0);
    T(sg_query_pixelformat(SG_PIXELFORMAT_BC5_RG).bytes_per_pixel == 0);
    T(sg_query_pixelformat(SG_PIXELFORMAT_BC5_RGSN).bytes_per_pixel == 0);
    T(sg_query_pixelformat(SG_PIXELFORMAT_BC6H_RGBF).bytes_per_pixel == 0);
    T(sg_query_pixelformat(SG_PIXELFORMAT_BC6H_RGBUF).bytes_per_pixel == 0);
    T(sg_query_pixelformat(SG_PIXELFORMAT_BC7_RGBA).bytes_per_pixel == 0);
    T(sg_query_pixelformat(SG_PIXELFORMAT_ETC2_RGB8).bytes_per_pixel == 0);
    T(sg_query_pixelformat(SG_PIXELFORMAT_ETC2_RGB8A1).bytes_per_pixel == 0);
    T(sg_query_pixelformat(SG_PIXELFORMAT_ETC2_RGBA8).bytes_per_pixel == 0);
    T(sg_query_pixelformat(SG_PIXELFORMAT_EAC_R11).bytes_per_pixel == 0);
    T(sg_query_pixelformat(SG_PIXELFORMAT_EAC_R11SN).bytes_per_pixel == 0);
    T(sg_query_pixelformat(SG_PIXELFORMAT_EAC_R11).bytes_per_pixel == 0);
    T(sg_query_pixelformat(SG_PIXELFORMAT_EAC_R11SN).bytes_per_pixel == 0);
    sg_shutdown();
}

// explicit depth formats are depth-only (no stencil) attachment formats
UTEST(sokol_gfx, query_pixelformat_explicit_depth) {
    setup(&(sg_desc){0});
    const sg_pixel_format fmts[2] = { SG_PIXELFORMAT_DEPTH16, SG_PIXELFORMAT_DEPTH32F };
    for (int i = 0; i < 2; i++) {
        const sg_pixelformat_info info = sg_query_pixelformat(fmts[i]);
        T(info.depth);
        T(!info.compressed);
        sg_image img = sg_make_image(&(sg_image_desc){
            .usage.depth_stencil_attachment = true,
            .width = 16,
            .height = 16,
            .sample_count = 4,
            .pixel_format = fmts[i],
        });
        T(sg_query_image_state(img) == SG_RESOURCESTATE_VALID);
        sg_view view = sg_make_view(&(sg_view_desc){ .depth_stencil_attachment.image = img });
        T(sg_query_view_state(view) == SG_RESOURCESTATE_VALID);
        sg_pipeline pip = sg_make_pipeline(&(sg_pipeline_desc){
            .shader = sg_make_shader(&(sg_shader_desc){0}),
            .depth.pixel_format = fmts[i],
            .sample_count = 4,
        });
        T(sg_query_pipeline_state(pip) == SG_RESOURCESTATE_VALID);
        sg_destroy_pipeline(pip);
        sg_destroy_view(view);
        sg_destroy_image(img);
    }
    T(num_log_called == 0);
    // like DEPTH, explicit depth formats cannot be used as color attachments
    sg_image img = sg_make_image(&(sg_image_desc){
        .usage.color_attachment = true,
        .width = 16,
        .height = 16,
        .pixel_format = SG_PIXELFORMAT_DEPTH16,
    });
    T(sg_query_image_state(img) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_IMAGEDESC_COLOR_ATTACHMENT_PIXELFORMAT);
    sg_shutdown();
}

UTEST(sokol_gfx, query_pixelformat_compressed) {
    setup(&(sg_desc){0});
    int i = SG_PIXELFORMAT_NONE + 1;
    for (; i < SG_PIXELFORMAT_BC1_RGBA; i++) {
        T(sg_query_pixelformat((sg_pixel_format)i).compressed == false);
    }
    for (; i < _SG_PIXELFORMAT_NUM; i++) {
        T(sg_query_pixelformat((sg_pixel_format)i).compressed == true);
    }
    sg_shutdown();
}

UTEST(sokol_gfx, query_row_pitch) {
    setup(&(sg_desc){0});
    T(sg_query_row_pitch(SG_PIXELFORMAT_R8, 13, 1) == 13);
    T(sg_query_row_pitch(SG_PIXELFORMAT_R8, 13, 32) == 32);
    T(sg_query_row_pitch(SG_PIXELFORMAT_RG8SN, 256, 16) == 512);
    T(sg_query_row_pitch(SG_PIXELFORMAT_RGBA8, 256, 16) == 1024);
    T(sg_query_row_pitch(SG_PIXELFORMAT_BC1_RGBA, 1024, 1) == 2048);
    T(sg_query_row_pitch(SG_PIXELFORMAT_BC1_RGBA, 1, 1) == 8);
    T(sg_query_row_pitch(SG_PIXELFORMAT_DEPTH, 256, 4) == 1024);
    T(sg_query_row_pitch(SG_PIXELFORMAT_DEPTH_STENCIL, 256, 4) == 2048);
    T(sg_query_row_pitch(SG_PIXELFORMAT_DEPTH16, 256, 4) == 512);
    T(sg_query_row_pitch(SG_PIXELFORMAT_DEPTH16, 13, 4) == 28);
    T(sg_query_row_pitch(SG_PIXELFORMAT_DEPTH32F, 256, 4) == 1024);
    sg_shutdown();
}

UTEST(sokol_gfx, sg_query_surface_pitch) {
    setup(&(sg_desc){0});
    T(sg_query_surface_pitch(SG_PIXELFORMAT_R8, 256, 256, 1) == (256 * 256));
    T(sg_query_surface_pitch(SG_PIXELFORMAT_R8, 256, 256, 1024) == (256 * 1024));
    T(sg_query_surface_pitch(SG_PIXELFORMAT_RG8, 1, 1, 1) == 2);
    T(sg_query_surface_pitch(SG_PIXELFORMAT_RG8, 256, 256, 4) == (256 * 256 * 2));
    T(sg_query_surface_pitch(SG_PIXELFORMAT_RGBA32F, 256, 256, 1) == (256 * 256 * 16));
    T(sg_query_surface_pitch(SG_PIXELFORMAT_DEPTH16, 256, 256, 1) == (256 * 256 * 2));
    T(sg_query_surface_pitch(SG_PIXELFORMAT_DEPTH32F, 256, 256, 1) == (256 * 256 * 4));
    T(sg_query_surface_pitch(SG_PIXELFORMAT_DEPTH_STENCIL, 256, 256, 1) == (256 * 256 * 8));
    T(sg_query_surface_pitch(SG_PIXELFORMAT_BC1_RGBA, 256, 256, 1) == (256 * 2 * 64));
    T(sg_query_surface_pitch(SG_PIXELFORMAT_BC1_RGBA, 256, 1, 1) == (256 * 2));
    T(sg_query_surface_pitch(SG_PIXELFORMAT_BC1_RGBA, 256, 2, 1) == (256 * 2));
    T(sg_query_surface_pitch(SG_PIXELFORMAT_BC1_RGBA, 256, 3, 1) == (256 * 2));
    T(sg_query_surface_pitch(SG_PIXELFORMAT_BC1_RGBA, 256, 4, 1) == (256 * 2));
    T(sg_query_surface_pitch(SG_PIXELFORMAT_BC1_RGBA, 256, 5, 1) == (256 * 2 * 2));
    sg_shutdown();
}

UTEST(sokol_gfx, max_texture_bindings_per_stage_vs) {
    setup(&(sg_desc){
        .disable_validation = true,
    });
    sg_shader_desc desc = {0};
    for (int i = 0; i < SG_MAX_VIEW_BINDSLOTS; i++) {
        desc.views[i].texture.stage = SG_SHADERSTAGE_VERTEX;
    }
    sg_shader shd = sg_make_shader(&desc);
    T(sg_query_shader_state(shd) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_SHADERDESC_TOO_MANY_VERTEXSTAGE_TEXTURES);
    sg_shutdown();
}

UTEST(sokol_gfx, max_texture_bindings_per_stage_fs) {
    setup(&(sg_desc){
        .disable_validation = true,
    });
    sg_shader_desc desc = {0};
    for (int i = 0; i < SG_MAX_VIEW_BINDSLOTS; i++) {
        desc.views[i].texture.stage = SG_SHADERSTAGE_FRAGMENT;
    }
    sg_shader shd = sg_make_shader(&desc);
    T(sg_query_shader_state(shd) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_SHADERDESC_TOO_MANY_FRAGMENTSTAGE_TEXTURES);
    sg_shutdown();
}

UTEST(sokol_gfx, max_texture_bindings_per_stage_cs) {
    setup(&(sg_desc){
        .disable_validation = true,
    });
    sg_shader_desc desc = {0};
    for (int i = 0; i < SG_MAX_VIEW_BINDSLOTS; i++) {
        desc.views[i].texture.stage = SG_SHADERSTAGE_COMPUTE;
    }
    sg_shader shd = sg_make_shader(&desc);
    T(sg_query_shader_state(shd) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_SHADERDESC_TOO_MANY_COMPUTESTAGE_TEXTURES);
    sg_shutdown();
}

UTEST(sokol_gfx, max_storagebuffer_bindings_per_stage_vs) {
    setup(&(sg_desc){0});
    sg_shader_desc desc = {0};
    for (int i = 0; i < SG_MAX_VIEW_BINDSLOTS; i++) {
        desc.views[i].storage_buffer.stage = SG_SHADERSTAGE_VERTEX;
        desc.views[i].storage_buffer.readonly = true;
    }
    sg_shader shd = sg_make_shader(&desc);
    T(sg_query_shader_state(shd) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_SHADERDESC_TOO_MANY_VERTEXSTAGE_STORAGEBUFFERS);
    sg_shutdown();
}

UTEST(sokol_gfx, max_storagebuffer_bindings_per_stage_fs) {
    setup(&(sg_desc){
        .disable_validation = true,
    });
    sg_shader_desc desc = {0};
    for (int i = 0; i < SG_MAX_VIEW_BINDSLOTS; i++) {
        desc.views[i].storage_buffer.stage = SG_SHADERSTAGE_FRAGMENT;
    }
    sg_shader shd = sg_make_shader(&desc);
    T(sg_query_shader_state(shd) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_SHADERDESC_TOO_MANY_FRAGMENTSTAGE_STORAGEBUFFERS);
    sg_shutdown();
}

UTEST(sokol_gfx, max_writable_storagebuffer_bindings_per_stage_cs) {
    setup(&(sg_desc){
        .disable_validation = true,
    });
    sg_shader_desc desc = {0};
    for (int i = 0; i < SG_MAX_VIEW_BINDSLOTS; i++) {
        desc.views[i].storage_buffer.stage = SG_SHADERSTAGE_COMPUTE;
    }
    sg_shader shd = sg_make_shader(&desc);
    T(sg_query_shader_state(shd) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_SHADERDESC_TOO_MANY_COMPUTESTAGE_STORAGEBUFFERS);
    sg_shutdown();
}

UTEST(sokol_gfx, max_readonly_storagebuffer_bindings_per_stage_cs) {
    setup(&(sg_desc){0});
    sg_shader_desc desc = {0};
    for (int i = 0; i < SG_MAX_VIEW_BINDSLOTS; i++) {
        desc.views[i].storage_buffer.stage = SG_SHADERSTAGE_COMPUTE;
        desc.views[i].storage_buffer.readonly = true;
    }
    sg_shader shd = sg_make_shader(&desc);
    T(sg_query_shader_state(shd) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_SHADERDESC_TOO_MANY_COMPUTESTAGE_STORAGEBUFFERS);
    sg_shutdown();
}

UTEST(sokol_gfx, max_storageimage_bindings_per_stage_vs) {
    setup(&(sg_desc){
        .disable_validation = true,
    });
    sg_shader_desc desc = {0};
    for (int i = 0; i < SG_MAX_VIEW_BINDSLOTS; i++) {
        desc.views[i].storage_image.stage = SG_SHADERSTAGE_VERTEX;
    }
    sg_shader shd = sg_make_shader(&desc);
    T(sg_query_shader_state(shd) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_SHADERDESC_TOO_MANY_VERTEXSTAGE_STORAGEIMAGES);
    sg_shutdown();
}

UTEST(sokol_gfx, max_storageimage_bindings_per_stage_fs) {
    setup(&(sg_desc){
        .disable_validation = true,
    });
    sg_shader_desc desc = {0};
    for (int i = 0; i < SG_MAX_VIEW_BINDSLOTS; i++) {
        desc.views[i].storage_image.stage = SG_SHADERSTAGE_FRAGMENT;
    }
    sg_shader shd = sg_make_shader(&desc);
    T(sg_query_shader_state(shd) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_SHADERDESC_TOO_MANY_FRAGMENTSTAGE_STORAGEIMAGES);
    sg_shutdown();
}

UTEST(sokol_gfx, max_storageimage_bindings_per_stage_cs) {
    setup(&(sg_desc){
        .disable_validation = true,
    });
    sg_shader_desc desc = {0};
    for (int i = 0; i < SG_MAX_VIEW_BINDSLOTS; i++) {
        desc.views[i].storage_image.stage = SG_SHADERSTAGE_COMPUTE;
    }
    sg_shader shd = sg_make_shader(&desc);
    T(sg_query_shader_state(shd) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_SHADERDESC_TOO_MANY_COMPUTESTAGE_STORAGEIMAGES);
    sg_shutdown();
}

UTEST(sokol_gfx, max_texturesamplerpairs_per_stage_vs) {
    setup(&(sg_desc){
        .disable_validation = true,
    });
    sg_shader_desc desc = {0};
    for (int i = 0; i < SG_MAX_VIEW_BINDSLOTS; i++) {
        desc.texture_sampler_pairs[i].stage = SG_SHADERSTAGE_VERTEX;
    }
    sg_shader shd = sg_make_shader(&desc);
    T(sg_query_shader_state(shd) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_SHADERDESC_TOO_MANY_VERTEXSTAGE_TEXTURESAMPLERPAIRS);
    sg_shutdown();
}

UTEST(sokol_gfx, max_texturesamplerpairs_per_stage_fs) {
    setup(&(sg_desc){
        .disable_validation = true,
    });
    sg_shader_desc desc = {0};
    for (int i = 0; i < SG_MAX_VIEW_BINDSLOTS; i++) {
        desc.texture_sampler_pairs[i].stage = SG_SHADERSTAGE_FRAGMENT;
    }
    sg_shader shd = sg_make_shader(&desc);
    T(sg_query_shader_state(shd) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_SHADERDESC_TOO_MANY_FRAGMENTSTAGE_TEXTURESAMPLERPAIRS);
    sg_shutdown();
}

UTEST(sokol_gfx, max_texturesamplerpairs_per_stage_cs) {
    setup(&(sg_desc){
        .disable_validation = true,
    });
    sg_shader_desc desc = {0};
    for (int i = 0; i < SG_MAX_VIEW_BINDSLOTS; i++) {
        desc.texture_sampler_pairs[i].stage = SG_SHADERSTAGE_COMPUTE;
    }
    sg_shader shd = sg_make_shader(&desc);
    T(sg_query_shader_state(shd) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_SHADERDESC_TOO_MANY_COMPUTESTAGE_TEXTURESAMPLERPAIRS);
    sg_shutdown();
}

UTEST(sokol_gfx, max_pass_attachments) {
    setup(&(sg_desc){0});
    sg_pass pass = {0};
    for (int i = 0; i < SG_MAX_COLOR_ATTACHMENTS; i++) {
        sg_image color_img = sg_make_image(&(sg_image_desc){
            .usage.color_attachment = true,
            .width = 64,
            .height = 64,
            .sample_count = 4,
        });
        sg_image resolve_img = sg_make_image(&(sg_image_desc){
            .usage.resolve_attachment = true,
            .width = 64,
            .height = 64,
        });
        pass.attachments.colors[i] = sg_make_view(&(sg_view_desc){
            .color_attachment.image = color_img,
        });
        pass.attachments.resolves[i] = sg_make_view(&(sg_view_desc){
        .resolve_attachment.image = resolve_img,
        });
    }
    sg_begin_pass(&pass);
    T(log_items[0] == SG_LOGITEM_BEGINPASS_TOO_MANY_COLOR_ATTACHMENTS);
    T(log_items[1] == SG_LOGITEM_BEGINPASS_TOO_MANY_RESOLVE_ATTACHMENTS);
    sg_end_pass();
    sg_commit();
    sg_shutdown();
}

// integer color attachment clear value validation tests

static sg_view make_test_color_att(sg_pixel_format fmt) {
    return sg_make_view(&(sg_view_desc){
        .color_attachment.image = sg_make_image(&(sg_image_desc){
            .usage.color_attachment = true,
            .width = 16,
            .height = 16,
            .pixel_format = fmt,
        }),
    });
}

static void int_clear_pass(sg_pixel_format fmt, sg_load_action load_action, sg_color clear_value) {
    reset_log_items();
    sg_begin_pass(&(sg_pass){
        .action.colors[0] = { .load_action = load_action, .clear_value = clear_value },
        .attachments.colors[0] = make_test_color_att(fmt),
    });
    sg_end_pass();
}

UTEST(sokol_gfx, begin_pass_int_clear_default_action) {
    setup(&(sg_desc){0});
    const sg_pixel_format fmts[] = {
        SG_PIXELFORMAT_R8UI, SG_PIXELFORMAT_R8SI, SG_PIXELFORMAT_R16UI, SG_PIXELFORMAT_R16SI,
        SG_PIXELFORMAT_RG8UI, SG_PIXELFORMAT_RG8SI, SG_PIXELFORMAT_R32UI, SG_PIXELFORMAT_R32SI,
        SG_PIXELFORMAT_RG16UI, SG_PIXELFORMAT_RG16SI, SG_PIXELFORMAT_RGBA8UI, SG_PIXELFORMAT_RGBA8SI,
        SG_PIXELFORMAT_RG32UI, SG_PIXELFORMAT_RG32SI, SG_PIXELFORMAT_RGBA16UI, SG_PIXELFORMAT_RGBA16SI,
        SG_PIXELFORMAT_RGBA32UI, SG_PIXELFORMAT_RGBA32SI,
    };
    for (size_t i = 0; i < sizeof(fmts) / sizeof(fmts[0]); i++) {
        reset_log_items();
        // default pass action clears to { 0, 0, 0, 1 }
        sg_begin_pass(&(sg_pass){ .attachments.colors[0] = make_test_color_att(fmts[i]) });
        sg_end_pass();
        T(num_log_called == 0);
    }
    sg_commit();
    sg_shutdown();
}

UTEST(sokol_gfx, begin_pass_int_clear_range_ok) {
    setup(&(sg_desc){0});
    int_clear_pass(SG_PIXELFORMAT_R8UI, SG_LOADACTION_CLEAR, (sg_color){ 0, 255, 0, 1 });
    T(num_log_called == 0);
    int_clear_pass(SG_PIXELFORMAT_R8SI, SG_LOADACTION_CLEAR, (sg_color){ -128, 127, 0, 1 });
    T(num_log_called == 0);
    int_clear_pass(SG_PIXELFORMAT_R16UI, SG_LOADACTION_CLEAR, (sg_color){ 0, 65535, 0, 1 });
    T(num_log_called == 0);
    int_clear_pass(SG_PIXELFORMAT_R16SI, SG_LOADACTION_CLEAR, (sg_color){ -32768, 32767, 0, 1 });
    T(num_log_called == 0);
    int_clear_pass(SG_PIXELFORMAT_R32UI, SG_LOADACTION_CLEAR, (sg_color){ 0, 16777216.0f, 0, 1 });
    T(num_log_called == 0);
    int_clear_pass(SG_PIXELFORMAT_R32SI, SG_LOADACTION_CLEAR, (sg_color){ -16777216.0f, 16777216.0f, 0, 1 });
    T(num_log_called == 0);
    sg_commit();
    sg_shutdown();
}

UTEST(sokol_gfx, begin_pass_int_clear_out_of_range) {
    setup(&(sg_desc){0});
    int_clear_pass(SG_PIXELFORMAT_R8UI, SG_LOADACTION_CLEAR, (sg_color){ 256, 0, 0, 1 });
    T(log_items[0] == SG_LOGITEM_VALIDATE_BEGINPASS_COLORATTACHMENTVIEW_INT_CLEARVALUE_RANGE);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    int_clear_pass(SG_PIXELFORMAT_RGBA8UI, SG_LOADACTION_CLEAR, (sg_color){ -1, 0, 0, 1 });
    T(log_items[0] == SG_LOGITEM_VALIDATE_BEGINPASS_COLORATTACHMENTVIEW_INT_CLEARVALUE_RANGE);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    int_clear_pass(SG_PIXELFORMAT_RGBA8SI, SG_LOADACTION_CLEAR, (sg_color){ -129, 0, 0, 1 });
    T(log_items[0] == SG_LOGITEM_VALIDATE_BEGINPASS_COLORATTACHMENTVIEW_INT_CLEARVALUE_RANGE);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    int_clear_pass(SG_PIXELFORMAT_RGBA16SI, SG_LOADACTION_CLEAR, (sg_color){ 0, 32768, 0, 1 });
    T(log_items[0] == SG_LOGITEM_VALIDATE_BEGINPASS_COLORATTACHMENTVIEW_INT_CLEARVALUE_RANGE);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    // NOTE: 16777217.0f rounds to 16777216.0f, use the next float above 2^24
    int_clear_pass(SG_PIXELFORMAT_R32UI, SG_LOADACTION_CLEAR, (sg_color){ 16777218.0f, 0, 0, 1 });
    T(log_items[0] == SG_LOGITEM_VALIDATE_BEGINPASS_COLORATTACHMENTVIEW_INT_CLEARVALUE_RANGE);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    int_clear_pass(SG_PIXELFORMAT_R32SI, SG_LOADACTION_CLEAR, (sg_color){ -16777218.0f, 0, 0, 1 });
    T(log_items[0] == SG_LOGITEM_VALIDATE_BEGINPASS_COLORATTACHMENTVIEW_INT_CLEARVALUE_RANGE);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    sg_commit();
    sg_shutdown();
}

UTEST(sokol_gfx, begin_pass_int_clear_nan_inf) {
    setup(&(sg_desc){0});
    int_clear_pass(SG_PIXELFORMAT_R32SI, SG_LOADACTION_CLEAR, (sg_color){ NAN, 0, 0, 1 });
    T(log_items[0] == SG_LOGITEM_VALIDATE_BEGINPASS_COLORATTACHMENTVIEW_INT_CLEARVALUE_RANGE);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    int_clear_pass(SG_PIXELFORMAT_R32UI, SG_LOADACTION_CLEAR, (sg_color){ INFINITY, 0, 0, 1 });
    T(log_items[0] == SG_LOGITEM_VALIDATE_BEGINPASS_COLORATTACHMENTVIEW_INT_CLEARVALUE_RANGE);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    int_clear_pass(SG_PIXELFORMAT_R32SI, SG_LOADACTION_CLEAR, (sg_color){ -INFINITY, 0, 0, 1 });
    T(log_items[0] == SG_LOGITEM_VALIDATE_BEGINPASS_COLORATTACHMENTVIEW_INT_CLEARVALUE_RANGE);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    sg_commit();
    sg_shutdown();
}

UTEST(sokol_gfx, begin_pass_int_clear_fraction) {
    setup(&(sg_desc){0});
    int_clear_pass(SG_PIXELFORMAT_RGBA8UI, SG_LOADACTION_CLEAR, (sg_color){ 0.5f, 0, 0, 1 });
    T(log_items[0] == SG_LOGITEM_VALIDATE_BEGINPASS_COLORATTACHMENTVIEW_INT_CLEARVALUE_FRACTION);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    int_clear_pass(SG_PIXELFORMAT_RGBA8SI, SG_LOADACTION_CLEAR, (sg_color){ 0, -0.5f, 0, 1 });
    T(log_items[0] == SG_LOGITEM_VALIDATE_BEGINPASS_COLORATTACHMENTVIEW_INT_CLEARVALUE_FRACTION);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    // NOTE: 1000000.5f is exact, floats below 2^23 can have a 0.5 fraction
    int_clear_pass(SG_PIXELFORMAT_R32UI, SG_LOADACTION_CLEAR, (sg_color){ 1000000.5f, 0, 0, 1 });
    T(log_items[0] == SG_LOGITEM_VALIDATE_BEGINPASS_COLORATTACHMENTVIEW_INT_CLEARVALUE_FRACTION);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    sg_commit();
    sg_shutdown();
}

UTEST(sokol_gfx, begin_pass_int_clear_multiple_errors) {
    setup(&(sg_desc){0});
    // r: out of range, g: fraction, b and a: OK
    int_clear_pass(SG_PIXELFORMAT_RGBA8UI, SG_LOADACTION_CLEAR, (sg_color){ 256, 0.5f, 0, 1 });
    T(log_items[0] == SG_LOGITEM_VALIDATE_BEGINPASS_COLORATTACHMENTVIEW_INT_CLEARVALUE_RANGE);
    T(log_items[1] == SG_LOGITEM_VALIDATE_BEGINPASS_COLORATTACHMENTVIEW_INT_CLEARVALUE_FRACTION);
    T(log_items[2] == SG_LOGITEM_VALIDATION_FAILED);
    sg_commit();
    sg_shutdown();
}

UTEST(sokol_gfx, begin_pass_int_clear_ignored_without_clear_action) {
    setup(&(sg_desc){0});
    int_clear_pass(SG_PIXELFORMAT_RGBA8UI, SG_LOADACTION_LOAD, (sg_color){ 0.5f, 256, NAN, -1 });
    T(num_log_called == 0);
    int_clear_pass(SG_PIXELFORMAT_RGBA8UI, SG_LOADACTION_DONTCARE, (sg_color){ 0.5f, 256, NAN, -1 });
    T(num_log_called == 0);
    sg_commit();
    sg_shutdown();
}

UTEST(sokol_gfx, begin_pass_int_clear_float_format_not_checked) {
    setup(&(sg_desc){0});
    int_clear_pass(SG_PIXELFORMAT_RGBA8, SG_LOADACTION_CLEAR, (sg_color){ 0.5f, 0.25f, 0, 1 });
    T(num_log_called == 0);
    int_clear_pass(SG_PIXELFORMAT_RGBA32F, SG_LOADACTION_CLEAR, (sg_color){ 1e30f, -0.5f, 0, 1 });
    T(num_log_called == 0);
    sg_commit();
    sg_shutdown();
}

UTEST(sokol_gfx, begin_pass_int_clear_second_attachment) {
    setup(&(sg_desc){0});
    // only colors[1] is an integer attachment, the fraction in colors[0] is OK
    sg_begin_pass(&(sg_pass){
        .action.colors[0] = { .load_action = SG_LOADACTION_CLEAR, .clear_value = { 0.5f, 0, 0, 1 } },
        .action.colors[1] = { .load_action = SG_LOADACTION_CLEAR, .clear_value = { 1.5f, 0, 0, 1 } },
        .attachments.colors[0] = make_test_color_att(SG_PIXELFORMAT_RGBA8),
        .attachments.colors[1] = make_test_color_att(SG_PIXELFORMAT_R16UI),
    });
    sg_end_pass();
    T(log_items[0] == SG_LOGITEM_VALIDATE_BEGINPASS_COLORATTACHMENTVIEW_INT_CLEARVALUE_FRACTION);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    sg_commit();
    sg_shutdown();
}

// write-transient deferred-validation tests

static sg_pipeline create_write_transient_test_pipeline(void) {
    return sg_make_pipeline(&(sg_pipeline_desc){
        .shader = sg_make_shader(&(sg_shader_desc){0}),
        .layout.attrs[0].format = SG_VERTEXFORMAT_FLOAT3,
    });
}

static sg_buffer create_write_transient_test_buffer(void) {
    return sg_make_buffer(&(sg_buffer_desc){
        .usage = { .vertex_buffer = true, .write_transient = true },
        .size = 128,
    });
}

// pipeline + shader with one write_transient texture view for the image tests
typedef struct {
    sg_pipeline pip;
    sg_buffer vbuf;
    sg_image img;
    sg_view view;
    sg_sampler smp;
} write_transient_image_setup_t;

static write_transient_image_setup_t create_write_transient_image_setup(void) {
    write_transient_image_setup_t s = {0};
    // non-transient vertex buffer to keep the buffer-side check silent
    const float verts[8] = {0};
    s.vbuf = sg_make_buffer(&(sg_buffer_desc){
        .usage.vertex_buffer = true,
        .data = SG_RANGE(verts),
    });
    s.img = sg_make_image(&(sg_image_desc){
        .usage.write_transient = true,
        .width = 8,
        .height = 8,
        .pixel_format = SG_PIXELFORMAT_RGBA8,
    });
    s.view = sg_make_view(&(sg_view_desc){ .texture.image = s.img });
    s.smp = sg_make_sampler(&(sg_sampler_desc){0});
    sg_shader shd = sg_make_shader(&(sg_shader_desc){
        .views[0].texture = {
            .stage = SG_SHADERSTAGE_FRAGMENT,
            .image_type = SG_IMAGETYPE_2D,
            .sample_type = SG_IMAGESAMPLETYPE_FLOAT,
        },
        .samplers[0] = {
            .stage = SG_SHADERSTAGE_FRAGMENT,
            .sampler_type = SG_SAMPLERTYPE_FILTERING,
        },
        .texture_sampler_pairs[0] = {
            .stage = SG_SHADERSTAGE_FRAGMENT,
            .view_slot = 0,
            .sampler_slot = 0,
        },
    });
    s.pip = sg_make_pipeline(&(sg_pipeline_desc){
        .shader = shd,
        .layout.attrs[0].format = SG_VERTEXFORMAT_FLOAT3,
    });
    return s;
}

#define WRITE_TRANSIENT_TEST_PASS &(sg_pass){ \
    .swapchain = { \
        .width = 64, \
        .height = 64, \
        .sample_count = 1, \
        .color_format = SG_PIXELFORMAT_RGBA8, \
    } \
}

// missing sg_write_buffer_transient() must be reported at sg_draw() time,
// not at sg_apply_bindings() time
UTEST(sokol_gfx, draw_write_buffer_transient_missing) {
    setup(&(sg_desc){0});
    sg_buffer buf = create_write_transient_test_buffer();
    sg_pipeline pip = create_write_transient_test_pipeline();
    sg_begin_pass(WRITE_TRANSIENT_TEST_PASS);
    sg_apply_pipeline(pip);
    sg_apply_bindings(&(sg_bindings){ .vertex_buffers[0] = buf });
    reset_log_items();
    sg_draw(0, 3, 1);
    T(log_items[0] == SG_LOGITEM_VALIDATE_DRAW_WRITE_BUFFER_TRANSIENT_MISSING);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_end_pass();
    sg_commit();
    sg_shutdown();
}

// write -> bind -> draw is the correct sequence and must not error
UTEST(sokol_gfx, draw_write_buffer_transient_ok) {
    setup(&(sg_desc){0});
    sg_buffer buf = create_write_transient_test_buffer();
    sg_pipeline pip = create_write_transient_test_pipeline();
    sg_begin_pass(WRITE_TRANSIENT_TEST_PASS);
    const float data[8] = {0};
    sg_write_buffer_transient(&(sg_write_buffer_desc){
        .src.data = SG_RANGE(data),
        .dst.buffer = buf,
        .size = sizeof(data),
    });
    sg_apply_pipeline(pip);
    sg_apply_bindings(&(sg_bindings){ .vertex_buffers[0] = buf });
    reset_log_items();
    sg_draw(0, 3, 1);
    T(num_log_called == 0);
    sg_end_pass();
    sg_commit();
    sg_shutdown();
}

// regression test: sg_apply_pipeline() must reset the write_transient_missing
// flags so an apply_pipeline -> draw sequence (bindings skipped) only reports
// the real REQUIRED_BINDINGS_OR_UNIFORMS_MISSING error and doesn't leak a
// stale flag from an earlier sg_apply_bindings()
UTEST(sokol_gfx, apply_pipeline_resets_write_transient_flag) {
    setup(&(sg_desc){0});
    sg_buffer buf = create_write_transient_test_buffer();
    sg_pipeline pip = create_write_transient_test_pipeline();
    sg_begin_pass(WRITE_TRANSIENT_TEST_PASS);
    // set the stale flag by binding an unwritten write_transient buffer
    sg_apply_pipeline(pip);
    sg_apply_bindings(&(sg_bindings){ .vertex_buffers[0] = buf });
    // fresh apply_pipeline must clear the flag
    sg_apply_pipeline(pip);
    reset_log_items();
    sg_draw(0, 3, 1);
    T(log_items[0] == SG_LOGITEM_VALIDATE_DRAW_REQUIRED_BINDINGS_OR_UNIFORMS_MISSING);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_end_pass();
    sg_commit();
    sg_shutdown();
}

// pipeline without vertex buffers or index buffer and a shader with only a
// uniform block, so the pipeline doesn't require any bindings
static sg_pipeline create_uniforms_only_pipeline(void) {
    return sg_make_pipeline(&(sg_pipeline_desc){
        .shader = sg_make_shader(&(sg_shader_desc){
            .uniform_blocks[0] = {
                .stage = SG_SHADERSTAGE_FRAGMENT,
                .size = 16,
            },
        }),
    });
}

// sg_apply_bindings() with bindings the pipeline doesn't use (here a vertex
// buffer for a pipeline without vertex layout) is redundant, but must not be
// reported as missing bindings or uniforms in sg_draw()
UTEST(sokol_gfx, draw_unused_bindings_ok) {
    setup(&(sg_desc){0});
    sg_pipeline pip = create_uniforms_only_pipeline();
    sg_buffer vbuf = create_buffer();
    sg_begin_pass(WRITE_TRANSIENT_TEST_PASS);
    sg_apply_pipeline(pip);
    sg_apply_bindings(&(sg_bindings){ .vertex_buffers[0] = vbuf });
    const float ub[4] = {0};
    sg_apply_uniforms(0, &SG_RANGE(ub));
    // sg_apply_bindings() and sg_apply_uniforms() must have passed validation,
    // otherwise sg_draw() would be skipped without validating
    T(num_log_called == 0);
    sg_draw(0, 3, 1);
    T(num_log_called == 0);
    sg_end_pass();
    sg_commit();
    sg_shutdown();
}

// unused bindings must not hide a missing sg_apply_uniforms()
UTEST(sokol_gfx, draw_unused_bindings_uniforms_missing) {
    setup(&(sg_desc){0});
    sg_pipeline pip = create_uniforms_only_pipeline();
    sg_buffer vbuf = create_buffer();
    sg_begin_pass(WRITE_TRANSIENT_TEST_PASS);
    sg_apply_pipeline(pip);
    sg_apply_bindings(&(sg_bindings){ .vertex_buffers[0] = vbuf });
    T(num_log_called == 0);
    sg_draw(0, 3, 1);
    T(log_items[0] == SG_LOGITEM_VALIDATE_DRAW_REQUIRED_BINDINGS_OR_UNIFORMS_MISSING);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_end_pass();
    sg_commit();
    sg_shutdown();
}

// sg_apply_uniforms() for a slot the shader doesn't declare is a silent no-op:
// no validation error (no size check either, since there's no declared size),
// the slot isn't marked as applied, and sg_draw() isn't skipped
UTEST(sokol_gfx, draw_unused_uniform_slot_ok) {
    setup(&(sg_desc){0});
    sg_pipeline pip = create_uniforms_only_pipeline();
    sg_begin_pass(WRITE_TRANSIENT_TEST_PASS);
    sg_apply_pipeline(pip);
    const float ub0[4] = {0};
    const float ub1[8] = {0};
    sg_apply_uniforms(0, &SG_RANGE(ub0));
    sg_apply_uniforms(1, &SG_RANGE(ub1));
    T(num_log_called == 0);
    T(_sg.skipdraw_flags == 0);
    T(_sg.validate.applied_bindings_and_uniforms == (1 << 0));
    sg_draw(0, 3, 1);
    T(num_log_called == 0);
    sg_end_pass();
    sg_commit();
    sg_shutdown();
}

// applying uniforms to an unused slot instead of the declared one must still
// be reported as missing uniforms in sg_draw()
UTEST(sokol_gfx, draw_wrong_uniform_slot_missing) {
    setup(&(sg_desc){0});
    sg_pipeline pip = create_uniforms_only_pipeline();
    sg_begin_pass(WRITE_TRANSIENT_TEST_PASS);
    sg_apply_pipeline(pip);
    const float ub[4] = {0};
    sg_apply_uniforms(1, &SG_RANGE(ub));
    T(num_log_called == 0);
    sg_draw(0, 3, 1);
    T(log_items[0] == SG_LOGITEM_VALIDATE_DRAW_REQUIRED_BINDINGS_OR_UNIFORMS_MISSING);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_end_pass();
    sg_commit();
    sg_shutdown();
}

// missing sg_write_image_transient() must be reported at sg_draw() time,
// not at sg_apply_bindings() time
UTEST(sokol_gfx, draw_write_image_transient_missing) {
    setup(&(sg_desc){0});
    write_transient_image_setup_t s = create_write_transient_image_setup();
    sg_begin_pass(WRITE_TRANSIENT_TEST_PASS);
    sg_apply_pipeline(s.pip);
    sg_apply_bindings(&(sg_bindings){
        .vertex_buffers[0] = s.vbuf,
        .views[0] = s.view,
        .samplers[0] = s.smp,
    });
    reset_log_items();
    sg_draw(0, 3, 1);
    T(log_items[0] == SG_LOGITEM_VALIDATE_DRAW_WRITE_IMAGE_TRANSIENT_MISSING);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_end_pass();
    sg_commit();
    sg_shutdown();
}

// write -> bind -> draw for a write_transient image must not error
UTEST(sokol_gfx, draw_write_image_transient_ok) {
    setup(&(sg_desc){0});
    write_transient_image_setup_t s = create_write_transient_image_setup();
    sg_begin_pass(WRITE_TRANSIENT_TEST_PASS);
    const uint32_t pixels[8*8] = {0};
    sg_write_image_transient(&(sg_write_image_desc){
        .src = {
            .data = SG_RANGE(pixels),
            .bytes_per_row = 8 * 4,
            .bytes_per_slice = 8 * 8 * 4,
        },
        .dst.image = s.img,
        .size = { .width = 8, .height = 8, .num_slices = 1 },
    });
    sg_apply_pipeline(s.pip);
    sg_apply_bindings(&(sg_bindings){
        .vertex_buffers[0] = s.vbuf,
        .views[0] = s.view,
        .samplers[0] = s.smp,
    });
    reset_log_items();
    sg_draw(0, 3, 1);
    T(num_log_called == 0);
    sg_end_pass();
    sg_commit();
    sg_shutdown();
}

// multiple sg_write_buffer_transient() calls are allowed until the buffer is used for the first time in a frame
UTEST(sokol_gfx, write_buffer_transient_multiple_before_bind) {
    setup(&(sg_desc){0});
    sg_buffer buf = create_write_transient_test_buffer();
    sg_pipeline pip = create_write_transient_test_pipeline();
    const float data[8] = {0};
    for (int frame = 0; frame < 2; frame++) {
        reset_log_items();
        sg_begin_pass(WRITE_TRANSIENT_TEST_PASS);
        sg_write_buffer_transient(&(sg_write_buffer_desc){ .src.data = SG_RANGE(data), .dst = { .buffer = buf, .offset = 0 } });
        sg_write_buffer_transient(&(sg_write_buffer_desc){ .src.data = SG_RANGE(data), .dst = { .buffer = buf, .offset = 32 } });
        sg_write_buffer_transient(&(sg_write_buffer_desc){ .src.data = SG_RANGE(data), .dst = { .buffer = buf, .offset = 64 } });
        T(num_log_called == 0);
        sg_apply_pipeline(pip);
        sg_apply_bindings(&(sg_bindings){ .vertex_buffers[0] = buf });
        sg_draw(0, 3, 1);
        T(num_log_called == 0);
        sg_end_pass();
        sg_commit();
    }
    sg_shutdown();
}

// sg_write_buffer_transient() after the buffer has been bound in the same frame is an error, but ok again in the next frame
UTEST(sokol_gfx, write_buffer_transient_after_bind) {
    setup(&(sg_desc){0});
    sg_buffer buf = create_write_transient_test_buffer();
    sg_pipeline pip = create_write_transient_test_pipeline();
    const float data[8] = {0};
    const sg_write_buffer_desc wr = { .src.data = SG_RANGE(data), .dst.buffer = buf };
    sg_begin_pass(WRITE_TRANSIENT_TEST_PASS);
    sg_write_buffer_transient(&wr);
    sg_apply_pipeline(pip);
    sg_apply_bindings(&(sg_bindings){ .vertex_buffers[0] = buf });
    reset_log_items();
    sg_write_buffer_transient(&wr);
    T(log_items[0] == SG_LOGITEM_VALIDATE_WRITEBUFFERTRANSIENT_WRITE_BEFORE_BIND);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_end_pass();
    sg_commit();
    reset_log_items();
    sg_write_buffer_transient(&wr);
    T(num_log_called == 0);
    sg_shutdown();
}

// multiple copies from a write-transient buffer are allowed, but not interleaved with sg_write_buffer_transient()
UTEST(sokol_gfx, write_buffer_transient_vs_copy) {
    setup(&(sg_desc){0});
    set_copy_buffer_to_image_features(true, true, false);
    sg_buffer src = sg_make_buffer(&(sg_buffer_desc){
        .usage = { .vertex_buffer = true, .write_transient = true, .copy_src = true },
        .size = 1024,
    });
    sg_buffer dst = sg_make_buffer(&(sg_buffer_desc){ .usage = { .vertex_buffer = true, .copy_dst = true }, .size = 1024 });
    sg_image img = create_copy_dst_image(16, 16);
    T(sg_query_buffer_state(src) == SG_RESOURCESTATE_VALID);
    T(sg_query_buffer_state(dst) == SG_RESOURCESTATE_VALID);
    T(sg_query_image_state(img) == SG_RESOURCESTATE_VALID);
    const uint8_t data[64] = {0};
    const sg_write_buffer_desc wr = { .src.data = SG_RANGE(data), .dst.buffer = src };
    for (int frame = 0; frame < 2; frame++) {
        reset_log_items();
        sg_write_buffer_transient(&wr);
        sg_write_buffer_transient(&wr);
        // any mix of copies to buffers and images
        sg_copy_buffer_to_buffer(&(sg_copy_buffer_to_buffer_desc){ .src.buffer = src, .dst.buffer = dst, .size = 64 });
        sg_copy_buffer_to_image(&(sg_copy_buffer_to_image_desc){ .src.buffer = src, .dst.image = img });
        sg_copy_buffer_to_buffer(&(sg_copy_buffer_to_buffer_desc){ .src.buffer = src, .dst.buffer = dst, .size = 32 });
        T(num_log_called == 0);
        // a write after the first copy is an error
        sg_write_buffer_transient(&wr);
        T(log_items[0] == SG_LOGITEM_VALIDATE_WRITEBUFFERTRANSIENT_WRITE_BEFORE_COPY);
        T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
        T(num_log_called == 2);
        // ...and more copies are still ok
        reset_log_items();
        sg_copy_buffer_to_buffer(&(sg_copy_buffer_to_buffer_desc){ .src.buffer = src, .dst.buffer = dst, .size = 16 });
        T(num_log_called == 0);
        sg_commit();
    }
    sg_shutdown();
}

// the copy-before-write rule also applies when the first copy goes to an image
UTEST(sokol_gfx, write_buffer_transient_after_copy_to_image) {
    setup(&(sg_desc){0});
    set_copy_buffer_to_image_features(true, true, false);
    sg_buffer src = sg_make_buffer(&(sg_buffer_desc){
        .usage = { .vertex_buffer = true, .write_transient = true, .copy_src = true },
        .size = 1024,
    });
    sg_image img = create_copy_dst_image(16, 16);
    const uint8_t data[64] = {0};
    const sg_write_buffer_desc wr = { .src.data = SG_RANGE(data), .dst.buffer = src };
    sg_write_buffer_transient(&wr);
    sg_copy_buffer_to_image(&(sg_copy_buffer_to_image_desc){ .src.buffer = src, .dst.image = img });
    T(num_log_called == 0);
    sg_write_buffer_transient(&wr);
    T(log_items[0] == SG_LOGITEM_VALIDATE_WRITEBUFFERTRANSIENT_WRITE_BEFORE_COPY);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_shutdown();
}

// same rules for write-transient images: multiple writes before first bind, none after
UTEST(sokol_gfx, write_image_transient_multiple_before_bind) {
    setup(&(sg_desc){0});
    write_transient_image_setup_t s = create_write_transient_image_setup();
    const uint32_t pixels[8*4] = {0};
    // write the upper and lower half of the 8x8 image separately
    const sg_write_image_desc wr_top = {
        .src = { .data = SG_RANGE(pixels), .bytes_per_row = 8 * 4, .bytes_per_slice = 8 * 4 * 4 },
        .dst = { .image = s.img, .y = 0 },
        .size = { .width = 8, .height = 4, .num_slices = 1 },
    };
    sg_write_image_desc wr_bottom = wr_top;
    wr_bottom.dst.y = 4;
    for (int frame = 0; frame < 2; frame++) {
        reset_log_items();
        sg_begin_pass(WRITE_TRANSIENT_TEST_PASS);
        sg_write_image_transient(&wr_top);
        sg_write_image_transient(&wr_bottom);
        sg_write_image_transient(&wr_top);
        T(num_log_called == 0);
        sg_apply_pipeline(s.pip);
        sg_apply_bindings(&(sg_bindings){ .vertex_buffers[0] = s.vbuf, .views[0] = s.view, .samplers[0] = s.smp });
        sg_draw(0, 3, 1);
        T(num_log_called == 0);
        // write after bind is an error
        sg_write_image_transient(&wr_bottom);
        T(log_items[0] == SG_LOGITEM_VALIDATE_WRITEIMAGETRANSIENT_WRITE_BEFORE_BIND);
        T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
        T(num_log_called == 2);
        sg_end_pass();
        sg_commit();
    }
    sg_shutdown();
}

// multiple sg_write_buffer_unsealed() calls are allowed while the buffer is unsealed, but not after sg_seal_buffer()
UTEST(sokol_gfx, write_buffer_unsealed_only_while_unsealed) {
    setup(&(sg_desc){0});
    sg_buffer buf = sg_make_buffer(&(sg_buffer_desc){ .usage = { .vertex_buffer = true, .write_unsealed = true }, .size = 128 });
    T(sg_query_buffer_state(buf) == SG_RESOURCESTATE_UNSEALED);
    const uint8_t data[64] = {0};
    sg_write_buffer_unsealed(&(sg_write_buffer_desc){ .src.data = SG_RANGE(data), .dst = { .buffer = buf, .offset = 0 } });
    sg_write_buffer_unsealed(&(sg_write_buffer_desc){ .src.data = SG_RANGE(data), .dst = { .buffer = buf, .offset = 64 } });
    T(num_log_called == 0);
    T(sg_query_buffer_state(buf) == SG_RESOURCESTATE_UNSEALED);
    sg_seal_buffer(buf);
    T(sg_query_buffer_state(buf) == SG_RESOURCESTATE_VALID);
    T(num_log_called == 0);
    sg_write_buffer_unsealed(&(sg_write_buffer_desc){ .src.data = SG_RANGE(data), .dst.buffer = buf });
    T(log_items[0] == SG_LOGITEM_WRITE_BUFFER_UNSEALED_BUFFER_UNSEALED);
    T(num_log_called == 1);
    sg_shutdown();
}

UTEST(sokol_gfx, write_image_dst_range_with_default_size) {
    setup(&(sg_desc){0});
    sg_image img = sg_make_image(&(sg_image_desc){
        .usage.write_unsealed = true,
        .width = 8,
        .height = 8,
        .pixel_format = SG_PIXELFORMAT_RGBA8,
    });
    T(sg_query_image_state(img) == SG_RESOURCESTATE_UNSEALED);
    const uint32_t pixels[8*8] = {0};

    // a destination offset at the edge of the miplevel defaults the write size to zero
    sg_write_image_unsealed(&(sg_write_image_desc){ .src.data = SG_RANGE(pixels), .dst = { .image = img, .x = 8 } });
    T(log_items[0] == SG_LOGITEM_VALIDATE_WRITEIMAGE_WIDTH);
    T(log_items[1] == SG_LOGITEM_VALIDATE_WRITEIMAGE_DST_X_RANGE);
    T(log_items[2] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 3);
    reset_log_items();
    sg_write_image_unsealed(&(sg_write_image_desc){ .src.data = SG_RANGE(pixels), .dst = { .image = img, .y = 8 } });
    T(log_items[0] == SG_LOGITEM_VALIDATE_WRITEIMAGE_HEIGHT);
    T(log_items[1] == SG_LOGITEM_VALIDATE_WRITEIMAGE_DST_Y_RANGE);
    T(log_items[2] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 3);
    reset_log_items();
    sg_write_image_unsealed(&(sg_write_image_desc){ .src.data = SG_RANGE(pixels), .dst = { .image = img, .slice = 1 } });
    T(log_items[0] == SG_LOGITEM_VALIDATE_WRITEIMAGE_NUMSLICES);
    T(log_items[1] == SG_LOGITEM_VALIDATE_WRITEIMAGE_DST_SLICE_RANGE);
    T(log_items[2] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 3);
    reset_log_items();

    // negative bytes-per-row must be rejected by validation and not assert in the bytes-per-slice multiple check
    sg_write_image_unsealed(&(sg_write_image_desc){
        .src = { .data = SG_RANGE(pixels), .bytes_per_row = -32, .bytes_per_slice = 256 },
        .dst.image = img,
    });
    T(log_items[0] == SG_LOGITEM_VALIDATE_WRITEIMAGE_BYTESPERROW);
    T(log_items[1] == SG_LOGITEM_VALIDATE_WRITEIMAGE_BYTESPERSLICE);
    T(log_items[2] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 3);
    reset_log_items();

    // the default write size covers the rest of the miplevel
    sg_write_image_unsealed(&(sg_write_image_desc){ .src.data = SG_RANGE(pixels), .dst = { .image = img, .x = 4, .y = 4 } });
    T(num_log_called == 0);
    sg_shutdown();
}

UTEST(sokol_gfx, write_image_bytes_per_row_too_small) {
    setup(&(sg_desc){0});
    sg_image img = sg_make_image(&(sg_image_desc){
        .usage.write_unsealed = true,
        .width = 16,
        .height = 16,
        .pixel_format = SG_PIXELFORMAT_RGBA8,
    });
    T(sg_query_image_state(img) == SG_RESOURCESTATE_UNSEALED);
    const uint32_t pixels[16*16] = {0};

    // 16 pixel wide write needs at least 64 bytes per row
    sg_write_image_unsealed(&(sg_write_image_desc){
        .src = { .data = SG_RANGE(pixels), .bytes_per_row = 32, .bytes_per_slice = 32 * 16 },
        .dst.image = img,
        .size = { .width = 16, .height = 16 },
    });
    T(log_items[0] == SG_LOGITEM_VALIDATE_WRITEIMAGE_BYTESPERROW_TOO_SMALL);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    reset_log_items();
    // ...but a 32 byte row pitch is enough for an 8 pixel wide write
    sg_write_image_unsealed(&(sg_write_image_desc){
        .src = { .data = SG_RANGE(pixels), .bytes_per_row = 32, .bytes_per_slice = 32 * 16 },
        .dst.image = img,
        .size = { .width = 8, .height = 16 },
    });
    T(num_log_called == 0);
    sg_shutdown();
}

UTEST(sokol_gfx, write_image_bytes_per_slice_too_small) {
    setup(&(sg_desc){0});
    sg_image img = sg_make_image(&(sg_image_desc){
        .usage.write_unsealed = true,
        .width = 16,
        .height = 16,
        .pixel_format = SG_PIXELFORMAT_RGBA8,
    });
    T(sg_query_image_state(img) == SG_RESOURCESTATE_UNSEALED);
    const uint32_t pixels[16*16] = {0};

    // 16 rows with 64 bytes per row need at least 1024 bytes per slice
    sg_write_image_unsealed(&(sg_write_image_desc){
        .src = { .data = SG_RANGE(pixels), .bytes_per_row = 64, .bytes_per_slice = 64 * 8 },
        .dst.image = img,
        .size = { .width = 16, .height = 16 },
    });
    T(log_items[0] == SG_LOGITEM_VALIDATE_WRITEIMAGE_BYTESPERSLICE_TOO_SMALL);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    reset_log_items();
    // ...but 512 bytes per slice are enough for an 8 row write
    sg_write_image_unsealed(&(sg_write_image_desc){
        .src = { .data = SG_RANGE(pixels), .bytes_per_row = 64, .bytes_per_slice = 64 * 8 },
        .dst.image = img,
        .size = { .width = 16, .height = 8 },
    });
    T(num_log_called == 0);
    sg_shutdown();
}

// tiny pitches must not slip through the read-overflow check and cause the
// backend to read past the end of the source data
UTEST(sokol_gfx, write_image_tiny_pitches_rejected) {
    setup(&(sg_desc){0});
    sg_image img = sg_make_image(&(sg_image_desc){
        .usage.write_transient = true,
        .width = 8,
        .height = 8,
        .pixel_format = SG_PIXELFORMAT_RGBA8,
    });
    T(sg_query_image_state(img) == SG_RESOURCESTATE_VALID);
    const uint32_t pixel = 0;
    sg_write_image_transient(&(sg_write_image_desc){
        .src = { .data = SG_RANGE(pixel), .bytes_per_row = 4, .bytes_per_slice = 4 },
        .dst.image = img,
        .size = { .width = 8, .height = 8 },
    });
    T(log_items[0] == SG_LOGITEM_VALIDATE_WRITEIMAGE_BYTESPERROW_TOO_SMALL);
    T(log_items[1] == SG_LOGITEM_VALIDATE_WRITEIMAGE_BYTESPERSLICE_TOO_SMALL);
    T(log_items[2] == SG_LOGITEM_VALIDATE_WRITEIMAGE_READ_OVERFLOW);
    T(log_items[3] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 4);
    sg_shutdown();
}

UTEST(sokol_gfx, write_image_compressed_pitches) {
    setup(&(sg_desc){0});
    // 16x16 BC1: 4x4 blocks of 8 bytes, 32 byte row pitch, 128 byte slice pitch
    sg_image img = sg_make_image(&(sg_image_desc){
        .usage.write_unsealed = true,
        .width = 16,
        .height = 16,
        .pixel_format = SG_PIXELFORMAT_BC1_RGBA,
    });
    T(sg_query_image_state(img) == SG_RESOURCESTATE_UNSEALED);
    const uint8_t blocks[128] = {0};

    // a block-aligned row pitch smaller than 4 blocks is too small
    sg_write_image_unsealed(&(sg_write_image_desc){
        .src = { .data = SG_RANGE(blocks), .bytes_per_row = 16, .bytes_per_slice = 64 },
        .dst.image = img,
        .size = { .width = 16, .height = 16 },
    });
    T(log_items[0] == SG_LOGITEM_VALIDATE_WRITEIMAGE_BYTESPERROW_TOO_SMALL);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    reset_log_items();
    // the slice pitch must cover 4 block-rows, not 16 pixel rows
    sg_write_image_unsealed(&(sg_write_image_desc){
        .src = { .data = SG_RANGE(blocks), .bytes_per_row = 32, .bytes_per_slice = 64 },
        .dst.image = img,
        .size = { .width = 16, .height = 16 },
    });
    T(log_items[0] == SG_LOGITEM_VALIDATE_WRITEIMAGE_BYTESPERSLICE_TOO_SMALL);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    reset_log_items();
    sg_write_image_unsealed(&(sg_write_image_desc){
        .src = { .data = SG_RANGE(blocks), .bytes_per_row = 32, .bytes_per_slice = 128 },
        .dst.image = img,
        .size = { .width = 16, .height = 16 },
    });
    T(num_log_called == 0);
    sg_shutdown();
}

UTEST(sokol_gfx, write_image_compressed_small_mips) {
    setup(&(sg_desc){0});
    // 24x24 BC1 with miplevels 24, 12, 6, 3, 1
    sg_image img = sg_make_image(&(sg_image_desc){
        .usage.write_unsealed = true,
        .width = 24,
        .height = 24,
        .num_mipmaps = 5,
        .pixel_format = SG_PIXELFORMAT_BC1_RGBA,
    });
    T(sg_query_image_state(img) == SG_RESOURCESTATE_UNSEALED);
    const uint8_t blocks[512] = {0};

    // default-sized writes into miplevels smaller than one block are allowed
    sg_write_image_unsealed(&(sg_write_image_desc){ .src.data = SG_RANGE(blocks), .dst = { .image = img, .mip_level = 3 } });
    sg_write_image_unsealed(&(sg_write_image_desc){ .src.data = SG_RANGE(blocks), .dst = { .image = img, .mip_level = 4 } });
    T(num_log_called == 0);

    // a non-block-multiple size is allowed when the write reaches the miplevel edge (6x6 miplevel)
    sg_write_image_desc desc = {
        .src.data = SG_RANGE(blocks),
        .dst = { .image = img, .mip_level = 2, .x = 4, .y = 4 },
        .size = { .width = 2, .height = 2 },
    };
    sg_write_image_unsealed(&desc);
    T(num_log_called == 0);
    desc.dst.x = 0;
    desc.dst.y = 0;
    desc.size = (sg_image_extent){ .width = 6, .height = 6 };
    sg_write_image_unsealed(&desc);
    T(num_log_called == 0);

    // ...but not when the write ends inside the miplevel
    desc.size = (sg_image_extent){ .width = 2, .height = 6 };
    sg_write_image_unsealed(&desc);
    T(log_items[0] == SG_LOGITEM_VALIDATE_WRITEIMAGE_WIDTH_MULTIPLE);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    reset_log_items();
    desc.size = (sg_image_extent){ .width = 6, .height = 2 };
    sg_write_image_unsealed(&desc);
    T(log_items[0] == SG_LOGITEM_VALIDATE_WRITEIMAGE_HEIGHT_MULTIPLE);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    reset_log_items();

    // the same rules in the 3x3 miplevel
    desc.dst.mip_level = 3;
    desc.size = (sg_image_extent){ .width = 3, .height = 3 };
    sg_write_image_unsealed(&desc);
    T(num_log_called == 0);
    desc.size = (sg_image_extent){ .width = 2, .height = 2 };
    sg_write_image_unsealed(&desc);
    T(log_items[0] == SG_LOGITEM_VALIDATE_WRITEIMAGE_WIDTH_MULTIPLE);
    T(log_items[1] == SG_LOGITEM_VALIDATE_WRITEIMAGE_HEIGHT_MULTIPLE);
    T(log_items[2] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 3);
    sg_shutdown();
}

UTEST(sokol_gfx, write_image_compressed_dst_alignment) {
    setup(&(sg_desc){0});
    sg_image img = sg_make_image(&(sg_image_desc){
        .usage.write_unsealed = true,
        .width = 16,
        .height = 16,
        .pixel_format = SG_PIXELFORMAT_BC1_RGBA,
    });
    T(sg_query_image_state(img) == SG_RESOURCESTATE_UNSEALED);
    const uint8_t blocks[128] = {0};

    // block-aligned destination offsets are fine
    sg_write_image_desc desc = {
        .src.data = SG_RANGE(blocks),
        .dst = { .image = img, .x = 4, .y = 8 },
        .size = { .width = 4, .height = 4 },
    };
    sg_write_image_unsealed(&desc);
    T(num_log_called == 0);

    // unaligned destination offsets are rejected, even when the write reaches the miplevel edge
    desc.dst.x = 2;
    sg_write_image_unsealed(&desc);
    T(log_items[0] == SG_LOGITEM_VALIDATE_WRITEIMAGE_DST_X_ALIGNMENT);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    reset_log_items();
    desc.dst.x = 4;
    desc.dst.y = 6;
    desc.size.height = 10;
    sg_write_image_unsealed(&desc);
    T(log_items[0] == SG_LOGITEM_VALIDATE_WRITEIMAGE_DST_Y_ALIGNMENT);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_shutdown();
}

UTEST(sokol_gfx, write_image_uncompressed_unaligned_ok) {
    setup(&(sg_desc){0});
    // the block alignment rules don't apply to uncompressed formats
    sg_image img = sg_make_image(&(sg_image_desc){
        .usage.write_unsealed = true,
        .width = 16,
        .height = 16,
        .pixel_format = SG_PIXELFORMAT_RGBA8,
    });
    T(sg_query_image_state(img) == SG_RESOURCESTATE_UNSEALED);
    const uint32_t pixels[16 * 16] = {0};
    sg_write_image_unsealed(&(sg_write_image_desc){
        .src.data = SG_RANGE(pixels),
        .dst = { .image = img, .x = 3, .y = 5 },
        .size = { .width = 7, .height = 9 },
    });
    T(num_log_called == 0);
    sg_shutdown();
}

// a buffer without usage.write_unsealed is never in UNSEALED state, so this is
// rejected by the resource state check before the usage validation is reached
UTEST(sokol_gfx, write_buffer_unsealed_wrong_usage) {
    setup(&(sg_desc){0});
    const uint8_t init_data[128] = {0};
    sg_buffer buf = sg_make_buffer(&(sg_buffer_desc){ .usage.vertex_buffer = true, .data = SG_RANGE(init_data) });
    T(sg_query_buffer_state(buf) == SG_RESOURCESTATE_VALID);
    const uint8_t data[64] = {0};
    sg_write_buffer_unsealed(&(sg_write_buffer_desc){ .src.data = SG_RANGE(data), .dst.buffer = buf });
    T(log_items[0] == SG_LOGITEM_WRITE_BUFFER_UNSEALED_BUFFER_UNSEALED);
    T(num_log_called == 1);
    sg_shutdown();
}

// same for images, writing is done per region
UTEST(sokol_gfx, write_image_unsealed_only_while_unsealed) {
    setup(&(sg_desc){0});
    sg_image img = sg_make_image(&(sg_image_desc){
        .usage.write_unsealed = true,
        .width = 8,
        .height = 8,
        .pixel_format = SG_PIXELFORMAT_RGBA8,
    });
    T(sg_query_image_state(img) == SG_RESOURCESTATE_UNSEALED);
    const uint32_t pixels[8*4] = {0};
    const sg_write_image_desc wr_top = {
        .src = { .data = SG_RANGE(pixels), .bytes_per_row = 8 * 4, .bytes_per_slice = 8 * 4 * 4 },
        .dst = { .image = img, .y = 0 },
        .size = { .width = 8, .height = 4, .num_slices = 1 },
    };
    sg_write_image_desc wr_bottom = wr_top;
    wr_bottom.dst.y = 4;
    sg_write_image_unsealed(&wr_top);
    sg_write_image_unsealed(&wr_bottom);
    T(num_log_called == 0);
    T(sg_query_image_state(img) == SG_RESOURCESTATE_UNSEALED);
    sg_seal_image(img);
    T(sg_query_image_state(img) == SG_RESOURCESTATE_VALID);
    T(num_log_called == 0);
    sg_write_image_unsealed(&wr_top);
    T(log_items[0] == SG_LOGITEM_WRITE_IMAGE_UNSEALED_IMAGE_UNSEALED);
    T(num_log_called == 1);
    sg_shutdown();
}

// write functions check the resource state outside the validation layer, and before
// the write desc defaults are resolved (which require a valid image pixel format)
static void test_write_resource_state(int* utest_result) {
    const uint32_t data[8*8] = {0};
    sg_buffer valid_buf = sg_make_buffer(&(sg_buffer_desc){ .usage = { .vertex_buffer = true, .write_transient = true }, .size = sizeof(data) });
    sg_buffer unsealed_buf = sg_make_buffer(&(sg_buffer_desc){ .usage = { .vertex_buffer = true, .write_unsealed = true }, .size = sizeof(data) });
    sg_buffer alloc_buf = sg_alloc_buffer();
    sg_buffer failed_buf = sg_alloc_buffer();
    sg_fail_buffer(failed_buf);
    sg_buffer dead_buf = sg_make_buffer(&(sg_buffer_desc){ .usage = { .vertex_buffer = true, .write_transient = true }, .size = sizeof(data) });
    sg_destroy_buffer(dead_buf);
    sg_image valid_img = sg_make_image(&(sg_image_desc){ .usage.write_transient = true, .width = 8, .height = 8, .pixel_format = SG_PIXELFORMAT_RGBA8 });
    sg_image unsealed_img = sg_make_image(&(sg_image_desc){ .usage.write_unsealed = true, .width = 8, .height = 8, .pixel_format = SG_PIXELFORMAT_RGBA8 });
    sg_image alloc_img = sg_alloc_image();
    sg_image failed_img = sg_alloc_image();
    sg_fail_image(failed_img);
    sg_image dead_img = sg_make_image(&(sg_image_desc){ .usage.write_transient = true, .width = 8, .height = 8, .pixel_format = SG_PIXELFORMAT_RGBA8 });
    sg_destroy_image(dead_img);
    T(sg_query_buffer_state(valid_buf) == SG_RESOURCESTATE_VALID);
    T(sg_query_buffer_state(unsealed_buf) == SG_RESOURCESTATE_UNSEALED);
    T(sg_query_buffer_state(alloc_buf) == SG_RESOURCESTATE_ALLOC);
    T(sg_query_buffer_state(failed_buf) == SG_RESOURCESTATE_FAILED);
    T(sg_query_buffer_state(dead_buf) == SG_RESOURCESTATE_INVALID);
    T(sg_query_image_state(valid_img) == SG_RESOURCESTATE_VALID);
    T(sg_query_image_state(unsealed_img) == SG_RESOURCESTATE_UNSEALED);
    T(sg_query_image_state(alloc_img) == SG_RESOURCESTATE_ALLOC);
    T(sg_query_image_state(failed_img) == SG_RESOURCESTATE_FAILED);
    T(sg_query_image_state(dead_img) == SG_RESOURCESTATE_INVALID);
    reset_log_items();

    // sg_write_buffer_transient() requires VALID state
    const sg_buffer wbt_bufs[3] = { unsealed_buf, alloc_buf, failed_buf };
    for (int i = 0; i < 3; i++) {
        sg_write_buffer_transient(&(sg_write_buffer_desc){ .src.data = SG_RANGE(data), .dst.buffer = wbt_bufs[i] });
        T(log_items[0] == SG_LOGITEM_WRITE_BUFFER_TRANSIENT_BUFFER_VALID);
        T(num_log_called == 1);
        reset_log_items();
    }
    sg_write_buffer_transient(&(sg_write_buffer_desc){ .src.data = SG_RANGE(data), .dst.buffer = dead_buf });
    T(log_items[0] == SG_LOGITEM_WRITE_BUFFER_TRANSIENT_BUFFER_ALIVE);
    T(num_log_called == 1);
    reset_log_items();

    // sg_write_buffer_unsealed() requires UNSEALED state
    const sg_buffer wbu_bufs[3] = { valid_buf, alloc_buf, failed_buf };
    for (int i = 0; i < 3; i++) {
        sg_write_buffer_unsealed(&(sg_write_buffer_desc){ .src.data = SG_RANGE(data), .dst.buffer = wbu_bufs[i] });
        T(log_items[0] == SG_LOGITEM_WRITE_BUFFER_UNSEALED_BUFFER_UNSEALED);
        T(num_log_called == 1);
        reset_log_items();
    }
    sg_write_buffer_unsealed(&(sg_write_buffer_desc){ .src.data = SG_RANGE(data), .dst.buffer = dead_buf });
    T(log_items[0] == SG_LOGITEM_WRITE_BUFFER_UNSEALED_BUFFER_ALIVE);
    T(num_log_called == 1);
    reset_log_items();

    // sg_write_image_transient() requires VALID state
    const sg_image wit_imgs[3] = { unsealed_img, alloc_img, failed_img };
    for (int i = 0; i < 3; i++) {
        sg_write_image_transient(&(sg_write_image_desc){ .src.data = SG_RANGE(data), .dst.image = wit_imgs[i] });
        T(log_items[0] == SG_LOGITEM_WRITE_IMAGE_TRANSIENT_IMAGE_VALID);
        T(num_log_called == 1);
        reset_log_items();
    }
    sg_write_image_transient(&(sg_write_image_desc){ .src.data = SG_RANGE(data), .dst.image = dead_img });
    T(log_items[0] == SG_LOGITEM_WRITE_IMAGE_TRANSIENT_IMAGE_ALIVE);
    T(num_log_called == 1);
    reset_log_items();

    // sg_write_image_unsealed() requires UNSEALED state
    const sg_image wiu_imgs[3] = { valid_img, alloc_img, failed_img };
    for (int i = 0; i < 3; i++) {
        sg_write_image_unsealed(&(sg_write_image_desc){ .src.data = SG_RANGE(data), .dst.image = wiu_imgs[i] });
        T(log_items[0] == SG_LOGITEM_WRITE_IMAGE_UNSEALED_IMAGE_UNSEALED);
        T(num_log_called == 1);
        reset_log_items();
    }
    sg_write_image_unsealed(&(sg_write_image_desc){ .src.data = SG_RANGE(data), .dst.image = dead_img });
    T(log_items[0] == SG_LOGITEM_WRITE_IMAGE_UNSEALED_IMAGE_ALIVE);
    T(num_log_called == 1);
    reset_log_items();

    // and the resources in the right state can be written
    sg_write_buffer_transient(&(sg_write_buffer_desc){ .src.data = SG_RANGE(data), .dst.buffer = valid_buf });
    sg_write_buffer_unsealed(&(sg_write_buffer_desc){ .src.data = SG_RANGE(data), .dst.buffer = unsealed_buf });
    sg_write_image_transient(&(sg_write_image_desc){ .src.data = SG_RANGE(data), .dst.image = valid_img });
    sg_write_image_unsealed(&(sg_write_image_desc){ .src.data = SG_RANGE(data), .dst.image = unsealed_img });
    T(num_log_called == 0);
}

UTEST(sokol_gfx, write_resource_state) {
    setup(&(sg_desc){0});
    test_write_resource_state(utest_result);
    sg_shutdown();
}

// ...and the same must happen with validation disabled
UTEST(sokol_gfx, write_resource_state_no_validation) {
    setup(&(sg_desc){ .disable_validation = true });
    test_write_resource_state(utest_result);
    sg_shutdown();
}

// read/write storage buffers in fragment shaders

// the dummy backend has no compute support, fake it for the storage buffer tests
static void setup_with_compute(const sg_desc* desc) {
    setup(desc);
    _sg.features.compute = true;
}

static sg_shader create_sbuf_render_shader(sg_shader_stage stage0, bool readonly0, sg_shader_stage stage1, bool readonly1) {
    return sg_make_shader(&(sg_shader_desc){
        .views = {
            [0].storage_buffer = { .stage = stage0, .readonly = readonly0 },
            [1].storage_buffer = { .stage = stage1, .readonly = readonly1 },
        },
    });
}

typedef struct {
    sg_buffer buf;              // vertex, index and storage buffer
    sg_view view;               // storage buffer view on buf
    sg_view view2;              // another storage buffer view on buf
    sg_buffer other_buf;        // a second storage buffer
    sg_view other_view;         // storage buffer view on other_buf
    sg_buffer ind_buf;          // storage + indirect buffer
    sg_view ind_view;           // storage buffer view on ind_buf
    sg_pipeline fs_rw_pip;      // views[0]: fragment read/write
    sg_pipeline fs_ro_pip;      // views[0]: fragment readonly
    sg_pipeline vs_ro_pip;      // views[0]: vertex readonly
    sg_pipeline fs_rw_ro_pip;   // views[0]: fragment read/write, views[1]: fragment readonly
    sg_pipeline vbuf_pip;       // one vertex buffer, no views
    sg_pipeline ibuf_pip;       // index buffer, no vertex buffers, no views
    sg_pipeline cs_rw_pip;      // compute, views[0]: read/write
    sg_pipeline cs_ro_pip;      // compute, views[0]: readonly
} sbuf_rw_setup_t;

static sbuf_rw_setup_t create_sbuf_rw_setup(void) {
    sbuf_rw_setup_t s = {0};
    const uint8_t data[64] = {0};
    s.buf = sg_make_buffer(&(sg_buffer_desc){
        .usage = { .vertex_buffer = true, .index_buffer = true, .storage_buffer = true },
        .data = SG_RANGE(data),
    });
    s.view = sg_make_view(&(sg_view_desc){ .storage_buffer.buffer = s.buf });
    s.view2 = sg_make_view(&(sg_view_desc){ .storage_buffer.buffer = s.buf });
    s.other_buf = sg_make_buffer(&(sg_buffer_desc){ .usage.storage_buffer = true, .size = 64 });
    s.other_view = sg_make_view(&(sg_view_desc){ .storage_buffer.buffer = s.other_buf });
    s.ind_buf = sg_make_buffer(&(sg_buffer_desc){
        .usage = { .storage_buffer = true, .indirect_buffer = true },
        .data = SG_RANGE(data),
    });
    s.ind_view = sg_make_view(&(sg_view_desc){ .storage_buffer.buffer = s.ind_buf });
    s.fs_rw_pip = sg_make_pipeline(&(sg_pipeline_desc){
        .shader = sg_make_shader(&(sg_shader_desc){
            .views[0].storage_buffer = { .stage = SG_SHADERSTAGE_FRAGMENT, .readonly = false },
        }),
    });
    s.fs_ro_pip = sg_make_pipeline(&(sg_pipeline_desc){
        .shader = sg_make_shader(&(sg_shader_desc){
            .views[0].storage_buffer = { .stage = SG_SHADERSTAGE_FRAGMENT, .readonly = true },
        }),
    });
    s.vs_ro_pip = sg_make_pipeline(&(sg_pipeline_desc){
        .shader = sg_make_shader(&(sg_shader_desc){
            .views[0].storage_buffer = { .stage = SG_SHADERSTAGE_VERTEX, .readonly = true },
        }),
    });
    s.fs_rw_ro_pip = sg_make_pipeline(&(sg_pipeline_desc){
        .shader = create_sbuf_render_shader(SG_SHADERSTAGE_FRAGMENT, false, SG_SHADERSTAGE_FRAGMENT, true),
    });
    s.vbuf_pip = sg_make_pipeline(&(sg_pipeline_desc){
        .shader = sg_make_shader(&(sg_shader_desc){0}),
        .layout.attrs[0].format = SG_VERTEXFORMAT_FLOAT3,
    });
    s.ibuf_pip = sg_make_pipeline(&(sg_pipeline_desc){
        .shader = sg_make_shader(&(sg_shader_desc){0}),
        .index_type = SG_INDEXTYPE_UINT16,
    });
    s.cs_rw_pip = sg_make_pipeline(&(sg_pipeline_desc){
        .compute = true,
        .shader = sg_make_shader(&(sg_shader_desc){
            .compute_func.source = "cs",
            .views[0].storage_buffer = { .stage = SG_SHADERSTAGE_COMPUTE, .readonly = false },
        }),
    });
    s.cs_ro_pip = sg_make_pipeline(&(sg_pipeline_desc){
        .compute = true,
        .shader = sg_make_shader(&(sg_shader_desc){
            .compute_func.source = "cs",
            .views[0].storage_buffer = { .stage = SG_SHADERSTAGE_COMPUTE, .readonly = true },
        }),
    });
    return s;
}

#define SBUF_RW_TEST_PASS &(sg_pass){ \
    .swapchain = { \
        .width = 64, \
        .height = 64, \
        .sample_count = 1, \
        .color_format = SG_PIXELFORMAT_RGBA8, \
    } \
}

static void apply_sbuf_rw(const sbuf_rw_setup_t* s, sg_view view) {
    sg_apply_pipeline(s->fs_rw_pip);
    sg_apply_bindings(&(sg_bindings){ .views[0] = view });
}

UTEST(sokol_gfx, sbuf_rw_setup_valid) {
    setup_with_compute(&(sg_desc){0});
    sbuf_rw_setup_t s = create_sbuf_rw_setup();
    T(sg_query_buffer_state(s.buf) == SG_RESOURCESTATE_VALID);
    T(sg_query_view_state(s.view) == SG_RESOURCESTATE_VALID);
    T(sg_query_view_state(s.view2) == SG_RESOURCESTATE_VALID);
    T(sg_query_buffer_state(s.other_buf) == SG_RESOURCESTATE_VALID);
    T(sg_query_view_state(s.other_view) == SG_RESOURCESTATE_VALID);
    T(sg_query_buffer_state(s.ind_buf) == SG_RESOURCESTATE_VALID);
    T(sg_query_view_state(s.ind_view) == SG_RESOURCESTATE_VALID);
    T(sg_query_pipeline_state(s.fs_rw_pip) == SG_RESOURCESTATE_VALID);
    T(sg_query_pipeline_state(s.fs_ro_pip) == SG_RESOURCESTATE_VALID);
    T(sg_query_pipeline_state(s.vs_ro_pip) == SG_RESOURCESTATE_VALID);
    T(sg_query_pipeline_state(s.fs_rw_ro_pip) == SG_RESOURCESTATE_VALID);
    T(sg_query_pipeline_state(s.vbuf_pip) == SG_RESOURCESTATE_VALID);
    T(sg_query_pipeline_state(s.ibuf_pip) == SG_RESOURCESTATE_VALID);
    T(sg_query_pipeline_state(s.cs_rw_pip) == SG_RESOURCESTATE_VALID);
    T(sg_query_pipeline_state(s.cs_ro_pip) == SG_RESOURCESTATE_VALID);
    T(num_log_called == 0);
    sg_shutdown();
}

UTEST(sokol_gfx, make_shader_storagebuffer_vertex_readwrite) {
    setup_with_compute(&(sg_desc){0});
    sg_shader shd = sg_make_shader(&(sg_shader_desc){
        .views[0].storage_buffer = { .stage = SG_SHADERSTAGE_VERTEX, .readonly = false },
    });
    T(sg_query_shader_state(shd) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_SHADERDESC_VIEW_STORAGEBUFFER_VERTEXSHADER_READWRITE);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_shutdown();
}

UTEST(sokol_gfx, make_shader_storagebuffer_fragment_readwrite_vertex_readonly_ok) {
    setup_with_compute(&(sg_desc){0});
    sg_shader shd = create_sbuf_render_shader(SG_SHADERSTAGE_FRAGMENT, false, SG_SHADERSTAGE_VERTEX, true);
    T(sg_query_shader_state(shd) == SG_RESOURCESTATE_VALID);
    T(num_log_called == 0);
    sg_shutdown();
}

UTEST(sokol_gfx, make_pipeline_storagebuffer_fragment_readwrite_ok) {
    setup_with_compute(&(sg_desc){0});
    sg_pipeline pip = sg_make_pipeline(&(sg_pipeline_desc){
        .shader = create_sbuf_render_shader(SG_SHADERSTAGE_FRAGMENT, false, SG_SHADERSTAGE_VERTEX, true),
    });
    T(sg_query_pipeline_state(pip) == SG_RESOURCESTATE_VALID);
    T(num_log_called == 0);
    sg_shutdown();
}

// the shader validation already rejects vertex stage read/write storage buffers,
// so skip the shader validation to reach the pipeline check
UTEST(sokol_gfx, make_pipeline_storagebuffer_vertex_readwrite) {
    setup_with_compute(&(sg_desc){0});
    _sg.desc.disable_validation = true;
    sg_shader shd = sg_make_shader(&(sg_shader_desc){
        .views[0].storage_buffer = { .stage = SG_SHADERSTAGE_VERTEX, .readonly = false },
    });
    _sg.desc.disable_validation = false;
    T(sg_query_shader_state(shd) == SG_RESOURCESTATE_VALID);
    sg_pipeline pip = sg_make_pipeline(&(sg_pipeline_desc){ .shader = shd });
    T(sg_query_pipeline_state(pip) == SG_RESOURCESTATE_FAILED);
    T(log_items[0] == SG_LOGITEM_VALIDATE_PIPELINEDESC_SHADER_READONLY_STORAGEBUFFERS);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_shutdown();
}

UTEST(sokol_gfx, apply_bindings_sbuf_readwrite_then_vertex_buffer) {
    setup_with_compute(&(sg_desc){0});
    sbuf_rw_setup_t s = create_sbuf_rw_setup();
    sg_begin_pass(SBUF_RW_TEST_PASS);
    apply_sbuf_rw(&s, s.view);
    sg_apply_pipeline(s.vbuf_pip);
    reset_log_items();
    sg_apply_bindings(&(sg_bindings){ .vertex_buffers[0] = s.buf });
    T(log_items[0] == SG_LOGITEM_VALIDATE_ABND_VBUF_VS_SBVIEW_READWRITE);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_end_pass();
    sg_commit();
    sg_shutdown();
}

UTEST(sokol_gfx, apply_bindings_sbuf_readwrite_then_index_buffer) {
    setup_with_compute(&(sg_desc){0});
    sbuf_rw_setup_t s = create_sbuf_rw_setup();
    sg_begin_pass(SBUF_RW_TEST_PASS);
    apply_sbuf_rw(&s, s.view);
    sg_apply_pipeline(s.ibuf_pip);
    reset_log_items();
    sg_apply_bindings(&(sg_bindings){ .index_buffer = s.buf });
    T(log_items[0] == SG_LOGITEM_VALIDATE_ABND_IBUF_VS_SBVIEW_READWRITE);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_end_pass();
    sg_commit();
    sg_shutdown();
}

UTEST(sokol_gfx, apply_bindings_sbuf_readwrite_then_readonly) {
    setup_with_compute(&(sg_desc){0});
    sbuf_rw_setup_t s = create_sbuf_rw_setup();
    sg_begin_pass(SBUF_RW_TEST_PASS);
    apply_sbuf_rw(&s, s.view);
    sg_apply_pipeline(s.vs_ro_pip);
    reset_log_items();
    sg_apply_bindings(&(sg_bindings){ .views[0] = s.view });
    T(log_items[0] == SG_LOGITEM_VALIDATE_ABND_SBVIEW_READONLY_VS_READWRITE);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_end_pass();
    sg_commit();
    sg_shutdown();
}

UTEST(sokol_gfx, apply_bindings_sbuf_readonly_then_readwrite) {
    setup_with_compute(&(sg_desc){0});
    sbuf_rw_setup_t s = create_sbuf_rw_setup();
    sg_begin_pass(SBUF_RW_TEST_PASS);
    sg_apply_pipeline(s.fs_ro_pip);
    sg_apply_bindings(&(sg_bindings){ .views[0] = s.view });
    reset_log_items();
    apply_sbuf_rw(&s, s.view);
    T(log_items[0] == SG_LOGITEM_VALIDATE_ABND_SBVIEW_READWRITE_VS_READ);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_end_pass();
    sg_commit();
    sg_shutdown();
}

UTEST(sokol_gfx, apply_bindings_vertex_buffer_then_sbuf_readwrite) {
    setup_with_compute(&(sg_desc){0});
    sbuf_rw_setup_t s = create_sbuf_rw_setup();
    sg_begin_pass(SBUF_RW_TEST_PASS);
    sg_apply_pipeline(s.vbuf_pip);
    sg_apply_bindings(&(sg_bindings){ .vertex_buffers[0] = s.buf });
    reset_log_items();
    apply_sbuf_rw(&s, s.view);
    T(log_items[0] == SG_LOGITEM_VALIDATE_ABND_SBVIEW_READWRITE_VS_READ);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_end_pass();
    sg_commit();
    sg_shutdown();
}

UTEST(sokol_gfx, apply_bindings_index_buffer_then_sbuf_readwrite) {
    setup_with_compute(&(sg_desc){0});
    sbuf_rw_setup_t s = create_sbuf_rw_setup();
    sg_begin_pass(SBUF_RW_TEST_PASS);
    sg_apply_pipeline(s.ibuf_pip);
    sg_apply_bindings(&(sg_bindings){ .index_buffer = s.buf });
    reset_log_items();
    apply_sbuf_rw(&s, s.view);
    T(log_items[0] == SG_LOGITEM_VALIDATE_ABND_SBVIEW_READWRITE_VS_READ);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_end_pass();
    sg_commit();
    sg_shutdown();
}

// read/write storage buffer and indirect buffer in the same draw call
UTEST(sokol_gfx, draw_indirect_sbuf_readwrite_same_draw) {
    setup_with_compute(&(sg_desc){0});
    sbuf_rw_setup_t s = create_sbuf_rw_setup();
    sg_begin_pass(SBUF_RW_TEST_PASS);
    apply_sbuf_rw(&s, s.ind_view);
    reset_log_items();
    sg_draw_indirect(s.ind_buf, 0);
    T(log_items[0] == SG_LOGITEM_VALIDATE_DRAW_INDIRECT_BUFFER_VS_SBVIEW_READWRITE);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_end_pass();
    sg_commit();
    sg_shutdown();
}

// read/write storage buffer in an earlier draw call of the same render pass
UTEST(sokol_gfx, draw_indirect_sbuf_readwrite_earlier_draw) {
    setup_with_compute(&(sg_desc){0});
    sbuf_rw_setup_t s = create_sbuf_rw_setup();
    sg_begin_pass(SBUF_RW_TEST_PASS);
    apply_sbuf_rw(&s, s.ind_view);
    sg_draw(0, 3, 1);
    sg_apply_pipeline(s.fs_ro_pip);
    sg_apply_bindings(&(sg_bindings){ .views[0] = s.other_view });
    reset_log_items();
    sg_draw_indirect(s.ind_buf, 0);
    T(log_items[0] == SG_LOGITEM_VALIDATE_DRAW_INDIRECT_BUFFER_VS_SBVIEW_READWRITE);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_end_pass();
    sg_commit();
    sg_shutdown();
}

// indirect buffer first, then bound as read/write storage buffer in the same render pass
UTEST(sokol_gfx, draw_indirect_then_sbuf_readwrite) {
    setup_with_compute(&(sg_desc){0});
    sbuf_rw_setup_t s = create_sbuf_rw_setup();
    sg_begin_pass(SBUF_RW_TEST_PASS);
    sg_apply_pipeline(s.fs_ro_pip);
    sg_apply_bindings(&(sg_bindings){ .views[0] = s.other_view });
    sg_draw_indirect(s.ind_buf, 0);
    T(num_log_called == 0);
    reset_log_items();
    apply_sbuf_rw(&s, s.ind_view);
    T(log_items[0] == SG_LOGITEM_VALIDATE_ABND_SBVIEW_READWRITE_VS_READ);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_end_pass();
    sg_commit();
    sg_shutdown();
}

// read/write storage buffer and indirect buffer in separate passes is ok
UTEST(sokol_gfx, draw_indirect_sbuf_readwrite_separate_passes_ok) {
    setup_with_compute(&(sg_desc){0});
    sbuf_rw_setup_t s = create_sbuf_rw_setup();
    // written in fragment shader in previous render pass
    sg_begin_pass(SBUF_RW_TEST_PASS);
    apply_sbuf_rw(&s, s.ind_view);
    sg_draw(0, 3, 1);
    sg_end_pass();
    // written in compute pass
    sg_begin_pass(&(sg_pass){ .compute = true });
    sg_apply_pipeline(s.cs_rw_pip);
    sg_apply_bindings(&(sg_bindings){ .views[0] = s.ind_view });
    sg_dispatch(1, 1, 1);
    sg_end_pass();
    sg_begin_pass(SBUF_RW_TEST_PASS);
    sg_apply_pipeline(s.fs_ro_pip);
    sg_apply_bindings(&(sg_bindings){ .views[0] = s.other_view });
    sg_draw_indirect(s.ind_buf, 0);
    sg_end_pass();
    sg_commit();
    T(num_log_called == 0);
    sg_shutdown();
}

// the hazard check must look at the buffer, not the view
UTEST(sokol_gfx, apply_bindings_sbuf_readwrite_then_readonly_other_view) {
    setup_with_compute(&(sg_desc){0});
    sbuf_rw_setup_t s = create_sbuf_rw_setup();
    sg_begin_pass(SBUF_RW_TEST_PASS);
    apply_sbuf_rw(&s, s.view);
    sg_apply_pipeline(s.fs_ro_pip);
    reset_log_items();
    sg_apply_bindings(&(sg_bindings){ .views[0] = s.view2 });
    T(log_items[0] == SG_LOGITEM_VALIDATE_ABND_SBVIEW_READONLY_VS_READWRITE);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_end_pass();
    sg_commit();
    sg_shutdown();
}

// read/write and readonly binding of the same buffer in one sg_apply_bindings()
UTEST(sokol_gfx, apply_bindings_sbuf_readwrite_and_readonly_same_call) {
    setup_with_compute(&(sg_desc){0});
    sbuf_rw_setup_t s = create_sbuf_rw_setup();
    sg_begin_pass(SBUF_RW_TEST_PASS);
    sg_apply_pipeline(s.fs_rw_ro_pip);
    reset_log_items();
    sg_apply_bindings(&(sg_bindings){ .views = { [0] = s.view, [1] = s.view2 } });
    T(log_items[0] == SG_LOGITEM_VALIDATE_ABND_SBVIEW_READONLY_VS_READWRITE);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_end_pass();
    sg_commit();
    sg_shutdown();
}

// different buffers in the read/write and readonly slots are ok
UTEST(sokol_gfx, apply_bindings_sbuf_readwrite_and_readonly_different_buffers_ok) {
    setup_with_compute(&(sg_desc){0});
    sbuf_rw_setup_t s = create_sbuf_rw_setup();
    sg_begin_pass(SBUF_RW_TEST_PASS);
    sg_apply_pipeline(s.fs_rw_ro_pip);
    sg_apply_bindings(&(sg_bindings){ .views = { [0] = s.view, [1] = s.other_view } });
    sg_draw(0, 3, 1);
    T(num_log_called == 0);
    sg_end_pass();
    sg_commit();
    sg_shutdown();
}

// several draws may write the same buffer in one pass
UTEST(sokol_gfx, apply_bindings_sbuf_readwrite_twice_same_pass_ok) {
    setup_with_compute(&(sg_desc){0});
    sbuf_rw_setup_t s = create_sbuf_rw_setup();
    sg_begin_pass(SBUF_RW_TEST_PASS);
    apply_sbuf_rw(&s, s.view);
    sg_draw(0, 3, 1);
    apply_sbuf_rw(&s, s.view2);
    sg_draw(0, 3, 1);
    T(num_log_called == 0);
    sg_end_pass();
    sg_commit();
    sg_shutdown();
}

// write in one pass and read in the next pass (and the other way around)
UTEST(sokol_gfx, apply_bindings_sbuf_readwrite_and_read_in_different_passes_ok) {
    setup_with_compute(&(sg_desc){0});
    sbuf_rw_setup_t s = create_sbuf_rw_setup();
    sg_begin_pass(SBUF_RW_TEST_PASS);
    apply_sbuf_rw(&s, s.view);
    sg_draw(0, 3, 1);
    sg_end_pass();
    sg_begin_pass(SBUF_RW_TEST_PASS);
    sg_apply_pipeline(s.vs_ro_pip);
    sg_apply_bindings(&(sg_bindings){ .views[0] = s.view });
    sg_draw(0, 3, 1);
    sg_apply_pipeline(s.vbuf_pip);
    sg_apply_bindings(&(sg_bindings){ .vertex_buffers[0] = s.buf });
    sg_draw(0, 3, 1);
    sg_apply_pipeline(s.ibuf_pip);
    sg_apply_bindings(&(sg_bindings){ .index_buffer = s.buf });
    sg_draw(0, 3, 1);
    sg_end_pass();
    sg_begin_pass(SBUF_RW_TEST_PASS);
    apply_sbuf_rw(&s, s.view);
    sg_draw(0, 3, 1);
    sg_end_pass();
    T(num_log_called == 0);
    sg_commit();
    sg_shutdown();
}

// the pass stamps must also not leak into the next frame
UTEST(sokol_gfx, apply_bindings_sbuf_readwrite_and_read_in_different_frames_ok) {
    setup_with_compute(&(sg_desc){0});
    sbuf_rw_setup_t s = create_sbuf_rw_setup();
    sg_begin_pass(SBUF_RW_TEST_PASS);
    apply_sbuf_rw(&s, s.view);
    sg_draw(0, 3, 1);
    sg_end_pass();
    sg_commit();
    sg_begin_pass(SBUF_RW_TEST_PASS);
    sg_apply_pipeline(s.fs_ro_pip);
    sg_apply_bindings(&(sg_bindings){ .views[0] = s.view });
    sg_draw(0, 3, 1);
    sg_end_pass();
    sg_commit();
    T(num_log_called == 0);
    sg_shutdown();
}

// compute passes don't have the render pass hazard rules
UTEST(sokol_gfx, apply_bindings_compute_sbuf_readwrite_then_readonly_ok) {
    setup_with_compute(&(sg_desc){0});
    sbuf_rw_setup_t s = create_sbuf_rw_setup();
    sg_begin_pass(&(sg_pass){ .compute = true });
    sg_apply_pipeline(s.cs_rw_pip);
    sg_apply_bindings(&(sg_bindings){ .views[0] = s.view });
    sg_dispatch(1, 1, 1);
    sg_apply_pipeline(s.cs_ro_pip);
    sg_apply_bindings(&(sg_bindings){ .views[0] = s.view });
    sg_dispatch(1, 1, 1);
    sg_apply_pipeline(s.cs_rw_pip);
    sg_apply_bindings(&(sg_bindings){ .views[0] = s.view });
    sg_dispatch(1, 1, 1);
    sg_end_pass();
    T(num_log_called == 0);
    sg_commit();
    sg_shutdown();
}

// a compute pass write followed by a render pass read (and the other way around)
UTEST(sokol_gfx, apply_bindings_compute_and_render_pass_ok) {
    setup_with_compute(&(sg_desc){0});
    sbuf_rw_setup_t s = create_sbuf_rw_setup();
    sg_begin_pass(&(sg_pass){ .compute = true });
    sg_apply_pipeline(s.cs_rw_pip);
    sg_apply_bindings(&(sg_bindings){ .views[0] = s.view });
    sg_dispatch(1, 1, 1);
    sg_end_pass();
    sg_begin_pass(SBUF_RW_TEST_PASS);
    sg_apply_pipeline(s.vbuf_pip);
    sg_apply_bindings(&(sg_bindings){ .vertex_buffers[0] = s.buf });
    sg_draw(0, 3, 1);
    sg_end_pass();
    sg_begin_pass(&(sg_pass){ .compute = true });
    sg_apply_pipeline(s.cs_ro_pip);
    sg_apply_bindings(&(sg_bindings){ .views[0] = s.view });
    sg_dispatch(1, 1, 1);
    sg_end_pass();
    sg_begin_pass(SBUF_RW_TEST_PASS);
    apply_sbuf_rw(&s, s.view);
    sg_draw(0, 3, 1);
    sg_end_pass();
    T(num_log_called == 0);
    sg_commit();
    sg_shutdown();
}

// write_transient storage buffers cannot be bound as read/write
UTEST(sokol_gfx, apply_bindings_sbuf_readwrite_write_transient) {
    setup_with_compute(&(sg_desc){0});
    sbuf_rw_setup_t s = create_sbuf_rw_setup();
    sg_buffer buf = sg_make_buffer(&(sg_buffer_desc){
        .usage = { .storage_buffer = true, .write_transient = true },
        .size = 64,
    });
    sg_view view = sg_make_view(&(sg_view_desc){ .storage_buffer.buffer = buf });
    T(sg_query_view_state(view) == SG_RESOURCESTATE_VALID);
    sg_begin_pass(SBUF_RW_TEST_PASS);
    sg_apply_pipeline(s.fs_rw_pip);
    reset_log_items();
    sg_apply_bindings(&(sg_bindings){ .views[0] = view });
    T(log_items[0] == SG_LOGITEM_VALIDATE_ABND_SBVIEW_READWRITE_VS_WRITETRANSIENT);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_end_pass();
    sg_commit();
    sg_shutdown();
}

// An error in sg_apply_pipeline(), sg_apply_bindings() or sg_apply_uniforms(),
// or an invalid resource in sg_apply_bindings(), must skip draws only until
// the next successful call of the same type (see issue #1644). Uniforms are
// tracked per uniform block slot, an sg_apply_uniforms() error in one slot
// is not cleared by a successful call in another slot. A successful
// sg_apply_pipeline() also clears earlier bindings and uniforms errors.
// The tests run all op sequences which start with an apply-pipeline op,
// followed by NDV_SEQ_LEN ops, and check the draw state before each draw
// or dispatch against the expected state.
#define NDV_SEQ_LEN (5)
#define NDV_MAX_PRINTED_FAILURES (8)
#define NDV_UB_LAST (SG_MAX_UNIFORMBLOCK_BINDSLOTS - 1)

typedef enum {
    NDV_PIP_OK,
    NDV_PIP_ERR,
    NDV_BND_OK,
    NDV_BND_ERR,
    NDV_BND_INVRES,
    NDV_UB0_OK,
    NDV_UB0_ERR,
    NDV_UBN_OK,     // last uniform block slot
    NDV_UBN_ERR,
    NDV_DRAW,
    NDV_DRAW_EX,
    NDV_DISPATCH,
    NDV_NUM_OPS,
} ndv_op_t;

static const char* ndv_op_names[NDV_NUM_OPS] = {
    "pip_ok", "pip_err", "bnd_ok", "bnd_err", "bnd_invres", "ub0_ok", "ub0_err", "ubN_ok", "ubN_err", "draw", "draw_ex", "dispatch",
};

typedef struct {
    sg_pipeline pip_ok;
    sg_pipeline pip_err;        // a failed pipeline, fails validation
    sg_bindings bnd_ok;
    sg_bindings bnd_err;        // fails validation
    sg_bindings bnd_invres;     // an invalid resource, no validation error
} ndv_setup_t;

// expected per-type draw state
typedef struct {
    bool pip;
    bool bnd;
    bool ub0;
    bool ubn;
} ndv_state_t;

static bool ndv_next_draw_enabled(void) {
    return !_sg_skipdraw_any();
}

static const sg_pass* ndv_render_pass(void) {
    static const sg_pass pass = {
        .swapchain = {
            .width = 64,
            .height = 64,
            .sample_count = 1,
            .color_format = SG_PIXELFORMAT_RGBA8,
        },
    };
    return &pass;
}

static const sg_pass* ndv_compute_pass(void) {
    static const sg_pass pass = { .compute = true };
    return &pass;
}

static ndv_setup_t ndv_create_render_setup(void) {
    ndv_setup_t s = {0};
    const float vertices[12] = {0};
    sg_buffer vbuf = sg_make_buffer(&(sg_buffer_desc){ .data = SG_RANGE(vertices) });
    sg_buffer failed_vbuf = sg_alloc_buffer();
    sg_fail_buffer(failed_vbuf);
    s.pip_ok = sg_make_pipeline(&(sg_pipeline_desc){
        .shader = sg_make_shader(&(sg_shader_desc){
            .uniform_blocks = {
                [0] = { .stage = SG_SHADERSTAGE_VERTEX, .size = 16 },
                [NDV_UB_LAST] = { .stage = SG_SHADERSTAGE_FRAGMENT, .size = 32 },
            },
        }),
        .layout.attrs[0].format = SG_VERTEXFORMAT_FLOAT3,
    });
    s.pip_err = sg_alloc_pipeline();
    sg_fail_pipeline(s.pip_err);
    s.bnd_ok = (sg_bindings){ .vertex_buffers[0] = vbuf };
    // the pipeline is not indexed, and vbuf is no index buffer
    s.bnd_err = (sg_bindings){ .vertex_buffers[0] = vbuf, .index_buffer = vbuf };
    s.bnd_invres = (sg_bindings){ .vertex_buffers[0] = failed_vbuf };
    return s;
}

static ndv_setup_t ndv_create_compute_setup(void) {
    ndv_setup_t s = {0};
    const float vertices[12] = {0};
    sg_buffer vbuf = sg_make_buffer(&(sg_buffer_desc){ .data = SG_RANGE(vertices) });
    sg_buffer sbuf = sg_make_buffer(&(sg_buffer_desc){ .usage.storage_buffer = true, .size = 64 });
    sg_view view = sg_make_view(&(sg_view_desc){ .storage_buffer.buffer = sbuf });
    // a view on a destroyed buffer
    sg_buffer dead_sbuf = sg_make_buffer(&(sg_buffer_desc){ .usage.storage_buffer = true, .size = 64 });
    sg_view dead_view = sg_make_view(&(sg_view_desc){ .storage_buffer.buffer = dead_sbuf });
    sg_destroy_buffer(dead_sbuf);
    s.pip_ok = sg_make_pipeline(&(sg_pipeline_desc){
        .compute = true,
        .shader = sg_make_shader(&(sg_shader_desc){
            .compute_func.source = "cs",
            .views[0].storage_buffer = { .stage = SG_SHADERSTAGE_COMPUTE, .readonly = true },
            .uniform_blocks = {
                [0] = { .stage = SG_SHADERSTAGE_COMPUTE, .size = 16 },
                [NDV_UB_LAST] = { .stage = SG_SHADERSTAGE_COMPUTE, .size = 32 },
            },
        }),
    });
    s.pip_err = sg_alloc_pipeline();
    sg_fail_pipeline(s.pip_err);
    s.bnd_ok = (sg_bindings){ .views[0] = view };
    // vertex buffers are not allowed in compute passes
    s.bnd_err = (sg_bindings){ .views[0] = view, .vertex_buffers[0] = vbuf };
    s.bnd_invres = (sg_bindings){ .views[0] = dead_view };
    return s;
}

static bool ndv_is_draw_op(ndv_op_t op) {
    return (op == NDV_DRAW) || (op == NDV_DRAW_EX) || (op == NDV_DISPATCH);
}

static void ndv_apply_op(const ndv_setup_t* s, ndv_op_t op, ndv_state_t* state) {
    // slot 0 has 16 bytes, the last slot 32 bytes
    static const float ub_data[8] = {0};
    switch (op) {
        case NDV_PIP_OK:
            sg_apply_pipeline(s->pip_ok);
            state->pip = state->bnd = state->ub0 = state->ubn = true;
            break;
        case NDV_PIP_ERR:
            sg_apply_pipeline(s->pip_err);
            state->pip = false;
            break;
        case NDV_BND_OK:
            sg_apply_bindings(&s->bnd_ok);
            state->bnd = true;
            break;
        case NDV_BND_ERR:
            sg_apply_bindings(&s->bnd_err);
            state->bnd = false;
            break;
        case NDV_BND_INVRES:
            sg_apply_bindings(&s->bnd_invres);
            state->bnd = false;
            break;
        case NDV_UB0_OK:
            sg_apply_uniforms(0, &(sg_range){ .ptr = ub_data, .size = 16 });
            state->ub0 = true;
            break;
        case NDV_UB0_ERR:
            // wrong uniform block size
            sg_apply_uniforms(0, &(sg_range){ .ptr = ub_data, .size = 8 });
            state->ub0 = false;
            break;
        case NDV_UBN_OK:
            sg_apply_uniforms(NDV_UB_LAST, &(sg_range){ .ptr = ub_data, .size = 32 });
            state->ubn = true;
            break;
        case NDV_UBN_ERR:
            // wrong uniform block size
            sg_apply_uniforms(NDV_UB_LAST, &(sg_range){ .ptr = ub_data, .size = 16 });
            state->ubn = false;
            break;
        case NDV_DRAW:
            sg_draw(0, 3, 1);
            break;
        case NDV_DRAW_EX:
            sg_draw_ex(0, 3, 1, 0, 0);
            break;
        case NDV_DISPATCH:
            sg_dispatch(1, 1, 1);
            break;
        default:
            break;
    }
}

// check that each op works as intended in a simple context
static bool ndv_check_op(const ndv_setup_t* s, ndv_op_t op, bool expect_log) {
    ndv_state_t state = {0};
    reset_log_items();
    ndv_apply_op(s, op, &state);
    return (num_log_called > 0) == expect_log;
}

// returns number of failed sequences
static int ndv_run_sequences(const ndv_setup_t* s, const sg_pass* pass, const ndv_op_t* ops, int num_ops) {
    int num_tail_seqs = 1;
    for (int i = 0; i < NDV_SEQ_LEN; i++) {
        num_tail_seqs *= num_ops;
    }
    const ndv_op_t first_ops[2] = { NDV_PIP_OK, NDV_PIP_ERR };
    int num_failed = 0;
    for (int seq_idx = 0; seq_idx < 2 * num_tail_seqs; seq_idx++) {
        ndv_op_t seq[1 + NDV_SEQ_LEN];
        seq[0] = first_ops[seq_idx / num_tail_seqs];
        int rem = seq_idx % num_tail_seqs;
        for (int i = 0; i < NDV_SEQ_LEN; i++) {
            seq[1 + i] = ops[rem % num_ops];
            rem /= num_ops;
        }
        ndv_state_t state = {0};
        int fail_idx = -1;
        bool fail_expected = false;
        sg_begin_pass(pass);
        for (int i = 0; i < (1 + NDV_SEQ_LEN); i++) {
            if (ndv_is_draw_op(seq[i]) && (fail_idx < 0)) {
                const bool expected = state.pip && state.bnd && state.ub0 && state.ubn;
                if (ndv_next_draw_enabled() != expected) {
                    fail_idx = i;
                    fail_expected = expected;
                }
            }
            ndv_apply_op(s, seq[i], &state);
        }
        sg_end_pass();
        sg_commit();
        if (fail_idx >= 0) {
            if (num_failed < NDV_MAX_PRINTED_FAILURES) {
                printf("FAILED:");
                for (int i = 0; i < (1 + NDV_SEQ_LEN); i++) {
                    printf(" %s", ndv_op_names[seq[i]]);
                }
                printf(" => op %d (%s) expected %s\n", fail_idx, ndv_op_names[seq[fail_idx]], fail_expected ? "enabled" : "disabled");
            }
            num_failed++;
        }
    }
    if (num_failed > 0) {
        printf("%d of %d sequences failed\n", num_failed, 2 * num_tail_seqs);
    }
    return num_failed;
}

UTEST(sokol_gfx, next_draw_valid_render_pass) {
    setup_with_compute(&(sg_desc){0});
    const ndv_setup_t s = ndv_create_render_setup();
    T(sg_query_pipeline_state(s.pip_ok) == SG_RESOURCESTATE_VALID);
    T(sg_query_pipeline_state(s.pip_err) == SG_RESOURCESTATE_FAILED);
    T(num_log_called == 0);

    // the error ops must cause validation errors, the other ops not
    sg_begin_pass(ndv_render_pass());
    T(ndv_check_op(&s, NDV_PIP_OK, false));
    T(ndv_check_op(&s, NDV_BND_OK, false));
    T(ndv_check_op(&s, NDV_UB0_OK, false));
    T(ndv_check_op(&s, NDV_UBN_OK, false));
    T(ndv_check_op(&s, NDV_DRAW, false));
    T(ndv_check_op(&s, NDV_DRAW_EX, false));
    T(ndv_check_op(&s, NDV_BND_INVRES, false));
    T(ndv_check_op(&s, NDV_BND_ERR, true));
    T(ndv_check_op(&s, NDV_UB0_ERR, true));
    T(ndv_check_op(&s, NDV_UBN_ERR, true));
    T(ndv_check_op(&s, NDV_PIP_ERR, true));
    sg_end_pass();
    sg_commit();

    const ndv_op_t ops[] = {
        NDV_PIP_OK, NDV_PIP_ERR,
        NDV_BND_OK, NDV_BND_ERR, NDV_BND_INVRES,
        NDV_UB0_OK, NDV_UB0_ERR,
        NDV_UBN_OK, NDV_UBN_ERR,
        NDV_DRAW, NDV_DRAW_EX,
    };
    const int num_failed = ndv_run_sequences(&s, ndv_render_pass(), ops, (int)(sizeof(ops) / sizeof(ops[0])));
    T(num_failed == 0);
    sg_shutdown();
}

UTEST(sokol_gfx, next_draw_valid_compute_pass) {
    setup_with_compute(&(sg_desc){0});
    const ndv_setup_t s = ndv_create_compute_setup();
    T(sg_query_pipeline_state(s.pip_ok) == SG_RESOURCESTATE_VALID);
    T(sg_query_pipeline_state(s.pip_err) == SG_RESOURCESTATE_FAILED);
    T(num_log_called == 0);

    // the error ops must cause validation errors, the other ops not
    sg_begin_pass(ndv_compute_pass());
    T(ndv_check_op(&s, NDV_PIP_OK, false));
    T(ndv_check_op(&s, NDV_BND_OK, false));
    T(ndv_check_op(&s, NDV_UB0_OK, false));
    T(ndv_check_op(&s, NDV_UBN_OK, false));
    T(ndv_check_op(&s, NDV_DISPATCH, false));
    T(ndv_check_op(&s, NDV_BND_INVRES, false));
    T(ndv_check_op(&s, NDV_BND_ERR, true));
    T(ndv_check_op(&s, NDV_UB0_ERR, true));
    T(ndv_check_op(&s, NDV_UBN_ERR, true));
    T(ndv_check_op(&s, NDV_PIP_ERR, true));
    sg_end_pass();
    sg_commit();

    const ndv_op_t ops[] = {
        NDV_PIP_OK, NDV_PIP_ERR,
        NDV_BND_OK, NDV_BND_ERR, NDV_BND_INVRES,
        NDV_UB0_OK, NDV_UB0_ERR,
        NDV_UBN_OK, NDV_UBN_ERR,
        NDV_DISPATCH,
    };
    const int num_failed = ndv_run_sequences(&s, ndv_compute_pass(), ops, (int)(sizeof(ops) / sizeof(ops[0])));
    T(num_failed == 0);
    sg_shutdown();
}

// sg_draw_indirect() tests
typedef struct {
    sg_buffer vbuf;
    sg_buffer ibuf;
    sg_buffer indirect_buf;     // 32 bytes, usage.indirect_buffer
    sg_pipeline pip;            // non-indexed, 16 bytes per indirect item
    sg_pipeline indexed_pip;    // indexed, 20 bytes per indirect item
} draw_indirect_setup_t;

static draw_indirect_setup_t create_draw_indirect_setup(void) {
    draw_indirect_setup_t s = {0};
    const float vertices[12] = {0};
    const uint16_t indices[4] = {0};
    const uint32_t args[8] = {0};
    s.vbuf = sg_make_buffer(&(sg_buffer_desc){ .data = SG_RANGE(vertices) });
    s.ibuf = sg_make_buffer(&(sg_buffer_desc){ .usage.index_buffer = true, .data = SG_RANGE(indices) });
    s.indirect_buf = sg_make_buffer(&(sg_buffer_desc){ .usage.indirect_buffer = true, .data = SG_RANGE(args) });
    s.pip = sg_make_pipeline(&(sg_pipeline_desc){
        .shader = sg_make_shader(&(sg_shader_desc){0}),
        .layout.attrs[0].format = SG_VERTEXFORMAT_FLOAT3,
    });
    s.indexed_pip = sg_make_pipeline(&(sg_pipeline_desc){
        .shader = sg_make_shader(&(sg_shader_desc){0}),
        .layout.attrs[0].format = SG_VERTEXFORMAT_FLOAT3,
        .index_type = SG_INDEXTYPE_UINT16,
    });
    return s;
}

static void apply_draw_indirect(const draw_indirect_setup_t* s, bool indexed) {
    if (indexed) {
        sg_apply_pipeline(s->indexed_pip);
        sg_apply_bindings(&(sg_bindings){ .vertex_buffers[0] = s->vbuf, .index_buffer = s->ibuf });
    } else {
        sg_apply_pipeline(s->pip);
        sg_apply_bindings(&(sg_bindings){ .vertex_buffers[0] = s->vbuf });
    }
}

UTEST(sokol_gfx, draw_indirect_setup_valid) {
    setup_with_compute(&(sg_desc){0});
    const draw_indirect_setup_t s = create_draw_indirect_setup();
    T(sg_query_buffer_state(s.vbuf) == SG_RESOURCESTATE_VALID);
    T(sg_query_buffer_state(s.ibuf) == SG_RESOURCESTATE_VALID);
    T(sg_query_buffer_state(s.indirect_buf) == SG_RESOURCESTATE_VALID);
    T(sg_query_pipeline_state(s.pip) == SG_RESOURCESTATE_VALID);
    T(sg_query_pipeline_state(s.indexed_pip) == SG_RESOURCESTATE_VALID);
    T(num_log_called == 0);
    sg_shutdown();
}

// valid offsets up to the last item in the buffer, non-indexed and indexed
UTEST(sokol_gfx, draw_indirect_ok) {
    setup_with_compute(&(sg_desc){0});
    const draw_indirect_setup_t s = create_draw_indirect_setup();
    sg_begin_pass(ndv_render_pass());
    apply_draw_indirect(&s, false);
    sg_draw_indirect(s.indirect_buf, 0);
    sg_draw_indirect(s.indirect_buf, 16);   // 16 + 16 == 32
    apply_draw_indirect(&s, true);
    sg_draw_indirect(s.indirect_buf, 0);
    sg_draw_indirect(s.indirect_buf, 12);   // 12 + 20 == 32
    sg_end_pass();
    T(sg_query_stats().cur_frame.num_draw_indirect == 4);
    sg_commit();
    T(num_log_called == 0);
    sg_shutdown();
}

UTEST(sokol_gfx, draw_indirect_offset_range) {
    setup_with_compute(&(sg_desc){0});
    const draw_indirect_setup_t s = create_draw_indirect_setup();
    sg_begin_pass(ndv_render_pass());
    apply_draw_indirect(&s, false);
    reset_log_items();
    sg_draw_indirect(s.indirect_buf, 20);   // 20 + 16 > 32
    T(log_items[0] == SG_LOGITEM_VALIDATE_DRAW_INDIRECT_OFFSET_RANGE);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_end_pass();
    sg_commit();
    sg_shutdown();
}

// indexed draws use the larger sg_draw_indirect_indexed_args item size
UTEST(sokol_gfx, draw_indirect_indexed_offset_range) {
    setup_with_compute(&(sg_desc){0});
    const draw_indirect_setup_t s = create_draw_indirect_setup();
    sg_begin_pass(ndv_render_pass());
    apply_draw_indirect(&s, true);
    reset_log_items();
    sg_draw_indirect(s.indirect_buf, 16);   // 16 + 20 > 32 (ok for non-indexed)
    T(log_items[0] == SG_LOGITEM_VALIDATE_DRAW_INDIRECT_OFFSET_RANGE);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_end_pass();
    sg_commit();
    sg_shutdown();
}

// indexed indirect draws with an index buffer offset need sg_features.draw_indirect_index_buffer_offset
UTEST(sokol_gfx, draw_indirect_index_buffer_offset_not_supported) {
    setup_with_compute(&(sg_desc){0});
    _sg.features.draw_indirect_index_buffer_offset = false;
    const draw_indirect_setup_t s = create_draw_indirect_setup();
    sg_begin_pass(ndv_render_pass());
    sg_apply_pipeline(s.indexed_pip);
    sg_apply_bindings(&(sg_bindings){ .vertex_buffers[0] = s.vbuf, .index_buffer = s.ibuf, .index_buffer_offset = 4 });
    // direct draws are not affected
    reset_log_items();
    sg_draw(0, 2, 1);
    T(num_log_called == 0);
    sg_draw_indirect(s.indirect_buf, 0);
    T(log_items[0] == SG_LOGITEM_VALIDATE_DRAW_INDIRECT_INDEX_BUFFER_OFFSET);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    // the same draw without index buffer offset is ok
    sg_apply_bindings(&(sg_bindings){ .vertex_buffers[0] = s.vbuf, .index_buffer = s.ibuf });
    reset_log_items();
    sg_draw_indirect(s.indirect_buf, 0);
    T(num_log_called == 0);
    sg_end_pass();
    sg_commit();
    sg_shutdown();
}

UTEST(sokol_gfx, draw_indirect_index_buffer_offset_supported) {
    setup_with_compute(&(sg_desc){0});
    _sg.features.draw_indirect_index_buffer_offset = true;
    const draw_indirect_setup_t s = create_draw_indirect_setup();
    sg_begin_pass(ndv_render_pass());
    sg_apply_pipeline(s.indexed_pip);
    sg_apply_bindings(&(sg_bindings){ .vertex_buffers[0] = s.vbuf, .index_buffer = s.ibuf, .index_buffer_offset = 4 });
    reset_log_items();
    sg_draw_indirect(s.indirect_buf, 0);
    T(num_log_called == 0);
    sg_end_pass();
    sg_commit();
    sg_shutdown();
}

// the index buffer offset is ignored for non-indexed indirect draws
UTEST(sokol_gfx, draw_indirect_index_buffer_offset_non_indexed) {
    setup_with_compute(&(sg_desc){0});
    _sg.features.draw_indirect_index_buffer_offset = false;
    const draw_indirect_setup_t s = create_draw_indirect_setup();
    sg_begin_pass(ndv_render_pass());
    sg_apply_pipeline(s.pip);
    sg_apply_bindings(&(sg_bindings){ .vertex_buffers[0] = s.vbuf, .index_buffer_offset = 4 });
    reset_log_items();
    sg_draw_indirect(s.indirect_buf, 0);
    T(num_log_called == 0);
    sg_end_pass();
    sg_commit();
    sg_shutdown();
}

// sg_apply_pipeline() resets the recorded index buffer offset
UTEST(sokol_gfx, draw_indirect_index_buffer_offset_reset_by_apply_pipeline) {
    setup_with_compute(&(sg_desc){0});
    _sg.features.draw_indirect_index_buffer_offset = false;
    const draw_indirect_setup_t s = create_draw_indirect_setup();
    sg_begin_pass(ndv_render_pass());
    sg_apply_pipeline(s.indexed_pip);
    sg_apply_bindings(&(sg_bindings){ .vertex_buffers[0] = s.vbuf, .index_buffer = s.ibuf, .index_buffer_offset = 4 });
    // no sg_apply_bindings() after the 2nd sg_apply_pipeline(): only the missing bindings are reported
    sg_apply_pipeline(s.indexed_pip);
    reset_log_items();
    sg_draw_indirect(s.indirect_buf, 0);
    T(log_items[0] == SG_LOGITEM_VALIDATE_DRAW_INDIRECT_REQUIRED_BINDINGS_OR_UNIFORMS_MISSING);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_end_pass();
    sg_commit();
    sg_shutdown();
}

// negative offsets must only report OFFSET_RANGE (no OFFSET_MULTIPLE_4, no assert)
UTEST(sokol_gfx, draw_indirect_offset_negative) {
    setup_with_compute(&(sg_desc){0});
    const draw_indirect_setup_t s = create_draw_indirect_setup();
    sg_begin_pass(ndv_render_pass());
    apply_draw_indirect(&s, false);
    reset_log_items();
    sg_draw_indirect(s.indirect_buf, -4);
    T(log_items[0] == SG_LOGITEM_VALIDATE_DRAW_INDIRECT_OFFSET_RANGE);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    reset_log_items();
    sg_draw_indirect(s.indirect_buf, -2);
    T(log_items[0] == SG_LOGITEM_VALIDATE_DRAW_INDIRECT_OFFSET_RANGE);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_end_pass();
    sg_commit();
    sg_shutdown();
}

// very large offsets must not overflow in the range check
UTEST(sokol_gfx, draw_indirect_offset_large) {
    setup_with_compute(&(sg_desc){0});
    const draw_indirect_setup_t s = create_draw_indirect_setup();
    sg_begin_pass(ndv_render_pass());
    apply_draw_indirect(&s, true);
    reset_log_items();
    sg_draw_indirect(s.indirect_buf, INT_MAX - 3);  // multiple of 4
    T(log_items[0] == SG_LOGITEM_VALIDATE_DRAW_INDIRECT_OFFSET_RANGE);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_end_pass();
    sg_commit();
    sg_shutdown();
}

UTEST(sokol_gfx, draw_indirect_offset_multiple_4) {
    setup_with_compute(&(sg_desc){0});
    const draw_indirect_setup_t s = create_draw_indirect_setup();
    sg_begin_pass(ndv_render_pass());
    apply_draw_indirect(&s, false);
    reset_log_items();
    sg_draw_indirect(s.indirect_buf, 2);
    T(log_items[0] == SG_LOGITEM_VALIDATE_DRAW_INDIRECT_OFFSET_MULTIPLE_4);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_end_pass();
    sg_commit();
    sg_shutdown();
}

UTEST(sokol_gfx, draw_indirect_buffer_usage) {
    setup_with_compute(&(sg_desc){0});
    const draw_indirect_setup_t s = create_draw_indirect_setup();
    sg_begin_pass(ndv_render_pass());
    apply_draw_indirect(&s, false);
    reset_log_items();
    sg_draw_indirect(s.vbuf, 0);
    T(log_items[0] == SG_LOGITEM_VALIDATE_DRAW_INDIRECT_BUFFER_USAGE);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_end_pass();
    sg_commit();
    sg_shutdown();
}

UTEST(sokol_gfx, draw_indirect_required_bindings_missing) {
    setup_with_compute(&(sg_desc){0});
    const draw_indirect_setup_t s = create_draw_indirect_setup();
    sg_begin_pass(ndv_render_pass());
    sg_apply_pipeline(s.pip);
    reset_log_items();
    sg_draw_indirect(s.indirect_buf, 0);
    T(log_items[0] == SG_LOGITEM_VALIDATE_DRAW_INDIRECT_REQUIRED_BINDINGS_OR_UNIFORMS_MISSING);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_end_pass();
    sg_commit();
    sg_shutdown();
}

UTEST(sokol_gfx, draw_indirect_write_buffer_transient_missing) {
    setup_with_compute(&(sg_desc){0});
    const draw_indirect_setup_t s = create_draw_indirect_setup();
    sg_buffer buf = create_write_transient_test_buffer();
    sg_pipeline pip = create_write_transient_test_pipeline();
    sg_begin_pass(ndv_render_pass());
    sg_apply_pipeline(pip);
    sg_apply_bindings(&(sg_bindings){ .vertex_buffers[0] = buf });
    reset_log_items();
    sg_draw_indirect(s.indirect_buf, 0);
    T(log_items[0] == SG_LOGITEM_VALIDATE_DRAW_INDIRECT_WRITE_BUFFER_TRANSIENT_MISSING);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_end_pass();
    sg_commit();
    sg_shutdown();
}

// a destroyed indirect buffer is an error, but not a validation error
UTEST(sokol_gfx, draw_indirect_buffer_alive) {
    setup_with_compute(&(sg_desc){0});
    const draw_indirect_setup_t s = create_draw_indirect_setup();
    sg_destroy_buffer(s.indirect_buf);
    sg_begin_pass(ndv_render_pass());
    apply_draw_indirect(&s, false);
    reset_log_items();
    sg_draw_indirect(s.indirect_buf, 0);
    T(log_items[0] == SG_LOGITEM_DRAW_INDIRECT_BUFFER_ALIVE);
    T(num_log_called == 1);
    sg_end_pass();
    sg_commit();
    sg_shutdown();
}

// an indirect buffer in failed state silently skips the draw
UTEST(sokol_gfx, draw_indirect_buffer_failed_silent) {
    setup_with_compute(&(sg_desc){0});
    const draw_indirect_setup_t s = create_draw_indirect_setup();
    sg_buffer failed_buf = sg_alloc_buffer();
    sg_fail_buffer(failed_buf);
    sg_begin_pass(ndv_render_pass());
    apply_draw_indirect(&s, false);
    reset_log_items();
    sg_draw_indirect(failed_buf, 0);
    T(num_log_called == 0);
    sg_end_pass();
    sg_commit();
    sg_shutdown();
}

// when the draw is skipped (here: failed vertex buffer), no buffer checks run
UTEST(sokol_gfx, draw_indirect_skipdraw_silent) {
    setup_with_compute(&(sg_desc){0});
    const draw_indirect_setup_t s = create_draw_indirect_setup();
    sg_buffer failed_vbuf = sg_alloc_buffer();
    sg_fail_buffer(failed_vbuf);
    sg_destroy_buffer(s.indirect_buf);
    sg_begin_pass(ndv_render_pass());
    sg_apply_pipeline(s.pip);
    sg_apply_bindings(&(sg_bindings){ .vertex_buffers[0] = failed_vbuf });
    reset_log_items();
    sg_draw_indirect(s.indirect_buf, 0);
    T(num_log_called == 0);
    sg_end_pass();
    sg_commit();
    sg_shutdown();
}

// outside a pass the draw is silently skipped
UTEST(sokol_gfx, draw_indirect_outside_pass_silent) {
    setup_with_compute(&(sg_desc){0});
    const draw_indirect_setup_t s = create_draw_indirect_setup();
    reset_log_items();
    sg_draw_indirect(s.indirect_buf, 0);
    T(num_log_called == 0);
    sg_shutdown();
}

// sg_dispatch_indirect() tests
typedef struct {
    sg_buffer indirect_buf;     // 16 bytes, usage.indirect_buffer + usage.storage_buffer
    sg_view indirect_view;      // storage buffer view on indirect_buf
    sg_buffer sbuf;             // storage buffer without usage.indirect_buffer
    sg_view sbuf_view;          // storage buffer view on sbuf
    sg_pipeline pip;            // compute, views[0]: readonly
    sg_pipeline rw_pip;         // compute, views[0]: read/write
} dispatch_indirect_setup_t;

static dispatch_indirect_setup_t create_dispatch_indirect_setup(void) {
    dispatch_indirect_setup_t s = {0};
    s.indirect_buf = sg_make_buffer(&(sg_buffer_desc){
        .usage = { .indirect_buffer = true, .storage_buffer = true },
        .size = 16,
    });
    s.indirect_view = sg_make_view(&(sg_view_desc){ .storage_buffer.buffer = s.indirect_buf });
    s.sbuf = sg_make_buffer(&(sg_buffer_desc){ .usage.storage_buffer = true, .size = 64 });
    s.sbuf_view = sg_make_view(&(sg_view_desc){ .storage_buffer.buffer = s.sbuf });
    s.pip = sg_make_pipeline(&(sg_pipeline_desc){
        .compute = true,
        .shader = sg_make_shader(&(sg_shader_desc){
            .compute_func.source = "cs",
            .views[0].storage_buffer = { .stage = SG_SHADERSTAGE_COMPUTE, .readonly = true },
        }),
    });
    s.rw_pip = sg_make_pipeline(&(sg_pipeline_desc){
        .compute = true,
        .shader = sg_make_shader(&(sg_shader_desc){
            .compute_func.source = "cs",
            .views[0].storage_buffer = { .stage = SG_SHADERSTAGE_COMPUTE, .readonly = false },
        }),
    });
    return s;
}

static void apply_dispatch_indirect(const dispatch_indirect_setup_t* s) {
    sg_apply_pipeline(s->pip);
    sg_apply_bindings(&(sg_bindings){ .views[0] = s->sbuf_view });
}

UTEST(sokol_gfx, dispatch_indirect_setup_valid) {
    setup_with_compute(&(sg_desc){0});
    const dispatch_indirect_setup_t s = create_dispatch_indirect_setup();
    T(sg_query_buffer_state(s.indirect_buf) == SG_RESOURCESTATE_VALID);
    T(sg_query_view_state(s.indirect_view) == SG_RESOURCESTATE_VALID);
    T(sg_query_buffer_state(s.sbuf) == SG_RESOURCESTATE_VALID);
    T(sg_query_view_state(s.sbuf_view) == SG_RESOURCESTATE_VALID);
    T(sg_query_pipeline_state(s.pip) == SG_RESOURCESTATE_VALID);
    T(sg_query_pipeline_state(s.rw_pip) == SG_RESOURCESTATE_VALID);
    T(num_log_called == 0);
    sg_shutdown();
}

UTEST(sokol_gfx, dispatch_indirect_ok) {
    setup_with_compute(&(sg_desc){0});
    const dispatch_indirect_setup_t s = create_dispatch_indirect_setup();
    sg_begin_pass(ndv_compute_pass());
    apply_dispatch_indirect(&s);
    sg_dispatch_indirect(s.indirect_buf, 0);
    sg_dispatch_indirect(s.indirect_buf, 4);    // 4 + 12 == 16
    sg_end_pass();
    T(sg_query_stats().cur_frame.num_dispatch_indirect == 2);
    sg_commit();
    T(num_log_called == 0);
    sg_shutdown();
}

// a compute shader writes the dispatch args, a following dispatch reads them
UTEST(sokol_gfx, dispatch_indirect_after_storage_write_ok) {
    setup_with_compute(&(sg_desc){0});
    const dispatch_indirect_setup_t s = create_dispatch_indirect_setup();
    sg_begin_pass(ndv_compute_pass());
    sg_apply_pipeline(s.rw_pip);
    sg_apply_bindings(&(sg_bindings){ .views[0] = s.indirect_view });
    sg_dispatch(1, 1, 1);
    apply_dispatch_indirect(&s);
    sg_dispatch_indirect(s.indirect_buf, 0);
    sg_end_pass();
    sg_commit();
    T(num_log_called == 0);
    sg_shutdown();
}

UTEST(sokol_gfx, dispatch_indirect_offset_range) {
    setup_with_compute(&(sg_desc){0});
    const dispatch_indirect_setup_t s = create_dispatch_indirect_setup();
    sg_begin_pass(ndv_compute_pass());
    apply_dispatch_indirect(&s);
    reset_log_items();
    sg_dispatch_indirect(s.indirect_buf, 8);    // 8 + 12 > 16
    T(log_items[0] == SG_LOGITEM_VALIDATE_DISPATCH_INDIRECT_OFFSET_RANGE);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_end_pass();
    sg_commit();
    sg_shutdown();
}

// negative offsets must only report OFFSET_RANGE (no OFFSET_MULTIPLE_4, no assert)
UTEST(sokol_gfx, dispatch_indirect_offset_negative) {
    setup_with_compute(&(sg_desc){0});
    const dispatch_indirect_setup_t s = create_dispatch_indirect_setup();
    sg_begin_pass(ndv_compute_pass());
    apply_dispatch_indirect(&s);
    reset_log_items();
    sg_dispatch_indirect(s.indirect_buf, -4);
    T(log_items[0] == SG_LOGITEM_VALIDATE_DISPATCH_INDIRECT_OFFSET_RANGE);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    reset_log_items();
    sg_dispatch_indirect(s.indirect_buf, -2);
    T(log_items[0] == SG_LOGITEM_VALIDATE_DISPATCH_INDIRECT_OFFSET_RANGE);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_end_pass();
    sg_commit();
    sg_shutdown();
}

// very large offsets must not overflow in the range check
UTEST(sokol_gfx, dispatch_indirect_offset_large) {
    setup_with_compute(&(sg_desc){0});
    const dispatch_indirect_setup_t s = create_dispatch_indirect_setup();
    sg_begin_pass(ndv_compute_pass());
    apply_dispatch_indirect(&s);
    reset_log_items();
    sg_dispatch_indirect(s.indirect_buf, INT_MAX - 3);  // multiple of 4
    T(log_items[0] == SG_LOGITEM_VALIDATE_DISPATCH_INDIRECT_OFFSET_RANGE);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_end_pass();
    sg_commit();
    sg_shutdown();
}

UTEST(sokol_gfx, dispatch_indirect_offset_multiple_4) {
    setup_with_compute(&(sg_desc){0});
    const dispatch_indirect_setup_t s = create_dispatch_indirect_setup();
    sg_begin_pass(ndv_compute_pass());
    apply_dispatch_indirect(&s);
    reset_log_items();
    sg_dispatch_indirect(s.indirect_buf, 2);
    T(log_items[0] == SG_LOGITEM_VALIDATE_DISPATCH_INDIRECT_OFFSET_MULTIPLE_4);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_end_pass();
    sg_commit();
    sg_shutdown();
}

UTEST(sokol_gfx, dispatch_indirect_buffer_usage) {
    setup_with_compute(&(sg_desc){0});
    const dispatch_indirect_setup_t s = create_dispatch_indirect_setup();
    sg_begin_pass(ndv_compute_pass());
    apply_dispatch_indirect(&s);
    reset_log_items();
    sg_dispatch_indirect(s.sbuf, 0);
    T(log_items[0] == SG_LOGITEM_VALIDATE_DISPATCH_INDIRECT_BUFFER_USAGE);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_end_pass();
    sg_commit();
    sg_shutdown();
}

UTEST(sokol_gfx, draw_indirect_renderpass_expected) {
    setup_with_compute(&(sg_desc){0});
    const draw_indirect_setup_t s = create_draw_indirect_setup();
    const dispatch_indirect_setup_t cs = create_dispatch_indirect_setup();
    sg_begin_pass(ndv_compute_pass());
    // without an applied pipeline the draw is silently skipped before validation
    apply_dispatch_indirect(&cs);
    reset_log_items();
    sg_draw_indirect(s.indirect_buf, 0);
    T(log_items[0] == SG_LOGITEM_VALIDATE_DRAW_INDIRECT_RENDERPASS_EXPECTED);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_end_pass();
    sg_commit();
    sg_shutdown();
}

UTEST(sokol_gfx, dispatch_indirect_computepass_expected) {
    setup_with_compute(&(sg_desc){0});
    const dispatch_indirect_setup_t s = create_dispatch_indirect_setup();
    const draw_indirect_setup_t ds = create_draw_indirect_setup();
    sg_begin_pass(ndv_render_pass());
    // without an applied pipeline the dispatch is silently skipped before validation
    apply_draw_indirect(&ds, false);
    reset_log_items();
    sg_dispatch_indirect(s.indirect_buf, 0);
    T(log_items[0] == SG_LOGITEM_VALIDATE_DISPATCH_INDIRECT_COMPUTEPASS_EXPECTED);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_end_pass();
    sg_commit();
    sg_shutdown();
}

UTEST(sokol_gfx, dispatch_indirect_required_bindings_missing) {
    setup_with_compute(&(sg_desc){0});
    const dispatch_indirect_setup_t s = create_dispatch_indirect_setup();
    sg_begin_pass(ndv_compute_pass());
    sg_apply_pipeline(s.pip);
    reset_log_items();
    sg_dispatch_indirect(s.indirect_buf, 0);
    T(log_items[0] == SG_LOGITEM_VALIDATE_DISPATCH_INDIRECT_REQUIRED_BINDINGS_OR_UNIFORMS_MISSING);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_end_pass();
    sg_commit();
    sg_shutdown();
}

// the indirect buffer cannot be written by the same dispatch
UTEST(sokol_gfx, dispatch_indirect_buffer_vs_sbview_readwrite) {
    setup_with_compute(&(sg_desc){0});
    const dispatch_indirect_setup_t s = create_dispatch_indirect_setup();
    sg_begin_pass(ndv_compute_pass());
    sg_apply_pipeline(s.rw_pip);
    sg_apply_bindings(&(sg_bindings){ .views[0] = s.indirect_view });
    reset_log_items();
    sg_dispatch_indirect(s.indirect_buf, 0);
    T(log_items[0] == SG_LOGITEM_VALIDATE_DISPATCH_INDIRECT_BUFFER_VS_SBVIEW_READWRITE);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_end_pass();
    sg_commit();
    sg_shutdown();
}

// the read/write binding is still active after a plain dispatch
UTEST(sokol_gfx, dispatch_indirect_buffer_vs_sbview_readwrite_after_dispatch) {
    setup_with_compute(&(sg_desc){0});
    const dispatch_indirect_setup_t s = create_dispatch_indirect_setup();
    sg_begin_pass(ndv_compute_pass());
    sg_apply_pipeline(s.rw_pip);
    sg_apply_bindings(&(sg_bindings){ .views[0] = s.indirect_view });
    sg_dispatch(1, 1, 1);
    reset_log_items();
    sg_dispatch_indirect(s.indirect_buf, 0);
    T(log_items[0] == SG_LOGITEM_VALIDATE_DISPATCH_INDIRECT_BUFFER_VS_SBVIEW_READWRITE);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_end_pass();
    sg_commit();
    sg_shutdown();
}

// a readonly storage binding of the indirect buffer is allowed
UTEST(sokol_gfx, dispatch_indirect_buffer_vs_sbview_readonly_ok) {
    setup_with_compute(&(sg_desc){0});
    const dispatch_indirect_setup_t s = create_dispatch_indirect_setup();
    sg_begin_pass(ndv_compute_pass());
    sg_apply_pipeline(s.pip);
    sg_apply_bindings(&(sg_bindings){ .views[0] = s.indirect_view });
    sg_dispatch_indirect(s.indirect_buf, 0);
    sg_end_pass();
    sg_commit();
    T(num_log_called == 0);
    sg_shutdown();
}

// a read/write binding of another buffer is allowed
UTEST(sokol_gfx, dispatch_indirect_other_sbview_readwrite_ok) {
    setup_with_compute(&(sg_desc){0});
    const dispatch_indirect_setup_t s = create_dispatch_indirect_setup();
    sg_begin_pass(ndv_compute_pass());
    sg_apply_pipeline(s.rw_pip);
    sg_apply_bindings(&(sg_bindings){ .views[0] = s.sbuf_view });
    sg_dispatch_indirect(s.indirect_buf, 0);
    sg_end_pass();
    sg_commit();
    T(num_log_called == 0);
    sg_shutdown();
}

// after a new pipeline without bindings, the old read/write binding doesn't count
UTEST(sokol_gfx, dispatch_indirect_after_storage_write_new_pipeline_ok) {
    setup_with_compute(&(sg_desc){0});
    const dispatch_indirect_setup_t s = create_dispatch_indirect_setup();
    sg_pipeline nobind_pip = sg_make_pipeline(&(sg_pipeline_desc){
        .compute = true,
        .shader = sg_make_shader(&(sg_shader_desc){ .compute_func.source = "cs" }),
    });
    sg_begin_pass(ndv_compute_pass());
    sg_apply_pipeline(s.rw_pip);
    sg_apply_bindings(&(sg_bindings){ .views[0] = s.indirect_view });
    sg_dispatch(1, 1, 1);
    sg_apply_pipeline(nobind_pip);
    sg_dispatch_indirect(s.indirect_buf, 0);
    sg_end_pass();
    T(sg_query_stats().cur_frame.num_dispatch_indirect == 1);
    sg_commit();
    T(num_log_called == 0);
    sg_shutdown();
}

// the read/write binding doesn't carry over into the next compute pass
UTEST(sokol_gfx, dispatch_indirect_after_storage_write_next_pass_ok) {
    setup_with_compute(&(sg_desc){0});
    const dispatch_indirect_setup_t s = create_dispatch_indirect_setup();
    sg_begin_pass(ndv_compute_pass());
    sg_apply_pipeline(s.rw_pip);
    sg_apply_bindings(&(sg_bindings){ .views[0] = s.indirect_view });
    sg_dispatch(1, 1, 1);
    sg_end_pass();
    sg_begin_pass(ndv_compute_pass());
    apply_dispatch_indirect(&s);
    sg_dispatch_indirect(s.indirect_buf, 0);
    sg_end_pass();
    sg_commit();
    T(num_log_called == 0);
    sg_shutdown();
}

// a destroyed indirect buffer is an error, but not a validation error
UTEST(sokol_gfx, dispatch_indirect_buffer_alive) {
    setup_with_compute(&(sg_desc){0});
    const dispatch_indirect_setup_t s = create_dispatch_indirect_setup();
    sg_buffer dead_buf = sg_make_buffer(&(sg_buffer_desc){
        .usage = { .indirect_buffer = true, .storage_buffer = true },
        .size = 16,
    });
    sg_destroy_buffer(dead_buf);
    sg_begin_pass(ndv_compute_pass());
    apply_dispatch_indirect(&s);
    reset_log_items();
    sg_dispatch_indirect(dead_buf, 0);
    T(log_items[0] == SG_LOGITEM_DISPATCH_INDIRECT_BUFFER_ALIVE);
    T(num_log_called == 1);
    sg_end_pass();
    sg_commit();
    sg_shutdown();
}

// an indirect buffer in failed state silently skips the dispatch
UTEST(sokol_gfx, dispatch_indirect_buffer_failed_silent) {
    setup_with_compute(&(sg_desc){0});
    const dispatch_indirect_setup_t s = create_dispatch_indirect_setup();
    sg_buffer failed_buf = sg_alloc_buffer();
    sg_fail_buffer(failed_buf);
    sg_begin_pass(ndv_compute_pass());
    apply_dispatch_indirect(&s);
    reset_log_items();
    sg_dispatch_indirect(failed_buf, 0);
    T(num_log_called == 0);
    sg_end_pass();
    sg_commit();
    sg_shutdown();
}

// outside a pass the dispatch is silently skipped
UTEST(sokol_gfx, dispatch_indirect_outside_pass_silent) {
    setup_with_compute(&(sg_desc){0});
    const dispatch_indirect_setup_t s = create_dispatch_indirect_setup();
    reset_log_items();
    sg_dispatch_indirect(s.indirect_buf, 0);
    T(num_log_called == 0);
    sg_shutdown();
}

// usage.write_transient indirect buffers must be written in the current frame
static sg_buffer create_transient_indirect_buffer(bool with_storage) {
    return sg_make_buffer(&(sg_buffer_desc){
        .usage = { .indirect_buffer = true, .storage_buffer = with_storage, .write_transient = true },
        .size = 32,
    });
}

static void write_transient_indirect_buffer(sg_buffer buf) {
    const uint32_t args[8] = { 3, 1, 0, 0 };
    sg_write_buffer_transient(&(sg_write_buffer_desc){ .src.data = SG_RANGE(args), .dst.buffer = buf });
}

UTEST(sokol_gfx, draw_indirect_buffer_transient_missing) {
    setup_with_compute(&(sg_desc){0});
    const draw_indirect_setup_t s = create_draw_indirect_setup();
    sg_buffer buf = create_transient_indirect_buffer(false);
    sg_begin_pass(ndv_render_pass());
    apply_draw_indirect(&s, false);
    reset_log_items();
    sg_draw_indirect(buf, 0);
    T(log_items[0] == SG_LOGITEM_VALIDATE_DRAW_INDIRECT_BUFFER_WRITE_BUFFER_TRANSIENT_MISSING);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_end_pass();
    sg_commit();
    sg_shutdown();
}

UTEST(sokol_gfx, draw_indirect_buffer_transient_ok) {
    setup_with_compute(&(sg_desc){0});
    const draw_indirect_setup_t s = create_draw_indirect_setup();
    sg_buffer buf = create_transient_indirect_buffer(false);
    write_transient_indirect_buffer(buf);
    sg_begin_pass(ndv_render_pass());
    apply_draw_indirect(&s, false);
    reset_log_items();
    sg_draw_indirect(buf, 0);
    sg_draw_indirect(buf, 16);
    T(num_log_called == 0);
    sg_end_pass();
    sg_commit();
    sg_shutdown();
}

// a write in the previous frame doesn't count
UTEST(sokol_gfx, draw_indirect_buffer_transient_previous_frame) {
    setup_with_compute(&(sg_desc){0});
    const draw_indirect_setup_t s = create_draw_indirect_setup();
    sg_buffer buf = create_transient_indirect_buffer(false);
    write_transient_indirect_buffer(buf);
    sg_begin_pass(ndv_render_pass());
    apply_draw_indirect(&s, false);
    sg_draw_indirect(buf, 0);
    sg_end_pass();
    sg_commit();
    T(num_log_called == 0);
    sg_begin_pass(ndv_render_pass());
    apply_draw_indirect(&s, false);
    reset_log_items();
    sg_draw_indirect(buf, 0);
    T(log_items[0] == SG_LOGITEM_VALIDATE_DRAW_INDIRECT_BUFFER_WRITE_BUFFER_TRANSIENT_MISSING);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_end_pass();
    sg_commit();
    sg_shutdown();
}

UTEST(sokol_gfx, dispatch_indirect_buffer_transient_missing) {
    setup_with_compute(&(sg_desc){0});
    const dispatch_indirect_setup_t s = create_dispatch_indirect_setup();
    sg_buffer buf = create_transient_indirect_buffer(false);
    sg_begin_pass(ndv_compute_pass());
    apply_dispatch_indirect(&s);
    reset_log_items();
    sg_dispatch_indirect(buf, 0);
    T(log_items[0] == SG_LOGITEM_VALIDATE_DISPATCH_INDIRECT_BUFFER_WRITE_BUFFER_TRANSIENT_MISSING);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_end_pass();
    sg_commit();
    sg_shutdown();
}

UTEST(sokol_gfx, dispatch_indirect_buffer_transient_ok) {
    setup_with_compute(&(sg_desc){0});
    const dispatch_indirect_setup_t s = create_dispatch_indirect_setup();
    sg_buffer buf = create_transient_indirect_buffer(false);
    write_transient_indirect_buffer(buf);
    sg_begin_pass(ndv_compute_pass());
    apply_dispatch_indirect(&s);
    reset_log_items();
    sg_dispatch_indirect(buf, 0);
    sg_dispatch_indirect(buf, 20);
    T(num_log_called == 0);
    sg_end_pass();
    sg_commit();
    sg_shutdown();
}

UTEST(sokol_gfx, dispatch_indirect_buffer_transient_previous_frame) {
    setup_with_compute(&(sg_desc){0});
    const dispatch_indirect_setup_t s = create_dispatch_indirect_setup();
    sg_buffer buf = create_transient_indirect_buffer(false);
    write_transient_indirect_buffer(buf);
    sg_begin_pass(ndv_compute_pass());
    apply_dispatch_indirect(&s);
    sg_dispatch_indirect(buf, 0);
    sg_end_pass();
    sg_commit();
    T(num_log_called == 0);
    sg_begin_pass(ndv_compute_pass());
    apply_dispatch_indirect(&s);
    reset_log_items();
    sg_dispatch_indirect(buf, 0);
    T(log_items[0] == SG_LOGITEM_VALIDATE_DISPATCH_INDIRECT_BUFFER_WRITE_BUFFER_TRANSIENT_MISSING);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_end_pass();
    sg_commit();
    sg_shutdown();
}

// an unwritten buffer which is both bound and used as indirect buffer
// triggers both the indirect-buffer and the bound-buffer check
UTEST(sokol_gfx, dispatch_indirect_buffer_transient_missing_and_bound) {
    setup_with_compute(&(sg_desc){0});
    const dispatch_indirect_setup_t s = create_dispatch_indirect_setup();
    sg_buffer buf = create_transient_indirect_buffer(true);
    sg_view view = sg_make_view(&(sg_view_desc){ .storage_buffer.buffer = buf });
    sg_begin_pass(ndv_compute_pass());
    sg_apply_pipeline(s.pip);
    sg_apply_bindings(&(sg_bindings){ .views[0] = view });
    reset_log_items();
    sg_dispatch_indirect(buf, 0);
    T(log_items[0] == SG_LOGITEM_VALIDATE_DISPATCH_INDIRECT_BUFFER_WRITE_BUFFER_TRANSIENT_MISSING);
    T(log_items[1] == SG_LOGITEM_VALIDATE_DISPATCH_INDIRECT_WRITE_BUFFER_TRANSIENT_MISSING);
    T(log_items[2] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 3);
    sg_end_pass();
    sg_commit();
    sg_shutdown();
}

// sg_write_buffer_transient() is not allowed after the buffer was used
// in a draw/dispatch-indirect call in the same frame
UTEST(sokol_gfx, draw_indirect_write_buffer_transient_after_use) {
    setup_with_compute(&(sg_desc){0});
    const draw_indirect_setup_t s = create_draw_indirect_setup();
    sg_buffer buf = create_transient_indirect_buffer(false);
    write_transient_indirect_buffer(buf);
    sg_begin_pass(ndv_render_pass());
    apply_draw_indirect(&s, false);
    sg_draw_indirect(buf, 0);
    T(num_log_called == 0);
    reset_log_items();
    write_transient_indirect_buffer(buf);
    T(log_items[0] == SG_LOGITEM_VALIDATE_WRITEBUFFERTRANSIENT_WRITE_BEFORE_INDIRECT);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_end_pass();
    sg_commit();
    sg_shutdown();
}

UTEST(sokol_gfx, dispatch_indirect_write_buffer_transient_after_use) {
    setup_with_compute(&(sg_desc){0});
    const dispatch_indirect_setup_t s = create_dispatch_indirect_setup();
    sg_buffer buf = create_transient_indirect_buffer(false);
    write_transient_indirect_buffer(buf);
    sg_begin_pass(ndv_compute_pass());
    apply_dispatch_indirect(&s);
    sg_dispatch_indirect(buf, 0);
    T(num_log_called == 0);
    reset_log_items();
    write_transient_indirect_buffer(buf);
    T(log_items[0] == SG_LOGITEM_VALIDATE_WRITEBUFFERTRANSIENT_WRITE_BEFORE_INDIRECT);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_end_pass();
    sg_commit();
    sg_shutdown();
}

// the write-before-indirect rule also applies outside the pass
UTEST(sokol_gfx, dispatch_indirect_write_buffer_transient_after_pass) {
    setup_with_compute(&(sg_desc){0});
    const dispatch_indirect_setup_t s = create_dispatch_indirect_setup();
    sg_buffer buf = create_transient_indirect_buffer(false);
    write_transient_indirect_buffer(buf);
    sg_begin_pass(ndv_compute_pass());
    apply_dispatch_indirect(&s);
    sg_dispatch_indirect(buf, 0);
    sg_end_pass();
    reset_log_items();
    write_transient_indirect_buffer(buf);
    T(log_items[0] == SG_LOGITEM_VALIDATE_WRITEBUFFERTRANSIENT_WRITE_BEFORE_INDIRECT);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_commit();
    sg_shutdown();
}

// a write in the next frame is allowed again
UTEST(sokol_gfx, draw_indirect_write_buffer_transient_next_frame_ok) {
    setup_with_compute(&(sg_desc){0});
    const draw_indirect_setup_t s = create_draw_indirect_setup();
    sg_buffer buf = create_transient_indirect_buffer(false);
    for (int frame = 0; frame < 3; frame++) {
        write_transient_indirect_buffer(buf);
        sg_begin_pass(ndv_render_pass());
        apply_draw_indirect(&s, false);
        sg_draw_indirect(buf, 0);
        sg_end_pass();
        sg_commit();
    }
    T(num_log_called == 0);
    sg_shutdown();
}

// multiple writes before the first indirect use are allowed
UTEST(sokol_gfx, draw_indirect_write_buffer_transient_multiple_writes_ok) {
    setup_with_compute(&(sg_desc){0});
    const draw_indirect_setup_t s = create_draw_indirect_setup();
    sg_buffer buf = create_transient_indirect_buffer(false);
    const uint32_t args[4] = { 3, 1, 0, 0 };
    sg_write_buffer_transient(&(sg_write_buffer_desc){ .src.data = SG_RANGE(args), .dst.buffer = buf });
    sg_write_buffer_transient(&(sg_write_buffer_desc){ .src.data = SG_RANGE(args), .dst = { .buffer = buf, .offset = 16 } });
    sg_begin_pass(ndv_render_pass());
    apply_draw_indirect(&s, false);
    sg_draw_indirect(buf, 0);
    sg_draw_indirect(buf, 16);
    sg_end_pass();
    sg_commit();
    T(num_log_called == 0);
    sg_shutdown();
}

// a skipped draw (here: failed vertex buffer) doesn't count as use
UTEST(sokol_gfx, draw_indirect_write_buffer_transient_after_skipped_draw_ok) {
    setup_with_compute(&(sg_desc){0});
    const draw_indirect_setup_t s = create_draw_indirect_setup();
    sg_buffer buf = create_transient_indirect_buffer(false);
    sg_buffer failed_vbuf = sg_alloc_buffer();
    sg_fail_buffer(failed_vbuf);
    write_transient_indirect_buffer(buf);
    sg_begin_pass(ndv_render_pass());
    sg_apply_pipeline(s.pip);
    sg_apply_bindings(&(sg_bindings){ .vertex_buffers[0] = failed_vbuf });
    sg_draw_indirect(buf, 0);
    sg_end_pass();
    reset_log_items();
    write_transient_indirect_buffer(buf);
    T(num_log_called == 0);
    sg_commit();
    sg_shutdown();
}

// sg_apply_stencil_ref() and sg_apply_blend_color() tests
//
// Both functions have the same validation rules, the tests run each
// scenario for both functions.
typedef struct {
    void (*apply)(void);
    sg_log_item renderpass_expected;
    sg_log_item no_pipeline;
    sg_log_item pipeline_alive;
} dyn_case_t;

static void dyn_apply_stencil_ref(void) {
    sg_apply_stencil_ref(0x7F);
}

static void dyn_apply_blend_color(void) {
    sg_apply_blend_color((sg_color){ 0.25f, 0.5f, 0.75f, 1.0f });
}

#define DYN_NUM_CASES (2)
static const dyn_case_t dyn_cases[DYN_NUM_CASES] = {
    {
        .apply = dyn_apply_stencil_ref,
        .renderpass_expected = SG_LOGITEM_VALIDATE_ASREF_RENDERPASS_EXPECTED,
        .no_pipeline = SG_LOGITEM_VALIDATE_ASREF_NO_PIPELINE,
        .pipeline_alive = SG_LOGITEM_VALIDATE_ASREF_PIPELINE_ALIVE,
    },
    {
        .apply = dyn_apply_blend_color,
        .renderpass_expected = SG_LOGITEM_VALIDATE_ABC_RENDERPASS_EXPECTED,
        .no_pipeline = SG_LOGITEM_VALIDATE_ABC_NO_PIPELINE,
        .pipeline_alive = SG_LOGITEM_VALIDATE_ABC_PIPELINE_ALIVE,
    },
};

// valid calls before and after sg_apply_bindings() don't affect the next draw
UTEST(sokol_gfx, dyn_state_ok) {
    for (int i = 0; i < DYN_NUM_CASES; i++) {
        const dyn_case_t* c = &dyn_cases[i];
        setup(&(sg_desc){0});
        sg_pipeline pip = create_pipeline();
        sg_buffer vbuf = create_buffer();
        sg_begin_pass(ndv_render_pass());
        sg_apply_pipeline(pip);
        c->apply();
        sg_apply_bindings(&(sg_bindings){ .vertex_buffers[0] = vbuf });
        c->apply();
        c->apply();
        T(ndv_next_draw_enabled());
        sg_draw(0, 3, 1);
        sg_end_pass();
        sg_commit();
        T(num_log_called == 0);
        sg_shutdown();
    }
}

// outside a pass the call is silently skipped
UTEST(sokol_gfx, dyn_state_outside_pass_silent) {
    for (int i = 0; i < DYN_NUM_CASES; i++) {
        const dyn_case_t* c = &dyn_cases[i];
        setup(&(sg_desc){0});
        sg_pipeline pip = create_pipeline();
        c->apply();
        T(num_log_called == 0);
        // sg_end_pass() clears the applied pipeline
        sg_begin_pass(ndv_render_pass());
        sg_apply_pipeline(pip);
        sg_end_pass();
        c->apply();
        T(num_log_called == 0);
        sg_commit();
        sg_shutdown();
    }
}

UTEST(sokol_gfx, dyn_state_no_pipeline) {
    for (int i = 0; i < DYN_NUM_CASES; i++) {
        const dyn_case_t* c = &dyn_cases[i];
        setup(&(sg_desc){0});
        sg_begin_pass(ndv_render_pass());
        c->apply();
        T(log_items[0] == c->no_pipeline);
        T(log_items[1] == c->pipeline_alive);
        T(log_items[2] == SG_LOGITEM_VALIDATION_FAILED);
        T(num_log_called == 3);
        sg_end_pass();
        sg_commit();
        sg_shutdown();
    }
}

UTEST(sokol_gfx, dyn_state_pipeline_alive) {
    for (int i = 0; i < DYN_NUM_CASES; i++) {
        const dyn_case_t* c = &dyn_cases[i];
        setup(&(sg_desc){0});
        sg_pipeline pip = create_pipeline();
        sg_begin_pass(ndv_render_pass());
        sg_apply_pipeline(pip);
        sg_destroy_pipeline(pip);
        c->apply();
        T(log_items[0] == c->pipeline_alive);
        T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
        T(num_log_called == 2);
        sg_end_pass();
        sg_commit();
        sg_shutdown();
    }
}

UTEST(sokol_gfx, dyn_state_renderpass_expected) {
    for (int i = 0; i < DYN_NUM_CASES; i++) {
        const dyn_case_t* c = &dyn_cases[i];
        setup_with_compute(&(sg_desc){0});
        const ndv_setup_t s = ndv_create_compute_setup();
        sg_begin_pass(ndv_compute_pass());
        // without a pipeline all checks fail
        c->apply();
        T(log_items[0] == c->renderpass_expected);
        T(log_items[1] == c->no_pipeline);
        T(log_items[2] == c->pipeline_alive);
        T(log_items[3] == SG_LOGITEM_VALIDATION_FAILED);
        T(num_log_called == 4);
        // with a compute pipeline
        sg_apply_pipeline(s.pip_ok);
        reset_log_items();
        c->apply();
        T(log_items[0] == c->renderpass_expected);
        T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
        T(num_log_called == 2);
        sg_end_pass();
        sg_commit();
        sg_shutdown();
    }
}

// after a failed sg_apply_pipeline() the previous pipeline stays applied,
// the call is silently skipped and the next draw stays disabled
UTEST(sokol_gfx, dyn_state_after_failed_apply_pipeline_silent) {
    for (int i = 0; i < DYN_NUM_CASES; i++) {
        const dyn_case_t* c = &dyn_cases[i];
        setup(&(sg_desc){0});
        const ndv_setup_t s = ndv_create_render_setup();
        sg_begin_pass(ndv_render_pass());
        sg_apply_pipeline(s.pip_ok);
        sg_apply_pipeline(s.pip_err);
        T(num_log_called > 0);
        reset_log_items();
        c->apply();
        T(num_log_called == 0);
        T(!ndv_next_draw_enabled());
        sg_end_pass();
        sg_commit();
        sg_shutdown();
    }
}

// a valid call doesn't clear an earlier sg_apply_bindings() or
// sg_apply_uniforms() error
UTEST(sokol_gfx, dyn_state_keeps_skipdraw_state) {
    static const float ub_data[8] = {0};
    for (int i = 0; i < DYN_NUM_CASES; i++) {
        const dyn_case_t* c = &dyn_cases[i];
        setup(&(sg_desc){0});
        const ndv_setup_t s = ndv_create_render_setup();
        sg_begin_pass(ndv_render_pass());
        sg_apply_pipeline(s.pip_ok);
        sg_apply_bindings(&s.bnd_err);
        sg_apply_uniforms(0, &(sg_range){ .ptr = ub_data, .size = 16 });
        sg_apply_uniforms(NDV_UB_LAST, &(sg_range){ .ptr = ub_data, .size = 32 });
        T(!ndv_next_draw_enabled());
        reset_log_items();
        c->apply();
        T(num_log_called == 0);
        T(!ndv_next_draw_enabled());
        sg_apply_bindings(&s.bnd_ok);
        // wrong uniform block size
        sg_apply_uniforms(0, &(sg_range){ .ptr = ub_data, .size = 8 });
        T(!ndv_next_draw_enabled());
        reset_log_items();
        c->apply();
        T(num_log_called == 0);
        T(!ndv_next_draw_enabled());
        sg_apply_uniforms(0, &(sg_range){ .ptr = ub_data, .size = 16 });
        T(ndv_next_draw_enabled());
        c->apply();
        T(ndv_next_draw_enabled());
        T(num_log_called == 0);
        sg_end_pass();
        sg_commit();
        sg_shutdown();
    }
}

// with validation disabled, a missing or destroyed pipeline is silently
// skipped and disables the next draw
UTEST(sokol_gfx, dyn_state_no_validation) {
    for (int i = 0; i < DYN_NUM_CASES; i++) {
        const dyn_case_t* c = &dyn_cases[i];
        setup(&(sg_desc){ .disable_validation = true });
        sg_pipeline pip = create_pipeline();
        sg_begin_pass(ndv_render_pass());
        c->apply();
        T(num_log_called == 0);
        T(!ndv_next_draw_enabled());
        sg_apply_pipeline(pip);
        T(!_sg_skipdraw_pip());
        sg_destroy_pipeline(pip);
        c->apply();
        T(num_log_called == 0);
        T(_sg_skipdraw_pip());
        sg_end_pass();
        sg_commit();
        sg_shutdown();
    }
}

UTEST(sokol_gfx, dyn_state_stats) {
    setup(&(sg_desc){0});
    sg_pipeline pip = create_pipeline();
    // calls outside a pass and rejected calls are also counted
    sg_apply_stencil_ref(1);
    sg_begin_pass(ndv_render_pass());
    sg_apply_blend_color((sg_color){0});
    reset_log_items();
    sg_apply_pipeline(pip);
    sg_apply_stencil_ref(2);
    sg_apply_stencil_ref(3);
    sg_apply_blend_color((sg_color){ 1.0f, 1.0f, 1.0f, 1.0f });
    T(num_log_called == 0);
    sg_frame_stats stats = sg_query_stats().cur_frame;
    T(stats.num_apply_stencil_ref == 3);
    T(stats.num_apply_blend_color == 2);
    sg_end_pass();
    sg_commit();
    stats = sg_query_stats().prev_frame;
    T(stats.num_apply_stencil_ref == 3);
    T(stats.num_apply_blend_color == 2);
    stats = sg_query_stats().cur_frame;
    T(stats.num_apply_stencil_ref == 0);
    T(stats.num_apply_blend_color == 0);
    sg_shutdown();
}

typedef struct {
    int num_stencil_ref;
    uint8_t ref;
    int num_blend_color;
    sg_color color;
    void* user_data;
} dyn_trace_t;

static void trace_apply_stencil_ref(uint8_t ref, void* user_data) {
    dyn_trace_t* trace = (dyn_trace_t*)user_data;
    trace->num_stencil_ref++;
    trace->ref = ref;
    trace->user_data = user_data;
}

static void trace_apply_blend_color(sg_color color, void* user_data) {
    dyn_trace_t* trace = (dyn_trace_t*)user_data;
    trace->num_blend_color++;
    trace->color = color;
    trace->user_data = user_data;
}

// the trace hooks are also called outside a pass and for rejected calls
UTEST(sokol_gfx, dyn_state_trace_hooks) {
    setup(&(sg_desc){0});
    dyn_trace_t trace = {0};
    sg_install_trace_hooks(&(sg_trace_hooks){
        .user_data = &trace,
        .apply_stencil_ref = trace_apply_stencil_ref,
        .apply_blend_color = trace_apply_blend_color,
    });
    sg_pipeline pip = create_pipeline();
    sg_apply_stencil_ref(0xFF);
    T(trace.num_stencil_ref == 1);
    T(trace.ref == 0xFF);
    T(trace.user_data == &trace);
    sg_apply_blend_color((sg_color){ 0.1f, 0.2f, 0.3f, 0.4f });
    T(trace.num_blend_color == 1);
    T(trace.color.r == 0.1f);
    T(trace.color.g == 0.2f);
    T(trace.color.b == 0.3f);
    T(trace.color.a == 0.4f);
    // rejected by validation
    sg_begin_pass(ndv_render_pass());
    sg_apply_stencil_ref(0x10);
    sg_apply_blend_color((sg_color){ 0.5f, 0.6f, 0.7f, 0.8f });
    T(num_log_called == 6);
    T(trace.num_stencil_ref == 2);
    T(trace.ref == 0x10);
    T(trace.num_blend_color == 2);
    T(trace.color.r == 0.5f);
    // valid
    sg_apply_pipeline(pip);
    sg_apply_stencil_ref(0);
    sg_apply_blend_color((sg_color){0});
    T(num_log_called == 6);
    T(trace.num_stencil_ref == 3);
    T(trace.ref == 0);
    T(trace.num_blend_color == 3);
    T(trace.color.r == 0.0f);
    sg_end_pass();
    sg_commit();
    sg_shutdown();
}

// image content validation, sampling an image with undefined content is an error

typedef struct {
    sg_pipeline color_pip;  // samples a 2D color image
    sg_pipeline depth_pip;  // samples a 2D depth image
    sg_pipeline cs_write_pip;   // writes a 2D storage image
    sg_pipeline cs_read_pip;    // samples a 2D color image in a compute shader
} content_setup_t;

static sg_pipeline create_content_texture_pipeline(sg_image_sample_type sample_type) {
    return sg_make_pipeline(&(sg_pipeline_desc){
        .shader = sg_make_shader(&(sg_shader_desc){
            .views[0].texture = {
                .stage = SG_SHADERSTAGE_FRAGMENT,
                .image_type = SG_IMAGETYPE_2D,
                .sample_type = sample_type,
            },
        }),
    });
}

// NOTE: call this after setup(), and only once per test
static content_setup_t create_content_setup(void) {
    // the dummy backend has no compute support, fake it for the storage image tests
    _sg.features.compute = true;
    _sg.formats[SG_PIXELFORMAT_RGBA8].write = true;
    return (content_setup_t){
        .color_pip = create_content_texture_pipeline(SG_IMAGESAMPLETYPE_FLOAT),
        .depth_pip = create_content_texture_pipeline(SG_IMAGESAMPLETYPE_DEPTH),
        .cs_write_pip = sg_make_pipeline(&(sg_pipeline_desc){
            .compute = true,
            .shader = sg_make_shader(&(sg_shader_desc){
                .compute_func.source = "cs",
                .views[0].storage_image = {
                    .stage = SG_SHADERSTAGE_COMPUTE,
                    .image_type = SG_IMAGETYPE_2D,
                    .access_format = SG_PIXELFORMAT_RGBA8,
                    .writeonly = true,
                },
            }),
        }),
        .cs_read_pip = sg_make_pipeline(&(sg_pipeline_desc){
            .compute = true,
            .shader = sg_make_shader(&(sg_shader_desc){
                .compute_func.source = "cs",
                .views[0].texture = {
                    .stage = SG_SHADERSTAGE_COMPUTE,
                    .image_type = SG_IMAGETYPE_2D,
                    .sample_type = SG_IMAGESAMPLETYPE_FLOAT,
                },
            }),
        }),
    };
}

static sg_image create_content_image(sg_image_usage usage, sg_pixel_format fmt, int sample_count) {
    return sg_make_image(&(sg_image_desc){
        .usage = usage,
        .width = 8,
        .height = 8,
        .pixel_format = fmt,
        .sample_count = sample_count,
    });
}

static sg_view create_content_texture_view(sg_image img) {
    return sg_make_view(&(sg_view_desc){ .texture.image = img });
}

static bool query_has_content(sg_image img) {
    return sg_query_image_info(img).has_content;
}

// bind the image as texture in a render pass, only keeps the log items of sg_apply_bindings()
static void content_bind(const content_setup_t* s, sg_image img) {
    const bool is_depth = sg_query_image_pixelformat(img) == SG_PIXELFORMAT_DEPTH;
    sg_view view = create_content_texture_view(img);
    sg_begin_pass(ndv_render_pass());
    sg_apply_pipeline(is_depth ? s->depth_pip : s->color_pip);
    reset_log_items();
    sg_apply_bindings(&(sg_bindings){ .views[0] = view });
    sg_end_pass();
    sg_destroy_view(view);
}

static bool content_error_logged(void) {
    return (num_log_called == 2)
        && (log_items[0] == SG_LOGITEM_VALIDATE_ABND_TEXVIEW_IMAGE_NO_CONTENT)
        && (log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
}

#define T_CONTENT(s, img) { \
    T(query_has_content(img)); \
    content_bind(s, img); \
    T(num_log_called == 0); \
}

#define T_NO_CONTENT(s, img) { \
    T(!query_has_content(img)); \
    content_bind(s, img); \
    T(content_error_logged()); \
}

static void content_color_pass(sg_view color, sg_view resolve, sg_store_action store_action) {
    sg_begin_pass(&(sg_pass){
        .action.colors[0].store_action = store_action,
        .attachments = { .colors[0] = color, .resolves[0] = resolve },
    });
    sg_end_pass();
}

static void content_depth_pass(sg_view depth, sg_store_action depth_store_action, sg_store_action stencil_store_action) {
    sg_begin_pass(&(sg_pass){
        .action = {
            .depth.store_action = depth_store_action,
            .stencil.store_action = stencil_store_action,
        },
        .attachments.depth_stencil = depth,
    });
    sg_end_pass();
}

UTEST(sokol_gfx, image_content_initial_data) {
    setup(&(sg_desc){0});
    const content_setup_t s = create_content_setup();
    const uint32_t pixels[8 * 8] = {0};
    sg_image img = sg_make_image(&(sg_image_desc){
        .width = 8,
        .height = 8,
        .pixel_format = SG_PIXELFORMAT_RGBA8,
        .data = SG_RANGE(pixels),
    });
    T(num_log_called == 0);
    T_CONTENT(&s, img);
    sg_shutdown();
}

// injected textures are expected to have content
UTEST(sokol_gfx, image_content_injected) {
    setup(&(sg_desc){0});
    const content_setup_t s = create_content_setup();
    const int dummy = 0;
    sg_image_desc descs[4] = {
        { .gl_texture = 1 },
        { .mtl_texture = &dummy },
        { .d3d11_texture = &dummy },
        { .wgpu_texture = &dummy },
    };
    for (size_t i = 0; i < 4; i++) {
        descs[i].width = 8;
        descs[i].height = 8;
        descs[i].pixel_format = SG_PIXELFORMAT_RGBA8;
        reset_log_items();
        sg_image img = sg_make_image(&descs[i]);
        T(num_log_called == 0);
        T_CONTENT(&s, img);
    }
    sg_shutdown();
}

UTEST(sokol_gfx, image_content_write_unsealed) {
    setup(&(sg_desc){0});
    const content_setup_t s = create_content_setup();
    const sg_image_usage usage = { .write_unsealed = true };
    const uint32_t pixels[8 * 8] = {0};
    sg_image img = create_content_image(usage, SG_PIXELFORMAT_RGBA8, 1);
    T(!query_has_content(img));
    sg_write_image_unsealed(&(sg_write_image_desc){ .src.data = SG_RANGE(pixels), .dst.image = img });
    sg_seal_image(img);
    T(num_log_called == 0);
    T_CONTENT(&s, img);
    // sealed without a write
    sg_image empty_img = create_content_image(usage, SG_PIXELFORMAT_RGBA8, 1);
    sg_seal_image(empty_img);
    T_NO_CONTENT(&s, empty_img);
    sg_shutdown();
}

// for transient images a missing write is only reported in sg_draw()
UTEST(sokol_gfx, image_content_write_transient) {
    setup(&(sg_desc){0});
    const content_setup_t s = create_content_setup();
    const uint32_t pixels[8 * 8] = {0};
    sg_image img = create_content_image((sg_image_usage){ .write_transient = true }, SG_PIXELFORMAT_RGBA8, 1);
    sg_view view = create_content_texture_view(img);
    T(!query_has_content(img));
    sg_begin_pass(ndv_render_pass());
    sg_apply_pipeline(s.color_pip);
    sg_apply_bindings(&(sg_bindings){ .views[0] = view });
    T(num_log_called == 0);
    sg_draw(0, 3, 1);
    T(log_items[0] == SG_LOGITEM_VALIDATE_DRAW_WRITE_IMAGE_TRANSIENT_MISSING);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    sg_end_pass();
    sg_commit();
    sg_write_image_transient(&(sg_write_image_desc){ .src.data = SG_RANGE(pixels), .dst.image = img });
    T_CONTENT(&s, img);
    sg_shutdown();
}

UTEST(sokol_gfx, image_content_copy_buffer_to_image) {
    setup(&(sg_desc){0});
    const content_setup_t s = create_content_setup();
    sg_buffer src = create_staging_buffer(8 * 8 * 4);
    sg_image dst = create_copy_dst_image(8, 8);
    T(num_log_called == 0);
    T_NO_CONTENT(&s, dst);
    // a rejected copy must not change the flag
    reset_log_items();
    sg_copy_buffer_to_image(&(sg_copy_buffer_to_image_desc){ .src.buffer = src, .dst = { .image = dst, .mip_level = 1 } });
    T(num_log_called > 0);
    T_NO_CONTENT(&s, dst);
    reset_log_items();
    sg_copy_buffer_to_image(&(sg_copy_buffer_to_image_desc){ .src.buffer = src, .dst.image = dst });
    T(num_log_called == 0);
    T_CONTENT(&s, dst);
    sg_shutdown();
}

// the dst image gets content from a src image with content, and never loses content
UTEST(sokol_gfx, image_content_copy_image_to_image) {
    setup(&(sg_desc){0});
    const content_setup_t s = create_content_setup();
    sg_buffer buf = create_staging_buffer(8 * 8 * 4);
    sg_image empty_img = create_copy_image_2d(8, 8);
    sg_image img = create_copy_image_2d(8, 8);
    sg_image dst = create_copy_image_2d(8, 8);
    sg_copy_buffer_to_image(&(sg_copy_buffer_to_image_desc){ .src.buffer = buf, .dst.image = img });
    // copying from an image without content is not an error
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){ .src.image = empty_img, .dst.image = dst });
    T(num_log_called == 0);
    T_NO_CONTENT(&s, dst);
    reset_log_items();
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){ .src.image = img, .dst.image = dst });
    T(num_log_called == 0);
    T_CONTENT(&s, dst);
    sg_copy_image_to_image(&(sg_copy_image_to_image_desc){ .src.image = empty_img, .dst.image = dst });
    T(num_log_called == 0);
    T_CONTENT(&s, dst);
    sg_shutdown();
}

UTEST(sokol_gfx, image_content_color_attachment) {
    setup(&(sg_desc){0});
    const content_setup_t s = create_content_setup();
    sg_image img = create_content_image((sg_image_usage){ .color_attachment = true }, SG_PIXELFORMAT_RGBA8, 1);
    sg_view att = sg_make_view(&(sg_view_desc){ .color_attachment.image = img });
    const sg_view no_view = {0};
    T(num_log_called == 0);
    T_NO_CONTENT(&s, img);
    // default store action is STORE
    content_color_pass(att, no_view, _SG_STOREACTION_DEFAULT);
    T_CONTENT(&s, img);
    content_color_pass(att, no_view, SG_STOREACTION_DONTCARE);
    T_NO_CONTENT(&s, img);
    content_color_pass(att, no_view, SG_STOREACTION_STORE);
    T_CONTENT(&s, img);
    sg_shutdown();
}

// the resolve image gets content independent of the store action
UTEST(sokol_gfx, image_content_resolve_attachment) {
    setup(&(sg_desc){0});
    const content_setup_t s = create_content_setup();
    sg_image msaa_img = create_content_image((sg_image_usage){ .color_attachment = true }, SG_PIXELFORMAT_RGBA8, 4);
    sg_image resolve_img = create_content_image((sg_image_usage){ .resolve_attachment = true }, SG_PIXELFORMAT_RGBA8, 1);
    sg_view msaa_att = sg_make_view(&(sg_view_desc){ .color_attachment.image = msaa_img });
    sg_view resolve_att = sg_make_view(&(sg_view_desc){ .resolve_attachment.image = resolve_img });
    T(num_log_called == 0);
    T_NO_CONTENT(&s, resolve_img);
    reset_log_items();
    content_color_pass(msaa_att, resolve_att, SG_STOREACTION_DONTCARE);
    T(num_log_called == 0);
    T(!query_has_content(msaa_img));
    T_CONTENT(&s, resolve_img);
    content_color_pass(msaa_att, resolve_att, SG_STOREACTION_STORE);
    T(query_has_content(msaa_img));
    T_CONTENT(&s, resolve_img);
    sg_shutdown();
}

UTEST(sokol_gfx, image_content_depth_attachment) {
    setup(&(sg_desc){0});
    const content_setup_t s = create_content_setup();
    sg_image img = create_content_image((sg_image_usage){ .depth_stencil_attachment = true }, SG_PIXELFORMAT_DEPTH, 1);
    sg_view att = sg_make_view(&(sg_view_desc){ .depth_stencil_attachment.image = img });
    T(num_log_called == 0);
    T_NO_CONTENT(&s, img);
    content_depth_pass(att, SG_STOREACTION_STORE, _SG_STOREACTION_DEFAULT);
    T_CONTENT(&s, img);
    // default store action is DONTCARE
    content_depth_pass(att, _SG_STOREACTION_DEFAULT, _SG_STOREACTION_DEFAULT);
    T_NO_CONTENT(&s, img);
    // the stencil store action is ignored
    content_depth_pass(att, SG_STOREACTION_DONTCARE, SG_STOREACTION_STORE);
    T_NO_CONTENT(&s, img);
    sg_shutdown();
}

// a storage image has content after binding, also in the same compute pass
UTEST(sokol_gfx, image_content_storage_image) {
    setup(&(sg_desc){0});
    const content_setup_t s = create_content_setup();
    sg_image img = create_content_image((sg_image_usage){ .storage_image = true }, SG_PIXELFORMAT_RGBA8, 1);
    sg_view simg_view = sg_make_view(&(sg_view_desc){ .storage_image.image = img });
    sg_view tex_view = create_content_texture_view(img);
    T(num_log_called == 0);
    T_NO_CONTENT(&s, img);
    // the check also happens in compute passes
    sg_begin_pass(ndv_compute_pass());
    sg_apply_pipeline(s.cs_read_pip);
    reset_log_items();
    sg_apply_bindings(&(sg_bindings){ .views[0] = tex_view });
    T(content_error_logged());
    sg_end_pass();
    // write and sample in the same pass
    reset_log_items();
    sg_begin_pass(ndv_compute_pass());
    sg_apply_pipeline(s.cs_write_pip);
    sg_apply_bindings(&(sg_bindings){ .views[0] = simg_view });
    sg_dispatch(1, 1, 1);
    sg_apply_pipeline(s.cs_read_pip);
    sg_apply_bindings(&(sg_bindings){ .views[0] = tex_view });
    sg_dispatch(1, 1, 1);
    sg_end_pass();
    T(num_log_called == 0);
    // ...and in a later pass
    T_CONTENT(&s, img);
    sg_shutdown();
}

// intended: content is tracked per image, not per mip level or slice, rendering one
// slice with DONTCARE also makes the other slices undefined
UTEST(sokol_gfx, image_content_tracked_per_image) {
    setup(&(sg_desc){0});
    sg_image img = sg_make_image(&(sg_image_desc){
        .type = SG_IMAGETYPE_ARRAY,
        .usage.color_attachment = true,
        .width = 8,
        .height = 8,
        .num_slices = 2,
        .pixel_format = SG_PIXELFORMAT_RGBA8,
    });
    sg_view att0 = sg_make_view(&(sg_view_desc){ .color_attachment = { .image = img, .slice = 0 } });
    sg_view att1 = sg_make_view(&(sg_view_desc){ .color_attachment = { .image = img, .slice = 1 } });
    sg_view slice0_view = sg_make_view(&(sg_view_desc){
        .texture = { .image = img, .slices = { .base = 0, .count = 1 } },
    });
    sg_pipeline pip = sg_make_pipeline(&(sg_pipeline_desc){
        .shader = sg_make_shader(&(sg_shader_desc){
            .views[0].texture = {
                .stage = SG_SHADERSTAGE_FRAGMENT,
                .image_type = SG_IMAGETYPE_ARRAY,
                .sample_type = SG_IMAGESAMPLETYPE_FLOAT,
            },
        }),
    });
    const sg_view no_view = {0};
    content_color_pass(att0, no_view, SG_STOREACTION_STORE);
    T(query_has_content(img));
    sg_begin_pass(ndv_render_pass());
    sg_apply_pipeline(pip);
    sg_apply_bindings(&(sg_bindings){ .views[0] = slice0_view });
    sg_end_pass();
    T(num_log_called == 0);
    content_color_pass(att1, no_view, SG_STOREACTION_DONTCARE);
    T(!query_has_content(img));
    sg_begin_pass(ndv_render_pass());
    sg_apply_pipeline(pip);
    sg_apply_bindings(&(sg_bindings){ .views[0] = slice0_view });
    sg_end_pass();
    T(content_error_logged());
    // storing any slice makes the whole image defined again
    content_color_pass(att1, no_view, SG_STOREACTION_STORE);
    T(query_has_content(img));
    sg_shutdown();
}

// intended: when a compute pass is silently skipped because another binding is not valid
// yet, its storage image doesn't get content, and sampling the image is an error
UTEST(sokol_gfx, image_content_storage_image_skipped_compute) {
    setup(&(sg_desc){0});
    const content_setup_t s = create_content_setup();
    sg_image img = create_content_image((sg_image_usage){ .storage_image = true }, SG_PIXELFORMAT_RGBA8, 1);
    sg_view simg_view = sg_make_view(&(sg_view_desc){ .storage_image.image = img });
    // the input image and view are initialized later (e.g. async loading)
    sg_image input_img = sg_alloc_image();
    sg_view input_view = sg_alloc_view();
    sg_pipeline pip = sg_make_pipeline(&(sg_pipeline_desc){
        .compute = true,
        .shader = sg_make_shader(&(sg_shader_desc){
            .compute_func.source = "cs",
            .views = {
                [0].texture = {
                    .stage = SG_SHADERSTAGE_COMPUTE,
                    .image_type = SG_IMAGETYPE_2D,
                    .sample_type = SG_IMAGESAMPLETYPE_FLOAT,
                },
                [1].storage_image = {
                    .stage = SG_SHADERSTAGE_COMPUTE,
                    .image_type = SG_IMAGETYPE_2D,
                    .access_format = SG_PIXELFORMAT_RGBA8,
                    .writeonly = true,
                },
            },
        }),
    });
    const sg_bindings bindings = { .views = { [0] = input_view, [1] = simg_view } };
    sg_begin_pass(ndv_compute_pass());
    sg_apply_pipeline(pip);
    sg_apply_bindings(&bindings);
    sg_dispatch(1, 1, 1);
    sg_end_pass();
    T(num_log_called == 0);
    T_NO_CONTENT(&s, img);
    // the same pass gives the image content once the input is valid
    const uint32_t pixels[8 * 8] = {0};
    sg_init_image(input_img, &(sg_image_desc){
        .width = 8,
        .height = 8,
        .pixel_format = SG_PIXELFORMAT_RGBA8,
        .data = SG_RANGE(pixels),
    });
    sg_init_view(input_view, &(sg_view_desc){ .texture.image = input_img });
    reset_log_items();
    sg_begin_pass(ndv_compute_pass());
    sg_apply_pipeline(pip);
    sg_apply_bindings(&bindings);
    sg_dispatch(1, 1, 1);
    sg_end_pass();
    T(num_log_called == 0);
    T_CONTENT(&s, img);
    sg_shutdown();
}

UTEST(sokol_gfx, image_content_reinit) {
    setup(&(sg_desc){0});
    const content_setup_t s = create_content_setup();
    const uint32_t pixels[8 * 8] = {0};
    sg_image_desc desc = {
        .width = 8,
        .height = 8,
        .pixel_format = SG_PIXELFORMAT_RGBA8,
        .data = SG_RANGE(pixels),
    };
    sg_image img = sg_make_image(&desc);
    T_CONTENT(&s, img);
    sg_uninit_image(img);
    T(!query_has_content(img));
    desc.data = (sg_range){0};
    desc.usage.copy_dst = true;
    sg_init_image(img, &desc);
    T(sg_query_image_state(img) == SG_RESOURCESTATE_VALID);
    T_NO_CONTENT(&s, img);
    sg_shutdown();
}

// sg_image_info.has_content must also be correct without validation
UTEST(sokol_gfx, image_content_no_validation) {
    setup(&(sg_desc){ .disable_validation = true });
    const content_setup_t s = create_content_setup();
    sg_image img = create_content_image((sg_image_usage){ .color_attachment = true }, SG_PIXELFORMAT_RGBA8, 1);
    sg_view att = sg_make_view(&(sg_view_desc){ .color_attachment.image = img });
    const sg_view no_view = {0};
    T(!query_has_content(img));
    content_bind(&s, img);
    T(num_log_called == 0);
    content_color_pass(att, no_view, SG_STOREACTION_STORE);
    T(query_has_content(img));
    content_color_pass(att, no_view, SG_STOREACTION_DONTCARE);
    T(!query_has_content(img));
    sg_shutdown();
}

// sg_swapchain.invalid tests

// an invalid swapchain pass is silently skipped
UTEST(sokol_gfx, begin_pass_swapchain_invalid_ok) {
    setup(&(sg_desc){0});
    sg_pipeline pip = create_uniforms_only_pipeline();
    const float ub[4] = {0};
    reset_log_items();
    sg_begin_pass(&(sg_pass){ .swapchain.invalid = true });
    T(_sg.cur_pass.in_pass);
    T(!_sg.cur_pass.valid);
    sg_apply_pipeline(pip);
    sg_apply_uniforms(0, &SG_RANGE(ub));
    sg_draw(0, 3, 1);
    sg_end_pass();
    T(!_sg.cur_pass.in_pass);
    // must not leak into the next pass
    sg_begin_pass(ndv_render_pass());
    T(_sg.cur_pass.valid);
    sg_end_pass();
    sg_commit();
    T(num_log_called == 0);
    sg_shutdown();
}

UTEST(sokol_gfx, begin_pass_swapchain_invalid_expect_zeroed) {
    setup(&(sg_desc){0});
    sg_begin_pass(&(sg_pass){ .swapchain = { .invalid = true, .width = 64 } });
    T(log_items[0] == SG_LOGITEM_VALIDATE_BEGINPASS_SWAPCHAIN_EXPECT_WIDTH_NOTSET);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    T(!_sg.cur_pass.valid);
    sg_end_pass();
    sg_shutdown();
}

// the invalid flag is ignored in offscreen and compute passes
UTEST(sokol_gfx, begin_pass_swapchain_invalid_ignored) {
    setup_with_compute(&(sg_desc){0});
    sg_view att = make_test_color_att(SG_PIXELFORMAT_RGBA8);
    reset_log_items();
    sg_begin_pass(&(sg_pass){ .attachments.colors[0] = att, .swapchain.invalid = true });
    T(_sg.cur_pass.valid);
    sg_end_pass();
    sg_begin_pass(&(sg_pass){ .compute = true, .swapchain.invalid = true });
    T(_sg.cur_pass.valid);
    sg_end_pass();
    T(num_log_called == 0);
    sg_shutdown();
}

// regression test: the invalid flag must not disable the attachment validation in offscreen passes
UTEST(sokol_gfx, begin_pass_swapchain_invalid_validates_attachments) {
    setup(&(sg_desc){0});
    sg_view tex_view = create_content_texture_view(create_image());
    T(num_log_called == 0);
    sg_begin_pass(&(sg_pass){ .attachments.colors[0] = tex_view, .swapchain.invalid = true });
    T(log_items[0] == SG_LOGITEM_VALIDATE_BEGINPASS_COLORATTACHMENTVIEW_TYPE);
    T(log_items[1] == SG_LOGITEM_VALIDATION_FAILED);
    T(num_log_called == 2);
    T(!_sg.cur_pass.valid);
    sg_end_pass();
    sg_shutdown();
}
