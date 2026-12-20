# Project structure

````text
.
├── CMakeLists.txt
├── cmake/
│   └── WaylandScanner.cmake          # wraps wayland-scanner as CMake custom commands
├── protocol/                         # vendored protocol XML (not shipped by wayland-protocols)
│   ├── wlr-layer-shell-unstable-v1.xml
│   └── wlr-screencopy-unstable-v1.xml
├── src/
│   ├── main.c                        # daemon entrypoint, IPC-driven toggle loop
│   ├── wayland_state.h/.c            # connection, registry, seat/output tracking, poll-based event loop
│   ├── layer_surface.h/.c            # wlr-layer-shell overlay, zoom/pan, Cursor Highlight, GL draw
│   ├── annotations.h/.c              # shape annotation state (arrow/rect), screen↔buffer mapping
│   ├── help.h/.c                     # help panel copy (keybind list)
│   ├── font8x8_basic.h               # public-domain 8x8 bitmap font for the help panel
│   ├── capture.h/.c                  # one-shot screen capture via wlr-screencopy
│   ├── shm_buffer.h/.c               # shared-memory pixel buffer allocation helper
│   ├── egl_context.h/.c              # EGL display / context / window-surface setup
│   ├── export.c/h                    # export to BMP/PNG 
│   ├── keybinds.c/h                  # custom keybinds 
│   ├── gl_renderer.h/.c              # OpenGL ES 2 shaders, texture upload, spotlight, annotations, help
│   ├── ipc_server.h/.c               # Unix socket server, parses toggle/loupe/quit commands
│   ├── input.h/.c                    # pointer/keyboard: pan, zoom, Tab, annotate, help, key-repeat, Esc
│   ├── config.h/.c                   # config discovery, defaults, validation and loading
│   ├── config_watch.h/.c             # inotify-based watch on the config directory, drives hot-reload
│   ├── toml.h/.c                     # minimal TOML parser used by the config loader
│   ├── version.h.in                  # CMake-configured version string (git describe)
│   └── logo.c/h                      # ASCII logo 
├── ctl/
│   └── miructl.c                     # thin socket client, no Wayland dependency
├── shaders/
│   ├── quad.vert/.frag               # The vertical/fragment shaders for the main quad.
│   ├── line.vert/.frag               # The vertical/fragment shaders for the line texture.
│   └── spotlight.vert/.frag          # The vertical/fragment shaders for the spotlight 
├── tests/                            # unit tests (acutest), built with -DMIRU_BUILD_TESTS=ON
│   ├── CMakeLists.txt                # fetches acutest.h and registers the tests with CTest
│   ├── test_annotations.c            # annotation state, undo/redo, coordinate mapping
│   ├── test_keybinds.c               # keybind parsing, matching, formatting, config round-trip
│   ├── test_toml.c                   # TOML parser edge cases
│   └── test_util.h                   # shared helpers (temp files)
├── scripts/
│   └── sanitize.sh                   # ASan/UBSan, GCC analyzer and Valgrind checks (hook, CI, Grimoire) 
└── Grimoire.toml                     # dev task runner (build/run/install/clean)
````
