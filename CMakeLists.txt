cmake_minimum_required(VERSION 3.19)
project(SpectralSensorUI LANGUAGES CXX)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets)

qt_standard_project_setup()

# 告诉 MSVC 编译器，源代码和执行字符集都是 UTF-8
if(MSVC)
    add_compile_options(/utf-8)
endif()

# 1. 告诉系统去哪里找 MvCamera.h (头文件目录)
# 请将下面的路径替换为你实际的 MVS Includes 文件夹路径
include_directories("C:/Software/HKCamera_MVS_STD/Install/MVS/Development/Includes")

# 2. 告诉系统去哪里找库文件 (Lib 目录)
# 请将下面的路径替换为你实际的 win64 Lib 文件夹路径
link_directories("C:/Software/HKCamera_MVS_STD/Install/MVS/Development/Libraries/win64")

qt_add_executable(SpectralSensorUI
    WIN32 MACOSX_BUNDLE
    main.cpp
    mainwindow.cpp
    mainwindow.h
    mainwindow.ui
    HkCamera.cpp
    HkCamera.h
    MvCamera.cpp   # <--- 新增这行
    MvCamera.h     # <--- 新增这行
)

target_link_libraries(SpectralSensorUI
    PRIVATE
        Qt::Core
        Qt::Widgets
        MvCameraControl.lib # 加入海康相机的静态链接库
)

install(TARGETS SpectralSensorUI
    BUNDLE  DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
)

qt_generate_deploy_app_script(
    TARGET SpectralSensorUI
    OUTPUT_SCRIPT deploy_script
    NO_UNSUPPORTED_PLATFORM_ERROR
)
install(SCRIPT ${deploy_script})
