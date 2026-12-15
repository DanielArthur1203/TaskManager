#ifndef WIFI_HPP
#define WIFI_HPP

#include "wifi_compat.hpp"
#include "general_functions.hpp"
#include <memory>
#include <string>

struct WifiSendReceiveSample{
    struct SendRateSample{
        unsigned long long outOctets;
        ULONGLONG time;
    };
    struct ReceiveRateSample{
        unsigned long long inOctets;
        ULONGLONG time;
    };

    std::unique_ptr<SendRateSample> sendSample = std::make_unique<SendRateSample>();
    std::unique_ptr<ReceiveRateSample> receiveSample = std::make_unique<ReceiveRateSample>();
};

class WiFi{
    private:
        unsigned long adapterIndex;
        std::wstring adapterName;
        std::unique_ptr<WifiSendReceiveSample> pastSample;

        std::string phyToString(DOT11_PHY_TYPE& phy) noexcept;
        WifiSendReceiveSample sendReceiveSnap();
        GeneralFunctions::SampleOutcome sampleSendAndReceive(double &send, double &receive);
    public:
        WiFi() = delete;
        WiFi(unsigned long index, std::wstring name) : adapterIndex(index), adapterName(name){};

        WiFi(const WiFi&) = delete;
        WiFi operator=(const WiFi&) = delete;

        WiFi(WiFi&& other);
        WiFi& operator=(WiFi&& other);

        //Returns current send rate in bytes per sec
        double sendRate();
        //Returns current receive rate in bytes per sec
        double receiveRate();
        void sendAndReceiveRate(double &send, double &receive, std::exception_ptr &ptr);
        /* Returns the SSID of whatever WLAN device shows up first in WLAN_INTERFACE_INFO_LIST
            Not sure how to match this with a adapter index
        */
        std::wstring SSID();
        //Returns connection type(i.e 802.11ac for WiFi 5)
        std::string connectionType();
        //Returns IPv4 address
        std::string ipV4Address();
        //Returns IPv6 address
        std::wstring ipV6Address();
        const unsigned long &getAdapterIndexWiFi() const noexcept;
        const std::wstring &getAdapterName() const noexcept;
        //Forgot why I commented this out but I'm assuming it's not accurate and I was going to have a stroke
        double processInternetUsage(DWORD pid);
};

#endif