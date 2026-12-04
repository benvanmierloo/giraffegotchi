#pragma once
#include "species.h"

// One egg look per animal (hatch-and-grow D16), referenced from each
// src/species/<name>.cpp descriptor. They live in one header so the desktop
// simulator (which does not build the descriptors) previews the same colours.
// RGB565 via rgb565(); tune on the device.
constexpr uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
  return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

constexpr EggLook EGG_GIRAFFE   = {rgb565(0xFF, 0xF1, 0xC8), rgb565(0x9A, 0x5B, 0x23), EggPattern::Patches};    // cream, brown patches
constexpr EggLook EGG_GROUNDHOG = {rgb565(0xE3, 0xBD, 0x86), rgb565(0x7A, 0x4A, 0x24), EggPattern::Speckles};   // tan, brown speckles
constexpr EggLook EGG_FLAMINGO  = {rgb565(0xFF, 0x9F, 0xC4), rgb565(0xFF, 0xD6, 0xE6), EggPattern::Spots};      // pink, light-pink spots
constexpr EggLook EGG_CHEETAH   = {rgb565(0xF2, 0xBC, 0x4A), rgb565(0x2A, 0x20, 0x1A), EggPattern::Spots};      // golden, black spots
constexpr EggLook EGG_DUCK      = {rgb565(0xFF, 0xF3, 0x9E), rgb565(0x86, 0xC8, 0xEC), EggPattern::Speckles};   // pale yellow, light-blue speckles
constexpr EggLook EGG_PANDA     = {rgb565(0xFA, 0xFA, 0xFA), rgb565(0x22, 0x22, 0x28), EggPattern::Patches};    // white, black patches
