# Pip the Cat

A small animated cat or red fox for **KDE Plasma 6.8 on Wayland**. Pip trots beside your normal pointer, taps a paw when you click and dozes off when you stop moving.

![Pip walking, waving a paw and falling asleep in the preview](pip.gif)

## Try it

Run these commands from the project directory as your usual desktop user.

```sh
./pipcat preview
```

Pick **Midnight** under **Coat** for the black kitten with gold eyes, or **Red Fox** for a little fox with dark paws and a white-tipped tail. Trace a slow circle in the sky to see them turn from profile to front and back, then sweep across the sky to see the gallop. Let Pip settle in for a nap and watch the tail curl around the paws. Your saved coat and size carry over from earlier builds.

For these two coats, **Size** sets the height of the drawing area. A gallop can use up to 36% more width so the paws and tail can stretch out. Pip fits the pose into the available space near the pointer and screen edges.

The preview menu has demonstrations with full, half and quarter speed playback.

| Companion | 60 fps preview | Pose sheet |
| --- | --- | --- |
| Midnight | [Watch the kitten](pip.mp4) | [Cat poses](poses.png) |
| Red Fox | [Watch the fox](fox.mp4) | [Fox poses](fox-poses.png) |

| Input | Reaction |
| --- | --- |
| Move slowly, then quickly | Pip walks, then runs, looking in the direction of travel |
| Left or right click | Lift and tap the corresponding paw |
| Middle click or three-finger swipe | Raise both paws |
| Hold the left button still or shake gently | Purr or show floating hearts |
| Drag with the left button | Pip [pushes the yarn ball](yarn.mp4) with her front paws. Drag faster to roll it faster, or pause to stop it. |
| Double-click or two-finger pinch | Meow or yip |
| Scroll vertically | Roll forward or backward |
| Shake quickly with wider movements | Spin, wobble, then land on the back with stars overhead |
| Leave the pointer still | Sit, lie down, and nap |
| Tap after a nap | Open sleepy eyes, stretch and tap back |
| Named wait or progress cursor | Follow three orbiting dots |

All reactions are silent. The effect observes input, so gestures and clicks still reach their usual targets. Use the preview to experiment without activating desktop actions. The touchpad shortcuts depend on KWin receiving the corresponding gesture. Apps that draw their own cursor image may not expose a recognizable busy shape.

**Save** stores your preferences in `~/.config/pipcatrc` and refreshes the effect if it is running. **Cancel** leaves them alone. Only the preview window shows the landscape. The GIF uses a larger cat and a two-second nap timer.

## Use it on the desktop

From a terminal in your Plasma session, run the following command as your usual user.

```sh
./pipcat install --enable
```

The installer builds the project and runs its tests, then uses sudo to copy the two native plugins into the system Qt plugin directory on CachyOS or Arch. With `--enable`, it asks KWin to load Pip immediately via `qdbus6`. Once KWin confirms that Pip is loaded, the installer enables her for future logins with `kwriteconfig6`.

To install without activating Pip, use `./pipcat install`. To enable her manually, close and reopen System Settings, search for **Desktop Effects**, check **Pip the Cat**, and click **Apply**. The settings button beside Pip opens a live preview and controls for coat, size, nap delay, and hiding over fullscreen apps.

The defaults are Midnight, 72 px and an eight-second nap delay. Pip uses the monitor under the pointer and switches sides near the right edge. The overlay has no input region. KWin handles clicks and scrolling normally. Pip hides when the pointer is hidden, when the session is locked, during color picking, and by default on the active fullscreen app's display.

### Updates and removal

KWin loads native effects inside the compositor and versions their plugin interface. After a KWin update, run `./pipcat install` again against the new headers. If you have an older copy loaded, sign out and back in after saving your work. The installer never restarts KWin.

To stop Pip, uncheck the effect and apply. To remove the plugin files, close System Settings and run `./pipcat remove`. This keeps your preferences. Both files live under `/usr/lib/qt6/plugins/kwin/effects/`.

- `plugins/pipcat.so`
- `configs/kwin_pipcat_config.so`

If a plugin problem prevents Plasma from starting, disable the effect from a text console as your usual user with `kwriteconfig6 --file kwinrc --group Plugins --key pipcatEnabled false` before the next login.

## Development

Built against KWin 6.8.4, Qt 6.12.1, and KDE Frameworks 6.33 on CachyOS. Requires a C++23 compiler, CMake, Ninja, extra-cmake-modules, KWin headers matching the compositor, Qt 6 (including Qt Test and Qt Quick), KF6 KConfig 6.33+, KCMUtils, and KWin's development dependencies. The Qt plugin paths in the installer target Arch-based systems.

`./pipcat test` runs the offscreen tests. These check plugin discovery and factory loading, instantiation of the KDE settings module, turns, continuous scrolling, gesture recognition, steady movement at several refresh rates, monitor edges, and subpixel motion at fractional and double scale. They use a temporary configuration directory. Live compositor behavior still needs a Wayland session for verification.

The effect observes KWin pointer events and draws one image item on the compositor overlay. During movement it requests the next output frame. When resting, it reduces the update rate. No X11 server, input group membership, screen capture, or separate background process is needed. The animation and artwork are drawn in C++ with QPainter. Source and artwork are licensed under GPL-3.0-or-later.
