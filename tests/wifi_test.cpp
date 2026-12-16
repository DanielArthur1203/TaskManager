#include <gtest/gtest.h>
#include "wifi.hpp"
#include "wifi_factory.hpp"
#include <stdexcept>

WifiFactory wifiFac;
WiFi wifi = std::move(*(wifiFac.makeWiFi().at(0)));

TEST(WiFi, sendAndReceiveRate){
    double send, receive;
    std::exception_ptr ptr = nullptr;
    send = receive = -1;
    wifi.sendAndReceiveRate(send, receive, ptr);
    EXPECT_TRUE(send != -1 && receive != -1 && ptr == nullptr);
}

TEST(WiFi, SSID){
    ASSERT_EXIT((wifi.SSID(), std::exit(0)), ::testing::ExitedWithCode(0), ".*");
    EXPECT_TRUE(wifi.SSID().size() != 0);
}

TEST(WiFi, connectionType){
    EXPECT_NO_THROW(wifi.connectionType());
    EXPECT_TRUE(wifi.connectionType().size() != 0);
}

TEST(WiFi, ipV4Address){
    ASSERT_EXIT((wifi.ipV4Address(), std::exit(0)), ::testing::ExitedWithCode(0), ".*");
    EXPECT_TRUE(wifi.ipV4Address().size() != 0);
}

TEST(WiFi, ipV6Address){
    ASSERT_EXIT((wifi.ipV6Address(), std::exit(0)), ::testing::ExitedWithCode(0), ".*");
    EXPECT_TRUE(wifi.ipV6Address().size() != 0);
}