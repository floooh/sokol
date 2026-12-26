## Updates

### 26-Dec-2026

- sokol_gfx.h: a new validation layer check which catches
  attempts to sample an image with undefined content. An
  image has undefined content when it was initialized without
  data, hasn't been written to yet, or was last rendered
  to with `SG_STOREACTION_DONTCARE`. Previously this only triggered
  an assert in the Vulkan backend but was ignored in other backends.

  NOTE: If you get this new validation error when sampling a
  depth image (e.g. for shadow mapping), check the pass action:
  the default store action for depth attachments is `SG_STOREACTION_DONTCARE`, so this must be explicitly set to
  `SG_STOREACTION_STORE`.
- sokol_gfx.h: a new struct item `sg_image_info.has_content`, this
  is false when the image content is known to be undefined.
- sokol_gfx.h: fixed a validation gap in `sg_begin_pass()`: when
  `sg_pass.swapchain.invalid` was set on an offscreen pass, the pass attachments were not validated.

    Issue: https://github.com/floooh/sokol/issues/1691
    PR: https://github.com/floooh/sokol/pull/1692

- sokol_gfx.h gl: fixed vertex attributes with a buffer stride > 255 or an
  instance step rate > 127 (both values were truncated to 8 bits).

    Many thanks to @bluetinge for the PR: https://github.com/floooh/sokol/pull/1689

### 23-Dec-2026

- sokol_gfx.h: new 'dynamic state' functions `sg_apply_stencil_ref(uint8_t sref)`
  and `sg_apply_blend_color(sg_color color)` (this is the only pipeline state
  that's dynamic in all backend 3D APIs). Both stencil-ref and blend-color
  are still part of `sg_pipeline` objects, the new functions should be called
  after an `sg_apply_pipeline()` and the updated stencil-ref and blend-color
  are valid until the next call to `sg_apply_pipeline()`.
- sokol_cmdbuf.h: likewise, new functions `scb_apply_stencil_ref()` and
  `scb_apply_blend_color()`.
- a new sample (and actually first sample which uses stencil buffer features):
  [stencilref-sapp](https://floooh.github.io/sokol-html5/player.html?name=stencilref),
  this uses the new `sg_apply_stencil_ref()` call
- the sample [blend-playground](https://floooh.github.io/sokol-html5/player.html?name=blend-playground) has been updated to call `sg_apply_blend_color()` instead of
recreating the pipeline object when the blend color changes

    PR: https://github.com/floooh/sokol/pull/1686

- sokol_app.h vk: fixed a gnarly wart in the vulkan swapchain code
  (TL;DR: on some configs, frame latency may now be reduced by one frame)
- sokol_app.h vk: fixed assert when quitting app while minimized
  (this would attempt to destroy an already destroyed swapchain)

    PR: https://github.com/floooh/sokol/pull/1688

### 22-Dec-2026

- sokol_fetch.h android: sokol-fetch can now load data through the Android
  AAssetManager. You provide an AAssetManager pointer in the `sfetch_setup`
  call via `sfetch_desc_t.android.asset_manager` and then pass relative
  paths into `sfetch_send()`. Relative paths will be handled by the asset
  manager, while absolute paths use the regular file i/o funcitions.
- sokol_app.h: a new helper function `sapp_android_get_asset_manager()`
  which returns a type-erased pointer to the AAssetManager object owned
  by the native activity.
- sokol_app.h android: when EGL initialization fails because the target doesn't
  support MSAA (e.g. the Android emulator), the code will now fall back to
  a no-MSAA configuration (tl;dr: this makes the Android emulator work even
  for code that requests an MSAA swapchain)

  PR: https://github.com/floooh/sokol/pull/1685

### 21-Dec-2026

sokol_app.h linux: The Linux backend now has a platform-specific
callback for native events which can be set via `sapp_desc.android.native_event_callback`.
This can be used to intercept platform events before sokol-app processes them, or
handle events which are ignored by sokol-app.

Thanks to @jiangbo for the PR (https://github.com/floooh/sokol/pull/1683).

### 20-Dec-2026

Added a new header sokol_filedialog.h: this wraps the system file dialogs
for Windows, macOS and Linux, and also has 'best effort' web support
(and this is the main reason why this header exists, most existing
filedialog wrappers don't support the web platform).

On the web, Chromium specific features are used to get feature parity
with native platforms, but a fallback solution for Firefox and Safari
has been implemented as well (TL;DR: those don't support file picking
for save operations).

More details in the header documentation: [sokol_filedialog.h](https://github.com/floooh/sokol/blob/master/sokol_filedialog.h), and the new sample [filedialog-sapp](https://floooh.github.io/sokol-html5/player.html?name=filedialog).

Plus some sokol_app.h changes:

- A new function `const void* sapp_get_platform_window(void)`, this returns
a type-erased platform-specific window handle, basically a common wrapper
for the existing functions (like `sapp_win32_get_hwnd()`, `sapp_x11_get_window()` etc).
- A small fix on macOS: when dragging a file over the application window, the
mouse cursor no longer changes to indicate that the drop will be accepted when
`sapp_desc.enable_dragndrop` is false.

PR: https://github.com/floooh/sokol/pull/1681

### 18-Dec-2026

sokol_imgui.h: some tweaks to improve touch input behaviour:

- sokol_imgui.h will now automatically manage `ImGuiStyle.TouchExtraPadding`
  when touch input is detected (default padding is 8px), this can be tweaked
  via the new config fields `simgui_desc_t.touch_extra_padding` and
  `simgui_desc_t.disable_touch_extra_padding`.
- edge-resizing is disabled when touch input is detected, this is because the
  edge-resize-handles are stealing input from the close button which made closing
  windows via touch input almost impossible (especially with the increased padding)
- the sokol-app events `SAPP_EVENTTYPE_TOUCHES_ENDED` and
  `SAPP_EVENTTYPE_TOUCHES_CANCELLED` now send an extra touch position event
  `[-FLT_MAX,-FLT_MAX]`, this prevents tooltips from opening and then getting
  stuck

PR: https://github.com/floooh/sokol/pull/1682

### 13-Dec-2026

- sokol_imgui.h macos/win: improve text input with Option/AltGr modifiers
  on non-English keyboard layouts (for instance typing `[]{}` with a
  German keyboard layout into ImGui widgets is now possible)

  PR: https://github.com/floooh/sokol/pull/1680

- sokol_gfx.h: validation for redundant sg_apply_bindings() and
  sg_apply_uniform() calls has been relaxed:
  - `sg_apply_uniforms()` on a uniform slot that's not used by a shader
    is now a silent no-op instead of a validation error
  - likewise, calling `sg_apply_bindings()` on a shader that doesn't
    expect any bindings is no longer a validation error (which also
    had a misleading validation message)

  PR: https://github.com/floooh/sokol/pull/1679

### 12-Dec-2026

- sokol_app.h macos/ios: fixed a regression-crash on shutdown on older
  macOS versions (e.g. macOS 15) when sokol_app.h is compiled without
  ARC (the display link object required a manual retain to bump the
  refcount).

  Many thanks to @KTRosenberg for reporting the issue!

  Issue: https://github.com/floooh/sokol/issues/1677

  PR: https://github.com/floooh/sokol/pull/1678


### 11-Dec-2026

- sokol_gfx.h various bugfixes in the Metal backend:
    - bugfix: `sg_write_buffer_transient()` and `sg_write_image_transient()`
      could copy data into GPU resources that are still in use by the GPU
      (this is actually an ancient bug going all the way back to the
      beginnings of the Metal backend). Many thanks to @ricardobeat
      for discovering and raising the (rather embarrasing) issue!
    - related but less critical: a similar write hazard happened
      on the internal per-frame uniform buffers when `sg_commit()`
      was called on an 'empty' frame
    - and another fix for a fairly esoteric issue: `sg_shutdown()`
      might hang when it was called 'in the middle of a frame'
      (e.g. before `sg_commit()` was called)

  Issue: https://github.com/floooh/sokol/issues/1675
  PR: https://github.com/floooh/sokol/pull/1676

### 07-Dec-2026

- sokol_gfx.h: fixed clearing render pass attachments with integer pixel formats
  (`SG_PIXELFORMAT_*UI` and `SG_PIXELFORMAT_*SI`) in the GL and Vulkan backends.

  The validation layer now checks the clear values for integer attachments
  in `sg_begin_pass()`: the clear value components must be whole numbers
  in the value range of the pixel format, and for 32-bit integer formats the
  value range is limited to +/-(1<<24) (since this is the largest range where
  a float can represent all integer values).

  Also see the new documentation section in the `sg_pass_action` header comment.

  Behaviour change: the default clear color is now black `{ 0.0f, 0.0f, 0.0f,
  1.0f }`, this had to be changed because the default clear color isn't valid
  for integer pixel formats.

  Issue: https://github.com/floooh/sokol/issues/1670
  PR: https://github.com/floooh/sokol/pull/1672

  Many thanks to @Temtaime for raising the issue!

### 06-Dec-2026

- sokol_app.h: key up/down events (`SAPP_EVENTTYPE_KEY_UP` and `SAPP_EVENTTYPE_KEY_DOWN`)
  now give the localized unicode code point of the key in `sapp_event.char_code`.
  For instance on a German layout, a key up/down event key
  `.key_code == SAPP_KEYCODE_Y` gives a `.char_code == 'z'` or
  `.char_code = 'Z'` (when Shift/CapsLock is also active).

  NOTE: this is only implemented for the desktop platforms and web, e.g. not
  for iOS and Android.

  The change comes with minor breaking key code mapping fixes:
    - web: the `Quote` key now maps to `SAPP_KEYCODE_APOSTROPHE`
      (was `SAPP_KEYCODE_GRAVE_ACCENT`)
    - web/win32: the `IntlBackslash` key (the `<>` key next to left Shift
      on ISO keyboards) now maps to `SAPP_KEYCODE_WORLD_1` (was
      `SAPP_KEYCODE_INVALID` on web and `SAPP_KEYCODE_WORLD_2` on
      win32).

  Initially I wanted to add a new function `sapp_keycode_to_unicode()` similar
  to the GLFW function `glfwGetKeyName()` which would have worked fine for native
  platforms, but implementing this idea for the web turned into a massive pile
  of dung (while populating the event `.char_code` field is quite trivial).

  Issue: https://github.com/floooh/sokol/issues/1656
  PR: https://github.com/floooh/sokol/pull/1671

  Many thanks to @Seb-degraff for raising the issue!

### 03-Dec-2026

- sokol_gfx.h gl: removed two hot-path framebuffer-completeness checks
  (one in `sg_begin_pass()` and one in `sg_copy_image_to_image()`).
  Turns out that these calls may be quite expensive on WebGL2, and they
  don't really add any value since the sokol-gfx validation layer
  catches most of the issues which would lead to an incomplete framebuffer
  anyway.

  Issue: https://github.com/floooh/sokol/issues/1661
  PR: https://github.com/floooh/sokol/pull/1669

  Many thanks to @jiangbo for catching the issue!

### 02-Dec-2026

- some code cleanup and bug fixes in sokol_app.h:
    - linux: the sokol-app Linux backend no longer crashes on shutdown when a custom
      mouse cursor was still bound (also see PR https://github.com/floooh/sokol/pull/1650,
      many thanks for @jiangbo for noticing this issue and providing a suggested fix)
    - the shutdown code has been cleaned up across all platforms (e.g.
      custom mouse cursors are now generally deinitialized before the window system
      glue is teared down)
    - macOS+iOS: various minor lifetime issue cleanups for non-ARC builds
    - windows: sokol_main() now always gets UTF-8 encoded cmdline args, also
      when the main() entry point is enforced via `SOKOL_WIN32_FORCE_MAIN`
    - all public sokol_app.h functions except `sapp_is_valid()` and
      and `sapp_android_get_native_activity()` assert for `_sapp.valid`
      now
    - private sokol-app functions no longer call public API functions,
      and with this, some code restructuring (which makes the PR look
      bigger than it actually is)
    - the various platform entry points (main and WinMain) were cleaned
      up, unified and moved to the end of sokol_app.h

  PR: https://github.com/floooh/sokol/pull/1659

- sokol_app.h android: fixed DPI scaling. `sapp_dpi_scale()` now returns the
  display density divided by 160 dpi (e.g. 2.625 or 3.0 on modern Android phones).
  With `sapp_desc.high_dpi = false` the framebuffer size is now the window size
  divided by the display density (previously it was hardcoded to half the window size)

  PR: https://github.com/floooh/sokol/pull/1666

- sokol_gfx.h: added new 'explicit' depth formats `SG_PIXELFORMAT_DEPTH16` and
  `SG_PIXELFORMAT_DEPTH32F`.

  Issue: https://github.com/floooh/sokol/issues/1663
  PR: https://github.com/floooh/sokol/pull/1667

- sokol_args.h: various code review fixes and improved testing
  (details are in the PR description)

  Issue: https://github.com/floooh/sokol/issues/1660
  PR: https://github.com/floooh/sokol/pull/1668

### 21-Nov-2026

- sokol_gfx.h: added indirect draw and dispatch on backends with
  compute support (e.g. not on WebGL2 and macOS/iOS+GL):

  - a new buffer usage `sg_buffer_usage.indirect_buffer` (usually combined
    with `.storage_buffer` to let a compute shader write indirect draw/dispatch
    args)
  - two new functions `sg_draw_indirect(buf, offset)` and `sg_dispatch_indirect(buf, offset)`
  - 'reference structs' for the indirect draw/dispatch argument
    layout:
        - `sg_draw_indirect_args`
        - `sg_draw_indirect_indexed_args`
        - `sg_dispatch_indirect_args`
  - two new feature flags `sg_features.draw_indirect_base_instance`
    and `sg_features.draw_indirect_index_buffer_offset` for portability
    caveats on GL/GLES, WebGPU and Vulkan
  - new trace hooks, frame stats and validation checks

  For implementation details and caveats see the new documentation
  section `ON INDIRECT DRAW AND DISPATCH` in sokol_gfx.h

Related changes in other headers:

- sokol_app.h: the WebGPU and Vulkan backends now request the optional
  features `IndirectFirstInstance` and `drawIndirectFirstInstance`
- sokol_cmdbuf.h: new functions `scb_draw_indirect()` and `scb_dispatch_indirect()`
- sokol_gfx_imgui.h: shows the new feature flags, frame stats and
  trace hook calls. Also some unrelated UI improvements in the debug UI:
  the lists are now horizontally resizeable and the capture list selection
  and hover state remain stable when debug-groups are collapsed.

New sample (requires a WebGPU capable browser):

- [draw-indirect-sapp](https://floooh.github.io/sokol-webgpu/player.html?name=draw-indirect)
- [C source](https://github.com/floooh/sokol-samples/blob/master/sapp/draw-indirect-sapp.c)
- [GLSL source](https://github.com/floooh/sokol-samples/blob/master/sapp/draw-indirect-sapp.glsl)

PR: https://github.com/floooh/sokol/pull/1651

### 10-Nov-2026

- sokol_gfx.h: on non-GL backends, the validation code for `sg_shader_desc` now
  allows texture views that are not associated with a sampler (e.g. texture-views
  that are not referenced in the `sg_shader_desc.texture_sampler_pairs[]` array.
  This relaxation enables the use of alternative shader cross-compilers that might
  not care about GL-flavoured GLSL or the sokol_gfx.h GL backend.

  PR: https://github.com/floooh/sokol/pull/1643

  Many thanks to @squk!

- sokol_gfx.h: the max number of sampler bindings in an `sg_apply_bindings()` call
  has been bumbped from 12 to 14 (the size of `sg_bindings` stays at a nice round
  256 because I removed the start- and end-canaries, which IMHO is an ok compromise)

  NOTE that to actually make use of the raised limit you also need to update
  the sokol-shdc binaries!

  Related ticket: https://github.com/floooh/sokol/issues/1626
  sokol PR: https://github.com/floooh/sokol/pull/1648
  sokol-shdc PR: https://github.com/floooh/sokol-tools/pull/225

### 08-Nov-2026

- sokol_gfx.h: Fix a behaviour bug caused by a too broad implementation of the idea
  that 'sokol-gfx skips draw calls involving invalid resources'. The buggy behaviour
  was that an `sg_apply_bindings()` with invalid resources, or an invalid
  `sg_apply_uniforms()` call would skip *all* draw calls until the next
  `sg_apply_pipeline()`, instead of recovering already with the next
  valid `sg_apply_bindings()` or `sg_apply_uniforms()` call. The new
  implementation fixes the problem via separate 'skip-draw-flags' for
  the applied pipeline, bindings and each uniform block slot.

  Issue: https://github.com/floooh/sokol/issues/1644
  PR: https://github.com/floooh/sokol/pull/1646

  Many thanks to @jiangbo for discovering and reporting the issue!

### 06-Nov-2026

- sokol_app.h android: the sokol-app Android backend now properly
  handles the Back button/gesture via a new event `SAPP_EVENTTYPE_ANDROID_BACK`,
  and additionally the 'programmatic quit' protocol of the dektop backends
  is implemented. More details on how this all works is in the header
  documentation at the end of the `APPLICATION QUIT` section.

  PR: https://github.com/floooh/sokol/pull/1641

  Many thanks to @jiangbo and @skylersaleh for the discussion
  and providing potential solutions!

### 03-Nov-2026

- sokol_app.h macOS: the mouse click to activate an inactive window is
  now also forwarded to the application, this harmonizes behaviour
  with Windows and Linux.

  PR: https://github.com/floooh/sokol/pull/1640

  Many thanks to @kkushtel!

### 02-Nov-2026

- sokol_gl.h: now works out-of-the-box when sokol_app.h has
  been initialized without depth buffer.

  PR: https://github.com/floooh/sokol/pull/1639

### 01-Nov-2026

- sokol_app.h d3d11: The DXGI swapchain buffers are now resized during
  window resizing like on other platforms. This was disabled so far because
  of an excessive memory spike when changing the window size
  quickly (or rather: resizing like a madman). I have now finally
  found a good and simple solution (TL;DR: during every resize do a
  ClearState => Flush => IDXGIDevice3::Trim, with the Trim being the
  important part). The IDXGIDevice3::Trim method is only supported since
  Win8.1, and I didn't bother with a specific fallback plan for Win7
  except simply not calling the Trim method.
  (Win7 is technically still supported by the sokol headers, but I can't
  test that code path anymore, and I guess it's about time to slowly
  deprecate it - Microsoft has ended support in 2020 too after all).

  Side effect for other backends: the RESIZE event is now also fired
  during the modal window resize for GL and WebGPU.

  PR: https://github.com/floooh/sokol/pull/1638

  Fixes: https://github.com/floooh/sokol/issues/853 and https://github.com/floooh/sokol/issues/414

### 31-Oct-2026

- sokol_app.h d3d11/dxgi: when vsync is disabled via `sapp_desc.disable_vsync`,
  presentation will now happen with `DXGI_PRESENT_ALLOW_TEARING` instead of
  `DXGI_PRESENT_DO_NOT_WAIT` (with the exception that during the modal window
  movemenet/resize loop `DXGI_PRESENT_DO_NOT_WAIT` is used, since only this
  specific mode avoids window system stuttering on NVIDIA drivers).

  Original PR by @sk0pega: https://github.com/floooh/sokol/pull/1628

  Final PR on top of that: https://github.com/floooh/sokol/pull/1636

### 29-Oct-2026

sokol_audio.h linux: sokol-audio on Linux (and FreeBSD) has a new backend which
talks to the PulseAudio libraries instead of ALSA, and the PulseAudio backend is
now the default (which automatically gets rid of a couple of old bugs with the
ALSA backend on some Linux configs).

You need to fix your build setup:

- install the PulseAudio dev-package (e.g. on Debian/Ubuntu: `libpulse-dev`)
- in the link step, replace `-lasound` with `-lpulse-simple -lpulse`

NOTE: pretty much all Linux desktop systems should support PulseAudio
out of the box, even when the latest fashion item is called 'PipeWire'.
On such systems, PulseAudio (and ALSA) compatibility is achieved via
shim libraries on top of PipeWire. Think of PulseAudio or ALSA as
the client API, and PipeWire as the actual audio system. On
FreeBSD the compatibility situation might be a bit more complicated though.

Also: The old ALSA backend is still in sokol_audio.h. To continue using this,
add a `#define SAUDIO_USE_ALSA (1)` before including the `sokol_audio.h`
implementation. Please consider the ALSA backend as deprecated though.

PR: https://github.com/floooh/sokol/pull/1635

### 27-Oct-2026

A small followup update to the recent sokol-gfx resource API updates: it's now
valid to write initial data into `.usage.copy_dst` resources either
via `sg_buffer/image_desc.data` or combined with `.usage.write_unsealed`
and then writing via calls to `sg_write_buffer/image_unsealed()`.
The only exception are depth- and depth-stencil images, those cannot
be initialized with CPU-side data (which is caught with new validation
checks).

This change only required relaxing the validation layer and the restriction
was an accidential leftover from the old `sg_update_*()` functions.

Issue: https://github.com/floooh/sokol/issues/1631
PR: https://github.com/floooh/sokol/pull/1633


### 26-Oct-2026

The `./tests/` directory now has a new (LLM generated) mock library for the
WebGPU API surface used by sokol_gfx.h, along with a new test (also LLM
generated) which focuses on code coverage in the WebGPU backend. This
test uncovered a couple of minor issues which were fixed in the same PR.

Fixed issues are listed in the PR description: https://github.com/floooh/sokol/pull/1632

### 25-Oct-2026

The next step of the new sokol_gfx.h resource update API, and some minor
API cleanup breaking changes in `sg_image_desc`:

- A new function `sg_copy_image_to_image()` for copying data between
  image objects, see the new example [image-copy-sapp](https://floooh.github.io/sokol-html5/image-copy-sapp-ui.html) for how to use, and for usage restrictions and caveats
  see the updated documentation in the doc section `ON COPYING DATA BETWEEN RESOURCES`
  and the doc header of the new struct `sg_copy_image_to_image_desc`
- Writing initial data into storage images in `sg_make_image()` or via
  `sg_write_image_unsealed()` is now allowed
- A new feature flag `sg_features.copy_image_to_image_relaxed_pixel_format` has been
  added. When this is false, `sg_copy_image_to_image` is only allowed for
  renderable pixel formats (this is a restriction in GL below version 4.3
  and GLES below version 3.2)
- breaking changes:
    - `sg_image_desc.data` has changed from an array of per-mip-level `sg_range`
      structs to a single `sg_range` struct. This means that the initial content
      for images must now be provided through a single ptr/size pair as a tightly
      packed blob including all mip levels and slices.  For situations where the
      mip levels are not tightly packed, create the image with
      `.usage.write_unsealed` and upload the data by calling
      `sg_write_image_unsealed()` in a loop (one call per mip level or even one
      call per array / depth slice). Don't forget to call `sg_seal_image()` after
      uploading all data and before using the image.
    - Related: the struct `sg_image_data` and the global constant
      `SG_MAX_MIPMAPS` have been removed since they are no longer used
      in the public API.
    - The flag `sg_image_usage.immutable` has been removed. This was already
      redundant before and doesn't make a behaviour difference in any
      backend 3D API.
- validation changes:
    - all copy functions with transient resources as source now validate
      that the transient resource was written in the same frame (this
      was a validation gap in the previous resource API updates)
    - `sg_copy_buffer_to_image()` into a depth- or depth-stencil-image
      is now explicitly rejected (this was a gap in the validation layer)
    - four redundant validatition check in `sg_make_view` for pass
      attachments have been removed, those checks could never be triggered
      because validation checks during image creation would already kick in
- bug fixes:
    - the data size validation for copying initial data into mipmapped
      3D textures was broken (the size for any but the top-level mipmap
      was computed wrongly)
    - the validation check for read-overflow in the `sg_write_image_*()`
      functions and some asserts in backend-functions were too strict for some
      valid write operations
    - in the D3D11 backend: `sg_write_image_unsealed()` and
      `sg_copy_buffer_to_image()` failed for hardware-compressed
      image formats and small mip levels (with dimension less than
      the compression block size).
    - in the GL backend: the MSAA resolve in `sg_end_pass()` was
      clipped against an active scissor rectangle
- other changes: the headers `sokol_gl.h`, `sokol_debugtext.h` and
  `sokol_nuklear.h` have been fixed for the `sg_image_desc.data`
  type change, the header `sokol_shape.h` has a workaround for
  enabling the warning `-Wshadow` on macOS (macOS system headers
  define a global symbol called `pi` which collided with a local
  variable in `sokol_shape.h`)


### 17-Oct-2026

A small fix has been applied to sokol_imgui.h for Dear ImGui v1.93.0 (backward
compatible with 1.92.x). Dear ImGui 1.93.0 added a new macOS specifc 'hack' to
guess the better builtin default font (bitmap vs TTF), and this new guess caused the
TTF font to be selected on macOS for sokol_imgui.h unless sokol_app.h is
initialized with `.high_dpi = true` (...and the TTF font looks pretty bad in a
low-dpi scenario compared to the crisp bitmap font). sokol_imgui.h now
communicates the actual dpi-scale to Dear ImGui before the default font is
created so that it no longer needs to 'guess' the correct font. E.g. by default
(on macOS) the crisp bitmap font is used, and when sokol_app.h is initialized
with `.high_dpi = true` the TTF font, which looks nicer with native high-dpi
resolution.

PR: https://github.com/floooh/sokol/pull/1620

Note that the [dcimgui source distribution](https://github.com/floooh/dcimgui)
is not yet on Dear ImGui v1.93.0 because of a couple of Dear Bindings issues:

- https://github.com/dearimgui/dear_bindings/issues/127
- https://github.com/dearimgui/dear_bindings/issues/128

### 12-Oct-2026

In sokol_gfx.h, fragment shaders can now write into storage buffers (previously
writing to storage resources was only allowed in compute passes). This update
didn't require any public API changes, but you'll need to update `sokol-shdc`
because trying to use a read/write storage buffer in a fragment shader was a
compile error before. When using Vulkan you'll also need to update sokol_app.h,
because the Vulkan device is now created with the required feature
`fragmentStoresAndAtomics`.

The following restrictions apply:

- Only works on backends with compute support (i.e. `sg_features.compute` is
  true: D3D11, Metal, WebGPU, Vulkan, GL4.3 and GLES3.1)
- A read/write storage buffer cannot be used with any other access in the
  same render pass (e.g. you cannot write to a storage buffer in a fragment
  shader and then bind the same buffer as vertex-, index- or readonly-storage-
  buffer in the same render pass - you need to start a new pass for this).
  Note that this restriction only applies to render passes, mixing readonly
  and read/write storage access in the same *compute* pass is fine.
- Storage images are still only writable in compute shaders (this might be
  added at a later time if there is demand)
- Vertex shaders still only support reading from storage buffers (this is
  unlikely to change since WebGPU also doesn't allow storage buffer writes
  in vertex shaders)

When using the D3D11 backend without `sokol-shdc` you need to be aware of a
special rule for how sokol bindslots map to HLSL UAV slots (`register(uN)`): those
must not collide with 'render target slots'. More details are in the updated
sokol_gfx.h documentation in the section `ON STORAGE BUFFERS` and the doc header
of the struct `sg_shader_desc`.

When using `sokol-shdc`, the whole thing is quite straightforward. See the new
sample `histogram-sapp` as an example (requires a WebGPU capable browser):

- [histogram-sapp](https://floooh.github.io/sokol-webgpu/histogram-sapp-ui.html)
- [C source](https://github.com/floooh/sokol-samples/blob/master/sapp/histogram-sapp.c)
- [GLSL source](https://github.com/floooh/sokol-samples/blob/master/sapp/histogram-sapp.glsl)

PR link: https://github.com/floooh/sokol/pull/1619

### 05-Oct-2026

Critical regression bugfix for the GL backend on Windows with AMD GPUs:
apparently AMD's Windows GL driver doesn't advertise any non-SRGB capable
framebuffer formats. This caused the framebuffer format selection code in
sokol_app.h to fail when a non-SRGB framebuffer was selected. The same fix
also has been applied to the GLX code path (Linux).

This behaviour existed since SRGB support was added in https://github.com/floooh/sokol/pull/1520
(02-Jul-2026).

...and a less critical fix: the NVIDIA Windows GL driver only advertises
support for `WGL_EXT_framebuffer_sRGB`, while sokol_app.h only checked for
`WGL_ARB_framebuffer_sRGB`. This didn't seem to have any negative effect though
(I guess that the non-sRGB capable framebuffer formats are silently also SRGB
capable). sokol_app.h now checks for both `WGL_ARB_framebuffer_sRGB` and
`WGL_EXT_framebuffer_sRGB` (and also on Linux with the `GLX` variants).

Many thanks to @aamorous for raising the issue (https://github.com/floooh/sokol/issues/1616).

Fix is in PR: https://github.com/floooh/sokol/pull/1617.

Also note: in the unlikely case that a GL driver only exposes *non-sRGB*
formats, rendering will now be silently incorrect when the application requests
an SRGB format (formerly the code would panic with an error though) because
sokol_gfx.h still assumes that the framebuffer is SRGB and will enable
`GL_FRAMEBUFFER_SRGB` (tbh I couldn't be arsed to complicate the already complex
GLX/WGL initialization code path even more for such an esoteric situation).

### 04-Oct-2026

This update implements the next step of the new sokol-gfx resource update API
which now allows to copy data between buffers and from buffers into images.

This is a breaking change if you have been using the old `sg_update_*` and
`sg_append_*` functions with the remaining 'dynamic update usage', and
it also required to slightly change the sokol_imgui.h API.

The update touches the following headers:
- public API changes in sokol_gfx.h and sokol_imgui.h
- internal-only changes in sokol_fontstash.h, sokol_framebuffer.h, sokol_shape.h
  and sokol_gfx_imgui.h

The change recipe for sokol_imgui.h first because that's much smaller:

The function `simgui_render()` had to be split into two functions `simgui_flush()`
(which needs to be called outside a sokol-gfx pass), and `simgui_draw()`
(which must be called inside a sokol-gfx render pass, like before `simgui_render()`).

E.g. the old sokol_imgui.h rendering code:

```c
sg_begin_pass(...);
// ...
simgui_render();
sg_end_pass();
```

...needs to be changed like this:

```c
simgui_flush();
sg_begin_pass(...);
// ...
simgui_draw();
sg_end_pass();
```

If possible, put the `simgui_flush()` call as late in a frame as possible
(ideally right before the render pass, not right after the last Dear ImGui
API call).

Now on to the sokol_gfx.h changes:

The main additions to sokol_gfx.h are two new functions and a new buffer
type, together these replace all use cases of the old update API (which
in turn has been removed):

- `sg_copy_buffer_to_buffer()`: to copy data between buffers (must be called outside passes)
- `sg_copy_buffer_to_image()`: to copy data from a buffer into an image (must
also be called outside passes)
- A new buffer usage flag `sg_buffer_usage.staging_buffer` (and a special
flavour to workaround a WebGL2 restriction: `.staging_index_buffer`). Staging
buffers cannot be used for render- or compute-operations (e.g. they cannot be
bound via `sg_apply_bindings()`). The only valid operations on staging buffers
are `sg_write_buffer_transient()` calls to write transient data into the staging
buffers, and then copy that data out in the same frame into another buffer or
image object to store that data persistently.

This concept of uploading data persistently into GPU resources via an
intermediate staging buffer is quite similar to SDL3's concept of transfer
buffers, but the main reason why staging buffers had to be added were the
surprising amount of feature gaps, driver bugs and other restrictions I stumbled
over in the native 3D APIs, a few 'highlights':

- D3D11 doesn't allow to copy data from GPU buffers into textures at all,
  while all other 3D APIs (even GLES3.0 and WebGL2) support this operation
  without problems.
- The Apple GL driver has a bug which ignores a source offset when copying
  texture data from a pixel unpack buffer.
- On WebGPU, copying data from a buffer into a texture requires a row-pitch
  of at least 256 bytes.
- WebGL2 cannot copy data between index buffers and other buffer types
  (and a buffer can not 'change roles' after it was first bound)

The old sokol_gfx.h resource update API has been removed completely:

- The functions `sg_update_buffer`, `sg_append_buffer`, `sg_update_image`,
  `sg_query_buffer_overflow` and `sg_query_buffer_will_overflow`.
- The usage flags `sg_buffer_usage.dynamic_update` and `sg_image_usage.dynamic_update`.

The last remaining use case of those functions (uploading data persistently
into buffers and images) is now performed with a combination of
`sg_write_buffer_transient()` into a staging buffer followed by
a call to `sg_copy_buffer_to_buffer()` or `sg_copy_buffer_to_image()`,
but note that those calls cannot be interleaved. All write-transient
operations on the same staging buffer *must* happen before the first
call of `sg_copy_buffer_to_buffer()` or `sg_copy_buffer_to_image()`
with that staging buffer as source.

For many more details, caveats and code snippets see the updated header documentation
in sokol_gfx.h:

- the new doc section: `ON COPYING DATA BETWEEN RESOURCES`
- the new doc section: `ON UPLOADING PERSISTENT DATA INTO RESOURCES`
- the updated doc headers of the structs `sg_buffer_usage` and `sg_image_usage`
- the doc headers of the new structs: `sg_copy_buffer_to_buffer_desc`
  and `sg_copy_buffer_to_image_desc`

For example code of the new staged upload process see:

- the new sample [sapp-staging](https://floooh.github.io/sokol-html5/staging-sapp.html),
  this uploads vertex- and index-chunks via small staging buffers into sections
  of large vertex- and index-buffers.
- for examples of how to manage a dynamic texture atlas, see the updated sokol_imgui.h
  and sokol_fontstash.h headers (in sokol_imgui.h search for `_simgui_update_textures`,
  and in sokol_fontstash.h search for `sfons_flush`)

The sokol_gfx.h public API changes in detail:

- a new runtime feature flag `sg_features.copy_buffer_to_image_relaxed_buffer_type`,
  when this is false, `sg_copy_buffer_to_image()` only accepts staging buffers as source
  (this is the case on D3D11)
- a new runtime feature flag `sg_features.copy_buffer_to_image_relaxed_bytes_per_row`,
  when this is false, the row-pitch of image data in non-staging(!) buffers must
  be a multiple of 256 (this is the above mentioned WebGPU restriction)
- changes in `sg_buffer_usage`:
    - new flag `.staging_buffer`, discussed above
    - new flag `.staging_index_buffer`, a special flavour of staging buffer
      required for WebGL2 when uploading data into an index buffer
    - `.dynamic_update` has been removed (remnant of the old update API)
    - new flag `.copy_src`, this must be set for buffers used as
      source in the `sg_copy_buffer_to_*()` functions
    - new flag `.copy_dst`, this must be set for buffers used as
      destination in `sg_copy_buffer_to_buffer()`
    - `.immutable` has been removed, the immutable flag was actually redundant
      and could be inferred from the other flags, and besides the concept of
      special 'immutable' buffers only ever existed in D3D11
- changed in `sg_image_usage`:
    - `.dynamic_update` has been removed
    - `.copy_src` and `.copy_dst` have been added (note that `.copy_src` currently
      isn't used, because the associated `sg_copy_image_to_*()` are still missing
      (those will be added in one of the next updates)
    - the usage flag `.immutable` still exists but has been deprecated, it will
      be removed with the update which adds the missing `sg_copy_image_to_*()`
      functions
- a new enum `sg_pass_state` and function `sg_query_pass_state()` has been added,
  this can be used to check whether sokol_gfx.h is currently in a pass (and
  what type of pass)
- a struct `sg_buffer_image_location` has been added, this is similar to the
  existing `sg_buffer_location`, but adds image data layout items `.bytes_per_row`
  and `.bytes_per_slice`, used to define the source data layout in `sg_copy_buffer_to_image()`
- a struct `sg_copy_buffer_to_buffer_desc` has been added, this is the parameter
  to the function `sg_copy_buffer_to_buffer()`
- a struct `sg_copy_buffer_to_image_desc` has been added, likewise, parameter
  for `sg_copy_buffer_to_image()`


And some more esoteric changes, which probably/hopefully affect nobody:

- in the structs `sg_buffer_desc` and `sg_image_desc`, the slots for injecting
  native 3D API resources are no longer arrays, this change was necessary because
  staging resources may now not actually have a 3D API backing resource:
    - `sg_buffer_desc.gl_buffers[SG_NUM_INFLIGHT_FRAMES]` => `sg_buffer_desc.gl_buffer`
    - `sg_buffer_desc.mtl_buffers[SG_NUM_INFLIGHT_FRAMES]` => `sg_buffer_desc.mtl_buffer`
    - `sg_image_desc.gl_textures[SG_NUM_INFLIGHT_FRAMES]` => `sg_image_desc.gl_texture`
    - `sg_image_desc.mtl_textures[SG_NUM_INFLIGHT_FRAMES]` => `sg_image_desc.mtl_texture`
- it is no longer legal to inject native resources into buffers and images
  with `.write_transient` usage
- `sg_buffer_info` and `sg_image_info`: struct items that no longer make sense have been removed
- `sg_frame_stats` has been updated to reflect the new resource update API

...also some minor unrelated 'drive-by' bugfixes in sokol_gfx.h

- in the Metal implementation of `sg_begin_pass`, the stencil attachment store action
  was actually assigned from the depth attachment store action
- in the GL backend, creating a compressed texture without initial data is
  now allowed (e.g. no longer asserts)
- in the `sg_write_buffer_*` functions the default write size was computed
  wrong in case of `.src.offset > 0`

And finally a metric shitton of validation checks have been added, not only for
the new `sg_copy_*` functions, but also for the existing `sg_write_*` functions.

PR link: https://github.com/floooh/sokol/pull/1608

Also, don't be scared by the 10k touched lines of code in the PR, the actual
change is less than 2k of 'organic' lines of code touched in the sokol headers.
The rest is LLM-maintained new testing code to dramatically increase test
coverage in the D3D11, GL and Metal backends (coverage went from around 50% to
around 90% on average). This is building on top of the recently created GL,
D3D11 and Metal mock libraries, with WebGPU and Vulkan mocks to follow
'soon-ish'.

Over and out :)

### 14-Sep-2026

- sokol_app.h x11: the mouse lock code has been rewritten to match the
  'deferred lock' model on Windows: Calling sapp_lock_mouse(true/false)
  will only update an internal 'mouse-lock requested' flag, and the
  actual lock state will be updated at most once per frame after the
  sokol-app frame callback.

  PR: https://github.com/floooh/sokol/pull/1602

  Many thanks to @xXAbieGamingXx!

- Also, over the last two weeks I started to improve sokol-gfx test coverage via
  3D API mocking libraries for (so far) D3D11, GL and Metal, and on top
  of those libraries new tests which specifically hammer the sokol_gfx.h
  3D backends (disclaimer: both the mocking libraries and tests are LLM
  maintained). This uncovered a couple of lingering minor bugs in the sokol-gfx
  Metal backend (most are fairly exotic edge cases):

    - the Metal device injected in `sg_setup` was not retained, but then
      released in `sg_shutdown()` (non-issue when ARC is enabled)
    - same for injected external Metal buffers (`sg_make_buffer`), textures
      (`sg_make_image`), and samplers (`sg_make_sampler`), those were missing
      an internal retain call (also a non-issue on ARC builds)
    - in `sg_make_view()` the usual error path was missing when the Metal
      texture view creation fails, now an error is logged and the view is
      created in `SG_RESOURCESTATE_FAILED` state
    - in `sg_make_shader()` and `sg_destroy_shader()` a 'double cleanup'
      could happen when shader function creation partially failed (i.e.
      some succeeded and some failed), this would have been caught by an
      assert in debug mode, but is now properly fixed

  The other new mock tests for the D3D11 and GL backends only led to some minor
  code cleanup fixes, e.g. no actual bugs were discovered).

  Those new mocking libraries also unlock a couple more interesting testing
  scenarios for the future (like fuzzing).

### 12-Sep-2026

- sokol_gfx.h mtl: fix for some older Apple GPUs (used on tvOS devices)
  not supporting base-vertex/instance draws. Unfortunately the baseVertex/baseInstance
  variant of the Metal drawPrimitive doesn't have a silent fallback on such devices when
  baseVertex and baseInstance are zero, but instead throws an error as soon as
  the method is called, which then required two separate code paths in the
  sokol-gfx Metal backend.

  PR: https://github.com/floooh/sokol/pull/1601

  Many thanks to @tomasandrle for the PR!

  PS: I also forgot to mention another recently merged PR by @tomasandrle with
  a minor tvOS specific event handling behaviour change in sokol_app.h's
  iOS backend: https://github.com/floooh/sokol/pull/1600

- sokol_imgui.h: No longer 'scatter-gathers' the Dear ImGui command list
  vertices and indices into heap-allocated memory chunks before writing
  the data into sokol-gfx buffers. Instead, vertex- and index-chunks
  are now written via multiple `sg_write_buffer_transient()` calls.

  This is also a minor breaking change: since sokol_imgui.h no longer
  heap-allocates, the allocator interface in `simgui_desc` has been removed.

  Ticket: https://github.com/floooh/sokol/issues/1604
  PR: https://github.com/floooh/sokol/pull/1605

### 11-Sep-2026

- sokol_gfx.h: the validation layer checks which make sure that
  `sg_write_*_transient()` has been called at least once for a write-transient
  resource in the same frame have been moved from `sg_apply_bindings()` into
  `sg_draw/draw_ex/dispatch()`. This fixes a catch-22 when a per-frame update into a
  write-transient buffer would drop down to zero bytes. Additionally some minor
  cleanup code in the Vulkan backend around resource access flags.

  See ticket https://github.com/floooh/sokol/issues/1598 for details.

  PR: https://github.com/floooh/sokol/pull/1599

  Many thanks to @DctrNoob for raising the issue!

### 07-Sep-2026

Language bindings:

- sokol_fetch.h has now been added to all bindings which missed
  the header so far (C3, Jai, Nim, Odin, Rust).

  Main PR: https://github.com/floooh/sokol/pull/1596

- bindings for sokol_imgui.h, sokol_gfx_imgui.h and sokol_app_imgui.h
  have been added to the language bindings which didn't have them so far
  (C3, Jai, Nim, Odin, Rust), but without the out-of-the-box
  build system integration of the Zig and D bindings. Instead the
  user must take care of integrating Dear ImGui into the project
  themselves by following new instructions in the readme.

  Main PR: https://github.com/floooh/sokol/pull/1597

### 06-Sep-2026

Added a new header `sokol_cmdbuf.h`. This implements a simple record/replay
mechanism for sokol_gfx.h functions that need to be issued inside a
render or compute pass and that way allows to move those calls outside
of passes.

For more information see the header documentation in [util/sokol_cmdbuf.h](https://github.com/floooh/sokol/blob/master/util/sokol_cmdbuf.h),
and for a usage example the new sample [cmdbuf-sapp](https://floooh.github.io/sokol-html5/cmdbuf-sapp.html).

Planning ticket: https://github.com/floooh/sokol/issues/1557

PR: https://github.com/floooh/sokol/pull/1593

The new header has also been added to all language bindings.

### 30-Aug-2026

sokol_gfx.h: the next implementation step of the new resource update API:

The 'stream-update' mode for buffers and images has been replaced with
a 'write-transient' mode. Write-transient resources must be written
with CPU-side data in the same frame that data is consumed by the GPU
(e.g. the data will not survive into the next frame).

This is a breaking change for 'streaming resources', use the following
change recipe to migrate code over to the write-transient update mode:

- When creating buffers and images, change the usage flag `.usage.stream_update = true`
to `.usage.write_transient = true`.
- Replace `sg_update_buffer()` calls with `sg_write_buffer_transient()`,
e.g. old:
    ```c
    sg_update_buffer(buf, &(sg_range){ .ptr = data_ptr, .size = data_size });
    ```
    New:
    ```c
    sg_write_buffer_transient(&(sg_write_buffer_desc){
        .src.data = { .ptr = data_ptr, .size = data_size },
        .dst.buffer = buf,
    });
    ```
- Replace `sg_update_image()` calls with `sg_write_image_transient()`,
e.g. old:
    ```c
    sg_update_image(img, &(sg_image_data){
        .mip_level[0] = { .ptr = mip_data_ptr, .size = mip_data_size }
    });
    ```
    New:
    ```c
    sg_write_image_transient(&(sg_write_image_desc){
        .src.data = { .ptr = mip_data_ptr, .size = mip_data_size },
        .dst.image = img,
    });
    ```
- Note that the `sg_write_image_transient()` and `sg_write_buffer_transient()`
functions slightly differ in behaviour compared to the old update functions:
    - The write-transient functions can be called multiple times per frame,
      but only before the buffer or image is first used in the same frame. If you
      have been using an intermediate memory buffer to scatter-gather data snippets
      in order to do a single update call per frame before, this might be a good
      opportunity to get rid of the intermediate memory buffer and use multiple
      write-transient calls instead, but be aware of the downsides:
        - many small updates are still much less efficient than few bigger updates
        - be aware of the 4-byte alignment requirement for the destination buffer
          offset in `sg_write_buffer_transient()` (this is usually only a problem
          for index buffers with 16-bit indices)
    - Partial updates are possible, e.g. a buffer or image can be incrementally
      populated with data snippets.
- Also note that interleaving buffer updates and rendering via
  `sg_append_buffer()` is no longer possible for write-transient resources (this
  was never recommended because it incurred a very expensive lock-stall on some
  backend 3D APIs). The plan to help with such interleaved update/render scenarios
  is by introducing a new `sokol_cmdbuf.h` header (see:
  https://github.com/floooh/sokol/issues/1557).

For the full details, read the updated header documentation: search for
`sg_write_buffer_transient` and `sg_write_image_transient` in the doc
header of sokol_gfx.h, and read the documentation of the structs
`sg_write_buffer_desc` and `sg_write_image_desc`.

Also see the updated sokol-samples (WebGPU capable browser needed).

For `sg_write_buffer_transient`:

- [instancing](https://floooh.github.io/sokol-webgpu/instancing-sapp-ui.html)
- [instancing-pull](https://floooh.github.io/sokol-webgpu/instancing-pull-sapp-ui.html)
- [ozz-storagebuffer](https://floooh.github.io/sokol-webgpu/ozz-storagebuffer-sapp.html)
- [slug](https://floooh.github.io/sokol-webgpu/slug-sapp.html)
- [box3d-simple](https://floooh.github.io/sokol-webgpu/box3d-simple-sapp.html)

...and for `sg_write_image_transient`:

- [dyntex](https://floooh.github.io/sokol-webgpu/dyntex-sapp-ui.html)
- [dyntex3d](https://floooh.github.io/sokol-webgpu/dyntex3d-sapp.html)
- [ozz-skin](https://floooh.github.io/sokol-webgpu/ozz-skin-sapp.html)
- [plmpeg](https://floooh.github.io/sokol-webgpu/plmpeg-sapp.html)

The following 'tier-2' headers have been updated to use `sg_write_buffer_transient`:

- [sokol_imgui.h](https://github.com/floooh/sokol/blob/master/util/sokol_imgui.h)
- [sokol_nuklear.h](https://github.com/floooh/sokol/blob/master/util/sokol_nuklear.h)
- [sokol_gl.h](https://github.com/floooh/sokol/blob/master/util/sokol_gl.h)
- [sokol_debugtext.h](https://github.com/floooh/sokol/blob/master/util/sokol_debugtext.h)
- [sokol_spine.h](https://github.com/floooh/sokol/blob/master/util/sokol_spine.h)


### 28-Aug-2026

- sokol_gfx/app/fetch.h emscripten: fix a wasm64 compatibility issue of the
  Emscripten helper function `UTF8toString()`. For details see:
  https://github.com/floooh/sokol/pull/1590.

  Many thanks to @schaten for the PR!

### 26-Aug-2026

- sokol_gfx.h wgpu: small but important bug-fix in the WebGPU backend when using
  sparse uniform-block bindslots.

  Ticket: https://github.com/floooh/sokol/issues/1586
  PR: https://github.com/floooh/sokol/pull/1587

  New regression sample: https://floooh.github.io/sokol-webgpu/sparse-ub-slots-sapp.html

  Many thanks to @bgourlie for the bug report!

### 18-Aug-2026

- sokol_gfx_imgui.h: fix a potential buffer overrun when the sokol_gfx.h resource pools
  are filled up to the last slot, this was caused by off-by-one error when allocating
  the associated pools on the sokol_gfx_imgui.h side. In general all the related
  code with pool slot lookups is now much cleaner and robust (like new debug-mode range
  checks via asserts).

  Ticket: https://github.com/floooh/sokol/issues/1584
  PR: https://github.com/floooh/sokol/pull/1585

### 17-Aug-2026

- In sokol_gfx.h fixed broken storage image validation (this was a regression from the
recent write-unsealed update).

  Ticket: https://github.com/floooh/sokol/issues/1583

- sokol_spine.h: fixed a bug in the embedded `sg_shader_desc` struct for D3D11/HLSL
where the fragment shader uniform block was set to the wrong HLSL bindslot. This
caused the wrong pre-multiplied-alpha mode to be selected in the shader.

  Ticket: https://github.com/floooh/sokol/issues/1582

Many thanks to @mattiasljungstrom for the detailed bug reports!

### 10-Aug-2026

sokol_gfx.h: in sg_make_pipeline, the decision whether 'vertex attribute
auto-offset computation' should be performed is now decided separately
for each vertex buffer slot (see this ticket for details: https://github.com/floooh/sokol/issues/1552).

PR: https://github.com/floooh/sokol/pull/1576

Many thanks to @nihiL7331!

Also note a couple of other minor fixes that happened today:

- sokol_gfx_imgui.h: a deprecated usage of BeginChild has been updated (https://github.com/floooh/sokol/commit/6c3fa5ac6493f4a157f4a8d9740ef0ede1d69ebb)
- a general bugfix-sweep in sokol_gfx_imgui.h (nothing particularly critical: https://github.com/floooh/sokol/commit/7ecd68d1b8fd0216c06e3a378ffb211745abff0e)
- in the WebGPU backend, fixed an edge case in the index-buffer bindings cache (the index format wasn't
  taken in account): https://github.com/floooh/sokol/commit/e309617e1331ac554906d9b3ff79eee59b482c55

Also the sokol-nim bindings and examples are currently being updated for 'Nim-next' (Nimony),
thanks to @leiserfg for taking care of that!

### 09-Aug-2026

sokol_gfx.h: A new way to populate immutable buffers and images via a new 'unsealed'
resource state. This is the first step towards a new resource update API which has
been rolling around in the back of my head for a very long time.

The gist is:

1. Create immutable buffers and images with a new usage flag `desc.usage.write_unsealed = true`
   and without providing initial data, this will create the resource object in
   a new resource state `UNSEALED`.
2. While the resource is in unsealed state, call the following new functions once
   or multiple times to populate the resource content with data in CPU memory:
    ```c
    void sg_write_buffer_unsealed(const sg_write_buffer_desc* desc);
    void sg_write_image_unsealed(const sg_write_image_desc* desc);
    ```
3. When done, 'seal' the resource object so that it can be used in
   render- or compute-passes, this transitions the resource state from
   `UNSEALED` to `VALID`:
    ```c
    void sg_seal_buffer(sg_buffer buf);
    void sg_seal_image(sg_image img);
    ```

These new functions are especially useful to populate large resources from
smaller pieces because you no longer need to allocate a large intermediate
chunk of system memory to gather all the data before creating the resource.
Instead you can create an empty immutable resource upfront and then write
the initial content piece by piece.

Especially the `sg_write_image_unsealed` function allows much more flexibility
than before:

- Allows to update subregions of a mipmap, previously only an entire mipmap
  could be updated at a time
- The source pixel data no longer has to be packed tightly in memory, but can
  have a custom row- and slice-pitch.

Trying to bind a resource in `UNSEALED` state is not a hard error but will
silently skip the next draw- or dispatch-calls while the unsealed resource
remains bound. This behaviour is in line with other non-`VALID` resource
states.

For more details, please see the new documentation header section
`ON POPULATING IMMUTABLE RESOURCES` and the updated inline documentation
for the new structs `sg_write_buffer_desc` and `sg_write_image_desc`.

The following samples have been updated to use the new functions:

- [vertexindexbuffer-sapp](https://floooh.github.io/sokol-webgpu/vertexindexbuffer-sapp.html): uses `sg_write_buffer_unsealed()`
  to write the separate vertex- and index-chunks (this one requires a WebGPU capable browser)
- [cubemap-jpeg-sapp](https://floooh.github.io/sokol-html5/cubemap-jpeg-sapp.html): uses `sg_write_image_unsealed()` to
  write the loaded cubemap faces separately.

And a new test/sample has been written which allows to tinker with the `sg_write_image_unsealed()`
functionality, including what the resulting source code would look like:

- [writeimage-sapp](https://floooh.github.io/sokol-html5/writeimage-sapp.html)

Implementation PR: https://github.com/floooh/sokol/pull/1554

Some additional info re the new resource update API:

I have decided to split this into small updates which
each implement one feature of the new API. In general the new
API is split into 3 areas, which will be released as incremental
updates roughly in this order:

- writing CPU-side data to GPU resources
    - initialize immutable buffers and images via 'write-unsealed' (this update)
    - write-transient: for writing data that's consumed later
      in the same frame and doesn't survive into the next frame
      (replacement for the current `usage.stream_update`)
    - write-persistent: for writing data into resources that survive
      until overwritten or the resource is destroyed (replacement
      for the current `usage.dynamic_update`)
- copying data between GPU resources:
    - copy-buffer-to-buffer
    - copy-buffer-to-image
    - copy-image-to-image
    - copy-image-to-buffer
- reading GPU-side data back into CPU-side memory (most likely
  asynchronous with a completion callback):
    - read-buffer
    - read-image

...and a couple of minor updates:

- in the sokol_app.h vulkan backend, a DebugUtilsMessenger object is now created
  (in debug build mode) which routes messages from the Vulkan driver and
  validation layers to the installed sokol-app logging function.
- the sokol_gfx_imgui.h header has been updated for the new write-unsealed
  types and functions

### 03-Aug-2026

sokol_app.h vk: Fixed a serious window resizing problem on Linux with NVIDIA drivers. This seems
to be the only combo which may actually return `VK_ERROR_OUT_OF_DATE_KHR`
from `vkAcquireNextImageKHR`, and this error path wasn't properly handled before
(because that error is never triggered on any of my devices).

Many thanks to @PossiblyAShrub reporting and investigating the problem, and for testing the fix!

Issue: https://github.com/floooh/sokol/issues/1564
PR: https://github.com/floooh/sokol/pull/1565

### 29-Jul-2026

sokol_gfx.h vk: fix a synchronization2 validation layer warning when using a render attachment
with `SG_LOADACTION_LOAD`.

Ticket: https://github.com/floooh/sokol/issues/1558
PR: https://github.com/floooh/sokol/pull/1560

Many thanks to @alexschlessinger for the ticket and investigation!

### 25-Jul-2026

sokol_imgui.h has been fixed for Dear ImGui v1.92.9: in the result of `ImGui::GetDrawData()`
call, the `CmdListsCount` item has been obsoleted in favour of `CmdLists.Size`. The symptom
is that your UI suddenly comes out blank (e.g. no UI rendered).

Fixed in PR: https://github.com/floooh/sokol/pull/1555

### 19-Jul-2026

sokol_shape.h: some breaking changes:

- it's now possible to omit vertex components (vertex component formats are still
  hardwired though)
- new public constants `SSHAPE_MIN_VERTEX_SIZE` and `SSHAPE_MAX_VERTEX_SIZE`
- some public structs have been removed or renamed to make more sense with the changed behaviour:
  - `sshape_vertex_t` => removed, since a hardwired struct doesn't make sense anymore with the
    flexible vertex layout
  - `sshape_buffer_t` => `sshape_state_t`
  - `sshape_buffer_item_t` => `sshape_buffer_state_t`
- the shape-builder functions now modify the 'shape state struct' in place instead of returning
  a modified copy

Also check the source code of the updated example [shapes-sapp.c](https://floooh.github.io/sokol-html5/shapes-sapp.html)

PR: https://github.com/floooh/sokol/pull/1550

### 15-Jul-2026

sokol_app.h android: added a platform-specific 'native' event callback
which allows to intercept *all* Android events. See PR https://github.com/floooh/sokol/pull/1551
for details. Many thanks to @jasonfrowe!

### 08-Jul-2026

sokol_gfx.h gl/gles3: harmonize internal format of depth-stencil textures
with the other backends to `GL_DEPTH32F_STENCIL8`, **NOTE** though that unlike
other backends this only affects depth-stencil textures created via sokol_gfx.h,
the swapchain framebuffers created via sokol_app.h are still limited to
D24/S8 (this is because the WGL/GLX/NSOpenGL glue libraries don't allow
to explicitly request a floating point depth buffer).

PR: https://github.com/floooh/sokol/pull/1548

### 07-Jul-2026

sokol_app.h + sokol_gfx.h d3d11: a small udpate which harmonizes the internal
pixel format for depth-stencil buffers with the Metal, Vulkan and WebGPU backends
(the internal format has been changed from `DXGI_FORMAT_D24_UNORM_S8_UINT` to
`DXGI_FORMAT_D32_FLOAT_S8X24_UINT`, e.g. 32-bit float for depth and 8-bit uint
for stencil). Note that the GL backends currently still use a 24/8 bit
depth-stencil format.

PR: https://github.com/floooh/sokol/pull/1545

### 02-Jul-2026

The 'advanced swapchain configuration update'!

New sokol_app.h features:

- Better depth-buffer control: it's now finally possible to configure the
  swapchain without depth buffer, or with a depth buffer without
  stencil component via the new `sapp_desc.depth_format` struct member. This can
  be set to `SAPP_PIXELFORMAT_NONE` (no depth buffer),
  `SAPP_PIXELFORMAT_DEPTH` (depth-only buffer) or
  `SAPP_PIXELFORMAT_DEPTH_STENCIL` (depth-stencil buffer). The default is
  `SAPP_PIXELFORMAT_DEPTH` (**NOTE**: previously the default was to create
  a depth-stencil buffer, so this might be a breaking change for you).
- SRGB framebuffer support: it's now possible to request an SRGB framebuffer via
  `sapp_desc.srgb`, this works on all platforms and backends except WebGL2.
- Experimental HDR support: `sapp_desc.hdr` allows to request an HDR framebuffer.
  Currently this is only implemented for WebGPU and macOS/iOS+Metal. HDR mode
  means that the window system glue is configured to display HDR content,
  and that the framebuffer is using an unnormalized RGBA16F pixel format.
- Composite mode: allows to request a transparent framebuffer via
  `sapp_desc.composite_mode = SAPP_COMPOSITEMODE_PREMULTIPLIED`. This is mainly
  useful on the web to render on top of a webpage. On native platforms currently
  only macOS+Metal is supported for rendering a transparent window on top of the
  desktop background.
- Disable vsync: on some plaform/backend combos it's now possible to disable
  vsync-throttling via (`sapp_desc.disable_vsync`), this is currently mainly
  intended as debugging feature to check how fast the per-frame code runs without
  vsync-throttling.  Disabling vsync is not currently supported on macOS, iOS,
  Android and the web (mainly because disabling vsync would require a separate
  code path in those cases, or in case of macOS+GL the feature simply being
  broken in the GL driver). In the future this will probably be replaced with a proper
  'presentation mode enum', but this is also tricky because the features and
  capabilities differ drastically between the various window system glues.

Other sokol_app.h changes and notes:

- A new `sapp_pixel_format` item has been added: `SAPP_PIXELFORMAT_RGBA16F` (used
  for HDR framebuffers)
- A new `sapp_composite_mode` enum has been added with two items: `SAPP_COMPOSITEMODE_OPAQUE`
  and `SAPP_COMPOSITEMODE_PREMULTIPLIED`
- A new nested struct `sapp_desc.metal` has been added with a boolean `disable_display_sync`.
  This is wired to `CAMetalLayer.displaySyncEnabled`. Setting `sapp_desc.metal.disable_display_sync` to
  true has the effect that `CAMetalLayer` doesn't wait for vsync to present the current frame,
  however vsync-throttling is still in effect via `CADisplayLink` (I spent a couple of days
  experimenting with removing CADisplayLink, since theoretically it's redundant when CAMetalLayer
  waits for vsync anyway, but this resulted in a much more jittery frame pacing). Still, disabling
  `CAMetalLayer.displaySyncEnabled` seems to slightly reduce input-to-screen latency so it
  made sense to add this very specialized configuration option.
- **BREAKING**: the `sapp_desc.alpha` struct member has been removed and replaced with `sapp_desc.composite_mode`
- **BREAKING**: the `sapp_desc.html5.premultiplied_alpha;` struct member has been replaced in favour of `sapp_desc.composite_mode`
- **BREAKING**: the function `sapp_get_swapchain()` has been renamed to `sapp_acquire_swapchain()`
  (the new name makes it clearer that this function is only supposed to be called once per
  frame). Note though that the sokol_glue.h function `sglue_swapchain()` keeps its name, so
  if you use sokol_app.h together with sokol_glue.h, no code changes are needed
- Internal code cleanup: the Metal-specific code in the macOS/iOS backends has been unified
- On macOS+Metal, calling `sapp_acquire_swapchain()` now returns an 'invalid swapchain'
  when the window is obscured. This then causes all rendering operations in the
  sokol-gfx swapchain-pass to be skipped (or you may decide to skip the entire pass
  in the first place by looking at the returned `sapp_swapchain.invalid` boolean)
- **NOTE**: the `CoreGraphics` framework must now be linked when building for iOS+Metal
- **NOTE**: on Emscripten+WebGPU be aware of this new-found issue in emdawnwebgpu:
  https://issues.chromium.org/issues/529689760 (TL;DR: disable the Closure pass for now
  until this is fixed - it only affects the new experimental HDR feature though)
- **NOTE**: when vsync is disabled, `sapp_frame_duration()` will return the
  **unfiltered** frame duration, this is because on some platform/backend combos
  running with vsync disabled results in very erratic frame pacing (e.g. occasional
  'long frames' where the frame duration jump from sub-millisecond to multiple milliseconds).
- **NOTE**: on macOS with the GL backend, `swap_interval` and `disable_vsync` are
  without effect. This seems to be a bug in the macOS GL implementation going
  back to macOS 13.

Changes in sokol_gfx.h

- the missing pixel format `SG_PIXELFORMAT_SBGR8A8` has been added (the SRGB variant of BGRA8)
- two new validation layer checks have been added when creating a `sg_pipeline` object
  which check that certain depth states are compatible with the expected depth buffer configuration
  (those trigger when no depth buffer exists but the pipeline state expects one)
- srgb-related bugfix in the D3D11 backend: MSAA resolve failed in `sg_end_pass()` when
  rendering into an SRGB+MSAA render attachment
- new deprecation warnings for Intel Mac specific Metal features in the macOS 27 SDK
  have been silenced via `#pragma clang diagnostic ignored "-Wno-deprecated-declarations"`

Notable changes in other sokol headers:

- sokol_imgui.h now applies a 'counter-gamma-correction' when rendering into
  an SRGB framebuffer (this is detected by first looking at `simgui_desc.color_format`,
  and when this is the default value by looking at `sg_query_desc().environment.defaults.color_format`)
- in sokol_audio.h an iOS deprecation warning in the iOS 27 SDK about `AVAudioSessionInterruptionType`
  has been silenced

New and updated sokol samples (note: WebGPU browser support required):

- [srgb-sapp](https://floooh.github.io/sokol-webgpu/srgb-sapp.html): the 'Hello Triangle' into an SRGB framebuffer
- [srgb-msaa-sapp](https://floooh.github.io/sokol-webgpu/srgb-msaa-sapp.html): same but into an SRGB+MSAA framebuffer
- [srgb-offscreen-sapp](https://floooh.github.io/sokol-webgpu/srgb-offscreen-sapp.html): test rendering into an
  SRGB framebuffer with and without MSAA
- [compositemode-sapp](https://floooh.github.io/sokol-webgpu/compositemode-sapp.html): render a transparent canvas
  on top of other content (in this case: wikipedia loaded into an iframe), also works on native macOS+Metal just
  without the webpage (instead the desktop is peaking through)
- [hdr-sapp](https://floooh.github.io/sokol-webgpu/hdr-sapp.html): test the new HDR framebuffer feature
  (only tested on Chrome+WebGPU and native macOS+Metal on my MBP)
- most 2D sokol samples are now configured without a depth buffer (note that sokol_gl.h currently requires
  a depth buffer even when only rendering 2D content)

PR link: https://github.com/floooh/sokol/pull/1520

### 11-Jun-2026

- sokol_app.h linux: fixed a long-standing bug in the sokol-app Linux backend
  where `sapp_get_clipboard_string()` returned a null pointer instead of an
  empty string when the clipboard is empty or when an error occurs while
  querying the clipboard.

  Issue: https://github.com/floooh/sokol/issues/1538
  PR: https://github.com/floooh/sokol/pull/1539

  Many thanks to @OrfeasPliaridis for reporting the problem!

### 05-Jun-2026

- sokol_app.h android: Update the default framebuffer config from 16-bit
  depth buffer and no stencil buffer to 24/8 depth-stencil buffer. Also
  correctly setup multisampling.

  Issue: https://github.com/floooh/sokol/issues/1530
  PR: https://github.com/floooh/sokol/pull/1531

  Many thanks to @stark26583 for the identifying the issue and providing
  the initial PR!

### 29-May-2026

- sokol_app.h macos: don't disable 'mouse event coalescing' (coalescing merges
  high frequency mouse-move events into low frequency events). Coalescing was
  disabled in March 2021 in an attempt to *reduce* mouse lag, but with high
  frequency mice this might actually have the opposite effect and introduce
  extreme mouse lag by flooding the event queue with 'raw' mouse move events (at
  least this is a current theory, also neither GLFW nor SDL have coalescing
  disabled, so I guess it's the right thing to do)

  Related ticket: https://github.com/floooh/sokol/issues/1344

  Commit: https://github.com/floooh/sokol/commit/4ad893e4cccb983d431d106547fed2ee42b6b232

### 28-May-2026

Please be aware of the following bug reports and fixes in recent days:

- sokol_gfx.h gl: a `&` vs `&=` confusion when tracking storage image
  memory barrier bits
  - Issue: https://github.com/floooh/sokol/issues/1521
  - Fix: https://github.com/floooh/sokol/commit/1dd48f8614a0044228e4ad5dd70d03a444566195
- sokol_gfx.h: `texture` vs `storageTexture` confusion when initializing storage
  image BindGroupLayoutEntry, also in the same PR is a bugfix for the
  `glBindImageTexture` call in the GL backend (I misunderstood the purpose
  of the `layered` argument):
  - Issue: https://github.com/floooh/sokol/issues/1522
  - Fix: https://github.com/floooh/sokol/issues/1525
- sokol-shdc: added a missing `#include` when runtime reflection functions
  are code-generated:
  - Issue: https://github.com/floooh/sokol-tools/issues/216
  - Fix: https://github.com/floooh/sokol-tools/pull/217

Many thanks to @mattiasljungstrom, @oyisre and @erincatto for the reports, investigations
and suggested fixes!

### 24-May-2026

- sokol_app.h vulkan: Properly fix the situation when
  `vkGetPhysicalDeviceSurfaceCapabilitiesKHR` returns a width and height of zero.
  This is for instance the case when minimizing the application window on Windows.
  The Intel Vulkan driver refuses to create a swapchain object in that case
  (previously resulting in a triggered assert), while the Nvidia Vulkan driver
  happily creates a zero-sized swapchain object and image objects (there are
  validation layer errors though). In this situation, sokol_app.h will now go into
  an 'invalid swapchain state' until the window is deminimized. This builds on top
  of the recent introduction of 'invalid swapchain passes' in sokol-gfx (such an
  invalid swapchain pass silently skips all rendering operations).

  Please note that the Vulkan backend should still be considered 'experimental'
  (especially on Windows).

  PR: https://github.com/floooh/sokol/pull/1518

### 21-May-2026

- sokol_imgui.h: fix for removal of the deprecated `ImDrawCallback_ResetRenderState`
  magic value (only an issue when building with `IMGUI_DISABLE_OBSOLETE_FUNCTIONS`).

  Original issue which introduced the magic value check: https://github.com/floooh/sokol/issues/1000
  New issue with the breakage report: https://github.com/floooh/sokol/issues/1514
  Fix PR: https://github.com/floooh/sokol/pull/1515

### 11-May-2026

- A new header `sokol_framebuffer.h` has been added which provides a 'CPU framebuffer'
  in 32-bits-per-pixel direct-color mode or 8-bits-per-pixel color-palette mode
  (Mode13H-style).

  Implementation PR: https://github.com/floooh/sokol/pull/1495

  New samples:
    - [framebuffer-sapp.c](https://floooh.github.io/sokol-html5/framebuffer-sapp.html): a 'simplest possible' example
    - [ilbm-sapp.c](https://floooh.github.io/sokol-html5/ilbm-sapp.html): load and display Amiga IFF ILBM images

  The following side-projects have also been moved to sokol_framebuffer.h (see the
  sokol_framebuffer.h implementation PR for links to the side-project PRs):
    - [Doom on Sokol](https://floooh.github.io/doom-sokol/)
    - [Tiny Emulators](https://floooh.github.io/tiny8bit/)

### 04-May-2026

- sokol_app.h android: The sokol-app Android backend now uses the Choreographer
  API (if available) for frame pacing and for the frame duration (which has
  much less jitter, similar to CADisplayLink on macOS/iOS).

  Many thanks to @learnopengles for the PR!

  Issue: https://github.com/floooh/sokol/issues/1502
  PR: https://github.com/floooh/sokol/pull/1503

### 01-May-2026

- sokol_app.h macos: Move `activationPolicy` in front of window
  creation. This fixes the edge case that when the app is built as 'bare'
  cmdline executable (e.g. not as a macOS app bundle with Info.plist file),
  and the exe is started from a fullscreen terminal, the application window
  would be opened on the same screen as the fullscreen app before visibility
  and control switches to the desktop screen (but leaving the app window
  on the now hidden terminal screen). Moving activationPolicy before
  window creation fixes the behaviour and makes it identical with app bundles
  (visibility and focus switch to the desktop screen first, then the window
  is opened on the desktop screen).

  Many thanks to @johannesmono for reporting the issue and suggesting the
  correct solution!

  Issue: https://github.com/floooh/sokol/issues/1500
  PR: https://github.com/floooh/sokol/pull/1501

### 26-Apr-2026

A new code-generation script has been added which compiles and injects the embedded
shaders into sokol headers. This is a purely internal change which reduces
manual work on my side when the embedded shaders need to be updated. There shouldn't
be any observable differences when using the sokol headers.

The affected headers are: sokol_gl.h, sokol_debugtext.h, sokol_fontstash.h,
sokol_imgui.h, sokol_nuklear.h and sokol_spine.h

PR: https://github.com/floooh/sokol/pull/1496

### 25-Apr-2026

- Please take note of this [sokol-shdc update](https://github.com/floooh/sokol-tools/blob/master/CHANGELOG.md#25-apr-2026)
  (only affects WGSL code generation).

### 21-Apr-2026

- Added a new header [sokol_letterbox.h](util/sokol_letterbox.h), this is just
  a single helper function which returns viewport parameters to render
  fixed-aspect-ratio content in a variable-aspect-ratio window (something that
  I found myself using in pretty much all my toy projects). The header is standalone and can
  be used with any rendering API that has a function to set the viewport rectangle.

  See the [letterbox-sapp.c WASM sample and example code](https://floooh.github.io/sokol-html5/letterbox-sapp.html)
  to understand the feature set.

  PR: https://github.com/floooh/sokol/pull/1491

### 20-Apr-2026

- fix various warts in the language bindings generator scripts which
  reduces manual overhead for adding new headers to the bindings
  (small breaking change in the sokol-zig bindings: the module `sgimgui`
  has been renamed to `gfximgui` and the module `sappimgui` to `appimgui`)

  Ticket: https://github.com/floooh/sokol/issues/1489
  PR: https://github.com/floooh/sokol/pull/1490

### 19-Apr-2026

- sokol_gfx.h: swapchain render-passes can now be marked as 'invalid' via the
  new boolean `sg_swapchain.invalid`. When this flag is set to true, all other
  struct members must be zeroed, and sokol-gfx will silently skip all rendering
  operations in this pass. The purpose of the flag is to communicate to sokol-gfx
  that the external swapchain handling code cannot provide valid rendering
  surfaces, or that rendering to this swapchain needs to be skipped for other
  reasons. On its own the sokol-gfx feature isn't useful, it needs coordination
  with the external swapchain code (without this coordination, the external swapchain
  code may still keep presenting the swapchain, causing flicker)
- sokol_gfx.h vulkan: missing validation for Vulkan swapchain resources has
  been added to the validation layer in the `sg_begin_pass()` call

  Ticket: https://github.com/floooh/sokol/issues/1480
  PR: https://github.com/floooh/sokol/pull/1482

### 13-Apr-2026

- sokol_audio.h emscripten: added handling for the WebAudio 'interrupted'
  state (Safari specific behaviour). The sokol_audio.h code which handled
  WebAudio suspend/resume could be confused if the audio context goes into
  the so far unknown state 'interrupted'.

  More details in the PR: https://github.com/floooh/sokol/pull/1479

- sokol_gfx.h: update pixel format cababilities for most backends:
  - GL 4.3+: the pixel format compute read/write flags have been updated
    according the table in the glBindImageTexture documentation:
    https://registry.khronos.org/OpenGL-Refpages/gl4/html/glBindImageTexture.xhtml
  - GLES 3.1+: same, but for the pixel format table in
    https://registry.khronos.org/OpenGL-Refpages/es3/html/glBindImageTexture.xhtml
  - Metal: the pixel format compute read/write flags have been updated
    according to https://developer.apple.com/metal/Metal-Feature-Set-Tables.pdf
    (with the caveat that some limits of older iOS device GPUs are ignored - specifically A8 to A10).
  - WebGPU: pixel format caps have been updated with the optional features
    provided by the extensions `float32-blendable` and `texture-formats-tier1`
    and `texture-formats-tier2`
  - Vulkan: pixel format caps initialization has been rewritten from a hardwired table
    to querying caps dynamically (similar to the D3D11 backend)
  - D3D11: no changes, this was already querying all pixel format caps via the API

- sokol_app.h wgpu: the sokol-app WebGPU backend now requests the optional
  extensions `shader-f16`, `float32-blendable` and `texture-formats-tier2`
  (`texture-formats-tier1` is not specifically requested because it is included
  in `tier2`).

PR: https://github.com/floooh/sokol/pull/1476
related ticket: https://github.com/floooh/sokol/issues/1473

### 08-Apr-2026

Some minor code cleanup in sokol_audio.h:

- sokol_audio.h macos/ios: the config option `SAUDIO_OSX_USE_SYSTEM_HEADERS`
  and embedded AudioToolbox interface declarations have been removed, instead
  the AudioToolbox header is now always included, this was a workaround for
  an ancient Zig issue (https://github.com/ziglang/zig/issues/8360) which had
  been fixed for a long time
- sokol_audio.h windows: a new setup config item `saudio_desc.win32.skip_coinitialize`.
  When this is set to true in the `saudio_setup()` call, sokol_audio.h will
  not call `CoInitializeEx` and `CoUninitialize` instead the library user is
  responsible for initializing COM. See https://github.com/floooh/sokol/issues/1398
  for when that might be useful.

PR: https://github.com/floooh/sokol/pull/1474

### 06-Apr-2026

- sokol_app.h win32+d3d11+gl: minimizing the window no longer causes the framebuffer
  size to be reset to 1x1 pixels, and also no longer sends a resize-event to
  the sokol-app event callback. This behaviour is consistent with other
  platforms and doesn't cause Dear ImGui windows to be piled up in the top-left
  corner. Note that behaviour for the experimental Vulkan backend is unchanged,
  and minimizing the window currently causes a panic with Vulkan on Windows
  (separately tracked via https://github.com/floooh/sokol/issues/1470).

  Issue: https://github.com/floooh/sokol/issues/1465
  PR: https://github.com/floooh/sokol/pull/1469

- sokol_app.h win32: dpi-awareness code cleanup:
  - the process is now always set to 'dpi aware' in the D3D11 backend, not only
    when `sapp_desc.high_dpi` is set to true (for the GL and Vulkan backend, the
    process is still set to dpi-unaware when the sokol_app.h is initialized without
    `sapp_desc.high_dpi` so that window-system upscaling works)
  - a `WM_DPICHANGED` message no longer triggers an assert when dpi-awareness had
    already been initialized outside sokol_app.h (e.g via manifest.xml), fixes
    https://github.com/floooh/sokol/issues/1369

  PR: https://github.com/floooh/sokol/pull/1471

### 03-Apr-2026:

- sokol_gfx.h: add support for the 10/10/10/2-bit packed, signed vertex
  format `SG_VERTEXFORMAT_INT10_N2`. Note that this format is not portable
  (not supported in the D3D11 and WebGPU backends). Check the new feature
  flag `sg_features.vertexformat_int10_n2` for support.

  Many thank to @exavi for the initial PR (https://github.com/floooh/sokol/pull/1466)!

### 02-Apr-2026

- sokol_app.h: a complete rewrite of the frame timing code to fix a couple
  of known issues:
  - The frame time smoothing now happens with a simple 'EMA filter'
    (EMA == Exponential Moving Average) instead of the previously used
    'Moving Average' filter. The new filter adjusts more quickly and
    less abruptly to spikes while giving about the same amount of smoothing.
    Currently the filter parameters are hardwired to work well for typical
    refresh rates. If that is too restrictive it might make sense to
    make them adjustable via `sapp_desc`.
  - In the D3D11/DXGI backend, the DXGI-based timing code has been removed.
    There were just too many caveats where the DXGI-provided timestamp
    isn't updated or provides useless data (for instance when the window is
    obscured or minimized, or when vsync is disabled via an external GPU
    vendor control panel).
  - A new function has been added to obtain the unfiltered frame duration:
    `sapp_frame_duration_unfiltered()`.
  - One known issue remains: on my Win11+NVIDIA gaming PC, when vsync is forced
    off via the NVIDIA control panel, frame time may vary wildly.  A typical
    frame might be 0.1ms, but in some sessions there may be 3..4ms spikes every
    half second or so - such an extreme difference will still throw off the filter
    (using the unfiltered frame duration works fine in this case though).
    Technically this is an unsupported scenario (since sokol_app.h doesn't have an
    'official' feature to disable vsync), that's why I decided to merge despite
    this known issue (also the vsync-off behaviour is still much better than
    before where it didn't work at all).

- a new debug-visualization header has been added: `sokol_app_imgui.h`. Same
  ideas as `sokol_gfx_imgui.h`, e.g. a debugging UI which allows to inspect
  sokol_app.h state (most importantly: a timing hud with a history graph for
  filtered and unfiltered frame duration). To see this in action go here: https://floooh.github.io/sokol-html5/cube-sapp-ui.html

  ...and in the menubar open `sokol-app => Hud`.

- An unrelated minor change in sokol_gfx_imgui.h: stringified
  enums are now without prefixes (e.g. `"SG_PIXELFORMAT_RGBA8"`
  is now just `"RGBA8"`. This is more compact and also makes more
  sense when the debug UI is used with the non-C language bindings.

  Related PR: https://github.com/floooh/sokol/pull/1463

### 03-Mar-2026

- sokol_app.h macos+metal: Merged PR https://github.com/floooh/sokol/pull/1453,
  this is a followup to the recent removal of MTKView. In specific situations
  on macOS 14, occluding or minimizing the app window would crash in
  the `CADisplayLink.invalidate` method (not reproducible in macOS 26). The
  workaround is to pause/unpause the CADisplayLink instead of invalidating
  and creating the object.

  For more details also see the issue: https://github.com/floooh/sokol/issues/1448

  Many thanks to @rizerco!

### 23-Feb-2026

- sokol_app.h ios+metal: Remove MTKView from the iOS+Metal backend and
  migrate to UIScene lifecycle events.
  - Implement the new 'UIScene lifecycle' which fixes a deprecation warning
    at startup that this will be required with the next major iOS update. This
    change essentially replaces most application delegate callbacks with
    scene delegate callbacks. This change requires to bump the minimal
    supported iOS version to 15 (released 2021)
  - Replace MTKView with CAMetalLayer and CADisplayLink, the one important
    difference to the macOS backend is that the frame callback isn't called
    when the application is in the background (you can check for the
    events `SAPP_EVENTTYPE_SUSPENDED` and `SAPP_EVENTTYPE_RESUMED` if you need
    to handle this situation). In your build scripts, no longer link with
    MetalKit, instead link with QuartzCore.
  - Note that the changes have only been tested in the simulator, I currently
    don't own any recent physical iOS devices.

  PR: https://github.com/floooh/sokol/pull/1447

### 20-Feb-2026

- sokol_app.h macos+metal: The swapchain code has been rewritten to replace
  MetalKit's MTKView with `CAMetalLayer` and `CADisplayLink`. Dropping `MTKView`
  was planned for a long time because of its 'brittleness': updating macOS
  versions would sometimes come with surprising swapchain behaviour changes, which
  hopefully are easier to manage in the future when 'cutting the middleman' by
  kicking out MTKView. This also means that on macOS you no longer need to link
  with MetalKit.

  The one big downside of the update is that the min-spec for sokol_app.h
  had to be bumped to macOS 14 (Sonoma) - this is when CADisplayLink was introduced.
  This might be be a bit too soon (Sonoma was released in September 2023).
  If this turns out to be a major problem the best solution
  would be to bring back the MTKView code via a compile-time define (instead of
  switching to the older CVDisplayLink alternative which seems to be
  mostly deprecated and generally more hassle to work with than CADisplayLink).

  The upside is that CADisplayLink has the most stable presentation timestamp
  I've seen anywhere yet: Basically, subtracting the `CADisplayLink.timestamp`
  property of two consecutive frames gives a rockstable frame duration without
  *any* timing jitter - finally somebody getting it right ;) This means that for the
  macos+metal backend sokol_app.h doesn't need to use the complicated jitter-filtering
  which needs a second or so to adjust to framerate changes in exchange
  for a jitter-free frame duration.  Instead the frame duration is directly
  taken from `CADisplayLink` without any filtering.

  The other 'interesting' change in the new update is how frames are triggered
  for minified and obscured windows: `CADisplayLink` completely stops when the
  window is minified while `MTKView` continues calling the frame callback.
  To mimick the MTKView behaviour, I added a 'fallback timer' which kicks in
  while the window is in minified or obscured state and which triggers the
  frame callback at a fixed 60Hz frequency, e.g.:

  - window became minified or obscured:
    - stop the CADisplayLink
    - start a 'fallback' 60Hz NSTimer
  - window became deminified or visible:
    - stop the fallback NSTimer
    - start the CADisplayLink

  This whole 'problem complex' of what to do when a window is minified or
  completely obscured will need proper fixing in a followup update. Basically,
  an app should be able to detect when the 'frame workload' can be reduced
  because the window is fully obscured or minified (although there needs to be
  some wiggle room for vastly differing platform behaviour).
  For more details see this planning ticket: https://github.com/floooh/sokol/issues/1446.

  The actual `CAMetalLayer`+`CADisplayLink` change is in this PR:

  https://github.com/floooh/sokol/pull/1444

  PS: the same change hasn't been implemented for iOS yet, e.g. the sokol_app.h
  iOS backend still uses MTKView. This will be fixed in a non-too-distant
  followup update.

### 12-Feb-2026

- sokol_app.h: 'harmonized' mouse wheel scaling with GLFW. This only affects
  Windows and Emscripten. Basically, on Windows and Emscripten mouse wheel
  events were scaled to be 4x 'faster' than intended (e.g. a mouse wheel
  'click' was 4 units instead of 1). On macOS and Linux the scaling was already
  correct.

  PR: https://github.com/floooh/sokol/pull/1442

### 08-Feb-2026

- sokol_app.h ios/mtl: Fix a spurious assert when applying scissor rect after
  rotating the device and which might lead to a drawable-size mismatch. This
  doesn't appear to be 100% watertight but works much better than
  before. The assert might be the result of a behaviour change in MTKView
  between iOS versions (which tbh wouldn't be the first time this happened).
  A 'perfect' solution will need to wait until the next round of iOS/macOS
  window system glue updates which will finally get rid of MTKView and instead
  use `CAMetalLayer` and `CADisplayLink` directly. Until then it's definitely
  recommended to disable display rotation for your application via the Info.plist
  file. Many thanks to @ArMuSebastian for writing the issue and providing
  a simple reproducer.

  Issue: https://github.com/floooh/sokol/issues/1437
  PR: https://github.com/floooh/sokol/pull/1438

### 03-Feb-2026

- sokol_gfx.h vulkan: another round of small fixes and code cleanups in the
  vulkan backend:
  - execution wouldn't properly fail when no suitable Vulkan device could be found
  - minor code cleanup around creating and destroying swapchain image-views
  - on Windows, the `SAPP_EVENTTYPE_RESIZED` event is now fired in the same place
    as on Linux, right after recreating swapchain resources
  - on Windows, the internal framebuffer width/height is now updated only in
    a single place (right after recreating swapchain resources)
  - frame time measurement was actually broken on the Windows+Vulkan combination
    and has been fixed

  PR: https://github.com/floooh/sokol/pull/1433

### 01-Feb-2026

- sokol_gfx.h vulkan: the frame-sync-related validation layer errors on Windows
  have been fixed (at least on the configs I can currently test: RTX5070 and Intel
  Meteor Lake GPU). Unfortunately that doesn't guarantee that all other configs
  are validation-error-clean. There are still a couple of issues on Windows to
  deal with (especially a very high input-to-display lag compared to the
  D3D11/DXGI backend, and moving/resizing the application window is stuttery on
  NVIDIA (this is caused by the render-during-window-move/resize code waiting
  for vsync). ~~The next step will be to port the swapchain code to  `VK_KHR_swpachain_maintenance1`
  (which probably would have been a good idea right from the start).~~ nvm, I didn't
  realize how badly supported `VK_[KHR|EXT]_swapchain_maintenenace1` is actually
  supported when I wrote that heh.

  Also please keep in mind that the Vulkan backend is still deep in
  'highly experimental state'.

  PR: https://github.com/floooh/sokol/pull/1430

### 26-Jan-2026

- sokol_gfx.h: added support for dual-source-blending behind a new
  feature flag `sg_query_features().dual_source_blending`:
  - GL: available since 3.3
  - GLES3/WebGL2: generally not available
  - D3D11/Metal: generally available
  - WebGPU: dynamic availability via `WGPUFeatureName_DualSourceBlending`
  - experimental Vulkan backend: currently required (initialization will
    fail when the `dualSrcBlend` feature is not available)

  Trying to use dual-source blend-factors when `sg_features.dual_source_blending`
  is false will result in a validation layer error in debug mode and 'undefined
  behaviour' in release mode.

  Note that currently there is no sokol-sample which tests/demonstrates
  dual-source-blending. The plan here is to replace the `blend-sapp` and
  `blend-op-sapp` samples with a new sample which has a Dear ImGui UI to control
  all blending features.

  Many thanks to @Tremus for the original PR to kick things off!

  Original PR: https://github.com/floooh/sokol/pull/1423
  Final PR (making the feature dynamic): https://github.com/floooh/sokol/pull/1426

### 24-Jan-2026

- sokol_app.h/sokol_gfx.h vk: object debug labels are now working in the experimental
  Vulkan backend (via `VK_EXT_debug_utils`). Debug labels are only set in debug mode
  (e.g. `SOKOL_DEBUG` is defined). PR: https://github.com/floooh/sokol/pull/1422
- sokol_gfx.h vk: Fix catastrophic performance of uniform updates on the Intel Vulkan
  driver for Windows. This was caused by letting the descriptor-buffer-extension
  function `vkGetDescriptorEXT()` write the descriptor data directly into the descriptor
  buffer which completely destroys performance on the Intel Windows driver (interestingly
  this is fast on the same machine in Linux). The fix is now to write the descriptor data
  into an intermediate sysmem chunk and then do a single memcpy() of the entire descriptor
  set into the descriptor buffer. As a bonus there are now also no more redundant `vkGetDescriptorEXT()`
  calls when multiple uniform blocks are used in a shader. Overall performance in the `drawcallperf-sapp`
  sample is still behind GL and D3D11, but at least it's roughly in the same ballpark now.
  PR: https://github.com/floooh/sokol/pull/1424

### 19-Jan-2026

- sokol_gfx.h gl: merged PR https://github.com/floooh/sokol/pull/1414, this enables
  per-multiple-render-target color write masks on GLES3.2. Many thanks to
  @luigi-rosso for the PR!

- sokol_app.h: Added Windows support for the experimental Vulkan backend
  (still only tested on an Intel Meteor Lake integrated GPU). The other good news
  is that RenderDoc works with the Vulkan backend on Windows (it didn't on
  Linux).

  PR: https://github.com/floooh/sokol/pull/1417

### 18-Jan-2026

Happy New Year!

- sokol_gfx.h gl: merged PR https://github.com/floooh/sokol/pull/1412 which fixes
  a GL error on some drivers when switching between `GL_DEPTH_ATTACHMENT` and
  `GL_DEPTH_STENCIL_ATTACHMENT`. Many thanks to @luigi-rosso for identifying
  the issue and providing a fix!

### 13-Dec-2025

A WebGPU backend code cleanup round:

- sokol_app.h:
    - on macOS, fixed a WebGPU validation layer warning when the app didn't
      set an explicit window size (so that the default size is picked). In that
      case the WebGPU swapchain setup code used a width and height of zero to
      initialize the swapchain (Windows and Linux wasn't affected from this
      chicken-egg problem)
    - moved all struct initializations into a macro to enforce zero-initialization
      without a separate memset call (also outside the WebGPU backend)
- sokol_gfx.h:
    - similar to sokol_app.h, moved all struct initialization into a macro
      (also outside the WebGPU backend)
    - setting the uniform block bind group is now delayed into the draw/dispatch
      functions, this avoids multiple redundant setBindGroup calls when a
      shader uses multiple uniform blocks
    - the special 'empty bindgroup' object has been removed and in places where
      the empty bindgroup was set, the WebGPU SetBindGroup function is now
      called with a nullptr (clearing bindgroups with a nullptr didn't work
      in the past, but works correctly now)
    - unused vertex buffer slots are now explicitly cleared by setting a nullptr
    - a redundant texture arg in the internal function `_sg_wgpu_copy_image_data`
      has been removed
    - a special case for cube maps has been removed in `_sg_wgpu_create_image`
    - remove two redundant SetBindGroup calls at the end of `_sg_wgpu_apply_pipeline()`,
      this was required in the past when the shader didn't have any bindings
      but this seems to have been relaxed
- sokol-shdc: bindslot allocation for WGSL has been updated to work the
  same as for Vulkan-SPIRV output, this makes the WGSL bindings more compact
  but isn't a breaking change
- utility headers: all embeded WGSL shaders have been updated (in some cases
  the shader size was significantly reduced because of a more recent Tint
  version in sokol-shdc)

PR: https://github.com/floooh/sokol/pull/1397
Ticket: https://github.com/floooh/sokol/issues/1367

### 06-Dec-2025

- sokol_gfx.h: a couple of small fixes in the GL backend:
  - https://github.com/floooh/sokol/pull/1396
  - https://github.com/floooh/sokol/commit/c2cc1858a1896e2b4be9db22cc38f720e4f460e6

  Many thanks to @Julianiolo for catching those!

### 05-Dec-2025

- sokol_gfx_imgui.h: a breaking update to harmonize the API with the other sokol
  headers, and make the sokol_gfx_imgui.h header more language-binding-friendly:
  - all 'internal state' structs have been moved from the public API into the
    private implementation block
  - the 'context arg' has been removed from the public API functions
  - `sgimgui_init()` has been renamed to `sgimgui_setup()`
  - `sgimgui_discard()` has been renamed to `sgimgui_shutdown()`
  - optional functions to draw inidividual menu items have been added
    (as alternative to the all-in-one `sgimgui_draw_menu()`)
  - the optional window drawing functions now take a `title` argument

  PR: https://github.com/floooh/sokol/pull/1394

- sokol_imgui.h: added an error-level log message when the internal
  vertex- or index-buffer would overflow
  (see https://github.com/floooh/sokol/issues/1387)

### 04-Dev-2025

- sokol_gfx.h: a minor breaking change for querying runtime statistics: the function
  `sg_frame_stats sg_query_frame_stats(void)` has been replaced with `sg_stats sg_query_stats(void)`
  (and a handful related functions renamed from 'frame_stats' to 'stats').
  The new function `sg_query_stats()` returns additional information not just related to
  the previous frame: it also reports the current 'running counts' for the current frame
  (careful: those depend on *where* in a frame the function is called), and the stats-values
  which are not frame related have been moved into a separate nested struct `.total`.
  The totals are: the number of currently alive and free objects,
  and the total number alloc, free, init and uninit have been called for each
  resource type.

  Related issue: https://github.com/floooh/sokol/issues/1388
  ...and PR: https://github.com/floooh/sokol/pull/1393

### 02-Dec-2025

- sokol_gfx.h gl: unused framebuffer attachment slots are now explicitly cleared
  in `sg_begin_pass()`. See PR https://github.com/floooh/sokol/pull/1390 for details! Many thanks to @etherbound-dev
  for catching and fixing the issue!
- sokol_app.h: some minor breaking changes in the public API (most code won't be affected):
  - the platform/backend specific config items in `sapp_desc` have been moved
    into nested structs to allow a more consistent designated-init coding style
  - a new enum `sapp_pixel_format` has been added and the functions `sapp_color_format()` and
    `sapp_depth_format()` now return `sapp_pixel_format` instead of an `int`. Note
    that the `sapp_pixel_format` values are no longer directly convertible to `sg_pixel_format`
    values, you need some mapping code between the two enum types
  - a new function `sapp_get_environment()` has been added which returns a new struct
    `sapp_environment()`, this conceptually plugs into the sokol-gfx struct `sg_environement`
    but requires mapping code to translate `sapp_environment` into `sg_environment` (an example
    of such mapping code is for instance in sokol_glue.h)
  - likewise, a new function `sapp_get_swapchain()` has been added which returns a new
    struct `sapp_swapchain`, which conceptually plugs into the sokol-gfx struct `sg_swapchain`
  - a ton of platform/backend specific functions have been removed which returned type-erased
    pointers to various 3D backend objects, those pointers have moved into the new
    structs `sapp_environemnt` and `sapp_swapchain`
- sokol_gfx.h: a similar minor breaking change in `sg_desc` as was implemented in `sapp_desc`:
  the individual backend-specific config items have been moved into nested structs
  to allow a more consistent designated-init style
- An *experimental Vulkan backend* has been added to sokol_app.h and sokol_gfx.h,
  [please read this blog post for an overview](https://floooh.github.io/2025/12/01/sokol-vulkan-backend-1.html).
  Currently the backend only supports Linux and has only been tested on an Intel
  Meteor Lake embedded GPU. If you want to test this with the sokol-samples:
  - make sure the following packages are installed (this is for Ubuntu + apt):
    - libvulkan-dev
    - vulkan-tools
    - vulkan-validationlayers
  - mkdir workspace && cd workspace
  - clone https://github.com/floooh/sokol-samples
  - from within sokol-samples:
    - ./fips set config sapp-vk-linux-ninja-debug
    - ./fips build
    - ./fips run cube-sapp-ui

### 13-Nov-2025

- sokol_audio.h gained a new backend for the Nintendo 3DS.
  See PR https://github.com/floooh/sokol/pull/1372 for details.
  Many thanks again to @CrackedPixel!

### 27-Oct-2025

- The repository for the D bindings has moved from https://github.com/kassane/sokol-d
  to https://github.com/floooh/sokol-d, see https://github.com/floooh/sokol-d/discussions/36#discussioncomment-14790873
  for details, this also means that the level of support for the D bindings
  will need to be reduced unfortunately (especially when it comes to Dub packaging),
  the automatic bindings generation will continue to work though.

### 24-Oct-2025

- sokol_gfx.h: add a missing validation layer check in sg_begin_pass():
  when providing a resolve attachment, the associated color attachment must
  have a sample_count > 1.

  PR: https://github.com/floooh/sokol/pull/1366

- sokol_app.h ios: the iOS backend now suports some tvOS features
  via PR https://github.com/floooh/sokol/pull/1346, many thanks
  to @tomasandrle!

### 23-Oct-2025

- sokol_gfx.h webgpu: the viewport rectangle is no longer clipped against
  the visible area. This was a design wart in an older version of the
  WebGPU spec which has been relaxed by now.

  PR: https://github.com/floooh/sokol/pull/1362

- sokol_gfx.h gl: fix a somewhat esoteric regression in the GL backend
  feature detection code when an external GL loader is used which provides
  a GL version older than 4.6. This regression was introduced in PR
  https://github.com/floooh/sokol/pull/1347.

  Fix PR: https://github.com/floooh/sokol/pull/1363

### 21-Oct-2025

- sokol_spine.h: merged PR https://github.com/floooh/sokol/pull/1361 which
  fixes multiply-blend-mode and a validation layer issue when switching
  between blend modes. Many thanks to @bryanjeal!

### 20-Oct-2025

- sokol_args.h: key-args-strings are no longer escaped (the documentation actually
  stated this, but the implementation behaved differently)

  PR: https://github.com/floooh/sokol/pull/1355
  Ticket: https://github.com/floooh/sokol/issues/1353

  Many thanks to @cloudwu for identifying and fixing the issue!

- sokol_audio.h: added a new backend for the PS Vita via PR https://github.com/floooh/sokol/pull/1358
  Please note that I cannot maintain the backend or help with any issues, and
  normally I wouldn't merge a PR under such circumstances, but since it is very
  little and straightforward code an exception is justified I guess :)

  Many thanks to @CrackedPixel for the PR!

### 10-Oct-2025

sokol_gfx.h gl: fix breakage in the GL backend when `SOKOL_EXTERNAL_GL_LOADER`
is defined.

Issue: https://github.com/floooh/sokol/issues/1345

PR: https://github.com/floooh/sokol/pull/1347

### 06-Oct-2025

sokol_app.h macos: minor code cleanup to unify the per-frame
code for Metal, GL and WebGPU into one function.

### 05-Oct-2025

sokol_imgui.h: fix a bug where an assert would be triggered in `simgui_shutdown()`
when no Dear ImGui UI was ever rendered.

Details: https://github.com/floooh/sokol/issues/1341

### 04-Oct-2025

sokol_gfx.h: a new function `sg_draw_ex()` has been added with additional parameters
`base_vertex` and `base_instance`. This allows to render from different vertex
buffer sections without re-binding the vertex buffers with different offsets.

I know, I know... the name `sg_draw_ex()` isn't exactly creative, but at some point in
the future I expect that `sg_draw_ex()` will become the regular `sg_draw()`
function.

Note that support for rendering with `base_vertex` and/or `base_instance` is
not portable (but only the GL backend has restrictions). To check for feature
availabality at runtime, two new `sg_features` flags have been added:

- `sg_features.draw_base_vertex`: rendering with `base_vertex != 0` is supported
- `sg_features.draw_base_instance`: rendering with `base_instance > 0` is supported

On GLES3 platforms the feature availability is as follows:

- on WebGL2 both `base_vertex` and `base_instance` must be zero
- on all GLES3 versions, `base_instance` must be zero
- `base_vertex` is only supported in GLES3.2 (technically, the required functions
  seem to be part of the GLES3.1 standard, but at least on Linux the functions
  are only declared in the GLES3.2 headers)

On desktop GL the feature availability is as follows:

- `base_vertex` is generally supported (technically since GL 3.2, but that's below
  the minimum version supported by the sokol_gfx.h GL backend)
- `base_instance` is only supported since GL 4.2 (this basically means that
  it can't be used on macOS, but anywhere else)

A new sample [drawex-sapp](https://floooh.github.io/sokol-webgpu/drawex-sapp-ui.html)
has been added (note that this requires a WebGPU capable browser).

Related PR: https://github.com/floooh/sokol/pull/1339

Unrelated bugfix: in the internal function `_sg_pipeline_common_init()`
a loop over the pipeline's vertex attribute declarations was using
`SG_MAX_VERTEXBUFFER_BINDSLOTS` as loop limit instead of `SG_MAX_VERTEX_ATTRIBUTES`.
This means that the max number of vertex attributes was effectively limited to
8 instead of 16. This bug slipped in via commit https://github.com/floooh/sokol/commit/73385924cfe98d482462f7064a6621e166441a0a
on 26-Oct-2024.

### 29-Sep-2025

The 'flexible resource binding limits' update: sokol_gfx.h now allows more render pass
attachments and resource bindings per shader-stage if supported by the backend.

Existing code should continue to work without changes unless you are using more
than 12 samplers in a single draw call (read on for the reason).

If you plan to make use of the higher binding limits you'll also need to
update sokol-shdc.

In sokol_gfx.h the following new items have been added to the `sg_limits` struct (accessible
via `sg_query_limits()`):

- `max_color_attachments`
- `max_texture_bindings_per_stage`
- `max_storage_buffer_bindings_per_stage`
- `max_storage_image_bindings_per_stage`

Those dynamic values are still clamped to hardwired max values, but those have been
increased too:

- `SG_MAX_COLOR_ATTACHMENTS`: increased from 4 to 8
- `SG_MAX_VIEW_BINDSLOTS`: increased from 28 to 32

In turn the maximum amount of samplers that can be bound simultaneously has been
reduced from 16 to 12 (that way the `sg_bindings` struct can stay at a nice round
size of 256 bytes).

The former conservative hardwired limits are now called 'portable limits'
and the following constants have been introduced:

- `SG_MAX_PORTABLE_COLOR_ATTACHMENTS`: 4
- `SG_MAX_PORTABLE_TEXTURE_BINDINGS_PER_STAGE`: 16
- `SG_MAX_PORTABLE_STORAGEBUFFER_BINDINGS_PER_STAGE`: 8
- `SG_MAX_PORTABLE_STORAGEIMAGE_BINDINGS_PER_STAGE`: 4

You can test your code against those portable limits via the new
`sg_desc.enforce_portable_limits` desc item:

```c
sg_setup(&(sg_desc){
    .enforce_portable_limits = true,
    // ...
})
```

Trying to create a shader object which requires more bindings than supported
is no longer a fatal validation layer error, but instead fails to create
the shader object (e.g. the returned object will be in `SG_RESOURCESTATE_FAILED` state).

Likewise, starting a render pass with more color attachments than supported will
result in an error-level log message and all rendering in the pass will be skipped.

Please be aware of the following backend-specific caveats:

- On D3D11 Feature Level 0, the number of unordered-access-view bindslots is limited to
  8 (this has been bumped to 64 in feature level 1). Since sokol-gfx uses UAVs for
  different resource types (specifically writable storage buffers and storage images,
  but *not* readonly storage buffer - those are shader-resource-views) this 11.0 limit
  isn't reflected in `sg_limits.max_storage_buffer_bindings_per_stage` (this would
  have required to add two separate limits for writable and readonly storage buffers,
  which I had actually implemented at first but then removed because D3D11.0
  compatibility is not really relevant any longer). You can still check the new
  `sg_limits.d3d11_max_unordered_access_views` 'raw limit' if you need to handle
  a D3D11.0 fallback path. Also: if you create the D3D11 device yourself, be aware
  that higher feature levels are opt-in, e.g. you explicitly need to request
  a feature level 1 device (the `sg_setup()` function now logs a warning if
  sokol-gfx is initialized with a feature level 0 device).
- On Metal, storage buffers, uniform buffers and vertex buffers
  all share the same bindspace of at most 31 'buffer slots' per shader stage.
  This means that the number of storage buffers is limited to `31 - 8 - 8 = 15`.
- For similar reasons, the resource limits in the WebGPU backend in Chrome
  are very restricited (16 texture bindings, 10 storage buffer bindings and
  8 storage image bindings per shader stage - for comparison, in Safari those
  limits are all 32 - which is also strange though, because the maximum number
  of buffers in a shader stage is limited to 31 in Metal (according to: https://developer.apple.com/metal/Metal-Feature-Set-Tables.pdf)
- Be aware that there may be a separate limit of total number of bindings for a
  resource type across all shader stages, e.g. don't automatically assume that the
  total limit for a vertex/fragment-shader pair is 2x the per-stage limit! The
  only areas where this is relevant should be storage-buffer and storage-image
  bindings in the GL backend though.

Please note that there are currently no sokol samples which actually make use of
the expanded binding limits, so there may be implementation bugs. Please
don't hesitate to write tickets if you run into problems (also with existing code).

PR link: https://github.com/floooh/sokol/pull/1330

### 28-Sep-2025

- sokol_app.h d3d11/dxgi: Fixed a frame timing bug which could cause a wrong frame time to be reported
  on 120Hz displays (and essentially cause the app to appear running at half speed). This was caused by overly
  cautious code around the DXGI GetFrameStatistics() function which was intended to catch timing
  discontinuities, but which could get into a mode where such a discontinuity was triggered in each frame.

  Ticket: https://github.com/floooh/sokol/issues/1337

  PR: https://github.com/floooh/sokol/pull/1338

### 23-Sep-2025

- sokol_gfx.h: the `sg_query_frame_stats()` function now returns resource pool
  information for all resource types (buffers, images, samplers, views, shaders
  and pipelines):
    - total number of objects alive
    - total number of objects in free-queue
    - number of allocate, deallocate, init and uninit calls in the current frame

  See PR https://github.com/floooh/sokol/pull/1334 and issue https://github.com/floooh/sokol/issues/1332
  for details!

### 22-Sep-2025

- sokol_gfx.h d3d11: fix a bug in the d3d11 backend which existed since the 'resource-view-update':
  when a compute pass used ping-ponging by alternating two textures as shader-resource-view binding
  and unordered-access-view-binding, the D3D11 validation layer would complain that the same resource
  is still set as input- or output-resource. This has now been fixed rather crudely by first clearing the
  shader resource bindings before setting the unordered-access-bindings when calling sg_apply_bindings()
  in a compute pass. IMHO this D3D11 validation layer warning is a false positive though, because at the
  time of the next draw call, the chicken-egg-situation has been resolved (since at that point, both the
  UAV and SRV bindings have been set correctly).

  PR: https://github.com/floooh/sokol/pull/1333

### 15-Sep-2025

- sokol_gfx.h: a minor breaking change which removes a special case for
  defining cubemap content to `sg_make_image()` and `sg_update_image()`.

  Instead of providing individual pointer/size pairs to cubemap face pixel
  data, the cubemap faces are now treated the same as the slices of array- or
  3D-textures.

  The `sg_image_data` struct has been changed from this:

    ```c
    typedef struct sg_image_data {
        sg_range subimage[SG_CUBEFACE_NUM][SG_MAX_MIPMAPS];
    } sg_image_data;
    ```

  ...to this (e.g. a simple array of mip-levels):

    ```c
    typedef struct sg_image_data {
        sg_range mip_levels[SG_MAX_MIPMAPS];
    } sg_image_data;
    ```

  E.g. change your `sg_make_image()` and `sg_update_image()` calls from this:

    ```c
    const sg_image img = sg_make_image(&(sg_image_desc){
        // ...
        .data.subimage[0][0] = SG_RANGE(pixels),
    });
    sg_update_image(img, &(sg_image_data){
        .subimage[0][0] = SG_RANGE(pixels);
    });
    ```

  ...to this:

    ```c
    const sg_image img = sg_make_image(&(sg_image_desc){
        // ...
        .data.mip_levels[0] = SG_RANGE(pixels),
    });
    sg_update_image(img, &(sg_image_data){
        .mip_levels[0] = SG_RANGE(pixels);
    });
    ```

  ...also see the updated inline documentation for the struct `sg_image_data`.

  Additional changes:

  - The enum `sg_cube_face` has been removed.
  - For cubemap images, the default value for `sg_image_desc.num_slices` is now 6
    (previously 1).
  - Validation layer checks have been added for `sg_image_desc.num_slices` depending
    on the image type:
    - `SG_IMAGETYPE_2D`: num_slices must be exactly 1
    - `SG_IMAGETYPE_CUBE`: num_slices must be exactly 6
    - `SG_IMAGETYPE_3D`: (num_slices > 0) && (num_slices sg_limits.max_image_size_3d)
    - `SG_IMAGETYPE_ARRAY`: (num_slices > 0) && (num_slices sg_limits.max_image_array_layers)
  - An inconsistency has been fixed in the D3D11 backend which limited the number
    of texture array layers to 128, this has now been bumped to `sg_limits.max_image_array_layers`
    which in the D3D11 is initialized to 2048)
  - The public API constant `SG_MAX_TEXTUREARRAY_LAYERS` has been removed.

  The sokol PR: https://github.com/floooh/sokol/pull/1328

  And the PR which updates the samples: https://github.com/floooh/sokol-samples/pull/183

### 08-Sep-2025

- sokol_app.h: added WebGPU support to the native desktop backends (Linux,
  macOS, Windows), e.g. on those platforms you can now compile sokol_app.h with
  `SOKOL_WGPU` and it will setup and manage a WebGPU device, swapchain surface,
  depth-stencil-buffer and optional MSAA surface for you. You'll need to provide a
  `<webgpu/webgpu.h>` C header and link with a native WebGPU implementation (which
  is currently only tested with Google's Dawn library). The WebGPU setup is
  currently fairly hardwired, most notably that the device limits and features are
  hardwired for what's required by sokol_gfx.h, but of course it's still possible
  to use sokol_app.h without sokol_gfx.h and instead render directly via WebGPU
  code. All in all you should currently still see the native WebGPU backend in
  sokol_app.h as experimental, in some situations it's not as robust as the native
  3D API backends (such as window resizing). For me it's currently mainly useful
  for easier debugging (unlike in the browser it's possible to debug-step into the
  WebGPU implementation) and for benchmarking the sokol_gfx.h WebGPU backend
  against the system-native 3D API backends. A nice side effect of this work is also
  that the 3D API specific code has been better separated from the window system
  specific code, and it's also a nice preparation for eventually dropping MTKView
  from the sokol_app.h Metal backend.

  More details in the PR: https://github.com/floooh/sokol/pull/1326

  Also see this PR for what has changed in the sokol-samples: https://github.com/floooh/sokol-samples/pull/182

### 01-Sep-2025

- sokol_app.h: it's now possible to define custom mouse cursors via two new functions:
    - `void sapp_bind_mouse_cursor_image(sapp_mouse_cursor cursor, const sapp_image_desc* desc)`
    - `void sapp_unbind_mouse_cursor_image(sapp_mouse_cursor cursor)`

  For example code see the new sample [cursor-sapp](https://floooh.github.io/sokol-html5/cursor-sapp.html).

  Many thanks to @Seb-degraff for the PR (https://github.com/floooh/sokol/pull/1309) and sample, but also
  see the merge-branch PR for additional implementation details (https://github.com/floooh/sokol/pull/1321).

- sokol_app.h macos: ...and a followup fix issue on macOS where a custom cursor image isn't properly
  restored when moving the mouse outside a window and then back in. Again, many thanks to @Seb-degraff
  for identifying the issue and providing a fix via PR https://github.com/floooh/sokol/pull/1323!

- ...and another sokol_app.h update: `sapp_toggle_fullscreen()` now works on the web
  (with the usual web platform caveats: the function needs to be called within
  or 'near' an input event, and the user may leave fullscreen mode at any time,
  and Safari on iOS doesn't support fullscreen mode at all).

  Many thanks again to @Seb-degraff for kicking this off! Original PR:
  https://github.com/floooh/sokol/pull/1322, merge branch PR with additional
  fixes: https://github.com/floooh/sokol/pull/1324

### 29-Aug-2025

- sokol_imgui.h: Fixed a high-dpi font blurriness regression in sokol_imgui.h which
  was introduced with the new texture handling in Dear ImGui 1.92.0. The
  fix causes the Dear ImGui font atlas to be rendered at the native display
  resolution so that no upscaling happens for text (which was the reason for
  the blurriness).

  Issue: https://github.com/floooh/sokol/issues/1297
  Fix: https://github.com/floooh/sokol/pull/1320

### 28-Aug-2025

- sokol_app.h linux: fixed an issue that prevented to lock the mouse early in the
  sokol-app `init()` callback.
  PR: https://github.com/floooh/sokol/pull/1319 and issue: https://github.com/floooh/sokol/issues/1318.
  Many thanks to @Joan-rv for identifying the issue and implementing the fix!

### 23-Aug-2025

The sokol_gfx.h '**resource view update**'. This is a breaking update which
changes the resource-binding- and pass-attachments-model from directly
binding image- and  buffer-objects to binding resource view objects instead.

In a nutshell:

- a new object type `sg_view` with associated functions has been added: view
  objects 'specialize' an image or buffer resource for the different ways a shader
  accesses image or buffer data (texture sampling vs storage-load/store vs
  rendering into color- or depth-stencil-buffers)
- in turn, the object type `sg_attachments` and associated functions has ben removed
- `sg_bindings` now takes a single array of `sg_view` objects to define
  texture-, storage-buffer- and storage-image bindings for the next drawcall
- storage-image-bindings are no longer pass-attachments but 'regular' bindings
  (like texture- and storage-buffer-bindings)
- pre-baked pass attachment combinations are no longer a thing, instead
  `sg_pass.attachments` is now a transient nested struct like `sg_bindings`
  which defines the pass attachments as arrays of `sg_view` objects
- storage-buffer-bindings can now have an offset (with the restriction that
  offsets can't be dynamic, but are baked into a view object, and the offset
  must have a 256-byte alignment)

When using `sokol-shdc`, note that you need to update sokol-shdc and recompile
your shaders. You may get new 'bindslot collision errors' which you need to
resolve by updating the `layout(binding=N)` attributes for textures, storage-buffers
and storage-images.

For many more details and code examples see the [accompanying blog post](https://floooh.github.io/2025/08/17/sokol-gfx-view-update.html).

Also check out the updated inline-documentation sections that deal with offscreen-
rendering and resource-binding in the sokol_gfx.h header, and finally
check out the updated examples (each example has a link to the C and GLSL source code):

- WebGL2: https://floooh.github.io/sokol-html5/
- WebGPU (required for storage buffer and compute samples): https://floooh.github.io/sokol-webgpu/

The main PR (with links to all related tickets and PRs): https://github.com/floooh/sokol/pull/1287

### 15-Aug-2025

The sokol_gfx.h WebGPU backend has been fixed for the latest breaking changes in
webgpu.h (`WGPUShaderModuleWGSLDescriptor` has been renamed to `WGPUShaderSourceWGSL`).

### 03-Aug-2025

sokol_app.h: character input on Windows now transparently supports surrogate pairs,
for details see PR https://github.com/floooh/sokol/pull/1304. Many thanks to @cloudwu
for the PR!

### 29-Jun-2025

The Dear ImGui backend in sokol_imgui.h has been updated for Dear ImGui 1.92.0.

This may be a breaking change if:

- you are attaching your own fonts to Dear ImGui
- you use the C bindings and render images in the UI
- you were calling the sokol_imgui.h functions `simgui_create_fonts_texture()`
  and `simgui_destroy_fonts_texture()` (those are no longer necessary and have
  been removed)

If you had been attaching your own fonts to Dear ImGui, remove any code which
explicitly creates a sokol-gfx font texture image object. Specifically:

- do not call the Dear ImGui `GetTexDataAsRGBA32()` method
- do not call `sg_make_image()` with the receiced data
- do not set `Fonts->TexID` on the Dear ImGui IO object

If you are using Dear ImGui C bindings, you'll need to fix the places where
the `igImage()` function is called. This now takes an `ImTextureRef` struct
instead of an `ImTextureID` (in C++ this is not a problem since the ImTextureRef
is automatically constructed on the fly from the ImTextureID, but in C you'll
need to do this by hand, e.g. change):

```c
igImage(my_tex_id, ...);
```
...to:
```c
igImage((ImTextureRef){ ._TexID=my_tex_id}, ...);
```
Dear Bindings is currently missing a helper function for this conversion, also
see: https://github.com/dearimgui/dear_bindings/issues/99

...and a drive-by update in `sokol_gfx_imgui.h`: when used from C, the function
prefix of the C bindings can now be configured via the macro `SOKOL_GFX_IMGUI_CPREFIX`.
The default prefix is `ig` which makes it compatible with the bindings from
https://github.com/floooh/dcimgui (which are the recommended C bindings for use
with the sokol headers).

Related PRs:

- the actual changes: https://github.com/floooh/sokol/pull/1294
- fixes in the v6502r project (custom fonts): https://github.com/floooh/v6502r/pull/33
- various fixes in the sokol-samples: https://github.com/floooh/sokol-samples/pull/173

### 28-Jun-2025

sokol_gfx.h d3d11: `#include` statements are now supported when directly passing HLSL
shader source code into `sg_make_shader()`. See PR https://github.com/floooh/sokol/pull/1293
for details. Many thanks to @rdunnington for the PR!

### 15-Jun-2025

The sokol_app.h and sokol_gfx.h WebGPU backends have been updated for the new
`emdawnwebgpu` Emscripten Port. The directly integrated WebGPU support in the
Emscripten SDK has been outdated for quite a while now and the Emscripten SDK
now prints a deprecation warning for the old WebGPU shim.

**NOTE:** this change requires to change your Emscripten build process:

- remove the linker option `-s USE_WEBGPU=1`
- instead add `--use-port=emdawnwebgpu` both to compile and link steps

You'll also need to be on the most recent Emscripten SDK (>= 4.0.10).

The WebGPU specific code in sokol_app.h has been moved out of the Emscripten
`#ifdef/#endif` blocks to prepare for using the WebGPU backend in native
scenarios outside web browsers (which requires much more work in the various
sokol_app.h platform backends though).

I'm not entirely happy with how the new `emdawnwebgpu` JS shim turned out since it
adds its own event loop for async operations, and quite a bit of bloat (10..20
KBytes uncompressed) over the older and simpler WebGPU shim, but currently
that's the price to pay for source code compatibility with the native WebGPU
implementation in Google's Dawn library. The latest `webgpu/webgpu.h` API
also made some questionable design choices which don't quite fit the C language
(`WGPUStringView` and `WGPUFuture`), these may be useful when using the C API
from other languages but are overkill both for usage from C and WASM.

At a later point I might implement my own WebGPU JS shim as alternative to
`emdawnwebgpu` which would do some things more efficiently and with less code,
but at the cost of `<webgpu/webgpu.h>` compatibility, but currently that's not a
high priority.

PR: https://github.com/floooh/sokol/pull/1283

Also note this bug report which currently prevents using the Emscripten Closure
pass (this isn't a new thing though, the old WebGPU JS shim also didn't work
with Closure):

https://issues.chromium.org/issues/424836759

### 08-Jun-2025

A code cleanup in sokol_gfx.h for internal object references. No change in behaviour
should be observable from the outside for valid code, however some
validation layer checks have been tightened.

Why: sokol_gfx.h needs to manage some inter-object relationships in the implementation,
for instance:

- pipeline objects store a reference to a shader object
- attachment objects store references to image objects
- the currently active pipeline object needs to be tracked inside begin/end pass
- various internal caches to reduce pressure on the underlying 3D APIs

So far such internal references were not standardized, instead either only
the 32-bit handle was stored (requiring a lookup to convert the handle
into a pointer), or a combination of a direct pointer and a handle (which
allows a quick 'liveness check' in the validation layer, and a direct pointer
access instead of looking up the pointer from a handle).

This implementation allowed a 'loophole' though: if a resource object went
through an uninit/init cycle (which keeps the handle intact but replaces
the backend API objects), such internal references would not be invalidated.

This loophole has now been closed:

- all resource objects now track an internal 32-bit 'uninit count' which is bumped
  on uninit (and cleared on destroy)
- internal references now store both the public handle (which detects destroy/make
  cycles) and the uninit-count (which detectes uninit/init cycles)
- ...and all this stuff has now been centralized in private structs and a handful
  helper functions

Additionally:

- code has been moved around to reduce forward references, unfortunately the
  result is that the PR diff looks bigger and messier than the change actually is
- validation layer behaviour concerning internal references has been cleaned
  up and unified

This update is also a preparation for the upcoming 'resource view update', since
those new resource view objects require watertight tracking of their 'root object'.

Planning ticket: https://github.com/floooh/sokol/issues/1260
PR: https://github.com/floooh/sokol/pull/1275

Please don't hesitate to write tickets if your existing code triggers new
validation layer errors or otherwise behaves differently - I did test the changes
extensively, but at the same time I might have missed some esoteric but valid
usage scenarios.

### 26-May-2025

Two changes in sokol_app.h's X11 backend:

- sokol_app.h will now generally let the window manager pick the window
  position, with a hint to center the window (via `XSizeHints.win_gravity`).
  This will hopefully fix various known window positioning problems in multi-monitor
  configurations.
- The window size is now multiplied by the `dpi_scale` factor (which is computed
  as the queried display dpi divided by 96.0). This fixes the problem of tiny
  windows on high-dpi monitors. Please be aware though that GLX does not allow to
  define a framebuffer resolution that's different from the window client area
  size, so the swapchain framebuffer size will also be affected by the dpi-scale
  factor (I'm starting to consider getting rid of the `sapp_desc.high_dpi` flag
  and the associated special behaviour since it was designed for a time when
  high-dpi monitors were still kind of an exception - it might be better to
  replace this with a `sapp_desc.swapchain_scale` hint which would be ignored on
  backends which don't allow to define an explicit swapchain framebuffer size).

PR: https://github.com/floooh/sokol/pull/1271

### 25-May-2025

The texture creation code in the sokol-gfx GL backend has been cleaned up
to generally use glTexStorage + glTexSubImage (except on macOS where the
the glTexImage functions are still used). The new code cleanly separates
the two ways to create GL textures, while the old code was a bit of a messy
mix of both. This is purely a code cleanup update, no behaviour changes
should be observable.

Ticket: https://github.com/floooh/sokol/issues/1263
PR: https://github.com/floooh/sokol/pull/1270

### 24-May-2025

The sokol-gfx 'compute milestone 2' update, this fills some feature-gaps
of the previous compute shader update:

- Compute shaders can now write image data (as read/write or write-only access),
  with the image objects provided as 'compute pass attachments'.
- Buffers are now 'multi-purpose', e.g. the same buffer can be bound
  as vertex-, index- or storage-buffer (this allows things like stashing
  vertex- and index-data into the same buffer, or populating a buffer
  with a compute shader and then binding it as vertex- and/or index-buffer)
  Note though that WebGL2 explicitly disallows using the same buffer
  for index- and vertex-data.

This is a slightly breaking update (you'll need to touch the `sg_make_buffer()`
and some `sg_make_image()` calls.

Also update to the latest [sokol-shdc](https://github.com/floooh/sokol-tools)
version which allows storage image access in compute shaders and exports
additional reflection information in `sg_shader_desc`.

New samples (only available for WebGPU):

- [combined vertex/index buffers](https://floooh.github.io/sokol-webgpu/vertexindexbuffer-sapp.html)
- [simple compute shader image access](https://floooh.github.io/sokol-webgpu/write-storageimage-sapp.html)
- [image blur sample ported from WebGPU](https://floooh.github.io/sokol-webgpu/imageblur-sapp.html)

See this blog post for many more details and porting instructions:

https://floooh.github.io/2025/05/19/sokol-gfx-compute-ms2.html

The related PR: https://github.com/floooh/sokol/pull/1245

The `compute-ms2` update will be followed by a `resource view` update
which will make resource binding slightly more flexible (e.g. allow to
bind storage buffers with offsets), and also change storage image bindings
from compute pass attachments to regular bindings via `sg_apply_bindings()`.

Related changes:

- sokol_app.h: the D3D11/DXGI backend now creates a feature level D3D11.1 device
  (with fallback to feature level D3D11.0).

Known issues:

- The new imageblur-sapp sample currently doesn't work on Android with GLES3.1
  (it works on Linux with a GLES3.1 context though). Since debugging on Android
  is such a royal PITA (even when it works, which currently it doesn't on my
  Pixel4a) I haven't investigated yet.

### 22-May-2025

sokol_imgui.h: another minor cimgui vs Dear Bindings compatibility fix which
transparently handles `igGetIO()` (Dear Bindings with `ig` prefix) vs
`igGetIO_Nil()` (cimgui). Not sure how much longer it makes sense to support
both C binding flavours. In general it is recommended to use sokol_imgui.h with
the C bindings which are generated via https://github.com/floooh/dcimgui (or of
course just use the Dear ImGui C++ API - sokol_imgui.h supports both).

### 21-May-2025

sokol_app.h macos: Merged PR https://github.com/floooh/sokol/pull/1265 which fixes
the problem that starting an app in fullscreen mode via `sapp_desc.fullscreen`
didn't work when the app isn't compiled as a macOS app bundle (see the PR
for details).

Many thanks to @danielchasehooper for identifying the root cause of the issue
and providing the PR!

### 07-May-2025

A memory alignment fix for raw mouse input on Windows via `GetRawInputData()`.
Raw mouse input is used for 'mouse-lock mode', not for regular mouse input.
`GetRawInputData()` requires the output buffer to be 8-byte aligned, but
sokol_app.h didn't guarantee this (and in reality it doesn't really seem to
matter, the problem only showed up when running under ASAN - props to Zig). The
new solution works the same as GLFW: first a dummy `GetRawInputData()` is
performed to query the required buffer size, then a buffer is allocated on
demand (which typically only happens once), then the actual `GetRawInputData()`
call is performed. This depends on `malloc()` returning memory that's at least
8-byte aligned (malloc on 64-bit Windows guarantees 16-byte alignment).

Many thanks to @roig for noticing the issue and providing an initial fix
via PR https://github.com/floooh/sokol/pull/1262 (which I merged but then replaced
with the above heap-allocation solution - this is safe for any data size returned
by `GetRawInputData()` - I'm not actually sure though if anything greater than
`sizeof(RAWINPUTDATA)` is ever returned.

### 05-Apr-2025

- Compute shaders are now supported on platforms that support GLES3.1
(e.g. Android and desktop Linux, but not WebGL2 or iOS):

    - sokol_app.h:
        - `sapp_desc.gl_major/minor_version` is now taken into account for GLES context
          creation on platforms that support more recent GLES3 contexts than GLES3.0
          (Android and desktop Linux)
        - the functions `sapp_gl_get_major_version()` and `sapp_gl_get_minor_version()`
          now return the requested GL context version also in 'GLES3 mode'
        - a new function `sapp_gl_is_gles()` has been added which returns true in 'GLES3 mode'
        - on Android and desktop-Linux in GLES3 mode, a GLES3.1 context will now be
          created by default
    - sokol_gfx.h:
        - the SOKOL_GLES3 code path now dynamically queries the GLES3 context version
          to check for storage-buffer and compute-shader support (e.g. >= GLES3.1)

    Note that to get compute shader support on GLES3.1 capable platforms you'll also
    need to pass in matching GLSL shaders, e.g. with sokol-shdc, use the `glsl310es`
    output shader language instead of `glsl300es`.

    For details see PR https://github.com/floooh/sokol/pull/1241

- sokol_audio.h Android: the OpenSLES backend has been removed (the Android NDK has
started to throw deprecation errors when switching to a more recent target platform version,
so not much point in supporting SLES anymore).

    PR: https://github.com/floooh/sokol/pull/1243

### 04-Apr-2025

- sokol_imgui.h: a small compatibility hack for the 'traditional' [cimgui.h](https://github.com/cimgui/cimgui).
  It's a bit unfortunate that the cimgui.h bindings are starting to diverge from
  the Dear Bindings C API for basic functionality, but as long as it's only a handful
  differences it's ok to handle both in sokol_imgui.h. If the difference become
  bigger it might become too much hassle to support both C bindings flavours though.

  This is not an issue when using the Dear ImGui C++ API of course.

  Note that it is recommended to use the code-generated C bindings from here:

  https://github.com/floooh/dcimgui

  Many thanks to @n67094 for the initial PR: https://github.com/floooh/sokol/pull/1240


### 31-Mar-2025

- sokol_app.h linux: fix a drag-n-drop related memory leak
  (see PR https://github.com/floooh/sokol/pull/1238).
  Many thanks to @bullno1 for catching and fixing that issue!
- sokol_app.h linux: two new functions to obtain the X11 window and
  display handles: `sapp_x11_get_window()` and `sapp_x11_get_display()`.
  Again, many thanks to @bullno1 for the PR (https://github.com/floooh/sokol/pull/1237)!

### 29-Mar-2025

- sokol_gfx.h: A new validation check now protects from calling `sg_apply_bindings`
  with an empty `sg_bindings` struct. This prevents a misleading validation error
  further down the line (see https://github.com/floooh/sokol/issues/1235).
  It is debatable whether calling `sg_apply_bindings()` without any bindings
  should be valid for draw calls that do not require bindings, but at least
  for now I decided to turn this case into a validation layer error since it's
  almost certainly an oversight.

  PR: https://github.com/floooh/sokol/pull/1236

### 28-Mar-2025

- sokol_spine.h has been updated for the Spine C runtime version 4.2
- all headers: fixed warning when building with Clang on Windows
  (mostly -Wsign-conversion issues in the Windows-specific code paths)

### 26-Mar-2025

- sokol_app.h win32: Mouse lock behaviour is now more robust in edge cases
  (like stealing the window focus by opening the Windows task manager):
  Calling sapp_lock_mouse() will now only set a flag with the new
  intended mouse lock state instead of changing the mouse-lock state immediately.
  Then once per frame the sokol_app.h win32 run-loop will check if the intended
  state differs from the current state and will change the mouse lock state
  accordingly.

  Also note the updated `MOUSE LOCK` documentation section in sokol_app.h.

  Related issue: https://github.com/floooh/sokol/issues/1221
  Implemented in PR: https://github.com/floooh/sokol/pull/1230

### 20-Mar-2025

- sokol_app.h macOS: A small fix for Ctrl-Tab key down. So far this wasn't forwarded
  as an SAPP_EVENTTYPE_KEY_DOWN, presumably because Ctrl-Tab is the macOS
  system hotkey for switching between application windows. The workaround
  hooks into the Cocoa `performKeyEquivalent` callback to catch
  Ctrl-Tab key-down events and forward them to sokol-app. Note that there are some
  other special key combinations which cannot be intercepted the same way
  (for instance Ctrl-F1 - which probably is a good thing because it enables
  some critical accessibility features).

  Related issue: https://github.com/floooh/sokol/issues/1227
  ...and PR: https://github.com/floooh/sokol/pull/1228

### 17-Mar-2025

- sokol_fetch.h web: replace XMLHttpRequest with the more modern fetch API,
  and fix some inconsistencies when checking the HTTP status code: all status
  codes in the 200 range via `response.ok` now count as success.

  PR: https://github.com/floooh/sokol/pull/1226

### 15-Mar-2025

Some general cleanup around vertex formats in sokol_gfx.h which fixes a couple
of issues that were left-overs from the GLES2/WebGL1 removal:

'Missing' integer vertex formats have been added:

- `SG_VERTEXFORMAT_INT / INT2 / INT3 / INT4`
- `SG_VERTEXFORMAT_UINT / UINT2 / UINT3 / UINT4`
- `SG_VERTEXFORMAT_USHORT2 / USHORT4`

This completes the list of vertex formats to the same state as supported
by WebGPU with the exception of formats where the size isn't a multiple of 4
(this simplifies the vertex component alignment rules by generally requiring
a 4-byte alignment).

The mapping of packed non-normalized vertex formats (e.g. UBYTE4) to shader
input vertex attribute types is now consistent across all platforms and
matches WebGPU's strict vertex attribute type mapping rules:

- non-normalized unsigned integer vertex formats (UBYTE*, USHORT*, UINT*) must
  be used as unsigned-integer types on the vertex shader side (uint, uvec*)
- non-normalized signed integer vertex formats (BYTE*, SHORT*, INT*) must be used as
  signed-integer types on the vertex shader side (int, ivec*)
- ...all other types must be used as float types on the vertex shader side (float, vec*)

To enforce those mapping rules in the sokol-gfx validation layer, sokol-shdc
now writes vertex attribute 'base types' as part of the  shader reflection information
into the code-generated `sg_shader_desc` struct.

For this, a new enum `sg_shader_attr_base_type` has been added to the public API
with the following items:

    SG_SHADERATTRBASETYPE_UNDEFINED,
    SG_SHADERATTRBASETYPE_FLOAT,
    SG_SHADERATTRBASETYPE_SINT,
    SG_SHADERATTRBASETYPE_UINT,

It is valid to not provide a vertex attribute base type by using the default
value `SG_SHADERATTRBASETYPE_UNDEFINED`. In this case the validation layer check
will be skipped (this is mainly a convenience so that existing code remains
backward compatible) - be aware though that you may run into undefined behaviour
situations in OpenGL backends if the vertex attribute base type is not provided
in sg_shader_desc. When using sokol-shdc you will be safe though, just recompile
your shaders and you'll automatically get those new validation layer checks.

The only actual behaviour change is in the sokol-gfx GL backend: Previously
vertex attributes were generally declared with the GL call `glVertexAttribPointer()`.

Now sokol-gfx either calls `glVertexAttribPointer()` or `glVertexAttribIPointer()`
(note the `I`), depending on the input vertex format's 'base type'.

Please also note the documentation changes in sokol_gfx.h:

- the doc section `A NOTE ON PORTABLE PACKED VERTEX FORMATS` has been removed
  because it no longer applies (all vertex formats now behave the same across
  all backends)
- a new doc section `ON VERTEX FORMATS` has been added

Related tickets: https://github.com/floooh/sokol/issues/1213 and https://github.com/floooh/sokol/issues/286

Related PR: https://github.com/floooh/sokol/pull/1222

Related sokol-shdc PR: https://github.com/floooh/sokol-tools/pull/176

And a minor unrelated change:

- sokol_log.h no longer does redundant syslog calls on Linux and macOS,
  instead logging only happens to stderr. This removes 'double log entries'
  in the debugger output in some IDEs (like XCode)

### 09-Mar-2025

A couple of D3D11 specific regression fixes in the compute shader update that
unfortunately slipped through testing:

- Misdetected HLSL bindslot collision errors in the validation layer when multiple
  readonly storage buffers are bound (see: https://github.com/floooh/sokol/issues/1217),
  many thanks to @cr1sth0fer for the bug report!
- Storage buffers bound as read/writable must now have usage immutable, and this
  is checked in the validation layer (e.g. an storage buffer can be either updated by
  the CPU or by the GPU, but not both). The bug manifests as storage buffers with dynamic
  or stream usage failing to be created in the D3D11 backend (because D3D11_USAGE_DYNAMIC
  is incompatible with D3D11_BIND_UNORDERED_ACCESS). Associated ticket: https://github.com/floooh/sokol/issues/1218

Both fixes are in this PR: https://github.com/floooh/sokol/pull/1219

- sokol_app.h win32: Fix mouse locking behaviour in edge cases: an assert could
  be triggered on Win32 when the mouse is currently locked and the window focus
  is stolen via Ctrl-Shift-Esc or Ctrl-Alt-Del (basically: opening the task manager).
  Also, even without the assert, the mouse might remain stuck in 'mouse lock mode'
  while the task manager is open. The behaviour has been worked around by the following
  changes:

  - a return value `false` from GetCursorPos() will be handled instead of asserted
  - a return value `false` from SetCursorPos() will be ignored, and SetCursorPos()
    will only be called to restore the mouse position when the previous GetCursorPos()
    had succeeded.
  - trying to lock the mouse while the application window isn't in the foreground
    is now ignored
  - the check whether a locked mouse must be unlocked now happens via polling
    the current foreground window instead of WM_KILLFOCUS

  See PR https://github.com/floooh/sokol/pull/1220 for details. Many thanks to
  @Hisashimaru for bringing up the issue!

### 08-Mar-2025

Initial compute shader support has been merged into sokol_gfx.h.

Please read this [blog post](https://floooh.github.io/2025/03/03/sokol-gfx-compute-update.html)
for what that means in detail and for links to new sample code.

The update is mostly backward compatible (with one minor exception,
`sg_features.storage_buffer` has been renamed `sg_features.compute`).

Related PRs:

- sokol: https://github.com/floooh/sokol/pull/1200
- sokol-tools (shdc): https://github.com/floooh/sokol-tools/pull/173
- sokol-samples: https://github.com/floooh/sokol-samples/pull/162

Most bindings got a new compute-shader sample, see the bindings PRs for
details:

- Zig: https://github.com/floooh/sokol-zig/pull/100
- Odin: https://github.com/floooh/sokol-odin/pull/28
- Nim: https://github.com/floooh/sokol-nim/pull/35
- Rust: https://github.com/floooh/sokol-rust/pull/33
- C3: https://github.com/floooh/sokol-c3/pull/1
- D: https://github.com/kassane/sokol-d/pull/56
- Jai: https://github.com/colinbellino/sokol-jai/pull/5

### 10-Feb-2025

The [sokol-c3](https://github.com/floooh/sokol-c3) bindings are now 'official'
and properly integrated (e.g. they are updated automatically on commits to the
sokol repo, and [sokol-shdc](https://github.com/floooh/sokol-tools) gained a
C3 output format.

Many thanks to @radekm for kicking this off and doing all the work :)

Related pull request: https://github.com/floooh/sokol/pull/1148

### 09-Feb-2025

- sokol_gfx.h: added the missing blend factors `SG_BLENDFACTOR_MIN` and `SG_BLENDFACTOR_MAX`
  See issue https://github.com/floooh/sokol/issues/1208 and PR https://github.com/floooh/sokol/pull/1209
  for details, and the new sample [blend-op-sapp.c](https://floooh.github.io/sokol-html5/blend-op-sapp-ui.html).

  Many thanks to @jdah for bringing up the issue and providing the PR and sample code!

- sokol_gfx.h: removed support for PVRTC compressed pixel formats (the latest iOS SDK started
  to issue deprecation warnings, and this also removed quite a lot of hacky special-case code from
  sokol_gfx.h). In the unlikely case that you were still using PVRTC textures, please switch
  to the ETC2 or ASTC formats instead (associated ticket: https://github.com/floooh/sokol/issues/1206)

### 25-Jan-2025

Some internal sokol_gfx.h cleanup in `sg_make_shader()`, no behaviour changes
for code that passes the sokol_gfx.h validation layer checks:

- All backends now do a range-check on the shading-language specific
  bindslot declarations in `sg_shader_desc` when creating a shader, and
  this range check is also active in release mode (e.g. when the validation
  layer and SOKOL_ASSERT checks are deactivated). When this rangecheck
  fails, shader creation fails and the shader object is in the
  `SG_RESOURCESTATE_FAILED` state.
- A related release-mode issue has been fixed which caused a zero-page
  segfault when trying to render with a pipeline object in `SG_RESOURCESTATE_FAILED`
  state (which in this case was triggered by creating a pipeline object with
  a shader in `SG_RESOURCESTATE_FAILED` state).
  The intended behaviour is that rendering should be skipped when any resource
  objects are used that are not in the `SG_RESOURCESTATE_VALID` state
  (in debug mode, that same situation already was caught by the validation layer).

For details, see issue https://github.com/floooh/sokol/issues/1198 and
PR https://github.com/floooh/sokol/pull/1199.

### 23-Jan-2025

A minor, potentially breaking update in the sokol-gfx GL backend when
using storage buffers on the fragment shader stage:

The GL backend will no longer use storage buffer bindslots in the
range 8..15. This allows sokol-gfx to be used on GL drivers
that only support the minimal number of storage buffer bindings.

This may be a breaking change if you are using sokol-shdc with the glsl430
output format which uses storage buffers on the fragment shader stage.

Previously this would assign storage buffer bindings on the fragment stage
to the bind slot range 8..15 which will now cause a validation layer error
in debug mode, or a panic-level error in release mode (which won't have a lot
of information in release mode, rebuild in debug to get much more useful
error messages).

To fix this problem, just recompile your shaders with the latest sokol-shdc.

Also see issue https://github.com/floooh/sokol/issues/1193 and the PRs
https://github.com/floooh/sokol/pull/1196 and https://github.com/floooh/sokol-tools/pull/170
for details.


### 12-Jan-2025

- The Jai and D language bindings now also have integrated comments
  (see https://github.com/floooh/sokol/pull/1182 and https://github.com/floooh/sokol/pull/1183).
- sokol_app.h html5: a new init flag `sapp_desc.html5_update_document_title` has been
  added. When this is set to true, sokol-app will overwrite the HTML `document.title` property with
  the `sapp_desc.window_title` string (also see issue https://github.com/floooh/sokol/issues/1132
  and PR https://github.com/floooh/sokol/pull/1186)

### 11-Jan-2025

The language bindings code-generation can now extract comments from the C headers
and include them into the language bindings. Currently this is supported in
the Odin and Zig bindings, but adding comments to the other language bindings
is fairly easy since the bulk of the work happens in the common `gen_ir.py` script
which parses the C API declarations into a JSON tree.

Related PR: https://github.com/floooh/sokol/pull/1176, many thanks to
@AlexanderArvidsson!

### 17-Dec-2024

- sokol_imgui.h (breaking change): user-provided images and samplers are now
  stashed directly in a Dear ImGui ImTextureID handle instead of in a separate backing
  object (this is possible now because ImTextureID is now guaranteed to be 64 bits,
  so it can directly hold two 32-bit sokol-gfx handles). This change drastically
  simplifies the sokol_imgui.h implementation, but requires some breaking API
  changes (please read the updated doc section `ON USER-PROVIDED IMAGES AND SAMPLERS`
  in sokol_imgui.h)
- sokol_gfx.h: a couple of new functions to get granular buffer and image properties
  called `sg_query_buffer_[property]()` and `sg_query_image_[property]()`. Those are
  cheaper than the similar `sg_query_buffer_desc()` and `sg_query_image_desc()`
  functions if you only need to get one or few properties.
- sokol_gfx_imgui.h: internal non-breaking fixes for the sokol_imgui.h API update.

Associated PR: https://github.com/floooh/sokol/pull/1169

### 14-Dec-2024

- sokol_app.h win32: merged PR https://github.com/floooh/sokol/pull/1167, this
  adds a new config define `SOKOL_WIN32_FORCE_WINMAIN`. This allows to expose
  both a `main()` and `WinMain()` entry point in the same link library by
  defining both `SOKOL_WIN32_FORCE_MAIN` and `SOKOL_WIN32_FORCE_WINMAIN` before
  including the sokol_app.h implementation.
  In this case sokol_app.h will not automatically activate the right Windows subsystem
  via `#pragma comment (linker) "/subsystem:X")` though, instead the build system
  must take care of picking the correct subsystem.

  Many thanks to @Querijn for the PR!

### 08-Dec-2924

- sokol_imgui.h: when compiling the implementation in C mode, it is now possible
  to define an alternative function prefix via the define SOKOL_IMGUI_CPREFIX
  (with `ig` being the default prefix), this allows sokol_imgui.h to be
  used with the default dear_bindings prefix (which is `ImGui_`), the
  traditional cimgui.h prefix (`ig`) and it is also possible to not use
  a prefix at all, which might be useful for language bindings.

  See PR https://github.com/floooh/sokol/pull/1166 for details.

### 07-Dec-2024

- Changes in sokol_imgui.h and sokol_gfx_imgui.h for a switch of the Dear ImGui
  C bindings from https://github.com/cimgui/cimgui to https://github.com/floooh/dcimgui
  (this is a 'source distribution repository' with the Dear ImGui C binding generated through the
  new 'official' dear_bindings code generation - see https://github.com/dearimgui/dear_bindings).

  This is only a breaking change if you include the sokol_gfx_imgui.h implementation
  into a C source file, in that case you need to switch from https://github.com/cimgui/cimgui
  to https://github.com/floooh/dcimgui. All other scenarios should be backward
  compatible.

  For details see PR https://github.com/floooh/sokol/pull/1163

### 23-Nov-2024

- sokol_app.h html5: Merged PR https://github.com/floooh/sokol/pull/1159 (related
  issue https://github.com/floooh/sokol/issues/1154).

  This cleans up code that is concerned about finding the WebGL/WebGPU HTML canvas by:

    - removing any leftover hacks from the time when Emscripten moved
      from `document.getElementById()` to `document.querySelector()` for
      looking up the canvas object
    - adding two options for canvas objects that can't be looked up via
      `document.querySelector()`

  If you don't provide a custom canvas name to sokol_app.h this change
  is non-breaking. Otherwise:

    - in sokol_main(): change `.html5_canvas_name` to `.html5_canvas_selector`
    - change the canvas name string to a CSS selector string (e.g.
    from `"my_canvas"` to `"#my_canvas"`)

  For more options to communicate the HTML canvas object to sokol_app.h,
  please read the new doc section `SETTING THE CANVAS OBJECT ON THE WEB PLATFORM` in sokol_app.h.

  Additionally, please also note the simplified `shell.html` in the
  sokol-samples repository (some outdated cruft has been removed):

  https://github.com/floooh/sokol-samples/blob/master/webpage/shell.html

  Many thanks to @konsumer for kicking off the feature and the following
  discussion :)


### 19-Nov-2024

- Merged PR https://github.com/floooh/sokol/pull/1155, this allows to use
  MSAA textures as resource bindings to load individual MSAA samples in
  shaders. This is an optional feature and isn't supported on the following
  platform/backend combos:

  - macOS+GL
  - iOS+GLES3
  - WebGL2
  - Android

  You can also check the new feature flag `sg_features.msaa_image_bindings`
  for support at runtime.

  There's also a new sample https://floooh.github.io/sokol-webgpu/customresolve-sapp.html
  which demonstrates how to access multisampled textures and the MSAA coverage mask
  (requires a browser with WebGPU support).

### 13-Nov-2024

- sokol_nuklear.h: merge PR https://github.com/floooh/sokol/pull/1150, this allows to connect the
  Nuklear mouse cursor handling to the sokol_app.h mouse cursor functions
  via the new `snk_desc_t.enable_set_mouse_cursor` config flag. When setting
  this to true you'd also might want to hide the Nuklear software mouse
  cursor via `nk_style_hide_cursor(ctx)`. Many thanks to @zeozeozeo for the PR!

### 09-Nov-2024

Please be aware of this regression fix in sokol-shdc:

https://github.com/floooh/sokol-tools/blob/master/CHANGELOG.md#09-nov-2024

### 07-Nov-2024

The sokol-gfx 'bindings cleanup update'. This is a breaking change.

Please read this blog post to get an idea what the update is about
and how existing code needs to be changed:

https://floooh.github.io/2024/11/04/sokol-fall-2024-update.html

TL;DR:

- sokol-shdc input shader sources now require to annotate uniform blocks,
  textures, samplers and storage buffers with `layout(binding=N)` where `N`
  directly maps to sokol-gfx bindslots
- the concept of 'shader stages' has mostly been removed from the sokol-gfx API
- in the `sg_bindings` struct, the nested per-shader-stage binding arrays have
  been replaced with unified binding arrays
- in the function `sg_apply_uniforms()`, the shader stage parameter has been
  removed
- only relevant if you don't use sokol-shdc: the interior of the `sg_shader_desc`
  struct has been changed according to the new binding model, and additional
  information must be provided for each resource binding:
    - what shader change the binding appears in
    - backend 3D API specific resource bindslots to map sokol-gfx
      bindslots to 3D API bindslots

The update is implemented in PR https://github.com/floooh/sokol/pull/1111.

The detailed API changes in the sokol_gfx.h API:

- the `sg_apply_uniforms()` function no longer has a shader stage parameter:
    ```c
    void sg_apply_uniforms(int ub_slot, const sg_range* data);
    ```
- the `sg_bindings` struct interior no longer separates resource
  bindings by shader stages:
    ```c
    typedef struct sg_bindings {
        uint32_t _start_canary;
        sg_buffer vertex_buffers[SG_MAX_VERTEXBUFFER_BINDSLOTS];
        int vertex_buffer_offsets[SG_MAX_VERTEXBUFFER_BINDSLOTS];
        sg_buffer index_buffer;
        int index_buffer_offset;
        sg_image images[SG_MAX_IMAGE_BINDSLOTS];
        sg_sampler samplers[SG_MAX_SAMPLER_BINDSLOTS];
        sg_buffer storage_buffers[SG_MAX_STORAGEBUFFER_BINDSLOTS];
        uint32_t _end_canary;
    } sg_bindings;
    ```
- some public constants starting with `SG_NUM_*` or `SG_MAX_*`
  have been removed or renamed (those typically shouldn't show up
  in user code)
- similar to the `sg_bindings` struct, the bindings reflection is no
  longer split between shader stages in `sg_shader_desc`:
  ```c
  typedef struct sg_shader_desc {
      uint32_t _start_canary;
      sg_shader_function vertex_func;
      sg_shader_function fragment_func;
      sg_shader_vertex_attr attrs[SG_MAX_VERTEX_ATTRIBUTES];
      sg_shader_uniform_block uniform_blocks[SG_MAX_UNIFORMBLOCK_BINDSLOTS];
      sg_shader_storage_buffer storage_buffers[SG_MAX_STORAGEBUFFER_BINDSLOTS];
      sg_shader_image images[SG_MAX_IMAGE_BINDSLOTS];
      sg_shader_sampler samplers[SG_MAX_SAMPLER_BINDSLOTS];
      sg_shader_image_sampler_pair image_sampler_pairs[SG_MAX_IMAGE_SAMPLER_PAIRS];
      const char* label;
      uint32_t _end_canary;
  } sg_shader_desc;
  ```

Behaviour changes:

- Resource bindings can now have gaps, and validation of `sg_apply_bindings()`
  has been relaxed to allow bindslots in `sg_bindings` to be occupied even
  if those bindings are not used by the current shader. This allows to use the
  same `sg_bindings` struct for different but related shader variants.
- Likewise, uniform block bindslots can now have gaps (but currently it's still
  an error trying to apply uniform block data for a bindslot that's not used
  by the current shader)
- In debug mode, `sg_draw()` now checks that `sg_apply_bindings()` and/or
  `sg_apply_uniforms()` has been called after `sg_apply_pipeline()` when required.
- Lots of new validation checks for the new reflection information in `sg_shader_desc`.

Drive by fixes:

- the sokol_gfx.h WebGPU backend is now compatible again with the latest
  Google Dawn library (Chrome's native WebGPU implementation)
- the [fips-dawn glue repository](https://github.com/fips-libs/fips-dawn) has been fixed to work with the latest
  Dawn build system changes (still only tested on macOS though)

### 24-Oct-2024

- sokol_nuklear.h: Merged https://github.com/floooh/sokol/pull/1138 which
  allows to use Nuklear's software mouse cursors. Many thanks to @dlannan!

### 22-Oct-2024

- sokol_imgui.h: Fixed for latest Dear ImGui version 1.91.4 (Dear ImGui has
  changed the ImTextureID handle from `void*` to `uint64_t` which requires some
  minor fixes, also in the public API (so technically it's a breaking change
  but it's unlikely that most code will be affected).

  Many thanks to @DctrNoob for the PR (https://github.com/floooh/sokol/pull/1134).

  Also related change if you're using fips: the following ImGui wrapper repos
  have been updated to 1.91.4:

  - https://github.com/fips-libs/fips-imgui
  - https://github.com/fips-libs/fips-cimgui
  - https://github.com/fips-libs/fips-imgui-dock

  PS: This Dear ImGui change will also allow to remove a lot of complexity
  from sokol_imgui again which was necessary after the image/sampler split
  in sokol_gfx.h. Since ImTextureID is now guaranteed to be 64-bits (even when
  the pointer size is 32-bits like on WASM), it's possible to stash the sokol-gfx
  image- and sampler-handles (which are 32-bits each) directly into the 64-bit
  ImTextureID instead of maintaining an internal object in sokol_imgui.h just
  to associate a sokol-gfx image handle with a sampler handle. That's for a later
  time though :)

### 14-Oct-2024

- sokol_gfx.h: The pixel format RG11B10F is now marked as renderable in the GL
  backend (generally on desktop GL, and on GLES3/WebGL2 when the necessary
  extensions are present). Many thanks to @kcbanner for the PR
  (https://github.com/floooh/sokol/pull/1121)!

### 17-Sep-2024

- The sokol_app.h Linux backend now has clipboard support. Many thanks to
  @Dvad for the initial PR with most of the work and @qwx9 for the additional
  updates. See PR https://github.com/floooh/sokol/pull/1108 for details (this
  isn't quite what ended up in sokol_app.h either, because I did a couple of code
  cleanup changes during the merge).

### 10-Sep-2024

- Update sokol_imgui.h for Dear ImGui and cimgui version 1.91.1. This
  breaks compatibility with older ImGui versions.
  Fixes issue https://github.com/floooh/sokol/issues/1105.

### 02-Sep-2024

- Minor breaking change in sokol_gfx.h: The enum item `SG_FILTER_NONE` has been
  removed. Until around Oct-2023 this was required to be used as mip-filter
  on textures without mipmaps because of an unnecessary restriction in the
  GL backend (see https://github.com/floooh/sokol/issues/929 for details).
  The concept of a 'none' mipmap filter never mapped to some 3D backends
  (specifically D3D11 and WebGPU).
  If you are currently creating samplers with `.mipmap_filter = SG_FILTER_NONE`
  you can simply remove that line. The new default value is `SG_FILTER_NEAREST`.
  To restrict mipmap sampling access to a specific mipmap (or mipmap range),
  use the `.min_lod` and `.max_lod` items in struct `sg_sampler_desc`.

  The change has been implemented in PR https://github.com/floooh/sokol/pull/1103.

### 01-Sep-2024

- sokol_gfx.h d3d11: added a new configuration flag `d3d11_shader_debugging`
  to the `sg_desc` struct. When this is true, D3D11 shaders which are provided
  as HLSL source code will be compiled with debug information and no optimization
  which allows shader debugging in tools like RenderDoc. If you use `sokol-shdc`
  to build shaders, just omit the `--bytecode / -b` cmdline option to get
  HLSL source code instead of bytecode, if you use the `fips` build system
  wrapper (like the `sokol-samples` project), just replace the cmake macro
  `sokol_shader()` with `sokol_shader_debuggable()`.

  For details see issue https://github.com/floooh/sokol/issues/1043
  and PR: https://github.com/floooh/sokol/pull/1101.

### 31-Aug-2024

- Some cleanup work in the WebGPU backend bindgroups cache which fixes
  a number of issues: Destroying an image, sampler, storage buffer
  or pipeline object now properly evicts any associated item in
  the bindgroups cache and releases the associated WebGPU BindGroup
  object. Doing this while the BindGroup is in flight also no longer
  causes WebGPU errors.

  For details see issue https://github.com/floooh/sokol/issues/1066
  and PR https://github.com/floooh/sokol/pull/1097

- A fix in the sokol-zig bindings generator for a breaking naming convention
  change in the Zig stdlib. The fix supports both the old and new naming
  convention so that sokol-zig continues to be compatible with zig 0.13.0.

  To update the sokol-zig dependency in your project, just run:

  ```
  zig fetch --save=sokol git+https://github.com/floooh/sokol-zig.git
  ```

  More Details in PR https://github.com/floooh/sokol/pull/1100

### 26-Aug-2024

A small behaviour update for sokol_gl.h (may be breaking if you call `sgl_error()`):

- Instead of skipping rendering completely for the current frame if an error is encountered
  (for instance the vertex- or command-buffer running full), sokol-gl will now
  render all successfully recorded draw commands before the error was recorded.
- Minor breaking change: `sgl_error_t` has been changed from an error code enum to
  a struct with a boolean flag per error type, that way no error information is
  lost if multiple error happen in the same frame.
- Two new functions to query the current number of recorded vertices and commands
  in the current frame:
    - `int sgl_num_vertices(void)`
    - `int sgl_num_commands(void)`

Also see ticket https://github.com/floooh/sokol/issues/1092 and PR https://github.com/floooh/sokol/pull/1096 for details!

### 14-Aug-2024

The previously 'unofficial' Jai bindings at https://github.com/colinbellino/sokol-jai
have now been properly integrated with the sokol main repository (meaning that each
change to the sokol headers will update the bindings automatically).

The only missing part currently is that no test compilation happens in the CI
pipeline (that's also why the Jai bindings have no badge yet in the readme, I
think these things will have to wait until Jai leaves closed beta).

Many thanks to @colinbellino for creating the bindings scripts and preparing
the PR (https://github.com/floooh/sokol/pull/1090).

### 30-Jul-2024

Merged PR https://github.com/floooh/sokol/pull/1086 which adds Emscripten target platform
support for the Nim bindings. Please also see PR https://github.com/floooh/sokol-nim/pull/31
and the sokol-nim readme for details: https://github.com/floooh/sokol-nim

Many thanks to @Nazariglez for the PRs!

### 28-Jul-2024

sokol_gfx.h WebGL2: An important hotfix/workaround for a regression
in Chrome v127 on macOS and Safari Technology Preview 199 which broke all offscreen
rendering in sokol_gfx.h on WebGL2. The details are here https://github.com/floooh/sokol/issues/1085
and in this Chromium ticket: https://issues.chromium.org/issues/355605685.

The PR is here: https://github.com/floooh/sokol/pull/1087

It might take a little bit before the Chrome/Safari fix lands, and I fully expect
that the breakage will very slowly crawl through all sorts of other products
depending on Chromium (like VSCode, or the Qt WebView widget), so it made sense
to implement a workaround instead of waiting for the upstream fix to arrive.

The TL;DR is: A regression in the Chrome and Safari WebGL2 Metal backends
subtly breaks offscreen rendering for render target textures which have their
GL_TEXTURE_MAX_LEVEL set, but don't explicitly allocate texture storage
via the glTexStorage calls (this is entirely valid GL and WebGL2 though).

The breakage manifests as a 'stuck' offscreen rendering in Chrome, and as
a lost WebGL context in Safari Tech Preview (ok, that one isn't exactly 'subtle').

The workaround in the sokol_gfx.h GL backend is:

- on Emscripten only:
- for textures without initial data, explicitly allocate texture storage
  via the glTexStorage functions
- and otherwise call the glTexImage functions as before

A better fix which I'll tackle later would be to rewrite the GL texture initialization
to generally use glTexStorage + glTexSubImage, but this will require a separate
fallback code path for macOS which doesn't have the glTexStorage calls because
GL on macOS is stuck at version 4.1, while glTexStorage has only been added in GL 4.2.

> NOTE: if you are affected by the breakage but cannot update to the most recent
sokol_gfx.h version, a simpler hotfix might be to just comment out this call
in `_sg_gl_create_image`, but this will only work for render target textures
with a single mip level (which is the common case though):

```c
glTexParameteri(img->gl.target, GL_TEXTURE_MAX_LEVEL, img->cmn.num_mipmaps - 1);
```



### 16-Jul-2024

sokol_app.h Linux: Fixed a long-standing issue on Linux where sokol-app key
up/down events were not keyboard layout independent. Instead the first keyboard
layout in the system settings would be used (this was responsible for why the
bug slipped through for so long, because on my Linux laptop I have a US layout
first in the list, followed by the German layout - this caused sokol-app key
codes to always be consistent with the US layout, even when the German layout
was selected, which is the intended behaviour. The bug only manifested itself
when moving the German layout into the top spot.

The fix has been adapted from GLFW by building a runtime-dynamic mapping table
from keyboard scan codes to sokol-app key codes at application start. As always,
big kudos to GLFW for investigating and implementing a fix after running into
the same issue before.

Also many thanks to GH user @marekmaskarinec for providing an initial PR
(https://github.com/floooh/sokol/pull/1078) which unfortunately couldn't be
used because it doesn't work on XWayland.

For more details see issue https://github.com/floooh/sokol/issues/1080 and
PR https://github.com/floooh/sokol/pull/1081.

### 04-Jul-2024

The public sokol_audio.h functions now have an assert to make sure that saudio_setup()
has already been called.

### 19-Jun-2024

Bugfix in the sokol_gfx.h D3D11 backend: calling `sg_update_image()` with a 3D texture
didn't take the 'depth pitch' into account which then caused invalid texture content
in small-ish textures. This happened at a specific size cutoff which seems to be GPU
specific (on my laptop with integrated Intel GPU only for textures smaller than
32x32xN).

Related ticket: https://github.com/floooh/sokol/issues/1063
...and PR: https://github.com/floooh/sokol/pull/1065

I also wrote a new sample for investigating the issue and to protect from
future regressions: https://floooh.github.io/sokol-html5/dyntex3d-sapp.html

### 01-Jun-2024

sokol_imgui.h is now officially supported in the [sokol-zig bindings](https://github.com/floooh/sokol-zig).

This caused a very minor breaking change in the sokol_imgui.h function
`simgui_add_key_event()`: previously this took a callback function pointer
which mapped the incoming key code to a Dear ImGui compatible keycode,
this is now expected to be performed by the caller before calling
`simgui_add_key_event()`.

Other than the minor API change there's an equally minor internal code cleanup:
The ImGuiIO method `SetKeyEventNativeData()` is no longer called. This change shouldn't
have any side effects.

For more details about the Zig sokol_imgui.h also see this example project:

https://github.com/floooh/sokol-zig-imgui-sample

### 14-May-2024

sokol_fetch.h: A minor breaking change in which hopefully doesn't affect anybody:

The function typedef `sfetch_callback_t` has been removed and the type signature
for the callback has been directly embedded in the `sfetch_request_t` struct. This
is a preparation for adding sokol_fetch.h to the language bindings (first in
sokol-zig, see this PR for details: https://github.com/floooh/sokol/pull/1048).

### 13-May-2024

Official bindings for the **D language** have been added, like the other official
bindings those will be automatically updated on commits to the main repository:

https://github.com/kassane/sokol-d

...this also includes a matching output format `sokol_d` in the sokol-shdc shader
compiler.

Also see PR https://github.com/floooh/sokol/pull/955.

Many thanks to @kassane for the hard work!

...and a couple minor texture format related fixes in the WebGPU backends in sokol_gfx.h and sokol_app.h:

- merged PR https://github.com/floooh/sokol/pull/1045, this sets 32-bit float textures
  to filterable if supported (depending on `WGPUFeatureName_Float32Filterable`), many
  thanks to @jdah!
- in sokol_app.h, the WebGPU feature detection code has been fixed:
  - previously, BC and ETC2 texture compression support was mutually exclusive, which
    was a bug (for instance on Apple Silicon, both formats are available)
  - the missing ASTC texture compression detection has been added (sokol_gfx.h already
    checked the WebGPU device for support of ASTC compression, but this code never
    worked because the feature was not requested when the WebGPU device was created
    in sokol_app.h

### 10-May-2024

A minor breaking change regarding ETC2/EAC pixel formats:

- `SG_PIXELFORMAT_ETC2_RG11` has been renamed to `SG_PIXELFORMAT_EAC_RG11`
- `SG_PIXELFORMAT_ETC2_RG11SN` has been renamed to `SG_PIXELFORMAT_EAC_RG11SN`
- the pixel formats `SG_PIXELFORMAT_EAC_R11` and `SG_PIXELFORMAT_EAC_R11SN` have been added
- fixed a pixel format mapping bug in WebGPU (the EAC RG11 formats were actually mapped to R11)

See ticket https://github.com/floooh/sokol/issues/1041, and PR https://github.com/floooh/sokol/pull/1044 for details.

### 09-May-2024

The 'storage buffer update'. sokol_gfx.h now has (readonly) storage buffer support, providing
a more flexible way to pass array-like random access data from the CPU to the GPU side.

Please see the following [blog post](https://floooh.github.io/2024/05/06/sokol-storage-buffers.html)
and the [associated PR #1007](https://github.com/floooh/sokol/pull/1007) for details.

Please also note the new documentation section `ON STORAGE BUFFERS` in sokol_gfx.h.

Also see the related [changes in sokol-shdc](https://github.com/floooh/sokol-tools/blob/master/CHANGELOG.md).

...and finally the following new samples (note that the demos are running on WebGPU and currently
require a recent Chrome on macOS or Windows):

- rendering without buffer bindings (this sample actually also runs on WebGL2):
  - WebGPU: https://floooh.github.io/sokol-webgpu/triangle-bufferless-sapp.html
  - WebGL2: https://floooh.github.io/sokol-html5/triangle-bufferless-sapp.html
  - C source: https://github.com/floooh/sokol-samples/blob/master/sapp/triangle-bufferless-sapp.c
  - GLSL source: https://github.com/floooh/sokol-samples/blob/master/sapp/triangle-bufferless-sapp.glsl
- vertex pulling from a storage buffer:
  - WebGPU: https://floooh.github.io/sokol-webgpu/vertexpull-sapp.html
  - C source: https://github.com/floooh/sokol-samples/tree/master/sapp/vertexpull-sapp.c
  - GLSL source: https://github.com/floooh/sokol-samples/tree/master/sapp/vertexpull-sapp.glsl
- reading storage buffer content in fragment shader:
  - WebGPU: https://floooh.github.io/sokol-webgpu/sbuftex-sapp.html
  - C source: https://github.com/floooh/sokol-samples/tree/master/sapp/sbuftex-sapp.c
  - GLSL source: https://github.com/floooh/sokol-samples/tree/master/sapp/sbuftex-sapp.glsl
- instanced rendering via storage buffer:
  - WebGPU: https://floooh.github.io/sokol-webgpu/instancing-pull-sapp.html
  - C source: https://github.com/floooh/sokol-samples/tree/master/sapp/instancing-pull-sapp.c
  - GLSL source: https://github.com/floooh/sokol-samples/tree/master/sapp/instancing-pull-sapp.glsl
- skinned character rendering via storage buffers:
  - WebGPU: https://floooh.github.io/sokol-webgpu/ozz-storagebuffer-sapp.html
  - C source: https://github.com/floooh/sokol-samples/tree/master/sapp/ozz-storagebuffer-sapp.cc
  - GLSL source: https://github.com/floooh/sokol-samples/tree/master/sapp/ozz-storagebuffer-sapp.glsl

Also see the following backend-specific samples which don't use sokol-shdc:

- D3D11: https://github.com/floooh/sokol-samples/blob/master/d3d11/vertexpulling-d3d11.c
- Metal: https://github.com/floooh/sokol-samples/blob/master/metal/vertexpulling-metal.c
- WebGPU: https://github.com/floooh/sokol-samples/blob/master/wgpu/vertexpulling-wgpu.c
- Desktop GL: https://github.com/floooh/sokol-samples/blob/master/glfw/vertexpulling-glfw.c

Storage buffer support is not available on the following platform/backend combos:

- macOS + GL (stuck at GL 4.1)
- iOS + GL (stuck at GLES 3.0)
- WebGL2 (stuck at GLES 3.0)
- Android (support may be implemented at a later time)

#### **BREAKING CHANGES**

- the config define `SOKOL_GLCORE33` has been renamed to `SOKOL_GLCORE`, this affects
  the following headers:
    - sokol_gfx.h
    - sokol_app.h
    - sokol_debugtext.h
    - sokol_fontstash.h
    - sokol_gl.h
    - sokol_imgui.h
    - sokol_nuklear.h
    - sokol_spine.h
- likewise in the sokol_gfx.h enum `sg_backend` the enum item `SG_BACKEND_GLCORE33` has been
  renamed to `SG_BACKEND_GLCORE`
- sokol_gfx.h now expects a minimal desktop GL version of 4.1 on macOS, and 4.3 on other
  platforms (this only matters if you don't use sokol_app.h), storage buffer support is only
  available on GL 4.3 contexts
- likewise, shaders passed into sokol_gfx.h when the desktop GL backend is active are now expected
  to be `#version 410` or `#version 430` (`#version 330` may still work but is untested)
- likewise, by default sokol_app.h now creates a GL 4.1 context on macOS and a GL 4.3 context on other
  desktop platforms when `SOKOL_GLCORE` is defined
- if you're passing WGSL shaders directly into sokol_gfx.h (instead of using sokol-shdc), please
  be aware that the binding offsets for the different shader resource types have moved:
    - vertex shader stage:
      - textures: `@group(1) @binding(0..15)`
      - samplers: `@group(1) @binding(16..31)`
      - storage buffers: `@group(1) @binding(32..47)`
    - fragment shader stage:
      - textures: `@group(1) @binding(48..63)`
      - samplers: `@group(1) @binding(64..79)`
      - storage buffers `@group(1) @binding(80..95)`

#### **NON-BREAKING CHANGES**

- **sokol_app.h** learned two new functions to get the desktop GL version (note that on GLES
  these return 0, this behaviour may change at a later time):
  - `int sapp_gl_get_major_version(void)`
  - `int sapp_gl_get_minor_version(void)`

- **sokol_gfx.h**:
  - The enum `sg_buffer_type` has a new member `SG_BUFFERTYPE_STORAGEBUFFER`, used
    in the `sg_make_buffer()` call to create a storage buffer
  - The struct `sg_features` has a new member `bool storage_buffer`, used to indicate
    that the current 3D backend supports storage buffers
  - The stats struct `sg_frame_stats_metal_bindings` has a new member `num_set_fragment_buffer`
  - There are various new error codes and validation checks related to storage buffers
  - A new struct `sg_shader_storage_buffer_desc`, nested in `sg_shader_desc`.
    This is used in the `sg_make_shader()` call to communicate to sokol_gfx.h
    what storage buffer bind slots are used in a shader

- **sokol_gfx_imgui.h**: The debug UI panels have been updated to visualize the new
  storage buffer related state

- in the following headers, the embedded shaders have been updated via the new
  sokol-shdc version, switching the embedded GLSL shaders to `#version 410`
  - sokol_debugtext.h
  - sokol_fontstash.h
  - sokol_gl.h
  - sokol_imgui.h
  - sokol_nuklear.h
  - sokol_spine.h


### 03-May-2024:

- sokol_app.h win32: Merged PR https://github.com/floooh/sokol/pull/1034, this adds a NOAPI mode
  to the sokol_app.h Windows backend by defining SOKOL_NOAPI before including the implementation.
  Same thing as GLFW's NOAPI mode basically, to allow using the sokol_app.h windowing features
  without setting up D3D11 or OpenGL. NOAPI implementations for other platforms will follow in the
  future. Many thanks to @pplux and @castano!

### 13-Apr-2024:

- sokol_gfx.h d3d11: resource label strings are now communicated to D3D11 resource objects,
  making it easier to identify those resources in tools like the Visual Studio Graphics Debugger
  or RenderDoc. See PR https://github.com/floooh/sokol/pull/1025 for details. Many thanks to
  @jakubtomsu for the PR!
- Odin bindings: merged https://github.com/floooh/sokol/pull/1023 (and related PR
  https://github.com/floooh/sokol-odin/pull/11 in the actual bindings repo). This changes
  the directory structure of the bindings to make them a bit friendlier to integrate
  with Odin projects, and also adds a couple of smaller improvements and fixes.
  Many thanks to @jakubtomsu for the PRs!
- Also a couple of smaller 'drive-by PRs' I merged over the last couple of days but didn't mention
  yet in the changelog:
  - https://github.com/floooh/sokol/pull/1029: exclude NUM enum items in Odin bindings, many thanks to @jakubtomsu
  - https://github.com/floooh/sokol/pull/1028: in sokol_gfx.h fix GCC warnings in the d3d11 backend (when compiling
    via mingw on Windows), many thanks @edubart
  - https://github.com/floooh/sokol/pull/1026: in sokol_gfx.h increase the internal `_SG_STRING_SIZE` from
    16 to 32, by @jakubtomsu
  - https://github.com/floooh/sokol/pull/1021, https://github.com/floooh/sokol-odin/pull/10: re-enable Odin CI builds
    for macOS (by linking against LLVM 17), also by @jakubtomsu

### 21-Mar-2024:

- sokol_imgui.h: merged PR https://github.com/floooh/sokol/pull/1010, this will automatically
  re-create the sokol-gfx font texture resources in the `simgui_new_frame()` call
  when the Dear ImGui texture atlas has changed. This is an alternative to calling the
  functions `simgui_create_fonts_texture()` and `simgui_destroy_fonts_texture()` manually.
  One important reason why you'd want to call those functions manually is to create the fonts texture
  with custom texture sampler attributes (the new implicit re-creation inside `simgui_new_frame()`
  calls `sg_make_sampler()` with default attributes).

  Many thanks to @elloramir for the PR!

### 02-Mar-2024:

- sokol_app.h emscripten: two new flags in `sapp_desc` to configure the Emscripten main loop:
  - `.html5_use_emsc_set_main_loop`: when this is true, the function `emscripten_set_main_loop()` will be used
    to drive the sokol-app frame callback (otherwise `emscripten_request_animation_frame()` as before)
  - `.html5_emsc_set_main_loop_simulate_infinite_loop`: this is passed as the `simulate_infinite_loop` parameter
    into the `emscripten_set_main_loop()` function.

  In general you should stick with sokol_app.h's default behaviour and only use those settings if you run
  into specific problems, for instance as discussed here: https://github.com/floooh/sokol/issues/843

  Related PR: https://github.com/floooh/sokol/pull/997

  Many thanks to @Dvad for the PR, and also to @ambrusc for an alternative PR that hadn't been used, @voidware
  for kicking off the discussion and all contributors!

  The sample `texcube-sapp` has been updated to use the set-main-loop method:

  https://floooh.github.io/sokol-html5/texcube-sapp.html

- sokol_imgui.h: PR https://github.com/floooh/sokol/pull/994 has been merged, this adds two
  font management helper functions which drastically reduce boilerplate code
  when injecting a custom font into Dear ImGui via sokol_imgui.h.

  See the PR for details, and the updated sample https://floooh.github.io/sokol-html5/imgui-highdpi-sapp.html
  via this PR: https://github.com/floooh/sokol-samples/pull/135

  Many thanks to @Dvad for the PR!

### 01-Mar-2024:

Minor regression fix for yesterdays merge in the sokol_gfx.h Metal backend:

A swapchain render pass with an SG_PIXELFORMAT_DEPTH depth-buffer would try
to set a stencil surface (currently this only matters if you use your own
window system glue since sokol_app.h always creates a depth+stencil-buffer).

See https://github.com/floooh/sokol/issues/1004 for details.

The [Metal samples in the sokol-samples project](https://github.com/floooh/sokol-samples/tree/master/metal) have been updated to use all variants
of SG_PIXELFORMAT_NONE, SG_PIXELFORMAT_DEPTH and SG_PIXELFORMAT_DEPTH_STENCIL
now to catch similar regressions in the future.

Plus 2 minor drive-by fixes:

- fix the sokol_gfx.h WebGPU backend for a spec-fix in Chrome (see https://github.com/floooh/sokol/issues/1003)
- in the Emscripten backends of sokol_app.h and sokol_args.h, replace the deprecated JS helper function
  `allocateUTF8OnStack` with its replacement `stringToUTF8OnStack` (see: https://github.com/floooh/sokol/commit/49a75e1476153cb2605d3b3ebd2f07e3eb0536d9)

### 29-Feb-2024:

**BREAKING CHANGES** in sokol_gfx.h, sokol_app.h, sokol_glue.h and sokol_gfx_imgui.h
(the 'big render pass cleanup').

- In sokol_gfx.h, the concepts of 'render contexts' and 'default render passes' have
  been removed and replaced with a unified `sg_begin_pass()` which handles both
  rendering into 'offscreen-passes' and 'swapchain-passes'.

  [Please read this blog
  post](https://floooh.github.io/2024/02/26/sokol-spring-cleaning-2024.html)
  carefully for a detailed overview what has changed, why the changes make
  sense, and how existing code needs to be updated.

  Also see the related PR for further details: https://github.com/floooh/sokol/pull/985

- There are also minimal related changes in the sokol_app.h and a complete
  rewrite of the sokol_glue.h APIs, also detailed in the above blog post.

- The namespace-prefix for the header sokol_gfx_imgui.h has been changed from
  `sg_imgui_` to `sgimgui_`.

- In sokol_gfx.h with the Metal backend, a runtime configuration flag has been
  added to `sg_desc` to create a Metal command buffer with
  'retained-references'. See issue
  [#981](https://github.com/floooh/sokol/issues/981) for details.

- Also in sokol_gfx.h, the struct item `sg_limits.gl_max_vertex_uniform_vectors` has been changed
  to `sg_limits.gl_max_vertex_uniform_components` (note that there are 4x more 'components'
  than 'vectors'). See issue [#714](https://github.com/floooh/sokol/issues/714) for details.

- All sampples, language binding examples and 'side projects' have been updated, see the above blog post
  for links to the respective PRs.

### 27-Feb-2024:

- Merged PR https://github.com/floooh/sokol/pull/1001, this is a small fix for GLES3 to avoid
  calling glInvalidateFramebuffer() on non-existing depth/stencil surfaces.

  Many thanks to @danielchasehooper!

#### 26-Feb-2024:

- Minor fix in sokol_imgui.h: The drawing code now detects and skips the special
  `ImDrawCallback_ResetRenderState` constant, not doing so would try to call a function
  at address (-8) which then results in a crash.

  See for what this is: https://github.com/ocornut/imgui/blob/277ae93c41314ba5f4c7444f37c4319cdf07e8cf/imgui.h#L2583-L2587

  sokol_imgui.h doesn't have any handling for this special callback, it will just ignore it.

  As a minor additional behaviour change, any user callback will now also cause `sg_reset_state_cache()`
  to be called. This is just a precaution in case the user callback code calls any native 3D backend API
  functions.

  Related issue: https://github.com/floooh/sokol/issues/1000

#### 21-Feb-2024:

- PR https://github.com/floooh/sokol/pull/993 has been merged, this allows to inject
  additional GL functions into the Win32 GL loader of sokol_gfx.h (TBH, it's a very specialized
  feature for people who know what they're doing, but it also fixes a very specific problem
  while at the same time resolving to 'nothing' when not used).

  Many thanks for @kcbanner for the PR!

#### 31-Jan-2024:

- sokol_app.h macOS: merged a workaround for the application window not being focused
  if the init callback takes a while (not reproducible on my M1 Mac with latest Sonoma,
  but might fix the issue for older Macs, and the change seems harmless enough -
  sokol_app.h essentially sends a focusEvent to itself)

  Related issue: https://github.com/floooh/sokol/issues/757
  Implemented in PR: https://github.com/floooh/sokol/pull/982

  Many thanks to @zoo-3d for investigating the issue and the PR!

#### 28-Jan-2024:

- sokol_app.h web: the canvas resize callback is now unregistered on cleanup.

  Related issue: https://github.com/floooh/sokol/issues/983 and PR: https://github.com/floooh/sokol/pull/984
  Many thanks to @edubart!

#### 27-Jan-2024

- sokol_app.h web: The HTML5 event bubbling changes introduced in the 02-Jan-2024
  update have been reverted because they introduced some undesired side effects.
  By default, most input events now *don't* bubble up (which restores the
  old behaviour), but it's now possible to enable bubbling for categories
  of input events (mouse, touch, wheel, keys and chars) during sokol-app setup.
  It's then possible to control bubbling of individual events by calling
  `sapp_consume_event()` from within the sokol-app event callback.

  See issue https://github.com/floooh/sokol/issues/972 for details and
  PR https://github.com/floooh/sokol/pull/975 for the actual changes.

  Also check out the new doc section `INPUT EVENT BUBBLING ON THE WEB PLATFORM`
  in the sokol_app.h header documentation block.

- sokol_gfx.h metal: Merged PR https://github.com/floooh/sokol/pull/980. When
  only the offset changes in a vertex buffer binding, only the buffer offset
  is now updated (e.g. instead of the Metal method `setVertexBuffer:offset:atIndex`,
  the leaner method `setVertexBufferOffset:atIndex` is called. Apart from the
  actual PR I also removed a couple of actually unused items from the Metal
  backend state cache. Many thanks to @staminajim for the PR!

  Related issue: https://github.com/floooh/sokol/issues/979

#### 23-Jan-2024

- sokol_app.h android: Touch event coordinates are now using AMotionEvent_getX/Y() instead
  of AMotionEvent_getRawX/Y(). The raw functions don't work well in multi-window
  scenarios. See PR https://github.com/floooh/sokol/pull/974 for details.
  Many thanks to GitHub user @Comanx!

#### 19-Jan-2024

- sokol_app.h wgpu: tiny fix for a breaking API change in webgpu.h in the Emscripten 3.1.52 SDK
- Merged PR https://github.com/floooh/sokol/pull/970 (many thanks to @waywardmonkeys) which
  fixes a couple of strict-prototype warnings (e.g. C functions using func() instead of func(void)).
  I also enabled `-Wstrict-prototypes` now in the CI tests for GCC and Clang, so such cases
  should be caught in the future.

#### 18-Jan-2024

- sokol_gfx.h: added support for the following pixel formats:
  - BC3_SRGBA
  - BC7_SRGBA
  - ETC2_SRGB8
  - ETC2_SRGB8A8
  - ASTC_4x4_RGBA
  - ASTC_4x4_SRGBA

  Related PR: https://github.com/floooh/sokol/pull/967

  Many thanks to GH user @allcreater!

#### 07-Jan-2024

- sokol_app.h (macos+metal): window content no longer 'wobbles' during window resizing. Many
  thanks to @Seb-degraff for picking up and investigating this longstanding issue
  (https://github.com/floooh/sokol/issues/700), finding a fix for the remaining problem
  and providing a really nice PR (https://github.com/floooh/sokol/pull/963)

#### 06-Jan-2024

> NOTE: if you use sokol_gfx.h and sokol_app.h together, make sure to update both. This is
because the pixel format enum in sokol_gfx.h has been shuffled around a bit, and as a result, some internal
pixel format constants in sokol_app.h had to move too!

- sokol_gfx.h: some minor new features (non-breaking):
  - the struct `sg_pixel_format` has two new items:
    - `bool compressed`: true if this is a hardware-compressed pixel format
    - `int bytes_per_pixel`: as the name says, with the caveat that this is
      zero for compressed pixel formats (because the smallest element in compressed formats is a block, not a pixel)
  - two previously private helper functions have been exposed to help with size computations
    for texture data, these may be useful when preparing image data for consumption by `sg_make_image()`
    and `sg_update_image()`:
      - `int sg_query_row_pitch(sg_pixel_format fmt, int width, int row_align_bytes)`:
        Computes the number of bytes in a texture row for a given pixel format. A 'row' has
        different meanings for uncompressed vs compressed formats: For uncompressed pixel
        formats, a row is a single line of pixels, while for compressed formats, a row is
        a line of 'compression blocks'. `width` is always in pixels.
      - `int sg_query_surface_pitch(sg_pixel_format fmt, int width, int height, int row_align_bytes)`:
        Computes number of bytes in a texture surface (e.g. a single mipmap) for a given
        pixel format. `width` and `height` are always in pixels.

    The `row_align_bytes` parameter is for added flexibility. For image data that goes into
    the `sg_make_image()` or `sg_update_image()` functions this should generally be 1, because these
    functions take tightly packed image data as input no matter what alignment restrictions
    exist in the backend 3D APIs.
- Related issue: https://github.com/floooh/sokol/issues/946, and PR: https://github.com/floooh/sokol/pull/962

#### 03-Jan-2024

- sokol_nuklear.h: `snk_handle_event()` now returns a bool to indicate whether the
  event was handled by Nuklear (this allows an application to skip its own event
  handling if Nuklear already handled the event). Issue link: https://github.com/floooh/sokol/issues/958,
  fixed in PR: https://github.com/floooh/sokol/pull/959. Many thanks to @adamrt for the PR!

#### 02-Jan-2024

Happy New Year! A couple of input-related changes in the sokol_app.h Emscripten backend:

- Mouse and touch events now bubble up to the HTML document instead of being consumed, in some scenarios this
  allows better integration with the surrounding web page. To prevent event bubbling,
  call `sapp_consume_event()` from within the sokol_app.h event callback function.
- **NOTE**: wheel/scroll events behave as before and are always consumed. This prevents
  an ugly "scroll bumping" effect when a wheel event bubbles up on a page where
  scrolling shouldn't be possible.
- The hidden HTML text input field hack for text input on mobile browsers has been
  removed. This idea never really worked across all browsers, and it actually
  interfered with Dear ImGui text input fields because the hidden HTML text field
  generated focus-in/out events which confused the Dear ImGui input handling code.

Those changes fix a couple of problem when trying to integrate sokol_app.h applications
into VSCode webview panels, see: https://marketplace.visualstudio.com/items?itemName=floooh.vscode-kcide

Related PR: https://github.com/floooh/sokol/pull/939

#### 10-Nov-2023

A small change in the sokol_gfx.h GL backend on Windows only:

PR https://github.com/floooh/sokol/pull/839 has been merged, in debug mode this creates
the GL context with WGL_CONTEXT_DEBUG_BIT_ARB. Thanks to @castano for the PR!

#### 06-Nov-2023

A bugfix in the sokol_gfx.h D3D11 backend, and some related cleanup when creating depth-stencil
render target images and resource views:

- fixed: render target images with format SG_PIXELFORMAT_DEPTH_STENCIL triggered a validation
  error because the pixel format capabilities code marked them as non-renderable. Now
  the SG_PIXELFORMAT_DEPTH_STENCIL pixel format is properly reported as renderable.
- the DXGIFormats for SG_PIXELFORMAT_DEPTH_STENCIL images are now as follows:
  - D3D11 texture object: DXGI_FORMAT_R24G8_TYPELESS
  - D3D11 shader-resource-view object: DXGI_FORMAT_R24_UNORM_X8_TYPELESS
  - D3D11 depth-stencil-view object: DXGI_FORMAT_D24_UNORM_S8_UINT

Related PR: https://github.com/floooh/sokol/pull/937

#### 30-Oct-2023

Some sokol_gfx.h backend-specific updates and tweaks (very minor chance that this is breaking if you are injecting textures into the D3D11 backend).

- a new set of public API functions to access the native backend 3D-API resource objects of
  sokol-gfx resource objects:

  ```
  sg_[api]_[type]_info sg_[api]_query_[type]_info(sg_[type])
  ```
  ...where `[api]` is any of `[gl, d3d11, mtl, wgpu]` and `[type]` is any of `[buffer, image, sampler, shader, pipeline, pass]`.

  This is mainly useful when mixing native 3D-API code with sokol-gfx code.

  See issue https://github.com/floooh/sokol/issues/931 for details.

- WebGPU backend: `sg_make_image()` will no longer automatically create a WebGPU texture-view object when injecting a WebGPU texture object, instead
this must now be explicitly provided.

- D3D11 backend: `sg_make_image()` will no longer automatically create a
shader-resource-view object when injecting a D3D11 texture object, and
vice versa, a texture object will no longer be looked up from an injected
shader-resource-view object (e.g. the injection rules are now more straightforward and explicit). See issue https://github.com/floooh/sokol/issues/930 for details.

For the detailed changes, see PR https://github.com/floooh/sokol/pull/932.

#### 27-Oct-2023

Fix broken render-to-mipmap in the sokol_gfx.h GL backend.

There was a subtle bug / "feature gap" lurking in sokol_gfx.h GL backend: trying
to render to any mipmap except the top-level mipmap resulted in a black screen
because of an incomplete-framebuffer error. This is fixed now. The changes in detail:

- creating a texture in the GL backend now sets the GL_TEXTURE_MAX_LEVEL property
  (this is the fix to make everything work)
- the framebuffer completeness check in the GL backend now has more detailed error logging
- in the validation layer, the requirement that a sampler that's used with a
  single-mipmap-texture must use `.mipmap_filter = SG_FILTER_NONE` has been
  relaxed (a later update will remove SG_FILTER_NONE entirely since it's not needed anymore
  and the concept of a "none" mipmap filter only exists in GL and Metal, but not D3D, WebGPU
  and Vulkan)

Ticket: https://github.com/floooh/sokol/issues/923

PR: https://github.com/floooh/sokol/pull/924

There's also a new render-to-mipmap sample which covers to close this 'feature gap':

https://floooh.github.io/sokol-html5/miprender-sapp.html

A couple of similar samples will follow over the next few days
(rendering to texture array layers and 3d texture slices).

#### 26-Oct-2023

- sokol_app.h gl: fix a regression introduced in https://github.com/floooh/sokol/pull/916
  which could select the wrong framebuffer pixel format and break rendering
  on some GL drivers (in my case: an older Intel GPU).

  If you are using the GL backend on Windows, please make sure to upgrade!

#### 23-Oct-2023

- sokol_app.h gl: some further startup optimizations in the WGL code path
  via PR https://github.com/floooh/sokol/pull/916

#### 21-Oct-2023

The major topic of this update is the 'finalized' WebGPU support in sokol_gfx.h and sokol_app.h.

- WebGPU samples are hosted here:

  https://floooh.github.io/sokol-webgpu/

- WebGL2 samples remain hosted here:

  https://floooh.github.io/sokol-html5/

- Please read the following blog post as introduction:

  https://floooh.github.io/2023/10/16/sokol-webgpu.html

- ...and the changelog and updated documentation in the sokol-shdc repository:

  https://github.com/floooh/sokol-tools

- You'll also need to update the sokol-shdc binaries:

  https://github.com/floooh/sokol-tools-bin

- Please also read the following new or updated sections in the embedded   sokol_gfx.h header documentation:

  - `ON SHADER CREATION`
  - `ON SG_IMAGESAMPLETYPE_UNFILTERABLE_FLOAT AND SG_SAMPLERTYPE_NONFILTERING`
  - `WEBGPU CAVEATS`

  Please do this especially when using any of the following texture pixel formats, as you will most likely encounter new validation layer errors:

  - `SG_PIXELFORMAT_R32F`
  - `SG_PIXELFORMAT_RG32F`
  - `SG_PIXELFORMAT_RGBA32F`

- There is a tiny breaking change in the sokol_gfx.h API (only requires action when not using sokol-shdc):

  - the following `sg_sampler_type` enum items have been renamed to better match their WebGPU counterparts:
    - SG_SAMPLERTYPE_SAMPLE => SG_SAMPLERTYPE_FILTERING
    - SG_SAMPLERTYPE_COMPARE => SG_SAMPLERTYPE_COMPARISON

  - the enum `sg_image_sample_type` gained a new item:
    - SG_IMAGESAMPLETYPE_UNFILTERABLE_FLOAT

  - the enum `sg_sampler_type` gained a new item:
    - SG_SAMPLERTYPE_NONFILTERING

- The sokol_gfx.h struct `sg_desc` has two new items:
  - `.wgpu_bindgroups_cache_size` - must be power-of-2, default: 1024
  - `.wgpu_disable_bindgroups_cache` - default: false

- sokol_gfx.h gained the following new public API functions to query per-frame information:
  - `sg_frame_stats sg_query_frame_stats()`
  - `void sg_enable_frame_stats(void)`
  - `void sg_disable_frame_stats(void)`
  - `bool sg_frame_stats_enabled(void)`

  Frame statistics gathering is enabled after startup, but can be temporarily
  disabled and enabled again via `sg_disable_frame_stats()` and `sg_enable_frame_stats`.

- The sokol_gfx.h validation layer has new validation checks in `sg_make_shader()`
  regarding image/sampler pair compatibility (WebGPU is particularly strict about
  this stuff).

- In sokol_app.h, the old wip WebGPU device and swapchain setup code is now implemented
  in pure C code (previously this was a mix of Javascript and C).

- Also note that sokol_app.h currently only supports WebGPU in the Emscripten backend.
  If you want to use sokol_gfx.h with the WebGPU backend in a native scenario, you'll have
  to use a different window system glue library (like GLFW). The sokol-samples directory
  has a handful of examples for using sokol_gfx.h + Dawn + GLFW.

- The following headers have been made compatible with the sokol_gfx.h WebGPU backend
  (mainly by embedding WGSL shader code):
  - sokol_debugtext.h
  - sokol_fontstash.h
  - sokol_gl.h
  - sokol_spine.h
  - sokol_imgui.h (also required some more changes for embedding `unfilterable-float`
    textures, since these now require separate shader and pipeline objects)
  - sokol_nuklear.h (works in WebGPU, but doesn't contain the work from sokol_imgui.h
    to support `unfilterable-float` user textures)

- sokol_gfx_imgui.h gained a new function `sg_imgui_draw_menu()` which renders a
  menu panel to show/hide all debug windows. Previously this had to be done
  outside the header.

- sokol_gfx_imgui.h gained a new 'frame stats' window, which allows to peak into
  sokol_gfx.h frame-rendering internals. This basically visualizes the struct
  `sg_frame_stats` returned by the new sokol_gfx.h function `sg_query_frame_stats()`.

- The sokol-samples repository gained 3 new samples:
  - cubemap-jpeg-sapp.c (load a cubemap from separate JPEG files)
  - cubemaprt-sapp.c (render into cubemap faces - this demo actually existed a while but wasn't "official" so far)
  - drawcallperf-sapp.c (a sample to explore the performance overhead of sg_apply_bindings, sg_apply_uniforms and sg_draw)

#### 03-Oct-2023

- sokol_app.h win/gl: PR https://github.com/floooh/sokol/pull/886 has been merged, this makes
  GL context initialization on Windows slightly more efficient. Many thanks to @dtrebilco!

#### 25-Sep-2023

- The allocator callback functions in all headers that support custom allocators have been renamed
  from `alloc` and `free` to `alloc_fn` and `free_fn`, this is because the symbol `free` is quite
  likely to collide with a preprocessor macro of the same name if the standard C allocator is
  replaced with a custom allocator.

  This is a breaking change only if you've been providing your own allocator functions to
  the sokol headers.

  See issue https://github.com/floooh/sokol/issues/903 and PR https://github.com/floooh/sokol/pull/908
  for details.

#### 23-Sep-2023

- sokol_gfx.h gl: Allow to inject an external GL framebuffer id into the sokol-gfx default
  pass. See PR https://github.com/floooh/sokol/pull/899 and issue https://github.com/floooh/sokol/issues/892
  for details. Many thanks to @danielchasehooper for the discussion and PR!

  Further down the road I want to make the whole topic more flexible while at the same time
  simplifying the sokol-gfx API, see here: https://github.com/floooh/sokol/issues/904

#### 22-Sep-2023

- sokol_gfx.h: Fixed a Metal validation error on Intel Macs when creating textures (Intel Macs
  have unified memory, but don't support textures in shared storage mode). This was a regression
  in the image/sampler split update in mid-July 2023. Fixes issue https://github.com/floooh/sokol/issues/905
  via PR https://github.com/floooh/sokol/pull/907.

#### 19-Sep-2023

- sokol_fetch.h: fixed a minor issue where a request that was cancelled before it was dispatched
  had an incomplete response state set in the response callback (the `finished`, `failed` and
  `error_code` fields were not set). This fixes issue https://github.com/floooh/sokol/issues/882
  via PR https://github.com/floooh/sokol/pull/898

#### 18-Sep-2023

- PR https://github.com/floooh/sokol/pull/893 has been merged, this fixes a minor issue
  in the GL backend when using an injected texture as framebuffer attachment.
- Issue https://github.com/floooh/sokol/issues/884 has been fixed via PR https://github.com/floooh/sokol/pull/894,
  this adds missing error code paths in the Metal backend when Metal object creation fails.
- Clarified `sapp_run()` behaviour in the sokol_app.h documentation header (search for `OPTIONAL: DON'T HIJACK main()`)
- sokol_args.h now fully supports "key-only args", see issue https://github.com/floooh/sokol/issues/876 for details,
  fixed via PR https://github.com/floooh/sokol/pull/896

#### 17-Sep-2023

- The sokol-gfx Metal backend now adds debug labels to Metal resource objects and
  also passes through the `sg_push/pop_debug_group()` calls. If you use the push/pop
  debug group calls, please be aware of the following limitations:

  - a push inside a render pass must have an associated pop inside the same render pass
  - a push outside any render pass must have an associated pop outside any render pass
  - Metal will ignore any push/pop calls outside render passes (this is because in Metal
    these are MTLCommandEncoder methods)

  Associated issue: https://github.com/floooh/sokol/issues/889, and PR: https://github.com/floooh/sokol/pull/890.

#### 09-Sep-2023

- a small PR has been merged which fixes a redundant glBindFramebuffer() in the GLES3 backend
  in `sg_end_pass()` (see: https://github.com/floooh/sokol/pull/878), many thanks to @danielchasehooper
  for catching that issue!
- sokol_imgui.h has been fixed for cimgui 1.89.9 (see https://github.com/floooh/sokol/issues/879)

#### 28-Aug-2023

**sokol_gfx.h metal**: A new attempt at fixing a rare Metal validation layer
error about MTKView swapchain resource lifetimes. See PR https://github.com/floooh/sokol/pull/873
for details.

#### 26-Jul-2023

**sokol_nuklear.h**: The same image+sampler support has been added as in sokol_imgui.h
three days ago:

- a new object type `snk_image_t` which wraps a sokol-gfx image and sampler
  under a common handle
- new functions:
  - snk_make_image()
  - snk_destroy_image()
  - snk_query_image_desc()
  - snk_image_from_nkhandle()
- the function snk_nkhandle() now takes an snk_image_t handle instead of an sg_image handle
- the nuklear.h header needs to be included before the declaration (not just the implementation),
  this was already required before, but now you get a proper error message if the include is missing
- the 'standard' logging- and error-reporting callback has been added as in the other sokol headers
  (don't forget to add a logging callback in snk_setup(), otherwise sokol-nuklear will be silent)
- since sokol-nuklear now needs to allocate memory, an allocator can now be provided to the
  snk_setup() call (otherwise malloc/free will be used)

Please also read the new documentation section `ON USER-PROVIDED IMAGES AND SAMPLERS`
in sokol_nuklear.h, and also check out the (rewritten) sample:

https://floooh.github.io/sokol-html5/nuklear-images-sapp.html

Associated PR: https://github.com/floooh/sokol/pull/862

#### 23-Jul-2023

**sokol_imgui.h**: Add proper support for injecting user-provided sokol-gfx
images and samplers into Dear ImGui UIs. With the introduction of separate
sampler objects in sokol_gfx.h there's a temporary feature regression in
sokol_imgui.h and sokol_nuklear.h in that user provided images had to use a
shared sampler that's hardwired into the respective headers. This update fixes
this problem for sokol_imgui.h, with a similar fix for sokol_nuklear.h coming
up next.

The sokol_imgui.h changes in detail are:

- a new object type `simgui_image_t` which wraps a sokol-gfx image and sampler
  object under a common handle
- two new function `simgui_make_image()` and `simgui_destroy_image()` to
  create and destroy such a new `simgui_image_t` object.
- the existing function `simgui_imtextureid()` has been changed to take
  an `simgui_image_t`
- sokol_imgui.h now also uses the same error-handling and logging callback
  as the other sokol headers (this was needed because creating an `simgui_image_t`
  object may fail because the object pool is exhausted) - don't forget
  to provide a logging callback (for instance via sokol_log.h), otherwise
  sokol_imgui.h will be entirely silent in case of errors.

Please also read the new documentation section `ON USER-PROVIDED IMAGES AND SAMPLERS`
in sokol_imgui.h, and also check out the new sample:

https://floooh.github.io/sokol-html5/imgui-images-sapp.html

Associated PR: https://github.com/floooh/sokol/pull/861

#### 16-Jul-2023

**BREAKING CHANGES**

The main topic of this update is to separate sampler state from image state in
sokol_gfx.h which became possible after GLES2 support had been removed from
sokol_gfx.h.

This also causes some 'collateral changes' in shader authoring and
other sokol headers, but there was opportunity to fill a few feature gaps
in sokol_gfx.h as well:

- it's now possible to sample depth textures in shaders both with regular
  samplers, and with 'comparison samplers' (which is mainly useful for shadow mapping)
- it's now possible to create render passes without color attachments for
  'depth-only' rendering

See the new [shadows-depthtex-sapp](https://floooh.github.io/sokol-html5/shadows-depthtex-sapp.html) sample which demonstrates both features.

> NOTE: all related projects have a git tag `pre-separate-samplers` in case you are not ready yet to make the switch

> NOTE 2: if you use sokol-gfx with the sokol-shdc shader compiler, you'll also need
> to update the sokol-shdc binaries from https://github.com/floooh/sokol-tools-bin

##### **sokol_gfx.h**

- texture sampler state has been removed from `sg_image_desc`, instead you now
  need to create separate sampler objects:

    ```c
    sg_sampler smp = sg_make_sampler(&(sg_sampler_desc){
        .min_filter = SG_FILTER_LINEAR,
        .mag_filter = SG_FILTER_LINEAR,
        .wrap_u = SG_WRAP_CLAMP_TO_EDGE,
        .wrap_v = SG_WRAP_CLAMP_TO_EDGE
    });
    ```

- texture filtering is now described by 3 separate filters:
    - min_filter = SG_FILTER_NEAREST | SG_FILTER_LINEAR
    - mag_filter = SG_FILTER_NEAREST | SG_FILTER_LINEAR
    - mipmap_filter = SG_FILTER_NONE | SG_FILTER_NEAREST | SG_FILTER_LINEAR

  ...this basically switches from the esoteric GL convention to a convention
  that's used by all other 3D APIs. There's still a limitation that's caused by
  GL though: a sampler which is going to be used with an image that has a
  `mipmap_count = 1` requires that `.mipmap_filter = SG_FILTER_NONE`.

- another new sampler state in `sg_sampler_desc` is `sg_compare_func compare;`,
  this allows to create 'comparison samplers' for shadow mapping

- when calling `sg_apply_bindings()` the struct `sg_bindings` now has changed
  to also include sampler objects, note that there is no 1:1 relationship
  between images and samplers required:

    ```c
    sg_apply_bindings(&(sg_bindings){
        .vertex_buffers[0] = vbuf,
        .fs = {
            .images = {
                [SLOT_tex0] = img0,
                [SLOT_tex1] = img1,
                [SLOT_tex2] = img2,
            },
            .samplers[SLOT_smp] = smp,
        }
    });
    ```

- if you use sokol-shdc, you need to rewrite your shaders from 'OpenGL GLSL style' (with
  combined image samplers) to 'Vulkan GLSL style' (with separate textures and samplers):

  E.g. the old GL-style shader with combined image samplers:

  ```glsl
  uniform sampler2D tex;

  void main() {
      frag_color = texture(tex, uv);
  }
  ```
  ...now needs to look like this:

  ```glsl
  uniform texture2D tex;
  uniform sampler smp;

  void main() {
      frag_color = texture(sampler2D(tex, smp), uv);
  }
  ```

  sokol-shdc will now throw an error if it encounters an 'old' shader using combined
  image-samplers, this helps you to catch all places where a rewrite to separate
  texture and sampler objects is required.

- If you *don't* use sokol-shdc and instead provide your own backend-specific
  shaders, you need to provide more shader interface reflection info about the texture
  and sampler usage in a shader when calling `sg_make_shader`.
  Please see the new documentation block `ON SHADER CREATION` in sokol_gfx.h for more details!

  Also refer to the updated 3D-backend-specific samples here:

  - for GL: https://github.com/floooh/sokol-samples/tree/master/glfw
  - for GLES3: https://github.com/floooh/sokol-samples/tree/master/html5
  - for D3D11: https://github.com/floooh/sokol-samples/tree/master/d3d11
  - for Metal: https://github.com/floooh/sokol-samples/tree/master/metal

- it's now possible to create `sg_pass` objects without color attachments to
  enable depth-only rendering, see the new sample [shadows-depthtex-sapp](https://floooh.github.io/sokol-html5/shadows-depthtex-sapp.html) for details,
  specifically be aware of the caveat that a depth-only-compatible `sg_pipeline` object
  needs to 'deactivate' the first color target by setting its pixel format
  to `NONE`:

  ```c
  sg_pipeline pip = sg_make_pipeline(&(sg_pipeline_desc){
      ...
      .colors[0].pixel_format = SG_PIXELFORMAT_NONE,
      ...
  });
  ```

- the following struct names have been changed to be more in line with related
  struct names, this also makes those names similar to WebGPU types:

    - `sg_buffer_layout_desc` => `sg_vertex_buffer_layout_state`
    - `sg_vertex_attr_desc` => `sg_vertex_attr_state`
    - `sg_layout_desc` => `sg_vertex_layout_state`
    - `sg_color_state` => `sg_color_target_state`

- bugfixes and under-the-hood changes
    - `sg_begin_pass()` used the wrong framebuffer size when rendering to a mip-level != 0
    - the Metal backend code started to use the `if (@available(...))` statement
      to check for runtime-availability of macOS/iOS API features
    - **NOTE:** this change (`if (@available(...))`) caused linking problems in
      the Zig and Rust bindings on GH Actions (missing symbol
      `___isPlatformVersionAtLeast`) which I could not reproduce locally on my
      M1 Mac. On Zig this could be fixed by moving to the latest zig-0.11.0-dev
      version, but for Rust this still needs to be fixed).
    - on macOS the Metal backend now creates resources in Shared resource storage mode if
      supported by the device
    - on iOS the Metal backend now supports clamp-to-border-color if possible (depends on
      iOS version and GPU family)

##### **sokol_gl.h**

- The function `sgl_texture(sg_image img)` has been changed to accept a sampler
  object to `sgl_texture(sg_image img, sg_sampler smp)`. Passing an invalid image handle
  will use the builtin default (white) texture, and passing an invalid sampler
  handle will use the builtin default sampler.

##### **sokol_shape.h**

- Some sokol-shape functions have been renamed to match renamed structs in sokol-gfx:

    - `sshape_buffer_layout_desc()` => `sshape_vertex_buffer_layout_state()`
    - `sshape_position_attr_desc()` => `sshape_position_vertex_attr_state()`
    - `sshape_normal_attr_desc()` => `sshape_normal_vertex_attr_state()`
    - `sshape_texcoord_attr_desc()` => `sshape_texcoord_vertex_attr_state()`
    - `sshape_color_attr_desc()` => `sshape_color_vertex_attr_state()`

##### **sokol_spine.h**

- A sokol-spine atlas object now allocates both an `sg_image` and `sg_sampler` handle
  and expects the user code to initialize those handles to complete image and
  sampler objects. Check the updated sokol-spine samples here for more details:

  https://github.com/floooh/sokol-samples/tree/master/sapp

##### **sokol_imgui.h**

- sokol_imgui.h has a new public function to create an ImTextureID handle from
  an `sg_image` handle which can be used like this:

    ```c
    ImTextureID tex_id = simgui_imtextureid(img);
    ```

  Note that sokol-imgui currently doesn't currently allow to pass user-provided `sg_sampler`
  object with the user-provided image.

##### **sokol_nuklear.h**

- similar to sokol_imgui.h, there's a new public function `snk_nkhandle()`
  which creates a Nuklear handle from a sokol-gfx image handle which can be
  used like this to create a Nuklear image handle:

    ```c
    nk_image nki = nk_image_handle(snk_nkhandle(img));
    ```

  As with sokol_imgui.h, it's currently not possible to pass a user-provided `sg_sampler`
  object with the image.


#### 20-May-2023

Some minor event-related cleanup in sokol_app.h and a touchscreen fix in sokol_imgui.h

- in the event `SAPP_EVENTTYPE_FILESDROPPED`:
    - the `sapp_event.modifier` field now contains the active modifier keys
      at the time of the file drop operations on the platforms macOS, Emscripten
      and Win32 (on Linux I haven't figured out how this might work with the
      Xlib API)
    - on macOS, the `sapp_event.mouse_x/y` fields now contain the window-relative
      mouse position where the drop happened (this already worked as expected on
      the other desktop platforms)
    - on macOS and Linux, the `sapp_event.mouse_dx/dy` fields are now set to zero
      (this already was the case on Emscripten and Win32)
- in the events `SAPP_EVENTTYPE_MOUSE_ENTER` and `SAPP_EVENTTYPE_MOUSE_LEAVE`:
    - the `sapp_event.mouse_dx/dy` fields are now set to zero, previously this
      could be a very big value on some desktop platforms

Many thanks to @castano for the initial PR (https://github.com/floooh/sokol/pull/830)!

- In sokol_imgui.h, the new io.AddMouseSourceEvent() function in Dear ImGui 1.89.5
  is called to differentiate between mouse- and touch-events, this makes ui tabs
  work with a single tap (previously a double-tap on the tab was needed). The code
  won't break if the ImGui version is older (in this case the function simply isn't called)


#### 19-May-2023

**BREAKING CHANGES**_ in sokol_gfx.h: Render passes are now more 'harmonized'
with Metal and WebGPU by exposing a 'store action', and making MSAA resolve attachments
explicit. The changes in detail:

  - A new documentation section `ON RENDER PASSES` has been added to sokol_gfx.h, this
    gives a much more detailed overview of the new render pass behaviour than this
    changelog, please make sure to give it a read - especially when you are using
    MSAA offscreen render passes in your code.
  - `sg_action` has been renamed to `sg_load_action`.
  - A new enum `sg_store_action` has been added.
  - In `sg_pass_action`:
    - `.action` has been renamed to `.load_action`.
    - `.value` has been renamed to `.clear_value`.
    - A new field `.store_action` has been added.
  - An `sg_image` object with a sample count > 1 no longer contains a second implicit
    texture for the msaa-resolve operation.
  - When creating a pass object, there's now an array of `sg_image` objects
    called `resolve_attachments[]`. When a resolve attachment image is set, the
    color attachment at the same slot index must be an image with a sample count >
    1, and an 'msaa-resolve' operation from the color attachment into the
    resolve attachment will take place in `sg_end_pass()`.
  - Pass attachments are now more flexible (there were a couple of gaps where specific
    image types were not allowed as pass attachments, especially for the depth-stencil-
    attachment - but this hadn't actually been checked by the validation layer).
  - Some gaps in the validation layer around images and passes have been tightened up,
    those usually don't work in one backend or another, but have been ignored so far
    in the validation layer, mainly:
    - MSAA images must have num_mipmaps = 1.
    - 3D images cannot have a sample_count > 1.
    - 3D images cannot have depth or depth-stencil image formats.
    - It's not allowed to bind MSAA images as texture.
    - It's not allowed to bind depth or depth-stencil images as texture.
    - (I'll see if I can relax some of those restrictions after the WebGPU backend release)
  - **A lot** of new tests have been added to cover validation layer checks when creating
    image and pass objects.

  Next up: WebGPU!

#### 30-Apr-2023

GLES2/WebGL1 support has been removed from the sokol headers (now that
  all browsers support WebGL2, and WebGPU is around the corner I feel like it's finally
  time to ditch GLES2.

  This is a breaking API change in sokol_gfx.h and sokol_app.h.

  Common changes across all headers:
  - (breaking change) the `SOKOL_GLES2` config define is no longer accepted and will cause a compile error
    (use `SOKOL_GLES3` instead)
  - (breaking change) on Emscripten use the linker option `-s USE_WEBGL2=1`
  - any embedded GLES shaders have been updated from glsl100 to glsl300es (but glsl100 shaders
    still work fine with the GLES3 backend)

  Changes in sokol_gfx.h:
  - (breaking change) the following `sg_features` members have been removed (because those features
    are no longer optional, but guaranteed across all backends):
      - `sg_features.instancing`
      - `sg_features.multiple_render_targets`
      - `sg_features.msaa_render_targets`
      - `sg_features.imagetype_3d`
      - `sg_features.imagetype_array`
  - (breaking change) the struct `sg_gl_context_desc` and its embedded instance `sg_desc.gl` have been removed
  - `sg_image` objects with `SG_PIXELFORMAT_DEPTH` or `SG_PIXELFORMAT_DEPTH_STENCIL` with
    a `sample_count == 1` are now regular textures in the GL backend (this is not true
    for MSAA depth textures unfortunately, those are still GL render buffer objects)
  - in the GL backend, `SG_PIXELFORMAT_DEPTH` now resolves to `GL_DEPTH_COMPONENT32F` (same
    as in the other backends), previously it was `GL_DEPTH_COMPONENT16`
  - in `sg_begin_pass()`, the GL backend now only uses the new `glClearBuffer*` functions, the
    old GLES2 clear functions have been removed
  - in `sg_end_pass()`, the GLES3 backend now invalidates MSAA render buffers after they have
    been resolved (via `glInvalidateFramebuffer`) - more control over this will come soon-ish
    when this ticket is implemented: https://github.com/floooh/sokol/issues/816
  - the instanced rendering functions are no longer wrapped in C macros in the GL backend

  Changes in sokol_app.h:
  - (breaking) the config item `sapp_desc.gl_force_gles2` has been removed
  - (breaking) the function `sapp_gles2()` has been removed
  - any fallback logic from GLES3 to GLES2 has been removed (in the Emscripten, Android and
    iOS backends)

- **20-Feb-2023**: sokol_gfx.h has a new set of functions to get a 'best-effort'
  desc struct with the creation parameters of a specific resource object:

    ```c
    sg_buffer_desc sg_query_buffer_desc(sg_buffer buf);
    sg_image_desc sg_query_image_desc(sg_image img);
    sg_shader_desc sg_query_shader_desc(sg_shader shd);
    sg_pipeline_desc sg_query_pipeline_desc(sg_pipeline pip);
    sg_pass_desc sg_query_pass_desc(sg_pass pass);
    ```

  The returned structs will *not* be an exact copy of the desc struct that
  was used for creation the resource object, instead:

    - references to external data (like buffer and image content or
      shader sources) will be zeroed
    - any attributes that have not been kept around internally after
      creation will be zeroed (the ```sg_shader_desc``` struct is most
      affected by this, the other structs are fairly complete).

  Calling the functions with an invalid or dangling resource handle
  will return a completely zeroed struct (thus it may make sense
  to first check the resource state via ```sg_query_*_state()```)

  Nevertheless, those functions may be useful to get a partially filled out
  'creation blueprint' for creating similar resources without the need
  to keep and pass around the original desc structs.

  >MINOR BREAKING CHANGE: the struct members ```sg_image_info.width``` and
  ```sg_image_info.height``` have been removed, this information is now
  returned by ```sg_query_image_desc()```.

  PR: https://github.com/floooh/sokol/pull/796, fixes: https://github.com/floooh/sokol/issues/568

- **17-Feb-2023**: sokol_app.h on macOS now has a proper fix for the problem
  that macOS doesn't send key-up events while the Cmd key is held down.
  Previously this was handled through a workaround of immediately sending a
  key-up event after its key-down event if the Cmd key is currently held down
  to prevent a 'stuck key'. The proper fix is now to install an "event monitor"
  callback (many thanks to GLFW for finding and implementing the solution).
  Unfortunately there's no such solution for the Emscripten code path, which
  also don't send a key-up event while Cmd is pressed on macOS (the workaround
  there to send a key-up event right on key-down while Cmd is held down to
  prevent a stuck key is still in place) For more details, see:
  https://github.com/floooh/sokol/issues/794

- **15-Feb-2023**: A fix in the sokol_gfx.h GL backend: due to a bug in the
  state cache, the GL backend could only bind a total of
  SG_MAX_SHADERSTAGE_IMAGES (= 12) when it actually should be twice that amount
  (12 per shader stage). Note however that the total amount of texture bindings
  is still internally limited by the GL_MAX_COMBINED_TEXTURE_IMAGE_UNITS
  runtime variable (~~currently this is not exposed in sg_limits though~~). Many
  thanks to @allcreater for PR https://github.com/floooh/sokol/pull/787.
  PS: sg_limits now exposes GL_MAX_COMBINED_TEXTURE_IMAGE_UNITS as
  ```sg_limits.gl_max_combined_texture_image_units```, and the
  value can also be inspected via the debug UI in sokol_gfx_imgui.h.

- **13-Feb-2023**: The way logging works has been completely revamped in
  the sokol headers. UWP support has been removed from sokol_audio.h
  and sokol_app.h (this also means that the sokol headers no longer contain
  any C++ code).

  **REQUIRED ACTION**: Since the sokol headers are now completely silent
  without a logging callback (explanation below), it is highly recommended
  to use the standard logging callback provided by the new header ```sokol_log.h```.
  For instance for sokol_gfx.h it looks like this:

    ```c
    #include "sokol_log.h"
    //...
        sg_setup(&(sg_desc){
            //...
            .logger.func = slog_func,
        });
    ```

  All sokol samples have been updated to use sokol_log.h for logging.

  The former logging callback is now a combined
  logging- and error-reporting callback, and more information is available
  to the logging function:
    - a 'tag string' which identifies the sokol headers, this string
      is identical with the API prefix (e.g. "sg" for sokol_gfx.h,
      "sapp" for sokol_app.h etc...)
    - a numeric log level: 0=panic, 1=error, 2=warning, 3=info
    - a numeric 'log item id' (think of it as error code, but since
      not only errors are reported I called it a log item id)
    - a human readable error message
    - a source file line number where the log item was reported
    - the file path of the sokol header

  Log level ```panic``` is special in that it terminates execution inside
  the log function. When a sokol header issues a panic log message, it means
  that the problem is so big that execution can not continue. By default,
  the sokol headers and the standard log function in sokol_log.h call
  ```abort()``` when a panic log message is issued.

  In debug mode (NDEBUG not defined, or SOKOL_DEBUG defined), a log message
  (in this case from sokol_spine.h) will look like this:

  ```
  [sspine][error][id:12] /Users/floh/projects/sokol/util/sokol_spine.h:3472:0:
      SKELETON_DESC_NO_ATLAS: no atlas object provided in sspine_skeleton_desc.atlas
  ```
  The information can be 'parsed' like this:
    - ```[sspine]```: it's a message from sokol_spine.h
    - ```[error]```: it's an error
    - ```[id:12]```: the numeric log item id (associated with ```SKELETON_DESC_NO_ATLAS``` below)
    - source file path and line number in a compiler-specific format - in some IDEs and terminals
      this is a clickable link
    - the line below is the human readable log item id and message

  In release mode (NDEBUG is defined and SOKOL_DEBUG is not defined), log messages
  are drastically reduced (the reason is to not bloat the executable with all the extra string data):

  ```
  [sspine][error][id:12][line:3472]
  ```
  ...this reduced information still gives all the necessary information to identify the location and type of error.

  A custom logging function must adhere to a few rules:

    - must be re-entrant because it might be called from different threads
    - must treat **all** provided string pointers as optional (can be null)
    - don't store the string pointers, copy the string data instead
    - must not return for log level panic

  A new header ```sokol_log.h``` has been added to provide a standard logging callback implementation
  which provides logging output on all platforms to stderr and/or platform specific logging
  facilities. ```sokol_log.h``` only uses fputs() and platform specific logging function instead
  of fprintf() to preserve some executable size.

  **QUESTION**: Why are the sokol headers now silent, unless a logging callback is installed?
  This is mainly because a standard logging function which does something meaningful on all
  platforms (including Windows and Android) isn't trivial. E.g. printing to stderr is not
  enough. It's better to move that stuff into a centralized place in a separate header,
  but since the core sokol headers must not (statically) depend on other sokol headers
  the only solution that made sense was to provide a standard logging function which must
  be 'registered' as a callback.

- **26-Jan-2023**: Work on SRGB support in sokol_gfx.h has started, but
  this requires more effort to be really usable. For now, only a new
  pixel format has been added: SG_PIXELFORMAT_SRGB8A8 (see https://github.com/floooh/sokol/pull/758,
  many thanks to @allcreater). The sokol-gfx GL backend has a temporary
  workaround to align behaviour with D3D11 and Metal: automatic SRGB conversion
  is enabled for offscreen render passes, but disabled for the default
  framebuffer. A proper fix will require separate work on sokol_app.h to
  support an SRGB default framebuffer and communicate to sokol-gfx
  whether the default framebuffer is SRGB enabled or not.

- **24-Jan-2023**: sokol_gfx.h Metal: A minor inconsistency has been fixed in
  the validation layer and an assert for the function ```sg_apply_uniforms()```
  which checks the size of the incoming data against the uniform block size.
  The validation layer and Metal backend did a ```<=``` test while the D3D11
  and GL backends checked for an exact size match. Both the validation layer
  and the Metal backend now also check for an exact match. Thanks to @nmr8acme
  for noticing the issue and providing a PR! (https://github.com/floooh/sokol/pull/776)

- **23-Jan-2023**: A couple more sokol_audio.h updates:
  - an AAudio backend has been added for Android, and made the default. This
    means you now need to link with ```aaudio``` instead of ```OpenSLES``` when
    using sokol_audio.h on Android. The OpenSLES backend code still exists (for
    now), but must be explicitly selected by compiling the sokol_audio.h
    implementation with the define ```SAUDIO_ANDROID_SLES``` (e.g. there is
    no runtime fallback from AAudio to OpenSLES). AAudio is fully supported
    since Android 8.1. Many thanks to @oviano for the initial AAudio PR
    (https://github.com/floooh/sokol/pull/484)
  - in the WebAudio backend, WebAudio is now properly activated on the first
    input action again on Chrome for Android (at some point activating WebAudio
    via a ```touchstart``` event stopped working and had to be moved to the
    ```touchend``` event, see https://github.com/floooh/sokol/issues/701)
  - audio backend initialization on iOS and macOS is now a bit more fault-tolerant,
    errors during initialization now properly set sokol_audio.h to 'silent mode'
    instead of asserting (or in release mode ignoring the error)
  - ...and some minor general code cleanup things in sokol_audio.h: backend-specific
    functions now generally have a matching prefix (like ```_saudio_alsa_...()```)
    for better searchability

- **16-Jan-2023**:
  - sokol_audio.h android: https://github.com/floooh/sokol/pull/747 has been merged
    which adds a couple more error checks at OpenSLES startup.
  - sokol_gfx.h: support for half-float vertex formats has been added via
    PR https://github.com/floooh/sokol/pull/745
  - sokol_imgui.h: fixes for Dear ImGui 1.89 deprecations (via PR https://github.com/floooh/sokol/pull/761)

- **15-Jan-2023**: two bugfixes in sokol_app.h and sokol_gfx.h:
  - sokol_app.h x11: Mouse button events now always return valid mouse
    coordinates, also when no mouse movement happened yet
    (fixes https://github.com/floooh/sokol/issues/770)
  - sokol_gfx.h gl: The GL context is now configured with
    GL_UNPACK_ALIGNMENT = 1, this should bring texture creation and updating
    behaviour in line with the other backends for tightly packed texture
    data that doesn't have a row-pitch with a multiple of 4
    (fixes https://github.com/floooh/sokol/issues/767)

- **14-Jan-2023**: sokol_app.h x11: a drag'n'drop related bugfix, the
  XdndFinished reply event was sent with the wrong window handle which
  confused some apps where the drag operation originated
  (see https://github.com/floooh/sokol/pull/765#issuecomment-1382750611)

- **16-Dec-2022**: In the sokol_gfx.h Metal backend: A fix for a Metal
  validation layer error which I just discovered yesterday (seems to be new in
  macOS 13). When the validation layer is active, and the application window
  becomes fully obscured, the validation layer throws an error after a short
  time (for details see: https://github.com/floooh/sokol/issues/762).
  The reason appears to be that sokol_gfx.h creates a command buffer with
  'unretained references' (e.g. the command buffer doesn't manage the
  lifetime of resources used by the commands stored in the buffer). This
  seems to clash with MTKView's and/or CAMetalLayer's expectations. I fixed
  this now by creating a second command buffer with 'retained references',
  which only holds the ```presentDrawable``` command. That way, regular
  draw commands don't have the refcounting overhead (because they're stored
  in an unretained-references cmdbuffer), while the drawable surface is
  still properly lifetime managed (because it's used in a separate command
  buffer with retained references).

- **15-Dec-2022**: A small but important update in sokol_imgui.h which fixes
  touch input handling on mobile devices. Many thanks to GitHub user @Xadiant
  for the bug investigation and [PR](https://github.com/floooh/sokol/pull/760).

- **25-Nov-2022**: Some code cleanup around resource creation and destruction in sokol_gfx.h:
    - It's now safe to call the destroy, uninit and dealloc functions in any
      resource state, in general, the functions will do the right thing without
      assertions getting in the way (there are however new log warnings in some
      cases though, such as attempting to call an ```sg_dealloc_*()``` function on
      a resource object that's not in ALLOC state)
    - A related **minor breaking change**: the ```sg_uninit_*()``` functions now return
      void instead of bool, this is because ```sg_dealloc_*()``` no longer asserts
      when called in the wrong resource state
    - Related internal code cleanup in the backend-agnostic resource creation
      and cleanup code, better or more consistent function names, etc...
    - The validation layer can now be disabled in debug mode with a runtime
      flag during setup: ```sg_desc.disable_validation```. This is mainly useful
      for test code.
    - Creating a pass object with invalid image objects now no longer asserts,
      but instead results in a pass object in FAILED state. In debug mode,
      the validation layer will still stop at this problem though (it's mostly
      an 'undefined API behaviour' fix in release mode).
    - Calling ```sg_shutdown()``` with existing resources in ALLOC state will
      no longer print a log message about an 'active context mismatch'.
    - A new header documentation blurb about the two-step resource creation
      and destruction functions (search for RESOURCE CREATION AND DESTRUCTION IN DETAIL)

- **16-Nov-2022**: Render layer support has been added to sokol_debugtext.h,
  same general changes as in sokol_gl.h with two new functions:
  sdtx_layer(layer_id) to select the layer to record text into, and
  sdtx_draw_layer(layer_id) to draw the recorded text in that layer inside a
  sokol-gfx render pass. The new sample [debugtext-layers-sapp](https://floooh.github.io/sokol-html5/debugtext-layers-sapp) demonstrates the feature together with
  sokol-gl.


- **11-Nov-2022**: sokol_gl.h has 2 new public API functions which enable
  layered rendering: sgl_layer(), sgl_draw_layer() (technically it's three
  functions: there's also sgl_context_draw_layer(), but that's just a variant of
  sgl_draw_layer()). This allows to 'interleave' sokol-gl rendering
  with other render operations. The [spine-layers-sapp](https://floooh.github.io/sokol-html5/spine-layers-sapp.html)
  sample has been updated to use multiple sokol-gl layers.

- **09-Nov-2022**: sokol_gfx.h now allows to add 'commit listeners', these
  are callback functions which are called from inside sg_commit(). This is
  mainly useful for libraries which build on top of sokol-gfx to be notified
  about the start/end point of a frame, which in turn may simplify the public
  API, or the internal implementation, because the library no longer needs to
  'guess' when a new frame starts.

  For more details, search for 'COMMIT LISTENERS' in the sokol_gfx.h header.

  This also results in a minor breaking change in sokol_spine.h: The function
  ```sspine_new_frame()``` has been removed and replaced with an internal commit
  listener.

  Likewise, sokol_gl.h now uses a commit listener in the implementation, but
  without changing the public API (the feature will be important for an upcoming
  sokol-gl feature to support rendering layers, and for this a 'new-frame-function'
  would have been needed).

- **05-Nov-2022** A breaking change in sokol_fetch.h, and a minor change in
  sokol_app.h which should only break for very few users:
  - An ```sfetch_range_t``` ptr/size pair struct has been added to sokol_fetch.h,
    and discrete ptr/size pairs have been replaced with sfetch_range_t
    items. This affects the structs ```sfetch_request_t``` and ```sfetch_response_t```,
    and the function ```sfetch_bind_buffer()```.
  - The required changes in ```sfetch_response_t``` might be a bit non-obviois: To
    access the fetched data, previous ```.buffer_ptr``` and ```.fetched_size```
    was used. The fetched data is now accessible through an ```sfetch_range_t data```
    item (```data.ptr``` and ```data.size```). The old ```.fetched_offset``` item
    has been renamed to ```.data_offset``` to better conform with the new naming.
  - The last two occurrences of discrete ptr/size pairs in sokol_app.h now have also
    been replaced with ```sapp_range_t``` items, this only affects the structs
    ```sapp_html5_fetch_request``` and ```sapp_html5_fetch_response```.

- **03-Nov-2022** The language bindings generation has been updated for Zig 0.10.0,
  and clang-14 (there was a minor change in the JSON ast-dump format).
  Many thanks to GitHub user @kcbanner for the Zig PR!

- **02-Nov-2022** A new header sokol_spine.h (in the util dir), this is a
  renderer and 'handle wrapper' around the spine-c runtime (Spine is a popular 2D
  character anim system: http://esotericsoftware.com/). This turned out a much bigger
  rabbit-hole than I initially expected, but the effort is justified by being a
  experimentation testbed for a couple of things I want to add to other sokol
  headers (for instance cleaned up handle pool code, a new logging- and error-reporting
  system, render layers which will be useful for sokol_gl.h and sokol_debugtext.h).

- **22-Oct-2022** All sokol headers now allow to override logging with a
  callback function (installed in the setup call) instead of defining a SOKOL_LOG
  macro. Overriding SOKOL_LOG still works as default fallback, but this is no
  longer documented, consider this deprecated. Many thanks to GitHub user
  @Manuzor for the PR (see https://github.com/floooh/sokol/pull/721 for details)

- **21-Oct-2022** RGB9E5 pixel format support in sokol_gfx.h and a GLES2 related
  bugfix in the sokol_app.h Android backend:
  - sokol_gfx.h now supports RGB9E5 textures (3*9 bit RGB + 5 bit shared exponent),
    this works in all backends except GLES2 and WebGL1 (use ```sg_query_pixelformat()```
    to check for runtime support). Many thanks to GitHub user @allcreater for the PR!
  - a bugfix in the sokol_app.h Android backend: when forcing a GLES2 context via
    sapp_desc.gl_force_gles2, the Android backend correctly created a GLES2 context,
    but then didn't communicate this through the function ```sapp_gles2()``` (which
    still returned false in this case). This caused the sokol_gfx.h GL backend to
    use the GLES3 code path instead GLES2 (which surprisingly seemed to have worked
    fine, at least for the sokol samples which force GLES2).

- **19-Oct-2022** Some fixes in the embedded Javascript code blocks (via EM_JS)
  in sokol_app.h, sokol_args.h, sokol_audio.h and sokol_fetch.h:
  - the JS code has been 'modernized' (e.g. const and let instead of var,
    ```() => { ... }``` instead of ```function () { ... }``` for callbacks)
  - false positives in the Closure static analysis have been suppressed
    via inline hints

- **16-Oct-2022** The Odin bindings generator and the generated bindings have
  been simplified (the Odin binding now don't have separate wrapper functions).
  Requires the latest Odin release. Also note: On M1 Macs I'm currently seeing
  what looks like an ABI problem (in functions which pass color values to the C
  side as uint8_t, the colors come out wrong). This also happened with the
  previous binding version, so it looks like a regression in Odin. Might be
  related to this recent bugfix (which I haven't tested yet):
  https://github.com/odin-lang/Odin/issues/2121 Many thanks to @thePHTest for the
  PR! (https://github.com/floooh/sokol/pull/719)

- **15-Oct-2022**
    - fixes for Emscripten 3.1.24: the sokol headers now use the new
    **EM_JS_DEPS()** macro to declare 'indirect dependencies on JS library functions'.
    This is a (much more robust) follow-up fix to the Emscripten related fixes from 10-Sep-2022.
    The new Emscripten SDK also displays a couple of Javascript "static analyzer" warnings
    by the Closure compiler (used in release mode to optimize and minify the generated
    JS code). I fixed a couple of those warnings, but some warnings persist (all of them
    false positives). Not sure yet if these can be fixed or need to be suppressed, but
    that's for another time.
    - the webkitAudioContext() fallback in sokol_audio.h's Emscripten backend
    has been removed (only AudioContext is supported now), the fallback also
    triggered a Closure warning, so it probably never worked as intended anyway.
    - I also had to undo an older workaround in sokol_app.h on iOS (https://github.com/floooh/sokol/issues/645)
    because this is now triggering a Metal validation layer error (https://github.com/floooh/sokol/issues/726).
    The original case is no longer reproducible, so undoing the old workaround seems to
    be a quick fix. Eventually I want to get rid of MTKView though, and go down to
    CAMetalLayer.

- **08-Oct-2022** sokol_app.h Android backend: the ```sapp_touchpoint``` struct
  now has a new item ```sapp_android_tooltype android_tooltype;```. This exposes the
  result of the Android NDK function ```AMotionEvent_getToolType()```.
  Many thanks to @Wertzui123 for the initial PR (https://github.com/floooh/sokol/pull/717).

- **25-Sep-2022**: sokol_app.h on Linux now optionally supports EGL instead of
  GLX for the window system glue code and can create a GLES2 or GLES3 context
  instead of a 'desktop GL' context.
  To get EGL+GLES2/GLES3, just define SOKOL_GLES2 or SOKOL_GLES3 to compile the
  implementation. To get EGL+GL, define SOKOL_GLCORE *and* SOKOL_FORCE_EGL.
  By default, defining just SOKOL_GLCORE uses GLX for the window system glue
  (just as before). Many thanks to GH user @billzez for the PR!

- **10-Sep-2022**: sokol_app.h and sokol_args.h has been fixed for Emscripten 3.21, those headers
  used the Emscripten Javascript helper function ```ccall()``` which is now part of the
  'legacy runtime' and causes linker errors. Instead of ```ccall()``` sokol_app.h and sokol_args.h
  now drop down to a lower level set of Emscripten JS helper functions (which hopefully won't
  go away anytime soon).

- **05-Aug-2022**: New officially supported and automatically updated language bindings for Odin:
  https://github.com/floooh/sokol-odin (also see [gen_odin.py](https://github.com/floooh/sokol/blob/master/bindgen/gen_odin.py))

- **10-Jul-2022**: New features in sokol_app.h and sokol_imgui.h:
    - In sokol_app.h it's now possible to set a mouse cursor type from a number of predefined
      types via the new function ```sapp_set_mouse_cursor(sapp_mouse_cursor cursor)```. The
      available cursor types are compatible with GLFW and Dear ImGui. Supported platforms
      are: macOS, linux, win32, uwp and web.
    - ```sapp_show_mouse(bool shown)``` now also works on the web platform.
    - In sokol_app.h, the poorly defined 'user cursor' feature has been removed (```sapp_desc.user_cursor```
      and ```SAPP_EVENTTYPE_UPDATE_CURSOR```). This was a hack to allow changing the mouse cursor and
      only worked on Win32 and macOS (with different behaviour). Since setting the cursor type
      is now 'properly supported, this hack was removed.
    - sokol_imgui.h will now set the cursor type via ```sapp_set_mouse_cursor()```. This can be
      disabled with the new ```simgui_desc_t``` item ```disable_set_mouse_cursor```.
    - sokol_imgui.h now automatically enables resizing windows from edges (not just the bottom-right corner),
      this behaviour can be disabled with the new ```simgui_desc_t``` item ```disable_windows_resize_from_edges```.
    - sokol_imgui.h can now optionally write to the alpha channel (useful if you want to render the UI
      into a separate render target, which is later composed onto the default framebuffer). The feature
      is enabled with the new ```simgui_desc_t``` item ```write_alpha_channel```.

  Many thanks to **@tomc1998** for the initial [Linux/X11 mouse cursor type PR](https://github.com/floooh/sokol/pull/678) and
  **@luigi-rosso** for the [sokol_imgui.h alpha channel PR](https://github.com/floooh/sokol/pull/687)!

- **03-Jul-2022**: A new sokol_gfx.h function ```bool sg_query_buffer_will_overflow(sg_buffer buf, size_t size)```
which allows to check if a call to ```sg_append_buffer()``` would overflow the buffer. This
is an alternative to the ```sg_query_buffer_overflow()``` function which only reports
the overflow after the fact. Many thanks to @RandyGaul for the PR!

- **29-Jun-2022**: In sokol_app.h with the D3D11 backend, if SOKOL_DEBUG is
defined, and the D3D11 device creation fails, there's now a fallback code
path which tries to create the device again without the D3D11_CREATE_DEVICE_DEBUG
flag. Turns out the D3D11 debug support may suddenly stop working (just happened
to me, indicated by the Win10 "Graphics Tool" feature being silently uninstalled
and failing to install when asked to do so). This fix at least allows sokol_app.h
applications compiled in debug mode to run, even if the D3D11 debug layer doesn't
work.

- **29-May-2022**: The code generation scripts for the
[sokol-nim](https://github.com/floooh/sokol-nim) language bindings have been
revised and updated, many thanks to Gustav Olsson for the PR! (I'm planning to
spend a few more days integrating the bindings generation with GitHub Actions,
so that it's easier to publish new bindings after updates to the sokol headers).

- **26-May-2022**: The GL backend in sokol_app.h now allows to override the GL
  context version via two new items in the ```sapp_desc``` struct:
  ```sapp_desc.gl_major_version``` and ```sapp_desc.gl_minor_version```. The
  default GL context version remains at 3.2. Overriding the GL version might make
  sense if you're not using sokol_app.h together with sokol_gfx.h, or otherwise
  want to call GL functions directly. Note that this only works for the
  'desktop GL' backends (Windows, Linux and macOS), but not for the GLES backends
  (Android, iOS, web). Furthermore, on macOS only the GL versions 3.2 and 4.1
  are available (plus the special config major=1 minor=0 creates an
  NSOpenGLProfileVersionLegacy context). In general: use at your risk :) Many
  thanks to GitHub user @pplux for the PR!

- **15-May-2022**: The way internal memory allocation can be overridden with
  your own functions has been changed from global macros to callbacks
  provided in the API setup call. For instance in sokol_gfx.h:

  ```c
  void* my_malloc(size_t size, void* userdata) {
    (void)userdata; // unused
    return malloc(size);
  }

  void my_free(void* ptr, void* userdata) {
    (void)userdata; // unused
    free(ptr);
  }

  //...
    sg_setup(&(sg_desc){
      //...
      .allocator = {
        .alloc = my_malloc,
        .free = my_free,
        .user_data = ...,
      }
    });
  ```

  sokol_gfx.h will now call ```my_malloc()``` and ```my_free()``` whenever it needs
  to allocate or free memory (note however that allocations inside OS
  functions or 3rd party libraries are not affected).

  If no override functions are provided, the standard library functions ```malloc()``` and ```free()```
  will be used, just as before.

  This change breaks source compatibility in the following headers:

    - **sokol_fontstash.h**: the function signature of ```sfons_create()``` has changed,
      this now takes a pointer to a new ```sfons_desc_t``` struct instead of
      individual parameters.
    - **sokol_gfx_imgui.h** (NOT sokol_imgui.h!): likewise, the function signature of
      ```sg_imgui_init()``` has changed, this now takes an additional parameter
      which is a pointer to a new ```sg_imgui_desc_t``` struct.

  All affected headers also have a preprocessor check for the outdated
  macros ```SOKOL_MALLOC```, ```SOKOL_CALLOC``` and ```SOKOL_FREE``` and throw
  a compilation error if those macros are detected.

  (if configuration through macros is still desired this could be added back in
  the future, but I figured that the new way is more flexible in most situations).

  The header sokol_memtrack.h and the sample [restart-sapp](https://floooh.github.io/sokol-html5/restart-sapp.html) have been updated accordingly.

  Also search for ```MEMORY ALLOCATION OVERRIDE``` in the header documentation block
  for more details.

- **14-May-2022**: added a helper function ```simgui_map_keycode()``` to
  sokol_imgui.h to map sokol_app.h keycodes (```sapp_keycode```,
  ```SAPP_KEYCODE_*```) to Dear ImGui keycodes (```ImGuiKey```, ```ImGuiKey_*```).
  If you're using Dear ImGui function to check for key input, you'll need to
  update the code like this:

  - Old:
    ```cpp
    ImGui::IsKeyPressed(SAPP_KEYCODE_A);
    ```
  - New:
    ```cpp
    ImGui::IsKeyPressed(simgui_map_keycode(SAPP_KEYCODE_A));
    ```

  This was basically 'fallout' from rewriting the input system in sokol_imgui.h
  to the new evented IO system in Dear ImGui.

- **08-Feb-2022**: sokol_imgui.h has been updated for Dear ImGui 1.87:
  - sokol_imgui.h's input code has been rewritten to use the new evented IO
    system and extended virtual key codes in Dear ImGui
  - on non-Emscripten platforms, mouse buttons are no longer "cancelled" when
    the mouse leaves the window (since the native desktop platforms
    automatically capture the mouse when mouse buttons are pressed, but mouse
    capture is not supported in the sokol_app.h Emscripten backend)

- **28-Jan-2022**: some window size behaviour changes in sokol_app.h.
  - Asking for a default-sized window (via sapp_desc.width/height = 0) now
    behaves a bit differently on desktop platforms. Previously this set the
    window size to 640x480, now a default window covers more screen area:
      - on Windows CW_USEDEFAULT will be used for the size
      - on macOS and Linux, the window size will be 4/5 of the
        display size
      - no behaviour changes on other platforms
  - On Windows and Linux, the window is now centered (in a later update,
    more control over the initial window position, and new functions for
    positioning and sizing might be provided)
  - On Windows, when toggling between windowed and fullscreen, the
    window position and size will now be restored (on other platforms
    this already happened automatically through the window system)
  - On all desktop platforms if an application starts in fullscreen and
    then is toggled back to windowed, the window will now be of the
    expected size (provided in sapp_desc.width/height)

- **20-Jan-2022**:
  - sokol_audio.h: A compatibility fix in the sokol_audio.h WASAPI backend (Windows): On
    some configs the IAudioClient::Initialize() call could fail because
    of a mismatch between the requested number of channels and speaker config.
    See [#614](https://github.com/floooh/sokol/issues/614) for details.
  - sokol_app.h D3D11/DXGI: Fix an (uncritical) COM interface leak warning for IDXGIAdapter and
    IDXGIFactory at shutdown, introduced with the recent disabling of Alt-Enter.

- **18-Jan-2022**:
  - sokol_app.h now has per-monitor DPI support on Windows and macOS: when
    the application window is moved to a monitor with different DPI, the values
    returned by sapp_dpi_scale(), sapp_width() and sapp_height() will update
    accordingly (only if the application requested high-dpi rendering with
    ```sapp_desc.high_dpi=true```, otherwise the dpi scale value remains
    fixed at 1.0f). The application will receive an SAPP_EVENTTYPE_RESIZED event
    if the default framebuffer size has changed because of a DPI change.
    On Windows this feature requires Win10 version 1703 or later (aka the
    'Creators Update'), older Windows version simply behave as before.
    Many thank to @tjachmann for the initial PR with the Windows implementation!
  - sokol_app.h: DPI scale computation on macOS is now more robust using the
    NSScreen.backingScaleFactor value
  - sokol_app.h: the new frame timing code in sokol_app.h now detects if the display
    refresh rate changes and adjusts itself accordingly (for instance if the
    window is moved between displays with different refresh rate)
  - sokol_app.h D3D11/DXGI: during window movement and resize, the frame is now
    presented with DXGI_PRESENT_DO_NOT_WAIT, this fixes some window system
    stuttering issues on Win10 configs with recent NVIDIA drivers.
  - sokol_app.h D3D11/DXGI: the application will no longer appear to freeze for
    0.5 seconds when the title bar is grabbed with the mouse for movement, but
    then not moving the mouse.
  - sokol_app.h D3D11/DXGI: DXGI's automatic windowed/fullscreen switching via
    Alt-Enter has been disabled, because this switched to 'real' fullscreen mode,
    while sokol_app.h's fullscreen mode uses a borderless window. Use the
    programmatic fullscreen/window switching via ```sapp_toggle_fullscreen()```
    instead.
  - **BREAKING CHANGE** in sokol_imgui.h: because the applications' DPI scale
    can now change at any time, the DPI scale value is now communicated to
    sokol_imgui.h in the ```simgui_new_frame()``` function. This has been
    changed to accept a pointer to a new ```simgui_frame_desc_t``` struct.
    With C99, change the simgui_new_frame() call as follows (if also using
    sokol_app.h):
    ```c
    simgui_new_frame(&(simgui_frame_desc_t){
        .width = sapp_width(),
        .height = sapp_height(),
        .delta_time = sapp_frame_duration(),
        .dpi_scale = sapp_dpi_scale()
    });
    ```
    On C++ this works:
    ```c++
    simgui_new_frame({ sapp_width(), sapp_height(), sapp_frame_duration(), sapp_dpi_scale() });
    ```
    ...or in C++20:
    ```c++
    simgui_new_frame({
        .width = sapp_width(),
        .height = sapp_height(),
        .delta_time = sapp_frame_duration(),
        .dpi_scale = sapp_dpi_scale()
    });
    ```
  - **KNOWN ISSUE**: the recent change in sokol-audio's WASAPI backend to directly consume
    float samples doesn't appear to work on some configs (see [#614](https://github.com/floooh/sokol/issues/614)),
    investigation is underway

- **15-Jan-2022**:
  - A bugfix in the GL backend for uniform arrays using the 'native' uniform block layout.
    The bug was a regression in the recent 'uniform data handling' update. See
    [PR #611](https://github.com/floooh/sokol/pull/611) for details, and this [new sample/test](https://github.com/floooh/sokol-samples/blob/master/glfw/uniformarrays-glfw.c).
    Many thanks to @nmr8acme for the PR!

- **08-Jan-2022**: some enhancements and cleanup to uniform data handling in sokol_gfx.h
  and the sokol-shdc shader compiler:
    - *IMPORTANT*: when updating sokol_gfx.h (and you're using the sokol-shdc shader compiler),
      don't forget to update the sokol-shdc binaries too!
    - The GLSL uniform types int, ivec2, ivec3 and
      ivec4 can now be used in shader code, those are exposed to the GL
      backends with the new ```sg_uniform_type``` items
      ```SG_UNIFORM_TYPE_INT[2,3,4]```.
    - A new enum ```sg_uniform_layout```, currently with the values SG_UNIFORMLAYOUT_NATIVE
      and SG_UNIFORMLAYOUT_STD140. The enum is used in ```sg_shader_uniform_block_desc```
      as a 'packing rule hint', so that the GL backend can properly locate the offset
      of uniform block members. The default (SG_UNIFORMLAYOUT_NATIVE) keeps the same
      behaviour, so existing code shouldn't need to be changed. With the packing
      rule SG_UNIFORMLAYOUT_STD140 the uniform block interior is expected to be
      laid out according to the OpenGL std140 packing rule.
    - Note that the SG_UNIFORMLAYOUT_STD140 only allows a subset of the actual std140
      packing rule: arrays are only allowed for the types vec4, int4 and mat4.
      This is because the uniform data must still be compatible with
      ```glUniform()``` calls in the GL backends (which have different
      'interior alignment' for arrays).
    - The sokol-shdc compiler supports the new uniform types and will annotate the
      code-generated sg_shader_desc structs with SG_UNIFORMLAYOUT_STD140,
      and there are new errors to make sure that uniform blocks are compatible
      with all sokol_gfx.h backends.
    - Likewise, sokol_gfx.h has tighter validation for the ```sg_shader_uniform_block```
      desc struct, but only when the GL backend is used (in general, the interior
      layout of uniform blocks is only relevant for GL backends, on all other backends
      sokol_gfx.h just passes the uniform data as an opaque block to the shader)
  For more details see:
    - [new sections in the sokol_gfx.h documentation](https://github.com/floooh/sokol/blob/ba64add0b67cac16fc86fb6b64d1da5f67e80c0f/sokol_gfx.h#L343-L450)
    - [documentation of ```sg_uniform_layout```](https://github.com/floooh/sokol/blob/ba64add0b67cac16fc86fb6b64d1da5f67e80c0f/sokol_gfx.h#L1322-L1355)
    - [enhanced sokol-shdc documentation](https://github.com/floooh/sokol-tools/blob/master/docs/sokol-shdc.md#glsl-uniform-blocks-and-c-structs)
    - [a new sample 'uniformtypes-sapp'](https://floooh.github.io/sokol-html5/uniformtypes-sapp.html)

  PS: and an unrelated change: the frame latency on Win32+D3D11 has been slightly improved
  via IDXGIDevice1::SetMaximumFrameLatency()

- **27-Dec-2021**: sokol_app.h frame timing improvements:
  - A new function ```double sapp_frame_duration(void)``` which returns the frame
    duration in seconds, averaged over the last 256 frames to smooth out
    jittering spikes. If available, this uses platform/backend specific
    functions of the swapchain API:
      - On Windows: DXGI's GetFrameStatistics().SyncQPCTime.
      - On Emscripten: the timestamp provided by the RAF callback, this will
        still be clamped and jittered on some browsers, but averaged over
        a number of frames yields a pretty accurate approximation
        of the actual frame duration.
      - On Metal, ```MTLDrawable addPresentedHandler + presentedTime```
        doesn't appear to function correctly on macOS Monterey and/or M1 Macs, so
        instead mach_absolute_time() is called at the start of the MTKView
        frame callback.
      - In all other situations, the same timing method is used as
        in sokol_time.h.
  - On macOS and iOS, sokol_app.h now queries the maximum display refresh rate
    of the main display and uses this as base to compute the preferred frame
    rate (by multiplying with ```sapp_desc.swap_interval```), previously the
    preferred frame rate was hardwired to ```60 * swap_interval```. This means
    that native macOS and iOS applications may now run at 120Hz instead of
    60Hz depending on the device (I realize that this isn't ideal, there
    will probably be a different way to hint the preferred interval at
    which the frame callback is called, which would also support disabling
    vsync and probably also adaptive vsync).

- **19-Dec-2021**: some sokol_audio.h changes:
  - on Windows, sokol_audio.h no longer converts audio samples
    from float to int16_t, but instead configures WASAPI to directly accept
    float samples. Many thanks to GitHub user iOrange for the PR!
  - sokol_audio.h has a new public function ```saudio_suspended()``` which
    returns true if the audio device/context is currently in suspended mode.
    On all backends except WebAudio this always returns false. This allows
    to show a visual hint to the user that audio is muted until the first
    input event is received.

- **18-Dec-2021**: the sokol_gfx.h ```sg_draw()``` function now uses the currently applied
  pipeline object to decide if the GL or D3D11 backend's instanced drawing function
  should be called instead of the ```num_instances``` argument. This fixes a
  bug on some WebGL configs when instanced rendering is configured
  but ```sg_draw()``` is called with an instance count of 1.

- **18-Nov-2021**: sokol_gl.h has a new function to control the point size for
  point list rendering: ```void sgl_point_size(float size)```. Note that on D3D11
  the point size is currently ignored (since D3D11 doesn't support a point size at
  all, the feature will need to be emulated in sokol_gl.h when the D3D11 backend is active).
  Also note that points cannot currently be textured, only colored.

- **08-Oct-2021**: texture compression support in sokol_gfx.h has been revisited:
    - tighter validation checks on texture creation:
        - content data validation now also happens in ```sg_make_image()``` (previously only in ```sg_update_image()```)
        - validate that compressed textures are immutable
        - separate "no data" validation checks for immutable vs dynamic/stream textures
        - provided data size for creating or updating textures must match the expected surface sizes exactly
    - fix PVRTC row and surface pitch computation according to the GL PVRTC extension spec
    - better adhere to Metal documentation for the ```MTLTexture.replaceRegion``` parameters (when bytesPerImage is expected to be zero or not)

- **02-Sep-2021**: some minor non-breaking additions:
    - sokol_app.h: new events FOCUSED and UNFOCUSED to indicate that the
      window has gained or lost the focused state (Win32: WM_SETFOCUS/WM_KILLFOCUS,
      macOS: windowDidBecomeKey/windowDidResignKey, X11: FocusIn/FocusOut,
      HTML5: focus/blur).
    - sokol_app.h Emscripten backend: the input event keycode is now extracted
      from the HTML5 code string which yields the actual unmapped virtual key code.

- **21-Aug-2021**: some minor API tweaks in sokol_gl.h and sokol_debugtext.h,
  one of them breaking (still minor though):
    - sokol_gl.h has a new function ```sgl_default_context()``` which returns the
      default context handle, it's the same as the global constant SGL_DEFAULT_CONTEXT,
      but wrapping this in a function is better for language bindings
    - ...and a similar function in sokol_debugtext.h: ```sdtx_default_context()```
    - The sokol_gl.h function ```sgl_default_pipeline()``` has been renamed to
      ```sgl_load_default_pipeline()```. This fits better with the related
      function ```sgl_load_pipeline()``` and doesn't 'semantically clash'
      with the new function sgl_default_context(). The sgl_default_pipeline()
      function is rarely used, so it's quite unlikely that this change breaks
      your code.

- **19-Aug-2021**: sokol_gl.h gained rendering context support, this allows
  sokol-gl to render into different sokol-gfx render passes. No changes are
  needed for existing sokol-gl code. Check the updated
  [header documentation](https://github.com/floooh/sokol/blob/master/util/sokol_gl.h)
  and the new sample
  [sgl-context-sapp](https://floooh.github.io/sokol-html5/sgl-context-sapp.html)
  for details!

- **21-Jun-2021**: A new utility header sokol_color.h has been added, which adds
  sokol_gfx.h-compatible named color constants and a handful initial utility
  functions. See the [header documentation](https://github.com/floooh/sokol/blob/master/util/sokol_color.h)
  for details. Many thanks to Stuart Adams (@nyalloc) for contributing the header!

- **12-Apr-2021**: Minor new feature in sokol_app.h: mouse buttons are now
  also reported as modifier flags in most input events (similar to the
  Ctrl-, Alt-, Shift- and Super-key modifiers). This lets you quickly check
  what mouse buttons are currently pressed in any input event without having
  to keep track of pressed mouse buttons yourself. This is implemented in the following
  sokol_app.h backends: Win32, UWP, Emscripten, X11 and macOS. Example
  code is in the [events-sapp.cc](https://floooh.github.io/sokol-html5/events-sapp.html) sample

- **10-Apr-2021**: followup fixes from yesterday: custom icon support on macOS
  has been added (since macOS has no regular window icons, the dock icon is
  updated instead), and a bugfix in the internal helper which select the
  best matching candidate image (this actually always selected the first
  candidate image)

- **09-Apr-2021**: sokol_app.h now allows to programmatically set the window
  icon in the Win32, X11 and HTML5 backends. Search for "WINDOW ICON SUPPORT"
  in sokol_app.h for documentation, and see the new
  [icon sample](https://floooh.github.io/sokol-html5/icon-sapp.html) for example code.

- **01-Apr-2021**: some fixes in sokol_app.h's iOS backend:
    - In the iOS Metal backend, high-dpi vs low-dpi works again. Some time
    ago (around iOS 12.x) MTKView started to ignore the contentScaleFactor
    property, which lead to sokol_app.h always setting up a HighDPI
    framebuffer even when sapp_desc.high_dpi wasn't set. The fix is to set
    the MTKView's drawableSize explicitly now.
    - The iOS GL backend didn't support MSAA multisampling so far, this has
    been fixed now, but only one MSAA mode (4x) is available, which will be
    selected when sapp_desc.sample_count is greater than 1.

- **31-Mar-2021**: sokol_audio.h on macOS no longer includes system framework
  headers (AudioToolbox/AudioToolbox.h), instead the necessary declarations
  are embedded directly in sokol_audio.h (to get the old behaviour and
  force inclusion of AudioToolbox/AudioToolbox.h, define
  ```SAUDIO_OSX_USE_SYSTEM_HEADERS``` before including the sokol_audio.h
  implementation). This "fix" is both an experiment and an immediate workaround
  for a current issue in Zig's HEAD version (what will eventually become
  zig 0.8.0). See this issue for details: https://github.com/ziglang/zig/issues/8360).
  The experiment is basically to see whether this approach generally makes sense
  (replacing system headers with embedded declarations, so that the sokol headers
  only depend on C standard library headers). This approach might
  simplify cross-compilation and integration with other languages than C and C++.

- **20-Mar-2021**: The Windows-specific OpenGL loader, and the platform-specific
GL header includes have been moved from sokol_app.h to sokol_gfx.h. This means:
  - In general, the sokol_gfx.h implementation can now simply be included
    without having to include other headers which provide the GL API declarations
    first (e.g. when sokol_gfx.h is used without sokol_app.h, you don't need to
    use a GL loader, or include the system-specific GL headers yourself).
  - When sokol_gfx.h is used together with sokol_app.h, the include order
    for the implementations doesn't matter anymore (until now, the sokol_app.h
    implementation had to be included before the sokol_gfx.h implementation).
  - The only "downside" (not really a downside) is that sokol_gfx.h now has
    platform detection ifdefs to include the correct GL headers for a given
    platform. Until now this problem was "delegated" to the library user.
  - The old macro **SOKOL_WIN32_NO_GL_LOADER** has been removed, and replaced
    with a more general **SOKOL_EXTERNAL_GL_LOADER**. Define this before
    including the sokol_gfx.h implementation if you are using your own GL
    loader or provide the GL API declarations in any other way. In this case,
    sokol_gfx.h will not include any platform GL headers, and the embedded
    Win32 GL loader will be disabled.

- **22-Feb-2021**: Mouse input latency in sokol_app.h's macOS backend has been
  quite significantly reduced, please see the detailed explanation [in this
  PR](https://github.com/floooh/sokol/pull/483). Many thanks to @randrew for
  the PR!

- **19-Feb-2021**: sokol_app.h learned some Windows-specific config options
to redirect stdout/stderr to the parent terminal or a separate console
window, and allow outputting UTF-8 encoded text. For details, search for
"WINDOWS CONSOLE OUTPUT" in
[sokol_app.h](https://github.com/floooh/sokol/blob/master/sokol_app.h). Many
thanks to @garettbass for the initial PR!

- **17-Feb-2021**: When compiled for iOS, the sokol_audio.h CoreAudio backend now
uses the **AVAudioSession** class to activate and deactivate audio output as needed.
This fixes sokol_audio.h for iPhones (so far, sokol_audio.h accidentally only worked
for iPads). Please see [this issue](https://github.com/floooh/sokol/issues/431) for details.
A somewhat unfortunate side effect of this fix is that sokol_audio.h must now be compiled
as Objective-C when targeting iOS, also note that a new framework must be linked: ```AVFoundation```.
Many thanks to @oviano for providing the PR!

- **14-Feb-2021**: The Dear ImGui rendering backend in [sokol_imgui.h](https://github.com/floooh/sokol/blob/master/util/sokol_imgui.h) has been rewritten to only do a single
buffer-update per frame each for vertex- and index-data. This addresses performance-problems
with sg_append_buffer() in the GL backend on some platforms (see [this issue](https://github.com/floooh/sokol/issues/399) for details.

- **13-Feb-2021**: A new utility header [sokol_nuklear.h](https://github.com/floooh/sokol/blob/master/util/sokol_nuklear.h)
has been added which implements a rendering backend for [Nuklear](https://github.com/Immediate-Mode-UI/Nuklear)
on top of sokol_gfx.h. Also see the new sample [nuklear-sapp](https://floooh.github.io/sokol-html5/nuklear-sapp.html).
Many thanks to **@wmerrifield** for the PR!

- **10-Feb-2021**: The breaking API-update has been merged (mainly sokol_gfx.h).
Please see [this blogpost](https://floooh.github.io/2021/02/07/sokol-api-overhaul.html)
and the updates [sokol samples](https://floooh.github.io/sokol-html5/) for details.
I also created a git tag named 'pre-feb2021-api-changes' which captures the previous
state in all related projects. Please also update the [sokol-tools-bin](https://github.com/floooh/sokol-tools-bin) if you're using the sokol-shdc shader compiler.

- **07-Feb-2021**: A PSA about upcoming breaking changes in (mainly) sokol_gfx.h: https://floooh.github.io/2021/02/07/sokol-api-overhaul.html

- **20-Dec-2020**: A couple of minor breaking changes in the sokol_gfx.h and
sokol_app.h APIs as preparation for the upcoming automatic language binding
generation:
    - in **sokol_gfx.h** nested unions have been removed:
        - **sg_image_desc.depth/.layers** has been renamed to **.num_slices**
        - **sg_attachment_desc.face/.layer/.slice** has been unified to **.slice**
    - in **sokol_app.h** the return value of **sapp_run()** has been changed from
      **int** to **void** (the function always returned zero anyway)

    Non-breaking (or at most potentially breaking) changes:
    - expressions in enums have been replaced with integer literals (e.g. (1<<2) becomes 4)
    - the value of **SAPP_MOUSEBUTTON_INVALID** has been changed from -1 to 0x100

    For more information about the upcoming automatic language-bindings generation [see this bog post](https://floooh.github.io/2020/08/23/sokol-bindgen.html)

- **02-Dec-2020**: sokol_gfx.h has a couple new public API functions for
destroying resources in two steps:
    - sg_uninit_buffer + sg_dealloc_buffer
    - sg_uninit_image + sg_dealloc_image
    - sg_uninit_shader + sg_dealloc_shader
    - sg_uninit_pipeline + sg_dealloc_pipeline
    - sg_uninit_pass + sg_dealloc_pass

    Calling both functions in this order is identical with calling the
    traditional sg_destroy_xxx() functions. See this PR for more details:
    https://github.com/floooh/sokol/pull/435. Many thanks to @oviano for the
    PR!

- **28-Nov-2020**: In addition to the generic SOKOL_API_DECL and SOKOL_IMPL
defines there are now header-specific versions SOKOL_xxx_API_DECL and
SOKOL_xxx_IMPL (for instance SOKOL_GFX_API_DECL and SOKOL_GFX_IMPL). The
original motivation for splitting the SOKOL_API_DECL defines up is described
here: https://github.com/floooh/sokol/issues/428). The same change for
SOKOL_IMPL also finally unifies the approach used in the utility headers (in
the ```util``` subdirectory), which exclusively used the SOKOL_xxx_IMPL
pattern with the core headers which exclusively used SOKOL_IMPL before (all
headers accept both patterns now). Many thanks to @iboB for providing the
API_DECL PR!

- **17-Nov-2020**: A new utility header **sokol_shape.h** to generate
  vertices+indices for simple shapes (plane, box, sphere, cylinder and torus),
  which seamlessly plug into the sokol_gfx.h resource creation functions. As
  with most new utility headers, the initial functionality is a bit bare bones
  and the public API shouldn't be considered stable yet. Check the sokol-samples
  webpage for new and updates samples: https://floooh.github.io/sokol-html5/

- **08-Nov-2020** PSA: It appears that RenderDoc v1.10 chokes on the new
  D3D11/DXGI swapchain code from 10-Oct-2020 in sokol_app.h. The current
  RenderDoc Nightly Build works, so I guess in v1.11 everything will be fine.

- **03-Nov-2020**: sokol_app.h: the missing drag'n'drop support for HTML5/WASM
  has been added. This adds two platform-specific functions
  ```sapp_html5_get_dropped_file_size()``` and
  ```sapp_html5_fetch_dropped_file()```. Please read the documentation
  section in sokol_app.h under 'DRAG AND DROP SUPPORT' for additional
  details and example code. Also consult the source code of the new
  ```droptest-sapp``` sample for an example of how to load the content
  of dropped files on the web and native platforms:

  https://floooh.github.io/sokol-html5/droptest-sapp.html


- **27-Oct-2020**: I committed a bugfix for a longstanding WebGL canvas id versus
  css-selector confusion in the emscripten/WASM backend code in sokol_app.h.
  I think the fix should not require any changes in your code (because if
  you'd be using a canvas name different from the default "canvas" it wouldn't
  have worked before anyway). See this bug for details: https://github.com/floooh/sokol/issues/407

- **22-Oct-2020**: sokol_app.h now has file drag'n'drop support on Win32,
  macOS and Linux. WASM/HTML5 support will be added soon-ish. This will
  work a bit differently because of security-related restrictions in the
  HTML5 drag'n'drop API, but more on that later. For documentation,
  search for 'DRAG AND DROP SUPPORT' in [sokol_app.h](https://github.com/floooh/sokol/blob/master/sokol_app.h).

  Check out [events-sapp.c](https://github.com/floooh/sokol-samples/blob/master/sapp/events-sapp.cc)
  for a simple usage example (I will also add a more real-world example to my
  chips emulators once the WASM/HTML5 implementation is ready).

  Many thanks for @prime31 and @hb3p8 for the initial PRs and valuable feature
  discussions!

- **10-Oct-2020**: Improvements to the sokol_app.h Win32+D3D11 and UWP+D3D11 swapchain code:
  - In the Win32+D3D11 backend and when running on Win10,
    ```DXGI_SWAP_EFFECT_FLIP_DISCARD``` is now used.  This gets rid of a
    deprecation warning in the debugger console and also should allow slightly
    more efficient swaps in some situations. When running on Win7 or Win8, the
    traditional ```DXGI_SWAP_EFFECT_DISCARD``` is used.
  - The UWP backend now supports MSAA multisampling (the required fixes for
    this are the same as in the Win32 backend with the new swap effect: a
    separate MSAA texture and render-target-view is created where
    rendering goes into, and this MSAA texture is resolved into the actual
    swapchain surface before presentation).

- **07-Oct-2020**:
    A fix in the ALSA/Linux backend initialization in sokol_audio.h: Previously,
    initialization would fail if ALSA can't allocate the exact requested
    buffer size. Instead sokol_audio.h let's now pick ALSA a suitable buffer
    size. Also better log messages in the ALSA initialization code if something
    goes wrong. Unfortunately I'm not able to reproduce the buffer allocation
    problem on my Linux machine. Details are in this issue: https://github.com/floooh/sokol/issues/400

    **NARRATOR**: the fix didn't work.

- **02-Oct-2020**:
    The sokol_app.h Win32 backend can now render while moving and resizing
    the window. NOTE that resizing the swapchain buffers (and receiving
    SAPP_EVENTTYPE_RESIZED events) is deferred until the resizing finished.
    Resizing the swapchain buffers each frame created a substantial temporary
    memory spike of up to several hundred MBytes. I need to figure out a better
    swapchain resizing strategy.

- **30-Sep-2020**:
    sokol_audio.h now works on UWP, thanks again to Alberto Fustinoni
    (@albertofustinoni) for the PR!

- **26-Sep-2020**:
    sokol_app.h gained a new function sapp_set_window_title() to change
    the window title on Windows, macOS and Linux. Many thanks to
    @medvednikov for the initial PR!

- **23-Sep-2020**:
    sokol_app.h now has initial UWP support using the C++/WinRT set of APIs.
    Currently this requires "bleeding edge" tools: A recent VS2019 version,
    and a very recent Windows SDK version (at least version 10.0.19041.0).
    Furthermore the sokol_app.h implementation must be compiled as C++17
    (this is a requirement of the C++/WinRT headers). Note that the Win32
    backend will remain the primary and recommended backend on Windows. The UWP
    backend should only be used when the Win32 backend is not an option.
    The [sokol-samples](https://github.com/floooh/sokol-samples) project
    has two new build configs ```sapp-uwp-vstudio-debug``` and
    ```sapp-uwp-vstudio-release``` to build the sokol-app samples for UWP.

    Many thanks to Alberto Fustinoni (@albertofustinoni) for providing
    the initial PR!

    (also NOTE: UWP-related fixes in other sokol headers will follow)

- **22-Sep-2020**:
    A small fix in sokol_app.h's Win32 backend: when a mouse button is pressed,
    mouse input is now 'captured' by calling SetCapture(), and when the last
    mouse button is released, ReleaseCapture() is called. This also provides
    mouse events outside the window area as long as a mouse button is pressed,
    which is useful for windowed UI applicactions (this is not the same as the
    more 'rigorous' and explicit pointer-lock feature which is more useful for
    camera-controls)

- **31-Aug-2020**:
    Internal change: The D3D11/DXGI backend code in sokol_gfx.h and sokol_app.h
    now use the D3D11 and DXGI C++-APIs when the implementation is compiled as
    C++, and the C-APIs when the implementation is compiled as C (before, the C
    API was also used when the implementation is compiled as C++). The new
    behaviour is useful when another header *must* use the D3D11/DXGI C++ APIs
    but should be included in the same compilation unit as sokol_gfx.h an
    sokol_app.h (for example see this PR:
    https://github.com/floooh/sokol/pull/351).

- **24-Aug-2020**:
    The backend-specific callback functions that are provided to sokol_gfx.h
    in the ```sg_setup()``` initialization call now have alternative
    versions which accept a userdata-pointer argument. The userdata-free functions
    still exist, so no changes are required for existing code.

- **02-Aug-2020**:
    - sokol_app.h now has a mouse-lock feature (aka pointer-lock) via two
      new functions ```void sapp_lock_mouse(bool lock)``` and ```bool sapp_mouse_locked(void)```.
      For documentation, please search for 'MOUSE LOCK' in sokol_app.h.
      The sokol-app samples [events-sapp](https://floooh.github.io/sokol-html5/events-sapp.html)
      and [cgltf-sapp](https://floooh.github.io/sokol-html5/cgltf-sapp.html) have been
      updated to demonstrate the feature.
    - sokol_app.h Linux: mouse pointer visibility (via ```void sapp_show_mouse(bool show)```)
      has been implemented for Linux/X11
    - sokol_app.h WASM: mouse wheel scroll deltas are now 'normalized' between
      the different scroll modes (pixels, lines, pages). See this issue:
      https://github.com/floooh/sokol/issues/339. Many thanks to @bqqbarbhg for
      investigating the issue and providing a solution!
    - sokol_app.h now has [better documentation](https://github.com/floooh/sokol/blob/89a3bb8da0a2df843d6cc60a270ddc69f9aa69d6/sokol_app.h#L70)
      what system libraries must be linked on the various platforms (and on Linux two additional libraries must be
      linked now: Xcursor and Xi)

- **22-Jul-2020**: **PLEASE NOTE** cmake 3.18 breaks some of sokol samples when
  compiling with the Visual Studio toolchain because some C files now actually
  compile as C++ for some reason (see:
  https://twitter.com/FlohOfWoe/status/1285996526117040128).  Until this is
  fixed, or I have come up with a workaround, please use an older cmake version
  to build the sokol samples with the Visual Studio compiler.

  (Update: I have added a workaround to fips: https://github.com/floooh/fips/commit/89997b8ebdca6fc9455a5cfe6145eecaa017df49
  which fixes the issue at least for fips projects)

- **14-Jul-2020**:
    - sapp_mouse_shown() has been implemented for macOS (thanks to @slmjkdbtl for
      providing the initial PR!)
    - On macOS, the lower-level functions CGDisplayShowCursor and CGDisplayHideCursor
      are now used instead of the NSCursor class. This is in preparation for the
      'pointer lock' feature which will also use CGDisplay* functions.
    - Calling ```sapp_show_mouse(bool visible)``` no longer 'stacks' (e.g. there's
      no 'hidden counter' underneath anymore, instead calling ```sapp_show_mouse(true)```
      will always show the cursor and ```sapp_show_mouse(false)``` will always
      hide it. This is a different behaviour than the underlying Win32 and
      macOS functions ShowCursor() and CGDisplaShow/HideCursor()
    - The mouse show/hide behaviour can now be tested in the ```events-sapp``` sample
      (so far this only works on Windows and macOS).

- **13-Jul-2020**:
    - On macOS and iOS, sokol_app.h and sokol_gfx.h can now be compiled with
      ARC (Automatic Reference Counting) **disabled** (previously ARC had to be
      enabled).
    - Compiling with ARC enabled is still supported but with a little caveat:
      if you're compiling sokol_app.h or sokol_gfx.h in ObjC mode (not ObjC++
      mode) *AND* ARC is enabled, then the Xcode version must be more recent
      than before (the language feature ```__has_feature(objc_arc_fields)```
      must be supported, which I think has been added in Xcode 10.2, I couldn't
      find this mentioned in any Xcode release notes though). Compiling with
      ARC disabled should also work on older Xcode versions though.
    - Various internal code cleanup things:
        - sokol_app.h had the same 'structural cleanup' as sokol_gfx.h in
          January, all internal state (including ObjC id's) has been merged into
          a single big state structure. Backend specific struct declarations
          have been moved closer together in the header, and
          backend-specific structures and functions have been named more
          consistently for better 'searchability'
        - The 'mini GL' loader in the sokol_app.h Win32+WGL backend has been
          rewritten to use X-Macros (less redundant lines of code)
        - All macOS and iOS code has been revised and cleaned up
        - On macOS a workaround for a (what looks like) post-Catalina
          NSOpenGLView issue has been added: if the sokol_app.h window doesn't
          fit on screen (and was thus 'clamped' by Cocoa) *AND* the
          content-size was not set to native Retina resolution, the initial
          content size was reported as if it was in Retina resolution. This
          caused an empty screen to be rendered in the imgui-sapp demo. The
          workaround is to hook into the NSOpenGLView reshape event at which
          point the reported content size is correct.
        - On macOS and iOS, the various 'view delegate' objects have been
          removed, and rendering happens instead in the subclasses of MTKView,
          GLKView and NSOpenGLView.
        - On macOS and iOS, there's now proper cleanup code in the
          applicationWillTerminate callback (although note that on iOS this
          function isn't guaranteed to be called, because an application can
          also simply be killed by the operating system.

- **22-Jun-2020**: The X11/GLX backend in sokol_app.h now has (soft-)fullscreen
support, bringing the feature on par with Windows and macOS. Many thanks to
@medvednikov for the PR!

- **20-Jun-2020**: Some work to better support older DX10-level GPUs in the
sokol_gfx.h D3D11 backend:
    - sg_make_shader() now by default compiles HLSL shader code as shader model 4.0
      (previously shader model 5.0 which caused problems with some older
      Intel GPUs still in use, see this issue: https://github.com/floooh/sokol/issues/179)
    - A new string item ```const char* d3d11_target``` in ```sg_shader_stage_desc``` now allows
      to pass in the D3D shader model for compiling shaders. This defaults to
      "vs_4_0" for the vertex shader stage and "ps_4_0" for the fragment shader stage.
      The minimal DX shader model for use with the sokol_gfx.h D3D11 backend is
      shader model 4.0, because that's the first shader model supporting
      constant buffers.
    - The *sokol-shdc* shader compiler tool has a new output option ```hlsl4```
      to generate HLSL4 source code and shader model 4.0 byte code.
    - All embedded D3D shader byte code in the sokol utility headers has been
      changed from shader model 5.0 to 4.0

    If you are using sokol_gfx.h with sokol-shdc, please update both at the same time
    to avoid compilation errors caused by the new ```sg_shader_stage_desc.d3d11_target```
    item. The sg_shader_desc initialization code in sokol-shdc has now been made more
    robust to prevent similar problems in the future.

- **14-Jun-2020**: I have added a very simple utility header ```sokol_memtrack.h```
which allows to track memory allocations in sokol headers (number and overall
size of allocations) by overriding the macros SOKOL_MALLOC, SOKOL_CALLOC and
SOKOL_FREE. Simply include ```sokol_memtrack.h``` before the other sokol
header implementation includes to enable memory tracking in those headers
(but remember that the sokol_memtrack.h implementation must only be included
once in the whole project, so this only works when all other sokol header
implementations are included in the same compilation unit).

- **06-Jun-2020**: Some optimizations in the sokol_gfx.h GL backend to avoid
  redundant GL calls in two areas: in the sg_begin_pass() calls when not
  clearing the color- and depth-stencil-attachments, and in sg_apply_bindings()
  when binding textures.  Everything should behave exactly as before, but if
  you notice any problems in those areas, please file a bug. Many thanks to
  @edubart for the PRs!

- **01-Jun-2020**: sokol_app.h now allows to toggle to and from fullscreen
programmatically and to query the current fullscreen state via 2 new
functions: ```sapp_toggle_fullscreen()``` and ```sapp_is_fullscreen()```.
Currently this is only implemented for Windows and macOS (not Linux).
Thanks to @mattiasljungstrom for getting the feature started and providing
the Win32 implementation!

- **28-May-2020**: a small quality-of-life improvement for C++ coders: when the
sokol headers are included into C++, all public API functions which take a
pointer to a struct now have a C++ overload which instead takes a const-ref.
This allows to move the struct initialization right into the function call
just like in C99. For instance, in C99 one can write:
    ```c
    sg_buffer buf = sg_make_buffer(&(sg_buffer_desc){
        .size = sizeof(vertices),
        .type = SG_BUFFERTYPE_VERTEXBUFFER,
        .content = vertices
    });
    ```
    In C++ it isn't possible to take the address of an 'adhoc-initialized'
    struct like this, but with the new reference-wrapper functions (and C++20
    designated initialization) this should work now:
    ```cpp
    sg_buffer buf = sg_make_buffer({
        .size = sizeof(vertices),
        .type = SG_BUFFERTYPE_VERTEXBUFFER,
        .content = vertices
    });
    ```
    Many thanks to @garettbass for providing the PR!


- **27-May-2020**: a new utility header [sokol_debugtext.h](https://github.com/floooh/sokol/blob/master/util/sokol_debugtext.h)
for rendering simple ASCII text using vintage home computer fonts via sokol_gfx.h

- **13-May-2020**: a new function in sokol_time.h to round a measured frame time
to common display refresh rates: ```stm_round_to_common_refresh_rate()```.
See the header documentation for the motivation behind this function.

- **02-May-2020**: sokol_app.h: the 'programmatic quit' behaviour on the
web-platform is now more in line with other platforms: calling
```sapp_quit()``` will invoke the cleanup callback function, perform
platform-specific cleanup (like unregistering JS event handlers), and finally
exit the frame loop. In typical scenarios this isn't very useful (because
usually the user will simply close the tab, which doesn't allow to run
cleanup code), but it's useful for situations where the same
code needs to run repeatedly on a web page. Many thanks to @caiiiycuk
for providing the PR!

- **30-Apr-2020**: experimental WebGPU backend and a minor breaking change:
    - sokol_gfx.h: a new WebGPU backend, expect frequent breakage for a while
      because the WebGPU API is still in flux
    - a new header sokol_glue.h, with interop helper functions when specific combinations
      of sokol headers are used together
    - changes in the way sokol_gfx.h is initialized via a new layout of the
      sg_desc structure
    - sokol_gfx.h: a new ```sg_sampler_type``` enum which is required for
      shader creation to tell the WebGPU backend about the sampler data types
      (float, signed int, or unsigned int) used in the shader
    - sokol_app.h: a handful new functions to query default framebuffer attributes (color- and
      depth-buffer pixel formats, and MSAA sample count)
    - sokol_app.h: WebGPU device and swapchain initialization (currently only
      in the emscripten code path)
    - [sokol-shdc](https://github.com/floooh/sokol-tools/blob/master/docs/sokol-shdc.md) has
      been updated with WebGPU support (currently outputs SPIRV bytecode), and to output the new
      ```sg_sampler_type``` enum in ```sg_shader_image_desc```
    - [sokol-samples](https://github.com/floooh/sokol-samples/) has a new set of
      backend-specific WebGPU samples, and the other samples have been updated
      for the new sokol-gfx initialization
    - ```pre-webgpu``` tags have been added to the [sokol](https://github.com/floooh/sokol/releases/tag/pre-webgpu), [sokol-samples](https://github.com/floooh/sokol-samples/releases/tag/pre-webgpu), [sokol-tools](https://github.com/floooh/sokol-tools/releases/tag/pre-webgpu)
      and [sokol-tools-bin](https://github.com/floooh/sokol-tools-bin/releases/tag/pre-webgpu) github repositories (in case you need to continue working with
      the older versions)
    - please see this [blog post](https://floooh.github.io/2020/04/26/sokol-spring-2020-update.html)
      for more details

- **05-Apr-2020**: A bugfix in sokol_gl.h, the (fairly recent) optimization for
    merging draw calls contained a bug that could be triggered in an "empty"
    sgl_begin/sgl_end pair (with no vertices recorded inbetween). This could
    lead to the following draw call being rendered with the wrong uniform data.

- **30-Jan-2020**: Some cleanup in sokol_gfx.h in the backend implementation code,
    internal data structures and documentation comments. The public
    API hasn't changed, so the change should be completely invisible
    from the outside.

- **02-Dec-2019**: Initial clipboard support in sokol_app.h for Windows, macOS
    and HTML5. This allows to read and write UTF-8 encoded strings from and
    to the target platform's shared clipboard.

    A 'real-world' example usage is in the [Visual6502 Remix project](https://github.com/floooh/v6502r).

    Unfortunately clipboard support on the HTML5 platform comes with a lot of
    platform-specific caveats which can't be solved in sokol_app.h alone
    because of the restrictions the web platform puts on clipboard access and
    different behaviours and support levels of the various HTML5 clipboard
    APIs. I'm not really happy with the current HTML5 clipboard
    implementation. It sorta works, but it sure ain't pretty :)

    Maybe the situation will improve in a few years when all browsers agree
    on and support the new [permission-based clipboard
    API](https://developer.mozilla.org/en-US/docs/Web/API/Clipboard_API).

    For documentation of the clipboard feature, search for CLIPBOARD SUPPORT
    in sokol_app.h

- **08-Sep-2019**: sokol_gfx.h now supports clamp-to-border texture sampling:
    - the enum ```sg_wrap``` has a new member ```SG_WRAP_CLAMP_TO_BORDER```
    - there's a new enum ```sg_border_color```
    - the struct ```sg_image_desc``` has a new member ```sg_border_color border_color```
    - new feature flag in ```sg_features```: ```image_clamp_to_border```

  Note the following caveats:

    - clamp-to-border is only supported on a subset of platforms, support can
    be checked at runtime via ```sg_query_features().image_clamp_to_border```
    (D3D11, desktop-GL and macOS-Metal support clamp-to-border,
    all other platforms don't)
    - there are three hardwired border colors: transparent-black,
    opaque-black and opaque-white (modern 3D APIs have moved away from
    a freely programmable border color)
    - if clamp-to-border is not supported, sampling will fall back to
    clamp-to-edge without a validation warning

  Many thanks to @martincohen for suggesting the feature and providing the initial
D3D11 implementation!

- **31-Aug-2019**: The header **sokol_gfx_cimgui.h** has been merged into
[**sokol_gfx_imgui.h**](https://github.com/floooh/sokol/blob/master/util/sokol_gfx_imgui.h).
Same idea as merging sokol_cimgui.h into sokol_imgui.h, the implementation
is now "bilingual", and can either be included into a C++ file or into a C file.
When included into a C++ file, the Dear ImGui C++ API will be called directly,
otherwise the C API bindings via cimgui.h

- **28-Aug-2019**: The header **sokol_cimgui.h** has been merged into
[**sokol_imgui.h**](https://github.com/floooh/sokol/blob/master/util/sokol_imgui.h).
The sokol_cimgui.h header had been created to implement Dear ImGui UIs from
pure C applications, instead of having to fall back to C++ just for the UI
code. However, there was a lot of code duplication between sokol_imgui.h and
sokol_cimgui.h, so that it made more sense to merge the two headers. The C vs
C++ code path will be selected automatically: When the implementation of
sokol_imgui.h is included into a C++ source file, the Dear ImGui C++ API will
be used. Otherwise, when the implementation is included into a C source file,
the C API via cimgui.h

- **27-Aug-2019**: [**sokol_audio.h**](https://github.com/floooh/sokol/blob/master/sokol_audio.h)
  now has an OpenSLES backend for Android. Many thanks to Sepehr Taghdisian (@septag)
  for the PR!

- **26-Aug-2019**: new utility header for text rendering, and fixes in sokol_gl.h:
    - a new utility header [**sokol_fontstash.h**](https://github.com/floooh/sokol/blob/master/util/sokol_fontstash.h)
      which implements a renderer for [fontstash.h](https://github.com/memononen/fontstash)
      on top of sokol_gl.h
    - **sokol_gl.h** updates:
        - Optimization: If no relevant state between two begin/end pairs has
        changed, draw commands will be merged into a single sokol-gfx draw
        call. This is especially useful for text- and sprite-rendering (previously,
        each begin/end pair would always result in one draw call).
        - Bugfix: When calling sgl_disable_texture() the previously active
        texture would still remain active which could lead to rendering
        artefacts. This has been fixed.
        - Feature: It's now possible to provide a custom shader in the
        'desc' argument of *sgl_make_pipeline()*, as long as the shader
        is "compatible" with sokol_gl.h, see the sokol_fontstash.h
        header for an example. This feature isn't "advertised" in the
        sokol_gl.h documentation because it's a bit brittle (for instance
        if sokol_gl.h updates uniform block structures, custom shaders
        would break), but it may still come in handy in some situations.

- **20-Aug-2019**: sokol_gfx.h has a couple new query functions to inspect the
  default values of resource-creation desc structures:

    ```c
    sg_buffer_desc sg_query_buffer_defaults(const sg_buffer_desc* desc);
    sg_image_desc sg_query_image_defaults(const sg_image_desc* desc);
    sg_shader_desc sg_query_shader_defaults(const sg_shader_desc* desc);
    sg_pipeline_desc sg_query_pipeline_defaults(const sg_pipeline_desc* desc);
    sg_pass_desc sg_query_pass_defaults(const sg_pass_desc* desc);
    ```
  These functions take a pointer to a resource creation desc struct that
  may contain zero-initialized values (to indicate default values) and
  return a new struct where the zero-init values have been replaced with
  concrete values. This is useful to inspect the actual creation attributes
  of a resource.

- **18-Aug-2019**:
    - Pixelformat and runtime capabilities modernization in sokol_gfx.h (breaking changes):
        - The list of pixel formats supported in sokol_gfx.h has been modernized,
          many new formats are available, and some formats have been removed. The
          supported pixel formats are now identical with what WebGPU provides,
          minus the SRGB formats (if SRGB conversion is needed it should be done
          in the pixel shader)
        - The pixel format list is now more "orthogonal":
            - one, two or four color components (R, RG, RGBA)
            - 8-, 16- or 32-bit component width
            - unsigned-normalized (no postfix), signed-normalized (SN postfix),
              unsigned-integer (UI postfix) and signed-integer (SI postfix)
              and float (F postfix) component types.
            - special pixel formats BGRA8 (default render target format on
              Metal and D3D11), RGB10A2 and RG11B10F
            - DXT compressed formats replaced with BC1 to BC7 (BC1 to BC3
              are identical to the old DXT pixel formats)
            - packed 16-bit formats (like RGBA4) have been removed
            - packed 24-bit formats (RGB8) have been removed
        - Use the new function ```sg_query_pixelformat()``` to get detailed
          runtime capability information about a pixelformat (for instance
          whether it is supported at all, can be used as render target etc...).
        - Use the new function ```sg_query_limits()``` to query "numeric limits"
          like maximum texture dimensions for different texture types.
        - The enumeration ```sg_feature``` and the function ```sg_query_feature()```
          has been replaced with the new function ```sg_query_features()```, which
          returns a struct ```sg_features``` (this contains a bool for each
          optional feature).
        - The default pixelformat for render target images and pipeline objects
          now depends on the backend:
            - for GL backends, the default pixelformat stays the same: RGBA8
            - for the Metal and D3D11 backends, the default pixelformat for
            render target images is now BGRA8 (the reason is because
            MTKView's pixelformat was always BGRA8 but this was "hidden"
            through an internal hack, and a BGRA swapchain is more efficient
            than RGBA in D3D11/DXGI)
        - Because of the above RGBA/BGRA change, you may see pixelformat validation
          errors in existing code if the code assumes that a render target image is
          always created with a default pixelformat of RGBA8.
    - Changes in sokol_app.h:
        - The D3D11 backend now creates the DXGI swapchain with BGRA8 pixelformat
          (previously: RGBA8), this allows more efficient presentation in some
          situations since no format-conversion-blit needs to happen.

- **18-Jul-2019**:
    - sokol_fetch.h has been fixed and can be used again :)

- **11-Jul-2019**:
    - Don't use sokol_fetch.h for now, the current version assumes that
      it is possible to obtain the content size of a file from the
      HTTP server without downloading the entire file first. Turns out
      that's not possible with vanilla HTTP when the web server serves
      files compressed (in that case the Content-Length is the _compressed_
      size, yet JS/WASM only has access to the uncompressed data).
      Long story short, I need to go back to the drawing board :)

- **06-Jul-2019**:
    - new header [sokol_fetch.h](https://github.com/floooh/sokol/blob/master/sokol_fetch.h) for asynchronously loading data.
        - make sure to carefully read the embedded documentation
        for making the best use of the header
        - two new samples: [simple PNG file loadng with stb_image.h](https://floooh.github.io/sokol-html5/loadpng-sapp.html) and  [MPEG1 streaming with pl_mpeg.h](https://floooh.github.io/sokol-html5/plmpeg-sapp.html)
    - sokol_gfx.h: increased SG_MAX_SHADERSTAGE_BUFFERS configuration
    constant from 4 to 8.

- **10-Jun-2019**: sokol_app.h now has proper "application quit handling":
    - a pending quit can be intercepted, for instance to show a "Really Quit?" dialog box
    - application code can now initiate a "soft quit" (interceptable) or
      "hard quit" (not interceptable)
    - on the web platform, the standard "Leave Site?" dialog box implemented
      by browsers can be shown when the user leaves the site
    - Android and iOS currently don't have any of those features (since the
      operating system may decide to terminate mobile applications at any time
      anyway, if similar features are added they will most likely have
      similar limitations as the web platform)
  For details, search for 'APPLICATION QUIT' in the sokol_app.h documentation
  header: https://github.com/floooh/sokol/blob/master/sokol_app.h

  The [imgui-highdpi-sapp](https://github.com/floooh/sokol-samples/tree/master/sapp)
  contains sample code for all new quit-related features.

- **08-Jun-2019**: some new stuff in sokol_app.h:
    - the ```sapp_event``` struct has a new field ```bool key_repeat```
    which is true when a keyboard event is a key-repeat (for the
    event types ```SAPP_EVENTTYPE_KEY_DOWN``` and ```SAPP_EVENTTYPE_CHAR```).
    Many thanks to [Scott Lembcke](https://github.com/slembcke) for
    the pull request!
    - a new function to poll the internal frame counter:
    ```uint64_t sapp_frame_count(void)```, previously the frame counter
    was only available via ```sapp_event```.
    - also check out the new [event-inspector sample](https://floooh.github.io/sokol-html5/wasm/events-sapp.html)

- **04-Jun-2019**: All sokol headers now recognize a config-define ```SOKOL_DLL```
  if sokol should be compiled into a DLL (when used with ```SOKOL_IMPL```)
  or used as a DLL. On Windows, this will prepend the public function declarations
  with ```__declspec(dllexport)``` or ```__declspec(dllimport)```.

- **31-May-2019**: if you're working with emscripten and fips, please note the
  following changes:

    https://github.com/floooh/fips#public-service-announcements

- **27-May-2019**: some D3D11 updates:
    - The shader-cross-compiler can now generate D3D bytecode when
    running on Windows, see the [sokol-shdc docs](https://github.com/floooh/sokol-tools/blob/master/docs/sokol-shdc.md) for more
details.
    - sokol_gfx.h no longer needs to be compiled with a
    SOKOL_D3D11_SHADER_COMPILER define to enable shader compilation in the
    D3D11 backend. Instead, the D3D shader compiler DLL (d3dcompiler_47.dll)
    will be loaded on-demand when the first HLSL shader needs to be compiled.
    If an application only uses D3D shader byte code, the compiler DLL won't
    be loaded into the process.

- **24-May-2019** The shader-cross-compiler can now generate Metal byte code
for macOS or iOS when the build is running on macOS. This is enabled
automatically with the fips-integration files in [sokol-tools-bin](https://github.com/floooh/sokol-tools-bin),
see the [sokol-shdc docs](https://github.com/floooh/sokol-tools/blob/master/docs/sokol-shdc.md) for more
details.

- **16-May-2019** two new utility headers: *sokol_cimgui.h* and *sokol_gfx_cimgui.h*,
those are the same as their counterparts sokol_imgui.h and sokol_gfx_imgui.h, but
use the [cimgui](https://github.com/cimgui/cimgui) C-API for Dear ImGui. This
is useful if you don't want to - or cannot - use C++ for creating Dear ImGui UIs.

    Many thanks to @prime31 for contributing those!

    sokol_cimgui.h [is used
here](https://floooh.github.io/sokol-html5/wasm/cimgui-sapp.html), and
sokol_gfx_cimgui.h is used for the [debugging UI
here](https://floooh.github.io/sokol-html5/wasm/sgl-microui-sapp-ui.html)

- **15-May-2019** there's now an optional shader-cross-compiler solution for
sokol_gfx.h: [see here for details](https://github.com/floooh/sokol-tools/blob/master/docs/sokol-shdc.md).
This is "V1.0" with two notable features missing:

    - an include-file feature for GLSL shaders
    - compilation to Metal- and D3D-bytecode (currently
      only source-code generation is supported)

    The [sokol-app samples](https://floooh.github.io/sokol-html5/) have been
    ported to the new shader-cross-compilation, follow the ```src``` and
    ```glsl``` links on the specific sample webpages to see the C- and GLSL-
    source-code.

- **02-May-2019** sokol_gfx.h has a new function ```sg_query_backend()```, this
will return an enum ```sg_backend``` identifying the backend sokol-gfx is
currently running on, which is one of the following values:

    - SG_BACKEND_GLCORE33
    - SG_BACKEND_GLES2
    - SG_BACKEND_GLES3
    - SG_BACKEND_D3D11
    - SG_BACKEND_METAL_MACOS
    - SG_BACKEND_METAL_IOS

    When compiled with SOKOL_GLES3, sg_query_backend() may return SG_BACKEND_GLES2
    when the runtime platform doesn't support GLES3/WebGL2 and had to fallback
    to GLES2/WebGL2.

    When compiled with SOKOL_METAL, sg_query_backend() will return SG_BACKEND_METAL_MACOS
    when the compile target is macOS, and SG_BACKEND_METAL_IOS when the target is iOS.

- **26-Apr-2019** Small but breaking change in **sokol_gfx.h** how the vertex
layout definition in sg_pipeline_desc works:

    Vertex component names and semantics (needed by the GLES2 and D3D11 backends) have moved from ```sg_pipeline_desc``` into ```sg_shader_desc```.

    This may seem like a rather pointless small detail to change, especially
    for breaking existing code, but the whole thing will make a bit more
    sense when the new shader-cross-compiler will be integrated which I'm
    currently working on (here: https://github.com/floooh/sokol-tools).

    While working on getting reflection data out of the shaders (e.g. what
    uniform blocks and textures the shader uses), it occurred to me that
    vertex-attribute-names and -semantics are actually part of the reflection
    info and belong to the shader, not to the vertex layout in the pipeline
    object (which only describes how the incoming vertex data maps to
    vertex-component **slots**. Instead of (optionally) mapping this
    association through a name, the pipeline's vertex layout is now always
    strictly defined in terms of numeric 'bind slots' for **all** sokol_gfx.h
    backends. For 3D APIs where the vertex component slot isn't explicitly
    defined in the shader language (GLES2/WebGL, D3D11, and optionally
    GLES3/GL), the shader merely offers a lookup table how vertex-layout
    slot-indices map to names/semantics (and the underlying 3D API than maps
    those names back to slot indices, which shows that Metal and GL made the
    right choice defining the slots right in the shader).

    Here's how the code changes (taken from the triangle-sapp.c sample):

    **OLD**:
    ```c
    /* create a shader */
    sg_shader shd = sg_make_shader(&(sg_shader_desc){
        .vs.source = vs_src,
        .fs.source = fs_src,
    });

    /* create a pipeline object (default render states are fine for triangle) */
    pip = sg_make_pipeline(&(sg_pipeline_desc){
        /* if the vertex layout doesn't have gaps, don't need to provide strides and offsets */
        .shader = shd,
        .layout = {
            .attrs = {
                [0] = { .name="position", .sem_name="POS", .format=SG_VERTEXFORMAT_FLOAT3 },
                [1] = { .name="color0", .sem_name="COLOR", .format=SG_VERTEXFORMAT_FLOAT4 }
            }
        },
    });
    ```

    **NEW**:
    ```c
        /* create a shader */
        sg_shader shd = sg_make_shader(&(sg_shader_desc){
            .attrs = {
                [0] = { .name="position", .sem_name="POS" },
                [1] = { .name="color0", .sem_name="COLOR" }
            },
            .vs.source = vs_src,
            .fs.source = fs_src,
        });

        /* create a pipeline object (default render states are fine for triangle) */
        pip = sg_make_pipeline(&(sg_pipeline_desc){
            /* if the vertex layout doesn't have gaps, don't need to provide strides and offsets */
            .shader = shd,
            .layout = {
                .attrs = {
                    [0].format=SG_VERTEXFORMAT_FLOAT3,
                    [1].format=SG_VERTEXFORMAT_FLOAT4
                }
            },
        });
    ```

    ```sg_shader_desc``` has a new embedded struct ```attrs``` which
    contains a vertex attribute _name_ (for GLES2/WebGL) and
    _sem_name/sem_index_ (for D3D11). For the Metal backend this struct is
    ignored completely, and for GLES3/GL it is optional, and not required
    when the vertex shader inputs are annotated with ```layout(location=N)```.

    The remaining attribute description members in ```sg_pipeline_desc``` are:
    - **.format**: the format of input vertex data (this can be different
          from the vertex shader's inputs when data is extended during
          vertex fetch (e.g. input can be vec3 while the vertex shader
          expects vec4)
    - **.offset**: optional offset of the vertex component data (not needed
          when the input vertex has no gaps between the components)
    - **.buffer**: the vertex buffer bind slot if the vertex data is coming
          from different buffers

    Also check out the various samples:

    - for GLSL (explicit slots via ```layout(location=N)```): https://github.com/floooh/sokol-samples/tree/master/glfw
    - for D3D11 (semantic names/indices): https://github.com/floooh/sokol-samples/tree/master/d3d11
    - for GLES2: (vertex attribute names): https://github.com/floooh/sokol-samples/tree/master/html5
    - for Metal: (explicit slots): https://github.com/floooh/sokol-samples/tree/master/metal
    - ...and all of the above combined: https://github.com/floooh/sokol-samples/tree/master/sapp

- **19-Apr-2019** I have replaced the rather inflexible render-state handling
in **sokol_gl.h** with a *pipeline stack* (like the GL matrix stack, but with
pipeline-state-objects), along with a couple of other minor API tweaks.

    These are the new pipeline-stack functions:
    ```c
    sgl_pipeline sgl_make_pipeline(const sg_pipeline_desc* desc);
    void sgl_destroy_pipeline(sgl_pipeline pip);
    void sgl_default_pipeline(void);
    void sgl_load_pipeline(sgl_pipeline pip);
    void sgl_push_pipeline(void);
    void sgl_pop_pipeline(void);
    ```

    A pipeline object is created just like in sokol_gfx.h, but without shaders,
    vertex layout, pixel formats, primitive-type and sample count (these details
    are filled in by the ```sgl_make_pipeline()``` wrapper function. For instance
    to create a pipeline object for additive transparency:

    ```c
    sgl_pipeline additive_pip = sgl_make_pipeline(&(sg_pipeline_desc){
        .blend = {
            .enabled = true,
            .src_factor_rgb = SG_BLENDFACTOR_ONE,
            .dst_factor_rgb = SG_BLENDFACTOR_ONE
        }
    });
    ```

    And to render with this, simply call ```sgl_load_pipeline()```:

    ```c
    sgl_load_pipeline(additive_pip);
    sgl_begin_triangles();
    ...
    sgl_end();
    ```

    Or to preserve and restore the previously active pipeline state:

    ```c
    sgl_push_pipeline();
    sgl_load_pipeline(additive_pip);
    sgl_begin_quads();
    ...
    sgl_end();
    sgl_pop_pipeline();
    ```

    You can also load the 'default pipeline' explicitly on the top of the
    pipeline stack with ```sgl_default_pipeline()```.

    The other API change is:

    - ```sgl_state_texture(bool b)``` has been replaced with ```sgl_enable_texture()```
      and ```sgl_disable_texture()```

    The code samples have been updated accordingly:

    - [sgl-sapp.c](https://github.com/floooh/sokol-samples/blob/master/sapp/sgl-sapp.c)
    - [sgl-lines-sapp.c](https://github.com/floooh/sokol-samples/blob/master/sapp/sgl-lines-sapp.c)
    - [sgl-microui-sapp.c](https://github.com/floooh/sokol-samples/blob/master/sapp/sgl-microui-sapp.c)

- **01-Apr-2019** (not an April Fool's joke): There's a new **sokol_gl.h**
util header which implements an 'OpenGL-1.x-in-spirit' rendering API on top
of sokol_gfx.h (vertex specification via begin/end, and a matrix stack). This is
only a small subset of OpenGL 1.x, mainly intended for debug-visualization or
simple tasks like 2D UI rendering. As always, sample code is in the
[sokol-samples](https://github.com/floooh/sokol-samples) project.

- **15-Mar-2019**: various Dear ImGui related changes:
    - there's a new utility header sokol_imgui.h with a simple drop-in
      renderer for Dear ImGui on top of sokol_gfx.h and sokol_app.h
      (sokol_app.h is optional, and only used for input handling)
    - the sokol_gfx_imgui.h debug inspection header no longer
      depends on internal data structures and functions of sokol_gfx.h, as such
      it is now a normal *utility header* and has been moved to the *utils*
      directory
    - the implementation macro for sokol_gfx_imgui.h has been changed
      from SOKOL_IMPL to SOKOL_GFX_IMGUI_IMPL (so when you suddenly get
      unresolved linker errors, that's the reason)
    - all headers now have two preprocessor defines for the declaration
      and implementation (for instance in sokol_gfx.h: SOKOL_GFX_INCLUDED
      and SOKOL_GFX_IMPL_INCLUDED) these are checked in the utility-headers
      to provide useful error message when dependent headers are missing

- **05-Mar-2019**: sokol_gfx.h now has a 'trace hook' API, and I have started
implementing optional debug-inspection-UI headers on top of Dear ImGui:
    - sokol_gfx.h has a new function *sg_install_trace_hooks()*, this allows
      you to install a callback function for each public sokol_gfx.h function
      (and a couple of error callbacks). For more details, search for "TRACE HOOKS"
      in sokol_gfx.h
    - when creating sokol_gfx.h resources, you can now set a 'debug label'
      in the desc structure, this is ignored by sokol_gfx.h itself, but is
      useful for debuggers or profilers hooking in via the new trace hooks
    - likewise, two new functions *sg_push_debug_group()* and *sg_pop_debug_group()*
      can be used to group related drawing functions under a name, this
      is also ignored by sokol_gfx.h itself and only useful when hooking
      into the API calls
    - I have started a new 'subproject' in the 'imgui' directory, this will
      contain a slowly growing set of optional debug-inspection-UI headers
      which allow to peek under the hood of the Sokol headers. The UIs are
      implemented with [Dear ImGui](https://github.com/ocornut/imgui). Again,
      see the README in the 'imgui' directory and the headers in there
      for details, and check out the live demos on the [Sokol Sample Webpage](https://floooh.github.io/sokol-html5/)
      (click on the little UI buttons in the top right corner of each thumbnail)

- **21-Feb-2019**: sokol_app.h and sokol_audio.h now have an alternative
set of callbacks with user_data arguments. This is useful if you don't
want or cannot store your own application state in global variables.
See the header documentation in sokol_app.h and sokol_audio.h for details,
and check out the samples *sapp/noentry-sapp.c* and *sapp/modplay-sapp.c*
in https://github.com/floooh/sokol-samples

- **19-Feb-2019**: sokol_app.h now has an alternative mode where it doesn't
"hijack" the platform's main() function. Search for SOKOL_NO_ENTRY in
sokol_app.h for details and documentation.

- **26-Jan-2019**: sokol_app.h now has an Android backend contributed by
  [Gustav Olsson](https://github.com/gustavolsson)!
  See the [sokol-samples readme](https://github.com/floooh/sokol-samples/blob/master/README.md)
  for build instructions.

- **21-Jan-2019**: sokol_gfx.h - pool-slot-generation-counters and a dummy backend:
    - Resource pool slots now have a generation-counter for the resource-id
      unique-tag, instead of a single counter for the whole pool. This allows
      to create many more unique handles.
    - sokol_gfx.h now has a dummy backend, activated by defining SOKOL_DUMMY_BACKEND
      (instead of SOKOL_METAL, SOKOL_D3D11, ...), this allows to write
      'headless' tests (and there's now a sokol-gfx-test in the sokol-samples
      repository which mainly tests the resource pool system)

- **12-Jan-2019**: sokol_gfx.h - setting the pipeline state and resource
bindings now happens in separate calls, specifically:
    - *sg_apply_draw_state()* has been replaced with *sg_apply_pipeline()* and
    *sg_apply_bindings()*
    - the *sg_draw_state* struct has been replaced with *sg_bindings*
    - *sg_apply_uniform_block()* has been renamed to *sg_apply_uniforms()*

All existing code will still work. See [this blog
post](https://floooh.github.io/2019/01/12/sokol-apply-pipeline.html) for
details.

- **29-Oct-2018**:
    - sokol_gfx.h has a new function **sg_append_buffer()** which allows to
    append new data to a buffer multiple times per frame and interleave this
    with draw calls. This basically implements the
    D3D11_MAP_WRITE_NO_OVERWRITE update strategy for buffer objects. For
    example usage, see the updated Dear ImGui samples in the [sokol_samples
    repo](https://github.com/floooh/sokol-samples)
    - the GL state cache in sokol_gfx.h handles buffers bindings in a
    more robust way, previously it might have happened that the
    buffer binding gets confused when creating buffers or updating
    buffer contents in the render loop

- **17-Oct-2018**: sokol_args.h added

- **26-Sep-2018**: sokol_audio.h ready for prime time :)

- **11-May-2018**: sokol_gfx.h now autodetects iOS vs MacOS in the Metal
backend during compilation using the standard define TARGET_OS_IPHONE defined
in the TargetConditionals.h system header, please replace the old
backend-selection defines SOKOL_METAL_MACOS and SOKOL_METAL_IOS with
**SOKOL_METAL**

- **20-Apr-2018**: 3 new context-switching functions have been added
to make it possible to use sokol together with applications that
use multiple GL contexts. On D3D11 and Metal, the functions are currently
empty. See the new section ```WORKING WITH CONTEXTS``` in the sokol_gfx.h
header documentation, and the new sample [multiwindow-glfw](https://github.com/floooh/sokol-samples/blob/master/glfw/multiwindow-glfw.c)

- **31-Jan-2018**: The vertex layout declaration in sg\_pipeline\_desc had
some fairly subtle flaws and has been changed to work like Metal or Vulkan.
The gist is that the vertex-buffer-layout properties (vertex stride,
vertex-step-rate and -step-function for instancing) is now defined in a
separate array from the vertex attributes. This removes some brittle backend
code which tries to guess the right vertex attribute slot if no attribute
names are given, and which was wrong for shader-code-generation pipelines
which reorder the vertex attributes (I stumbled over this when porting the
Oryol Gfx module over to sokol-gfx). Some code samples:

```c
// a complete vertex layout declaration with a single input buffer
// with two vertex attributes
sg_pipeline pip = sg_make_pipeline(&(sg_pipeline_desc){
    .layout = {
        .buffers = {
            [0] = {
                .stride = 20,
                .step_func = SG_VERTEXSTEP_PER_VERTEX,
                .step_rate = 1
            }
        },
        .attrs = {
            [0] = {
                .name = "pos",
                .offset = 0,
                .format = SG_VERTEXFORMAT_FLOAT3,
                .buffer_index = 0
            },
            [1] = {
                .name = "uv",
                .offset = 12,
                .format = SG_VERTEXFORMAT_FLOAT2,
                .buffer_index = 0
            }
        }
    },
    ...
});

// if the vertex layout has no gaps, we can get rid of the strides and offsets:
sg_pipeline pip = sg_make_pipeline(&(sg_pipeline_desc){
    .layout = {
        .buffers = {
            [0] = {
                .step_func = SG_VERTEXSTEP_PER_VERTEX,
                .step_rate=1
            }
        },
        .attrs = {
            [0] = {
                .name = "pos",
                .format = SG_VERTEXFORMAT_FLOAT3,
                .buffer_index = 0
            },
            [1] = {
                .name = "uv",
                .format = SG_VERTEXFORMAT_FLOAT2,
                .buffer_index = 0
            }
        }
    },
    ...
});

// we can also get rid of the other default-values, which leaves buffers[0]
// as all-defaults, so it can disappear completely:
sg_pipeline pip = sg_make_pipeline(&(sg_pipeline_desc){
    .layout = {
        .attrs = {
            [0] = { .name = "pos", .format = SG_VERTEXFORMAT_FLOAT3 },
            [1] = { .name = "uv", .format = SG_VERTEXFORMAT_FLOAT2 }
        }
    },
    ...
});

// and finally on GL3.3 and Metal and we don't need the attribute names
// (on D3D11, a semantic name and index must be provided though)
sg_pipeline pip = sg_make_pipeline(&(sg_pipeline_desc){
    .layout = {
        .attrs = {
            [0] = { .format = SG_VERTEXFORMAT_FLOAT3 },
            [1] = { .format = SG_VERTEXFORMAT_FLOAT2 }
        }
    },
    ...
});
```

Please check the sample code in https://github.com/floooh/sokol-samples for
more examples!

Enjoy!
