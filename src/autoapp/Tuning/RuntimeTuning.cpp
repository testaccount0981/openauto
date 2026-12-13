#include "autoapp/Tuning/RuntimeTuning.hpp"
#include "easylogging++.h"
#include <fstream>
#include <algorithm>

namespace autoapp::tuning {

namespace {
const char *const kConfigPath = "/tmp/mnt/data_persist/dev/bin/autoapp.conf";

std::string trim(const std::string &s) {
  const char *ws = " \t\r\n";
  auto b = s.find_first_not_of(ws);
  if (b == std::string::npos) return "";
  auto e = s.find_last_not_of(ws);
  return s.substr(b, e - b + 1);
}

RuntimeTuning load() {
  RuntimeTuning t;
  std::ifstream in(kConfigPath);
  bool found = in.good();
  std::string line;
  while (found && std::getline(in, line)) {
    line = trim(line.substr(0, line.find('#')));
    auto eq = line.find('=');
    if (line.empty() || eq == std::string::npos) continue;
    std::string key = trim(line.substr(0, eq));
    std::string value = trim(line.substr(eq + 1));
    try {
      if (key == "fast_video") {
        t.fastVideo = (value == "1" || value == "true" || value == "yes" || value == "on");
      } else if (key == "audio_buffer_ms") {
        long v = std::stol(value);
        t.audioBufferMs = static_cast<unsigned int>(std::max(0L, std::min(v, 900L)));
      } else {
        LOG(WARNING) << "[Tuning] unknown key '" << key << "' in " << kConfigPath;
      }
    } catch (const std::exception &) {
      LOG(WARNING) << "[Tuning] bad value '" << value << "' for " << key;
    }
  }
  LOG(INFO) << "[Tuning] " << (found ? kConfigPath : "no config file, defaults") << ": fast_video="
            << t.fastVideo << " audio_buffer_ms=" << t.audioBufferMs;
  return t;
}
}

const RuntimeTuning &RuntimeTuning::get() {
  static const RuntimeTuning tuning = load();  // thread-safe one-time init
  return tuning;
}

}
