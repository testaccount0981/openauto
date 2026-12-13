#include <autoapp/Projection/AlsaAudio.hpp>
#include <autoapp/Tuning/RuntimeTuning.hpp>
#include <algorithm>
#include <easylogging++.h>

namespace autoapp::projection {

AlsaAudioOutput::AlsaAudioOutput(unsigned int channels, unsigned int rate, const char *outDev) {
  _channels = channels;
  _rate = rate;
  deviceName.assign(outDev);
  LOG(INFO) << "snd_asoundlib_version: " << snd_asoundlib_version();
  LOG(INFO) << "Device name " << outDev;
  int err;
  if ((err = snd_pcm_open(&aud_handle, outDev, SND_PCM_STREAM_PLAYBACK, 0)) < 0) {
    LOG(ERROR) << "Playback open error: " << snd_strerror(err);
  }
}

bool AlsaAudioOutput::open() {
  int err;
  if ((err = snd_pcm_set_params(aud_handle, SND_PCM_FORMAT_S16_LE, SND_PCM_ACCESS_RW_INTERLEAVED,
                                _channels, _rate, 1, latency)) < 0) {
    LOG(ERROR) << "Playback open error: " << snd_strerror(err);
    return false;
  }
  if ((err = snd_pcm_prepare(aud_handle)) < 0) {
    LOG(ERROR) << "snd_pcm_prepare error: " << snd_strerror(err);
    return false;
  }

  // Initialize AAC Decoder for our AAC ADTS Stream (once - open() is called for every channel open)
  if (decoder == nullptr) {
    decoder = aacDecoder_Open(TT_MP4_ADTS, 1);
  }

  prebufferMs = autoapp::tuning::RuntimeTuning::get().audioBufferMs;
  if (!playbackThread_.joinable()) {
    playbackThread_ = std::thread([this]() { this->playbackLoop(); });
  }

  snd_pcm_uframes_t bufferSize = 0, periodSize = 0;
  snd_pcm_get_params(aud_handle, &bufferSize, &periodSize);
  alsaBufferSize_ = bufferSize;
  LOG(INFO) << "[AlsaAudio] " << deviceName << " ALSA buffer " << bufferSize << " frames, period " << periodSize
            << ", jitter buffer " << prebufferMs << " ms";

  return true;
}

void AlsaAudioOutput::start() {
  // new stream: drop anything left from the previous one and prebuffer again
  std::lock_guard<std::mutex> lock(queueMutex_);
  queue_.clear();
  playing_ = false;
}

void AlsaAudioOutput::stop() {

}

void AlsaAudioOutput::write(__attribute__((unused)) aasdk::messenger::Timestamp::ValueType timestamp,
                            const aasdk::common::DataConstBuffer &buffer) {
  int ret;
  if (buffer.size > 2 && decoder != nullptr) {

    //Output buffer: up to 2048 PCM frames * 2 channels
    const int outBufSamples = 4096;
    std::vector<INT_PCM> outBuf(outBufSamples);

    //Set up the nessesary variables for aacDecoder_Fill()
    unsigned int bytesLeft = buffer.size;
    auto *bufPtr = const_cast<unsigned char *>(buffer.cdata);

    //Fill the decoder buffer with one audio packet
    ret = aacDecoder_Fill(decoder, &bufPtr, reinterpret_cast<const UINT *>(&buffer.size), &bytesLeft);
    VLOG(9) << "aacDecoder_Fill bytes left " << bytesLeft;
    if (ret != 0) {
      LOG(ERROR) << "aacDecoder_Fill failed with " << ret;
    }

    //Decode the PCM audio frames from the AAC bitstream. This should return either 960 or 1024 PCM frames
    ret = aacDecoder_DecodeFrame(decoder, outBuf.data(), outBufSamples, 0);
    if (ret != 0) {
      LOG(ERROR) << "aacDecoder_DecodeFrame failed with " << ret;
      return;
    }
    CStreamInfo *streaminfo = aacDecoder_GetStreamInfo(decoder);
    if (streaminfo == nullptr || streaminfo->frameSize <= 0) {
      return;
    }
    size_t samples = static_cast<size_t>(streaminfo->frameSize) * _channels;
    if (samples > outBuf.size()) {
      samples = outBuf.size();
    }

    {
      std::lock_guard<std::mutex> lock(queueMutex_);
      queue_.insert(queue_.end(), outBuf.begin(), outBuf.begin() + samples);
      // never let latency grow without bound (e.g. the phone sending slightly faster than we play)
      size_t maxSamples = static_cast<size_t>(_rate) * maxBufferMs / 1000 * _channels;
      if (queue_.size() > maxSamples) {
        size_t drop = queue_.size() - maxSamples;
        drop -= drop % _channels;
        queue_.erase(queue_.begin(), queue_.begin() + drop);
        LOG(INFO) << "[AlsaAudio] " << deviceName << " jitter buffer full, dropped " << drop / _channels << " frames";
      }
    }
    queueCv_.notify_one();
  }
}

bool AlsaAudioOutput::writeToAlsa(const int16_t *data, snd_pcm_uframes_t frames) {
  bool xrun = false;
  while (frames > 0) {
    snd_pcm_sframes_t written = snd_pcm_writei(aud_handle, data, frames);
    if (written == -EAGAIN) {
      continue;
    }
    if (written < 0) {
      xrun = true;
      if (snd_pcm_recover(aud_handle, written, 1) < 0) {
        LOG(ERROR) << deviceName << " snd_pcm_recover failed: " << snd_strerror(written);
        return xrun;
      }
      continue;
    }
    data += written * _channels;
    frames -= written;
  }
  return xrun;
}

void AlsaAudioOutput::playbackLoop() {
  const size_t chunkFrames = 512;
  const size_t prebufferSamples = std::max<size_t>(_channels, static_cast<size_t>(_rate) * prebufferMs / 1000 * _channels);
  std::vector<int16_t> chunk;
  chunk.reserve(chunkFrames * _channels);

  while (true) {
    bool timedOut = false;
    chunk.clear();
    {
      std::unique_lock<std::mutex> lock(queueMutex_);
      // playing: feed ALSA as soon as data is there; (re)starting: wait until the jitter buffer is filled
      while (!quit_ && !(playing_ ? !queue_.empty() : queue_.size() >= prebufferSamples)) {
        if (queueCv_.wait_for(lock, std::chrono::milliseconds(flushAfterMs)) == std::cv_status::timeout) {
          timedOut = true;
          break;
        }
      }
      if (quit_) {
        break;
      }
      if (!queue_.empty()) {
        // after a timeout nothing more is coming for now (e.g. end of a short prompt): play what we have
        size_t n = (timedOut && !playing_) ? queue_.size() : std::min(queue_.size(), chunkFrames * _channels);
        n -= n % _channels;
        chunk.assign(queue_.begin(), queue_.begin() + n);
        queue_.erase(queue_.begin(), queue_.begin() + n);
        playing_ = true;
      }
    }
    if (!chunk.empty() && writeToAlsa(chunk.data(), chunk.size() / _channels)) {
      // a real underrun of the ALSA buffer: build up the jitter buffer again before continuing
      std::lock_guard<std::mutex> lock(queueMutex_);
      playing_ = false;
      rebufferCount_++;
      LOG(DEBUG) << "[AlsaAudio] " << deviceName << " underrun, rebuffering (" << rebufferCount_ << ")";
    }
    if (timedOut && snd_pcm_state(aud_handle) == SND_PCM_STATE_PREPARED
        && snd_pcm_avail(aud_handle) < static_cast<snd_pcm_sframes_t>(alsaBufferSize_)) {
      // less than the ALSA start threshold is waiting in the device - start playback explicitly
      snd_pcm_start(aud_handle);
    }
  }
}

AlsaAudioOutput::~AlsaAudioOutput() {
  {
    std::lock_guard<std::mutex> lock(queueMutex_);
    quit_ = true;
  }
  queueCv_.notify_all();
  if (playbackThread_.joinable()) {
    playbackThread_.join();
  }
  snd_pcm_close(aud_handle);
}
}