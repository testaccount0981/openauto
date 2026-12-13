# Mazda-OpenAuto

[![Join the chat at https://gitter.im/mazda_openauto/community](https://badges.gitter.im/mazda_openauto/community.svg)](https://gitter.im/mazda_openauto/community?utm_source=badge&utm_medium=badge&utm_campaign=pr-badge&utm_content=badge)

### Description

Mazda-OpenAuto is an AndroidAuto(tm) headunit emulator based on aasdk library, and minimal external dependencies.

It is forked from the original [f1xpl/openauto](https://github.com/f1xpl/openauto) with some fixes ported
from [openDsh/openauto](https://github.com/openDsh/openauto)
and [opencardev/openauto](https://github.com/opencardev/openauto)

Code to interace with the Mazda CMU has been ported from [headunit](https://github.com/gartnera/headunit).

### About this fork (`development` branch)

This fork is based on silverchris/openauto **v1.0.8** and adds fixes found while running it on a
Mazda CX-3 (2018/19, small screen, firmware 59.00.545 EU) with an AAWireless adapter on USB.
Each fix was tested in the car.

**Backup camera and video**
- Backup camera no longer stays black after Android Auto has been on screen. The video pipeline is
  started with `exec`, so OpenAuto tracks and stops the real `gst-launch` process. It is stopped
  gracefully and reaped, so no orphaned pipeline keeps `/dev/video17` (shared with the camera).
- Pipe file descriptors keep `FD_CLOEXEC`, so later child processes do not inherit them.
- After reversing, the screen returns to Android Auto only if Android Auto was on screen before.
- Focus callbacks are unregistered when a session ends. This fixes calls into destroyed objects after
  Android Auto reconnects.
- **Fast video start** (default, configurable): back from reverse to Android Auto in about 1.5 s
  instead of about 6 s. It calls `gst-launch-0.10` directly instead of the `gst-launch` wrapper, does
  not drop the page cache before each pipeline start, and waits 0.5 s after the camera instead of 1 s.

**Audio**
- No more silent Android Auto media after a phone call. OpenAuto now reports the stream active again
  (`audioActive`) when audio focus comes back. It also re-reports it whenever the phone asks for focus
  again, so the Mazda audio manager cannot leave the stream muted.
- Jitter buffer against stutter. The Mazda ALSA chain ends in `dmix` with a fixed 128 ms buffer,
  whatever latency is requested, and a wireless phone delivers audio in bursts. Decoded audio is now
  queued and played by its own thread, with a configurable prebuffer (default 200 ms). Latency is
  capped at 1 s, and the queue is cleared when a new stream starts, so the previous track no longer
  keeps playing for seconds after a skip.

**Other**
- The Android Auto icon in the Mazda menu works. The menu app sends `POST /takeVideoFocus`, which is
  now accepted as well as `GET`.

### Configuration (this fork)

Optional file `/tmp/mnt/data_persist/dev/bin/autoapp.conf`. It is read once when OpenAuto starts, and
the values in use are written to `/tmp/autoapp.log` (`[Tuning] ...`). A missing file or key uses the
defaults.

```
# fast video start: 1 = on (default), 0 = original v1.0.8 timing
fast_video=1
# audio jitter buffer in ms (0-900, default 200): more = less stutter, more latency
audio_buffer_ms=200
```

### Installing (this fork)

Builds are made by GitHub Actions on every push to `development` and published as pre-releases
named `fix-<commit>`. Each one is an installer zip (`openauto_installer.run`) with a `.sha256` file.

To update an existing OpenAuto install, you can replace `/tmp/mnt/data_persist/dev/bin/autoapp` with
the `autoapp` from the installer (`sh openauto_installer.run --noexec --target <dir>` extracts it).
**Keep a copy of the old file**, then restart the CMU or kill `autoapp`, and the service manager
starts it again.

### Known issues (this fork)

- OpenAuto can crash, or rarely hang, when an Android Auto session ends (for example when the phone
  connection drops). The service manager restarts it. Upstream `master` has a related fix ("Resolve
  segfault when shutting down") that is not merged here yet.
- Rarely, touch does not respond in Android Auto after reverse. Exit with BACK (hold) and come back
  with HOME (hold).
- If Android Auto media is ever silent right after the car starts, pause and play on the phone, or
  reconnect the adapter. If it keeps happening, set `fast_video=0`.

### Supported functionalities

- 480p video
- Audio playback from all audio channels (Media, System and Speech)
- Audio input for voice commands
- Touchscreen and buttons input
- Bluetooth
- Automatic launch after device hotplug
- Automatic detection of connected Android devices

### Supported platforms

- Mazda CMU based on the NXP i.MX6 platform, running linux. Tested on firmware  "MAZ_CMU-150_59.00.546"

### License

GNU GPLv3

Copyrights (c) 2020 silverchris (Chris Schimp)

Copyrights (c) 2018 f1x.studio (Michal Szwaj)

*AndroidAuto is registered trademark of Google Inc.*

### Used software

- [aasdk](https://github.com/f1xpl/aasdk)
- [easylogging++](https://github.com/amrayn/easyloggingpp)
- [JSON for Modern C++](https://github.com/nlohmann/json)
- [SIGC++](https://github.com/libsigcplusplus/libsigcplusplus)
- [dbus]()
- [dbus-c++]()
- [CMake](https://cmake.org/)

### Remarks

**This software is not certified by Google Inc. It is created for R&D purposes and may not work as expected by the
original authors. Do not use while driving. You use this software at your own risk.**
