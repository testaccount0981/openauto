#pragma once

#include <vector>
#include <map>
#include <functional>
#include <autoapp/Managers/IManager.hpp>

class IVideoManager: public IManager{
 public:
  using Pointer = std::shared_ptr<IVideoManager>;
  using focusCallback = std::function<void(bool)>;

 private:
  std::map<int, focusCallback> focusCallbacks;
  int nextFocusCallbackId = 0;

 public:
  IVideoManager() = default;
  ~IVideoManager() override = default;

  /// Requests video focus from the VideoManager
  virtual void requestFocus() = 0;

  /// Releases video focus
  virtual void releaseFocus() = 0;

  /// Register for video focus change events
  /// \param callback to be called when focus changes
  /// \return identifier to pass to unregisterFocus()
  int registerFocus(const focusCallback &callback) {
    int id = nextFocusCallbackId++;
    focusCallbacks.emplace(id, callback);
    return id;
  };

  /// Unregister a callback registered with registerFocus()
  void unregisterFocus(int id) {
    focusCallbacks.erase(id);
  };

  /// Sends video focus status to all listeners
  /// \param hasFocus true if video in focus, false otherwise
  void focusChanged(bool hasFocus) {
    auto callbacks = focusCallbacks; // copy: a callback may unregister itself
    for (auto &entry : callbacks) {
      entry.second(hasFocus);
    }
  }

};