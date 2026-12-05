// AddressSpaceLog.cpp

#include "engine/debug/AddressSpaceLog.h"

#include "logging/Log.h"

#include <windows.h>
#include <psapi.h>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <format>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace Engine
{
    namespace
    {
        constexpr std::uint64_t TwoGigabytes = 0x80000000ull;
        constexpr std::size_t ListedCount = 8;  // the largest users listed of each kind

        // What a used region is, by VirtualQuery's Type.
        enum Kind
        {
            Image,
            Mapped,
            Private,
            KindCount
        };

        double Megabytes(std::uint64_t bytes)
        {
            return static_cast<double>(bytes) / (1024.0 * 1024.0);
        }

        std::string FileName(const wchar_t* path, DWORD length)
        {
            return std::filesystem::path(std::wstring(path, length)).filename().string();
        }

        std::string ModuleName(void* base)
        {
            wchar_t path[MAX_PATH]{};
            const DWORD length = GetModuleFileNameW(static_cast<HMODULE>(base), path, MAX_PATH);
            return length != 0 ? FileName(path, length) : std::format("{:#010x}", reinterpret_cast<std::uintptr_t>(base));
        }

        // A mapped view's file; a section of the paging file (shared memory, a graphics driver's) has none.
        std::string MappedName(void* base)
        {
            wchar_t path[MAX_PATH]{};
            const DWORD length = GetMappedFileNameW(GetCurrentProcess(), base, path, MAX_PATH);
            return length != 0 ? FileName(path, length) : std::string("(no file)");
        }

        // The largest sums, "name size" in MB, the largest first.
        std::string Largest(const std::map<std::string, std::uint64_t>& sums)
        {
            std::vector<std::pair<std::string, std::uint64_t>> sorted(sums.begin(), sums.end());
            std::ranges::sort(sorted, [](const auto& a, const auto& b) { return a.second > b.second; });
            std::string text;
            for (std::size_t index = 0; index < sorted.size() && index < ListedCount; ++index)
            {
                text += std::format("{}{} {:.0f}", index == 0 ? "" : ", ", sorted[index].first, Megabytes(sorted[index].second));
            }
            return text;
        }

        // The modules whose writable data holds each heap's handle: a module that made a heap keeps its handle in a
        // global (an old C runtime linked into a module makes its own heap for malloc and new), so they name who
        // allocates there. A system DLL may hold a handle too.
        std::map<HANDLE, std::string> FindHeapOwners(const std::vector<HANDLE>& heaps)
        {
            std::map<HANDLE, std::string> owners;
            constexpr DWORD Writable = PAGE_READWRITE | PAGE_WRITECOPY | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY;
            std::uint64_t address = 0;
            MEMORY_BASIC_INFORMATION region{};
            while (address < 0x100000000ull &&
                   VirtualQuery(reinterpret_cast<void*>(static_cast<std::uintptr_t>(address)), &region, sizeof(region)) != 0)
            {
                const auto base = static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(region.BaseAddress));
                if (region.State == MEM_COMMIT && region.Type == MEM_IMAGE && (region.Protect & Writable) != 0 &&
                    (region.Protect & (PAGE_GUARD | PAGE_NOACCESS)) == 0)
                {
                    const auto* const words = static_cast<const HANDLE*>(region.BaseAddress);
                    const std::size_t count = region.RegionSize / sizeof(HANDLE);
                    for (std::size_t index = 0; index < count; ++index)
                    {
                        // the process heap's handle is in most modules' data: it is named "process"
                        if (words[index] == GetProcessHeap() || std::ranges::find(heaps, words[index]) == heaps.end())
                        {
                            continue;
                        }
                        std::string& owner = owners[words[index]];
                        const std::string module = ModuleName(region.AllocationBase);
                        if (owner.find(module) == std::string::npos)
                        {
                            owner += (owner.empty() ? "" : "+") + module;
                        }
                    }
                }
                address = base + region.RegionSize;
            }
            return owners;
        }

        // The process's heaps (the game's memory pool and the C runtime's use the process heap; Direct3D, drivers and
        // other modules may make their own), the largest by reserved space: "handle (the modules holding it) allocated /
        // committed / reserved".
        std::string DescribeHeaps(std::uint64_t& reservedTotal)
        {
            std::vector<HANDLE> heaps(GetProcessHeaps(0, nullptr) + 16);
            heaps.resize(std::min<std::size_t>(GetProcessHeaps(static_cast<DWORD>(heaps.size()), heaps.data()), heaps.size()));
            const std::map<HANDLE, std::string> owners = FindHeapOwners(heaps);
            struct Heap
            {
                std::string name;
                HEAP_SUMMARY summary;
            };
            std::vector<Heap> summaries;
            for (const HANDLE heap : heaps)
            {
                HEAP_SUMMARY summary{};
                summary.cb = sizeof(summary);
                if (HeapSummary(heap, 0, &summary))
                {
                    const auto owner = owners.find(heap);
                    summaries.push_back({(heap == GetProcessHeap() ? std::string("process")
                                                                   : std::format("{:#010x}", reinterpret_cast<std::uintptr_t>(heap))) +
                                             (owner != owners.end() ? " (" + owner->second + ")" : std::string()),
                                         summary});
                    reservedTotal += summary.cbReserved;
                }
            }
            std::ranges::sort(summaries, [](const Heap& a, const Heap& b) { return a.summary.cbReserved > b.summary.cbReserved; });
            std::string text = std::format("{} heaps", heaps.size());
            for (std::size_t index = 0; index < summaries.size() && index < ListedCount; ++index)
            {
                const HEAP_SUMMARY& summary = summaries[index].summary;
                text += std::format(", {} {:.0f} / {:.0f} / {:.0f}", summaries[index].name, Megabytes(summary.cbAllocated),
                                    Megabytes(summary.cbCommitted), Megabytes(summary.cbReserved));
            }
            return text;
        }
    }

    void AddressSpaceLog::Write(std::string_view when)
    {
        SYSTEM_INFO system{};
        GetSystemInfo(&system);
        const auto end = static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(system.lpMaximumApplicationAddress));

        std::uint64_t used[KindCount]{};
        std::uint64_t usedAbove[KindCount]{};
        std::uint64_t reservedOnly = 0;
        std::uint64_t freeTotal = 0;
        std::uint64_t freeBelow = 0;
        std::uint64_t largestFree = 0;
        std::map<void*, std::uint64_t> allocations[KindCount];  // by allocation base
        std::uint64_t address = 0;
        while (address < end)
        {
            MEMORY_BASIC_INFORMATION region{};
            if (VirtualQuery(reinterpret_cast<void*>(static_cast<std::uintptr_t>(address)), &region, sizeof(region)) == 0)
            {
                break;
            }
            const auto base = static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(region.BaseAddress));
            const std::uint64_t size = region.RegionSize;
            if (region.State == MEM_FREE)
            {
                freeTotal += size;
                freeBelow += base < TwoGigabytes ? std::min(size, TwoGigabytes - base) : 0;
                largestFree = std::max(largestFree, size);
            }
            else
            {
                const Kind kind = region.Type == MEM_IMAGE ? Image : region.Type == MEM_MAPPED ? Mapped : Private;
                used[kind] += size;
                usedAbove[kind] += base + size > TwoGigabytes ? base + size - std::max(base, TwoGigabytes) : 0;
                reservedOnly += region.State == MEM_RESERVE ? size : 0;
                allocations[kind][region.AllocationBase] += size;
            }
            address = base + size;
        }

        // modules and mapped files by name (a module's sections, a file's views together), private memory by
        // allocation
        std::map<std::string, std::uint64_t> named[KindCount];
        for (const auto& [base, size] : allocations[Image])
        {
            named[Image][ModuleName(base)] += size;
        }
        for (const auto& [base, size] : allocations[Mapped])
        {
            named[Mapped][MappedName(base)] += size;
        }
        // private allocations also by size: many small ones and a few large ones grow differently
        constexpr std::uint64_t Megabyte = 1024 * 1024;
        std::uint64_t small = 0;
        std::uint64_t medium = 0;
        std::uint64_t large = 0;
        std::size_t smallCount = 0;
        std::size_t mediumCount = 0;
        std::size_t largeCount = 0;
        for (const auto& [base, size] : allocations[Private])
        {
            named[Private][std::format("{:#010x}", reinterpret_cast<std::uintptr_t>(base))] = size;
            if (size < Megabyte)
            {
                small += size;
                ++smallCount;
            }
            else if (size < 16 * Megabyte)
            {
                medium += size;
                ++mediumCount;
            }
            else
            {
                large += size;
                ++largeCount;
            }
        }
        std::uint64_t heapsReserved = 0;
        const std::string heaps = DescribeHeaps(heapsReserved);

        Log::Write("address space at {}: used {:.0f} MB (modules {:.0f}, mapped {:.0f}, private {:.0f}; {:.0f} of it "
                   "reserved only), above 2 GB {:.0f} MB (modules {:.0f}, mapped {:.0f}, private {:.0f}); free {:.0f} MB, "
                   "{:.0f} of it below 2 GB, the largest block {:.0f} MB",
                   when, Megabytes(used[Image] + used[Mapped] + used[Private]), Megabytes(used[Image]),
                   Megabytes(used[Mapped]), Megabytes(used[Private]), Megabytes(reservedOnly),
                   Megabytes(usedAbove[Image] + usedAbove[Mapped] + usedAbove[Private]), Megabytes(usedAbove[Image]),
                   Megabytes(usedAbove[Mapped]), Megabytes(usedAbove[Private]), Megabytes(freeTotal), Megabytes(freeBelow),
                   Megabytes(largestFree));
        Log::Write("address space: the largest modules (MB): {}", Largest(named[Image]));
        Log::Write("address space: the largest mapped files (MB): {}", Largest(named[Mapped]));
        Log::Write("address space: the largest private allocations (MB, by address): {}; {} under 1 MB {:.0f} MB, {} of "
                   "1-16 MB {:.0f} MB, {} of 16 MB and more {:.0f} MB",
                   Largest(named[Private]), smallCount, Megabytes(small), mediumCount, Megabytes(medium), largeCount,
                   Megabytes(large));
        Log::Write("address space: heaps (MB allocated / committed / reserved): {}; private outside the heaps {:.0f} MB",
                   heaps, Megabytes(used[Private] > heapsReserved ? used[Private] - heapsReserved : 0));
    }
}
