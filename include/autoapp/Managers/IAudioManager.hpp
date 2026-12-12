#pragma once
#include <map>

#include <vector>
#include <autoapp/Managers/IManager.hpp>
#include <aasdk_proto/AudioFocusStateEnum.pb.h>
#include <aasdk_proto/AudioFocusTypeEnum.pb.h>
#include <aasdk/Messenger/ChannelId.hpp>
#include <asio.hpp>
#include <aasdk/IO/Promise.hpp>



class IAudioManager: public IManager{
 public:
  using Pointer = std::shared_ptr<IAudioManager>;
  using focusCallback = std::function<void(aasdk::messenger::ChannelId channelId, aasdk::proto::enums::AudioFocusState_Enum focus)>;

  enum focusType {
    NORMAL,
    TRANSIENT
  };

 private:
  std::map<int, focusCallback> focusCallbacks;
  int nextFocusCallbackId = 0;

 public:
  IAudioManager() = default;
  ~IAudioManager() override = default;

  /// Request the given audio focus type for the given channel id
  /// \param channelId AASDK channel ID of affected channel
  /// \param focus type of audio focus requested
  virtual void requestFocus(aasdk::messenger::ChannelId channelId, aasdk::proto::enums::AudioFocusType_Enum focus) = 0;

  /// Release the audio focus for the channel ID provided. Release all if channel id is aasdk::messenger::ChannelID::None
  /// \param channelId AASDK channel ID of affected channel
  virtual void releaseFocus(aasdk::messenger::ChannelId channelId) = 0;

  /// Release the audio focus for the channel ID provided. Release all if channel id is aasdk::messenger::ChannelID::None
  /// \param channelId AASDK channel ID of affected channel
  virtual focusType getFocusType(aasdk::messenger::ChannelId channelId) = 0;

  /// Register callback for audio focus changes
  /// \param callback function to be called on audio focus changes
  /// \return identifier to pass to unregisterFocusCallback()
  int registerFocusCallback(const focusCallback &callback) {
    int id = nextFocusCallbackId++;
    focusCallbacks.emplace(id, callback);
    return id;
  };

  /// Unregister a callback registered with registerFocusCallback()
  void unregisterFocusCallback(int id) {
    focusCallbacks.erase(id);
  };

  /// Call audio focus callbacks to notify of audio focus changes
  /// \param channelId AASDK channel ID of affected channel
  /// \param focus Audio focus state
  void updateFocus(aasdk::messenger::ChannelId channelId, aasdk::proto::enums::AudioFocusState_Enum focus) {
    auto callbacks = focusCallbacks; // copy: a callback may unregister itself
    for (auto &entry : callbacks) {
      entry.second(channelId, focus);
    }
  }

};