#pragma once
#include <cstdint>
#include <cstddef>

#pragma pack(push, 1)
struct TelemetryPacket {
    uint8_t  version;
    uint8_t  type;
    float    cpu_temp;
    float    gpu_temp;
    float    ssd_temp;
    uint32_t local_ip;
    char     public_ip[16];
    uint64_t timestamp_ms;
    uint16_t checksum;
};
#pragma pack(pop)

static_assert(sizeof(TelemetryPacket) == 44, "Packet size must be 44");

inline uint16_t crc16(const uint8_t* data, size_t len) {
    uint16_t crc = 0xFFFF;
    for (size_t i = 0; i < len; ++i) {
        crc ^= (uint16_t)data[i] << 8;
        for (int j = 0; j < 8; ++j) {
            if (crc & 0x8000) crc = (crc << 1) ^ 0x1021;
            else crc <<= 1;
        }
    }
    return crc;
}