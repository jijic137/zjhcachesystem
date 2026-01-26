cmake_minimum_required(VERSION 3.1)
project(JCache)

# 设置C++标准
set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 头文件目录
include_directories(include)

# 源文件
add_executable(jcache_demo src/main.cpp)