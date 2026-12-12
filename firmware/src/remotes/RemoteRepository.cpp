#include "remotes/RemoteRepository.h"

namespace remotes {

namespace {

constexpr char kRemoteStorePath[] = "/remotes.bin";

struct RemoteStoreBlob {
  uint32_t version;
  RemoteRecord records[20];
};

}  // namespace

bool RemoteRepository::Load() {
  if (!store_.Exists(kRemoteStorePath)) {
    return true;
  }

  RemoteStoreBlob blob{};
  if (!store_.ReadBytes(kRemoteStorePath, &blob, sizeof(blob)) ||
      blob.version != 1) {
    return false;
  }

  for (size_t index = 0; index < 20; ++index) {
    records_[index] = blob.records[index];
  }
  return true;
}

bool RemoteRepository::Save() {
  RemoteStoreBlob blob{1, {}};
  for (size_t index = 0; index < 20; ++index) {
    blob.records[index] = records_[index];
  }
  return store_.WriteBytesAtomic(kRemoteStorePath, &blob, sizeof(blob));
}

size_t RemoteRepository::Count() const {
  size_t count = 0;
  for (const auto &record : records_) {
    count += record.slot != 0 ? 1U : 0U;
  }
  return count;
}

uint8_t RemoteRepository::FindFreeSlot() const {
  for (uint8_t slot = 1; slot <= 20; ++slot) {
    if (records_[slot - 1].slot == 0) {
      return slot;
    }
  }
  return 0;
}

const RemoteRecord *RemoteRepository::FindByFrame(
    const rf::DecodedRfFrame &frame) const {
  for (const auto &record : records_) {
    if (record.slot != 0 && record.Matches(frame)) {
      return &record;
    }
  }
  return nullptr;
}

RemoteRecord *RemoteRepository::FindByFrameMutable(
    const rf::DecodedRfFrame &frame) {
  for (auto &record : records_) {
    if (record.slot != 0 && record.Matches(frame)) {
      return &record;
    }
  }
  return nullptr;
}

const RemoteRecord *RemoteRepository::Records() const { return records_; }

const RemoteRecord *RemoteRepository::FindBySlot(uint8_t slot) const {
  return slot >= 1 && slot <= 20 && records_[slot - 1].slot != 0
             ? &records_[slot - 1]
             : nullptr;
}

bool RemoteRepository::Upsert(const RemoteRecord &record) {
  if (record.slot < 1 || record.slot > 20) {
    return false;
  }

  for (const auto &existing : records_) {
    if (existing.slot != 0 && existing.slot != record.slot &&
        existing.rawCode == record.rawCode) {
      return false;
    }
  }

  records_[record.slot - 1] = record;
  return Save();
}

bool RemoteRepository::Remove(uint8_t slot) {
  if (slot < 1 || slot > 20) {
    return false;
  }

  records_[slot - 1] = {};
  return Save();
}

}  // namespace remotes
