// 2026-11-27: LilyGO T-Display-S3 board wiring for the Jcorp Nomad port.
#pragma once

#ifndef NOMAD_STORAGE_SPI
#define NOMAD_STORAGE_SPI 0
#endif

namespace NomadBoard {
constexpr int kPanelWidth = 170;
constexpr int kPanelHeight = 320;
constexpr int kPeripheralPower = 15;
constexpr int kActionButton = 14;
#if NOMAD_STORAGE_SPI
constexpr int kSdClock = 12;
constexpr int kSdMosi = 11;
constexpr int kSdMiso = 13;
constexpr int kSdChipSelect = 10;
constexpr int kSdSpeedsKHz[] = {10000, 4000};
constexpr char kSdBusName[] = "SPI";
#else
constexpr int kSdClock = 11;
constexpr int kSdCommand = 13;
constexpr int kSdData0 = 12;
constexpr int kSdSpeedsKHz[] = {20000, 10000};
constexpr char kSdBusName[] = "1-bit SDMMC";
#endif
constexpr char kDefaultSsid[] = "T-Display-S3 Media";
}
