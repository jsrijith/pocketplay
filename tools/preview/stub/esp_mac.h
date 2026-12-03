#pragma once
// The chip's MAC address, fixed on the PC.
#include <cstdint>

inline int esp_efuse_mac_get_default(uint8_t* mac) {
  static const uint8_t kMac[6] = {0x24, 0x6F, 0x28, 0x12, 0x34, 0x56};
  for (int i = 0; i < 6; i++) mac[i] = kMac[i];
  return 0;
}
