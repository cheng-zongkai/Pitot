// 进程列表统计、处理器实例名解析、磁盘扩展计数解析

#include <cmath>
#include <cstring>
#include <vector>

#include "sampler/cpu_info.h"
#include "sampler/nt_system.h"
#include "sampler/process_stats.h"
#include "test.h"

TEST_CASE("gpu processes: grouped by app, sorted by usage then VRAM") {
    using pitot::sampler::GpuProcessGroups;
    using pitot::sampler::GpuProcessUsage;
    using pitot::sampler::kHiddenGroup;
    std::array<pitot::sampler::ProcessEntry, pitot::sampler::kMaxTopProcesses> out{};
    GpuProcessGroups groups;
    groups.Reserve(16);
    const GpuProcessUsage usage[] = {
        {10, 5.0, 100, 1},             // 程序 1 的两个进程
        {11, 20.0, 300, 1},
        {20, 0.0, 900, 2},             // 程序 2：不占 GPU，但显存最多
        {30, 0.0, 50, 3},              // 程序 3：都比 2 小
        {40, 99.0, 999, kHiddenGroup},  // 不显示的进程
    };
    const int n = groups.Build(usage, 5, out);
    CHECK(n == 3);
    CHECK(out[0].app_id == 1u && out[0].value == 25.0 && out[0].value2 == 400.0 && out[0].count == 2);
    CHECK(out[0].child_count == 2 && out[0].children[0].pid == 11u && out[0].children[1].pid == 10u);
    CHECK(out[1].app_id == 2u && out[1].value2 == 900.0);  // 利用率相同时显存大的在前
    CHECK(out[2].app_id == 3u);
    // 行数上限
    CHECK(groups.Build(usage, 1, out) == 1 && out[0].app_id == 1u);
    CHECK(groups.Build({}, 5, out) == 0);
}

TEST_CASE("gpu processes: idle rows dropped, unreadable VRAM is not zero") {
    using pitot::sampler::GpuProcessGroups;
    using pitot::sampler::GpuProcessUsage;
    using pitot::sampler::kUnknownBytes;
    std::array<pitot::sampler::ProcessEntry, pitot::sampler::kMaxTopProcesses> out{};
    GpuProcessGroups groups;
    const GpuProcessUsage usage[] = {
        {1, 0.0, kUnknownBytes, 1},  // 受保护、空闲：不显示
        {2, 0.0, 0, 2},              // 开过设备但没用：不显示
        {3, 2.0, kUnknownBytes, 3},  // 在用 GPU 但显存读不到：显示，显存为 −1（界面显示“—”）
    };
    const int n = groups.Build(usage, 5, out);
    CHECK(n == 1);
    CHECK(out[0].app_id == 3u && out[0].value == 2.0 && out[0].value2 < 0);
    CHECK(out[0].child_count == 1 && out[0].children[0].value2 < 0);
}

namespace {

using pitot::sampler::kHiddenGroup;
using pitot::sampler::ProcessRecord;
using pitot::sampler::ProcessStats;
using pitot::sampler::Snapshot;

ProcessRecord Proc(uint64_t pid, uint32_t group, int64_t cpu, uint64_t bytes, int64_t create = 1) {
    ProcessRecord r;
    r.pid = pid;
    r.create_time = create;
    r.cpu_time = cpu;
    r.private_bytes = bytes;
    r.group = group;
    return r;
}

ProcessRecord DiskProc(uint64_t pid, uint32_t group, uint64_t read_bytes, uint64_t write_bytes, int64_t create = 1) {
    ProcessRecord r = Proc(pid, group, 0, 1, create);
    r.disk_read_bytes = read_bytes;
    r.disk_write_bytes = write_bytes;
    r.disk_valid = true;
    return r;
}

bool Near(double a, double b) { return std::fabs(a - b) < 1e-6; }

}  // namespace

TEST_CASE("processor instance: group,number") {
    using pitot::sampler::ParseProcessorInstance;
    CHECK(ParseProcessorInstance(L"0,0") == 0);
    CHECK(ParseProcessorInstance(L"0,11") == 11);
    CHECK(ParseProcessorInstance(L"1,3") == 67);
    CHECK(ParseProcessorInstance(L"_Total") == -1);
    CHECK(ParseProcessorInstance(L"0,_Total") == -1);
    CHECK(ParseProcessorInstance(L"0,") == -1);
    CHECK(ParseProcessorInstance(L"0,1x") == -1);
    CHECK(ParseProcessorInstance(L"") == -1);
    CHECK(ParseProcessorInstance(nullptr) == -1);
}

TEST_CASE("process stats: first round has memory but no cpu or disk") {
    ProcessStats stats;
    std::vector<ProcessRecord> r = {Proc(0, kHiddenGroup, 1000, 0), Proc(4, 1, 50, 100), Proc(100, 2, 10, 300)};
    r[1].disk_valid = true;
    r[1].disk_write_bytes = 5000;
    Snapshot s;
    stats.Update(r, 10.0, 0, 0.0, 5, s);
    CHECK(s.top_valid);
    CHECK(!s.top_cpu_valid);
    CHECK(s.top_cpu_count == 0);
    CHECK(!s.top_disk_valid);
    CHECK(s.top_disk_count == 0);
    CHECK(s.top_memory_count == 2);  // 空闲进程不算
    CHECK(s.top_memory[0].app_id == 2);
    CHECK(s.top_memory[0].value == 300);
}

TEST_CASE("process stats: same program merges and lists its processes") {
    ProcessStats stats;
    std::vector<ProcessRecord> r = {Proc(8, 7, 0, 100), Proc(12, 7, 0, 200), Proc(16, 3, 0, 250)};
    Snapshot s;
    stats.Update(r, std::nullopt, 0, 0.0, 5, s);
    CHECK(s.top_memory_count == 2);
    const auto& top = s.top_memory[0];
    CHECK(top.app_id == 7);
    CHECK(top.value == 300);
    CHECK(top.count == 2);
    CHECK(top.child_count == 2);
    CHECK(top.children[0].pid == 12);  // 大的在前
    CHECK(top.children[0].value == 200);
    CHECK(top.children[1].pid == 8);
    CHECK(s.top_memory[1].child_count == 1);
}

TEST_CASE("process stats: children are capped and sorted") {
    ProcessStats stats;
    std::vector<ProcessRecord> r;
    for (uint64_t i = 0; i < 12; ++i) {
        r.push_back(Proc(100 + i * 4, 5, 0, (i + 1) * 10));
    }
    Snapshot s;
    stats.Update(r, std::nullopt, 0, 0.0, 5, s);
    const auto& e = s.top_memory[0];
    CHECK(e.count == 12);
    CHECK(e.child_count == pitot::sampler::kMaxChildren);
    CHECK(e.children[0].value == 120);
    CHECK(e.children[7].value == 50);
}

TEST_CASE("process stats: cpu share scaled to total utility") {
    ProcessStats stats;
    std::vector<ProcessRecord> r1 = {Proc(0, kHiddenGroup, 0, 0), Proc(8, 1, 100, 1), Proc(12, 2, 100, 1)};
    Snapshot s;
    stats.Update(r1, 0.0, 0, 0.0, 5, s);
    // 第二轮：pid 8 用了 300，pid 12 用了 100，空闲进程用了 10000（不计入）
    std::vector<ProcessRecord> r2 = {Proc(12, 2, 200, 1), Proc(0, kHiddenGroup, 10000, 0), Proc(8, 1, 400, 1)};
    stats.Update(r2, 20.0, 0, 1.0, 5, s);
    CHECK(s.top_cpu_valid);
    CHECK(s.top_cpu_count == 2);
    CHECK(s.top_cpu[0].app_id == 1);
    CHECK(Near(s.top_cpu[0].value, 15.0));
    CHECK(Near(s.top_cpu[0].children[0].value, 15.0));
    CHECK(Near(s.top_cpu[1].value, 5.0));
}

TEST_CASE("process stats: exited, new and reused pids") {
    ProcessStats stats;
    std::vector<ProcessRecord> r1 = {Proc(8, 1, 1000, 1, 1), Proc(12, 2, 500, 1, 1)};
    Snapshot s;
    stats.Update(r1, std::nullopt, 0, 0.0, 5, s);
    // pid 8 被新进程复用（创建时间不同），pid 12 退出，pid 20 新出现
    std::vector<ProcessRecord> r2 = {Proc(8, 3, 30, 1, 2), Proc(20, 4, 10, 1, 3)};
    stats.Update(r2, std::nullopt, 100.0, 1.0, 5, s);
    CHECK(s.top_cpu_count == 2);
    // 复用 pid 的进程不能拿旧进程的时间做差（否则是负数或巨大值），整段 30 都算本轮
    CHECK(s.top_cpu[0].app_id == 3);
    CHECK(Near(s.top_cpu[0].value, 30.0));
    CHECK(Near(s.top_cpu[1].value, 10.0));
}

TEST_CASE("process stats: hidden group excluded, keeps top N") {
    ProcessStats stats;
    std::vector<ProcessRecord> r;
    for (uint32_t i = 0; i < 7; ++i) {
        r.push_back(Proc(100 + i * 4, i + 1, 0, (i + 1) * 10));
    }
    r.push_back(Proc(300, kHiddenGroup, 0, 1'000'000));  // Memory Compression
    Snapshot s;
    stats.Update(r, std::nullopt, 0, 0.0, 5, s);
    CHECK(s.top_memory_count == 5);
    CHECK(s.top_memory[0].app_id == 7);
    CHECK(s.top_memory[4].app_id == 3);
}

TEST_CASE("process stats: reset drops the baseline") {
    ProcessStats stats;
    std::vector<ProcessRecord> r = {DiskProc(8, 1, 100, 200)};
    r[0].cpu_time = 100;
    Snapshot s;
    stats.Update(r, 5.0, 0, 0.0, 5, s);
    stats.Reset();
    Snapshot s2;
    stats.Update(r, 5.0, 0, 1.0, 5, s2);
    CHECK(!s2.top_cpu_valid);
    CHECK(!s2.top_disk_valid);
}

TEST_CASE("disk counters: ReadDiskCounters validates bounds and image overlap") {
    using namespace pitot::sampler::nt;
    constexpr uint32_t kThreads = 3;
    constexpr size_t kExtOff = kSystemProcessInfoSize + kThreads * kSystemExtendedThreadInfoSize;
    std::vector<unsigned char> buf(kExtOff + 368 + 32, 0);
    const ProcessDiskCounters expected{123456789ull, 987654321ull, 42ull, 99ull, 7ull};
    std::memcpy(buf.data() + kExtOff, &expected, sizeof(expected));

    ProcessDiskCounters out{};
    const auto* name_after = reinterpret_cast<const wchar_t*>(buf.data() + kExtOff + 368);
    CHECK(ReadDiskCounters(buf.data(), buf.size(), kThreads, name_after, out));
    CHECK(out.bytes_read == expected.bytes_read && out.bytes_written == expected.bytes_written &&
          out.read_ops == expected.read_ops && out.write_ops == expected.write_ops &&
          out.flush_ops == expected.flush_ops);

    // 没有名称指针（例如空闲进程）时只要长度够就能读
    out = {};
    CHECK(ReadDiskCounters(buf.data(), buf.size(), kThreads, nullptr, out));
    CHECK(out.bytes_written == expected.bytes_written);

    // 名称缓冲区落在扩展块里（旧布局没有扩展块）时必须拒绝
    const auto* name_overlap = reinterpret_cast<const wchar_t*>(buf.data() + kExtOff + 8);
    CHECK(!ReadDiskCounters(buf.data(), buf.size(), kThreads, name_overlap, out));

    // 长度不足或空指针时拒绝
    CHECK(!ReadDiskCounters(buf.data(), kExtOff + sizeof(ProcessDiskCounters) - 1, kThreads, nullptr, out));
    CHECK(!ReadDiskCounters(nullptr, buf.size(), kThreads, nullptr, out));
}

TEST_CASE("process stats: disk rates merge apps and handle new, reused and exited pids") {
    ProcessStats stats;
    stats.Reserve(16);
    Snapshot s;
    std::vector<ProcessRecord> r1 = {
        DiskProc(4, 1, 1000, 5000, 1),    // System
        DiskProc(100, 2, 0, 10000, 1),    // Termius 进程 1
        DiskProc(104, 2, 500, 20000, 1),  // Termius 进程 2
        DiskProc(200, 3, 100, 100, 1),    // 下轮会退出
    };
    stats.Update(r1, std::nullopt, 0, 0.0, 5, s);
    CHECK(!s.top_disk_valid);

    // 0.25 秒补采轮：Termius 两进程合计写 350 KB（1.4 MB/s），System 写 150 KB（0.6 MB/s），
    // pid 200 被新进程复用（create_time 变为 2），新进程自带 50 KB 读
    std::vector<ProcessRecord> r2 = {
        DiskProc(4, 1, 1000, 5000 + 150'000, 1),
        DiskProc(100, 2, 0, 10000 + 250'000, 1),
        DiskProc(104, 2, 500, 20000 + 100'000, 1),
        DiskProc(200, 4, 50'000, 0, 2),
        DiskProc(300, kHiddenGroup, 9'000'000, 9'000'000, 1),
    };
    stats.Update(r2, std::nullopt, 0, 0.25, 5, s);
    CHECK(s.top_disk_valid);
    CHECK(s.top_disk_count == 3);
    CHECK(s.top_disk[0].app_id == 2u && Near(s.top_disk[0].value, 0.0) && Near(s.top_disk[0].value2, 1'400'000.0));
    CHECK(s.top_disk[0].count == 2 && s.top_disk[0].child_count == 2 && s.top_disk[0].children[0].pid == 100u);
    CHECK(s.top_disk[1].app_id == 1u && Near(s.top_disk[1].value2, 600'000.0));
    CHECK(s.top_disk[2].app_id == 4u && Near(s.top_disk[2].value, 200'000.0));
}

TEST_CASE("process stats: disk rows are held for 5 seconds, then dropped") {
    ProcessStats stats;
    stats.Reserve(8);
    Snapshot s;
    std::vector<ProcessRecord> r1 = {DiskProc(10, 1, 0, 0, 1), DiskProc(20, 2, 0, 0, 1)};
    stats.Update(r1, std::nullopt, 0, 0.0, 5, s);

    std::vector<ProcessRecord> r2 = {DiskProc(10, 1, 0, 1000, 1), DiskProc(20, 2, 500, 0, 1)};
    stats.Update(r2, std::nullopt, 0, 1.0, 5, s);
    CHECK(s.top_disk_valid && s.top_disk_count == 2);

    // 之后 5 秒无新读写：保留在列表里，速率为 0；pid 20 退出后立刻移除
    for (int i = 0; i < 5; ++i) {
        std::vector<ProcessRecord> idle = {DiskProc(10, 1, 0, 1000, 1)};
        stats.Update(idle, std::nullopt, 0, 1.0, 5, s);
        CHECK(s.top_disk_valid && s.top_disk_count == 1 && s.top_disk[0].app_id == 1u &&
              Near(s.top_disk[0].value, 0.0) && Near(s.top_disk[0].value2, 0.0));
    }
    // 第 6 秒超出 5 秒保留期，清空
    std::vector<ProcessRecord> expired = {DiskProc(10, 1, 0, 1000, 1)};
    stats.Update(expired, std::nullopt, 0, 1.0, 5, s);
    CHECK(s.top_disk_valid && s.top_disk_count == 0);
}

TEST_CASE("process stats: missing disk counters degrade without fake zeros") {
    ProcessStats stats;
    Snapshot s;
    std::vector<ProcessRecord> r1 = {Proc(10, 1, 0, 100)};
    std::vector<ProcessRecord> r2 = {Proc(10, 1, 50, 100)};
    stats.Update(r1, std::nullopt, 0, 0.0, 5, s);
    stats.Update(r2, std::nullopt, 100.0, 1.0, 5, s);
    CHECK(s.top_cpu_valid);
    CHECK(!s.top_disk_valid && s.top_disk_count == 0);
}

TEST_CASE("process stats: disk reconciliation attributes Lazy Writer residual to System") {
    using pitot::sampler::DiskTotals;
    ProcessStats stats;
    stats.Reserve(8);
    Snapshot s;
    std::vector<ProcessRecord> r1 = {DiskProc(4, 1, 0, 0, 1), DiskProc(100, 2, 0, 0, 1)};
    stats.Update(r1, std::nullopt, 0, 0.0, 5, s);

    // 物理磁盘写 6.5 MB/s，进程计数里只有 App 2 写了 0.2 MB/s、System 写了 0：差额 6.3 MB/s 补记到 System
    std::vector<ProcessRecord> r2 = {DiskProc(4, 1, 0, 0, 1), DiskProc(100, 2, 0, 200'000, 1)};
    stats.Update(r2, std::nullopt, 0, 1.0, 5, s, DiskTotals{0.0, 6'500'000.0});
    CHECK(s.top_disk_valid && s.top_disk_count == 2);
    CHECK(s.top_disk[0].app_id == 1u && Near(s.top_disk[0].value, 0.0) && Near(s.top_disk[0].value2, 6'300'000.0));
    CHECK(s.top_disk[1].app_id == 2u && Near(s.top_disk[1].value, 0.0) && Near(s.top_disk[1].value2, 200'000.0));

    // 差额低于 1 KB/s（显示为 0 KB/s）且 System 此前未活跃时，不刷出多余的 System 行
    ProcessStats stats2;
    Snapshot s2;
    std::vector<ProcessRecord> a1 = {DiskProc(4, 1, 0, 0, 1), DiskProc(100, 2, 0, 0, 1)};
    std::vector<ProcessRecord> a2 = {DiskProc(4, 1, 0, 0, 1), DiskProc(100, 2, 0, 500'000, 1)};
    stats2.Update(a1, std::nullopt, 0, 0.0, 5, s2);
    stats2.Update(a2, std::nullopt, 0, 1.0, 5, s2, DiskTotals{500.0, 500'800.0});
    CHECK(s2.top_disk_valid && s2.top_disk_count == 1);
    CHECK(s2.top_disk[0].app_id == 2u && Near(s2.top_disk[0].value2, 500'000.0));
}

TEST_CASE("process stats: disk reconciliation scales excess buffered writes and folds Memory Compression") {
    using pitot::sampler::DiskTotals;
    ProcessStats stats;
    stats.Reserve(8);
    Snapshot s;
    ProcessRecord mc1 = DiskProc(300, kHiddenGroup, 0, 0, 1);
    mc1.disk_to_system = true;
    std::vector<ProcessRecord> r1 = {DiskProc(4, 1, 0, 0, 1), DiskProc(100, 2, 0, 0, 1), DiskProc(200, 3, 0, 0, 1), mc1};
    stats.Update(r1, std::nullopt, 0, 0.0, 5, s);

    // 读方向：Memory Compression 读 1 MB + App 2 读 0，物理读 3 MB/s → System 得到 1 MB（并入）+ 2 MB（差额）= 3 MB/s；
    // 写方向：App 2 缓冲写 60 MB + App 3 缓冲写 40 MB（合计 100 MB/s），物理写 10 MB/s → 按比例缩放到 6 MB/s 和 4 MB/s
    ProcessRecord mc2 = DiskProc(300, kHiddenGroup, 1'000'000, 0, 1);
    mc2.disk_to_system = true;
    std::vector<ProcessRecord> r2 = {
        DiskProc(4, 1, 0, 0, 1),
        DiskProc(100, 2, 0, 60'000'000, 1),
        DiskProc(200, 3, 0, 40'000'000, 1),
        mc2,
    };
    stats.Update(r2, std::nullopt, 0, 1.0, 5, s, DiskTotals{3'000'000.0, 10'000'000.0});
    CHECK(s.top_disk_valid && s.top_disk_count == 3);
    CHECK(s.top_disk[0].app_id == 2u && Near(s.top_disk[0].value, 0.0) && Near(s.top_disk[0].value2, 6'000'000.0));
    CHECK(s.top_disk[1].app_id == 3u && Near(s.top_disk[1].value, 0.0) && Near(s.top_disk[1].value2, 4'000'000.0));
    CHECK(s.top_disk[2].app_id == 1u && Near(s.top_disk[2].value, 3'000'000.0) && Near(s.top_disk[2].value2, 0.0));
}

TEST_CASE("process stats: buffered write scaled to zero does not add idle row, held rows remain") {
    using pitot::sampler::DiskTotals;
    ProcessStats stats;
    stats.Reserve(8);
    Snapshot s;
    std::vector<ProcessRecord> r1 = {DiskProc(4, 1, 0, 0, 1), DiskProc(100, 2, 0, 0, 1), DiskProc(200, 3, 0, 0, 1)};
    stats.Update(r1, std::nullopt, 0, 0.0, 5, s);

    // 第 2 轮：App 2 实际写入 5 MB/s，进入 5 秒保留期
    std::vector<ProcessRecord> r2 = {DiskProc(4, 1, 0, 0, 1), DiskProc(100, 2, 0, 5'000'000, 1), DiskProc(200, 3, 0, 0, 1)};
    stats.Update(r2, std::nullopt, 0, 1.0, 5, s, DiskTotals{0.0, 5'000'000.0});
    CHECK(s.top_disk_count == 1 && s.top_disk[0].app_id == 2u);

    // 第 3 轮：物理盘完全空闲（0 B/s），App 3 刚写了 2 MB 到缓存被缩放到 0，不应新增 0 行；App 2 继续保留为 0
    std::vector<ProcessRecord> r3 = {DiskProc(4, 1, 0, 0, 1), DiskProc(100, 2, 0, 5'000'000, 1),
                                     DiskProc(200, 3, 0, 2'000'000, 1)};
    stats.Update(r3, std::nullopt, 0, 1.0, 5, s, DiskTotals{0.0, 0.0});
    CHECK(s.top_disk_valid && s.top_disk_count == 1);
    CHECK(s.top_disk[0].app_id == 2u && Near(s.top_disk[0].value, 0.0) && Near(s.top_disk[0].value2, 0.0));
}
