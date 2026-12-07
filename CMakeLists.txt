cmake_minimum_required(VERSION 3.16)
project(MultiThreadChatRoom LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_INCLUDE_CURRENT_DIR ON)

# Qt 6.2 及以上（本机实机验证：Qt 6.11.2 / MinGW 13.1.0 64-bit）
find_package(Qt6 6.2 REQUIRED COMPONENTS Core Network Widgets)
qt_standard_project_setup()

set(COMMON_DIR ${CMAKE_CURRENT_SOURCE_DIR}/common)

# ---------------- 服务器 ----------------
add_executable(ChatServer
    ChatServer/main.cpp
    ChatServer/BroadcastDispatcher.h   ChatServer/BroadcastDispatcher.cpp
    ChatServer/ClientHandler.h        ChatServer/ClientHandler.cpp
    ChatServer/ServerController.h     ChatServer/ServerController.cpp
    ChatServer/ServerWindow.h         ChatServer/ServerWindow.cpp
    ChatServer/SelfTest.h             ChatServer/SelfTest.cpp
    common/Protocol.h   common/Protocol.cpp
    common/Logger.h     common/Logger.cpp
)
target_include_directories(ChatServer PRIVATE ${COMMON_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/ChatServer)
target_link_libraries(ChatServer PRIVATE Qt6::Core Qt6::Network Qt6::Widgets)

# ---------------- 客户端 ----------------
add_executable(ChatClient
    ChatClient/main.cpp
    ChatClient/ClientNetwork.h   ChatClient/ClientNetwork.cpp
    ChatClient/ClientWindow.h    ChatClient/ClientWindow.cpp
    common/Protocol.h   common/Protocol.cpp
    common/Logger.h     common/Logger.cpp
)
target_include_directories(ChatClient PRIVATE ${COMMON_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/ChatClient)
target_link_libraries(ChatClient PRIVATE Qt6::Core Qt6::Network Qt6::Widgets)

if(WIN32)
    set_target_properties(ChatServer PROPERTIES WIN32_EXECUTABLE FALSE)
    set_target_properties(ChatClient PROPERTIES WIN32_EXECUTABLE FALSE)
endif()
