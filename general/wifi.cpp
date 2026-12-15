#include "wifi.hpp"
#include <winsock2.h>
#include <ws2tcpip.h>
#include <ws2ipdef.h>
#include <windows.h>
#include <windot11.h>
#include <iphlpapi.h>
#include <netioapi.h>
#include <wlanapi.h>
// #include <tcpestats.h>
#include <memory>
#include <thread>
#include <chrono>
#include <cmath>
#include <string>

using namespace std::chrono;

std::string WiFi::phyToString(DOT11_PHY_TYPE &phy) noexcept{
    switch(phy){
        case dot11_phy_type_fhss:
            return "Frequency-Hopping Spread-Spectrum";
        case dot11_phy_type_dsss:
            return "Direct Sequence Spread Spectrum";
        case dot11_phy_type_irbaseband:
            return "Infrared";
        case dot11_phy_type_ofdm:
            return "802.11a";
        case dot11_phy_type_hrdsss:
            return "802.11b";
        case dot11_phy_type_erp:
            return "802.11g";
        case dot11_phy_type_ht:
            return "802.11n";
        case dot11_phy_type_vht:
            return "802.11ac (Wi-Fi 5)";
        case dot11_phy_type_dmg:
            return "802.11ad";
        case dot11_phy_type_he:
            return "802.11ax (Wi-Fi 6)";
        case dot11_phy_type_eht:
            return "802.11be (Wi-Fi 7)";
    }
    return "Unknown";
}

WifiSendReceiveSample WiFi::sendReceiveSnap(){
    WifiSendReceiveSample sample;
    MIB_IF_ROW2 sendAndReceive = {0};
    sendAndReceive.InterfaceIndex = adapterIndex;

    DWORD res = GetIfEntry2(&sendAndReceive);
    if(res != NO_ERROR){
        std::string err = "Send Rate Retrieval Failed With netioapi Code " + std::to_string(res);
        throw std::runtime_error(err);
    }

    unsigned long long sendO = sendAndReceive.OutOctets;
    unsigned long long receiveO = sendAndReceive.InOctets;

    sample.sendSample->outOctets = sendO;
    sample.receiveSample->inOctets = receiveO;

    sample.receiveSample->time = sample.sendSample->time = GetTickCount64();
    return sample;
}

GeneralFunctions::SampleOutcome WiFi::sampleSendAndReceive(double &send, double &receive){
    WifiSendReceiveSample current = sendReceiveSnap();
    if(!pastSample){
        pastSample = std::make_unique<WifiSendReceiveSample>(std::move(current));
        return GeneralFunctions::SampleOutcome::NoSuccess;
    }

    WifiSendReceiveSample previous = std::move(*pastSample);

    const auto sendElapsedTime = current.sendSample->time - previous.sendSample->time;
    const auto receiveElapsedTime = current.receiveSample->time - previous.receiveSample->time;

    if(sendElapsedTime == 0 && receiveElapsedTime == 0){
        return GeneralFunctions::SampleOutcome::NoSuccess;
    }

    const auto sendDelta = current.sendSample->outOctets - previous.sendSample->outOctets;
    const auto receiveDelta = current.receiveSample->inOctets - previous.receiveSample->inOctets;

    if(sendElapsedTime == 0){
        receive = static_cast<double>(receiveDelta) / (static_cast<double>(receiveElapsedTime) / 10000.0);
        receive = std::round(receive * 100.0) / 100.0;
        return GeneralFunctions::SampleOutcome::ReadOnlySuccess;
    }
    else if(receiveElapsedTime == 0){
        send = static_cast<double>(sendDelta) / (static_cast<double>(sendElapsedTime) / 10000.0);
        send = std::round(send * 100.0) / 100.0;
        return GeneralFunctions::SampleOutcome::WriteOnlySuccess;
    }

    receive = static_cast<double>(receiveDelta) / (static_cast<double>(receiveElapsedTime) / 10000.0);
    receive = std::round(receive * 100.0) / 100.0;
    send = static_cast<double>(sendDelta) / (static_cast<double>(sendElapsedTime) / 10000.0);
    send = std::round(send * 100.0) / 100.0;

    *pastSample = std::move(current);
    return GeneralFunctions::SampleOutcome::BothSuccess;
}

WiFi::WiFi(WiFi &&other){
    adapterIndex = std::move(other.adapterIndex);
    adapterName = std::move(other.adapterName);
}

WiFi &WiFi::operator=(WiFi &&other){
    if(this != &other){
        adapterIndex = std::move(other.adapterIndex);
        adapterName = std::move(other.adapterName);
    }
    return *this;
}

double WiFi::sendRate(){
    //std::unordered_map<unsigned long, double> rates;
    double rates = 0;
    double bPs = 0;
    MIB_IF_ROW2 r1 = {0};
    r1.InterfaceIndex = adapterIndex;

    DWORD res = GetIfEntry2(&r1);
    if(res != NO_ERROR){
        throw std::runtime_error("Send Rate Retrieval Failed With netioapi Code " + std::to_string(res));
    }

    unsigned long long b1 = r1.OutOctets;

    auto start = steady_clock::now();
    std::this_thread::sleep_for(seconds(1));

    MIB_IF_ROW2 r2 = {0};
    r2.InterfaceIndex = adapterIndex;

    res = GetIfEntry2(&r2);

    if(res != NO_ERROR){
        throw std::runtime_error("Send Rate Retrieval Failed With netioapi Code " + std::to_string(res));
    }

    unsigned long long b2 = r2.OutOctets;
    auto end = steady_clock::now();

    duration<double> sec = end - start;
    bPs = (b2 > b1) ? static_cast<double>((b2 - b1)) / sec.count() : 0;
    bPs = std::round(bPs * 100) / 100;
    //rates.insert({*it, bPs * 8}); //bits to bytes
    rates = bPs * 8;
    return rates;
}

double WiFi::receiveRate(){
    //std::unordered_map<unsigned long, double> rates;
    double rates = 0;
    double bPs = 0;
    MIB_IF_ROW2 r1 = {0};
    r1.InterfaceIndex = adapterIndex;

    DWORD res = GetIfEntry2(&r1);
    if(res != NO_ERROR){
        throw std::runtime_error("Receive Rate Retrieval Failed With netioapi Code " + std::to_string(res));
    }

    unsigned long long b1 = r1.InOctets;

    auto start = steady_clock::now();
    std::this_thread::sleep_for(seconds(1));

    MIB_IF_ROW2 r2 = {0};
    r2.InterfaceIndex = adapterIndex;

    res = GetIfEntry2(&r2);

    if(res != NO_ERROR){
        throw std::runtime_error("Receive Rate Retrieval Failed With netioapi Code " + std::to_string(res));
    }

    unsigned long long b2 = r2.InOctets;
    auto end = steady_clock::now();

    duration<double> sec = end - start;
    bPs = (b2 > b1) ? static_cast<double>((b2 - b1)) / sec.count() : 0;
    bPs = std::round(bPs * 100) / 100;
    //rates.insert({*it, bPs * 8}); //bits to bytes
    rates = bPs * 8;
    return rates;
}

void WiFi::sendAndReceiveRate(double &send, double &receive, std::exception_ptr &ptr){
    try{
        GeneralFunctions::fillMultipleTargetSampleVals<&WiFi::sampleSendAndReceive>(this, send, receive);
    }
    catch(const std::exception &e){
        ptr = std::current_exception();
    }
    catch(...){
        ptr = std::current_exception();
    }
}

std::wstring WiFi::SSID(){
    std::wstring ssid = L"";
    HANDLE h;
    DWORD version = 0;
    DWORD size = 0;
    PWLAN_INTERFACE_INFO_LIST pL = PWLAN_INTERFACE_INFO_LIST{};
    PWLAN_CONNECTION_ATTRIBUTES pA = PWLAN_CONNECTION_ATTRIBUTES{};
    WLAN_OPCODE_VALUE_TYPE oT = wlan_opcode_value_type_invalid;

    DWORD res = WlanOpenHandle(2, NULL, &version, &h);
    if(res != ERROR_SUCCESS){
        switch(res){
            case ERROR_INVALID_PARAMETER:
                throw std::runtime_error("Invalid Param To Open WLAN Handle");
                break;
            case ERROR_INVALID_HANDLE:
                throw std::runtime_error("Invalid Handle To Open WLAN Handle");
                break;
            case ERROR_NOT_FOUND:
                throw std::runtime_error("Profile Not Found To Open WLAN Handle");
                break;
            case ERROR_ACCESS_DENIED:
                throw std::runtime_error("Invalid Access To Open WLAN Handle");
                break;
            case ERROR_NOT_SUPPORTED:
                throw std::runtime_error("Current Platform Unsupported To Open WLAN Handle");
                break;
            default:
                throw std::runtime_error("Unknown Error To Open WLAN Handle");
                break;
        }
    }

    res = WlanEnumInterfaces(h, NULL, &pL);

    if(res != ERROR_SUCCESS){
        WlanCloseHandle(h, NULL);
        switch(res){
            case ERROR_INVALID_PARAMETER:
                throw std::runtime_error("Invalid Param To Open WLAN Handle");
                break;
            case ERROR_INVALID_HANDLE:
                throw std::runtime_error("Invalid Handle To Open WLAN Handle");
                break;
            case ERROR_NOT_FOUND:
                throw std::runtime_error("Profile Not Found To Open WLAN Handle");
                break;
            case ERROR_ACCESS_DENIED:
                throw std::runtime_error("Invalid Access To Open WLAN Handle");
                break;
            case ERROR_NOT_SUPPORTED:
                throw std::runtime_error("Current Platform Unsupported To Open WLAN Handle");
                break;
            default:
                throw std::runtime_error("Unknown Error To Open WLAN Handle");
                break;
        }
    }
    
    if(pL->dwNumberOfItems){
        GUID g = pL->InterfaceInfo[0].InterfaceGuid;

        if(WlanQueryInterface(h, &g, wlan_intf_opcode_current_connection, NULL, &size, (PVOID*)&pA, &oT) == ERROR_SUCCESS){
            const auto& d11 = pA->wlanAssociationAttributes.dot11Ssid;

            if(d11.uSSIDLength > 0){
                for(auto i = 0; i < d11.uSSIDLength; i++){
                    ssid += (wchar_t)d11.ucSSID[i];
                }
            }
        }
        WlanFreeMemory(pA);
    }

    if(pL) WlanFreeMemory(pL);
    WlanCloseHandle(h, NULL);
    return ssid;
}

std::string WiFi::connectionType(){
    //std::unordered_map<unsigned long, std::string> types;
    std::string returnType = "";
    ULONG flags = GAA_FLAG_INCLUDE_PREFIX;
    ULONG fam = AF_UNSPEC;
    ULONG buff = 15000;

    std::unique_ptr<IP_ADAPTER_ADDRESSES, void(*)(void*)> pAddresses(
        static_cast<PIP_ADAPTER_ADDRESSES>(std::malloc(buff)), 
        std::free
    );

    if(!pAddresses){
        throw std::runtime_error("Memory Allocation Failed");
    }

    DWORD res = GetAdaptersAddresses(fam, flags, NULL, pAddresses.get(), &buff);

    if(res == ERROR_BUFFER_OVERFLOW){
        pAddresses.reset(static_cast<PIP_ADAPTER_ADDRESSES>(std::malloc(buff)));

        if(!pAddresses){
            throw std::runtime_error("Memory Allocation Failed");
        }

        res = GetAdaptersAddresses(fam, flags, NULL, pAddresses.get(), &buff);
    }

    if(res != NO_ERROR){
        throw std::runtime_error("Getting Adapters Failed With iphlpapi Code " + std::to_string(res));
    }

    std::string adapterString = "";
    PIP_ADAPTER_ADDRESSES pip = pAddresses.get();
    while(pip){
        if(pip->IfIndex == adapterIndex){
            if(pip->IfType == IF_TYPE_IEEE80211){
                adapterString = pip->AdapterName;
                break;
            }

        }
        pip = pip->Next;
    }

    if(adapterString.empty()){
        throw std::runtime_error("Current Adapter Index Is Not A Wi-Fi Interface");
    }

    GUID g = GUID{};
    std::wstring wideG(adapterString.begin(), adapterString.end());
    HRESULT convertRes = CLSIDFromString(wideG.c_str(), &g);
    if(convertRes != NOERROR){
        throw std::runtime_error("Failed To Convert String" + convertRes);
    }

    DWORD version = 0;
    HANDLE h;

    if(WlanOpenHandle(2, NULL, &version, &h) != ERROR_SUCCESS){
        throw std::runtime_error("Failed To Open WLAN Handle");
    }

    DWORD dwDataSize = 0;
    PWLAN_CONNECTION_ATTRIBUTES pConnAttributes = PWLAN_CONNECTION_ATTRIBUTES{};
    WLAN_OPCODE_VALUE_TYPE opCodeTypeValue;

    res = WlanQueryInterface(
        h, 
        &g, 
        wlan_intf_opcode_current_connection, 
        NULL, 
        &dwDataSize, 
        (PVOID*)&pConnAttributes, 
        &opCodeTypeValue
    );

    if(res == ERROR_SUCCESS && pConnAttributes != NULL){
        std::string conTypeString = "";
        DOT11_PHY_TYPE type = pConnAttributes->wlanAssociationAttributes.dot11PhyType;
        conTypeString = phyToString(type);
        //types.insert({*it, conTypeString});
        returnType = conTypeString;
    }

    CloseHandle(h);
    return returnType;
}

std::string WiFi::ipV4Address(){
    //std::unordered_map<unsigned long, std::string> addresses;
    std::string addressRet = "";
    PMIB_IPADDRTABLE table = NULL;
    DWORD size = 0;

    if(GetIpAddrTable(table, &size, 0) == ERROR_INSUFFICIENT_BUFFER){
        //Idk how to force a smart pointer here
        table = (PMIB_IPADDRTABLE)malloc(size);
    }

    if(!table){
        throw std::runtime_error("Memory Allocation Failed");
    }

    if(GetIpAddrTable(table, &size, 0) == ERROR_SUCCESS){
        for(int i = 0; i < table->dwNumEntries; i++){
            std::string address(16, '\0');

            if(table->table[i].dwIndex == adapterIndex){
                IN_ADDR addr;
                addr.S_un.S_addr = table->table[i].dwAddr;

                inet_ntop(AF_INET, &addr, address.data(), (socklen_t)address.size());
                //addresses.insert({*it, address});
                addressRet = address;
            }
        }
    }
    free(table);
    return addressRet;
}

std::wstring WiFi::ipV6Address(){
    //std::unordered_map<unsigned long, std::wstring> addresses;
    std::wstring address = L"";
    ULONG flags = GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER;
    ULONG size = 15000;
    std::vector<BYTE> buff(size);
    PIP_ADAPTER_ADDRESSES pAddr = reinterpret_cast<PIP_ADAPTER_ADDRESSES>(buff.data());

    DWORD res = GetAdaptersAddresses(AF_INET6, flags, NULL, pAddr, &size);
    if(res == ERROR_BUFFER_OVERFLOW){
        buff.resize(size);
        pAddr = reinterpret_cast<PIP_ADAPTER_ADDRESSES>(buff.data());
        res = GetAdaptersAddresses(AF_INET6, flags, NULL, pAddr, &size);
    }

    if(res != NO_ERROR){
        throw std::runtime_error("Failed With iphlpapi Error Code " + std::to_string(res));
    }

    for(auto curr = pAddr; curr != NULL; curr = curr->Next){
        if(curr->IfIndex == adapterIndex || curr->Ipv6IfIndex == adapterIndex){
            for(auto uni = curr->FirstUnicastAddress; uni != NULL; uni = uni->Next){
                SOCKADDR* sock = uni->Address.lpSockaddr;
                if(sock && sock->sa_family == AF_INET6){
                    sockaddr_in6* pSock = reinterpret_cast<sockaddr_in6*>(sock);
                    std::wstring text(INET6_ADDRSTRLEN, '\0');
                    InetNtopW(AF_INET6, &(pSock->sin6_addr), text.data(), INET6_ADDRSTRLEN);

                    //addresses.insert({*it, text + L"%" + std::to_wstring(*it)});
                    address = text + L"%" + std::to_wstring(adapterIndex);
                }
            }
        }
    }
    return address;
}

const unsigned long &WiFi::getAdapterIndexWiFi() const noexcept{
    return adapterIndex;
}

const std::wstring &WiFi::getAdapterName() const noexcept{
    return adapterName;
}

// double WiFi::processInternetUsage(DWORD pid){
//     double usage = 0;
//     DWORD size = 0;

//     GetExtendedTcpTable(NULL, &size, false, AF_INET, TCP_TABLE_OWNER_PID_CONNECTIONS, 0);
//     std::unique_ptr<MIB_TCPTABLE_OWNER_PID, void(*)(void*)> table(
//         static_cast<PMIB_TCPTABLE_OWNER_PID>(std::malloc(size)), 
//         std::free);
        
//     if(!table){
//         throw std::runtime_error("Memory Allocation Failed");
//     }

//     auto res = GetExtendedTcpTable(table.get(), &size, false, AF_INET, TCP_TABLE_OWNER_PID_CONNECTIONS, 0);

//     if(res != NO_ERROR){
//         throw std::runtime_error("Getting Extended TCP Table Failed With iphlpapi Code " + std::to_string(res));
//     }

//     for(int i = 0; i < table->dwNumEntries; i++){
//         if(table->table[i].dwOwningPid == pid){
//             try{
//                 // toggleConnectionStats(table->table[i], true);
//                 // ULONG64 received1 = 0;
//                 // ULONG64 sent1 = 0;

//                 // readConnectionBytes(table->table[i], received1, sent1);
//                 // auto time1 = steady_clock::now();

//                 // std::this_thread::sleep_for(seconds(1));

//                 // ULONG64 received2 = 0;
//                 // ULONG64 sent2 = 0;

//                 // readConnectionBytes(table->table[i], received2, sent2);
//                 // auto time2 = steady_clock::now();

//                 // duration<double> timeDiff = time2 - time1;

//                 // double receivedDiff = (static_cast<double>(received2 - received1)) / timeDiff.count();
//                 // double sentDiff = (static_cast<double>(sent2 - sent1)) / timeDiff.count();

//                 // usage += (receivedDiff + sentDiff) / 1e+6;
//             }
//             catch(const std::runtime_error& e){
//                 throw std::runtime_error(e.what());
//             }
//         }
//     }
//     return usage;
// }
