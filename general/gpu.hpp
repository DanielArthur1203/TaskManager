#ifndef GPU_HPP
#define GPU_HPP

#include <windows.h>
#include <cstdint>
#include <string>
#include <memory>

struct UtilizationSample{
    LONGLONG runningTime;
    LARGE_INTEGER time;
};

class GPU{
    private: 
        uint64_t id;
        LUID luid;
        std::wstring name;
        std::unique_ptr<LARGE_INTEGER> frequency = nullptr;
        std::unique_ptr<UtilizationSample> pastSample;
        UINT nodeCount;

        UtilizationSample utilizationSnap();
        bool sampleUtilization(double &utilization);
    public:
        GPU() = delete;
        GPU(const GPU&) = delete;
        GPU& operator=(const GPU&) = delete;

        GPU(GPU&& other) noexcept;
        GPU& operator=(GPU&& other) noexcept;
        
        GPU(uint64_t id, LUID luid, std::wstring name, UINT nodeCount) : id(id), luid(luid), name(name),
            nodeCount(nodeCount){};

        //Returns an ids corresponding GPU utilization
        void utilization(double &utilization, std::exception_ptr &ptr);
        /*Returns VRAM total corresponding to LUID

        Inaccurate since the VRAM value is what the OS determines is the cap for optimal performance

        Tried to find a way to get the accurate amount and was going to have a stroke since 
        DXGI_ADAPTER_DESC1 values are either way too small to be accurate or 0 for integrated graphics
        */
        double VRAM();
        //Returns shared VRAM total corresponding to LUID
        double sharedVRAM();
        double singleProcessUsage(DWORD pid);
        const uint64_t& getId() const noexcept;
        const LUID& getLuid() const noexcept;
        const std::wstring& getName() const noexcept;
};


#endif