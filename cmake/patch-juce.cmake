# runs inside the juce checkout right after it's fetched.
# the macos 15 sdk removed CGWindowListCreateImage. juce only uses it for native window
# snapshots, which halosampler never takes, so stub that one call out.
set(f "modules/juce_gui_basics/native/juce_Windowing_mac.mm")
file(READ "${f}" src)
string(REGEX REPLACE "= CGWindowListCreateImage \\([^;]*;" "= nullptr;" patched "${src}")
if(NOT patched STREQUAL src)
    file(WRITE "${f}" "${patched}")
endif()
