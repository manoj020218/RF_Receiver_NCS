#pragma once

#include "board/PinConfig.h"
#include "rf/Ev1527Decoder.h"
#include "rf/RfFrameValidator.h"
#include "rf/RfTypes.h"
#include "rf/Srx882Driver.h"

namespace rf {

class RfReceiver {
 public:
  RfReceiver();
  bool Begin(const board::PinConfig &pins);
  ReceiverEvent Poll();
  const ReceiverDiagnostics &diagnostics() const;

 private:
  struct EdgeSample {
    uint16_t durationUs = 0;
    bool levelBeforeEdge = false;
  };

  static constexpr size_t kEdgeBufferCapacity = 160;

  static void OnEdgeInterrupt(void *arg);
  void HandleEdgeInterrupt();
  bool PopEdgeSample(EdgeSample &sample);
  void ClearEdgeSamples();
  ReceiverEvent FinalizeFrame(uint32_t nowMs);
  ReceiverEvent OverflowEvent();
  void ResetCapture();

  board::PinConfig pins_{};
  Srx882Driver driver_{};
  Ev1527Decoder decoder_;
  RfFrameValidator validator_;
  RfCaptureFrame capture_{};
  ReceiverDiagnostics diagnostics_{};
  EdgeSample edgeSamples_[kEdgeBufferCapacity]{};
  volatile uint32_t isrLastTransitionUs_ = 0;
  volatile bool isrLastLevel_ = false;
  volatile bool isrOverflowPending_ = false;
  volatile size_t edgeHead_ = 0;
  volatile size_t edgeTail_ = 0;
  bool interruptAttached_ = false;
  bool started_ = false;
};

}  // namespace rf
