MIRU-DAEMON(1) "Miru" "miru-daemon Manual"

# NAME

miru-daemon - Wayland-native screen magnifier and cursor spotlight daemon

# SYNOPSIS

*miru-daemon* [options]

# DESCRIPTION

*miru-daemon* is a long-running Wayland client. It connects to the compositor,
listens on a Unix socket, and stays idle until *miructl*(1) sends a command.

On *toggle*, it captures one frame via *wlr-screencopy*, shows it in a
fullscreen *wlr-layer-shell* overlay, and lets you zoom, pan, highlight the
cursor, draw simple annotations, and open an on-screen help panel. A second
*toggle* (or *Esc* when help is closed) tears the overlay down. The underlying
desktop is not continuously re-captured while the overlay is visible.

Control is only through *miructl*(1) (*toggle* / *quit*). Global hotkeys must
be bound in the compositor to run *miructl toggle*.

# OPTIONS

*-h*, *--help*
	Print usage and exit.

*-v*, *--version*
	Print version, then exit.

*--gen-config*, *--interactive*
	walk through options and write *$XDG_CONFIG_HOME/miru/config.toml*.

# COMMANDS (via miructl)

See *miructl*(1). Typical usage:

	miructl toggle

	miructl quit

# ENVIRONMENT

*MIRU_DEBUG*
	If set to a non-zero value (e.g. *1*), print verbose diagnostics (input,
	zoom, texture upload, annotate/help toggles, and similar). Unset or *0*
	for normal logging.

*WAYLAND_DISPLAY*, *XDG_RUNTIME_DIR*
	Standard Wayland / runtime directory variables. The control socket is
	*$XDG_RUNTIME_DIR/miru.sock*.

*XDG_CONFIG_HOME*
	If set, config is read from *$XDG_CONFIG_HOME/miru/config.toml*;
	otherwise *$HOME/.config/miru/config.toml*.

# CONFIGURATION

Config path:

	$XDG_CONFIG_HOME/miru/config.toml
	# or
	$HOME/.config/miru/config.toml

The directory and a default file are created on first launch. The file is
watched; most options hot-reload without restarting the daemon.

Default:

```
[zoom]
factor = 2.0
increment = 0.25
max_factor = 10.0
smooth = false
upscale = "bicubic"

[spotlight]
radius = 250
dim = 0.65
softness = 20
animation_speed = 14.0
radius_step = 20.0
esc_quit = true

[general]
show_cursor = true
status_badge = false

[annotate]
default = "rect"
thickness = 4.0
color = "ff3333"
text_color = "ffd933"
text_size = 1.0

[loupe]
shape = "rect"

[export]
format = "png"

[filter]
default = "none"

[pip]
enabled = false
corner = "bottom-right"
size = 0.2
margin = 16

[ripple]
enabled = true
radius = 60
duration = 500
color = "ff8000"

[keybinds]
quit = "Esc"
help = "SHIFT+H, SHIFT+Slash"
export = "SHIFT+E"
refresh = "SHIFT+R"
toggle_cursor = "SHIFT+C"
toggle_highlight = "Tab"
annotate = "SHIFT+A"
toggle_pip = "SHIFT+P"
status_badge = "B"
cycle_filter = "F"
zoom_in = "Equal, SHIFT+Equal, KPPlus"
zoom_out = "Minus, SHIFT+Minus, KPMinus"
radius_up = "CTRL+Equal, CTRL+SHIFT+Equal, CTRL+KPPlus"
radius_down = "CTRL+Minus, CTRL+SHIFT+Minus, CTRL+KPMinus"
pan_left = "Left, A"
pan_right = "Right, D"
pan_up = "Up, W"
pan_down = "Down, S"
tool_arrow = "W"
tool_ellipse = "O"
tool_line = "L"
tool_rect = "R"
tool_text = "T"
tool_freehand = "P"
clear = "C"
undo = "CTRL+Z"
redo = "CTRL+Y, CTRL+SHIFT+Z"
```

*[zoom]*
	- *factor* — initial zoom on each toggle-on (min 1.0).  
	- *increment* — zoom step for keys/scroll.  
	- *max_factor* — maximum zoom.  
	- *smooth* — interpolate zoom/pan when true.
	- *upscale* - Choose between *linear*/*normal*/*bicubic* for upscaling

*[spotlight]* (Cursor Highlight while magnifier is active, toggled with Tab)
	- *radius*, *dim*, *softness* — circle size, outside darkness, edge feather.  
	- *animation_speed* — ease in/out speed for Tab.  
	- *radius_step* — step for Shift+Plus/Minus and Ctrl+scroll.
	- *esc_quit* - uses *ESC* for quitting standalone spotlight mode.

*[general]*
	- *show_cursor* — hide the hardware cursor while the overlay is active when
		false (compositor-dependent).
	- *status_badge* - Choose to display the status badge (*true/false*)

*[annotate]*
	- *default* - Default shape when entering annotation mode.
	- *thickness* - Thickness of the stroke (1-8).
	- *color* - Hex RGB for annotation.
	- *text_size* - Size of annotation text (0.25 - 8.0).
	- *text_color* - Hex RGB for annotation text.

*[loupe]*
	*shape* - Default shape when entering loupe mode

*[export]*
	*format* - File format of exported image (png, bmp, jpeg, webp)

*[filter]*
	*default* - The default image filter to apply when the overlay is active.

*[pip]*
	- *enabled* - Shows the PIP minimap when the overlay opens (*true/false*).
	- *corner* - *top-left, top-right, bottom-left, bottom-right*.
	- *size* - Width of the minimap as a fraction of the screen Width (0.05 - 0.5).
	- *margin* - Distance from the screen edge in pixels.

*[ripple]*
	- *enabled* - Shows ripple when clicked (*true/false*)
	- *radius* - Radius of the ripple
	- *duration* - Duration of the ripple
	- *color* - Color of the ripple

*[keybinds]*
	Rebinds the keys used while the overlay is active, e.g.
	*help* = *"SHIFT+T"* or *export = "E, CTRL+S"*. A value is comma-separated.
	You can use upto 4 bindings for each action; each is an optional
	*SHIFT+*/*CTRL+* prefix followed by a key name (*A*, *Esc*, *Tab*,
	*Equal*...). Use *"none"* to unbind an action. These keys are unrelated to the
	compositor-level keybinds used to toggle the overlay.

Full detail:
https://codeberg.org/Vaishnav-Sabari-Girish/miru#configuration

# CONTROLS (while overlay is active)

The keys below are the defaults and can be changed in the *[keybinds]* section
of the config file.

*Mouse move*
	Pan.

*Scroll* or *+* / *-*
	Zoom.

*WASD* / *arrow keys*
	Pan (key repeat supported).

*Tab*
	Toggle Cursor Highlight.

*Shift+Plus* / *Shift+Minus* or *Ctrl+scroll*
	Adjust highlight radius.

*Shift+A*
	Toggle annotate mode (pan frozen; orange frame).  
	*W* — arrow tool; *R* — rectangle; drag LMB — place; *CTRL+Z/Y* - Undo/Redo; *P* - freehand; *C* — clear.

*B*
	Toggle Status Badge (Displays the zoom factor and the annotation tool chosen).

*Shift+P*
	Toggle the PIP minimap; a small unzoomed copy of the captured screen with the
	visible area outlined and the pointer marked.

*F*
	Shift between different image filters (Normal, Grayscale, Inverted/Negative,
	High Contrast).

*Shift+H* or *?*
	Toggle help panel. *Esc* closes help first if open.

*Shift+E*
	Export current view to a *.bmp* file. The file is stored at
	*$HOME/Pictures/miru/*

*Esc* or compositor toggle keybind (*miructl toggle*)
	Exit magnifier (after closing help if needed).

# SYSTEMD

Example user unit *~/.config/systemd/user/miru.service*:

```
[Unit]
Description=Miru Zooming Daemon
PartOf=graphical-session.target
After=graphical-session.target
ConditionEnvironment=WAYLAND_DISPLAY
ConditionPathExists=%h/.local/bin/miru-daemon

[Service]
ExecStart=%h/.local/bin/miru-daemon
Restart=on-failure
RestartSec=1

[Install]
WantedBy=graphical-session.target
```

	systemctl --user enable --now miru.service

Adjust paths if binaries are installed elsewhere.

# KEYBINDS (compositor)

Bind a key to *miructl toggle* in your compositor (Niri, Hyprland, Sway,
Mango, etc.). The daemon must already be running.

See:
https://codeberg.org/Vaishnav-Sabari-Girish/miru#setting-up-a-keybind

# NOTES

Wayland does not expose a global pointer position while the overlay is
inactive. The zoom view prefers the last pointer position from a previous
session in the same daemon process when available.

Requires *wlr-layer-shell-unstable-v1* and *wlr-screencopy-unstable-v1*.
GNOME (Mutter) and KDE Plasma (KWin) are not supported.

# SEE ALSO

*miructl*(1)

# AUTHORS

Maintained by Vaishnav Sabari Girish <vaishnav.sabari.girish@gmail.com>.

Sources:

- https://codeberg.org/Vaishnav-Sabari-Girish/miru
- https://github.com/Vaishnav-Sabari-Girish/miru

Issues and pull requests:
https://codeberg.org/Vaishnav-Sabari-Girish/miru and https://github.com/Vaishnav-Sabari-Girish/miru 
(The issues are synced)

