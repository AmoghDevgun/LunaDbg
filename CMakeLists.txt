cmake_minimum_required(VERSION 3.21)
project(lunadbg LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets Network)
qt_standard_project_setup()

qt_add_executable(lunadbg
  src/main.cpp
  src/core/TraceRow.h
  src/core/TraceLoader.h
  src/core/TraceLoader.cpp
  src/core/TraceDiff.h
  src/core/TraceDiff.cpp
  src/core/OpcodeTable.h
  src/core/OpcodeTable.cpp
  src/core/Disassembly.h
  src/core/Disassembly.cpp
  src/core/WsClient.h
  src/core/WsClient.cpp
  src/core/CdpClient.h
  src/core/CdpClient.cpp
  src/core/ChromeLauncher.h
  src/core/ChromeLauncher.cpp
  src/core/Recorder.h
  src/core/Recorder.cpp
  src/ui/MainWindow.h
  src/ui/MainWindow.cpp
  src/ui/DiffWindow.h
  src/ui/DiffWindow.cpp
  src/ui/TraceTableModel.h
  src/ui/TraceTableModel.cpp
  src/ui/TraceTableWidget.h
  src/ui/TraceTableWidget.cpp
  src/ui/RecorderPanel.h
  src/ui/RecorderPanel.cpp
  src/ui/DisasmModel.h
  src/ui/DisasmModel.cpp
  src/ui/DisasmPanel.h
  src/ui/DisasmPanel.cpp
)

target_include_directories(lunadbg PRIVATE src)
target_link_libraries(lunadbg PRIVATE Qt6::Widgets Qt6::Network)
