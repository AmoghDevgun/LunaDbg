cmake_minimum_required(VERSION 3.21)
project(lunadbg LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets)
qt_standard_project_setup()

qt_add_executable(lunadbg
  src/main.cpp
  src/core/TraceRow.h
  src/core/TraceLoader.h
  src/core/TraceLoader.cpp
  src/core/TraceDiff.h
  src/core/TraceDiff.cpp
  src/ui/MainWindow.h
  src/ui/MainWindow.cpp
  src/ui/DiffWindow.h
  src/ui/DiffWindow.cpp
  src/ui/TraceTableModel.h
  src/ui/TraceTableModel.cpp
  src/ui/TraceTableWidget.h
  src/ui/TraceTableWidget.cpp
)

target_include_directories(lunadbg PRIVATE src)
target_link_libraries(lunadbg PRIVATE Qt6::Widgets)
