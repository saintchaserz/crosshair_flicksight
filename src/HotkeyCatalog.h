#pragma once

#include "Settings.h"
#include <cstddef>

namespace flicksight {

struct HotkeyDescriptor {
    HotkeyAction action;
    int displayName;
    const wchar_t* vkKey;
    const wchar_t* modifiersKey;
    int defaultVk;
    int defaultModifiers;
};

const HotkeyDescriptor* GetHotkeyDescriptors();
size_t HotkeyDescriptorCount();

} // namespace flicksight
