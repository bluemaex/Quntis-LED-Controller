#pragma once

// Radio packet of the Quntis LI-HY-0214-GY monitor light bar (2.4 GHz remote).
//
// The remote uses a Panchip XN297 radio. An nRF24L01+ can talk to it with these settings:
// channel 80 (2480 MHz), 1 Mbps, nRF24 CRC off, no auto-ack, 3-byte address 71 0F 55
// (the XN297 sync). After the sync, a packet has 19 bytes:
//   [5-byte address] [11 scrambled data bytes] [2-byte CRC] [AF]
// Data bytes, after descrambling and bit reversal:
//   [remote id x4] [command 30] [brightness] [color temp] [backlight] [mode] [counter] [sum]
// Each packet carries the full lamp state:
//   brightness  00 = main light off, 03..FF = on (the remote uses 1A, 55, A9, FF)
//   color temp  00 (3000 K) .. 47 (4000 K) .. A2 (5000 K) .. FF (6500 K)
//   backlight   00 = off, E9 = on
// Decoded from a LI-HY-0214-GY remote. Same framing as the LI-HY-0213-GY
// (github.com/gharl77/Quntis-LED-Controller), but the 0214 always sends command 30
// and uses E9 (not FF) for backlight on.

#include <cstdint>

namespace esphome::quntis_0214::protocol {

static const uint8_t SYNC[3] = {0x55, 0x0F, 0x71};  // 71 0F 55, LSB first for the nRF24
static const uint8_t SCRAMBLE[11] = {0xBC, 0xE5, 0x66, 0x0D, 0xAE, 0x8C, 0x88, 0x12, 0x69, 0xEE, 0x1F};
static const uint8_t TRAILER = 0xAF;
static const uint8_t PACKET_LENGTH = 19;
static const uint8_t DATA_LENGTH = 11;

static const uint8_t COMMAND = 0x30;
static const uint8_t BACKLIGHT_ON = 0xE9;
static const uint8_t BACKLIGHT_OFF = 0x00;
static const uint8_t MIN_LEVEL = 0x03;

// Data byte positions.
static const uint8_t D_COMMAND = 4;
static const uint8_t D_BRIGHTNESS = 5;
static const uint8_t D_COLOR_TEMP = 6;
static const uint8_t D_BACKLIGHT = 7;
static const uint8_t D_MODE = 8;
static const uint8_t D_COUNTER = 9;

inline uint8_t reverse_bits(uint8_t value) {
  uint8_t reversed = 0;
  for (uint8_t i = 0; i < 8; i++)
    reversed = (reversed << 1) | ((value >> i) & 1);
  return reversed;
}

inline uint16_t packet_crc(const uint8_t *data, uint8_t length) {
  uint16_t crc = 0xB5D2;
  for (uint8_t i = 0; i < length; i++) {
    crc ^= data[i] << 8;
    for (uint8_t bit = 0; bit < 8; bit++)
      crc = (crc & 0x8000) ? (crc << 1) ^ 0x1021 : crc << 1;
  }
  return crc ^ 0xF494;
}

// Builds a packet from the address and the first 10 data bytes. The sum is added here.
inline void encode(const uint8_t *address, const uint8_t *data, uint8_t *packet) {
  uint8_t sum = 0;
  for (uint8_t i = 0; i < 5; i++)
    packet[i] = address[i];
  for (uint8_t i = 0; i < DATA_LENGTH; i++) {
    uint8_t value = i < 10 ? data[i] : sum;
    sum += value;
    packet[5 + i] = reverse_bits(value) ^ SCRAMBLE[i];
  }
  uint16_t crc = packet_crc(packet, 16);
  packet[16] = crc >> 8;
  packet[17] = crc & 0xFF;
  packet[18] = TRAILER;
}

// Reads the 11 data bytes. Returns false if the CRC, trailer or sum is wrong.
inline bool decode(const uint8_t *packet, uint8_t *data) {
  uint16_t crc = packet_crc(packet, 16);
  if (packet[16] != (crc >> 8) || packet[17] != (crc & 0xFF) || packet[18] != TRAILER)
    return false;
  uint8_t sum = 0;
  for (uint8_t i = 0; i < DATA_LENGTH; i++) {
    data[i] = reverse_bits(packet[5 + i] ^ SCRAMBLE[i]);
    if (i < 10)
      sum += data[i];
  }
  return sum == data[10];
}

// Color temperature: the remote's four presets, linear in between.
static const float PRESET_KELVIN[4] = {3000.0f, 4000.0f, 5000.0f, 6500.0f};
static const float PRESET_BYTE[4] = {0.0f, 71.0f, 162.0f, 255.0f};

inline uint8_t kelvin_to_byte(float kelvin) {
  if (kelvin <= PRESET_KELVIN[0])
    return 0;
  for (uint8_t i = 0; i < 3; i++) {
    if (kelvin <= PRESET_KELVIN[i + 1]) {
      float t = (kelvin - PRESET_KELVIN[i]) / (PRESET_KELVIN[i + 1] - PRESET_KELVIN[i]);
      return (uint8_t) (PRESET_BYTE[i] + t * (PRESET_BYTE[i + 1] - PRESET_BYTE[i]) + 0.5f);
    }
  }
  return 0xFF;
}

inline float byte_to_kelvin(uint8_t value) {
  for (uint8_t i = 0; i < 3; i++) {
    if (value <= PRESET_BYTE[i + 1]) {
      float t = (value - PRESET_BYTE[i]) / (PRESET_BYTE[i + 1] - PRESET_BYTE[i]);
      return PRESET_KELVIN[i] + t * (PRESET_KELVIN[i + 1] - PRESET_KELVIN[i]);
    }
  }
  return PRESET_KELVIN[3];
}

// Brightness: 0..1 from Home Assistant to MIN_LEVEL..FF.
inline uint8_t level_to_byte(float level) {
  if (level <= 0.0f)
    return MIN_LEVEL;
  if (level >= 1.0f)
    return 0xFF;
  return (uint8_t) (MIN_LEVEL + level * (0xFF - MIN_LEVEL) + 0.5f);
}

inline float byte_to_level(uint8_t value) {
  if (value <= MIN_LEVEL)
    return 0.01f;
  return (value - MIN_LEVEL) / float(0xFF - MIN_LEVEL);
}

}  // namespace esphome::quntis_0214::protocol
