# glide4desk · Windows client guide

[glide4desk](README.md) is an independent Windows fork of [Moonlight Qt](https://github.com/moonlight-stream/moonlight-qt) for navigating multiple Sunshine monitors from one screen. The host streams one display at a time. Manual two-display switching works with Sunshine alone. Automatic follow, the F3/F1/F2 layout, the workspace map and the letterbox bars require a separate niri companion, which is not included in this repository.

Build the `glide4desk` branch using the [Windows requirements](UPSTREAM.md#windows-build-requirements) and [build steps](UPSTREAM.md#build-setup-steps). Extract the portable ZIP separately from stock Moonlight. Copy [glide4desk.ini](docs/glide4desk.ini) next to the executable to enable Ctrl + Alt + Left/Right. The build retains the filename `Moonlight.exe`. If using [GlidePlus.cmd](scripts/GlidePlus.cmd), rename it to `glide4desk.exe` and place the launcher beside it. Standard profiles share Moonlight settings and pairings. A `portable.dat` file selects portable settings.

## Windows shortcuts

Direct launches, including taskbar pins, read an optional `glide4desk.ini` beside the executable. Put the GLIDE4DESK variables documented below in the [General] section. Existing process environment values take precedence. This profile only sets the supported glide4desk options. Moonlight settings and pairings continue to use the original namespace.

## Controls

Shift + wheel works by default. Scroll up to slide left or down to slide right. Both directions wrap through the active displays. A burst of wheel ticks triggers one request. Holding Ctrl + Alt + an arrow repeats at most once per 420 ms after keyboard repeat starts. Individual taps are immediate.

Each stream starts with the first Sunshine output assumed active. The default order is F1, F2. With the three-display companion it is F3, F1, F2 from left to right. The client tracks successful enqueueing of switch commands. Pointer and focus follow the target independently of slide direction. If the server starts on another output or a switch is lost, use Ctrl + Alt + Shift + F1, F2 or F3 to resynchronize. Check the host monitor list if physical order differs.

GlidePlus.cmd also enables these bindings for its process only.

| Variable set to 1 | Slide left | Slide right |
| --- | --- | --- |
| GLIDE4DESK_ARROWS | Ctrl + Alt + Left | Ctrl + Alt + Right |
| GLIDE4DESK_BUTTONS | Mouse X1 | Mouse X2 |
| GLIDE4DESK_SWIPE | Horizontal wheel left | Horizontal wheel right |

These bindings consume the corresponding application inputs, including browser history navigation. Shift + Left/Right pass through for editing and IME use. Touchpads must deliver horizontal scroll events to SDL. Swipe direction depends on device settings. Set GLIDE4DESK=0 to disable all changes. Release unrelated keys before switching.

## Pointer follow

On Windows D3D11VA the start of a slide also sends a single absolute pointer sample through Moonlight. Relative control resumes immediately. Three displays use the center. With two displays the first output uses 25% width and the second 50%, both at mid-height. This keeps the first target away from the boundary on layouts with an unused leading output slot. Actual placement depends on the host input mapping. Absolute mode instead replays the current mouse position with letterbox compensation. Set GLIDE4DESK_FOLLOW=0 before launch to disable this behavior.

The client cancels pending repositioning on focus loss, a new click or a superseding request. The host does not send an output acknowledgement. The first intra frame or a short timeout provides the timing cue.

## Optional niri keyboard focus

For niri with F1 and F2 and optionally F3 to their left, set `GLIDE4DESK_FOCUS_HOST` to the exact host name shown by Moonlight before starting this client. This is off by default. Only use it if Ctrl+Super+Left and Ctrl+Super+Right focus the respective monitors in the host compositor. Do not combine it with host-side automatic focus switching.

The client sends the focus shortcut directly after the Sunshine switch on the same ordered keyboard queue. For the arrow gesture, it keeps Ctrl held and temporarily releases and restores Alt during the focus chord. For Shift + wheel, it temporarily releases and restores Shift. Release Shift before pressing Alt+2, since Alt+Shift+2 may move a window. Dragging skips focus follow. This uses no simulated mouse clicks.

## Optional host notifications

Set GLIDE4DESK_FOLLOW_IP to a trusted Tailscale IPv4 address in addition to GLIDE4DESK_FOCUS_HOST. The input session then listens to that host over TCP 18767. The companion must restrict connections to the paired Tailscale peer. It sends an ASCII focus code on change and repeats the current value every 250 ms. L/R signal focused output 1/2 in a two-display layout. A/B/C signal focused output 1/2/3 in a three-display layout. Lowercase indicates a pointer crossing. Each byte identifies the layout. Switching between layouts resets pending notifications. On niri, wrapping between the two ends sends two focus steps and a single video command. The optional Remote Mode map adds the commands below.

Window activation selects the corresponding video and follows with the pointer. A pointer crossing changes only video. Automatic switches do not send the compositor focus chord back. A manual switch cancels pending follow. Held modifiers, a drag, an inactive client or a recent slide defer it. Ordinary keys defer automatic follow for at most 400 ms after the most recent key change. They never veto a manual gesture. Without notifications, manual navigation stays available.

## Input recovery

While the stream is focused and input capture is requested, the Windows client periodically checks only keys already recorded as pressed by Moonlight. If the Windows message queue and SDL both report the original key up twice at least 160 ms apart, it sends the missing release and clears that entry. Held keys have no expiry. A new press cancels the previous check. The log records only the count of recovered keys. Explicitly releasing mouse capture disables automatic recapture.

Navigation now treats modifier state separately. Even if SDL never reports an ordinary key release, an explicit switch can proceed and a deferred automatic target can resume without forcing the held key up. If a switch cannot be queued, automatic follow retries on the next target notification. Logs distinguish waiting for keyboard, mouse and capture without recording key values.

If switching still stalls, toggle capture with Ctrl + Alt + Shift + Z, release the keys and repeat if necessary to restore capture.

## Rendering and checks

On D3D11VA a local GPU texture holds the preceding frame. After a switch request the renderer waits for an intra frame or 120 ms of incoming frames, then slides the new picture into place over 210 ms. The render thread fills otherwise idle V-sync ticks from the saved textures, even at low stream rates. When frame pacing is disabled it uses a timed wait instead. No additional host frames are requested. Sunshine does not confirm the active display to this code, so selecting the same output can animate the same image. The transition adds one GPU copy per normal frame and a second texture during a slide. Other renderers switch without animation.

Run these commands in an x64 Visual Studio developer prompt at the repository root.

```bat
cl /std:c++17 /EHsc tests\glide\input.cpp && input.exe
cl /std:c++17 /EHsc tests\glide\warp.cpp d3d11.lib && warp.exe
```

The input test checks key ordering, modifier ownership, burst filtering and strip bounds. The WARP test checks rendered pixel positions in both directions, reversal and thirteen 60 Hz updates without fresh input frames. To test a live host, switch both ways and check the selected monitor lines in the Sunshine log. Confirm ordinary typing and unmodified vertical scrolling after releasing Shift.

## Grave and tilde input on Windows

During capture, the grave key with or without Shift sends one down/up pair per local press or repeat. This prevents a lost local release from starting indefinite host repeat. If the send queue rejects the release, the client retries it before another pair and during input reconciliation. Ctrl, Alt, AltGr and Windows shortcuts retain the normal key path. Repeat timing for this key follows the laptop. The mapping uses SDL_SCANCODE_GRAVE, so layouts that produce these characters using other keys are unaffected.

## Remote Mode map

The updated companion prefixes focus bytes with + when its host-side map is available and - otherwise. While input is captured and the companion advertises the map, Ctrl + Alt + M toggles it on the current Sunshine display. Holding M for 400 ms or longer dismisses the map on release. For map controls the client sends ASCII 1, 2 or 3 to toggle a map or 0 to close. Map clicks travel through the regular Moonlight input path. The host controls its own dimming policy independently. Pointer edge distance is unchanged.

## Letterbox bars (v14)

With an SDR RGBA8 D3D11 swap chain, a width of at least 760 pixels and at least 28 pixels of vertical margin on each side, the Windows client draws two read-only strips outside the scaled video. There is no rescaling to make space. The upper strip shows physical monitor order, rendered FPS, RTT and network status. A red dot indicates urgency. Dimming faults trigger an explicit warning. The lower strip shows the current workspace and its position. Shortcut keys remain active without persistent hints.

A companion that supports the bars advertises * before its mode and focus codes. The client replies with ! once per connection. Only then may the companion prefix updates with @ followed by a JSON object and a newline. The object carries dimming status, display numbers, workspace indices, urgency and abbreviated application labels with window counts. No window titles or screenshots are requested. Remote Mode starts automatically with the companion connection and can be toggled via the host panel independently of monitor dimming. Older companions still provide focus and map controls.

The tests in tests/glide/bars.cpp and tests/glide/barwarp.cpp use synthetic metadata. The latter checks every pixel of a 1920×1200 WARP target to verify the video rectangle stays untouched.
