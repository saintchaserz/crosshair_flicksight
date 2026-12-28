#include "HotkeyCatalog.h"
#include "Localization.h"

namespace flicksight {
namespace {
const HotkeyDescriptor kDescriptors[] = {
    {HotkeyToggleCrosshair, S_BIND_TOGGLE, L"hktvk", L"hktmod", 'G', MOD_CONTROL | MOD_ALT},
    {HotkeyTogglePanel, S_BIND_PANEL, L"hkpvk", L"hkpmod", 'H', MOD_CONTROL | MOD_ALT},
    {HotkeyCenterCrosshair, S_BIND_CENTER, L"hkcvk", L"hkpmodc", 'C', MOD_CONTROL | MOD_ALT}
};
static_assert(sizeof(kDescriptors) / sizeof(kDescriptors[0]) == HotkeyActionCount,
              "Every hotkey action must have one catalog descriptor");
}

const HotkeyDescriptor* GetHotkeyDescriptors() { return kDescriptors; }
size_t HotkeyDescriptorCount() { return sizeof(kDescriptors) / sizeof(kDescriptors[0]); }

} // namespace flicksight
