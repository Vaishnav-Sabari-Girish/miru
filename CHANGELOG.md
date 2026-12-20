
## v0.17.0 - 2026-12-20







### :rocket: New features

- **(help)** Added `help.h` for `--help` outputs

- **(toml)** Made toml header-only

- **(ripple_click)** Added ripple when clicked

- **(export)** Add jpeg and webp exports

- **(loupe)** Made export for loupe region specific






### :bug: Bug fixes

- **(keybinds)** Keybind could override `quit`

- **(spotlight)** Spotlight exit animation














### :art: Styling

- **(help)** Add version to help window










### :test_tube: Tests

- **(tests)** Add unit tests



### :tada: New Contributors
- @yvnth made their first contribution
## v0.16.0 - 2026-11-22







### :rocket: New features

- **(spotlight)** Cursor follow for spotlight added

- **(contributors)** Add contributors command

- **(memory_safety)** Add memory-safety checks (ASan/UBSan+analyzer)






### :bug: Bug fixes

- **(hyprland)** Hyprland standalone spotlight bug

- **(loupe)** Loupe mode left-edge bug














### :art: Styling

- **(shaders)** Moved shaders to separate files











## v0.15.0 - 2026-11-06







### :rocket: New features

- **(pip)** Add a minimap (picture-in-picture)

- **(keybinds_configurable)** Made keybinds configurable

- **(output)** Open the overlay on the focused output






### :bug: Bug fixes

- **(capture)** Rotate frames to match the output transform























### :tada: New Contributors
- @hosaka made their first contribution
## v0.14.0 - 2026-10-28







### :rocket: New features

- **(config)** Add freehand to config

- **(annotate)** Add freehand drawing tool

- **(config)** Interactive config generator


























### :test_tube: Tests

- **(hooks)** Updated githooks



## v0.13.0 - 2026-10-20







### :rocket: New features

- **(flip)** Status badge flips when cursor is at it's position

- **(badge)** Add a status badge to show zoom factor and tool

- **(filter)** Add color filters (grayscale, invert, contrast)

- **(export)** Added notification of export

- **(export)** Added png export and also made it configurable

- **(loupe)** Add circle/ellipse loupe shapes



























## v0.12.0 - 2026-10-13







### :rocket: New features

- **(annotate)** Configuration annotations via `[annotate]` in config

- **(undo_redo)** Add undo and redo for annotations

- **(export)** Export current view to `.bmp` image file

- **(annotate)** Add line, ellipse and circle annotations

- **(zoom)** Configurable upscale (nearest/linear/bicubic)

- **(spotlight)** Standalone click-through dim overlay






### :bug: Bug fixes

- **(gl)** Match internal format for BGRA texture upload

- **(trigger)** Trigger Build














### :art: Styling

- **(lint)** Fixed linting warnings











## v0.11.0 - 2026-09-27











### :bug: Bug fixes

- **(pointer_mapping)** Correct fractional pointer mapping

- **(fractional_scaling)** Fractional scaling overlay issue fixed














### :art: Styling

- **(logs)** Replace `fprintf` with logging macros

- **(clang-tidy)** Add clang-tidy for linting











## v0.10.0 - 2026-09-22







### :rocket: New features

- **(cursor)** Toggle cursor






### :bug: Bug fixes

- **(text_size)** Text size now changes with zoom














### :art: Styling

- **(hook)** Added to pre-commit hook

- **(cmake-format)** Add format file for CMake






### :hammer: Build

- **(c23)** Prefer c23 over c11, but with fallback to c11







## v0.9.0 - 2026-09-11







### :rocket: New features

- **(refresh)** Refresh overlay

- **(loupe)** Add rectangle loupe mode

- **(momentum)** Add zoom momentum



























## v0.8.0 - 2026-09-03







### :rocket: New features

- **(numpad)** Add numpad key support for text annotation

- **(text)** Text annotations in annotation mode

- **(smooth_zoom)** Made zoom smooth like butter

- **(help)** Add help overlay (SHIFT+H / ?)






### :bug: Bug fixes

- **(shadowing)** Fix text overlay shadow in help section

- **(help_text_size)** Made help popup smaller























### :tada: New Contributors
- @medrinnn made their first contribution
## v0.7.0 - 2026-08-29







### :rocket: New features

- **(annotations)** Rectangle and arrow






### :bug: Bug fixes

- **(annotations)** Annotations now work perfectly

- **(input)** Open zoom view at last known pointer position

- **(input)** Seed zoom view at pointer instead of screen center























## v0.6.0 - 2026-08-20







### :rocket: New features

- **(cursor)** `show_cursor` implemented

- **(smooth)** Cursor highlight zoom made smoother

- **(ch)** Change cursor highlight when zoomed

- **(animation_speed)** Add animation_speed as a parameter in config

- **(animation)** Cursor highlight mode entry and exit is now animated






### :bug: Bug fixes

- **(expf)** Expf not found error fixed

- **(gl_renderer)** Correct color order for screencopy channels























## v0.5.0 - 2026-08-15







### :rocket: New features

- **(flake)** Flake.nix updated

- **(gpu)** Zooming now uses the GPU for a more smoother experience

- **(smooth_zoom)** Smooth zoom

- **(man_pages)** Add man pages






### :bug: Bug fixes

- **(display)** Fixed the weird display bug due to gl_renderer























## v0.4.1 - 2026-08-07











### :bug: Bug fixes

- **(ci)** Variable unravelling in package step

- **(ci)** Install file package in build step














### :art: Styling

- **(cliff)** Changelog changed











## v0.4.0 - 2026-08-05







### :rocket: New features

- **(config_hot_reload)** Add hot-reloading during config changes






### :bug: Bug fixes

- **(color)** Color inversion in MangoWM

- **(conversion)** Conversion is kept within allocated rows

- **(mangowm)** Pixel error

- **(config)** Config removal/recreation fixed

- **(config_watch)** Fix watch retry

- **(periodic)** Try re-add periodically in case the watch is removed

- **(overflow)** Overlow is now a reload trigger

- **(out-of-range)** Fixed out-of-range conditions

- **(ipc)** Harden the lockfile fallback against symlink and pre-owned-file attacks

- **(ipc)** Remove redundant, buggy connect-probe now that flock covers it

- **(ipc)** Scope the lockfile fallback by UID instead of a fixed /tmp path

- **(ipc)** Atomic single-instance lock, detect `POLLHUP/POLLERR` as fatal

- **(daemon)** Exit nonzero on lost Wayland connection, refuse second instance

- **(mangowm)** Unknown pixel error










### :recycle: Refactoring

- **(types)** Replace int-as-boolean fields with real bool across the codebase















## v0.3.0 - 2026-07-30







### :rocket: New features

- **(spotlight_mode)** Add spotlight mode

- **(config)** Add robust TOML configuration support

- **(config)** Add TOML configuration support






### :bug: Bug fixes

- **(range)** Out of range channel conversion fixed

- **(spotlight)** Fixed the lag and weird movements.

- **(toml)** Clear current_section to avoid malformed headers























## v0.2.0 - 2026-07-26







### :rocket: New features

- **(wasd)** W/a/s/d for panning as alternatives to arrow keys

- **(continuous)** Long press  continuous panning/zooming added

- **(input)** Add continuous key presses for zoom and panning

- **(arrow)** Add arrow key support for panning

- **(nix)** Tested flake.nix

- **(logo)** Optimize logo rendering

- **(help)** Help for miructl too added

- **(help)** Add help output






### :bug: Bug fixes

- **(interval)** Rounding up interval upto 1ms

- **(input)** Make arrow panning zoom-aware and clamp viewport bounds

- **(capture)** Support ABGR8888 and XBGR8888 screencopy formats

- **(make)** You can now use `make` to also compile























## v0.1.0 - 2026-07-19







### :rocket: New features

- **(zoom)** The zoom now works

- **(ipc)** Keybind-driven toggle for the overlay, replaces always-on/continuous recapture

- **(logo)** Add ansi logo to `-v` output

- **(render)** Continuous re-capture of the overlay while displayed

- **(render)** Continuous re-capture of the overlay while displayed

- **(render)** Blit captured frame into the layer surface

- **(capture)** Add one-shot screencopy frame capture

- **(surface)** Render a fullscreen layer-shell overlay surface (bug fixes)

- **(surface)** Render a fullscreen layer-shell overlay surface

- **(core)** Bootstrap Wayland connection and registry binding

- **(initial)** Initial commit






### :bug: Bug fixes

- **(surface)** Clear configured flag on reconfigure allocation failure

- **(surface)** Real double-buffering instead of a single reused wl_buffer

- **(input)** Decouple pointer/keyboard events from rendering, add missing listener stubs

- **(ipc)** Bound accepted-client read via poll instead of unbounded/2s blocking read

- **(ipc)** Address socket/dispatch review findings

- **(surface)** Pin layer surface to the same output the capture used

- **(shm)** Guard width overflow in shm_buffer_create_stride directly

- **(capture)** Address screencopy review findings

- **(functions)** Wrong function names














### :art: Styling

- **(fmt)** Add formatting rules






### :hammer: Build

- **(tag)** Removed git commit hash from version_number

- **(version_number)** Add a `--version` flag to `miru-daemon`







### :tada: New Contributors
- @Vaishnav-Sabari-Girish made their first contribution
- @ made their first contribution in [#9](https://codeberg.org/Vaishnav-Sabari-Girish/miru/pulls/9)
