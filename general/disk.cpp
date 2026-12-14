#include "disk.hpp"
#include "general_functions.hpp"
#include <windows.h>
#include <winioctl.h>
#include <pdh.h>
#include <sysinfoapi.h>
#include <comdef.h>
#include <wbemidl.h>
#include <oleauto.h>
#include <string>
#include <string_view>
#include <chrono>
#include <thread>
#include <cmath>
#include <list>
#include <future>
#include <cwchar>

using namespace std::chrono;

unsigned long long Disk::fileTimeToULL(const FILETIME &ft){
    return (static_cast<unsigned long long>(ft.dwHighDateTime) << 32) | ft.dwLowDateTime;
}

ProcessDiskSample Disk::processDiskSampleReformed(DWORD pid){
    ProcessDiskSample sample;
    HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, false, pid);

    if(h == NULL){
        std::string errorMsg = GeneralFunctions::formattedError("Opening Process " + std::to_string(pid));
        throw std::runtime_error(errorMsg);
    }

    IO_COUNTERS counters;
    ZeroMemory(&counters, sizeof(counters));

    if(!(GetProcessIoCounters(h, &counters))){
        CloseHandle(h);
        std::string errorMsg = GeneralFunctions::formattedError("Getting IO Counters For Process " + std::to_string(pid));
        throw std::runtime_error(errorMsg);
    }

    FILETIME creation, exit, kernel, user;

    if(!(GetProcessTimes(h, &creation, &exit, &kernel, &user))){
        CloseHandle(h);
        std::string errorMsg = GeneralFunctions::formattedError("Getting Process Times For Process " + std::to_string(pid));
        throw std::runtime_error(errorMsg);
    }


    auto bytesRead1 = counters.ReadTransferCount;
    auto bytesWritten1 = counters.WriteTransferCount;

    sample.totalActivity = bytesRead1 + bytesWritten1;
    sample.creationTime = fileTimeToULL(creation);
    sample.sampledAtMs = GetTickCount64();
    CloseHandle(h);
    return sample;
}

bool Disk::sampleProcessUsage(DWORD pid, double &usage){
    const ProcessDiskSample current = processDiskSampleReformed(pid);

    auto it = previousSamples.find(pid);

    if(it == previousSamples.end() || it->second.creationTime != current.creationTime){
        previousSamples[pid] = current;
        return false;
    }

    const ProcessDiskSample previous = it->second;
    it->second = current;

    const auto elapsedMs = current.sampledAtMs - previous.sampledAtMs;
    if(elapsedMs == 0 || current.totalActivity < previous.totalActivity){
        return false;
    }

    const double elapsedSeconds = elapsedMs / 1000.0;
    const double bytesPerSecond =
        (current.totalActivity - previous.totalActivity) / elapsedSeconds;

    usage = bytesPerSecond / (1024.0 * 1024.0); // MiB/s
    return true;
}

DiskReadWriteSample Disk::readWriteSnap(){
    DiskReadWriteSample sample;
    std::wstring nameCopy = name;
    nameCopy.erase(2); //Each name is formatted as L"C:\\"
    std::wstring path = L"\\\\.\\" + nameCopy;

    HANDLE h = CreateFileW(path.c_str(), FILE_READ_ATTRIBUTES, 
        FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING,
        0, NULL);
    
    if(h == INVALID_HANDLE_VALUE){
        throw std::runtime_error(GeneralFunctions::formattedError("Create File Handle"));
    }

    DISK_PERFORMANCE p = DISK_PERFORMANCE{};
    DWORD bytesRet = 0;

    if(!(DeviceIoControl(h, IOCTL_DISK_PERFORMANCE, NULL, 0, &p, sizeof(p), &bytesRet, NULL))){
        CloseHandle(h);
        throw std::runtime_error(GeneralFunctions::formattedError("Getting Disk Performance"));
    }

    unsigned long long written = p.BytesWritten.QuadPart;
    long long wTime = p.WriteTime.QuadPart;
    long wCount = p.WriteCount;

    unsigned long long read = p.BytesRead.QuadPart;
    long long rTime = p.ReadTime.QuadPart;
    long rCount = p.ReadCount;

    sample.writeSample->writeUsage = written;
    sample.writeSample->writeTime = wTime;
    sample.writeSample->writeCount = wCount;
    sample.writeSample->sampledAtMs = GetTickCount64();

    sample.readSample->readUsage = read;
    sample.readSample->readTime = rTime;
    sample.readSample->readCount = rCount;
    sample.readSample->sampledAtMs = GetTickCount64();
    return sample;
}

SampleOutcome Disk::sampleReadAndWrite(double &readUsage, double &writeUsage, double &responseTime){
    DiskReadWriteSample current = readWriteSnap();
    if(!pastSample){
        pastSample = std::make_unique<DiskReadWriteSample>(std::move(current));
        return SampleOutcome::NoSuccess;
    }

    DiskReadWriteSample previous = std::move(*pastSample);

    const auto readElapsedMs = current.readSample->sampledAtMs - previous.readSample->sampledAtMs;
    const auto writeElapsedMs = current.writeSample->sampledAtMs - previous.writeSample->sampledAtMs;

    if(readElapsedMs == 0 && writeElapsedMs == 0){
        return SampleOutcome::NoSuccess;
    }

    const auto readDelta = current.readSample->readUsage - previous.readSample->readUsage;
    const auto readTimeDelta = current.readSample->readTime - previous.readSample->readTime;
    const auto readCountDelta = current.readSample->readCount - previous.readSample->readCount;

    const auto writeDelta = current.writeSample->writeUsage - previous.writeSample->writeUsage;
    const auto writeTimeDelta = current.writeSample->writeTime - previous.writeSample->writeTime;
    const auto writeCountDelta = current.writeSample->writeCount - previous.writeSample->writeCount;

    const auto totalOps = writeCountDelta + readCountDelta;
    const long long totalTimeDelta = readTimeDelta + writeTimeDelta;
    if(readElapsedMs == 0){
        writeUsage = static_cast<double>(writeDelta) / (static_cast<double>(writeElapsedMs) / 1000.0);
        writeUsage = std::round(writeUsage * 100.0) / 100.0;

        if(totalOps > 0 && totalTimeDelta != 0){
            responseTime = static_cast<double>(totalTimeDelta) / (totalOps * 10000.0);
        }
        return SampleOutcome::WriteOnlySuccess;
    }
    else if(writeElapsedMs == 0){
        readUsage = static_cast<double>(readDelta) / (static_cast<double>(readElapsedMs) / 1000.0);
        readUsage = std::round(readUsage * 100.0) / 100.0;

        if(totalOps > 0 && totalTimeDelta != 0){
            responseTime = static_cast<double>(totalTimeDelta) / (totalOps * 10000.0);
        }
        return SampleOutcome::ReadOnlySuccess;
    }

    writeUsage = static_cast<double>(writeDelta) / (static_cast<double>(writeElapsedMs) / 1000.0);
    writeUsage = std::round(writeUsage * 100.0) / 100.0;
    readUsage = static_cast<double>(readDelta) / (static_cast<double>(readElapsedMs) / 1000.0);
    readUsage = std::round(readUsage * 100.0) / 100.0;

    if(totalOps > 0 && totalTimeDelta != 0){
            responseTime = static_cast<double>(totalTimeDelta) / (totalOps * 10000.0);
    }
    *pastSample = std::move(current);
    return SampleOutcome::BothSuccess;
}

Disk::Disk(Disk &&other) noexcept{
    processes = std::move(other.processes);
    name = std::move(other.name);
    diskNumber = std::move(other.diskNumber);
    diskCapacity = std::move(other.diskCapacity);
    Type = std::move(other.Type);
    manufacturerName = std::move(other.manufacturerName);
    
    names = std::move(other.names);
    previousSamples = std::move(other.previousSamples);
    pastSample = std::move(other.pastSample);
}

Disk &Disk::operator=(Disk &&other) noexcept{
    if(this != &other){
        processes = std::move(other.processes);
        name = std::move(other.name);
        diskNumber = std::move(other.diskNumber);
        diskCapacity = std::move(other.diskCapacity);
        Type = std::move(other.Type);
        manufacturerName = std::move(other.manufacturerName);
        
        names = std::move(other.names);
        previousSamples = std::move(other.previousSamples);
        pastSample = std::move(other.pastSample);
    }
    return *this;
}

std::vector<std::wstring> Disk::diskNames()
{
    std::vector<std::wstring> names;

    DWORD count = GetLogicalDriveStringsW(0, NULL);
    if(count == 0){
        throw std::runtime_error("Getting Logical Drives");
    }

    std::wstring buff(count, L'\0');
    GetLogicalDriveStringsW(count, &buff[0]);

    wchar_t* p = &buff[0];
    while (*p) {
        names.push_back(p);
        p += wcslen(p) + 1;
    }
    return names;
}

int Disk::diskNumberFromName(std::wstring &name){
    int num = 0;
    std::wstring path = L"\\\\.\\" + name.erase(2); 
    
    HANDLE h = CreateFileW(path.c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
        OPEN_EXISTING, 0, NULL);
    
    if(h == INVALID_HANDLE_VALUE){
        throw std::runtime_error(GeneralFunctions::formattedError("Creating File For Disk Number"));
    }

    VOLUME_DISK_EXTENTS vol = VOLUME_DISK_EXTENTS{};
    DWORD bytes = 0;

    if(!(DeviceIoControl(h, IOCTL_VOLUME_GET_VOLUME_DISK_EXTENTS, NULL, 0,
        &vol, sizeof(vol), &bytes, NULL))){
        
        CloseHandle(h);
        throw std::runtime_error(GeneralFunctions::formattedError("Getting Volume Disk For Disk Number"));
    }

    num = vol.Extents[0].DiskNumber;
    CloseHandle(h);
    return num;
}

unsigned int Disk::activeTime(){
    unsigned int active = 0;
    HRESULT hres = CoInitializeEx(0, COINIT_MULTITHREADED);
    if(FAILED(hres)){
        throw std::runtime_error("Failed with HRESULT code " + hres);
    }

    hres = CoInitializeSecurity(
        NULL, -1, NULL, NULL,
        RPC_C_AUTHN_LEVEL_DEFAULT,
        RPC_C_IMP_LEVEL_IMPERSONATE,
        NULL, EOAC_NONE, NULL
    );

    IWbemLocator* pLoc = NULL;
    hres = CoCreateInstance(
        CLSID_WbemLocator, NULL,
        CLSCTX_INPROC_SERVER,
        IID_IWbemLocator, (void**)&pLoc
    );
    if (FAILED(hres) || pLoc == NULL) {
        CoUninitialize();
        throw std::runtime_error("Failed with HRESULT code " + hres);
    }

    // Use SysAllocString instead of _bstr_t for MinGW compatibility
    BSTR bstrNamespace = SysAllocString(L"ROOT\\CIMV2");
    IWbemServices* pSvc = NULL;
    hres = pLoc->ConnectServer(bstrNamespace, NULL, NULL, 0, WBEM_FLAG_CONNECT_USE_MAX_WAIT, 0, 0, &pSvc);
    SysFreeString(bstrNamespace);
    
    if (FAILED(hres) || pSvc == NULL) {
        pLoc->Release();
        CoUninitialize();
        throw std::runtime_error("Failed with HRESULT code " + hres);
    }

    hres = CoSetProxyBlanket(pSvc, RPC_C_AUTHN_DEFAULT, RPC_C_AUTHZ_DEFAULT, 
        NULL, RPC_C_AUTHN_LEVEL_CALL, RPC_C_IMP_LEVEL_IMPERSONATE, NULL, EOAC_NONE);
    
    if(FAILED(hres)){
        pLoc->Release();
        pSvc->Release();
        CoUninitialize();
        throw std::runtime_error("Failed with HRESULT code " + hres);
    }

    BSTR bstrLanguage = SysAllocString(L"WQL");
    BSTR bstrQuery = SysAllocString(L"SELECT Name, PercentIdleTime FROM Win32_PerfFormattedData_PerfDisk_PhysicalDisk");
    IEnumWbemClassObject* pEnumerator = NULL;
    hres = pSvc->ExecQuery(bstrLanguage, bstrQuery, 
        WBEM_FLAG_FORWARD_ONLY | WBEM_FLAG_RETURN_IMMEDIATELY, NULL, &pEnumerator);
    SysFreeString(bstrLanguage);
    SysFreeString(bstrQuery);
    
    IWbemClassObject* pclsObj = NULL;
    ULONG uReturn = 0;

    while (pEnumerator) {
        hres = pEnumerator->Next(WBEM_INFINITE, 1, &pclsObj, &uReturn);
        if (0 == uReturn) {
            break;
        }

        VARIANT name;
        VARIANT time;

        pclsObj->Get(L"Name", 0, &name, 0, 0);
        pclsObj->Get(L"PercentIdleTime", 0, &time, 0, 0);
        
        if(name.bstrVal && std::wstring_view(name.bstrVal) == this->name){
            active = 100 - std::stoi(time.bstrVal);
        }

        VariantClear(&name);
        VariantClear(&time);
        pclsObj->Release();
    }

    pEnumerator->Release();
    pSvc->Release();
    pLoc->Release();
    CoUninitialize();
    return active;
}

void Disk::readAndWriteSpeed(double &readUsage, double &writeUsage, double &responseTime, std::exception_ptr &ptr){
    SampleOutcome outcome = SampleOutcome::NoSuccess;
    try{
        SampleOutcome res = sampleReadAndWrite(readUsage, writeUsage, responseTime);
        switch(res){
            case SampleOutcome::NoSuccess:
                res = sampleReadAndWrite(readUsage, writeUsage, responseTime); 
                if(res == SampleOutcome::ReadOnlySuccess || res == SampleOutcome::WriteOnlySuccess || res == SampleOutcome::BothSuccess){
                    outcome = res;
                }
        }
    }
    catch(const std::exception& e){
        ptr = std::current_exception();
    }
    catch(...){
        ptr = std::current_exception();
    }

    if(outcome == SampleOutcome::NoSuccess){ //No I/O
        readUsage = 0;
        writeUsage = 0;
        responseTime = 0;
    }
}

unsigned int Disk::capacity(){
    //std::unordered_map<std::wstring, unsigned int> capacity;
    
    unsigned int capacity = 0;
    ULARGE_INTEGER total;

    if(!(GetDiskFreeSpaceExW(name.c_str(), NULL, &total, NULL))){
        throw std::runtime_error(GeneralFunctions::formattedError("Getting Free Disk Space"));
    }

    unsigned int GiB = total.QuadPart / (1024 * 1024 * 1024);
    //capacity.insert({it->erase(2), GiB});
    capacity = GiB;

    return capacity;
}

DiskTypes Disk::type(){
    //std::unordered_map<std::wstring, int> type;
    int type = -1;
    const std::string driveName = GeneralFunctions::wStringToString(name);
    unsigned int a = GetDriveTypeA(driveName.c_str());
    //type.insert({it->erase(2), a});
    type = a;

    switch(type){
        case 0:
            return DiskTypes::Unknown;
        case 1:
            return DiskTypes::NoRootDir;
        case 2:
            return DiskTypes::Removable;
        case 3:
            return DiskTypes::Fixed;
        case 4:
            return DiskTypes::Remote;
        case 5:
            return DiskTypes::CD_ROM;
        case 6:
            return DiskTypes::RAMDisk;
        default:
            return DiskTypes::Unknown;
    }
}

double Disk::processDiskUsage(DWORD pid){
    double usage = 0;
    double readUsage = 0;
    double writeUsage = 0;
    HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, false, pid);

    if(h == NULL){
        std::string errorMsg = GeneralFunctions::formattedError("Opening Process " + std::to_string(pid));
        throw std::runtime_error(errorMsg);
    }

    IO_COUNTERS counters;
    ZeroMemory(&counters, sizeof(counters));

    if(!(GetProcessIoCounters(h, &counters))){
        CloseHandle(h);
        std::string errorMsg = GeneralFunctions::formattedError("Getting IO Counters For Process " + std::to_string(pid));
        throw std::runtime_error(errorMsg);
    }

    auto bytesRead1 = counters.ReadTransferCount;
    auto bytesWritten1 = counters.WriteTransferCount;
    auto time1 = steady_clock::now();

    std::this_thread::sleep_for(milliseconds(500));

    if(!(GetProcessIoCounters(h, &counters))){
        CloseHandle(h);
        std::string errorMsg = GeneralFunctions::formattedError("Getting IO Counters For Process " + std::to_string(pid));
        throw std::runtime_error(errorMsg);
    }

    auto bytesRead2 = counters.ReadTransferCount;
    auto bytesWritten2 = counters.WriteTransferCount;
    auto time2 = steady_clock::now();
    duration<double> diff = time2 - time1;

    readUsage = (static_cast<double>((bytesRead2 - bytesRead1)) / (diff.count()));
    writeUsage = (static_cast<double>(bytesWritten2 - bytesWritten1) / (diff.count()));

    usage = readUsage + writeUsage;
    usage /= (1024 * 1024);
    usage = std::round(usage * 10) / 10;

    CloseHandle(h);
    return usage;
}

double Disk::allProcessNameDiskUsage(DWORD pid){
    double usage = 0;

    std::wstring singleName = processes.getNameFromPID(pid);
    std::vector<DWORD> allPIDS = processes.getPIDFromName(singleName);
    std::list<std::future<double>> results;

    for(const auto& pid: allPIDS){
        try{
            DWORD id = pid;
            results.push_back(std::async(std::launch::async, [this, id](){
                return processDiskUsage(id);
            }));
        }
        catch(const std::runtime_error& e){
            throw std::runtime_error(e.what());
        }
    }

    for(auto& result: results){
        usage += result.get();
    }

    return usage;
}

void Disk::allProcessNameDiskUsage(std::vector<DWORD> pids, std::variant<double, std::string>& usage, std::exception_ptr& ptr){
    bool hasAny = false;
    double total = 0;
    for(const auto& pid: pids){
        try{
            double pidUsage = 0.0;
            if(sampleProcessUsage(pid, pidUsage)){
                total += pidUsage;
                hasAny = true;
            }
        }
        catch(...){
            ptr = std::current_exception();
        }
    }

    if(hasAny){
        usage = std::round(total * 10.0) / 10.0;
   }
   else{
        usage = "N/A";
   }
}

void Disk::allProcessNameDiskUsage(std::vector<DWORD> pids, std::variant<double, std::string> &usage){
    std::list<std::future<double>> results;

    for(const auto& pid: pids){
        try{
            DWORD id = pid;
            results.push_back(std::async(std::launch::async, [this, id](){
                return processDiskUsage(id);
            }));
        }
        catch(const std::runtime_error& e){
            //ptr = std::current_exception();
            throw std::runtime_error(e.what());
        }
    }

    for(auto& result: results){
        if(auto type = std::get_if<double>(&usage)){
            *type += result.get();
        }
        else{
            usage = 0.0;
            std::get<double>(usage) += result.get();
        }
    }
}

const std::wstring &Disk::getName() const noexcept{
    return name;
}

const int Disk::getDiskCapacity() const noexcept{
    return diskCapacity;
}

const DiskTypes &Disk::getDiskType() const noexcept{
    return Type;
}

const std::wstring &Disk::getManufacturerName() const noexcept{
    return manufacturerName;
}

const int Disk::getDiskNumber() const noexcept{
    return diskNumber;
}
