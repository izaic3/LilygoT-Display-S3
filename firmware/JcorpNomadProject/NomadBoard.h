// 2026-11-27: LilyGO T-Display-S3 board wiring for the Jcorp Nomad port.
#pragma once

namespace NomadBoard {
constexpr int kPanelWidth = 170;
constexpr int kPanelHeight = 320;
constexpr int kPeripheralPower = 15;
constexpr int kActionButton = 14;
constexpr int kSdClock = 11;
constexpr int kSdCommand = 13;
constexpr int kSdData0 = 12;
constexpr int kUnusedPin = -1;
constexpr int kSdFallbackKHz = 10000;
constexpr char kDefaultSsid[] = "T-Display-S3 Media";
}
