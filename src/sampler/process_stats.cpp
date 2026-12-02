#include "sampler/process_stats.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace pitot::sampler {
namespace {

// 有序插入展开用的子行，只保留排在最前的 kMaxChildren 个。before(a, b) 为真表示 a 排在 b 前面
template <typename Before>
void InsertChild(ProcessEntry& e, const ProcessChild& child, Before before) {
    int pos = e.child_count;
    while (pos > 0 && !before(e.children[static_cast<size_t>(pos - 1)], child)) {
        --pos;
    }
    if (pos >= kMaxChildren) {
        return;
    }
    const int last = std::min(e.child_count, kMaxChildren - 1);
    for (int m = last; m > pos; --m) {
        e.children[static_cast<size_t>(m)] = e.children[static_cast<size_t>(m - 1)];
    }
    e.children[static_cast<size_t>(pos)] = child;
    e.child_count = std::min(e.child_count + 1, kMaxChildren);
}

}  // namespace

void ProcessStats::Reserve(size_t processes) {
    prev_.reserve(processes);
    next_.reserve(processes);
    deltas_.reserve(processes);
    order_.reserve(processes);
    groups_.reserve(processes);
    disk_held_.reserve(processes);
    next_disk_held_.reserve(processes);
    disk_raw_.reserve(processes);
    disk_usage_.reserve(processes);
    disk_groups_.Reserve(processes);
}

void ProcessStats::Reset() {
    primed_ = false;
    disk_clock_ = 0;
    // 用交换释放容量，clear 不会还内存
    std::vector<Prev>().swap(prev_);
    std::vector<Prev>().swap(next_);
    std::vector<int64_t>().swap(deltas_);
    std::vector<uint32_t>().swap(order_);
    std::vector<Group>().swap(groups_);
    std::vector<DiskHeld>().swap(disk_held_);
    std::vector<DiskHeld>().swap(next_disk_held_);
    std::vector<DiskRaw>().swap(disk_raw_);
    std::vector<IoProcessUsage>().swap(disk_usage_);
    disk_groups_.Reset();
}

double ProcessStats::ToPercent(int64_t delta) const {
    if (cpu_total_ && busy_ > 0) {
        return static_cast<double>(delta) / static_cast<double>(busy_) * *cpu_total_;
    }
    if (capacity_ > 0) {
        return std::min(100.0, static_cast<double>(delta) / capacity_ * 100.0);
    }
    return 0.0;
}

void ProcessStats::Update(std::span<ProcessRecord> records, std::optional<double> cpu_total, double capacity_100ns,
                          double elapsed_seconds, int top_n, Snapshot& out, DiskTotals disk_totals) {
    top_n = std::clamp(top_n, 0, kMaxTopProcesses);
    std::sort(records.begin(), records.end(),
              [](const ProcessRecord& a, const ProcessRecord& b) { return a.pid < b.pid; });

    // 1. 和上一轮按 pid 归并，算每个进程本轮用掉的 CPU 时间与磁盘读写字节
    deltas_.assign(records.size(), 0);
    disk_raw_.clear();
    disk_usage_.clear();
    next_disk_held_.clear();
    busy_ = 0;
    bool any_disk_valid = false;
    uint64_t hidden_read_delta = 0;
    uint64_t hidden_write_delta = 0;
    size_t system_idx = SIZE_MAX;
    const bool compute_disk = primed_ && elapsed_seconds > 0.0;
    if (compute_disk) {
        disk_clock_ += elapsed_seconds;
    }
    if (primed_) {
        size_t j = 0;
        size_t h = 0;
        for (size_t i = 0; i < records.size(); ++i) {
            const ProcessRecord& r = records[i];
            while (j < prev_.size() && prev_[j].pid < r.pid) {
                ++j;
            }
            const bool same_prev = j < prev_.size() && prev_[j].pid == r.pid && prev_[j].create_time == r.create_time;
            int64_t delta = r.cpu_time;
            if (same_prev) {
                delta = std::max<int64_t>(0, r.cpu_time - prev_[j].cpu_time);
            }
            deltas_[i] = delta;
            if (r.pid != 0) {
                busy_ += delta;
            }
            if (!compute_disk || !r.disk_valid) {
                continue;
            }
            any_disk_valid = true;
            if (r.pid == 0) {
                continue;
            }
            uint64_t read_delta = 0;
            uint64_t write_delta = 0;
            if (same_prev) {
                if (prev_[j].disk_valid) {
                    read_delta = r.disk_read_bytes >= prev_[j].disk_read ? r.disk_read_bytes - prev_[j].disk_read : 0;
                    write_delta =
                        r.disk_write_bytes >= prev_[j].disk_write ? r.disk_write_bytes - prev_[j].disk_write : 0;
                }
            } else {
                // 本轮新创建（或 pid 被复用）的进程，自创建以来的累计字节全算在本轮
                read_delta = r.disk_read_bytes;
                write_delta = r.disk_write_bytes;
            }
            if (r.group == kHiddenGroup) {
                if (r.disk_to_system) {
                    // Memory Compression 等系统内部进程的磁盘增量并入 System（D-093）
                    hidden_read_delta += read_delta;
                    hidden_write_delta += write_delta;
                }
                continue;
            }
            while (h < disk_held_.size() && disk_held_[h].pid < r.pid) {
                ++h;
            }
            const bool same_held =
                h < disk_held_.size() && disk_held_[h].pid == r.pid && disk_held_[h].create_time == r.create_time;
            const bool held = same_held && disk_clock_ - disk_held_[h].last_seen <= kDiskHoldSeconds;
            const bool is_system = r.pid == kSystemPid;
            if (read_delta + write_delta > 0 || held || is_system) {
                if (is_system) {
                    system_idx = disk_raw_.size();
                }
                disk_raw_.push_back({r.pid, r.create_time, r.group, static_cast<double>(read_delta) / elapsed_seconds,
                                     static_cast<double>(write_delta) / elapsed_seconds,
                                     held ? disk_held_[h].last_seen : 0.0, held});
            }
        }
        if (compute_disk) {
            if (system_idx != SIZE_MAX && (hidden_read_delta > 0 || hidden_write_delta > 0)) {
                disk_raw_[system_idx].read_rate += static_cast<double>(hidden_read_delta) / elapsed_seconds;
                disk_raw_[system_idx].write_rate += static_cast<double>(hidden_write_delta) / elapsed_seconds;
            }
            double sum_read = 0.0;
            double sum_write = 0.0;
            for (const DiskRaw& d : disk_raw_) {
                sum_read += d.read_rate;
                sum_write += d.write_rate;
            }
            // 按读 / 写分别与物理磁盘总速率双向对账（D-093）：
            // 逻辑缓冲写入超过落盘速率时按比例缩放；物理落盘存在未归属差额（Lazy Writer 刷盘、
            // 内核/页面文件写入、短命进程退出）时补记到 System（PID 4）
            if (disk_totals.read_bytes_per_sec && std::isfinite(*disk_totals.read_bytes_per_sec)) {
                const double total = std::max(0.0, *disk_totals.read_bytes_per_sec);
                if (sum_read > total && sum_read > 0.0) {
                    const double scale = total / sum_read;
                    for (DiskRaw& d : disk_raw_) {
                        d.read_rate *= scale;
                    }
                } else if (system_idx != SIZE_MAX && total - sum_read >= kDiskResidualFloor) {
                    disk_raw_[system_idx].read_rate += total - sum_read;
                }
            }
            if (disk_totals.write_bytes_per_sec && std::isfinite(*disk_totals.write_bytes_per_sec)) {
                const double total = std::max(0.0, *disk_totals.write_bytes_per_sec);
                if (sum_write > total && sum_write > 0.0) {
                    const double scale = total / sum_write;
                    for (DiskRaw& d : disk_raw_) {
                        d.write_rate *= scale;
                    }
                } else if (system_idx != SIZE_MAX && total - sum_write >= kDiskResidualFloor) {
                    disk_raw_[system_idx].write_rate += total - sum_write;
                }
            }
            for (const DiskRaw& d : disk_raw_) {
                if (d.read_rate > 0.0 || d.write_rate > 0.0) {
                    disk_usage_.push_back({static_cast<uint32_t>(d.pid), d.read_rate, d.write_rate, d.group});
                    next_disk_held_.push_back({d.pid, d.create_time, disk_clock_});
                } else if (d.held) {
                    disk_usage_.push_back({static_cast<uint32_t>(d.pid), 0.0, 0.0, d.group});
                    next_disk_held_.push_back({d.pid, d.create_time, d.last_seen});
                }
            }
            disk_held_.swap(next_disk_held_);
        }
    }
    next_.clear();
    for (const ProcessRecord& r : records) {
        next_.push_back({r.pid, r.create_time, r.cpu_time, r.disk_read_bytes, r.disk_write_bytes, r.disk_valid});
    }
    prev_.swap(next_);
    const bool have_cpu = primed_;
    primed_ = true;
    cpu_total_ = cpu_total;
    capacity_ = capacity_100ns;

    // 2. 按分组排序后合并
    order_.clear();
    for (uint32_t i = 0; i < records.size(); ++i) {
        if (records[i].pid != 0 && records[i].group != kHiddenGroup) {
            order_.push_back(i);
        }
    }
    std::sort(order_.begin(), order_.end(), [&](uint32_t a, uint32_t b) {
        return records[a].group != records[b].group ? records[a].group < records[b].group
                                                    : records[a].pid < records[b].pid;
    });
    groups_.clear();
    for (uint32_t i : order_) {
        const ProcessRecord& r = records[i];
        if (groups_.empty() || groups_.back().id != r.group) {
            groups_.push_back({r.group, 0, 0, 0});
        }
        Group& g = groups_.back();
        g.cpu_delta += deltas_[i];
        g.bytes += r.private_bytes;
        ++g.count;
    }

    // 3. 各取前 top_n，再给每行挑出数值最大的几个进程
    const auto n = static_cast<ptrdiff_t>(std::min<size_t>(static_cast<size_t>(top_n), groups_.size()));
    std::partial_sort(groups_.begin(), groups_.begin() + n, groups_.end(), [](const Group& a, const Group& b) {
        return a.bytes != b.bytes ? a.bytes > b.bytes : a.id < b.id;
    });
    out.top_memory_count = static_cast<int>(n);
    for (ptrdiff_t i = 0; i < n; ++i) {
        const Group& g = groups_[static_cast<size_t>(i)];
        ProcessEntry& e = out.top_memory[static_cast<size_t>(i)];
        e.app_id = g.id;
        e.value = static_cast<double>(g.bytes);
        e.count = g.count;
    }
    FillList(records, false, static_cast<int>(n), out.top_memory);

    out.top_cpu_valid = have_cpu;
    out.top_cpu_count = 0;
    if (have_cpu) {
        std::partial_sort(groups_.begin(), groups_.begin() + n, groups_.end(), [](const Group& a, const Group& b) {
            return a.cpu_delta != b.cpu_delta ? a.cpu_delta > b.cpu_delta : a.bytes > b.bytes;
        });
        out.top_cpu_count = static_cast<int>(n);
        for (ptrdiff_t i = 0; i < n; ++i) {
            const Group& g = groups_[static_cast<size_t>(i)];
            ProcessEntry& e = out.top_cpu[static_cast<size_t>(i)];
            e.app_id = g.id;
            e.value = ToPercent(g.cpu_delta);
            e.count = g.count;
        }
        FillList(records, true, static_cast<int>(n), out.top_cpu);
    }

    out.top_disk_valid = compute_disk && any_disk_valid;
    out.top_disk_count = out.top_disk_valid ? disk_groups_.Build(disk_usage_, top_n, out.top_disk) : 0;
    out.top_valid = true;
}

void ProcessStats::FillList(std::span<const ProcessRecord> records, bool cpu, int n,
                            std::array<ProcessEntry, kMaxTopProcesses>& list) {
    for (int k = 0; k < n; ++k) {
        list[static_cast<size_t>(k)].child_count = 0;
    }
    for (size_t i = 0; i < records.size(); ++i) {
        const ProcessRecord& r = records[i];
        if (r.pid == 0 || r.group == kHiddenGroup) {
            continue;
        }
        for (int k = 0; k < n; ++k) {
            ProcessEntry& e = list[static_cast<size_t>(k)];
            if (e.app_id != r.group) {
                continue;
            }
            const double value = cpu ? ToPercent(deltas_[i]) : static_cast<double>(r.private_bytes);
            InsertChild(e, {static_cast<uint32_t>(r.pid), value},
                        [](const ProcessChild& a, const ProcessChild& b) { return a.value >= b.value; });
            break;
        }
    }
}

void GpuProcessGroups::Reserve(size_t processes) {
    order_.reserve(processes);
    groups_.reserve(processes);
}

void GpuProcessGroups::Reset() {
    std::vector<uint32_t>().swap(order_);
    std::vector<Group>().swap(groups_);
}

int GpuProcessGroups::Build(std::span<const GpuProcessUsage> usage, int top_n,
                            std::array<ProcessEntry, kMaxTopProcesses>& out) {
    top_n = std::clamp(top_n, 0, kMaxTopProcesses);
    // 没有可显示用量的进程（利用率 0，显存 0 或读不到）不进列表
    auto shown = [](const GpuProcessUsage& u) {
        return u.app != kHiddenGroup && (u.percent > 0 || (u.dedicated_bytes != kUnknownBytes && u.dedicated_bytes > 0));
    };
    order_.clear();
    for (uint32_t i = 0; i < usage.size(); ++i) {
        if (shown(usage[i])) {
            order_.push_back(i);
        }
    }
    std::sort(order_.begin(), order_.end(), [&](uint32_t a, uint32_t b) {
        return usage[a].app != usage[b].app ? usage[a].app < usage[b].app : usage[a].pid < usage[b].pid;
    });
    groups_.clear();
    for (uint32_t i : order_) {
        const GpuProcessUsage& u = usage[i];
        if (groups_.empty() || groups_.back().app != u.app) {
            groups_.push_back({u.app, 0, 0, 0, false});
        }
        Group& g = groups_.back();
        g.percent += u.percent;
        if (u.dedicated_bytes != kUnknownBytes) {
            g.bytes += u.dedicated_bytes;
            g.bytes_known = true;
        }
        ++g.count;
    }
    const auto n = static_cast<ptrdiff_t>(std::min<size_t>(static_cast<size_t>(top_n), groups_.size()));
    std::partial_sort(groups_.begin(), groups_.begin() + n, groups_.end(), [](const Group& a, const Group& b) {
        if (a.percent != b.percent) {
            return a.percent > b.percent;
        }
        return a.bytes != b.bytes ? a.bytes > b.bytes : a.app < b.app;
    });
    for (ptrdiff_t k = 0; k < n; ++k) {
        const Group& g = groups_[static_cast<size_t>(k)];
        ProcessEntry& e = out[static_cast<size_t>(k)];
        e.app_id = g.app;
        e.value = std::min(100.0, g.percent);
        e.value2 = g.bytes_known ? static_cast<double>(g.bytes) : -1.0;
        e.count = g.count;
        e.child_count = 0;
    }
    // 每行挑出最忙的几个进程（展开用），利用率相同时按显存
    auto before = [](const ProcessChild& a, const ProcessChild& b) {
        return a.value != b.value ? a.value > b.value : a.value2 >= b.value2;
    };
    for (const GpuProcessUsage& u : usage) {
        if (!shown(u)) {
            continue;
        }
        for (ptrdiff_t k = 0; k < n; ++k) {
            ProcessEntry& e = out[static_cast<size_t>(k)];
            if (e.app_id != u.app) {
                continue;
            }
            const double bytes = u.dedicated_bytes == kUnknownBytes ? -1.0 : static_cast<double>(u.dedicated_bytes);
            InsertChild(e, {u.pid, u.percent, bytes}, before);
            break;
        }
    }
    return static_cast<int>(n);
}

void IoWindow::Reserve(size_t processes) {
    held_.reserve(processes);
    scratch_.reserve(processes);
}

void IoWindow::Reset() {
    // 用交换释放容量，clear 不会还内存
    std::vector<Held>().swap(held_);
    std::vector<Held>().swap(scratch_);
    clock_ = 0;
}

void IoWindow::Update(std::span<const etw::IoSample> current, double seconds, std::vector<IoProcessUsage>& net) {
    net.clear();
    if (seconds <= 0) {
        return;
    }
    clock_ += seconds;
    scratch_.clear();
    size_t j = 0;
    // 这一轮没有新数据的老进程：没过期就留一行，速率 0
    auto keep_old = [&](const Held& h) {
        if (clock_ - h.last_seen <= kHoldSeconds) {
            net.push_back({h.pid, 0, 0});
            scratch_.push_back(h);
        }
    };
    // held_ 和 current 都按 pid 排好，归并一遍，输出也按 pid 排好
    for (const etw::IoSample& sample : current) {
        const uint64_t a = sample.bytes.net_receive;
        const uint64_t b = sample.bytes.net_send;
        if (a + b == 0) {
            continue;
        }
        while (j < held_.size() && held_[j].pid < sample.pid) {
            keep_old(held_[j++]);
        }
        if (j < held_.size() && held_[j].pid == sample.pid) {
            ++j;
        }
        net.push_back({sample.pid, static_cast<double>(a) / seconds, static_cast<double>(b) / seconds});
        scratch_.push_back({sample.pid, clock_});
    }
    while (j < held_.size()) {
        keep_old(held_[j++]);
    }
    held_.swap(scratch_);
}

void IoProcessGroups::Reserve(size_t processes) {
    order_.reserve(processes);
    groups_.reserve(processes);
}

void IoProcessGroups::Reset() {
    std::vector<uint32_t>().swap(order_);
    std::vector<Group>().swap(groups_);
}

int IoProcessGroups::Build(std::span<const IoProcessUsage> usage, int top_n,
                           std::array<ProcessEntry, kMaxTopProcesses>& out) {
    top_n = std::clamp(top_n, 0, kMaxTopProcesses);
    order_.clear();
    for (uint32_t i = 0; i < usage.size(); ++i) {
        if (usage[i].app != kHiddenGroup) {
            order_.push_back(i);
        }
    }
    std::sort(order_.begin(), order_.end(), [&](uint32_t a, uint32_t b) {
        return usage[a].app != usage[b].app ? usage[a].app < usage[b].app : usage[a].pid < usage[b].pid;
    });
    groups_.clear();
    for (uint32_t i : order_) {
        const IoProcessUsage& u = usage[i];
        if (groups_.empty() || groups_.back().app != u.app) {
            groups_.push_back({u.app, 0, 0, 0});
        }
        Group& g = groups_.back();
        g.first += u.first;
        g.second += u.second;
        ++g.count;
    }
    const auto n = static_cast<ptrdiff_t>(std::min<size_t>(static_cast<size_t>(top_n), groups_.size()));
    std::partial_sort(groups_.begin(), groups_.begin() + n, groups_.end(), [](const Group& a, const Group& b) {
        const double ta = a.first + a.second;
        const double tb = b.first + b.second;
        return ta != tb ? ta > tb : a.app < b.app;
    });
    for (ptrdiff_t k = 0; k < n; ++k) {
        const Group& g = groups_[static_cast<size_t>(k)];
        ProcessEntry& e = out[static_cast<size_t>(k)];
        e.app_id = g.app;
        e.value = g.first;
        e.value2 = g.second;
        e.count = g.count;
        e.child_count = 0;
    }
    auto before = [](const ProcessChild& a, const ProcessChild& b) { return a.value + a.value2 >= b.value + b.value2; };
    for (const IoProcessUsage& u : usage) {
        if (u.app == kHiddenGroup) {
            continue;
        }
        for (ptrdiff_t k = 0; k < n; ++k) {
            ProcessEntry& e = out[static_cast<size_t>(k)];
            if (e.app_id == u.app) {
                InsertChild(e, {u.pid, u.first, u.second}, before);
                break;
            }
        }
    }
    return static_cast<int>(n);
}

}  // namespace pitot::sampler
