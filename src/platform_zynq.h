/**
 * @file platform_zynq.h
 * @brief Zion platform constants for Xilinx Zynq-7000 and Zynq UltraScale+ MPSoC
 *
 * This header centralizes platform assumptions for the Zion HAL backend.
 * Public HAL APIs remain unchanged; only backend constants and plumbing are retargeted.
 */

#pragma once

#include <cstdint>

// ---------------------------------------------------------------------------
// CPU / SoC envelope
// ---------------------------------------------------------------------------
static constexpr int    ZYNQ_CPU_CORES         = 4;
static constexpr double ZYNQ_CPU_MAX_FREQ_MHZ  = 1500.0;
static constexpr double ZYNQ_CPU_MIN_FREQ_MHZ  = 400.0;
static constexpr double ZYNQ_CPU_TEMP_MAX_C    = 95.0;

// ---------------------------------------------------------------------------
// GPU / display-adjacent paths (kept generic for distro portability)
// The GPU is an Arm Mali-400 MP2 — see platform_kv260.h.
// ---------------------------------------------------------------------------
static constexpr const char* PLATFORM_NAME     = "Zion on Zynq";
static constexpr const char* PLATFORM_SOC      = "Xilinx Zynq-7000 / Zynq UltraScale+ MPSoC";
static constexpr const char* PLATFORM_IOBRIDGE = "Programmable Logic deterministic I/O engine";
static constexpr const char* ZYNQ_DT_MODEL_PATH = "/proc/device-tree/model";
