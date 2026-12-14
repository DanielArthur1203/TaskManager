#ifndef DISK_HPP
#define DISK_HPP

#include "processes.hpp"
#include <unordered_map>
#include <vector>
#include <variant>
#include <stdexcept>
#include <unordered_map>
#include <memory>

enum class DiskTypes{
    Unknown = 0,
    NoRootDir = 1,
    Removable = 2,
    Fixed = 3, //SSD/HDD
    Remote = 4,
    CD_ROM = 5,
    RAMDisk = 6
};

enum class SampleOutcome{
    ReadOnlySuccess,
    WriteOnlySuccess,
    BothSuccess,
    NoSuccess
};

struct ProcessDiskSample{
    unsigned long long totalActivity;
    unsigned long long creationTime;
    ULONGLONG sampledAtMs; 
};

struct DiskReadWriteSample{
    struct ReadSample{
        unsigned long long readUsage;
        long long readTime;
        long readCount;
        ULONGLONG sampledAtMs;
    };
    struct WriteSample{
        unsigned long long writeUsage;
        long long writeTime;
        long writeCount;
        ULONGLONG sampledAtMs;
    };

    std::unique_ptr<ReadSample> readSample = std::make_unique<ReadSample>();
    std::unique_ptr<WriteSample> writeSample = std::make_unique<WriteSample>();
};

class Disk{
    private:
        Processes processes;
        std::wstring name;
        int diskNumber;
        unsigned int diskCapacity = 0;
        DiskTypes Type; //ran out of ways to say type
        std::wstring manufacturerName = L""; 

        std::vector<std::wstring> names;
        std::unordered_map<DWORD, ProcessDiskSample> previousSamples;
        std::unique_ptr<DiskReadWriteSample> pastSample;

        unsigned long long fileTimeToULL(const FILETIME& ft);
        ProcessDiskSample processDiskSampleReformed(DWORD pid);
        bool sampleProcessUsage(DWORD pid, double& usage);
        DiskReadWriteSample readWriteSnap();
        SampleOutcome sampleReadAndWrite(double& readUsage, double& writeUsage, double &responseTime);
        /*Returns a disks capacity in GiB

        Can be rather inaccurate since this method doesn't require elevated permissions 
        and will cap the total to whatever the user restriction is
        */
        unsigned int capacity();
        /*Returns an enum where it's type matches to the following

        0 -> Unknown, 1 -> No Root Dir, 2 -> Removable, 3 -> Fixed(SSD/HDD)
        4 -> Remote, 5 -> CD-ROM, 6 -> RAM disk*/
        DiskTypes type();
    public:
        //Don't use this one use the factory. Only used with a reason
        Disk(){
            processes = Processes();
            names = diskNames();
        }
        Disk(std::wstring name, int diskNumber, std::wstring manufacturerName = L""): name(name), diskNumber(diskNumber){
            diskCapacity = capacity();
            Type = type();
            if(manufacturerName != L"" && this->manufacturerName == L""){
                this->manufacturerName = manufacturerName;
            }
        };

        Disk(const Disk&) = delete;
        Disk operator=(const Disk&) = delete;

        Disk(Disk&& other) noexcept;
        Disk& operator=(Disk&& other) noexcept;
        //Returns a vector containing all current disk names
        std::vector<std::wstring> diskNames();
        //Returns a disks number from name
        int diskNumberFromName(std::wstring& name);
        //Returns a disks percent active time
        unsigned int activeTime();
        //Assigns doubles to a disks write and write speed in bytes/sec along with response time in ms
        void readAndWriteSpeed(double &readUsage, double& writeUsage, double &responseTIme, std::exception_ptr& ptr);
        /*Returns the disk usage of a specific process in MiB/sec

        The value returned is likely inflated in comparison to something like Task Manager
        since I can't filter irrelevant I/O traffic without kernel level stuff
        */
        double processDiskUsage(DWORD pid);
        /*Returns disk usage of all processes with the same exe name as the given process
        
        See the comment for processDiskUsage for inflated values
        */
        double allProcessNameDiskUsage(DWORD pid);
        void allProcessNameDiskUsage(std::vector<DWORD> pids, std::variant<double, std::string>& usage, std::exception_ptr& ptr);
        void allProcessNameDiskUsage(std::vector<DWORD> pids, std::variant<double, std::string>& usage);
        const std::wstring& getName() const noexcept;
        const int getDiskCapacity() const noexcept;
        const DiskTypes& getDiskType() const noexcept;
        const std::wstring& getManufacturerName() const noexcept;
        const int getDiskNumber() const noexcept;
};

#endif