# -*- cmake -*-
# The splash screen the Linux start script shows until the viewer's window is up (splash_screen.cpp)
project(splash_screen)

include(00-Common)
include(PNG)
include(SDL3)

add_executable(splash-screen splash_screen.cpp)
target_link_libraries(splash-screen PRIVATE ll::libpng ll::SDL3)
# The viewer's own SDL3, in lib/ beside bin/
set_target_properties(splash-screen PROPERTIES BUILD_RPATH "\$ORIGIN/../lib" INSTALL_RPATH "\$ORIGIN/../lib")
add_custom_target(splash-screen-target ALL DEPENDS splash-screen)
