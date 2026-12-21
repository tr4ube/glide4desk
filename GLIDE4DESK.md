# glide4desk for Moonlight Qt

This Windows fork uses Sunshine's existing two-monitor shortcuts. The host captures a single display at a time. No new service, pairing protocol, or virtual display is required.

Use the upstream Windows build instructions with the same Qt runtime as your build. In a separate deployment directory rename the built Moonlight.exe to glide4desk.exe and copy in scripts/GlidePlus.cmd. Standard installs share Moonlight settings and pairings. Leave the original installation intact and disconnect an existing stream before switching clients.

## Controls

Run glide4desk.exe for Shift + wheel. Scroll up for the first Sunshine output (Ctrl + Alt + Shift + F1) or down for the second (F2). A burst of wheel ticks triggers one request. The client sends absolute output numbers. Check the host monitor list if the physical order differs. The original shortcuts remain available.

GlidePlus.cmd also enables these bindings for its process only.

| Variable set to 1 | First output | Second output |
| --- | --- | --- |
| GLIDE4DESK_ARROWS | Shift + Left | Shift + Right |
| GLIDE4DESK_BUTTONS | Mouse X1 | Mouse X2 |
| GLIDE4DESK_SWIPE | Horizontal wheel left | Horizontal wheel right |

These bindings consume the corresponding application inputs, including text selection and browser history navigation. Touchpads must deliver horizontal scroll events to SDL. Swipe direction depends on device settings. Set GLIDE4DESK=0 to disable all changes. Use shortcuts with no other keys held except Shift.

## Rendering and checks

On D3D11VA a local GPU texture holds the preceding frame. After a switch request the renderer waits for an intra frame or 180 ms of incoming frames, then slides the new picture into place over 210 ms. This depends on frame delivery. Sunshine does not confirm the active display to this code, so selecting the same output can animate the same image. The transition adds one GPU copy per normal frame and a second texture during a slide. Other renderers switch without animation.

Run these commands in an x64 Visual Studio developer prompt at the repository root.

```bat
cl /std:c++17 /EHsc tests\glide\input.cpp && input.exe
cl /std:c++17 /EHsc tests\glide\warp.cpp d3d11.lib && warp.exe
```

The input test checks key ordering, modifier ownership, burst filtering and strip bounds. The WARP test checks rendered pixel positions in both directions with synthetic textures. To test a live host, switch both ways and check the selected monitor lines in the Sunshine log. Confirm ordinary typing and unmodified vertical scrolling after releasing Shift.
