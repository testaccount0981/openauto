#pragma once

#include <string>

namespace autoapp::tuning {

// Small runtime switches read once from /tmp/mnt/data_persist/dev/bin/autoapp.conf (key=value, # comments).
// Missing file or key -> defaults below. Values are logged at start-up.
struct RuntimeTuning {
  // Start the AA video pipeline the fast way: gst-launch-0.10 directly, no sync/drop_caches before it,
  // 0.5 s (instead of 1 s) after the backup camera. Back from reverse in ~1.5 s instead of ~6 s.
  bool fastVideo = true;
  // Audio jitter buffer in ms (0 = start playing as soon as data arrives).
  unsigned int audioBufferMs = 200;

  static const RuntimeTuning &get();
};

}
