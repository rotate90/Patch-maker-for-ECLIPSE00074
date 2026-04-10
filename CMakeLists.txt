cmake_minimum_required(VERSION 3.16)
project(PatchMaker)

set(CMAKE_CXX_STANDARD 17)
if (WIN32)
    set(CMAKE_PREFIX_PATH "C:/Qt/6.11.0/mingw_64")
endif()

# автоматическая обработка Qt
set(CMAKE_AUTOMOC ON)
#set(CMAKE_AUTOUIC ON)
#set(CMAKE_AUTORCC ON)

# поиск Qt
find_package(Qt6 REQUIRED COMPONENTS Widgets)

add_executable(PatchMaker
    main.cpp
)

# запуск без консоли
target_link_options(PatchMaker PRIVATE -mwindows)

target_link_libraries(PatchMaker
    Qt6::Widgets
)