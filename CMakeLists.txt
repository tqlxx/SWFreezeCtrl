cmake_minimum_required(VERSION 3.16)
project(SWFreezeCtrl LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(SWFreezeCtrl
    src/main.cpp
    src/swfreeze_client.cpp
    src/swfreeze_client.h
    src/swfreeze_protocol.h
    src/md5.h
)

target_compile_definitions(SWFreezeCtrl PRIVATE UNICODE _UNICODE NOMINMAX _CRT_SECURE_NO_WARNINGS)
target_link_libraries(SWFreezeCtrl PRIVATE advapi32)

add_executable(SWFreezeGui WIN32
    src/gui_main.cpp
    src/swfreeze_client.cpp
    src/swfreeze_client.h
    src/swfreeze_protocol.h
    src/md5.h
    src/app.rc
    src/app.ico
)

target_compile_definitions(SWFreezeGui PRIVATE UNICODE _UNICODE NOMINMAX _CRT_SECURE_NO_WARNINGS)
target_link_libraries(SWFreezeGui PRIVATE comctl32 advapi32 comdlg32 gdi32 shell32)

if(MSVC)
    set_property(TARGET SWFreezeCtrl SWFreezeGui PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded")
    target_compile_options(SWFreezeCtrl PRIVATE /W4 /WX /utf-8)
    target_compile_options(SWFreezeGui PRIVATE /W4 /WX /utf-8)
    target_link_options(SWFreezeGui PRIVATE /MANIFEST:NO)
else()
    target_compile_options(SWFreezeCtrl PRIVATE -Wall -Wextra -Werror)
    target_compile_options(SWFreezeGui PRIVATE -Wall -Wextra -Werror -finput-charset=UTF-8 -fexec-charset=UTF-8)
    if(MINGW)
        target_link_options(SWFreezeCtrl PRIVATE -static -static-libgcc -static-libstdc++)
        target_link_options(SWFreezeGui PRIVATE -municode -static -static-libgcc -static-libstdc++)
    endif()
endif()
