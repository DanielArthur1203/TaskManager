#include "gpu.hpp"
#include "general_functions.hpp"
#include <windows.h>
#include <winternl.h>
#include <pdh.h>
#include <dxgi.h>
#include <dxgi1_4.h>
#include <wrl/client.h>
#include <d3dkmthk.h>
#include <vector>
#include <string>
#include <chrono>
#include <thread>
#include <format>
#include <cmath>

using namespace std::chrono;
using namespace Microsoft::WRL;

UtilizationSample GPU::utilizationSnap(){
    UtilizationSample sample{};
    
    if(frequency == nullptr){
        frequency = std::make_unique<LARGE_INTEGER>();
        QueryPerformanceFrequency(&*(frequency));
    }
    QueryPerformanceCounter(&sample.time);

    for(UINT id = 0; id < nodeCount; id++){
        D3DKMT_QUERYSTATISTICS stats = {};
        stats.Type = D3DKMT_QUERYSTATISTICS_NODE;
        stats.AdapterLuid = luid;
        stats.QueryNode.NodeId = id;

        if(NT_SUCCESS(D3DKMTQueryStatistics(&stats))){
            sample.runningTime += stats.QueryResult.NodeInformation.GlobalInformation.RunningTime.QuadPart;
        }
        else{
            std::string err = "D3DKMT stats query failed";
            throw std::runtime_error(err);
        }
    }
    return sample;
}

bool GPU::sampleUtilization(double &utilization){
    UtilizationSample current = utilizationSnap();
    if(!pastSample){
        pastSample = std::make_unique<UtilizationSample>(std::move(current));
        return false;
    }

    UtilizationSample previous = *pastSample;
    const double timeElapsed = static_cast<double>(current.time.QuadPart - previous.time.QuadPart) * 10000000.0 / (*frequency).QuadPart;
    if(timeElapsed == 0){
        return false;
    }

    const double gpuDelta = static_cast<double>(current.runningTime - previous.runningTime);
    utilization = (gpuDelta / (timeElapsed)) * 100.0;
    *pastSample = current;
    return true;
}

GPU::GPU(GPU &&other) noexcept{
    id = std::move(other.id);
    luid = std::move(other.luid);
    name = std::move(other.name);
    frequency = std::move(other.frequency);
    nodeCount = std::move(other.nodeCount);
    pastSample = std::move(other.pastSample);
}

GPU &GPU::operator=(GPU &&other) noexcept{
    if(this != &other){
        id = std::move(other.id);
        luid = std::move(other.luid);
        name = std::move(other.name);
        frequency = std::move(other.frequency);
        nodeCount = std::move(other.nodeCount);
        pastSample = std::move(other.pastSample);
    }
    return *this;
}

void GPU::utilization(double &utilization, std::exception_ptr &ptr){
    bool hasAny = false;
    try{
        bool res = sampleUtilization(utilization);
        if(!res){
            if(sampleUtilization(utilization)){
                hasAny = true;
            }
        }
    }
    catch(const std::exception &e){
        ptr = std::current_exception();
    }
    catch(...){
        ptr = std::current_exception();
    }
    if(!hasAny){
        utilization = 0;
    }
}

double GPU::VRAM(){
    //std::unordered_map<uint64_t, double> vram;
    double vram = 0;
    ComPtr<IDXGIFactory4> fac;
    HRESULT res = CreateDXGIFactory1(__uuidof(IDXGIFactory4), (void**)&fac);
    
    if(FAILED(res)){
        throw std::runtime_error("DXGI Factory Creation Failed With DXGI Error " + std::to_string(res));
    }

    ComPtr<IDXGIAdapter3> adapt;
    res = fac->EnumAdapterByLuid(luid, __uuidof(IDXGIAdapter3), (void**)&adapt);

    if(FAILED(res)){
        throw std::runtime_error("Adapter Enumeration Failed With DXGI Error " + std::to_string(res));
    }

    DXGI_QUERY_VIDEO_MEMORY_INFO info = DXGI_QUERY_VIDEO_MEMORY_INFO{};
    res = adapt->QueryVideoMemoryInfo(0, DXGI_MEMORY_SEGMENT_GROUP_LOCAL, &info);

    if(FAILED(res)){
        throw std::runtime_error("Video Mem Query Failed WIth DXGI Error " + std::to_string(res));
    }

    uint64_t bytes = info.Budget;
    double dBytes = static_cast<double>(bytes);
    dBytes /= (1024 * 1024 * 1024);
    dBytes = std::round(dBytes * 10) / 10;
    //vram.insert({ids.at(i), dBytes});
    vram = dBytes;
    return vram;
}

double GPU::sharedVRAM(){
    //std::unordered_map<uint64_t, double> shared;
    double shared = 0;

    ComPtr<IDXGIFactory4> fac;
    HRESULT res = CreateDXGIFactory1(IID_PPV_ARGS(&fac));

    if(FAILED(res)){
        throw std::runtime_error("DXGI Factory Creation Failed With DXGI Error " + std::to_string(res));
    }

    ComPtr<IDXGIAdapter> adapt;
    res = fac->EnumAdapterByLuid(luid, IID_PPV_ARGS(&adapt));

    if(FAILED(res)){
        throw std::runtime_error("Adapter Enumeration Failed With DXGI Error " + std::to_string(res));
    }

    DXGI_ADAPTER_DESC desc;
    res = adapt->GetDesc(&desc);

    if(FAILED(res)){
        throw std::runtime_error("Video Mem Query Failed WIth DXGI Error " + std::to_string(res));
    }

    double bytes = static_cast<double>(desc.SharedSystemMemory);
    bytes /= (1024 * 1024 * 1024);
    bytes = std::round(bytes * 10) / 10;

    //shared.insert({ids.at(i), bytes});
    shared = bytes;
    return shared;
}

double GPU::singleProcessUsage(DWORD pid){
    // double usage = 0;
    // HQUERY query = NULL;

    // PDH_STATUS status = PdhOpenQuery(NULL, 0, &query);
    // if(status != ERROR_SUCCESS){
    //     std::string msg = GeneralFunctions::formattedError("Opening Query For GPU Utilization", status);
    //     throw std::runtime_error(msg);
    // }

    // std::wstring wildcardPath = L"\\GPU Engine(pid_" + std::to_wstring(pid) + L"_luid_0x*_phys_*_engine_*)\\Utilization Percentage";

    // DWORD pathListSize = 0;
    // std::string strPath = wstrToLPCSTR(wildcardPath);
    // PDH_STATUS status = PdhExpandWildCardPath(NULL, strPath.c_str(), nullptr, &pathListSize, 0);
    
    // if (status == PDH_MORE_DATA || pathListSize > 0) {
    //     std::vector<wchar_t> pathList(pathListSize);
    //     status = PdhExpandWildCardPath(NULL, strPath.c_str(), pathList.data(), &pathListSize, 0);

    //     if (status == ERROR_SUCCESS) {
    //         wchar_t* currentPath = pathList.data();
    //         while (*currentPath != L'\0') {
    //             PDH_HCOUNTER counter;
    //             if (PdhAddCounter(query, currentPath, 0, &counter) == ERROR_SUCCESS) {
    //                 counters.push_back(counter);
    //             }
    //             currentPath += wcslen(currentPath) + 1;
    //         }
    //     }
    // }
    // return usage;
    return 0.0;
}

const uint64_t &GPU::getId() const noexcept{
    return id;
}

const LUID &GPU::getLuid() const noexcept{
    return luid;
}

const std::wstring &GPU::getName() const noexcept{
    return name;
}
