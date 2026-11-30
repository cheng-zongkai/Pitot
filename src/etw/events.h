#pragma once

#include <guiddef.h>

#include <cstddef>
#include <cstdint>

namespace pitot::etw {

// 系统记录器会话（D-007、D-092）收到的内核网络事件。
// 事件类 GUID、操作码和字段偏移见 docs/subsystems/etw.md，2026-11-04 用 TDH 在本机逐项核对过。

// 事件类 GUID（MOF 类 TcpIp、UdpIp）
inline constexpr GUID kTcpIpGuid = {0x9a280ac0, 0xc8e0, 0x11d1, {0x84, 0xe2, 0x00, 0xc0, 0x4f, 0xb9, 0x98, 0xa2}};
inline constexpr GUID kUdpIpGuid = {0xbf3a50c5, 0xa9c9, 0x4988, {0xa0, 0x05, 0x2d, 0xf0, 0xb7, 0xc8, 0x0f, 0x80}};

// 操作码（TcpIp 和 UdpIp 相同）
inline constexpr uint8_t kNetSendV4 = 10;
inline constexpr uint8_t kNetRecvV4 = 11;
inline constexpr uint8_t kNetSendV6 = 26;
inline constexpr uint8_t kNetRecvV6 = 27;

// 字段偏移
inline constexpr size_t kNetPidOffset = 0;         // PID
inline constexpr size_t kNetSizeOffset = 4;        // size
inline constexpr size_t kNetDaddrOffset = 8;       // 远端地址
inline constexpr size_t kNetSaddrV4Offset = 12;    // 本地地址（收发两个方向都是本机这一端）
inline constexpr size_t kNetSaddrV6Offset = 24;

enum class EventKind : uint8_t {
    None,
    NetReceive,  // pid、bytes
    NetSend,
};

struct ParsedEvent {
    EventKind kind = EventKind::None;
    uint32_t pid = 0;
    uint32_t bytes = 0;
};

// 只认上面列出的网络事件，其余（含长度不够、本机回环流量）返回 None。
// 回环流量不经过网卡，算进来会和网速对不上
ParsedEvent ParseEvent(const GUID& provider, uint8_t opcode, const void* data, size_t length) noexcept;

}  // namespace pitot::etw
