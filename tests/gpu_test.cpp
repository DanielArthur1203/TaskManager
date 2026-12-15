#include "gpu.hpp"
#include "gpu_factory.hpp"
#include <gtest/gtest.h>
#include <vector>
#include <memory>
#include <exception>
#include <iostream>

GpuFactory gpuFac;
GPU gpu = std::move(*(gpuFac.makeGPUs().at(0)));

TEST(GPU, utilization){
    double u = -1;
    std::exception_ptr a;
    gpu.utilization(u, a);
    EXPECT_TRUE(u != -1);
}

TEST(GPU, VRAM){
    EXPECT_NO_THROW(gpu.VRAM());
    EXPECT_TRUE(gpu.VRAM() > 0);
}

TEST(GPU, sharedVRAM){
    EXPECT_NO_THROW(gpu.sharedVRAM());
    EXPECT_TRUE(gpu.sharedVRAM() > 0);
}
