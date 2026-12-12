#pragma once

#include <cstddef>
#include <cstdint>

#include "remotes/RemoteTypes.h"
#include "storage/LittleFsStore.h"

namespace remotes {

class RemoteRepository {
 public:
  bool Load();
  bool Save();
  size_t Count() const;
  uint8_t FindFreeSlot() const;
  const RemoteRecord *FindByFrame(const rf::DecodedRfFrame &frame) const;
  RemoteRecord *FindByFrameMutable(const rf::DecodedRfFrame &frame);
  const RemoteRecord *Records() const;
  const RemoteRecord *FindBySlot(uint8_t slot) const;
  bool Upsert(const RemoteRecord &record);
  bool Remove(uint8_t slot);

 private:
  storage::LittleFsStore store_{};
  RemoteRecord records_[kMaxRemotes]{};
};

}  // namespace remotes
