cmake_minimum_required(VERSION 3.5)
project(spacetrader CXX)

add_executable(spacetrader.app main.cpp ../core/st_core.cpp ../core/st_data.cpp ../core/st_travel.cpp)
target_include_directories(spacetrader.app PRIVATE ../core)
target_link_libraries(spacetrader.app inkview)
