#pragma once

#include <cstddef>
#include <cstdint>

#include "rf/RfProfileTypes.h"
#include "storage/LittleFsStore.h"

namespace rf {

class RfProfileRepository {
 public:
  bool Load();
  size_t Count() const;
  uint8_t FindFreeSlot() const;
  const RfProfileRecord *Records() const;
  const RfProfileRecord *FindByEvent(const ReceiverEvent &event) const;
  RfProfileSaveResult SaveCapture(const ReceiverEvent &event,
                                  const RfProfileMetadata &metadata,
                                  uint32_t nowMs);
  static void BuildSignature(const ReceiverEvent &event, char *buffer,
                             size_t bufferSize);

 private:
  bool Save();
  static RfProfileKind DetermineKind(const ReceiverEvent &event);
  static bool MatchesEvent(const RfProfileRecord &record,
                           const ReceiverEvent &event);
  static void CopyCapturePulses(const ReceiverEvent &event,
                                RfProfileRecord &record);

  storage::LittleFsStore store_{};
  RfProfileRecord records_[kMaxRfProfiles]{};
};

}  // namespace rf
