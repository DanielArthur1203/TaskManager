#include "disk.hpp"
#include "disk_factory.hpp"
#include <gtest/gtest.h>
#include <exception>
#include <iostream>

DiskFactory fac;
Disk disk = std::move(*(fac.makeDisks().at(0)));

TEST(Disk, activeTime){
    EXPECT_NO_THROW(disk.activeTime());
    EXPECT_TRUE(disk.activeTime() >= 0);
}

TEST(Disk, responseTime){
    //Could probably segfault
    EXPECT_EXIT((disk.responseTime(), std::exit(0)), ::testing::ExitedWithCode(0), ".*");
    EXPECT_TRUE(disk.responseTime() >= 0);
}

TEST(Disk, manufacturerName){
    EXPECT_TRUE(disk.getManufacturerName() != L"" || disk.getManufacturerName() != L"N/A(Error Occurred)");
}

TEST(Disk, readAndWriteSpeed){
    double write = -1;
    double read = -1;
    std::exception_ptr a;
    
    disk.readAndWriteSpeed(read, write, a);
    EXPECT_TRUE(write != -1 && read != -1);
}