#include "Platforms/Mazda/Managers/VideoManager.hpp"
#include "easylogging++.h"
#include "autoapp/Tuning/RuntimeTuning.hpp"
#include <unistd.h>

VideoManager::VideoManager(std::shared_ptr<DBus::Connection> session_connection) : dbusConnection(std::move(
    session_connection)) {

}

void VideoManager::DisplayMode(uint32_t DisplayMode) {
  // DisplayMode != 0 means the backup camera wants the screen
  bool cameraActive = DisplayMode != 0;
  if (cameraActive == currentDisplayMode) {
    return; // repeated signal - nothing changed
  }
  currentDisplayMode = cameraActive;
  if (cameraActive) {
    // remember whether Android Auto was on screen, and only then give the screen away
    restoreAfterCamera = hasFocus;
    if (hasFocus) {
      releaseFocus();
    }
  } else if (restoreAfterCamera) {
    // camera finished - return to Android Auto only if it was shown before reversing
    restoreAfterCamera = false;
    waitsForFocus = true;
    requestFocus();
  }
}

void VideoManager::requestFocus() {
  if(gui) {
    if (currentDisplayMode) {
      // backup camera is on screen - show Android Auto when it finishes
      restoreAfterCamera = true;
      return;
    }
    if (waitsForFocus) {
      // wait to make sure the CMU has already changed the surface from backup camera to opera
      // (100 ms is too early; 1 s is the original value, 0.5 s with fast_video)
      if (autoapp::tuning::RuntimeTuning::get().fastVideo) {
        usleep(500000);
      } else {
        sleep(1);
      }
      waitsForFocus = false;
    }
    LOG(DEBUG) << "Setting focus";
    hasFocus = true;
    gui->getcom_jci_nativeguictrlInterface()->SetRequiredSurfaces(std::to_string(SURFACES::TV_TOUCH_SURFACE), 1);
    focusChanged(true);
  }
}

void VideoManager::releaseFocus() {
  if(gui) {
    LOG(DEBUG) << "Releasing focus";
    hasFocus = false;
    gui->getcom_jci_nativeguictrlInterface()->SetRequiredSurfaces(std::to_string(SURFACES::JCI_OPERA_PRIMARY), 1);
    focusChanged(false);
  }
}

void VideoManager::start() {
  gui =
      com_jci_nativeguictrl_objectProxy::create(dbusConnection, "com.jci.nativeguictrl", "/com/jci/nativeguictrl");
  bucpsa = com_jci_bucpsa_objectProxy::create(dbusConnection, "com.jci.bucpsa", "/com/jci/bucpsa");
  displayModeConnection = bucpsa->getcom_jci_bucpsaInterface()->signal_DisplayMode()->connect(sigc::mem_fun(*this,
                                                                                                            &VideoManager::DisplayMode));

  std::tuple<unsigned int, int> display_mode = bucpsa->getcom_jci_bucpsaInterface()->GetDisplayMode().m_data;

  currentDisplayMode = (bool) std::get<0>(display_mode);
}

void VideoManager::stop() {
  LOG(DEBUG) << "Stopping VideoManager";
  releaseFocus();
  displayModeConnection.disconnect();
  bucpsa.reset();
  gui.reset();
}
