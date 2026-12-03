cmake_minimum_required(VERSION 3.10)
project(cpp_order_book_signal CXX)

set(CMAKE_CXX_STANDARD 17)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)   # -O3: we want to measure real speed
endif()

add_executable(lob src/main.cpp src/order_book.cpp src/feed.cpp src/replay.cpp
                   src/simulator.cpp src/signal.cpp)
add_executable(test_order_book tests/test_order_book.cpp src/order_book.cpp)
