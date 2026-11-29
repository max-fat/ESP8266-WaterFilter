#pragma once
#include <stdint.h>

// Pure transition logic: the caller performs the requested hardware operations.
class NetworkPolicy {
 public:
  enum Action : uint8_t { None = 0, StartAP = 1, StopAP = 2, Connected = 4, Disconnected = 8 };
  static constexpr uint32_t kFallbackDelayMs = 12000;

  uint8_t update(bool connected, bool configured, bool apRunning, uint32_t now) {
    uint8_t actions = None;
    if (connected) {
      waiting_ = false;
      if (!wasConnected_) { wasConnected_ = true; actions |= Connected; }
      if (apRunning) actions |= StopAP;
      return actions;
    }
    if (wasConnected_) { wasConnected_ = false; actions |= Disconnected; }
    if (apRunning) { waiting_ = false; return actions; }
    if (!configured) return actions | StartAP;
    if (!waiting_) { waiting_ = true; disconnectedAt_ = now; }
    if (uint32_t(now - disconnectedAt_) >= kFallbackDelayMs) actions |= StartAP;
    return actions;
  }
 private:
  bool wasConnected_ = false;
  bool waiting_ = false;
  uint32_t disconnectedAt_ = 0;
};
