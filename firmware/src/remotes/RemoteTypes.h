#pragma once

#include <cstdint>

#include "rf/RfTypes.h"

namespace remotes {

/* Beds (remote buttons) per receiver. */
inline constexpr uint8_t kMaxRemotes = 32;

enum class RemoteButtonType : uint8_t {
  kUnknown = 0,
  kSos,
  kNurseCall,
  kServiceCall,
  kFood,
  kWater,
  kToiletAssistance,
  kHousekeeping,
  kCustom,
  // 0.3.0 (SmartCall modes): hotel, restaurant, office buttons.
  kCancel,        // 9: closes the open calls of its table / room / bed (no new call)
  kBill,          // 10
  kRoomService,   // 11
  kLaundry,       // 12
  kWaiter,        // 13
  kTeaCoffee,     // 14
  // 0.4.1 (home care mode)
  kMedicine,      // 15
};

inline constexpr uint8_t kMaxButtonType = 15;

inline const char *RemoteButtonTypeName(RemoteButtonType type) {
  switch (type) {
    case RemoteButtonType::kSos: return "sos";
    case RemoteButtonType::kNurseCall: return "nurse_call";
    case RemoteButtonType::kServiceCall: return "service_call";
    case RemoteButtonType::kFood: return "food";
    case RemoteButtonType::kWater: return "water";
    case RemoteButtonType::kToiletAssistance: return "toilet_assistance";
    case RemoteButtonType::kHousekeeping: return "housekeeping";
    case RemoteButtonType::kCustom: return "custom";
    case RemoteButtonType::kCancel: return "cancel";
    case RemoteButtonType::kBill: return "bill";
    case RemoteButtonType::kRoomService: return "room_service";
    case RemoteButtonType::kLaundry: return "laundry";
    case RemoteButtonType::kWaiter: return "waiter";
    case RemoteButtonType::kTeaCoffee: return "tea_coffee";
    case RemoteButtonType::kMedicine: return "medicine";
    default: return "unknown";
  }
}

enum class RemoteEventType : uint8_t {
  kNone = 0,
  kMappedRemote,
  kUnknownRemote,
  kLearningCandidate,
  kLearningDuplicate,
  kLearningConflict,
  kLearningTimeout,
  kLearningSaved,
  kLearningCapacityFull,
};

struct RemoteMetadata {
  char name[32]{};
  char siteId[16]{};
  char wardId[16]{};
  char roomId[16]{};
  char bedId[16]{};
  RemoteButtonType type = RemoteButtonType::kUnknown;
};

struct RemoteRecord {
  uint8_t slot = 0;
  uint32_t remoteId = 0;
  uint8_t buttonCode = 0;
  uint32_t rawCode = 0;
  char name[32]{};
  char siteId[16]{};
  char wardId[16]{};
  char roomId[16]{};
  char bedId[16]{};
  RemoteButtonType type = RemoteButtonType::kUnknown;
  bool enabled = false;
  uint32_t createdAtMs = 0;
  uint32_t updatedAtMs = 0;
  uint32_t lastSeenAtMs = 0;
  uint32_t pressCountLifetime = 0;

  bool Matches(const rf::DecodedRfFrame &frame) const {
    return rawCode == frame.rawCode && remoteId == frame.remoteId &&
           buttonCode == frame.buttonCode;
  }
};

struct RemoteEvent {
  RemoteEventType type = RemoteEventType::kNone;
  rf::DecodedRfFrame frame{};
  RemoteRecord remote{};
};

}  // namespace remotes

