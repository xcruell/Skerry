#include "SystemMonitor.h"

#include <algorithm>
#include <chrono>
#include <format>
#include <map>
#include <span>

#include <winsock2.h>
#include <Windows.h>
#include <winternl.h>
#include <ws2ipdef.h>
#include <iphlpapi.h>
#include <dxgi.h>
#include <d3dkmthk.h>
#include <pdh.h>
#include <PdhMsg.h>
#include <wil/com.h>
#include <wil/resource.h>
#include <wil/result.h>

namespace skerry
{

namespace
{

using Clock = std::chrono::steady_clock;

struct ProcessorTimes
{
    uint64_t idle{};
    uint64_t all{};
};

ProcessorTimes ReadProcessorTimes()
{
    FILETIME idle{};
    FILETIME kernel{};
    FILETIME user{};
    THROW_IF_WIN32_BOOL_FALSE(GetSystemTimes(&idle, &kernel, &user));
    const auto toNumber = [](const FILETIME& time) {
        return static_cast<uint64_t>(time.dwHighDateTime) << 32 | time.dwLowDateTime;
    };
    // The time in the kernel contains the idle time.
    return {toNumber(idle), toNumber(kernel) + toNumber(user)};
}

struct NetworkBytes
{
    uint64_t received{};
    uint64_t sent{};
};

NetworkBytes ReadNetworkBytes()
{
    MIB_IF_TABLE2* table = nullptr;
    THROW_IF_WIN32_ERROR(GetIfTable2(&table));
    const auto free = wil::scope_exit([&] { FreeMibTable(table); });
    NetworkBytes bytes;
    for (const MIB_IF_ROW2& row : std::span{table->Table, table->NumEntries})
    {
        // Everything that a VPN or a virtual machine transfers appears at the real card as well.
        if (row.InterfaceAndOperStatusFlags.HardwareInterface && row.OperStatus == IfOperStatusUp)
        {
            bytes.received += row.InOctets;
            bytes.sent += row.OutOctets;
        }
    }
    return bytes;
}

struct Adapter
{
    LUID id{};
    std::wstring name;
    uint64_t memory{};
};

std::vector<Adapter> ListAdapters(IDXGIFactory1& factory)
{
    std::vector<Adapter> adapters;
    wil::com_ptr<IDXGIAdapter1> adapter;
    for (UINT index = 0; factory.EnumAdapters1(index, adapter.put()) == S_OK; ++index)
    {
        DXGI_ADAPTER_DESC1 description{};
        THROW_IF_FAILED(adapter->GetDesc1(&description));
        if (WI_IsFlagClear(description.Flags, DXGI_ADAPTER_FLAG_SOFTWARE))
        {
            adapters.push_back(
                {description.AdapterLuid, description.Description, description.DedicatedVideoMemory});
        }
    }
    // Those inside of the processor have hardly any memory of their own.
    std::ranges::stable_sort(adapters, std::ranges::greater{}, &Adapter::memory);
    return adapters;
}

wil::com_ptr<IDXGIFactory1> CreateFactory()
{
    wil::com_ptr<IDXGIFactory1> factory;
    THROW_IF_FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&factory)));
    return factory;
}

// Empty if the driver does not tell it.
std::optional<double> ReadTemperature(const LUID& adapter)
{
    D3DKMT_OPENADAPTERFROMLUID open{.AdapterLuid = adapter};
    if (!NT_SUCCESS(D3DKMTOpenAdapterFromLuid(&open)))
    {
        return std::nullopt;
    }
    const auto close = wil::scope_exit([&] {
        const D3DKMT_CLOSEADAPTER handle{open.hAdapter};
        LOG_IF_NTSTATUS_FAILED(D3DKMTCloseAdapter(&handle));
    });
    D3DKMT_ADAPTER_PERFDATA data{};
    D3DKMT_QUERYADAPTERINFO query{.hAdapter = open.hAdapter,
                                  .Type = KMTQAITYPE_ADAPTERPERFDATA,
                                  .pPrivateDriverData = &data,
                                  .PrivateDriverDataSize = sizeof(data)};
    constexpr double PartsPerDegree = 10;
    return NT_SUCCESS(D3DKMTQueryAdapterInfo(&query)) && data.Temperature != 0
               ? std::optional{data.Temperature / PartsPerDegree}
               : std::nullopt;
}

// The part of the names of performance counters that stands for a graphics card.
std::wstring CounterNameOf(const LUID& adapter)
{
    return std::format(L"luid_0x{:08X}_0x{:08X}", static_cast<uint32_t>(adapter.HighPart), adapter.LowPart);
}

// A performance counter of Windows with one value for each of many things.
class CounterGroup
{
public:
    CounterGroup(PDH_HQUERY query, const wchar_t* path)
    {
        // Missing if Windows or the driver does not support it.
        if (PdhAddEnglishCounterW(query, path, 0, &m_counter) != ERROR_SUCCESS)
        {
            m_counter = nullptr;
        }
    }

    // By name. Empty if there are no values, such as before the second reading.
    [[nodiscard]] std::vector<std::pair<std::wstring, double>> Values() const
    {
        std::vector<std::pair<std::wstring, double>> values;
        DWORD size = 0;
        DWORD count = 0;
        if (!m_counter ||
            PdhGetFormattedCounterArrayW(m_counter, PDH_FMT_DOUBLE | PDH_FMT_NOCAP100, &size, &count,
                                         nullptr) != static_cast<PDH_STATUS>(PDH_MORE_DATA))
        {
            return values;
        }
        // The names lie behind the items.
        std::vector<PDH_FMT_COUNTERVALUE_ITEM_W> items(size / sizeof(PDH_FMT_COUNTERVALUE_ITEM_W) + 1);
        size = static_cast<DWORD>(items.size() * sizeof(PDH_FMT_COUNTERVALUE_ITEM_W));
        if (PdhGetFormattedCounterArrayW(m_counter, PDH_FMT_DOUBLE | PDH_FMT_NOCAP100, &size, &count,
                                         items.data()) != ERROR_SUCCESS)
        {
            return values;
        }
        for (const auto& item : std::span{items}.first(count))
        {
            if (item.FmtValue.CStatus == PDH_CSTATUS_VALID_DATA ||
                item.FmtValue.CStatus == PDH_CSTATUS_NEW_DATA)
            {
                values.emplace_back(item.szName, item.FmtValue.doubleValue);
            }
        }
        return values;
    }

private:
    PDH_HCOUNTER m_counter{};
};

using unique_query = wil::unique_any<PDH_HQUERY, decltype(&PdhCloseQuery), PdhCloseQuery>;

unique_query OpenQuery()
{
    unique_query query;
    const PDH_STATUS status = PdhOpenQueryW(nullptr, 0, &query);
    THROW_HR_IF(HRESULT_FROM_WIN32(static_cast<DWORD>(status)), status != ERROR_SUCCESS);
    return query;
}

} // namespace

struct SystemMonitor::Sources
{
    wil::com_ptr<IDXGIFactory1> factory{CreateFactory()};
    std::vector<Adapter> adapters{ListAdapters(*factory)};
    unique_query query{OpenQuery()};
    CounterGroup usage{query.get(), L"\\GPU Engine(*)\\Utilization Percentage"};
    CounterGroup memory{query.get(), L"\\GPU Adapter Memory(*)\\Dedicated Usage"};
    std::optional<ProcessorTimes> processor;
    std::optional<std::pair<Clock::time_point, NetworkBytes>> network;

    void ReadProcessor(SystemReading& reading);
    void ReadNetwork(SystemReading& reading);
    void ReadGraphics(SystemReading& reading);
};

void SystemMonitor::Sources::ReadProcessor(SystemReading& reading)
{
    const ProcessorTimes now = ReadProcessorTimes();
    if (processor && now.all > processor->all)
    {
        const auto idle = static_cast<double>(now.idle - processor->idle);
        reading.processor = std::clamp(1 - idle / static_cast<double>(now.all - processor->all), 0.0, 1.0);
    }
    processor = now;
}

void SystemMonitor::Sources::ReadNetwork(SystemReading& reading)
{
    const std::pair now{Clock::now(), ReadNetworkBytes()};
    if (network)
    {
        const double seconds = std::chrono::duration<double>(now.first - network->first).count();
        // The numbers become smaller when a card is removed.
        const auto rate = [&](uint64_t before, uint64_t after) {
            return after >= before && seconds > 0
                       ? std::optional{static_cast<double>(after - before) / seconds}
                       : std::nullopt;
        };
        reading.received = rate(network->second.received, now.second.received);
        reading.sent = rate(network->second.sent, now.second.sent);
    }
    network = now;
}

void SystemMonitor::Sources::ReadGraphics(SystemReading& reading)
{
    if (!factory->IsCurrent())
    {
        // A graphics card was added or removed.
        factory = CreateFactory();
        adapters = ListAdapters(*factory);
    }
    // Fails while no graphics card has a counter.
    static_cast<void>(PdhCollectQueryData(query.get()));
    const auto usages = usage.Values();
    const auto memories = memory.Values();
    for (const Adapter& adapter : adapters)
    {
        const std::wstring id = CounterNameOf(adapter.id);
        SystemReading::Graphics& graphics = reading.graphics.emplace_back(adapter.name);
        graphics.memory = adapter.memory;
        graphics.temperature = ReadTemperature(adapter.id);
        // Every process has a value for every part of the card. The busiest part counts, as in the Task
        // Manager.
        std::map<std::wstring, double, std::less<>> parts;
        for (const auto& [name, percent] : usages)
        {
            if (const size_t start = name.find(id); start != std::wstring::npos)
            {
                parts[name.substr(start)] += percent;
            }
        }
        for (const auto& [name, percent] : parts)
        {
            graphics.usage = std::max(graphics.usage.value_or(0), std::clamp(percent / 100, 0.0, 1.0));
        }
        for (const auto& [name, bytes] : memories)
        {
            if (name.find(id) != std::wstring::npos)
            {
                graphics.usedMemory = graphics.usedMemory.value_or(0) + static_cast<uint64_t>(bytes);
            }
        }
    }
}

SystemMonitor::SystemMonitor() : m_sources{std::make_unique<Sources>()} {}

SystemMonitor::~SystemMonitor() = default;

SystemReading SystemMonitor::Read()
{
    SystemReading reading;
    MEMORYSTATUSEX memory{.dwLength = sizeof(memory)};
    THROW_IF_WIN32_BOOL_FALSE(GlobalMemoryStatusEx(&memory));
    reading.memory = memory.ullTotalPhys;
    reading.usedMemory = memory.ullTotalPhys - memory.ullAvailPhys;
    m_sources->ReadProcessor(reading);
    m_sources->ReadNetwork(reading);
    m_sources->ReadGraphics(reading);
    return reading;
}

std::vector<std::wstring> ListGraphicsCards()
{
    std::vector<std::wstring> names;
    std::ranges::transform(ListAdapters(*CreateFactory()), std::back_inserter(names), &Adapter::name);
    return names;
}

} // namespace skerry
