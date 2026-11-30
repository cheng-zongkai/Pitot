#pragma once

#include <windows.h>

#include <winternl.h>

#include <cstddef>
#include <cstdint>
#include <cstring>

// NtQuerySystemInformation 用到的、winternl.h 里没有完整公开的结构。
// 布局取自 phnt（System Informer 的 ntexapi.h），只用于 x64；字段偏移用 static_assert 钉住。
// phnt: Copyright (c) 2022 Winsider Seminars & Solutions, Inc., MIT License（全文见 THIRD_PARTY_NOTICES.md）。

namespace pitot::sampler::nt {

inline constexpr NTSTATUS kStatusSuccess = 0;
inline constexpr NTSTATUS kStatusInfoLengthMismatch = static_cast<NTSTATUS>(0xC0000004L);
inline constexpr NTSTATUS kStatusPrivilegeNotHeld = static_cast<NTSTATUS>(0xC0000061L);

inline constexpr auto kSystemProcessInformation = static_cast<SYSTEM_INFORMATION_CLASS>(5);
inline constexpr auto kSystemExtendedProcessInformation = static_cast<SYSTEM_INFORMATION_CLASS>(57);
inline constexpr auto kSystemMemoryListInformation = static_cast<SYSTEM_INFORMATION_CLASS>(80);

// x64 下完整的 SYSTEM_PROCESS_INFORMATION（含尾部 I/O 计数）与 SYSTEM_EXTENDED_THREAD_INFORMATION 大小
inline constexpr size_t kSystemProcessInfoSize = 256;
inline constexpr size_t kSystemExtendedThreadInfoSize = 136;

// SYSTEM_PROCESS_INFORMATION_EXTENSION 开头即是 PROCESS_DISK_COUNTERS（D-092）。
// Win10/11 的 SystemExtendedProcessInformation(57) 在扩展线程数组之后紧跟此扩展块。
struct ProcessDiskCounters {
    uint64_t bytes_read = 0;
    uint64_t bytes_written = 0;
    uint64_t read_ops = 0;
    uint64_t write_ops = 0;
    uint64_t flush_ops = 0;
};
static_assert(sizeof(ProcessDiskCounters) == 40);

// 从单条 SystemExtendedProcessInformation 记录中安全读取 PROCESS_DISK_COUNTERS。
// 同时校验扩展块落在本条记录范围内，且不与紧随其后的 ImageName 字符串缓冲区重叠。
inline bool ReadDiskCounters(const void* entry, size_t entry_bytes, uint32_t thread_count, const wchar_t* image_buffer,
                             ProcessDiskCounters& out) noexcept {
    if (!entry || entry_bytes < kSystemProcessInfoSize) {
        return false;
    }
    const size_t ext_offset = kSystemProcessInfoSize + static_cast<size_t>(thread_count) * kSystemExtendedThreadInfoSize;
    if (ext_offset < kSystemProcessInfoSize || ext_offset > entry_bytes ||
        entry_bytes - ext_offset < sizeof(ProcessDiskCounters)) {
        return false;
    }
    const auto* base = static_cast<const unsigned char*>(entry);
    if (image_buffer) {
        const auto* name_ptr = reinterpret_cast<const unsigned char*>(image_buffer);
        if (name_ptr >= base && name_ptr < base + entry_bytes) {
            const auto name_offset = static_cast<size_t>(name_ptr - base);
            if (name_offset < ext_offset + sizeof(ProcessDiskCounters)) {
                return false;
            }
        }
    }
    std::memcpy(&out, base + ext_offset, sizeof(out));
    return true;
}

// SYSTEM_PROCESS_INFORMATION 的前半部分，后面紧跟着线程数组（不用）
struct SystemProcessInfo {
    ULONG NextEntryOffset;
    ULONG NumberOfThreads;
    LARGE_INTEGER WorkingSetPrivateSize;
    ULONG HardFaultCount;
    ULONG NumberOfThreadsHighWatermark;
    ULONGLONG CycleTime;
    LARGE_INTEGER CreateTime;
    LARGE_INTEGER UserTime;
    LARGE_INTEGER KernelTime;
    UNICODE_STRING ImageName;
    LONG BasePriority;
    HANDLE UniqueProcessId;
    HANDLE InheritedFromUniqueProcessId;
    ULONG HandleCount;
    ULONG SessionId;
    ULONG_PTR UniqueProcessKey;
    SIZE_T PeakVirtualSize;
    SIZE_T VirtualSize;
    ULONG PageFaultCount;
    SIZE_T PeakWorkingSetSize;
    SIZE_T WorkingSetSize;
};
static_assert(offsetof(SystemProcessInfo, WorkingSetPrivateSize) == 8);
static_assert(offsetof(SystemProcessInfo, CreateTime) == 32);
static_assert(offsetof(SystemProcessInfo, ImageName) == 56);
static_assert(offsetof(SystemProcessInfo, UniqueProcessId) == 80);
static_assert(offsetof(SystemProcessInfo, WorkingSetSize) == 144);

// SYSTEM_MEMORY_LIST_INFORMATION，单位是页
struct SystemMemoryListInfo {
    ULONG_PTR ZeroPageCount;
    ULONG_PTR FreePageCount;
    ULONG_PTR ModifiedPageCount;
    ULONG_PTR ModifiedNoWritePageCount;
    ULONG_PTR BadPageCount;
    ULONG_PTR PageCountByPriority[8];  // 备用列表，按优先级
    ULONG_PTR RepurposedPagesByPriority[8];
    ULONG_PTR ModifiedPageCountPageFile;
};
static_assert(sizeof(SystemMemoryListInfo) == 22 * sizeof(ULONG_PTR));

}  // namespace pitot::sampler::nt
